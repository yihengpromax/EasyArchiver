#ifndef EXTRACTDLG_H
#define EXTRACTDLG_H

#include "archivetask.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;

/*!
 * \brief 解压对话框
 */
class ExtractDlg : public QDialog
{
    Q_OBJECT

public:
    explicit ExtractDlg(QWidget* parent = nullptr);
    ~ExtractDlg() override;

    void SetArchivePath(const QString& archivePath);
    void SetOutDir(const QString& outDir);

    ArchiveTask Task() const;

    static bool Ask(QWidget* parent, const QString& archivePath,
                    const QString& outDir, ArchiveTask* task);

private:
    void BuildUi();
    void RefreshState();
    void BrowseArchive();
    void BrowseOutDir();
    void OnAccept();
    bool ValidateInputs();

private:
    QLineEdit* m_pArchiveEdit = nullptr;
    QLineEdit* m_pOutDirEdit = nullptr;
    QLineEdit* m_pPasswordEdit = nullptr;
    QComboBox* m_pPolicyCombo = nullptr;
    QCheckBox* m_pSubfolderCheck = nullptr;
    QCheckBox* m_pShowPassword = nullptr;
    QCheckBox* m_pOpenFolderCheck = nullptr;
    QLabel*    m_pSummaryLabel = nullptr;
};

#endif // EXTRACTDLG_H
