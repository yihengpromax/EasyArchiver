#ifndef ARCHIVESERVICE_H
#define ARCHIVESERVICE_H

#include "archivetask.h"

#include <QObject>
#include <QQueue>
#include <QString>
#include <QThread>

class SevenZipCoreExecWorker;

/*!
 * \brief 压缩/解压任务调度器
 *
 * 界面线程只负责投递任务与展示进度，真正的 7-Zip 调用全部在 worker 线程完成，
 * 任务串行执行（CEasyArchiver 是单例，内部处理器不可并发使用）。
 */
class ArchiveService : public QObject
{
    Q_OBJECT

public:
    static ArchiveService& Instance();

    bool IsBusy() const { return m_busy; }
    int  PendingCount() const { return m_queue.size(); }

    //! 投递任务；正在执行时任务会排队，返回 false 仅表示"已排队"
    bool Start(const ArchiveTask& task);
    void Cancel();

signals:
    void TaskStartedWithTask(const ArchiveTask& task);
    void ProgressChanged(const TaskProgressInfo& info);
    void Finished(const TaskResultInfo& result);
    void LogMessage(const QString& line);

    //! 内部：投递到 worker 线程
    void SubmitTask(const ArchiveTask& task);

private slots:
    void OnWorkerFinished(const TaskResultInfo& result);

private:
    ArchiveService();
    ~ArchiveService() override;
    void DispatchNext();

private:
    QThread*                 m_thread = nullptr;
    SevenZipCoreExecWorker*  m_worker = nullptr;
    QQueue<ArchiveTask>      m_queue;
    bool                     m_busy = false;
};

#endif // ARCHIVESERVICE_H
