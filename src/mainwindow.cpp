#include "mainwindow.h"

#include "Common/appconfig.h"
#include "Common/archivetypes.h"
#include "Common/bootstrap.h"
#include "Common/formatutils.h"
#include "Common/iconfactory.h"
#include "Common/theme.h"
#include "SevenzipArchiver/archiveservice.h"
#include "dialog/archiverinfodlg.h"
#include "dialog/compressdlg.h"
#include "dialog/extractdlg.h"
#include "dialog/sevenzipcoreexecdlg.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QGraphicsDropShadowEffect>
#include <QShortcut>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QTime>
#include <QToolButton>
#include <QTreeView>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QPlainTextEdit>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <shellapi.h>
#endif

namespace {

constexpr int kNameColumn = 0;
constexpr int kSizeColumn = 1;
constexpr int kTypeColumn = 2;
constexpr int kDateColumn = 3;

constexpr auto kComboViewStyle = R"(
QTreeView::branch {
    border-image: none;
    image: none;
})";

QToolButton* MakeToolButton(const QIcon& icon, const QString& text, bool accent = false)
{
    auto* button = new QToolButton;
    button->setIcon(icon);
    button->setText(text);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setIconSize(QSize(19, 19));
    button->setFixedHeight(38);
    button->setMinimumWidth(0);
    button->setCursor(Qt::PointingHandCursor);
    if (accent)
        button->setObjectName(QStringLiteral("AccentButton"));
    return button;
}

QToolButton* MakeNavButton(const QIcon& icon, const QString& tip)
{
    auto* button = new QToolButton;
    button->setIcon(icon);
    button->setIconSize(QSize(20, 20));
    button->setFixedSize(30, 30);
    button->setToolTip(tip);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

} // namespace

/*!
 * \brief 文件图标提供者
 *
 * 系统把未关联的 .fwpkg 当成未知类型，只给一张空白纸；这里对"当前形态认可的
 * 压缩包"统一换成自绘的包裹图标，其余（文件夹、驱动器、普通文件）仍用系统图标。
 */
class AppFileIconProvider final : public QFileIconProvider
{
public:
    QIcon icon(const QFileInfo& info) const override
    {
        if (info.isFile() && AppConfig::Instance().AcceptsArchive(info.absoluteFilePath()))
            return Icons::Accent(Icons::Glyph::Archive, 18);
        return QFileIconProvider::icon(info);
    }

    QIcon icon(IconType type) const override
    {
        return QFileIconProvider::icon(type);
    }
};

/*!
 * \brief 拖拽提示覆盖层
 */
class DropOverlay final : public QWidget
{
public:
    explicit DropOverlay(QWidget* parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        hide();
    }

    void SetHint(const QString& text, bool compress)
    {
        m_text = text;
        m_compress = compress;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF area = QRectF(rect()).adjusted(14, 14, -14, -14);
        QPen pen(QColor(47, 111, 235, 170), 2, Qt::DashLine, Qt::RoundCap);
        painter.setPen(pen);
        painter.setBrush(QColor(255, 255, 255, 225));
        painter.drawRoundedRect(area, 14, 14);

        const QPixmap icon = Icons::Pixmap(m_compress ? Icons::Glyph::Compress : Icons::Glyph::Extract,
                                           QColor(47, 111, 235), 56, devicePixelRatioF());
        const QSize iconSize(56, 56);
        painter.drawPixmap(QPointF(area.center().x() - iconSize.width() / 2.0,
                                   area.center().y() - 62),
                           icon);

        QFont font = painter.font();
        font.setPointSize(font.pointSize() + 2);
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(QColor(0x1F, 0x23, 0x28));
        const QRectF textRect(area.left(), area.center().y() - 4, area.width(), 30);
        painter.drawText(textRect, Qt::AlignHCenter | Qt::AlignTop, m_text);
    }

private:
    QString m_text;
    bool    m_compress = true;
};

/*!
 * \brief 文件夹内容过滤（按文件名子串）
 */
class FileFilterProxy final : public QSortFilterProxyModel
{
public:
    explicit FileFilterProxy(QObject* parent = nullptr)
        : QSortFilterProxyModel(parent)
    {
    }

    void SetText(const QString& text)
    {
        m_text = text;
        invalidateFilter();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override
    {
        if (m_text.isEmpty())
            return true;

        const QModelIndex index = sourceModel()->index(row, 0, parent);
        const QString name = sourceModel()->data(index).toString();
        if (name.contains(m_text, Qt::CaseInsensitive))
            return true;

        // 目录始终可见，方便继续往下翻
        auto* model = qobject_cast<QFileSystemModel*>(sourceModel());
        return model != nullptr && model->isDir(index);
    }

private:
    QString m_text;
};

/*!
 * \brief 大目录加载遮罩
 *
 * 覆盖在文件列表上：半透明底 + 转圈 + 提示文字，加载完成即隐藏。
 */
class LoadingOverlay final : public QWidget
{
public:
    explicit LoadingOverlay(QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("LoadingOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents, false);
        setCursor(Qt::BusyCursor);
        m_timer.setInterval(33);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            m_angle = (m_angle + 14) % 360;
            update();
        });
        hide();
    }

    void Start(const QString& title, const QString& subtitle)
    {
        m_title = title;
        m_subtitle = subtitle;
        m_angle = 0;
        m_timer.start();
        show();
        raise();
        update();
    }

    void Stop()
    {
        m_timer.stop();
        hide();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), QColor(255, 255, 255, 218));

        const QPointF center(width() / 2.0, height() / 2.0 - 16);
        const QColor accent = Theme::Accent();

        // 底环
        QPen ring(QColor(accent.red(), accent.green(), accent.blue(), 45), 3.6);
        ring.setCapStyle(Qt::RoundCap);
        painter.setPen(ring);
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QRectF(center.x() - 17, center.y() - 17, 34, 34));

        // 转动的弧
        QPen arc(accent, 3.6);
        arc.setCapStyle(Qt::RoundCap);
        painter.setPen(arc);
        painter.drawArc(QRectF(center.x() - 17, center.y() - 17, 34, 34), -m_angle * 16, 110 * 16);

        // 标题
        QFont titleFont = font();
        titleFont.setPointSize(titleFont.pointSize() + 1);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(Theme::TextPrimary());
        painter.drawText(QRectF(0, center.y() + 26, width(), 24),
                         Qt::AlignHCenter | Qt::AlignVCenter, m_title);

        // 副标题
        if (!m_subtitle.isEmpty())
        {
            QFont subFont = font();
            painter.setFont(subFont);
            painter.setPen(Theme::TextSecondary());
            painter.drawText(QRectF(0, center.y() + 52, width(), 22),
                             Qt::AlignHCenter | Qt::AlignVCenter, m_subtitle);
        }
    }

private:
    QTimer  m_timer;
    int     m_angle = 0;
    QString m_title;
    QString m_subtitle;
};

/*!
 * \brief 隐藏指令输入条（Ctrl+Shift+G 唤出）
 *
 * 不再全局截获键盘，而是像命令面板一样先唤出输入框再校验指令，
 * 这样不会被列表的键盘搜索、输入法或焦点位置影响。
 */
class CommandPopup final : public QFrame
{
public:
    explicit CommandPopup(QWidget* parent)
        : QFrame(parent)
    {
        setObjectName(QStringLiteral("CommandPopup"));
        setAttribute(Qt::WA_StyledBackground, true);
        setFrameShape(QFrame::NoFrame);
        setFixedWidth(380);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(6);

        m_pEdit = new QLineEdit(this);
        m_pEdit->setObjectName(QStringLiteral("CommandEdit"));
        m_pEdit->setPlaceholderText(tr("输入指令后回车，Esc 取消"));
        m_pEdit->setMinimumHeight(32);

        m_pHint = new QLabel(this);
        m_pHint->setObjectName(QStringLiteral("CommandHint"));
        m_pHint->hide();

        layout->addWidget(m_pEdit);
        layout->addWidget(m_pHint);

        auto* shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(24);
        shadow->setOffset(0, 6);
        shadow->setColor(QColor(0, 0, 0, 60));
        setGraphicsEffect(shadow);

        hide();
    }

    QLineEdit* Edit() const { return m_pEdit; }

    void Reset()
    {
        m_pEdit->clear();
        m_pHint->hide();
        adjustSize();
    }

