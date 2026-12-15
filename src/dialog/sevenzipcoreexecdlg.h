#ifndef SEVENZIPCOREEXECDLG_H
#define SEVENZIPCOREEXECDLG_H

#include "archivetask.h"

#include <QDialog>

class QLabel;
class QProgressBar;
class QPushButton;

/*!
 * \brief 压缩/解压进度窗口
 *
 * 无模态：可以"后台运行"，任务继续，主窗口状态栏同步显示进度。
 */
class SevenZipCoreExecDlg : public QDialog
{
    Q_OBJECT

public:
    explicit SevenZipCoreExecDlg(QWidget* parent = nullptr);
    ~SevenZipCoreExecDlg() override;

    void BeginTask(const ArchiveTask& task);
    void ApplyProgress(const TaskProgressInfo& info);
    void ApplyResult(const TaskResultInfo& result);

signals:
    void CancelRequested();
    void MovedToBackground();

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void BuildUi();
    void SetDetail(const QString& text);
    void SetError(const QString& text);

private:
    QLabel*       m_pTitle = nullptr;
    QLabel*       m_pSubtitle = nullptr;
    QLabel*       m_pPercent = nullptr;
    QLabel*       m_pCurrentFile = nullptr;
    QLabel*       m_pErrorLabel = nullptr;
    QProgressBar* m_pProgress = nullptr;
    QPushButton*  m_pBtnCancel = nullptr;
    QPushButton*  m_pBtnBackground = nullptr;

    QLabel* m_pValueElapsed = nullptr;
    QLabel* m_pValueRemaining = nullptr;
    QLabel* m_pValueCount = nullptr;
    QLabel* m_pValueSpeed = nullptr;
    QLabel* m_pValueProcessed = nullptr;
    QLabel* m_pValueTotal = nullptr;
    QLabel* m_pValueOutput = nullptr;
    QLabel* m_pValueRatio = nullptr;

    QString m_fullPath;
    bool    m_running = false;
};

#endif // SEVENZIPCOREEXECDLG_H
