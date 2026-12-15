#ifndef ARCHIVERINFODLG_H
#define ARCHIVERINFODLG_H

#include "archivetask.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QTableWidget;

/*!
 * \brief 压缩包内容浏览
 */
class ArchiverInfoDlg : public QDialog
{
    Q_OBJECT

public:
    explicit ArchiverInfoDlg(QWidget* parent = nullptr);
    ~ArchiverInfoDlg() override;

    void SetArchive(const QString& archivePath);
    void SetLoading();
    void SetError(const QString& message);
    void SetResult(const TaskResultInfo& result);

private:
    void BuildUi();
    void ApplyFilter(const QString& text);
    void UpdateSummary();

private:
    QString       m_archivePath;
    QLabel*       m_pTitle = nullptr;
    QLabel*       m_pSummary = nullptr;
    QLabel*       m_pState = nullptr;
    QLineEdit*    m_pFilter = nullptr;
    QTableWidget* m_pTable = nullptr;

    int    m_files = 0;
    int    m_folders = 0;
    qint64 m_size = 0;
    qint64 m_packed = 0;
};

#endif // ARCHIVERINFODLG_H