    void ShowError(const QString& text)
    {
        m_pHint->setText(text);
        m_pHint->show();
        adjustSize();
    }

private:
    QLineEdit* m_pEdit = nullptr;
    QLabel*    m_pHint = nullptr;
};

// ===========================================================================
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_toastTimer = new QElapsedTimer;
    m_pIconProvider = new AppFileIconProvider;
    BuildUi();
    InitConnections();

    // Ctrl+Shift+G 唤出隐藏指令输入框（窗口级快捷键，不受焦点影响）
    auto* commandShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G), this);
    commandShortcut->setContext(Qt::WindowShortcut);
    connect(commandShortcut, &QShortcut::activated, this, &MainWindow::OpenCommandInput);

    ApplyEditionUi();

    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       AppConfig::Instance().company, AppConfig::Instance().productName);
    const QByteArray geometry = settings.value(QStringLiteral("ui/geometry")).toByteArray();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);

    QString startPath = settings.value(QStringLiteral("ui/lastPath")).toString();
    if (startPath.isEmpty() || !QFileInfo::exists(startPath))
    {
        startPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        if (startPath.isEmpty())
            startPath = QDir::homePath();
    }
    NavigateTo(QDir::toNativeSeparators(startPath));
    m_pTreeView->setFocus();
}

MainWindow::~MainWindow()
{
    delete m_toastTimer;
    delete m_pIconProvider;
}

// ---------------------------------------------------------------------------
//  界面搭建
// ---------------------------------------------------------------------------
void MainWindow::BuildUi()
{
    AppConfig& cfg = AppConfig::Instance();

    setWindowTitle(cfg.windowTitle);
    setMinimumSize(880, 560);
    resize(1080, 660);
    setAcceptDrops(true);

    QIcon appIcon(QStringLiteral(":/res/app.ico"));
    if (appIcon.isNull())
        appIcon = Icons::Accent(Icons::Glyph::Package, 32);
    setWindowIcon(appIcon);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(BuildTopBar());
    root->addWidget(BuildNavBar());

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(1);
    splitter->addWidget(BuildSideBar());
    splitter->addWidget(BuildContent());
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({ 176, 900 });
    root->addWidget(splitter, 1);

    setCentralWidget(central);

    BuildStatusBar();

    m_pDropOverlay = new DropOverlay(central);
    m_pDropOverlay->setGeometry(central->rect());
    m_pDropOverlay->raise();

    m_pCommandPopup = new CommandPopup(central);
    m_pCommandPopup->Edit()->installEventFilter(this);
    connect(m_pCommandPopup->Edit(), &QLineEdit::returnPressed, this, [this] {
        SubmitCommand(m_pCommandPopup->Edit()->text());
    });
}

QWidget* MainWindow::BuildTopBar()
{
    auto* bar = new QWidget;
    bar->setObjectName(QStringLiteral("TopBar"));
    bar->setFixedHeight(58);

    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(10, 6, 12, 6);
    layout->setSpacing(2);

    m_pBtnCompress = MakeToolButton(Icons::Get(Icons::Glyph::Compress, QColor(Qt::white), 22), tr("压缩"), true);
    m_pBtnExtract  = MakeToolButton(Icons::Normal(Icons::Glyph::Extract, 22), tr("解压"));
    m_pBtnInfo     = MakeToolButton(Icons::Normal(Icons::Glyph::Info, 22), tr("信息"));
    m_pBtnDelete   = MakeToolButton(Icons::Normal(Icons::Glyph::Delete, 22), tr("删除"));

    m_pBtnCompress->setToolTip(tr("把选中的文件/文件夹压缩成压缩包"));
    m_pBtnExtract->setToolTip(tr("解压选中的压缩包"));
    m_pBtnInfo->setToolTip(tr("查看压缩包内容"));
    m_pBtnDelete->setToolTip(tr("删除选中的项目（回收站）"));

    layout->addWidget(m_pBtnCompress);
    layout->addWidget(m_pBtnExtract);
    layout->addWidget(m_pBtnInfo);
    layout->addWidget(m_pBtnDelete);

    auto* separator = new QWidget;
    separator->setFixedWidth(1);
    separator->setStyleSheet(QStringLiteral("background:%1;").arg(Theme::Border().name()));
    layout->addSpacing(6);
    layout->addWidget(separator);
    layout->addSpacing(6);

    auto* btnRefresh = MakeToolButton(Icons::Normal(Icons::Glyph::Refresh, 22), tr("刷新"));
    btnRefresh->setMinimumWidth(62);
    layout->addWidget(btnRefresh);
    connect(btnRefresh, &QToolButton::clicked, this, &MainWindow::OnRefreshClicked);

    layout->addStretch(1);

    m_pSearchEdit = new QLineEdit;
    m_pSearchEdit->setPlaceholderText(tr("搜索当前文件夹"));
    m_pSearchEdit->setClearButtonEnabled(true);
    m_pSearchEdit->setFixedWidth(230);
    m_pSearchEdit->setMinimumHeight(30);
    m_pSearchEdit->addAction(Icons::Muted(Icons::Glyph::Search, 16), QLineEdit::LeadingPosition);
    layout->addWidget(m_pSearchEdit);

    m_pBtnMore = new QToolButton;
    m_pBtnMore->setObjectName(QStringLiteral("MoreButton"));
    m_pBtnMore->setIcon(Icons::Normal(Icons::Glyph::Settings, 18));
    m_pBtnMore->setIconSize(QSize(18, 18));
    m_pBtnMore->setFixedSize(34, 30);
    m_pBtnMore->setCursor(Qt::PointingHandCursor);
    m_pBtnMore->setToolTip(tr("更多"));
    layout->addWidget(m_pBtnMore);

    // ---------------------------------------------------------------- 更多菜单
    auto* menu = new QMenu(this);
    menu->addAction(Icons::Normal(Icons::Glyph::Open, 16), tr("打开当前文件夹"), this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_currentPath));
    });
    menu->addAction(Icons::Normal(Icons::Glyph::FolderPlus, 16), tr("新建文件夹"), this, &MainWindow::CreateFolderHere);

    auto* logAction = menu->addAction(tr("显示操作日志"));
    logAction->setCheckable(true);
    logAction->setChecked(false);
    connect(logAction, &QAction::toggled, this, [this](bool on) {
        m_pLogPanel->setVisible(on);
    });

    menu->addSeparator();
    m_pEditionAction = menu->addAction(tr("切换到通用版"));
    connect(m_pEditionAction, &QAction::triggered, this, [this] {
        SwitchEdition(!AppConfig::Instance().IsGeneral());
    });

    menu->addAction(tr("关于"), this, [this] {
        AppConfig& cfg = AppConfig::Instance();
        const QString company = cfg.company.trimmed().isEmpty() ? tr("未设置") : cfg.company.trimmed();
        QMessageBox::about(this, tr("关于 %1").arg(cfg.productName),
                           tr("<h3>%1 %2</h3>"
                              "<p>%3</p>"
                              "<p>公司：%4</p>"
                              "<p style='color:#6B7280'>当前形态：%5</p>")
                               .arg(cfg.productName, cfg.version, cfg.aboutText, company,
                                    cfg.IsGeneral() ? tr("通用版") : tr("定制版")));
    });
    menu->addSeparator();
    menu->addAction(tr("退出"), this, &QWidget::close);

    // 自己弹菜单：QToolButton 自带菜单会在按钮里画小三角并挤占内容区，导致图标被裁
    connect(m_pBtnMore, &QToolButton::clicked, this, [this, menu] {
        const int x = qMax(0, m_pBtnMore->width() - menu->sizeHint().width());
        menu->exec(m_pBtnMore->mapToGlobal(QPoint(x, m_pBtnMore->height() + 4)));
    });

    return bar;
}

QWidget* MainWindow::BuildNavBar()
{
    auto* bar = new QWidget;
    bar->setObjectName(QStringLiteral("NavBar"));
    bar->setFixedHeight(40);

    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(10, 4, 12, 4);
    layout->setSpacing(4);

    m_pBtnBack = MakeNavButton(Icons::Normal(Icons::Glyph::Back, 20), tr("后退"));
    m_pBtnUp   = MakeNavButton(Icons::Normal(Icons::Glyph::Up, 20), tr("上一级"));
    layout->addWidget(m_pBtnBack);
    layout->addWidget(m_pBtnUp);

    auto* separator = new QWidget;
    separator->setFixedSize(1, 18);
    separator->setStyleSheet(QStringLiteral("background:%1;").arg(Theme::Border().name()));
    layout->addSpacing(4);
    layout->addWidget(separator);
    layout->addSpacing(4);

    m_pPathCombo = new QComboBox;
    m_pPathCombo->setEditable(true);
    m_pPathCombo->setMinimumHeight(28);
    m_pPathCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_pPathCombo->lineEdit()->setPlaceholderText(tr("输入路径后回车"));
    m_pPathCombo->setIconSize(QSize(16, 16));
    layout->addWidget(m_pPathCombo, 1);

    InitPathComboModel();
    return bar;
}

