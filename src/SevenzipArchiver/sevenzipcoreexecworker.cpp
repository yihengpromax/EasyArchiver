#include "sevenzipcoreexecworker.h"

#include "archiverprogress.h"
#include "Common/appconfig.h"
#include "Common/archivemetadata.h"
#include "Common/archivetypes.h"
#include "Common/bootstrap.h"
#include "Common/archivercall.h"
#include "easyarchiver.h"

#include <QDir>
#include <QThread>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QRegularExpression>

#include <map>
#include <vector>

namespace {

std::string Utf8(const QString& text)
{
    return text.toUtf8().toStdString();
}

QString FromUtf8(const std::string& text)
{
    return QString::fromUtf8(text.data(), static_cast<int>(text.size()));
}

bool IsSameOrInside(const QString& child, const QString& parent)
{
    const QString c = QDir::cleanPath(QFileInfo(child).absoluteFilePath()).toLower();
    const QString p = QDir::cleanPath(QFileInfo(parent).absoluteFilePath()).toLower();
    return c == p || c.startsWith(p + QLatin1Char('/'));
}

} // namespace

SevenZipCoreExecWorker::SevenZipCoreExecWorker(QObject* parent)
    : QObject(parent)
{
}

SevenZipCoreExecWorker::~SevenZipCoreExecWorker() = default;

void SevenZipCoreExecWorker::RequestCancel()
{
    m_cancel.store(true);
}

bool SevenZipCoreExecWorker::IsCancelRequested() const
{
    return m_cancel.load();
}

CEasyArchiver* SevenZipCoreExecWorker::Archiver()
{
    if (!m_pArchiver)
    {
        const QString library = Bootstrap::EnsureSevenZipLibrary();
        m_pArchiver = CEasyArchiver::GetInstance(Utf8(library), bit7z::BitFormat::Auto);
    }
    return m_pArchiver;
}

// ---------------------------------------------------------------------------
//  任务入口
// ---------------------------------------------------------------------------
void SevenZipCoreExecWorker::Run(const ArchiveTask& task)
{
    m_cancel.store(false);
    m_processed = 0;
    m_total = 0;
    m_lastEmitMs = -1;
    m_currentFile.clear();
    m_watchFile.clear();
    m_timer.start();

    TaskResultInfo result;
    result.archivePath = task.archivePath;
    result.outDir = task.outDir;

    // 压缩线程数：任务显式指定 > 配置默认 > 自动（逻辑核数）；解压侧 7z.dll 只走单线程
    int threads = task.threads;
    if (threads <= 0)
        threads = AppConfig::Instance().compressionThreads;
    if (threads <= 0)
        threads = QThread::idealThreadCount();
    threads = qBound(1, threads, 64);
    EasyArcProgress::SetOptions({ task.level, threads });
    EasyArcProgress::Begin([this](std::uint64_t processed) {
        m_processed = static_cast<qint64>(processed);
        PublishProgress(false);
        return !m_cancel.load();
    });
    EasyArcProgress::SetTotalHandler([this](std::uint64_t total) {
        if (total > 0)
            m_total = static_cast<qint64>(total);
    });
    EasyArcProgress::SetFileHandler([this](const std::string& name) {
        m_currentFile = FromUtf8(name);
        PublishProgress(false);
    });

    try
    {
        switch (task.kind)
        {
        case ArchiveTask::Kind::Compress: DoCompress(task, result); break;
        case ArchiveTask::Kind::Extract:  DoExtract(task, result);  break;
        case ArchiveTask::Kind::Test:     DoRead(task, result, false); break;
        case ArchiveTask::Kind::Info:     DoRead(task, result, true);  break;
        }
    }
    catch (const std::exception& ex)
    {
        result.error = QString::fromUtf8(ex.what());
    }
    catch (...)
    {
        result.error = QStringLiteral("未知异常");
    }

    EasyArcProgress::End();

    result.elapsedMs = m_timer.elapsed();
    result.cancelled = m_cancel.load();
    if (result.cancelled)
        result.error.clear();
    result.success = result.error.isEmpty() && !result.cancelled;

    PublishProgress(true);
    emit Finished(result);
}

