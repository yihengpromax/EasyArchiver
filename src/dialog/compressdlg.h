#ifndef COMPRESSDLG_H
#define COMPRESSDLG_H

#include "archivetask.h"

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;

/*!
 * \brief 新建压缩包对话框
 */
class CompressDlg : public QDialog
{
    Q_OBJECT

public:
    explicit CompressDlg(QWidget* parent = nullptr);
    ~CompressDlg() override;

    void SetSources(const QStringList& sources);
    void SetArchivePath(const QString& path);

    ArchiveTask Task() const;

    //! 打开对话框并在确认后返回任务
    static bool Ask(QWidget* parent, const QStringList& sources,
                    const QString& defaultArchive, ArchiveTask* task);

    //! 按源列表推导一个不重名的输出压缩包路径（单选按名、多选按所在文件夹名）
    static QString SuggestArchivePathFor(const QStringList& sources, const QString& formatKey);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void BuildUi();
    void InitFromConfig();
    void RefreshInputs();
    void RefreshSummary();
    void SuggestArchivePath();
    void BrowseOutput();
    void AddFiles();
    void AddFolder();
    void RemoveSelected();
    QStringList Sources() const;
    bool ValidateInputs();
    void OnAccept();

private:
    QListWidget* m_pSourceList = nullptr;
    QLineEdit*   m_pArchiveEdit = nullptr;
    QComboBox*   m_pFormatCombo = nullptr;
    QComboBox*   m_pLevelCombo = nullptr;
    QComboBox*   m_pThreadCombo = nullptr;
    QLineEdit*   m_pPasswordEdit = nullptr;
    QCheckBox*   m_pShowPassword = nullptr;
    QCheckBox*   m_pAppendCheck = nullptr;
    QCheckBox*   m_pOpenFolderCheck = nullptr;
    QLabel*      m_pSummaryLabel = nullptr;
    QLabel*      m_pFormatLabel = nullptr;
    QLabel*      m_pLevelLabel = nullptr;
    QLabel*      m_pThreadLabel = nullptr;
    QLabel*      m_pPasswordLabel = nullptr;
};

#endif // COMPRESSDLG_H