QWidget* MainWindow::BuildSideBar()
{
    auto* side = new QWidget;
    side->setObjectName(QStringLiteral("SideBar"));
    side->setMinimumWidth(150);
    side->setMaximumWidth(260);

    auto* layout = new QVBoxLayout(side);
    layout->setContentsMargins(0, 0, 0, 8);
    layout->setSpacing(0);

    auto* header = new QLabel(tr("快速访问"));
    header->setObjectName(QStringLiteral("SideHeader"));
    layout->addWidget(header);

    m_pSideBar = new QTreeWidget;
    m_pSideBar->setHeaderHidden(true);
    m_pSideBar->setRootIsDecorated(false);
    m_pSideBar->setIndentation(14);
    m_pSideBar->setIconSize(QSize(18, 18));
    m_pSideBar->setFrameShape(QFrame::NoFrame);
    m_pSideBar->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    layout->addWidget(m_pSideBar, 1);

    struct Entry { QString label; QStandardPaths::StandardLocation location; Icons::Glyph glyph; };
    const QList<Entry> entries = {
        { tr("桌面"), QStandardPaths::DesktopLocation,   Icons::Glyph::Home },
        { tr("下载"), QStandardPaths::DownloadLocation,  Icons::Glyph::ArrowDown },
        { tr("文档"), QStandardPaths::DocumentsLocation, Icons::Glyph::File },
        { tr("图片"), QStandardPaths::PicturesLocation,  Icons::Glyph::Image },
        { tr("音乐"), QStandardPaths::MusicLocation,     Icons::Glyph::Music },
        { tr("视频"), QStandardPaths::MoviesLocation,    Icons::Glyph::Video },
    };

    for (const Entry& entry : entries)
    {
        const QString path = QStandardPaths::writableLocation(entry.location);
        if (path.isEmpty() || !QFileInfo::exists(path))
            continue;

        auto* item = new QTreeWidgetItem(m_pSideBar, QStringList{ entry.label });
        item->setData(0, Qt::UserRole, path);
        item->setIcon(0, Icons::Accent(entry.glyph, 18));
        item->setToolTip(0, QDir::toNativeSeparators(path));
    }

    auto* computerHeader = new QTreeWidgetItem(m_pSideBar, QStringList{ tr("此电脑") });
    computerHeader->setFlags(Qt::ItemIsEnabled);
    computerHeader->setIcon(0, style()->standardIcon(QStyle::SP_ComputerIcon));

    for (const QFileInfo& drive : QDir::drives())
    {
        const QString path = QDir::toNativeSeparators(drive.absoluteFilePath());
        auto* item = new QTreeWidgetItem(computerHeader, QStringList{ path });
        item->setData(0, Qt::UserRole, drive.absoluteFilePath());
        item->setIcon(0, m_pIconProvider ? m_pIconProvider->icon(drive)
                                         : style()->standardIcon(QStyle::SP_DriveHDIcon));
    }
    m_pSideBar->expandAll();

    return side;
}

QWidget* MainWindow::BuildContent()
{
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ---------------------------------------------------------------- 文件列表
    m_pFileModel = new QFileSystemModel(this);
    m_pFileModel->setReadOnly(true);
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
    if (AppConfig::Instance().showHiddenFiles)
        filters |= QDir::Hidden;
    m_pFileModel->setFilter(filters);

    m_pIconProvider = new AppFileIconProvider;
    m_pFileModel->setIconProvider(m_pIconProvider);

    m_pProxy = new FileFilterProxy(this);
    m_pProxy->setSourceModel(m_pFileModel);
    // 不做代理排序：大目录插入行时逐行重排会把界面卡死，
    // 直接沿用 QFileSystemModel 自己的顺序（名称升序、文件夹在前）
    m_pProxy->setDynamicSortFilter(false);

    m_pTreeView = new QTreeView;
    m_pTreeView->setModel(m_pProxy);
    m_pTreeView->setRootIsDecorated(false);
    m_pTreeView->setItemsExpandable(false);
    m_pTreeView->setUniformRowHeights(true);
    m_pTreeView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pTreeView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_pTreeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_pTreeView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_pTreeView->setSortingEnabled(false);
    m_pTreeView->setIconSize(QSize(18, 18));
    m_pTreeView->setAlternatingRowColors(true);
    m_pTreeView->header()->setStretchLastSection(false);
    m_pTreeView->header()->setSectionResizeMode(kNameColumn, QHeaderView::Stretch);
    m_pTreeView->header()->setSectionResizeMode(kSizeColumn, QHeaderView::Fixed);
    m_pTreeView->header()->setSectionResizeMode(kTypeColumn, QHeaderView::Fixed);
    m_pTreeView->header()->setSectionResizeMode(kDateColumn, QHeaderView::Fixed);
    m_pTreeView->setColumnWidth(kSizeColumn, 100);
    m_pTreeView->setColumnWidth(kDateColumn, 150);
    m_pTreeView->setColumnHidden(kTypeColumn, true);
    m_pTreeView->setIconSize(QSize(18, 18));
    m_pTreeView->setDragEnabled(false);
    m_pTreeView->setAcceptDrops(false);
    layout->addWidget(m_pTreeView, 1);

    // 大目录加载遮罩：盖在文件列表上，加载完成后隐藏
    m_pLoadingOverlay = new LoadingOverlay(m_pTreeView);
    m_pLoadingOverlay->setGeometry(m_pTreeView->rect());
    m_pTreeView->installEventFilter(this);

    // ---------------------------------------------------------------- 日志面板
    m_pLogPanel = new QWidget;
    m_pLogPanel->setObjectName(QStringLiteral("LogPanel"));
    m_pLogPanel->setFixedHeight(130);
    auto* logLayout = new QVBoxLayout(m_pLogPanel);
    logLayout->setContentsMargins(10, 4, 10, 6);
    logLayout->setSpacing(2);

    auto* logHeader = new QHBoxLayout;
    auto* logTitle = new QLabel(tr("操作日志"));
    logTitle->setObjectName(QStringLiteral("LogTitle"));
    logHeader->addWidget(logTitle);
    logHeader->addStretch(1);
    auto* btnClear = new QToolButton;
    btnClear->setText(tr("清空"));
    btnClear->setCursor(Qt::PointingHandCursor);
    logHeader->addWidget(btnClear);
    logLayout->addLayout(logHeader);

    m_pLogView = new QPlainTextEdit;
    m_pLogView->setObjectName(QStringLiteral("LogView"));
    m_pLogView->setReadOnly(true);
    m_pLogView->setMaximumBlockCount(500);
    logLayout->addWidget(m_pLogView, 1);

    connect(btnClear, &QToolButton::clicked, m_pLogView, &QPlainTextEdit::clear);

    m_pLogPanel->hide();
    layout->addWidget(m_pLogPanel);

    return content;
}

void MainWindow::BuildStatusBar()
{
    auto* bar = statusBar();
    bar->setObjectName(QStringLiteral("StatusBar"));
    bar->setSizeGripEnabled(true);

    m_pStatusLabel = new QLabel(tr("就绪"));
    m_pStatusLabel->setObjectName(QStringLiteral("StatusStrong"));
    m_pStatusLabel->setMinimumWidth(160);
    bar->addWidget(m_pStatusLabel);

    m_pStatusProgress = new QProgressBar;
    m_pStatusProgress->setObjectName(QStringLiteral("StatusProgress"));
    m_pStatusProgress->setFixedWidth(180);
    m_pStatusProgress->setRange(0, 100);
    m_pStatusProgress->setTextVisible(false);
    m_pStatusProgress->setCursor(Qt::PointingHandCursor);
    m_pStatusProgress->setToolTip(tr("点击重新打开进度窗口"));
    m_pStatusProgress->installEventFilter(this);
    m_pStatusProgress->hide();
    bar->addWidget(m_pStatusProgress);

    m_pStatusCancel = new QPushButton(tr("取消"));
    m_pStatusCancel->setFlat(true);
    m_pStatusCancel->setCursor(Qt::PointingHandCursor);
    m_pStatusCancel->hide();
    bar->addWidget(m_pStatusCancel);

    auto* spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spacer, 1);

    m_pStatusCount = new QLabel;
    bar->addPermanentWidget(m_pStatusCount);
}

