#include "archiveservice.h"
#include "sevenzipcoreexecworker.h"

#include <QDebug>

ArchiveService& ArchiveService::Instance()
{
    static ArchiveService s_instance;
    return s_instance;
}

ArchiveService::ArchiveService()
{
    qRegisterMetaType<ArchiveTask>("ArchiveTask");
    qRegisterMetaType<TaskProgressInfo>("TaskProgressInfo");
    qRegisterMetaType<TaskResultInfo>("TaskResultInfo");

    m_thread = new QThread;
    m_thread->setObjectName(QStringLiteral("EasyArchiverWorker"));

    m_worker = new SevenZipCoreExecWorker;
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(this, &ArchiveService::SubmitTask, m_worker, &SevenZipCoreExecWorker::Run);
    connect(m_worker, &SevenZipCoreExecWorker::ProgressChanged, this, &ArchiveService::ProgressChanged);
    connect(m_worker, &SevenZipCoreExecWorker::LogMessage, this, &ArchiveService::LogMessage);
    connect(m_worker, &SevenZipCoreExecWorker::Finished, this, &ArchiveService::OnWorkerFinished);

    m_thread->start();
}

ArchiveService::~ArchiveService()
{
    if (m_thread)
    {
        m_thread->quit();
        m_thread->wait(5000);
        delete m_thread;
        m_thread = nullptr;
    }
}

bool ArchiveService::Start(const ArchiveTask& task)
{
    if (m_busy)
    {
        m_queue.enqueue(task);
        return false;
    }

    m_busy = true;
    emit TaskStartedWithTask(task);
    emit SubmitTask(task);
    return true;
}

void ArchiveService::Cancel()
{
    if (m_worker)
        m_worker->RequestCancel();

    m_queue.clear();
}

void ArchiveService::OnWorkerFinished(const TaskResultInfo& result)
{
    m_busy = false;
    emit Finished(result);
    DispatchNext();
}

void ArchiveService::DispatchNext()
{
    while (!m_queue.isEmpty())
    {
        const ArchiveTask next = m_queue.dequeue();
        m_busy = true;
        emit TaskStartedWithTask(next);
        emit SubmitTask(next);
        return;
    }
}