// ---------------------------------------------------------------------------
//  压缩
// ---------------------------------------------------------------------------
void SevenZipCoreExecWorker::DoCompress(const ArchiveTask& task, TaskResultInfo& result)
{
    result.title = QStringLiteral("压缩");

    QStringList sources;
    for (const QString& raw : task.sources)
    {
        const QFileInfo fi(raw);
        if (!fi.exists())
            continue;
        const QString path = QDir::cleanPath(fi.absoluteFilePath());
        if (!sources.contains(path))
            sources << path;
    }

    if (sources.isEmpty())
    {
        result.error = QStringLiteral("没有找到可压缩的文件");
        return;
    }

    if (task.archivePath.trimmed().isEmpty())
    {
        result.error = QStringLiteral("未指定输出压缩包");
        return;
    }

    const QFileInfo target(task.archivePath);
    if (!QDir().mkpath(target.absolutePath()))
    {
        result.error = QStringLiteral("无法创建输出目录：%1").arg(target.absolutePath());
        return;
    }

    // 压缩包不能落在待压缩的目录内部，否则会把自身也打进去
    for (const QString& src : sources)
    {
        if (QFileInfo(src).isDir() && IsSameOrInside(task.archivePath, src))
        {
            result.error = QStringLiteral("压缩包不能保存在待压缩的文件夹内部");
            return;
        }
    }

    if (task.append)
    {
        for (const QString& src : sources)
        {
            if (QFileInfo(src).isDir())
            {
                result.error = QStringLiteral("追加模式只支持文件，不支持文件夹");
                return;
            }
        }
        if (!QFileInfo::exists(task.archivePath))
        {
            result.error = QStringLiteral("要追加的压缩包不存在");
            return;
        }
    }
    else if (QFileInfo::exists(task.archivePath))
    {
        if (!QFile::remove(task.archivePath))
        {
            result.error = QStringLiteral("无法覆盖已存在的压缩包（可能被占用）");
            return;
        }
    }

    int fileCount = 0;
    const qint64 total = SourceSize(sources, &fileCount);
    if (total <= 0)
    {
        result.error = QStringLiteral("选中的内容为空");
        return;
    }
    m_total = total;
    m_watchFile = task.archivePath;
    emit LogMessage(QStringLiteral("开始压缩 %1 个文件，共 %2").arg(fileCount).arg(total));

    const bit7z::BitInOutFormat& format = ArchiveTypes::InOutFormat(task.formatKey);
    bool ok = false;

    if (task.append)
    {
        std::vector<std::string> files;
        files.reserve(static_cast<size_t>(sources.size()));
        for (const QString& src : sources)
            files.push_back(Utf8(src));

        ok = Archiver()->Compress(CEasyArchiver::ModifyMode::Append, files,
                                  Utf8(task.archivePath), format, Utf8(task.password));
    }
    else
    {
        std::vector<std::string> files;
        files.reserve(static_cast<size_t>(sources.size()));
        for (const QString& src : sources)
            files.push_back(Utf8(src));

        ok = Archiver()->Compress(files, Utf8(task.archivePath), format, Utf8(task.password));
    }

    result.inputBytes = total;
    result.outputBytes = QFileInfo(task.archivePath).size();
    result.items = fileCount;

    if (!ok && !m_cancel.load())
    {
        result.error = QStringLiteral("压缩失败：%1")
                           .arg(task.password.isEmpty()
                                    ? QStringLiteral("文件被占用或权限不足")
                                    : QStringLiteral("密码无效或格式不支持加密"));
        return;
    }

    if (m_cancel.load())
    {
        QFile::remove(task.archivePath);
        return;
    }

    m_processed = total;
    PublishProgress(true);
    emit LogMessage(QStringLiteral("压缩完成：%1（%2 字节）").arg(task.archivePath).arg(result.outputBytes));
}