void MainWindow::InitConnections()
{
    connect(m_pBtnCompress, &QToolButton::clicked, this, &MainWindow::OnCompressClicked);
    connect(m_pBtnExtract,  &QToolButton::clicked, this, &MainWindow::OnExtractClicked);
    connect(m_pBtnInfo,     &QToolButton::clicked, this, &MainWindow::OnInfoClicked);
    connect(m_pBtnDelete,   &QToolButton::clicked, this, &MainWindow::OnDeleteClicked);

    connect(m_pBtnBack, &QToolButton::clicked, this, &MainWindow::GoBack);
    connect(m_pBtnUp,   &QToolButton::clicked, this, &MainWindow::GoUp);

    connect(m_pPathCombo, QOverload<int>::of(&QComboBox::activated), this, &MainWindow::OnPathComboActivated);
    connect(m_pPathCombo->lineEdit(), &QLineEdit::returnPressed, this, [this] {
        const QString text = QDir::fromNativeSeparators(m_pPathCombo->currentText().trimmed());
        if (QFileInfo::exists(text) && QFileInfo(text).isDir())
            NavigateTo(text);
    });

    connect(m_pSideBar, &QTreeWidget::itemClicked, this, &MainWindow::OnSideBarItemClicked);
    connect(m_pTreeView, &QTreeView::doubleClicked, this, &MainWindow::OnTreeActivated);
    connect(m_pTreeView, &QTreeView::customContextMenuRequested, this, &MainWindow::OnTreeContextMenu);
    connect(m_pTreeView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::OnSelectionChanged);
    connect(m_pSearchEdit, &QLineEdit::textChanged, this, &MainWindow::OnSearchChanged);

    // QFileSystemModel 后台线程列完目录后通知；大目录靠它收起加载遮罩
    connect(m_pFileModel, &QFileSystemModel::directoryLoaded, this, &MainWindow::OnDirectoryLoadedSlot);

    connect(m_pStatusCancel, &QPushButton::clicked, this, [] {
        ArchiveService::Instance().Cancel();
    });

    ArchiveService& service = ArchiveService::Instance();
    connect(&service, &ArchiveService::TaskStartedWithTask, this, &MainWindow::OnTaskStarted);
    connect(&service, &ArchiveService::ProgressChanged, this, &MainWindow::OnTaskProgress);
    connect(&service, &ArchiveService::Finished, this, &MainWindow::OnTaskFinished);
    connect(&service, &ArchiveService::LogMessage, this, &MainWindow::OnTaskLog);
}

void MainWindow::ApplyEditionUi()
{
    AppConfig& cfg = AppConfig::Instance();
    const QString suffix = cfg.IsGeneral() ? tr(" · 通用版") : QString();
    setWindowTitle(cfg.windowTitle + suffix);
    m_pBtnInfo->setVisible(cfg.IsGeneral());

    if (m_pEditionAction)
    {
        m_pEditionAction->setVisible(cfg.allowUnlock);
        m_pEditionAction->setText(cfg.IsGeneral() ? tr("切换到定制版") : tr("切换到通用版"));
    }
}

// ---------------------------------------------------------------------------
//  导航
// ---------------------------------------------------------------------------
void MainWindow::NavigateTo(const QString& path, bool recordHistory)
{
    const QString normalized = QDir::cleanPath(QDir(path).absolutePath());
    if (normalized.isEmpty() || !QFileInfo::exists(normalized) || !QFileInfo(normalized).isDir())
        return;

    m_currentPath = normalized;
    BeginDirectoryLoading(normalized);

    // QFileSystemModel::setRootPath() 对"同一路径"会直接 return（源码：rootDir.path() == newPath 时
    // 立即返回），既不会重新扫描也不会发 directoryLoaded。刷新当前目录时先用空前缀（驱动器列表，
    // 列举成本极低；不要切父目录，否则父目录会被整个重扫一遍）过渡，再切回来强制重新列举。
    if (m_pFileModel->rootPath() == normalized)
        m_pFileModel->setRootPath(QString());

    const QModelIndex sourceRoot = m_pFileModel->setRootPath(normalized);
    m_pTreeView->setRootIndex(m_pProxy->mapFromSource(sourceRoot));
    m_pTreeView->scrollToTop();
    m_pTreeView->clearSelection();

    m_pPathCombo->blockSignals(true);
    RebuildPathCombo(normalized);
    m_pPathCombo->blockSignals(false);

    if (recordHistory)
    {
        if (m_historyIndex < m_history.size() - 1)
            m_history = m_history.mid(0, m_historyIndex + 1);
        m_history << normalized;
        m_historyIndex = m_history.size() - 1;
    }

    m_pBtnBack->setEnabled(m_historyIndex > 0);
    m_pBtnUp->setEnabled(QFileInfo(normalized).absolutePath() != normalized);

    if (!m_pSearchEdit->text().isEmpty())
        SetSearchText(QString());

    UpdateStatusCounts();
    UpdateSelectionActions();
}

void MainWindow::OpenDirectory(const QString& path)
{
    NavigateTo(QDir::fromNativeSeparators(path));
}

void MainWindow::BeginDirectoryLoading(const QString& path)
{
    const int seq = ++m_loadingSeq;
    m_loadingPath = QDir::cleanPath(path);
    m_loadingActive = true;

    if (m_pLoadingOverlay)
        m_pLoadingOverlay->Stop();

    // 小目录瞬间加载完，不必闪一下遮罩；超过 160ms 还没好才显示
    QTimer::singleShot(160, this, [this, seq, path] {
        if (seq != m_loadingSeq || !m_loadingActive || !m_pLoadingOverlay)
            return;

        const QString name = QFileInfo(path).fileName();
        m_pLoadingOverlay->setGeometry(m_pTreeView->viewport()->geometry().adjusted(0, 0, 0, 0));
        m_pLoadingOverlay->Start(name.isEmpty() ? tr("正在加载…") : tr("正在加载 %1 …").arg(name),
                                 tr("文件较多时可能需要几秒钟"));
    });

    // 兜底：万一某些目录不触发 directoryLoaded，也不能把遮罩永远挂着
    QTimer::singleShot(15000, this, [this, seq] {
        if (seq == m_loadingSeq && m_loadingActive)
            EndDirectoryLoading();
    });
}

void MainWindow::EndDirectoryLoading()
{
    if (!m_loadingActive)
        return;

    m_loadingActive = false;
    if (m_pLoadingOverlay)
        m_pLoadingOverlay->Stop();
    UpdateStatusCounts();
}

void MainWindow::OnDirectoryLoadedSlot(const QString& path)
{
    if (!m_loadingActive)
        return;

    if (QDir::cleanPath(path).compare(m_loadingPath, Qt::CaseInsensitive) == 0)
        EndDirectoryLoading();
}

void MainWindow::GoBack()
{
    if (m_historyIndex <= 0)
        return;
    --m_historyIndex;
    NavigateTo(m_history.at(m_historyIndex), false);
}

void MainWindow::GoUp()
{
    const QFileInfo info(m_currentPath);
    const QString parent = info.absolutePath();
    if (parent != m_currentPath)
        NavigateTo(parent);
}

void MainWindow::OnPathComboActivated(int)
{
    // activated(int) 的行号相对当前 rootModelIndex，直接取弹出视图的 currentIndex 更可靠
    const QModelIndex index = m_pPathCombo->view()->currentIndex();
    const QString path = index.data(Qt::UserRole).toString();
    if (!path.isEmpty())
        NavigateTo(path);
}

