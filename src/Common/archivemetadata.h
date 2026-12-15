#ifndef ARCHIVEMETADATA_H
#define ARCHIVEMETADATA_H

#include <QString>
#include <QStringList>
#include <QVector>

/*!
 * \brief 压缩包内单个条目
 */
struct ArchiveItemInfo
{
    int     index = 0;
    QString name;
    QString extension;
    QString path;
    QString crc;
    qint64  size = 0;
    qint64  packedSize = 0;
    bool    isDir = false;
};

/*!
 * \brief 压缩包整体信息
 */
struct ArchiveMetadata
{
    int     itemsCount = 0;
    int     folders = 0;
    int     files = 0;
    qint64  size = 0;
    qint64  packedSize = 0;
    QVector<ArchiveItemInfo> itemList;
};

/*!
 * \brief 解析 CEasyArchiver::ReadArchive 输出的两段文本
 *
 * 该接口返回的是格式化文本（接口锁定，不便改动），这里做一次结构化还原。
 */
namespace ArchiveMetadataParser
{
    ArchiveMetadata Parse(const QString& metaText, const QStringList& childInfos);
}

#endif // ARCHIVEMETADATA_H