// ---------------------------------------------------------------------------
//  解压
// ---------------------------------------------------------------------------
void SevenZipCoreExecWorker::DoExtract(const ArchiveTask& task, TaskResultInfo& result)
{
    result.title = QStringLiteral("解压");

    const QFileInfo archive(task.archivePath);
    if (!archive.exists())
    {
        result.error = QStringLiteral("压缩包不存在：%1").arg(task.archivePath);
        return;
    }

    if (task.outDir.trimmed().isEmpty())
    {
        result.error = QStringLiteral("未指定解压目录");
        return;
    }

    QString finalDir = QDir::cleanPath(task.outDir);
    if (task.createSubfolder)
        finalDir = QDir(finalDir).filePath(ArchiveTypes::BaseNameOfArchive(task.archivePath));

    if (!QDir().mkpath(finalDir))
    {
        result.error = QStringLiteral("无法创建解压目录：%1").arg(finalDir);
        return;
    }
    result.outDir = finalDir;

    // 先解到同卷临时目录，再按策略合并 —— 既避开接口固定的"已存在即报错"，
    // 也保证"跳过/保留两者"这类策略能真正生效。
    const QString staging = MakeStagingDir(finalDir);
    if (staging.isEmpty())
    {
        result.error = QStringLiteral("无法创建临时解压目录");
        return;
    }

    m_total = 0;
    m_watchFile.clear();
    emit LogMessage(QStringLiteral("开始解压：%1").arg(task.archivePath));

    const bool ok = ArchiverCall::ExtractSimple(Archiver(), Utf8(task.archivePath), Utf8(staging), Utf8(task.password));

    if (m_cancel.load())
    {
        RemoveTree(staging);
        return;
    }

    if (!ok)
    {
        RemoveTree(staging);
        result.error = QStringLiteral("解压失败：%1")
                           .arg(task.password.isEmpty()
                                    ? QStringLiteral("压缩包已损坏或需要密码")
                                    : QStringLiteral("密码错误"));
        return;
    }

    QString mergeError;
    int moved = 0;
    int skipped = 0;
    const bool merged = MergeTree(staging, finalDir, task.overwritePolicy, &m_cancel,
                                  &mergeError, &moved, &skipped);
    RemoveTree(staging);

    if (!merged && !m_cancel.load())
    {
        result.error = mergeError.isEmpty() ? QStringLiteral("写入目标目录失败") : mergeError;
        return;
    }

    result.items = moved;
    result.outputBytes = 0;
    m_processed = m_total > 0 ? m_total : m_processed;
    PublishProgress(true);
    emit LogMessage(QStringLiteral("解压完成：%1 个文件写入 %2，跳过 %3").arg(moved).arg(finalDir).arg(skipped));
}

// ---------------------------------------------------------------------------
//  读取元数据（测试 / 信息）
// ---------------------------------------------------------------------------
void SevenZipCoreExecWorker::DoRead(const ArchiveTask& task, TaskResultInfo& result, bool fillItems)
{
    result.title = fillItems ? QStringLiteral("压缩包信息") : QStringLiteral("压缩包测试");

    if (!QFileInfo::exists(task.archivePath))
    {
        result.error = QStringLiteral("压缩包不存在：%1").arg(task.archivePath);
        return;
    }

    std::string metaText;
    std::vector<std::string> childInfos;

    const bool ok = Archiver()->ReadArchive(Utf8(task.archivePath), metaText, childInfos, Utf8(task.password));
    if (!ok)
    {
        result.error = QStringLiteral("无法读取压缩包：%1")
                           .arg(task.password.isEmpty()
                                    ? QStringLiteral("文件已损坏或需要密码")
                                    : QStringLiteral("密码错误"));
        return;
    }

    result.metaText = FromUtf8(metaText);
    if (fillItems)
    {
        result.itemInfos.reserve(static_cast<int>(childInfos.size()));
        for (const std::string& info : childInfos)
            result.itemInfos << FromUtf8(info);
    }

    const ArchiveMetadata meta = ArchiveMetadataParser::Parse(result.metaText, result.itemInfos);
    result.items = meta.itemsCount;
    result.folders = meta.folders;
    result.inputBytes = meta.size;
    result.outputBytes = meta.packedSize;

    emit LogMessage(QStringLiteral("读取完成：%1 个条目").arg(meta.itemsCount));
}

