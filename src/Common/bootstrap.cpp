#include "bootstrap.h"
#include "appconfig.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <cstdio>
#endif

namespace {

QString FindBesideExe()
{
    const QString dir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        dir + QStringLiteral("/7z.dll"),
        dir + QStringLiteral("/bin/7z.dll"),
        dir + QStringLiteral("/lib/7z.dll")
    };
    for (const QString& path : candidates)
    {
        if (QFileInfo::exists(path))
            return QDir::toNativeSeparators(path);
    }
    return {};
}

QString ExtractEmbeddedLibrary()
{
    QFile res(QStringLiteral(":/bin/7z.dll"));
    if (!res.open(QIODevice::ReadOnly))
        return {};

    const QByteArray blob = res.readAll();
    if (blob.isEmpty())
        return {};

    // 以内容哈希命名：升级 exe 自动换新文件，不会残留旧版本
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(blob, QCryptographicHash::Sha1).toHex().left(16));

    QString dir = AppConfig::Instance().AppDataDir();
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir().mkpath(dir);

    const QString target = QDir(dir).filePath(QStringLiteral("7z-%1.dll").arg(hash));
    if (QFileInfo::exists(target) && QFileInfo(target).size() == blob.size())
        return QDir::toNativeSeparators(target);

    // 先写临时文件再改名，避免半截文件被复用
    const QString temp = target + QStringLiteral(".tmp");
    QFile out(temp);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    const qint64 written = out.write(blob);
    out.flush();
    out.close();
    if (written != blob.size())
    {
        QFile::remove(temp);
        return {};
    }

    QFile::remove(target);
    if (!QFile::rename(temp, target))
    {
        QFile::remove(temp);
        return {};
    }
    return QDir::toNativeSeparators(target);
}

} // namespace

namespace Bootstrap {

QString EnsureSevenZipLibrary()
{
    // 1) 外部同名文件优先（现场可替换 7-Zip 版本）
    const QString beside = FindBesideExe();
    if (!beside.isEmpty())
        return beside;

    // 2) 资源内嵌，释放到用户数据目录
    static QString s_cached;
    if (!s_cached.isEmpty() && QFileInfo::exists(s_cached))
        return s_cached;

    s_cached = ExtractEmbeddedLibrary();
    return s_cached;
}

void AttachParentConsole()
{
#ifdef Q_OS_WIN
    // 已经被重定向到文件/管道时保持原样，只有完全没有输出句柄才回挂父控制台
    const HANDLE out = ::GetStdHandle(STD_OUTPUT_HANDLE);
    const bool hasOutput = (out != nullptr && out != INVALID_HANDLE_VALUE &&
                            ::GetFileType(out) != FILE_TYPE_UNKNOWN);

    if (!hasOutput && ::AttachConsole(ATTACH_PARENT_PROCESS))
    {
        FILE* dummy = nullptr;
        freopen_s(&dummy, "CONOUT$", "w", stdout);
        freopen_s(&dummy, "CONOUT$", "w", stderr);
        freopen_s(&dummy, "CONIN$", "r", stdin);
    }
#endif
}

} // namespace Bootstrap
