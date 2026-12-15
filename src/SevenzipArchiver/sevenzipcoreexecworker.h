#ifndef SEVENZIPCOREEXECWORKER_H
#define SEVENZIPCOREEXECWORKER_H

#include "archivetask.h"

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>

#include <atomic>

class CEasyArchiver;

/*!
 * \brief 压缩/解压执行器（运行在独立线程）
 *
 * 所有对 CEasyArchiver 的调用都只发生在该对象所在线程，保证单例不被并发访问。
 */
class SevenZipCoreExecWorker : public QObject
{
    Q_OBJECT

public:
    explicit SevenZipCoreExecWorker(QObject* parent = nullptr);
    ~SevenZipCoreExecWorker() override;

    void RequestCancel();
    bool IsCancelRequested() const;

public slots:
    void Run(const ArchiveTask& task);

signals:
    void ProgressChanged(const TaskProgressInfo& info);
    void Finished(const TaskResultInfo& result);
    void LogMessage(const QString& line);

private:
    CEasyArchiver* Archiver();

    void DoCompress(const ArchiveTask& task, TaskResultInfo& result);
    void DoExtract(const ArchiveTask& task, TaskResultInfo& result);
    void DoRead(const ArchiveTask& task, TaskResultInfo& result, bool fillItems);

    qint64 SourceSize(const QStringList& sources, int* fileCount);
    void   PublishProgress(bool force);
    static bool MergeTree(const QString& sourceDir, const QString& targetDir,
                          OverwritePolicy policy, const std::atomic<bool>* cancelFlag,
                          QString* error, int* moved, int* skipped);
    static QString MakeStagingDir(const QString& baseDir);
    static QString UniquePath(const QString& path);
    static bool RemoveTree(const QString& path);

private:
    std::atomic<bool> m_cancel{ false };
    CEasyArchiver*    m_pArchiver = nullptr;
    QElapsedTimer     m_timer;

    qint64  m_total = 0;
    qint64  m_processed = 0;
    qint64  m_lastEmitMs = -1;
    QString m_currentFile;
    QString m_watchFile;      // 用于实时显示输出体积（压缩包）
};

#endif // SEVENZIPCOREEXECWORKER_H
