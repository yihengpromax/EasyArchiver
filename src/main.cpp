#include "mainwindow.h"

#include "dialog/archiverinfodlg.h"
#include "dialog/compressdlg.h"
#include "dialog/extractdlg.h"
#include "dialog/sevenzipcoreexecdlg.h"

#include "Common/appconfig.h"
#include "Common/archivercall.h"
#include "Common/bootstrap.h"
#include "Common/formatutils.h"
#include "Common/iconfactory.h"
#include "Common/theme.h"
#include "SevenzipArchiver/archiveservice.h"
#include "bit7zlibrary.hpp"
#include "bitfilecompressor.hpp"
#include "bitfileextractor.hpp"
#include "bitarchivereader.hpp"
#include "bitexception.hpp"
#include "SevenzipArchiver/easyarchiver.h"

#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QLineEdit>

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QCryptographicHash>
#include <QDir>
#include <QFileSystemModel>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QElapsedTimer>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QPainter>
#include <QProgressBar>
#include <QTimer>
#include <QTextStream>

#include <cstdio>
#include <thread>
#include <string>
#include <vector>

namespace {

std::string Utf8(const QString& text)
{
    return text.toUtf8().toStdString();
}

void Print(const QString& text)
{
    QTextStream stream(stdout);
    stream << text << Qt::endl;
    stream.flush();
}

int Fail(const QString& message)
{
    Print(QStringLiteral("[FAIL] ") + message);
    return 1;
}

bool WriteFile(const QString& path, const QByteArray& data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(data) == data.size();
}

QByteArray ReadAll(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

/*!
 * \brief 无界面自检：压缩 → 读取 → 解压 → 内容比对
 */
int RunSelfTest()
{
    const QString library = Bootstrap::EnsureSevenZipLibrary();
    if (library.isEmpty())
        return Fail(QStringLiteral("无法准备 7z.dll"));

    Print(QStringLiteral("7z library: ") + QDir::toNativeSeparators(library));

    QTemporaryDir temp;
    if (!temp.isValid())
        return Fail(QStringLiteral("无法创建临时目录"));

    const QString sourceDir = temp.filePath(QStringLiteral("src/资料"));
    const QByteArray big = QByteArray(1024 * 1024, 'A') + QByteArray(512 * 1024, 'B');
    if (!WriteFile(sourceDir + QStringLiteral("/readme.txt"), QByteArray("hello easyarchiver\n")))
        return Fail(QStringLiteral("写入测试文件失败"));
    if (!WriteFile(sourceDir + QStringLiteral("/图片/data.bin"), big))
        return Fail(QStringLiteral("写入测试文件失败"));
    if (!WriteFile(sourceDir + QStringLiteral("/子目录/嵌套.txt"), QByteArray("nested\n")))
        return Fail(QStringLiteral("写入测试文件失败"));

    CEasyArchiver* archiver = CEasyArchiver::GetInstance(Utf8(library), bit7z::BitFormat::Auto);
    if (!archiver)
        return Fail(QStringLiteral("创建 CEasyArchiver 失败"));

    const QString archivePath = temp.filePath(QStringLiteral("out.zip"));
    const bool compressed = archiver->Compress(std::vector<std::string>{ Utf8(sourceDir) },
                                               Utf8(archivePath), bit7z::BitFormat::Zip, "");
    if (!compressed)
        return Fail(QStringLiteral("压缩失败"));
    if (QFileInfo(archivePath).size() <= 0)
        return Fail(QStringLiteral("压缩包为空"));
    Print(QStringLiteral("[ OK ] compress -> %1 (%2 bytes)")
              .arg(QFileInfo(archivePath).fileName())
              .arg(QFileInfo(archivePath).size()));

    std::string meta;
    std::vector<std::string> items;
    if (!archiver->ReadArchive(Utf8(archivePath), meta, items, ""))
        return Fail(QStringLiteral("读取压缩包失败"));
    if (items.size() < 3)
        return Fail(QStringLiteral("条目数量异常：%1").arg(items.size()));
    Print(QStringLiteral("[ OK ] read archive, items=%1").arg(items.size()));

    const QString extractDir = temp.filePath(QStringLiteral("out"));
    if (!ArchiverCall::ExtractSimple(archiver, Utf8(archivePath), Utf8(extractDir), ""))
        return Fail(QStringLiteral("解压失败"));

    const QStringList restored = {
        extractDir + QStringLiteral("/资料/readme.txt"),
        extractDir + QStringLiteral("/资料/图片/data.bin"),
        extractDir + QStringLiteral("/资料/子目录/嵌套.txt")
    };
    for (const QString& path : restored)
    {
        if (!QFileInfo::exists(path))
            return Fail(QStringLiteral("缺少解压文件：%1").arg(path));
    }

    if (ReadAll(restored.at(1)) != big)
        return Fail(QStringLiteral("解压内容与原始内容不一致"));

    Print(QStringLiteral("[ OK ] extract & verify"));

    // 中文文件名 + 加密压缩包
    const QString secretArchive = temp.filePath(QStringLiteral("secret.7z"));
    if (!archiver->Compress(std::vector<std::string>{ Utf8(sourceDir) },
                            Utf8(secretArchive), bit7z::BitFormat::SevenZip, Utf8(QStringLiteral("密码123"))))
        return Fail(QStringLiteral("加密压缩失败"));

    const QString secretDir = temp.filePath(QStringLiteral("secret_out"));
    if (!ArchiverCall::ExtractSimple(archiver, Utf8(secretArchive), Utf8(secretDir), Utf8(QStringLiteral("密码123"))))
        return Fail(QStringLiteral("加密包解压失败"));
    if (!QFileInfo::exists(secretDir + QStringLiteral("/资料/readme.txt")))
        return Fail(QStringLiteral("加密包解压结果不完整"));
    Print(QStringLiteral("[ OK ] encrypted archive with unicode password"));

    // 中文/emoji 条目名读取回归：bit7z 的 item.extension() 曾按 ANSI 代码页解 UTF-8 名而抛 1113
    {
        std::string cnMeta;
        std::vector<std::string> cnItems;
        if (!archiver->ReadArchive(Utf8(secretArchive), cnMeta, cnItems, Utf8(QStringLiteral("密码123"))))
            return Fail(QStringLiteral("读取含中文路径的 7z 失败"));
        if (cnItems.size() < 3)
            return Fail(QStringLiteral("中文路径 7z 条目数异常"));
        Print(QStringLiteral("[ OK ] read 7z with unicode entry names"));

    // 多选文件压缩：多个文件应进入同一个压缩包
    {
        const QString multiDir = temp.filePath(QStringLiteral("multi"));
        QDir().mkpath(multiDir);
        const QString fileA = multiDir + QStringLiteral("/alpha.txt");
        const QString fileB = multiDir + QStringLiteral("/beta.txt");
        WriteFile(fileA, QByteArray("alpha"));
        WriteFile(fileB, QByteArray("beta"));

        const QString multiArc = temp.filePath(QStringLiteral("multi.zip"));
        if (!archiver->Compress(std::vector<std::string>{ Utf8(fileA), Utf8(fileB) },
                                Utf8(multiArc), bit7z::BitFormat::Zip, ""))
            return Fail(QStringLiteral("多文件压缩失败"));

        std::string mMeta;
        std::vector<std::string> mItems;
        if (!archiver->ReadArchive(Utf8(multiArc), mMeta, mItems, "") || mItems.size() != 2)
            return Fail(QStringLiteral("多文件压缩条目数异常：%1").arg(mItems.size()));

        bool hasAlpha = false;
        bool hasBeta = false;
        for (const std::string& info : mItems)
        {
            const QString text = QString::fromUtf8(info.c_str(), static_cast<int>(info.size()));
            if (text.contains(QStringLiteral("alpha.txt"))) hasAlpha = true;
            if (text.contains(QStringLiteral("beta.txt")))  hasBeta = true;
        }
        if (!hasAlpha || !hasBeta)
            return Fail(QStringLiteral("多文件压缩缺少条目"));

        Print(QStringLiteral("[ OK ] compress multiple files into one archive"));
    }
    }

    // ---------------------------------------------------------------- 覆盖策略
    // 走完整 worker 链路（含 staging 合并），验证 跳过 / 覆盖 两种语义
    ArchiveService& service = ArchiveService::Instance();
    TaskResultInfo lastResult;
    QObject::connect(&service, &ArchiveService::Finished,
                     [&lastResult](const TaskResultInfo& result) { lastResult = result; });

    auto runTask = [&service](const ArchiveTask& task) {
        QEventLoop loop;
        QObject::connect(&service, &ArchiveService::Finished, &loop, &QEventLoop::quit);
        service.Start(task);
        if (service.IsBusy())
            loop.exec();
    };

    const QString mergeDir = temp.filePath(QStringLiteral("merge"));
    QDir().mkpath(mergeDir);

    ArchiveTask extractTask;
    extractTask.kind = ArchiveTask::Kind::Extract;
    extractTask.archivePath = archivePath;
    extractTask.outDir = mergeDir;
    extractTask.overwritePolicy = OverwritePolicy::Skip;
    runTask(extractTask);
    if (!lastResult.success)
        return Fail(QStringLiteral("worker 解压失败：%1").arg(lastResult.error));

    const QString target = mergeDir + QStringLiteral("/资料/readme.txt");
    if (!QFileInfo::exists(target))
        return Fail(QStringLiteral("worker 解压缺少文件"));
    if (!WriteFile(target, QByteArray("LOCAL-EDIT")))
        return Fail(QStringLiteral("覆盖测试文件写入失败"));

    extractTask.overwritePolicy = OverwritePolicy::Skip;
    runTask(extractTask);
    if (ReadAll(target) != QByteArray("LOCAL-EDIT"))
        return Fail(QStringLiteral("跳过策略失效：本地文件被覆盖"));
    Print(QStringLiteral("[ OK ] overwrite policy = skip"));

    extractTask.overwritePolicy = OverwritePolicy::Overwrite;
    runTask(extractTask);
    if (ReadAll(target) != QByteArray("hello easyarchiver\n"))
        return Fail(QStringLiteral("覆盖策略失效：文件未恢复"));
    Print(QStringLiteral("[ OK ] overwrite policy = overwrite"));

    // ---------------------------------------------------------------- 定制版格式
    // .fwpkg 后缀 + 7z 内容（定制版交付形态）
    const QString pkgArchive = temp.filePath(QStringLiteral("pkg.fwpkg"));
    if (!archiver->Compress(std::vector<std::string>{ Utf8(sourceDir) },
                            Utf8(pkgArchive), bit7z::BitFormat::SevenZip, ""))
        return Fail(QStringLiteral("fwpkg(7z) 压缩失败"));

    const QString pkgDir = temp.filePath(QStringLiteral("pkg_out"));
    if (!ArchiverCall::ExtractSimple(archiver, Utf8(pkgArchive), Utf8(pkgDir), ""))
        return Fail(QStringLiteral("fwpkg 解压失败"));
    if (!QFileInfo::exists(pkgDir + QStringLiteral("/资料/子目录/嵌套.txt")))
        return Fail(QStringLiteral("fwpkg 解压结果不完整"));
    Print(QStringLiteral("[ OK ] custom .fwpkg (7z content) roundtrip"));

    // 多线程压缩（走完整 worker 链路，验证线程数下发不炸）
    {
        const QString mtDir = temp.filePath(QStringLiteral("mt"));
        QDir().mkpath(mtDir);
        const QString mtFile = mtDir + QStringLiteral("/payload.txt");
        WriteFile(mtFile, QByteArray(512 * 1024, 'x'));

        ArchiveTask mtTask;
        mtTask.kind = ArchiveTask::Kind::Compress;
        mtTask.sources = QStringList{ mtFile };
        mtTask.archivePath = temp.filePath(QStringLiteral("mt.zip"));
        mtTask.formatKey = QStringLiteral("zip");
        mtTask.threads = 4;
        runTask(mtTask);
        if (!lastResult.success || !QFileInfo::exists(mtTask.archivePath))
            return Fail(QStringLiteral("多线程压缩失败：%1").arg(lastResult.error));
        Print(QStringLiteral("[ OK ] compress with explicit threads = 4"));
    }

    Print(QStringLiteral("\nALL TESTS PASSED"));
    return 0;
}

int RunCompressCli(const QString& archivePath, const QStringList& sources)
{
    const QString library = Bootstrap::EnsureSevenZipLibrary();
    if (library.isEmpty())
        return Fail(QStringLiteral("无法准备 7z.dll"));

    std::vector<std::string> files;
    for (const QString& source : sources)
    {
        if (!QFileInfo::exists(source))
            return Fail(QStringLiteral("路径不存在：%1").arg(source));
        files.push_back(Utf8(source));
    }

    CEasyArchiver* archiver = CEasyArchiver::GetInstance(Utf8(library), bit7z::BitFormat::Auto);
    const bool ok = archiver->Compress(files, Utf8(archivePath), bit7z::BitFormat::Zip, "");
    Print(ok ? QStringLiteral("[ OK ] ") + archivePath : QStringLiteral("[FAIL] compress"));
    return ok ? 0 : 1;
}

int RunExtractCli(const QString& archivePath, const QString& outDir)
{
    const QString library = Bootstrap::EnsureSevenZipLibrary();
    if (library.isEmpty())
        return Fail(QStringLiteral("无法准备 7z.dll"));

    CEasyArchiver* archiver = CEasyArchiver::GetInstance(Utf8(library), bit7z::BitFormat::Auto);
    const bool ok = ArchiverCall::ExtractSimple(archiver, Utf8(archivePath), Utf8(outDir), "");
    Print(ok ? QStringLiteral("[ OK ] ") + outDir : QStringLiteral("[FAIL] extract"));
    return ok ? 0 : 1;
}

/*!
 * \brief 界面自检：把窗口/对话框渲染成 png，便于在无桌面环境下核对版式
 */
int RunUnicodeProbe()
{
    const QString library = Bootstrap::EnsureSevenZipLibrary();
    if (library.isEmpty())
        return Fail(QStringLiteral("无法准备 7z.dll"));

    bit7z::Bit7zLibrary lib{ Utf8(library) };
    QTemporaryDir temp;

    const QString emoji = QString::fromUtf8("\xF0\x9F\x98\x80");          // 😀
    const QString rare  = QString::fromUtf8("\xF0\xA0\xAE\xB7");          // 𠮷

    struct Case
    {
        QString label;
        QString fileName;
        QString password;
        QString format;      // 7z / zip
        bool    asDirectory;
    };

    const QList<Case> cases = {
        { QStringLiteral("7z   normal name"),            QStringLiteral("普通文件.txt"),            QString(),                    QStringLiteral("7z"),  false },
        { QStringLiteral("7z   emoji name"),             QStringLiteral("测试") + emoji + QStringLiteral(".txt"), QString(),        QStringLiteral("7z"),  false },
        { QStringLiteral("7z   rare cjk name"),          rare + QStringLiteral(".txt"),            QString(),                    QStringLiteral("7z"),  false },
        { QStringLiteral("7z   chinese password"),       QStringLiteral("普通文件.txt"),            QStringLiteral("密码123"),     QStringLiteral("7z"),  false },
        { QStringLiteral("7z   emoji password"),         QStringLiteral("普通文件.txt"),            QStringLiteral("密码") + emoji, QStringLiteral("7z"),  false },
        { QStringLiteral("7z   emoji dir name"),         QStringLiteral("目录") + emoji,            QString(),                    QStringLiteral("7z"),  true  },
        { QStringLiteral("zip  normal name"),            QStringLiteral("普通文件.txt"),            QString(),                    QStringLiteral("zip"), false },
        { QStringLiteral("zip  emoji name"),             QStringLiteral("测试") + emoji + QStringLiteral(".txt"), QString(),        QStringLiteral("zip"), false },
        { QStringLiteral("zip  rare cjk name"),          rare + QStringLiteral(".txt"),            QString(),                    QStringLiteral("zip"), false },
        { QStringLiteral("zip  chinese password"),       QStringLiteral("普通文件.txt"),            QStringLiteral("密码123"),     QStringLiteral("zip"), false },
        { QStringLiteral("zip  emoji password"),         QStringLiteral("普通文件.txt"),            QStringLiteral("密码") + emoji, QStringLiteral("zip"), false },
        { QStringLiteral("zip  emoji dir name"),         QStringLiteral("目录") + emoji,            QString(),                    QStringLiteral("zip"), true  },
    };

    int index = 0;
    for (const Case& c : cases)
    {
        const QString base = temp.filePath(QStringLiteral("case%1").arg(index++));
        QDir().mkpath(base);

        QString input;
        if (c.asDirectory)
        {
            const QString dir = base + QStringLiteral("/") + c.fileName;
            QDir().mkpath(dir);
            WriteFile(dir + QStringLiteral("/inner.txt"), QByteArray("data"));
            input = dir;
        }
        else
        {
            input = base + QStringLiteral("/") + c.fileName;
            WriteFile(input, QByteArray("data"));
        }

        const QString out = temp.filePath(QStringLiteral("out%1.%2").arg(index).arg(c.format));
        const bool is7z = (c.format == QLatin1String("7z"));

        QString outcome = QStringLiteral("OK");
        try
        {
            bit7z::BitFileCompressor compressor{ lib, is7z ? bit7z::BitFormat::SevenZip : bit7z::BitFormat::Zip };
            if (!c.password.isEmpty())
                compressor.setPassword(Utf8(c.password));
            compressor.compress(std::vector<std::string>{ Utf8(input) }, Utf8(out));
        }
        catch (const bit7z::BitException& ex)
        {
            outcome = QStringLiteral("FAIL: ") + QString::fromUtf8(ex.what());
        }
        catch (const std::exception& ex)
        {
            outcome = QStringLiteral("FAIL(std): ") + QString::fromUtf8(ex.what());
        }

        Print(QStringLiteral("%1  %2  ->  %3")
                  .arg(c.label.leftJustified(26, QLatin1Char(' ')))
                  .arg(c.password.isEmpty() ? QStringLiteral("no pwd") : QStringLiteral("pwd   "))
                  .arg(outcome));

        if (outcome != QLatin1String("OK"))
            continue;

        // 解压
        const QString extractDir = temp.filePath(QStringLiteral("x%1").arg(index));
        QString extractResult = QStringLiteral("OK");
        try
        {
            bit7z::BitFileExtractor extractor{ lib, bit7z::BitFormat::Auto };
            if (!c.password.isEmpty())
                extractor.setPassword(Utf8(c.password));
            extractor.extract(Utf8(out), Utf8(extractDir));
        }
        catch (const bit7z::BitException& ex)
        {
            extractResult = QStringLiteral("FAIL: ") + QString::fromUtf8(ex.what());
        }
        catch (const std::exception& ex)
        {
            extractResult = QStringLiteral("FAIL(std): ") + QString::fromUtf8(ex.what());
        }
        Print(QStringLiteral("    extract          ->  %1").arg(extractResult));

        // 读取条目元数据（会触发 item.path()/item.extension()）
        QString readResult = QStringLiteral("OK");
        try
        {
            bit7z::BitArchiveReader reader{ lib, Utf8(out), bit7z::BitFormat::Auto };
            if (!c.password.isEmpty())
                reader.setPassword(Utf8(c.password));
            for (const auto& item : reader)
            {
                const QString p = QString::fromUtf8(item.path());
                const QString e = QString::fromUtf8(item.extension());
                Q_UNUSED(p)
                Q_UNUSED(e)
            }
        }
        catch (const bit7z::BitException& ex)
        {
            readResult = QStringLiteral("FAIL: ") + QString::fromUtf8(ex.what());
        }
        catch (const std::exception& ex)
        {
            readResult = QStringLiteral("FAIL(std): ") + QString::fromUtf8(ex.what());
        }
        Print(QStringLiteral("    read archive     ->  %1").arg(readResult));
    }
    return 0;
}


/*!
 * \brief 刷新耗时探针：加载大目录后触发一次"刷新"，分别计时
 */
int RunRefreshProbe()
{
    QTemporaryDir bigDir;
    for (int i = 0; i < 4000 && bigDir.isValid(); ++i)
    {
        QFile file(bigDir.filePath(QStringLiteral("file_%1.txt").arg(i, 5, 10, QLatin1Char('0'))));
        if (file.open(QIODevice::WriteOnly))
            file.close();
    }

    MainWindow window;
    window.resize(1100, 680);
    window.show();

    auto pump = [](int ms) {
        QElapsedTimer t; t.start();
        while (t.elapsed() < ms)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    };
    auto* overlay = window.findChild<QWidget*>(QStringLiteral("LoadingOverlay"));
    auto waitLoaded = [&](int timeoutMs) {
        QElapsedTimer t; t.start();
        while (t.elapsed() < timeoutMs)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            if (!overlay || !overlay->isVisible())
            {
                // 遮罩 160ms 后才出现，再等 250ms 确认没有二次出现
                pump(250);
                if (!overlay || !overlay->isVisible())
                    break;
            }
        }
        return t.elapsed();
    };

    pump(400);

    QElapsedTimer t;
    t.start();
    window.OpenDirectory(bigDir.path());
    const qint64 openMs = waitLoaded(8000);
    Print(QStringLiteral("open   4000-file dir: %1 ms").arg(openMs));

    // 记录刷新期间 directoryLoaded 信号与遮罩显隐时间线
    QElapsedTimer rt;
    QObject::connect(window.findChild<QFileSystemModel*>(), &QFileSystemModel::directoryLoaded,
                     [&rt](const QString& dirPath) {
                         Print(QStringLiteral("    [dirLoaded +%1 ms] %2").arg(rt.elapsed()).arg(dirPath));
                     });
    bool wasVisible = false;
    QTimer traceTimer;
    QObject::connect(&traceTimer, &QTimer::timeout, [&] {
        const bool vis = overlay && overlay->isVisible();
        if (vis != wasVisible)
        {
            wasVisible = vis;
            Print(QStringLiteral("    [overlay %1 +%2 ms]").arg(vis ? QStringLiteral("show") : QStringLiteral("hide")).arg(rt.elapsed()));
        }
    });
    traceTimer.start(20);

    t.restart();
    rt.start();
    QMetaObject::invokeMethod(&window, "OnRefreshClicked", Qt::DirectConnection);
    const qint64 refreshCallMs = t.elapsed();
    const qint64 refreshMs = waitLoaded(8000);
    traceTimer.stop();
    Print(QStringLiteral("refresh 4000-file dir: call %1 ms + settle %2 ms").arg(refreshCallMs).arg(refreshMs));

    // 小目录（桌面）对比
    const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    window.OpenDirectory(desktop);
    waitLoaded(4000);
    t.restart();
    QMetaObject::invokeMethod(&window, "OnRefreshClicked", Qt::DirectConnection);
    const qint64 smallCallMs = t.elapsed();
    const qint64 smallMs = waitLoaded(4000);
    Print(QStringLiteral("refresh desktop: call %1 ms + settle %2 ms").arg(smallCallMs).arg(smallMs));
    return 0;
}


#ifdef Q_OS_WIN
#  include <windows.h>
static double ProcessCpuMs()
{
    FILETIME createTime, exitTime, kernelTime, userTime;
    if (!::GetProcessTimes(::GetCurrentProcess(), &createTime, &exitTime, &kernelTime, &userTime))
        return 0.0;
    ULARGE_INTEGER k, u;
    k.LowPart = kernelTime.dwLowDateTime;  k.HighPart = kernelTime.dwHighDateTime;
    u.LowPart = userTime.dwLowDateTime;    u.HighPart = userTime.dwHighDateTime;
    return static_cast<double>(k.QuadPart + u.QuadPart) / 10000.0;
}
#else
static double ProcessCpuMs() { return 0.0; }
#endif

/*!
 * \brief 多线程压缩/解压能力评估探针（只读实测，不改产品行为）
 */
int RunSpeedProbe()
{
    const QString library = Bootstrap::EnsureSevenZipLibrary();
    if (library.isEmpty())
        return Fail(QStringLiteral("无法准备 7z.dll"));

    bit7z::Bit7zLibrary lib{ Utf8(library) };
    QTemporaryDir temp;

    // 生成文本类数据：4 个 4MB 文件，约 50% 可压缩
    static const char* kWords[] = {
        "alpha","bravo","charlie","delta","echo","foxtrot","golf","hotel","india","juliet",
        "kilo","lima","mike","november","oscar","papa","quebec","romeo","sierra","tango",
        "uniform","victor","whiskey","xray","yankee","zulu","packet","stream","buffer","header"
    };
    const QString srcDir = temp.filePath(QStringLiteral("src"));
    QDir().mkpath(srcDir);
    for (int f = 0; f < 4; ++f)
    {
        QByteArray text;
        text.reserve(4 * 1024 * 1024 + 64);
        QRandomGenerator rng(1000 + f);
        while (text.size() < 4 * 1024 * 1024)
        {
            text += kWords[rng.bounded(30)];
            text += (rng.bounded(10) == 0) ? '\n' : ' ';
        }
        WriteFile(srcDir + QStringLiteral("/part_%1.txt").arg(f), text);
    }

    const uint32_t cores = std::thread::hardware_concurrency();
    Print(QStringLiteral("CPU cores: %1, source: 16 MB text\n").arg(cores));
    Print(QStringLiteral("%1  %2  %3  %4  %5  %6  %7")
              .arg(QStringLiteral("fmt").leftJustified(4))
              .arg(QStringLiteral("threads").leftJustified(8))
              .arg(QStringLiteral("comp_wall").leftJustified(10))
              .arg(QStringLiteral("comp_cpu").leftJustified(9))
              .arg(QStringLiteral("extr_wall").leftJustified(10))
              .arg(QStringLiteral("extr_cpu").leftJustified(9))
              .arg(QStringLiteral("out_size")));

    const QList<QPair<QString, const bit7z::BitInOutFormat*>> formats = {
        { QStringLiteral("7z"),  &bit7z::BitFormat::SevenZip },
        { QStringLiteral("zip"), &bit7z::BitFormat::Zip }
    };
    const QList<uint32_t> threadCases = { 1, cores };

    for (const auto& fmt : formats)
    {
        for (const uint32_t threads : threadCases)
        {
            const QString outPath = temp.filePath(QStringLiteral("out_%1_%2.%1").arg(fmt.first).arg(threads));
            const QString extractDir = temp.filePath(QStringLiteral("x_%1_%2").arg(fmt.first).arg(threads));

            double wall = 0, cpu = 0;
            qint64 outSize = 0;
            try
            {
                bit7z::BitFileCompressor compressor{ lib, *fmt.second };
                compressor.setThreadsCount(threads);
                const double c0 = ProcessCpuMs();
                QElapsedTimer t; t.start();
                compressor.compress(std::vector<std::string>{ Utf8(srcDir) }, Utf8(outPath));
                wall = t.elapsed();
                cpu = ProcessCpuMs() - c0;
                outSize = QFileInfo(outPath).size();
            }
            catch (const std::exception& ex)
            {
                Print(QStringLiteral("  %1 threads=%2 compress FAIL: %3")
                          .arg(fmt.first).arg(threads).arg(QString::fromUtf8(ex.what())));
                continue;
            }

            double eWall = 0, eCpu = 0;
            try
            {
                bit7z::BitFileExtractor extractor{ lib, bit7z::BitFormat::Auto };
                const double c0 = ProcessCpuMs();
                QElapsedTimer t; t.start();
                extractor.extract(Utf8(outPath), Utf8(extractDir));
                eWall = t.elapsed();
                eCpu = ProcessCpuMs() - c0;
            }
            catch (const std::exception& ex)
            {
                Print(QStringLiteral("  %1 threads=%2 extract FAIL: %3")
                          .arg(fmt.first).arg(threads).arg(QString::fromUtf8(ex.what())));
                continue;
            }

            Print(QStringLiteral("%1  %2  %3  %4  %5  %6  %7")
                      .arg(fmt.first.leftJustified(4))
                      .arg(QString::number(threads).leftJustified(8))
                      .arg((QString::number(wall, 'f', 0) + QStringLiteral(" ms")).leftJustified(10))
                      .arg((QString::number(cpu, 'f', 0) + QStringLiteral(" ms")).leftJustified(9))
                      .arg((QString::number(eWall, 'f', 0) + QStringLiteral(" ms")).leftJustified(10))
                      .arg((QString::number(eCpu, 'f', 0) + QStringLiteral(" ms")).leftJustified(9))
                      .arg(Format::Bytes(outSize)));
        }
    }
    return 0;
}

int RunUiProbe(const QString& outDir)
{
    QDir().mkpath(outDir);

    auto settle = [](int ms) {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < ms)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
    };