// ---------------------------------------------------------------------------
//  辅助
// ---------------------------------------------------------------------------
qint64 SevenZipCoreExecWorker::SourceSize(const QStringList& sources, int* fileCount)
{
    qint64 total = 0;
    int count = 0;

    for (const QString& src : sources)
    {
        const QFileInfo fi(src);
        if (fi.isDir())
        {
            QDirIterator it(src, QDir::Files | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
            while (it.hasNext())
            {
                it.next();
                total += it.fileInfo().size();
                ++count;
                if (m_cancel.load())
                    break;
            }
        }
        else if (fi.isFile())
        {
            total += fi.size();
            ++count;
        }
    }

    if (fileCount)
        *fileCount = count;
    return total;
}

void SevenZipCoreExecWorker::PublishProgress(bool force)
{
    const qint64 elapsed = m_timer.elapsed();
    if (!force && elapsed - m_lastEmitMs < 60)
        return;
    m_lastEmitMs = elapsed;

    TaskProgressInfo info;
    info.total = m_total;
    info.processed = m_total > 0 ? qMin(m_processed, m_total) : m_processed;
    info.elapsedMs = elapsed;
    info.speed = elapsed > 0 ? (static_cast<double>(m_processed) * 1000.0 / static_cast<double>(elapsed)) : 0.0;
    info.percent = (m_total > 0) ? static_cast<int>(info.processed * 100 / m_total) : 0;
    if (!force && info.percent > 99)
        info.percent = 99;
    info.currentFile = m_currentFile;

    if (!m_watchFile.isEmpty())
        info.outputBytes = QFileInfo(m_watchFile).size();

    if (info.speed > 1.0 && m_total > info.processed)
        info.remainingMs = static_cast<qint64>((m_total - info.processed) / info.speed * 1000.0);

    emit ProgressChanged(info);
}

QString SevenZipCoreExecWorker::MakeStagingDir(const QString& baseDir)
{
    for (int i = 0; i < 50; ++i)
    {
        const QString name = QStringLiteral(".ea_tmp_%1")
                                 .arg(QRandomGenerator::global()->generate(), 8, 16, QChar('0'));
        const QString path = QDir(baseDir).filePath(name);
        if (QDir().mkdir(path))
            return path;
    }
    return {};
}

QString SevenZipCoreExecWorker::UniquePath(const QString& path)
{
    const QFileInfo fi(path);
    const QString dir = fi.absolutePath();
    const QString base = fi.completeBaseName();
    const QString suffix = fi.suffix();

    for (int i = 2; i < 10000; ++i)
    {
        const QString name = suffix.isEmpty()
                                 ? QStringLiteral("%1 (%2)").arg(base).arg(i)
                                 : QStringLiteral("%1 (%2).%3").arg(base).arg(i).arg(suffix);
        const QString candidate = QDir(dir).filePath(name);
        if (!QFileInfo::exists(candidate))
            return candidate;
    }
    return path;
}

bool SevenZipCoreExecWorker::MergeTree(const QString& sourceDir, const QString& targetDir,
                                       OverwritePolicy policy, const std::atomic<bool>* cancelFlag,
                                       QString* error, int* moved, int* skipped)
{
    QDir source(sourceDir);
    const QFileInfoList entries = source.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
        QDir::DirsFirst | QDir::Name);

    for (const QFileInfo& entry : entries)
    {
        if (cancelFlag && cancelFlag->load())
            return false;

        const QString srcPath = entry.absoluteFilePath();
        const QString dstPath = QDir(targetDir).filePath(entry.fileName());

        if (entry.isDir())
        {
            if (!QDir().mkpath(dstPath))
            {
                if (error)
                    *error = QStringLiteral("无法创建目录：%1").arg(dstPath);
                return false;
            }
            if (!MergeTree(srcPath, dstPath, policy, cancelFlag, error, moved, skipped))
                return false;
            QDir(srcPath).removeRecursively();
            continue;
        }

        QString finalPath = dstPath;
        if (QFileInfo::exists(finalPath))
        {
            if (policy == OverwritePolicy::Skip)
            {
                QFile::remove(srcPath);
                if (skipped)
                    ++(*skipped);
                continue;
            }
            if (policy == OverwritePolicy::Rename)
            {
                finalPath = UniquePath(finalPath);
            }
            else if (!QFile::remove(finalPath) && QFileInfo::exists(finalPath))
            {
                // 只读文件
                QFile::setPermissions(finalPath, QFile::WriteOwner | QFile::ReadOwner);
                QFile::remove(finalPath);
            }
        }

        if (!QFile::rename(srcPath, finalPath))
        {
            if (!QFile::copy(srcPath, finalPath))
            {
                if (error)
                    *error = QStringLiteral("无法写入文件：%1").arg(finalPath);
                return false;
            }
            QFile::setPermissions(finalPath, QFile::ReadOwner | QFile::WriteOwner);
            QFile::remove(srcPath);
        }

        if (moved)
            ++(*moved);
    }

    return true;
}

bool SevenZipCoreExecWorker::RemoveTree(const QString& path)
{
    if (path.isEmpty())
        return true;
    QDir dir(path);
    if (!dir.exists())
        return true;
    return dir.removeRecursively();
}
