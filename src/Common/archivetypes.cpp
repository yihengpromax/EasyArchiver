#include "archivetypes.h"

#include <QFileInfo>

namespace {

const QList<ArchiveFormatEntry>& Table()
{
    static const QList<ArchiveFormatEntry> s_table = {
        { QStringLiteral("zip"),  QStringLiteral("ZIP"),   QStringLiteral("zip"),  true  },
        { QStringLiteral("7z"),   QStringLiteral("7Z"),    QStringLiteral("7z"),   true  },
        { QStringLiteral("tar"),  QStringLiteral("TAR"),   QStringLiteral("tar"),  true  },
        { QStringLiteral("gz"),   QStringLiteral("GZIP"),  QStringLiteral("gz"),   true  },
        { QStringLiteral("bz2"),  QStringLiteral("BZIP2"), QStringLiteral("bz2"),  true  },
        { QStringLiteral("xz"),   QStringLiteral("XZ"),    QStringLiteral("xz"),   true  },
        { QStringLiteral("wim"),  QStringLiteral("WIM"),   QStringLiteral("wim"),  false },
        { QStringLiteral("rar"),  QStringLiteral("RAR"),   QStringLiteral("rar"),  false },
        { QStringLiteral("cab"),  QStringLiteral("CAB"),   QStringLiteral("cab"),  false },
        { QStringLiteral("iso"),  QStringLiteral("ISO"),   QStringLiteral("iso"),  false },
        { QStringLiteral("arj"),  QStringLiteral("ARJ"),   QStringLiteral("arj"),  false },
        { QStringLiteral("lzh"),  QStringLiteral("LZH"),   QStringLiteral("lzh"),  false },
    };
    return s_table;
}

const ArchiveFormatEntry* Find(const QString& key)
{
    const QString k = key.trimmed().toLower();
    for (const ArchiveFormatEntry& e : Table())
    {
        if (e.key == k)
            return &e;
    }
    return nullptr;
}

} // namespace

namespace ArchiveTypes {

const QList<ArchiveFormatEntry>& All()
{
    return Table();
}

bool IsCreatable(const QString& key)
{
    const ArchiveFormatEntry* e = Find(key);
    return e != nullptr && e->creatable;
}

bool IsKnownExtension(const QString& suffixWithoutDot)
{
    const QString s = suffixWithoutDot.trimmed().toLower();

    // 常见复合后缀 -> 主格式
    static const QStringList kCompound = {
        QStringLiteral("tgz"), QStringLiteral("tbz"), QStringLiteral("tbz2"),
        QStringLiteral("txz"), QStringLiteral("tar.gz"), QStringLiteral("tar.bz2"),
        QStringLiteral("tar.xz"), QStringLiteral("zipx"), QStringLiteral("7z.001")
    };
    if (kCompound.contains(s))
        return true;

    for (const ArchiveFormatEntry& e : Table())
    {
        if (e.extension == s)
            return true;
    }
    return false;
}

QStringList KnownExtensions()
{
    QStringList list;
    for (const ArchiveFormatEntry& e : Table())
        list << e.extension;

    list << QStringLiteral("tgz") << QStringLiteral("tbz") << QStringLiteral("tbz2")
         << QStringLiteral("txz") << QStringLiteral("zipx");
    list.removeDuplicates();
    return list;
}

QStringList CreatableKeys()
{
    QStringList list;
    for (const ArchiveFormatEntry& e : Table())
    {
        if (e.creatable)
            list << e.key;
    }
    return list;
}

const bit7z::BitInOutFormat& InOutFormat(const QString& key)
{
    const QString k = key.trimmed().toLower();

    if (k == QLatin1String("7z"))  return bit7z::BitFormat::SevenZip;
    if (k == QLatin1String("tar")) return bit7z::BitFormat::Tar;
    if (k == QLatin1String("gz"))  return bit7z::BitFormat::GZip;
    if (k == QLatin1String("bz2")) return bit7z::BitFormat::BZip2;
    if (k == QLatin1String("xz"))  return bit7z::BitFormat::Xz;

    return bit7z::BitFormat::Zip;
}

QString ExtensionFor(const QString& key)
{
    const ArchiveFormatEntry* e = Find(key);
    return e ? e->extension : QStringLiteral("zip");
}

QString LabelFor(const QString& key)
{
    const ArchiveFormatEntry* e = Find(key);
    return e ? e->label : QStringLiteral("ZIP");
}

QString KeyForExtension(const QString& suffixWithoutDot)
{
    const QString s = suffixWithoutDot.trimmed().toLower();
    for (const ArchiveFormatEntry& e : Table())
    {
        if (e.extension == s)
            return e.key;
    }

    if (s == QLatin1String("tgz") || s == QLatin1String("tar.gz"))  return QStringLiteral("gz");
    if (s == QLatin1String("tbz") || s == QLatin1String("tbz2"))    return QStringLiteral("bz2");
    if (s == QLatin1String("txz") || s == QLatin1String("tar.xz"))  return QStringLiteral("xz");
    return QStringLiteral("zip");
}

QString BaseNameOfArchive(const QString& archivePath)
{
    const QFileInfo fi(archivePath);
    QString name = fi.completeBaseName();       // a.tar.gz -> a.tar
    if (name.endsWith(QStringLiteral(".tar"), Qt::CaseInsensitive))
        name.chop(4);
    return name.isEmpty() ? fi.fileName() : name;
}

} // namespace ArchiveTypes