    // 用一个临时目录当起始目录，放一个 .fwpkg 与普通文件，方便核对压缩包图标
    QTemporaryDir probeDir;
    if (probeDir.isValid())
    {
        WriteFile(probeDir.filePath(QStringLiteral("示例包.fwpkg")), QByteArray(4096, 'x'));
        WriteFile(probeDir.filePath(QStringLiteral("说明.txt")), QByteArray("hello"));
        QDir(probeDir.path()).mkdir(QStringLiteral("资料"));
    }

    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       AppConfig::Instance().company, AppConfig::Instance().productName);
    const QString savedLastPath = settings.value(QStringLiteral("ui/lastPath")).toString();
    if (probeDir.isValid())
        settings.setValue(QStringLiteral("ui/lastPath"), probeDir.path());

    MainWindow window;
    window.resize(1100, 680);
    window.show();
    settle(900);
    if (!window.grab().save(outDir + QStringLiteral("/01_main.png")))
        return Fail(QStringLiteral("主窗口截图失败"));
    Print(QStringLiteral("[ OK ] 01_main.png"));

    // ---------------------------------------------------------------- 隐藏指令
    {
        const AppConfig& cfg = AppConfig::Instance();
        auto openAndSubmit = [&window](const QString& text) {
            window.OpenCommandInput();
            auto* edit = window.findChild<QLineEdit*>(QStringLiteral("CommandEdit"));
            if (!edit || !edit->isVisible())
                return false;
            edit->setText(text);
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QCoreApplication::sendEvent(edit, &enter);
            return true;
        };

        // 快捷键唤出：发真实按键事件，验证 QShortcut 生效
        bool hotkeyOk = false;
        {
            QKeyEvent hotkey(QEvent::KeyPress, Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier, QString());
            QCoreApplication::sendEvent(&window, &hotkey);
            auto* edit = window.findChild<QLineEdit*>(QStringLiteral("CommandEdit"));
            hotkeyOk = (edit && edit->isVisible());
            if (hotkeyOk)
            {
                QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                QCoreApplication::sendEvent(edit, &esc);
            }
        }
        Print(hotkeyOk ? QStringLiteral("[ OK ] Ctrl+Shift+G opens command input")
                       : QStringLiteral("[FAIL] Ctrl+Shift+G opens command input"));

        // 持久化形态可能是任意一个，先归位到定制版再测
        if (cfg.IsGeneral())
            openAndSubmit(cfg.lockKeyword);
        const bool startCustom = !cfg.IsGeneral();

        const bool sentUnlock = openAndSubmit(cfg.unlockKeyword);
        const bool unlocked = cfg.IsGeneral();
        const bool sentLock = openAndSubmit(cfg.lockKeyword);
        const bool locked = !cfg.IsGeneral();

        // 无效指令：不切换形态，弹层保持并提示；随后 Esc 关闭
        openAndSubmit(QStringLiteral("xyz"));
        const bool stillCustom = !cfg.IsGeneral();
        if (auto* edit = window.findChild<QLineEdit*>(QStringLiteral("CommandEdit")))
        {
            QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QCoreApplication::sendEvent(edit, &esc);
        }

        const bool ok = startCustom && sentUnlock && unlocked && sentLock && locked && stillCustom;
        Print(ok ? QStringLiteral("[ OK ] hidden command (%1 / %2)")
                       .arg(cfg.unlockKeyword, cfg.lockKeyword)
                 : QStringLiteral("[FAIL] hidden command start=%1 sent=%2/%3 unlocked=%4 locked=%5 stillCustom=%6")
                       .arg(startCustom).arg(sentUnlock).arg(sentLock).arg(unlocked).arg(locked).arg(stillCustom));
    }

    const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);

    {
        CompressDlg dlg(&window);
        dlg.SetSources(QStringList{ desktop });
        dlg.show();
        settle(250);
        dlg.grab().save(outDir + QStringLiteral("/02_compress.png"));
        Print(QStringLiteral("[ OK ] 02_compress.png"));
    }

    {
        ExtractDlg dlg(&window);
        dlg.SetArchivePath(desktop + QStringLiteral("/demo.zip"));
        dlg.show();
        settle(250);
        dlg.grab().save(outDir + QStringLiteral("/03_extract.png"));
        Print(QStringLiteral("[ OK ] 03_extract.png"));
    }

    {
        SevenZipCoreExecDlg dlg(&window);
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Compress;
        task.archivePath = desktop + QStringLiteral("/备份 2026.zip");
        dlg.BeginTask(task);
        TaskProgressInfo info;
        info.total = 512LL * 1024 * 1024;
        info.processed = 218LL * 1024 * 1024;
        info.percent = 42;
        info.speed = 42.0 * 1024 * 1024;
        info.elapsedMs = 5200;
        info.remainingMs = 7000;
        info.outputBytes = 96LL * 1024 * 1024;
        info.currentFile = QStringLiteral("资料/项目文档/设计方案 v3.docx");
        dlg.ApplyProgress(info);
        dlg.show();
        settle(250);
        dlg.grab().save(outDir + QStringLiteral("/04_progress.png"));
        Print(QStringLiteral("[ OK ] 04_progress.png"));
    }

    {
        ArchiverInfoDlg dlg(&window);
        dlg.SetArchive(desktop + QStringLiteral("/demo.zip"));
        TaskResultInfo result;
        result.success = true;
        result.archivePath = desktop + QStringLiteral("/demo.zip");
        result.metaText = QStringLiteral("Archive properties\n  Items count: 4\n  Folders count: 1\n  Files count: 3\n  Size: 5242880\n  Packed size: 1048576\n");
        result.itemInfos = QStringList{
            QStringLiteral("Item index: 0\nName: docs\nPath: docs/\nIsDir: true\nSize: 0\nPacked size: 0\nCRC: 0"),
            QStringLiteral("Item index: 1\nName: readme.txt\nPath: docs/readme.txt\nIsDir: false\nSize: 2048\nPacked size: 512\nCRC: 1234567"),
            QStringLiteral("Item index: 2\nName: 方案.docx\nPath: docs/方案.docx\nIsDir: false\nSize: 5240832\nPacked size: 1048064\nCRC: 7654321"),
            QStringLiteral("Item index: 3\nName: logo.png\nPath: logo.png\nIsDir: false\nSize: 1024\nPacked size: 512\nCRC: 998877")
        };
        dlg.SetResult(result);
        dlg.show();
        settle(250);
        dlg.grab().save(outDir + QStringLiteral("/05_info.png"));
        Print(QStringLiteral("[ OK ] 05_info.png"));
    }

    // ---------------------------------------------------------------- 大目录加载遮罩
    {
        QTemporaryDir bigDir;
        const int kFileCount = 8000;
        for (int i = 0; i < kFileCount && bigDir.isValid(); ++i)
        {
            QFile file(bigDir.filePath(QStringLiteral("file_%1.txt").arg(i, 5, 10, QLatin1Char('0'))));
            if (file.open(QIODevice::WriteOnly))
                file.close();
        }

        bool overlaySeen = false;
        bool shotSaved = false;
        qint64 navigateMs = -1;

        window.OpenDirectory(bigDir.path());
        QElapsedTimer loadTimer;
        loadTimer.start();

        auto* overlay = window.findChild<QWidget*>(QStringLiteral("LoadingOverlay"));
        while (loadTimer.elapsed() < 8000)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            if (overlay && overlay->isVisible())
            {
                overlaySeen = true;
                if (!shotSaved)
                {
                    overlay->grab().save(outDir + QStringLiteral("/08_loading.png"));
                    shotSaved = true;
                }
            }
            if (overlaySeen && (!overlay || !overlay->isVisible()))
                break;
            if (!overlaySeen && loadTimer.elapsed() > 2500)
                break;
        }
        navigateMs = loadTimer.elapsed();

        Print(overlaySeen ? QStringLiteral("[ OK ] loading overlay shown for %1 files (%2 ms)")
                                .arg(kFileCount).arg(navigateMs)
                          : QStringLiteral("[FAIL] loading overlay not shown (%1 ms)").arg(navigateMs));

        window.OpenDirectory(QDir::homePath());
        settle(250);

        // ------------------------------------------------------------ 后台运行后恢复进度窗口
        {
            // 造一个"压起来慢"的源（随机数据不可压缩），确保任务有足够时间处于进行中
            QTemporaryDir slowSrc;
            if (slowSrc.isValid())
            {
                QByteArray blob(2 * 1024 * 1024, Qt::Uninitialized);
                for (int i = 0; i < blob.size(); i += 4)
                {
                    const quint32 v = QRandomGenerator::global()->generate();
                    memcpy(blob.data() + i, &v, 4);
                }
                for (int i = 0; i < 8; ++i)
                    WriteFile(slowSrc.filePath(QStringLiteral("chunk_%1.bin").arg(i)), blob);
            }

            ArchiveTask bgTask;
            bgTask.kind = ArchiveTask::Kind::Compress;
            bgTask.sources = QStringList{ slowSrc.path() };
            bgTask.archivePath = bigDir.path() + QStringLiteral("/bg_out.zip");
            bgTask.formatKey = QStringLiteral("zip");
            bgTask.threads = 4;
            ArchiveService::Instance().Start(bgTask);

            // 任务刚投递时必然在进行中；模拟"点击状态栏进度条"这一用户入口（不依赖计时，避免任务过快跑完误判）
            const bool busyMidTask = ArchiveService::Instance().IsBusy();
            auto clickStatusBar = [&window] {
                if (auto* bar = window.findChild<QProgressBar*>(QStringLiteral("StatusProgress")))
                {
                    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(4, 4), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(bar, &release);
                }
            };
            clickStatusBar();

            auto* dlg = window.findChild<SevenZipCoreExecDlg*>();
            const bool restored = dlg && dlg->isVisible();
            Print((busyMidTask && restored) ? QStringLiteral("[ OK ] progress dialog can be restored from background")
                                            : QStringLiteral("[FAIL] progress dialog restore (busy=%1 visible=%2)")
                                                  .arg(busyMidTask).arg(dlg ? dlg->isVisible() : false));

            // 点"后台运行" → 状态栏提示后台 → 再点状态栏进度条恢复 → 状态栏文案应复位为"正在压缩…"
            auto* statusLabel = window.findChild<QLabel*>(QStringLiteral("StatusStrong"));
            auto* bgButton = dlg ? dlg->findChild<QPushButton*>(QStringLiteral("BackgroundButton")) : nullptr;
            if (dlg && bgButton && statusLabel)
            {
                bgButton->click();
                const bool hiddenOk = !dlg->isVisible();
                const QString bgText = statusLabel->text();

                clickStatusBar();
                const bool reshown = dlg->isVisible();
                const QString restoredText = statusLabel->text();
                const bool textOk = hiddenOk && reshown &&
                                    bgText.contains(QStringLiteral("后台")) &&
                                    restoredText.contains(QStringLiteral("正在")) &&
                                    !restoredText.contains(QStringLiteral("后台"));
                Print(textOk ? QStringLiteral("[ OK ] status hint resets after restoring from background (%1)")
                                   .arg(restoredText)
                             : QStringLiteral("[FAIL] status hint after restore: hidden=%1 reshown=%2 text='%3'")
                                   .arg(hiddenOk).arg(reshown).arg(restoredText));
            }
            else
            {
                Print(QStringLiteral("[FAIL] background button / status label not found"));
            }

            ArchiveService::Instance().Cancel();
            QElapsedTimer waitEnd;
            waitEnd.start();
            while (ArchiveService::Instance().IsBusy() && waitEnd.elapsed() < 15000)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            if (dlg)
                dlg->hide();
        }
    }

    // ---------------------------------------------------------------- 默认形态 & 多选压缩
    {
        const QString defaultMode = AppConfig::Instance().defaultEdition;
        Print(QStringLiteral("[ %1 ] default edition = %2")
                  .arg(defaultMode.compare(QStringLiteral("custom"), Qt::CaseInsensitive) == 0
                           ? QStringLiteral("INFO") : QStringLiteral("OK"))
                  .arg(defaultMode));

        QTemporaryDir multiDir;
        WriteFile(multiDir.filePath(QStringLiteral("one.txt")), QByteArray("1"));
        WriteFile(multiDir.filePath(QStringLiteral("two.txt")), QByteArray("2"));

        CompressDlg dlg(&window);
        dlg.SetSources(QStringList{ multiDir.filePath(QStringLiteral("one.txt")),
                                    multiDir.filePath(QStringLiteral("two.txt")) });
        const ArchiveTask task = dlg.Task();
        const QString folderName = QFileInfo(multiDir.path()).fileName();
        const bool ok = task.sources.size() == 2 &&
                        QFileInfo(task.archivePath).fileName().startsWith(folderName);
        Print(ok ? QStringLiteral("[ OK ] multi-select compress dialog (2 sources -> %1)")
                       .arg(QFileInfo(task.archivePath).fileName())
                 : QStringLiteral("[FAIL] multi-select compress dialog: sources=%1 archive=%2")
                       .arg(task.sources.size()).arg(task.archivePath));
        dlg.show();
        settle(200);

        // 通用版线程数下拉
        AppConfig::Instance().SetEdition(Edition::General);
        CompressDlg genDlg(&window);
        genDlg.SetSources(QStringList{ multiDir.filePath(QStringLiteral("one.txt")) });
        genDlg.show();
        settle(150);
        auto* threadCombo = genDlg.findChild<QComboBox*>(QStringLiteral("ThreadCombo"));
        auto* formatCombo = genDlg.findChild<QComboBox*>();
        const bool threadOk = threadCombo && threadCombo->isVisible() &&
                              threadCombo->currentData().toInt() >= 0 &&
                              genDlg.Task().threads == threadCombo->currentData().toInt();
        const bool formatVisible = formatCombo && formatCombo->isVisible();
        Print(threadOk ? QStringLiteral("[ OK ] general dialog exposes thread selector (items=%1, current=%2)")
                             .arg(threadCombo->count()).arg(threadCombo->currentText())
                       : QStringLiteral("[FAIL] general thread selector"));
        Q_UNUSED(formatVisible)
        genDlg.grab().save(outDir + QStringLiteral("/10_compress_general.png"));
        genDlg.close();
        dlg.grab().save(outDir + QStringLiteral("/09_compress_multi.png"));
        dlg.close();
    }

    // 指令输入条截图
    {
        window.OpenCommandInput();
        auto* edit = window.findChild<QLineEdit*>(QStringLiteral("CommandEdit"));
        if (edit)
            edit->setText(QStringLiteral("gen"));
        settle(150);
        if (auto* popup = window.findChild<QWidget*>(QStringLiteral("CommandPopup")))
        {
            popup->grab().save(outDir + QStringLiteral("/07_command.png"));
            Print(QStringLiteral("[ OK ] 07_command.png"));
        }
        if (edit)
        {
            QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QCoreApplication::sendEvent(edit, &esc);
        }
    }

    // 图标大图预览：确认自绘图标在各尺寸下完整、清晰
    {
        QPixmap sheet(460, 112);
        sheet.fill(Qt::white);
        QPainter painter(&sheet);
        int x = 14;
        for (const int size : { 16, 20, 24, 32, 48, 64 })
        {
            const QPixmap glyph = Icons::Pixmap(Icons::Glyph::Archive, Theme::Accent(), size, 1.0);
            painter.drawPixmap(x, 24, glyph);
            x += size + 18;
        }
        painter.end();
        sheet.save(outDir + QStringLiteral("/06_icons.png"));
        Print(QStringLiteral("[ OK ] 06_icons.png"));
    }

    settings.setValue(QStringLiteral("ui/lastPath"), savedLastPath);

    Print(QStringLiteral("UI PROBE DONE"));
    return 0;
}

} // namespace

