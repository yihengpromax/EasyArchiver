#ifndef ARCHIVETASK_H
#define ARCHIVETASK_H

#include <QMetaType>
#include <QString>
#include <QStringList>

/*!
 * \brief 解压时同名文件的处理策略
 */
enum class OverwritePolicy
{
    Overwrite,  // 覆盖
    Skip,       // 跳过
    Rename      // 保留两者（自动改名）
};

/*!
 * \brief 一次压缩/解压任务
 */
struct ArchiveTask
{
    enum class Kind
    {
        Compress,   // 压缩到指定压缩包
        Extract,    // 解压到指定目录
        Test,       // 读取结构做可用性校验
        Info        // 读取压缩包信息
    };

    Kind        kind = Kind::Compress;
    QStringList sources;        // 压缩源（文件/文件夹绝对路径）
    QString     archivePath;    // 目标压缩包 / 源压缩包
    QString     outDir;         // 解压目标目录
    QString     password;       // 密码（可空）
    QString     formatKey = QStringLiteral("zip");
    int         level = 5;      // 0-9
    int         threads = 0;    // 压缩线程数：0 = 自动（配置/逻辑核数），1 = 单线程
    bool        append = false; // 追加到已有压缩包
    bool        createSubfolder = false;
    bool        openAfter = false;  // 完成后打开输出位置
    OverwritePolicy overwritePolicy = OverwritePolicy::Overwrite;
};

/*!
 * \brief 进度快照
 */
struct TaskProgressInfo
{
    int     percent = 0;
    qint64  processed = 0;   // 已处理字节
    qint64  total = 0;       // 总字节（0 = 未知）
    qint64  outputBytes = 0; // 输出文件/压缩包大小
    double  speed = 0.0;     // 字节/秒
    qint64  elapsedMs = 0;
    qint64  remainingMs = -1;
    QString currentFile;
};

/*!
 * \brief 任务结果
 */
struct TaskResultInfo
{
    bool    success = false;
    bool    cancelled = false;
    QString error;
    QString title;
    QString archivePath;
    QString outDir;
    qint64  elapsedMs = 0;
    qint64  inputBytes = 0;
    qint64  outputBytes = 0;
    int     items = 0;
    int     folders = 0;
    QString metaText;        // ReadArchive 的元数据块
    QStringList itemInfos;   // ReadArchive 的条目明细
};

Q_DECLARE_METATYPE(ArchiveTask)
Q_DECLARE_METATYPE(TaskProgressInfo)
Q_DECLARE_METATYPE(TaskResultInfo)

#endif // ARCHIVETASK_H
