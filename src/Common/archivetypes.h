#ifndef ARCHIVETYPES_H
#define ARCHIVETYPES_H

#include <QList>
#include <QString>
#include <QStringList>

#include "bitformat.hpp"

/*!
 * \brief 压缩格式描述
 */
struct ArchiveFormatEntry
{
    QString key;        // 内部键：zip / 7z / tar ...
    QString label;      // 界面显示：ZIP / 7Z ...
    QString extension;  // 后缀（不含点）：zip / 7z
    bool    creatable;  // 是否可用于创建
};

/*!
 * \brief bit7z 格式映射与后缀识别
 */
namespace ArchiveTypes
{
    const QList<ArchiveFormatEntry>& All();

    bool IsCreatable(const QString& key);
    bool IsKnownExtension(const QString& suffixWithoutDot);
    QStringList KnownExtensions();     // 全部可识别的后缀（不含点）
    QStringList CreatableKeys();

    const bit7z::BitInOutFormat& InOutFormat(const QString& key); // 不可创建时回退 zip
    QString ExtensionFor(const QString& key);
    QString LabelFor(const QString& key);
    QString KeyForExtension(const QString& suffixWithoutDot);

    // 压缩包内文件名 → 建议的解压目录名（去掉后缀）
    QString BaseNameOfArchive(const QString& archivePath);
}

#endif // ARCHIVETYPES_H