int main(int argc, char* argv[])
{
    Bootstrap::AttachParentConsole();

    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);

    AppConfig::Load();
    const AppConfig& config = AppConfig::Instance();
    QApplication::setApplicationName(config.productName);
    QApplication::setApplicationVersion(config.version);
    QApplication::setOrganizationName(config.company);

    Theme::ApplyApplicationStyle();

    const QStringList args = QCoreApplication::arguments();

    // ------------------------------------------------------------- CLI 分支
    if (args.contains(QStringLiteral("--selftest")))
        return RunSelfTest();

    if (args.contains(QStringLiteral("--unicode-probe")))
        return RunUnicodeProbe();

    if (args.contains(QStringLiteral("--refresh-probe")))
        return RunRefreshProbe();

    if (args.contains(QStringLiteral("--speed-probe")))
        return RunSpeedProbe();

    if (args.indexOf(QStringLiteral("--uiprobe")) > 0)
    {
        const int index = args.indexOf(QStringLiteral("--uiprobe"));
        const QString outDir = (index + 1 < args.size()) ? args.at(index + 1)
                                                         : QDir::tempPath() + QStringLiteral("/ea_uiprobe");
        return RunUiProbe(outDir);
    }

    if (args.indexOf(QStringLiteral("--compress")) > 0)
    {
        const int index = args.indexOf(QStringLiteral("--compress"));
        if (index + 2 >= args.size())
            return Fail(QStringLiteral("用法: --compress <out.zip> <paths...>"));
        return RunCompressCli(args.at(index + 1), args.mid(index + 2));
    }

    if (args.indexOf(QStringLiteral("--extract")) > 0)
    {
        const int index = args.indexOf(QStringLiteral("--extract"));
        if (index + 2 >= args.size())
            return Fail(QStringLiteral("用法: --extract <archive> <outDir>"));
        return RunExtractCli(args.at(index + 1), args.at(index + 2));
    }

    if (args.contains(QStringLiteral("--version")))
    {
        Print(QStringLiteral("%1 %2").arg(config.productName, config.version));
        return 0;
    }

    // ------------------------------------------------------------- GUI 分支
    MainWindow window;
    window.show();

    QStringList incoming;
    for (int i = 1; i < args.size(); ++i)
    {
        const QString arg = args.at(i);
        if (!arg.startsWith(QLatin1Char('-')))
            incoming << QDir::fromNativeSeparators(arg);
    }
    if (!incoming.isEmpty())
    {
        const QStringList paths = incoming;
        QTimer::singleShot(120, &window, [&window, paths] { window.OpenPaths(paths); });
    }

    return QApplication::exec();
}