void MainWindow::OnTreeActivated(const QModelIndex& index)
{
    const QString path = m_pProxy->data(index, Qt::UserRole + 1).toString();
    const QFileInfo info(path);
    if (path.isEmpty())
        return;

    if (info.isDir())
    {
        NavigateTo(path);
        return;
    }

    if (IsArchiveFile(path))
    {
        ExtractArchive(path, info.absolutePath(), true);
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void MainWindow::OnSideBarItemClicked(QTreeWidgetItem* item, int)
{
    if (!item)
        return;
    const QString path = item->data(0, Qt::UserRole).toString();
    if (!path.isEmpty())
        NavigateTo(path);
}

void MainWindow::SetSearchText(const QString& text)
{
    m_pSearchEdit->blockSignals(true);
    m_pSearchEdit->setText(text);
    m_pSearchEdit->blockSignals(false);
    static_cast<FileFilterProxy*>(m_pProxy)->SetText(text);
}

void MainWindow::OnSearchChanged(const QString& text)
{
    static_cast<FileFilterProxy*>(m_pProxy)->SetText(text);
}

// ---------------------------------------------------------------------------
//  路径下拉
// ---------------------------------------------------------------------------
void MainWindow::InitPathComboModel()
{
    m_pPathModel = new QStandardItemModel(this);
    QStandardItem* root = m_pPathModel->invisibleRootItem();

    const QString docPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    auto* docItem = new QStandardItem(tr("文档"));
    docItem->setIcon(PathIcon(docPath));
    docItem->setData(docPath, Qt::UserRole);

    root->appendRow(docItem);
    root->appendRow(CreateComputerItem());

    m_pPathView = new QTreeView;
    m_pPathView->setHeaderHidden(true);
    m_pPathView->setRootIsDecorated(false);
    m_pPathView->setIndentation(14);
    m_pPathView->setIconSize(QSize(16, 16));
    m_pPathView->setStyleSheet(QLatin1String(kComboViewStyle));

    m_pPathCombo->setModel(m_pPathModel);
    m_pPathCombo->setView(m_pPathView);
    m_pPathView->expandAll();
}

QStandardItem* MainWindow::CreateComputerItem() const
{
    auto* computerItem = new QStandardItem(tr("此电脑"));
    computerItem->setData(QDir::rootPath(), Qt::UserRole);
    computerItem->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));

    for (const QFileInfo& drive : QDir::drives())
    {
        const QString path = drive.absoluteFilePath();
        auto* item = new QStandardItem(QDir::toNativeSeparators(path));
        item->setIcon(m_pIconProvider ? m_pIconProvider->icon(drive)
                                      : style()->standardIcon(QStyle::SP_DriveHDIcon));
        item->setData(path, Qt::UserRole);
        computerItem->appendRow(item);
    }
    return computerItem;
}

QIcon MainWindow::PathIcon(const QString& path) const
{
    const QIcon icon = m_pIconProvider ? m_pIconProvider->icon(QFileInfo(path)) : QIcon();
    return icon.isNull() ? style()->standardIcon(QStyle::SP_DirIcon) : icon;
}

void MainWindow::RebuildPathCombo(const QString& path)
{
    QStandardItem* root = m_pPathModel->invisibleRootItem();

    if (m_pPathChainRoot)
        root->takeRow(0);
    m_pPathChainRoot = nullptr;

    QStandardItem* parent = root;
    QStandardItem* deepest = nullptr;
    QString accumulated;

    const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString& part : parts)
    {
        accumulated += part + QLatin1Char('/');

        auto* item = new QStandardItem(part);
        item->setIcon(PathIcon(accumulated));
        item->setData(accumulated, Qt::UserRole);

        if (parent == root)
        {
            root->insertRow(0, item);
            m_pPathChainRoot = item;
        }
        else
        {
            parent->appendRow(item);
        }
        parent = item;
        deepest = item;
    }

    if (m_pPathView)
        m_pPathView->expandAll();

    if (deepest)
    {
        const QModelIndex index = deepest->index();
        m_pPathCombo->setRootModelIndex(index.parent());
        m_pPathCombo->setCurrentIndex(index.row());
        m_pPathCombo->setRootModelIndex(QModelIndex());
        m_pPathCombo->setEditText(QDir::toNativeSeparators(path));
    }
    else
    {
        m_pPathCombo->setEditText(QDir::toNativeSeparators(path));
    }
}

// ---------------------------------------------------------------------------
//  选择与状态
// ---------------------------------------------------------------------------
QModelIndex MainWindow::CurrentIndex() const
{
    const QModelIndexList list = m_pTreeView->selectionModel()->selectedRows();
    return list.isEmpty() ? QModelIndex() : list.first();
}

QString MainWindow::CurrentPath() const
{
    return m_currentPath;
}

QStringList MainWindow::SelectedPaths() const
{
    QStringList paths;
    const QModelIndexList rows = m_pTreeView->selectionModel()->selectedRows();
    for (const QModelIndex& index : rows)
    {
        const QString path = m_pProxy->data(index, Qt::UserRole + 1).toString();
        if (!path.isEmpty() && !paths.contains(path))
            paths << path;
    }
    return paths;
}

bool MainWindow::IsArchiveFile(const QString& path) const
{
    return AppConfig::Instance().AcceptsArchive(path);
}

bool MainWindow::AllSelectedAreArchives() const
{
    const QStringList paths = SelectedPaths();
    if (paths.isEmpty())
        return false;
    for (const QString& path : paths)
    {
        if (QFileInfo(path).isDir() || !IsArchiveFile(path))
            return false;
    }
    return true;
}

void MainWindow::UpdateSelectionActions()
{
    const QStringList paths = SelectedPaths();
    const bool hasSelection = !paths.isEmpty();
    const bool archiveOnly = AllSelectedAreArchives();

    m_pBtnExtract->setEnabled(archiveOnly);
    m_pBtnInfo->setEnabled(archiveOnly && AppConfig::Instance().IsGeneral());
    m_pBtnDelete->setEnabled(hasSelection);
    m_pBtnCompress->setEnabled(true);
}

void MainWindow::UpdateStatusCounts()
{
    // 只读模型里已有的行，不做任何磁盘遍历，避免大目录/网络盘下卡界面
    int files = 0;
    int folders = 0;

    if (m_pProxy && m_pTreeView && m_pFileModel)
    {
        const QModelIndex root = m_pTreeView->rootIndex();
        const int rows = m_pProxy->rowCount(root);
        for (int row = 0; row < rows; ++row)
        {
            const QModelIndex sourceIndex = m_pProxy->mapToSource(m_pProxy->index(row, 0, root));
            if (m_pFileModel->isDir(sourceIndex))
                ++folders;
            else
                ++files;
        }
    }

    QString selectedText;
    const int selectedCount = m_pTreeView ? m_pTreeView->selectionModel()->selectedRows().size() : 0;
    if (selectedCount > 0)
        selectedText = tr(" · 已选 %1 项").arg(selectedCount);

    m_pStatusCount->setText(tr("%1 个文件，%2 个文件夹%3").arg(files).arg(folders).arg(selectedText));
}

void MainWindow::OnSelectionChanged()
{
    UpdateSelectionActions();
    UpdateStatusCounts();
}

void MainWindow::ShowToast(const QString& text, bool error)
{
    m_pStatusLabel->setStyleSheet(error ? QStringLiteral("color:%1;").arg(Theme::Danger().name())
                                        : QString());
    m_pStatusLabel->setText(text);

    m_toastTimer->restart();
    QTimer::singleShot(6000, this, [this] {
        if (m_toastTimer->elapsed() >= 6000 && !ArchiveService::Instance().IsBusy())
            m_pStatusLabel->setText(tr("就绪"));
    });
}

// ---------------------------------------------------------------------------
//  工具栏动作
// ---------------------------------------------------------------------------
void MainWindow::OnCompressClicked()
{
    const QStringList selected = SelectedPaths();
    CompressPaths(selected, QString());
}

