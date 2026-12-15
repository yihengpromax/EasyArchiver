#include "archivemetadata.h"

namespace {

QString ValueOf(const QString& line)
{
    const int pos = line.indexOf(QLatin1Char(':'));
    return pos < 0 ? QString() : line.mid(pos + 1).trimmed();
}

bool ParseItemBlock(const QString& block, ArchiveItemInfo& item)
{
    const QStringList lines = block.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (lines.isEmpty())
        return false;

    bool any = false;
    for (const QString& raw : lines)
    {
        const QString line = raw.trimmed();
        const QString key  = line.section(QLatin1Char(':'), 0, 0).trimmed();
        const QString val  = ValueOf(line);

        if (key == QLatin1String("Item index"))       { item.index = val.toInt(); any = true; }
        else if (key == QLatin1String("Name"))        { item.name = val; }
        else if (key == QLatin1String("Extension"))   { item.extension = val; }
        else if (key == QLatin1String("Path"))        { item.path = val; any = true; }
        else if (key == QLatin1String("IsDir"))       { item.isDir = (val.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0); }
        else if (key == QLatin1String("Size"))        { item.size = val.toLongLong(); }
        else if (key == QLatin1String("Packed size")) { item.packedSize = val.toLongLong(); }
        else if (key == QLatin1String("CRC"))         { item.crc = val; }
    }

    if (item.path.isEmpty())
        item.path = item.name;

    return any;
}

} // namespace

namespace ArchiveMetadataParser {

ArchiveMetadata Parse(const QString& metaText, const QStringList& childInfos)
{
    ArchiveMetadata meta;

    const QStringList lines = metaText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& raw : lines)
    {
        const QString line = raw.trimmed();
        const QString key  = line.section(QLatin1Char(':'), 0, 0).trimmed();
        const QString val  = ValueOf(line);

        if (key == QLatin1String("Items count"))        meta.itemsCount = val.toInt();
        else if (key == QLatin1String("Folders count")) meta.folders = val.toInt();
        else if (key == QLatin1String("Files count"))   meta.files = val.toInt();
        else if (key == QLatin1String("Size"))          meta.size = val.toLongLong();
        else if (key == QLatin1String("Packed size"))   meta.packedSize = val.toLongLong();
    }

    for (const QString& block : childInfos)
    {
        ArchiveItemInfo item;
        if (ParseItemBlock(block, item))
            meta.itemList.append(item);
    }

    if (meta.itemsCount <= 0)
        meta.itemsCount = meta.itemList.size();

    if (meta.folders <= 0 && meta.files <= 0 && !meta.itemList.isEmpty())
    {
        for (const ArchiveItemInfo& it : meta.itemList)
        {
            if (it.isDir)
                ++meta.folders;
            else
                ++meta.files;
        }
    }

    return meta;
}

} // namespace ArchiveMetadataParser
