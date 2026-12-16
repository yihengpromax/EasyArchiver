#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "archivetask.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QStringList>

class QComboBox;
class QFileIconProvider;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QAction;
class QMenu;
class QModelIndex;
class QProgressBar;
class QPushButton;
class QSortFilterProxyModel;
class QStandardItem;
class QStandardItemModel;
class QToolButton;
class QTreeView;
class QTreeWidget;
class QPlainTextEdit;

class ArchiverInfoDlg;
class SevenZipCoreExecDlg;
class DropOverlay;
class CommandPopup;
class LoadingOverlay;

/*!
 * \brief 主窗口
 *
 * 定制版：只处理配置指定后缀的压缩包，界面精简；
 * 通用版：不限格式，功能全开（隐藏指令切换）。
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    //! 处理命令行 / 二次实例传入的路径
    void OpenPaths(const QStringList& paths);

    //! 打开隐藏指令输入框（Ctrl+Shift+G）
    void OpenCommandInput();

    //! 进入指定目录（供命令行参数 / 自检使用）
    void OpenDirectory(const QString& path);

    //! 重新显示后台运行中的进度窗口
    void ShowProgressDialog();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private slots:
    void OnDirectoryLoadedSlot(const QString& path);
    void OnCompressClicked();
    void OnExtractClicked();
    void OnInfoClicked();
    void OnDeleteClicked();
    void OnRefreshClicked();
    void OnPathComboActivated(int row);
    void OnTreeActivated(const QModelIndex& index);
    void OnTreeContextMenu(const QPoint& pos);
    void OnSelectionChanged();
    void OnSearchChanged(const QString& text);
    void OnSideBarItemClicked(class QTreeWidgetItem* item, int column);
    void OnTaskStarted(const ArchiveTask& task);
    void OnTaskProgress(const TaskProgressInfo& info);
    void OnTaskFinished(const TaskResultInfo& result);
    void OnTaskLog(const QString& line);

private:
    void BuildUi();
    QWidget* BuildTopBar();
    QWidget* BuildNavBar();
    QWidget* BuildSideBar();
    QWidget* BuildContent();
    void BuildStatusBar();
    void InitConnections();
    void ApplyEditionUi();

    void NavigateTo(const QString& path, bool recordHistory = true);
    void GoBack();
    void GoUp();
    void SetSearchText(const QString& text);
    void UpdateSelectionActions();
    void UpdateStatusCounts();
    void ShowToast(const QString& text, bool error = false);

    QModelIndex CurrentIndex() const;
    QString     CurrentPath() const;
    QStringList SelectedPaths() const;
    bool        IsArchiveFile(const QString& path) const;
    bool        AllSelectedAreArchives() const;

    void RunTask(const ArchiveTask& task);
    SevenZipCoreExecDlg* EnsureProgressDialog();
    void CompressPaths(const QStringList& sources, const QString& defaultArchive);
    void ExtractArchive(const QString& archivePath, const QString& outDir, bool askDialog);
    void ShowArchiveInfo(const QString& archivePath);
    void DeletePaths(const QStringList& paths);
    void RenamePath(const QString& path);
    void ShowFileProperties(const QString& path);
    void CreateFolderHere();
    void CopyToClipboard(const QString& text);
    void BuildContextMenu(QMenu* menu, const QModelIndex& index);
    void BuildArchiveMenu(QMenu* menu, const QString& path, const QStringList& targets);
    void BuildFileMenu(QMenu* menu, const QString& path, const QStringList& targets);
    void BuildDirMenu(QMenu* menu, const QString& path, const QStringList& targets);
    void BuildBlankMenu(QMenu* menu);
    void AppendCommonActions(QMenu* menu, const QString& path, const QStringList& targets);

    void SwitchEdition(bool general);
    void SubmitCommand(const QString& text);
    void CloseCommandInput();
    void PositionCommandPopup();

    void BeginDirectoryLoading(const QString& path);
    void EndDirectoryLoading();
    void OnDirectoryLoaded(const QString& path);
    void RebuildPathCombo(const QString& path);
    void InitPathComboModel();
    QStandardItem* CreateComputerItem() const;
    QIcon PathIcon(const QString& path) const;

private:
    // 布局
    QWidget*        m_pTopBar = nullptr;
    QToolButton*    m_pBtnCompress = nullptr;
    QToolButton*    m_pBtnExtract = nullptr;
    QToolButton*    m_pBtnInfo = nullptr;
    QToolButton*    m_pBtnDelete = nullptr;
    QToolButton*    m_pBtnMore = nullptr;
    QLineEdit*      m_pSearchEdit = nullptr;

    QToolButton*    m_pBtnBack = nullptr;
    QToolButton*    m_pBtnUp = nullptr;
    QComboBox*      m_pPathCombo = nullptr;
    QTreeView*      m_pPathView = nullptr;
    QStandardItemModel* m_pPathModel = nullptr;
    QStandardItem*  m_pPathChainRoot = nullptr;

    QTreeWidget*    m_pSideBar = nullptr;

    QTreeView*      m_pTreeView = nullptr;
    QFileSystemModel* m_pFileModel = nullptr;
    QSortFilterProxyModel* m_pProxy = nullptr;
    QFileIconProvider* m_pIconProvider = nullptr;

    QWidget*        m_pLogPanel = nullptr;
    QPlainTextEdit* m_pLogView = nullptr;

    QLabel*         m_pStatusLabel = nullptr;
    QProgressBar*   m_pStatusProgress = nullptr;
    QPushButton*    m_pStatusCancel = nullptr;
    QLabel*         m_pStatusCount = nullptr;

    DropOverlay*    m_pDropOverlay = nullptr;

    // 状态
    QString         m_currentPath;
    QStringList     m_history;
    int             m_historyIndex = -1;
    bool            m_syncingPath = false;
    bool            m_dropOnArchives = false;
    LoadingOverlay* m_pLoadingOverlay = nullptr;
    QString         m_loadingPath;
    bool            m_loadingActive = false;
    int             m_loadingSeq = 0;

    CommandPopup*   m_pCommandPopup = nullptr;
    QAction*        m_pEditionAction = nullptr;   // 菜单里的"切换版本"项，文本随形态变化
    QElapsedTimer*  m_toastTimer = nullptr;

    // 任务
    ArchiveTask     m_currentTask;
    SevenZipCoreExecDlg* m_pProgressDlg = nullptr;
    ArchiverInfoDlg*     m_pInfoDlg = nullptr;
    bool            m_progressDialogShown = false;
    TaskProgressInfo m_lastProgress;   // 最近一次进度快照：从后台恢复时补齐界面数据
};

#endif // MAINWINDOW_H