void MainWindow::OnExtractClicked()
{
    const QStringList archives = SelectedPaths();
    if (archives.isEmpty())
    {
        QMessageBox::information(this, windowTitle(), tr("请先选择要解压的压缩包。"));
        return;
    }

    if (archives.size() == 1)
    {
        ExtractArchive(archives.first(), QFileInfo(archives.first()).absolutePath(), true);
        return;
    }

    const auto answer = QMessageBox::question(
        this, tr("批量解压"),
        tr("将把 %1 个压缩包分别解压到各自的同名文件夹，继续？").arg(archives.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (answer != QMessageBox::Yes)
        return;

    for (const QString& archive : archives)
    {
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Extract;
        task.archivePath = archive;
        task.outDir = QFileInfo(archive).absolutePath();
        task.createSubfolder = true;
        task.overwritePolicy = OverwritePolicy::Overwrite;
        ArchiveService::Instance().Start(task);
    }
    ShowToast(tr("已加入 %1 个解压任务").arg(archives.size()));
}

void MainWindow::OnInfoClicked()
{
    const QStringList archives = SelectedPaths();
    if (archives.size() != 1)
    {
        QMessageBox::information(this, windowTitle(), tr("请选择一个压缩包。"));
        return;
    }
    ShowArchiveInfo(archives.first());
}

void MainWindow::OnDeleteClicked()
{
    DeletePaths(SelectedPaths());
}

void MainWindow::OnRefreshClicked()
{
    const QString path = m_currentPath;
    m_currentPath.clear();
    NavigateTo(path, false);
    ShowToast(tr("已刷新"));
}

// ---------------------------------------------------------------------------
//  压缩 / 解压
// ---------------------------------------------------------------------------
void MainWindow::CompressPaths(const QStringList& sources, const QString& defaultArchive)
{
    ArchiveTask task;
    if (!CompressDlg::Ask(this, sources, defaultArchive, &task))
        return;

    RunTask(task);
}

void MainWindow::ExtractArchive(const QString& archivePath, const QString& outDir, bool askDialog)
{
    ArchiveTask task;
    if (askDialog)
    {
        if (!ExtractDlg::Ask(this, archivePath, outDir, &task))
            return;
    }
    else
    {
        task.kind = ArchiveTask::Kind::Extract;
        task.archivePath = archivePath;
        task.outDir = outDir;
        task.createSubfolder = AppConfig::Instance().extractToSubfolder;
        task.overwritePolicy = OverwritePolicy::Overwrite;
    }

    RunTask(task);
}

void MainWindow::ShowArchiveInfo(const QString& archivePath)
{
    if (!m_pInfoDlg)
        m_pInfoDlg = new ArchiverInfoDlg(this);

    m_pInfoDlg->SetArchive(archivePath);
    m_pInfoDlg->SetLoading();
    m_pInfoDlg->show();
    m_pInfoDlg->raise();
    m_pInfoDlg->activateWindow();

    ArchiveTask task;
    task.kind = ArchiveTask::Kind::Info;
    task.archivePath = archivePath;
    ArchiveService::Instance().Start(task);
}

// ---------------------------------------------------------------------------
//  任务调度
// ---------------------------------------------------------------------------
void MainWindow::RunTask(const ArchiveTask& task)
{
    if (ArchiveService::Instance().IsBusy())
    {
        const auto answer = QMessageBox::question(
            this, tr("已有任务在进行"),
            tr("当前有任务正在执行，是否排队等待？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (answer != QMessageBox::Yes)
            return;
    }

    m_currentTask = task;
    m_progressDialogShown = false;
    m_lastProgress = TaskProgressInfo();

    m_pProgressDlg = EnsureProgressDialog();
    m_pProgressDlg->BeginTask(task);

    ArchiveService::Instance().Start(task);

    // 短任务不弹窗，避免闪一下
    QTimer::singleShot(320, this, [this, task] {
        if (!ArchiveService::Instance().IsBusy() || m_progressDialogShown)
            return;
        if (task.kind == ArchiveTask::Kind::Info || task.kind == ArchiveTask::Kind::Test)
            return;
        m_progressDialogShown = true;
        m_pProgressDlg->show();
        m_pProgressDlg->raise();
    });
}

SevenZipCoreExecDlg* MainWindow::EnsureProgressDialog()
{
    if (!m_pProgressDlg)
    {
        m_pProgressDlg = new SevenZipCoreExecDlg(this);
        connect(m_pProgressDlg, &SevenZipCoreExecDlg::CancelRequested, this, [] {
            ArchiveService::Instance().Cancel();
        });
        connect(m_pProgressDlg, &SevenZipCoreExecDlg::MovedToBackground, this, [this] {
            ShowToast(tr("已转入后台运行 · 点击状态栏进度条可重新打开"));
        });
    }
    return m_pProgressDlg;
}

void MainWindow::ShowProgressDialog()
{
    if (!ArchiveService::Instance().IsBusy())
        return;

    m_pProgressDlg = EnsureProgressDialog();
    m_progressDialogShown = true;

    // 状态栏文案复位：后台期间它停在"已转入后台运行…"的提示上，恢复后要切回当前动作
    m_pStatusLabel->setStyleSheet(QString());
    m_pStatusLabel->setText(m_currentTask.kind == ArchiveTask::Kind::Extract ? tr("正在解压…")
                                                                             : tr("正在压缩…"));

    m_pProgressDlg->ApplyProgress(m_lastProgress);   // 后台期间界面可能未刷新，先补齐最新数据
    m_pProgressDlg->show();
    m_pProgressDlg->raise();
    m_pProgressDlg->activateWindow();
}

void MainWindow::OnTaskStarted(const ArchiveTask& task)
{
    m_currentTask = task;

    if (task.kind == ArchiveTask::Kind::Compress || task.kind == ArchiveTask::Kind::Extract)
    {
        m_pStatusProgress->setRange(0, 100);
        m_pStatusProgress->setValue(0);
        m_pStatusProgress->show();
        m_pStatusCancel->show();
        m_pStatusLabel->setText(task.kind == ArchiveTask::Kind::Extract ? tr("正在解压…") : tr("正在压缩…"));
    }
}

void MainWindow::OnTaskProgress(const TaskProgressInfo& info)
{
    m_lastProgress = info;

    if (info.total > 0)
    {
        m_pStatusProgress->setRange(0, 100);
        m_pStatusProgress->setValue(qBound(0, info.percent, 100));
    }
    else
    {
        m_pStatusProgress->setRange(0, 0);
    }

    if (m_pProgressDlg && m_progressDialogShown)
        m_pProgressDlg->ApplyProgress(info);
}

void MainWindow::OnTaskFinished(const TaskResultInfo& result)
{
    m_pStatusProgress->hide();
    m_pStatusProgress->setRange(0, 100);
    m_pStatusCancel->hide();

    // 信息任务：回填到信息窗口
    if (m_currentTask.kind == ArchiveTask::Kind::Info)
    {
        if (m_pInfoDlg)
        {
            if (result.success)
                m_pInfoDlg->SetResult(result);
            else
                m_pInfoDlg->SetError(result.error);
        }
        ShowToast(result.success ? tr("读取完成") : result.error, !result.success);
        return;
    }

    if (m_pProgressDlg && m_progressDialogShown)
    {
        m_pProgressDlg->ApplyResult(result);
        if (result.success && !result.cancelled)
        {
            QTimer::singleShot(1200, m_pProgressDlg, [this] {
                if (m_pProgressDlg && !ArchiveService::Instance().IsBusy())
                    m_pProgressDlg->hide();
            });
        }
        else if (!result.success)
        {
            // 失败时把窗口留在前台并记录日志
            m_pProgressDlg->show();
            m_pProgressDlg->raise();
        }
    }

    if (result.cancelled)
    {
        ShowToast(tr("任务已取消"));
    }
    else if (!result.success)
    {
        ShowToast(result.error, true);
        if (result.error.contains(QStringLiteral("密码")))
        {
            const auto answer = QMessageBox::question(
                this, tr("需要密码"),
                tr("这个压缩包需要密码才能处理，现在填写密码？"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (answer == QMessageBox::Yes)
            {
                ArchiveTask task = m_currentTask;
                task.password.clear();
                if (task.kind == ArchiveTask::Kind::Extract)
                    ExtractArchive(task.archivePath, task.outDir, true);
            }
        }
    }
    else
    {
        QString message;
        if (m_currentTask.kind == ArchiveTask::Kind::Compress)
        {
            message = tr("压缩完成：%1（%2）")
                          .arg(QFileInfo(result.archivePath).fileName())
                          .arg(Format::Bytes(result.outputBytes));
        }
        else
        {
            message = tr("解压完成：%1 个文件").arg(result.items);
        }
        ShowToast(message);

        if (m_currentTask.openAfter)
        {
            const QString target = m_currentTask.kind == ArchiveTask::Kind::Compress
                                       ? QFileInfo(m_currentTask.archivePath).absolutePath()
                                       : result.outDir;
            if (!target.isEmpty())
                QDesktopServices::openUrl(QUrl::fromLocalFile(target));
        }
    }

    // 刷新当前目录，新文件立即可见
    const QString path = m_currentPath;
    m_currentPath.clear();
    NavigateTo(path, false);
}

void MainWindow::OnTaskLog(const QString& line)
{
    m_pLogView->appendPlainText(QStringLiteral("[%1] %2")
                                    .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")))
                                    .arg(line));
}

// ---------------------------------------------------------------------------
//  右键菜单
// ---------------------------------------------------------------------------
void MainWindow::OnTreeContextMenu(const QPoint& pos)
{
    const QModelIndex index = m_pTreeView->indexAt(pos);

    QMenu menu(this);
    if (!index.isValid())
    {
        BuildBlankMenu(&menu);
    }
    else
    {
        if (!m_pTreeView->selectionModel()->isRowSelected(index.row(), index.parent()))
            m_pTreeView->setCurrentIndex(index);

        const QString path = m_pProxy->data(index, Qt::UserRole + 1).toString();
        const QFileInfo info(path);

        // 多选时右键作用于整个选中集合；右键落在未选中项上则只针对该项
        QStringList targets = SelectedPaths();
        if (!targets.contains(path))
            targets = QStringList{ path };

        if (info.isDir())
            BuildDirMenu(&menu, path, targets);
        else if (IsArchiveFile(path))
            BuildArchiveMenu(&menu, path, targets);
        else
            BuildFileMenu(&menu, path, targets);
    }

    if (!menu.isEmpty())
        menu.exec(m_pTreeView->viewport()->mapToGlobal(pos));
}

void MainWindow::BuildArchiveMenu(QMenu* menu, const QString& path, const QStringList& targets)
{
    const QFileInfo info(path);
    const QString name = info.completeBaseName();

    menu->addAction(Icons::Normal(Icons::Glyph::Open, 16), tr("打开"), this, [path] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    menu->addSeparator();

    menu->addAction(Icons::Accent(Icons::Glyph::Extract, 16), tr("解压到当前文件夹"), this, [this, path] {
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Extract;
        task.archivePath = path;
        task.outDir = QFileInfo(path).absolutePath();
        task.createSubfolder = false;
        task.overwritePolicy = OverwritePolicy::Overwrite;
        RunTask(task);
    });

    menu->addAction(tr("解压到 %1\\").arg(name), this, [this, path, name] {
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Extract;
        task.archivePath = path;
        task.outDir = QFileInfo(path).absolutePath();
        task.createSubfolder = true;
        task.overwritePolicy = OverwritePolicy::Overwrite;
        RunTask(task);
    });

    menu->addAction(tr("解压到…"), this, [this, path] {
        ExtractArchive(path, QFileInfo(path).absolutePath(), true);
    });

    menu->addSeparator();
    menu->addAction(tr("查看内容"), this, [this, path] { ShowArchiveInfo(path); });
    menu->addAction(tr("测试压缩包"), this, [this, path] {
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Test;
        task.archivePath = path;
        ArchiveService::Instance().Start(task);
        ShowToast(tr("正在校验：%1").arg(QFileInfo(path).fileName()));
    });

    AppendCommonActions(menu, path, targets);
}

void MainWindow::BuildFileMenu(QMenu* menu, const QString& path, const QStringList& targets)
{
    const QString formatKey = AppConfig::Instance().ActiveFormatKey();
    const QString zipName = QFileInfo(CompressDlg::SuggestArchivePathFor(targets, formatKey)).fileName();

    menu->addAction(Icons::Normal(Icons::Glyph::Open, 16), tr("打开"), this, [path] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    menu->addSeparator();

    // 多选时把整个选中集合都打进同一个包
    menu->addAction(Icons::Accent(Icons::Glyph::Compress, 16), tr("添加到压缩包…"), this, [this, targets] {
        CompressPaths(targets, QString());
    });

    menu->addAction(tr("添加到 %1").arg(zipName), this, [this, targets, formatKey] {
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Compress;
        task.sources = targets;
        task.archivePath = CompressDlg::SuggestArchivePathFor(targets, formatKey);
        task.formatKey = formatKey;
        task.password.clear();
        RunTask(task);
    });

    AppendCommonActions(menu, path, targets);
}

void MainWindow::BuildDirMenu(QMenu* menu, const QString& path, const QStringList& targets)
{
    const QString formatKey = AppConfig::Instance().ActiveFormatKey();
    const QString zipName = QFileInfo(CompressDlg::SuggestArchivePathFor(targets, formatKey)).fileName();

    menu->addAction(Icons::Normal(Icons::Glyph::Open, 16), tr("打开"), this, [this, path] {
        NavigateTo(path);
    });
    menu->addSeparator();

    menu->addAction(Icons::Accent(Icons::Glyph::Compress, 16), tr("压缩为 %1").arg(zipName), this, [this, targets, formatKey] {
        ArchiveTask task;
        task.kind = ArchiveTask::Kind::Compress;
        task.sources = targets;
        task.archivePath = CompressDlg::SuggestArchivePathFor(targets, formatKey);
        task.formatKey = formatKey;
        RunTask(task);
    });

    menu->addAction(tr("添加到压缩包…"), this, [this, targets] {
        CompressPaths(targets, QString());
    });

    AppendCommonActions(menu, path, targets);
}

void MainWindow::BuildBlankMenu(QMenu* menu)
{
    menu->addAction(Icons::Normal(Icons::Glyph::FolderPlus, 16), tr("新建文件夹"), this, &MainWindow::CreateFolderHere);
    menu->addAction(Icons::Normal(Icons::Glyph::Refresh, 16), tr("刷新"), this, &MainWindow::OnRefreshClicked);
    menu->addSeparator();
    menu->addAction(tr("粘贴路径"), this, [this] {
        const QString text = QApplication::clipboard()->text().trimmed();
        if (!text.isEmpty() && QFileInfo::exists(QDir::fromNativeSeparators(text)))
            NavigateTo(QDir::fromNativeSeparators(text));
    });
}

void MainWindow::AppendCommonActions(QMenu* menu, const QString& path, const QStringList& targets)
{
    menu->addSeparator();
    menu->addAction(tr("复制路径"), this, [targets] {
        QStringList native;
        for (const QString& target : targets)
            native << QDir::toNativeSeparators(target);
        QApplication::clipboard()->setText(native.join(QLatin1Char('\n')));
    });

    const bool mutablePath = !QDir(path).isRoot();
    menu->addAction(tr("重命名"), this, [this, path] { RenamePath(path); })->setEnabled(mutablePath);
    menu->addAction(Icons::Normal(Icons::Glyph::Delete, 16),
                    targets.size() > 1 ? tr("删除 %1 项").arg(targets.size()) : tr("删除"),
                    this, [this, targets] {
                        DeletePaths(targets);
                    })->setEnabled(mutablePath);

    menu->addSeparator();
    menu->addAction(tr("属性"), this, [this, path] { ShowFileProperties(path); });
}

// ---------------------------------------------------------------------------
//  文件操作
// ---------------------------------------------------------------------------
void MainWindow::DeletePaths(const QStringList& paths)
{
    if (paths.isEmpty())
        return;

    const auto answer = QMessageBox::question(
        this, tr("删除确认"),
        paths.size() == 1
            ? tr("确定删除 “%1” 吗？").arg(QFileInfo(paths.first()).fileName())
            : tr("确定删除选中的 %1 个项目吗？").arg(paths.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    int failed = 0;
    for (const QString& path : paths)
    {
        if (AppConfig::Instance().deleteToRecycleBin)
        {
            if (!QFile::moveToTrash(path))
                ++failed;
        }
        else
        {
            const QFileInfo info(path);
            const bool ok = info.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
            if (!ok)
                ++failed;
        }
    }

    if (failed > 0)
        QMessageBox::warning(this, windowTitle(), tr("有 %1 个项目删除失败（可能被占用）。").arg(failed));

    const QString current = m_currentPath;
    m_currentPath.clear();
    NavigateTo(current, false);
}

void MainWindow::RenamePath(const QString& path)
{
    const QFileInfo info(path);
    bool ok = false;
    const QString newName = QInputDialog::getText(this, tr("重命名"), tr("新名称："),
                                                  QLineEdit::Normal, info.fileName(), &ok);
    if (!ok || newName.trimmed().isEmpty() || newName == info.fileName())
        return;

    const QString target = info.absolutePath() + QLatin1Char('/') + newName.trimmed();
    if (QFileInfo::exists(target))
    {
        QMessageBox::warning(this, windowTitle(), tr("同名项目已存在。"));
        return;
    }

    if (!QFile::rename(path, target))
        QMessageBox::warning(this, windowTitle(), tr("重命名失败。"));
}

void MainWindow::CreateFolderHere()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建文件夹"), tr("文件夹名称："),
                                               QLineEdit::Normal, tr("新建文件夹"), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;

    const QString path = QDir(m_currentPath).filePath(name.trimmed());
    if (!QDir().mkdir(path))
        QMessageBox::warning(this, windowTitle(), tr("创建失败，可能已存在同名文件夹。"));
}

void MainWindow::ShowFileProperties(const QString& path)
{
#ifdef Q_OS_WIN
    const std::wstring native = QDir::toNativeSeparators(path).toStdWString();
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_INVOKEIDLIST;
    info.lpVerb = L"properties";
    info.lpFile = native.c_str();
    info.nShow = SW_SHOW;
    ShellExecuteExW(&info);
#else
    Q_UNUSED(path)
#endif
}

// ---------------------------------------------------------------------------
//  拖拽
// ---------------------------------------------------------------------------
void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (!event->mimeData()->hasUrls())
        return;

    QStringList localPaths;
    for (const QUrl& url : event->mimeData()->urls())
    {
        if (url.isLocalFile())
            localPaths << url.toLocalFile();
    }
    if (localPaths.isEmpty())
        return;

    m_dropOnArchives = true;
    for (const QString& path : localPaths)
    {
        if (!IsArchiveFile(path))
        {
            m_dropOnArchives = false;
            break;
        }
    }

    if (m_pDropOverlay)
    {
        m_pDropOverlay->setGeometry(centralWidget()->rect());
        m_pDropOverlay->SetHint(m_dropOnArchives
                                    ? tr("松开以解压 %1 个压缩包").arg(localPaths.size())
                                    : tr("松开以压缩 %1 个项目").arg(localPaths.size()),
                                !m_dropOnArchives);
        m_pDropOverlay->show();
        m_pDropOverlay->raise();
    }

    event->acceptProposedAction();
}

void MainWindow::dragMoveEvent(QDragMoveEvent* event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent* event)
{
    if (m_pDropOverlay)
        m_pDropOverlay->hide();
    QMainWindow::dragLeaveEvent(event);
}

void MainWindow::dropEvent(QDropEvent* event)
{
    if (m_pDropOverlay)
        m_pDropOverlay->hide();

    QStringList paths;
    for (const QUrl& url : event->mimeData()->urls())
    {
        if (url.isLocalFile())
            paths << QDir::cleanPath(url.toLocalFile());
    }
    if (paths.isEmpty())
        return;

    event->acceptProposedAction();

    if (m_dropOnArchives)
    {
        if (paths.size() == 1)
        {
            ExtractArchive(paths.first(), QFileInfo(paths.first()).absolutePath(), true);
            return;
        }

        const auto answer = QMessageBox::question(
            this, tr("批量解压"),
            tr("将把 %1 个压缩包分别解压到各自的同名文件夹，继续？").arg(paths.size()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (answer != QMessageBox::Yes)
            return;

        for (const QString& archive : paths)
        {
            ArchiveTask task;
            task.kind = ArchiveTask::Kind::Extract;
            task.archivePath = archive;
            task.outDir = QFileInfo(archive).absolutePath();
            task.createSubfolder = true;
            ArchiveService::Instance().Start(task);
        }
        ShowToast(tr("已加入 %1 个解压任务").arg(paths.size()));
        return;
    }

    // 压缩：默认输出到当前浏览目录
    QString defaultArchive;
    if (paths.size() == 1)
    {
        const QFileInfo info(paths.first());
        const QString base = info.isDir() ? info.fileName() : info.completeBaseName();
        defaultArchive = QDir(m_currentPath).filePath(base + AppConfig::Instance().ActiveExtension());
    }

    CompressPaths(paths, defaultArchive);
}

// ---------------------------------------------------------------------------
//  键盘 / 隐藏指令
// ---------------------------------------------------------------------------
void MainWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Backspace)
    {
        GoUp();
        return;
    }
    if (event->key() == Qt::Key_Delete)
    {
        DeletePaths(SelectedPaths());
        return;
    }
    if (event->key() == Qt::Key_F5)
    {
        OnRefreshClicked();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    // 点击状态栏进度条 = 重新打开后台运行的进度窗口
    if (watched == m_pStatusProgress && event->type() == QEvent::MouseButtonRelease)
    {
        ShowProgressDialog();
        return true;
    }

    // 文件列表尺寸变化时，同步加载遮罩的几何位置
    if (watched == m_pTreeView && event->type() == QEvent::Resize && m_pLoadingOverlay)
    {
        m_pLoadingOverlay->setGeometry(m_pTreeView->viewport()->geometry());
        if (m_pLoadingOverlay->isVisible())
            m_pLoadingOverlay->raise();
    }

    // 指令输入框里按 Esc 关闭
    if (m_pCommandPopup && watched == m_pCommandPopup->Edit() && event->type() == QEvent::KeyPress)
    {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Escape)
        {
            CloseCommandInput();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::OpenCommandInput()
{
    if (!m_pCommandPopup || ArchiveService::Instance().IsBusy())
        return;

    m_pCommandPopup->Reset();
    PositionCommandPopup();
    m_pCommandPopup->show();
    m_pCommandPopup->raise();
    m_pCommandPopup->Edit()->setFocus(Qt::ShortcutFocusReason);
}

void MainWindow::CloseCommandInput()
{
    if (!m_pCommandPopup)
        return;

    m_pCommandPopup->hide();
    if (m_pTreeView)
        m_pTreeView->setFocus();
}

void MainWindow::PositionCommandPopup()
{
    if (!m_pCommandPopup || !centralWidget())
        return;

    const QWidget* parent = centralWidget();
    const QSize hint = m_pCommandPopup->sizeHint();
    const int x = (parent->width() - hint.width()) / 2;
    const int y = qMax(16, parent->height() - hint.height() - 40);
    m_pCommandPopup->setGeometry(x, y, hint.width(), hint.height());
}

void MainWindow::SubmitCommand(const QString& text)
{
    AppConfig& cfg = AppConfig::Instance();
    const QString cmd = text.trimmed().toLower();

    if (!cmd.isEmpty() && cmd == cfg.unlockKeyword.toLower())
    {
        CloseCommandInput();
        SwitchEdition(true);
        return;
    }

    if (!cmd.isEmpty() && cmd == cfg.lockKeyword.toLower())
    {
        CloseCommandInput();
        SwitchEdition(false);
        return;
    }

    m_pCommandPopup->ShowError(tr("指令无效"));
    PositionCommandPopup();
}

void MainWindow::SwitchEdition(bool general)
{
    AppConfig& cfg = AppConfig::Instance();
    if (general == cfg.IsGeneral())
        return;

    cfg.SetEdition(general ? Edition::General : Edition::Custom);

    ApplyEditionUi();
    UpdateSelectionActions();
    ShowToast(general ? tr("已启用通用版：支持全部压缩格式")
                      : tr("已切换回定制版：仅处理 %1").arg(cfg.customExtension));
}

// ---------------------------------------------------------------------------
//  窗口事件
// ---------------------------------------------------------------------------
void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    if (m_pDropOverlay && centralWidget())
        m_pDropOverlay->setGeometry(centralWidget()->rect());
    if (m_pCommandPopup && m_pCommandPopup->isVisible())
        PositionCommandPopup();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (ArchiveService::Instance().IsBusy())
    {
        const auto answer = QMessageBox::question(
            this, tr("任务进行中"),
            tr("还有任务没有完成，确定要退出吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
        {
            event->ignore();
            return;
        }
        ArchiveService::Instance().Cancel();
    }
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       AppConfig::Instance().company, AppConfig::Instance().productName);
    settings.setValue(QStringLiteral("ui/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("ui/lastPath"), m_currentPath);

    QMainWindow::closeEvent(event);
}

// ---------------------------------------------------------------------------
//  外部路径
// ---------------------------------------------------------------------------
void MainWindow::OpenPaths(const QStringList& paths)
{
    if (paths.isEmpty())
        return;

    QStringList archives;
    QStringList others;
    for (const QString& path : paths)
    {
        if (!QFileInfo::exists(path))
            continue;
        if (QFileInfo(path).isDir())
            others << path;
        else if (IsArchiveFile(path))
            archives << path;
        else
            others << path;
    }

    if (!archives.isEmpty())
        ExtractArchive(archives.first(), QFileInfo(archives.first()).absolutePath(), true);
    else if (!others.isEmpty())
        CompressPaths(others, QString());
}
