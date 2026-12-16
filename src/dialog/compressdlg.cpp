#include "compressdlg.h"

#include "Common/appconfig.h"
#include "Common/archivetypes.h"
#include "Common/formatutils.h"
#include "Common/iconfactory.h"
#include "Common/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

namespace {

/*!
 * \brief 轻量统计：只数顶层项目与顶层文件大小
 *
 * 之前对文件夹做递归遍历，选中大目录时对话框会卡住；这里不递归，
 * 文件夹的实际大小留给压缩时的进度窗口统计。
 */
void QuickSummary(const QStringList& sources, int* fileCount, qint64* totalBytes, bool* hasFolder)
{
    int count = 0;
    qint64 total = 0;
    bool folder = false;

    for (const QString& s : sources)
    {
        const QFileInfo fi(s);
        if (fi.isDir())
        {
            folder = true;
            const QFileInfoList entries = QDir(s).entryInfoList(
                QDir::Files | QDir::NoDotAndDotDot, QDir::NoSort);
            count += entries.size();
        }
        else if (fi.isFile())
        {
            total += fi.size();
            ++count;
        }
    }

    if (fileCount)  *fileCount = count;
    if (totalBytes) *totalBytes = total;
    if (hasFolder)  *hasFolder = folder;
}

} // namespace

CompressDlg::CompressDlg(QWidget* parent)
    : QDialog(parent)
{
    BuildUi();
    InitFromConfig();
}

CompressDlg::~CompressDlg() = default;

void CompressDlg::BuildUi()
{
    setWindowTitle(tr("新建压缩包"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setMinimumSize(600, 540);
    resize(620, 560);

    AppConfig& cfg = AppConfig::Instance();

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 16);
    root->setSpacing(12);

    // ---------------------------------------------------------------- 源列表
    auto* sourceHeader = new QHBoxLayout;
    auto* sourceTitle = new QLabel(tr("要压缩的内容"));
    sourceTitle->setObjectName(QStringLiteral("StrongLabel"));
    sourceHeader->addWidget(sourceTitle);
    sourceHeader->addStretch(1);

    auto* btnAddFile = new QPushButton(tr("添加文件"));
    auto* btnAddDir  = new QPushButton(tr("添加文件夹"));
    auto* btnRemove  = new QPushButton(tr("移除"));
    btnAddFile->setIcon(Icons::Normal(Icons::Glyph::File, 16));
    btnAddDir->setIcon(Icons::Normal(Icons::Glyph::FolderPlus, 16));
    sourceHeader->addWidget(btnAddFile);
    sourceHeader->addWidget(btnAddDir);
    sourceHeader->addWidget(btnRemove);
    root->addLayout(sourceHeader);

    m_pSourceList = new QListWidget;
    m_pSourceList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pSourceList->setIconSize(QSize(18, 18));
    m_pSourceList->setMinimumHeight(140);
    root->addWidget(m_pSourceList, 1);

    m_pSummaryLabel = new QLabel;
    m_pSummaryLabel->setObjectName(QStringLiteral("HintLabel"));
    root->addWidget(m_pSummaryLabel);

    // ---------------------------------------------------------------- 输出
    auto* outputGrid = new QGridLayout;
    outputGrid->setHorizontalSpacing(10);
    outputGrid->setVerticalSpacing(10);

    auto* outputTitle = new QLabel(tr("压缩包"));
    outputTitle->setObjectName(QStringLiteral("StrongLabel"));
    outputGrid->addWidget(outputTitle, 0, 0);

    m_pArchiveEdit = new QLineEdit;
    m_pArchiveEdit->setPlaceholderText(tr("输出路径，例如 D:/资料/备份.zip"));
    auto* btnBrowse = new QPushButton(tr("浏览…"));
    outputGrid->addWidget(m_pArchiveEdit, 0, 1);
    outputGrid->addWidget(btnBrowse, 0, 2);

    m_pFormatLabel = new QLabel(tr("格式"));
    m_pFormatCombo = new QComboBox;
    m_pLevelLabel  = new QLabel(tr("压缩级别"));
    m_pLevelCombo  = new QComboBox;

    m_pLevelCombo->addItem(tr("存储（不压缩）"), 0);
    m_pLevelCombo->addItem(tr("最快"), 1);
    m_pLevelCombo->addItem(tr("较快"), 3);
    m_pLevelCombo->addItem(tr("标准"), 5);
    m_pLevelCombo->addItem(tr("较高"), 7);
    m_pLevelCombo->addItem(tr("极限"), 9);
    m_pLevelCombo->setCurrentIndex(3);

    outputGrid->addWidget(m_pFormatLabel, 1, 0);
    outputGrid->addWidget(m_pFormatCombo, 1, 1);
    outputGrid->addWidget(m_pLevelLabel, 2, 0);
    outputGrid->addWidget(m_pLevelCombo, 2, 1);

    // 线程数：仅通用版可选，定制版跟随配置
    m_pThreadLabel = new QLabel(tr("线程数"));
    m_pThreadCombo = new QComboBox;
    m_pThreadCombo->setObjectName(QStringLiteral("ThreadCombo"));
    m_pThreadCombo->setToolTip(tr("压缩时使用的线程数：自动 = 全部逻辑核心，线程越多越快但占用 CPU 越高；解压始终单线程"));
    {
        const int cores = qMax(1, QThread::idealThreadCount());
        m_pThreadCombo->addItem(tr("自动（%1 线程）").arg(cores), 0);
        for (const int v : { 1, 2, 4, 8, 16, 32 })
        {
            if (v > cores)
                continue;
            m_pThreadCombo->addItem(tr("%1 线程").arg(v), v);
        }
    }
    outputGrid->addWidget(m_pThreadLabel, 3, 0);
    outputGrid->addWidget(m_pThreadCombo, 3, 1);

    m_pPasswordLabel = new QLabel(tr("密码"));
    m_pPasswordEdit  = new QLineEdit;
    m_pPasswordEdit->setEchoMode(QLineEdit::Password);
    m_pPasswordEdit->setPlaceholderText(tr("留空表示不加密"));
    m_pShowPassword = new QCheckBox(tr("显示"));
    auto* passwordRow = new QHBoxLayout;
    passwordRow->setSpacing(8);
    passwordRow->addWidget(m_pPasswordEdit, 1);
    passwordRow->addWidget(m_pShowPassword);

    outputGrid->addWidget(m_pPasswordLabel, 4, 0);
    outputGrid->addLayout(passwordRow, 4, 1, 1, 2);

    outputGrid->setColumnStretch(1, 1);
    root->addLayout(outputGrid);

    // ---------------------------------------------------------------- 选项
    m_pAppendCheck = new QCheckBox(tr("追加到已存在的压缩包（仅文件）"));
    m_pOpenFolderCheck = new QCheckBox(tr("完成后打开所在文件夹"));
    m_pOpenFolderCheck->setChecked(cfg.openFolderAfterExtract);

    root->addWidget(m_pAppendCheck);
    root->addWidget(m_pOpenFolderCheck);

    // ---------------------------------------------------------------- 按钮
    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto* btnCancel = new QPushButton(tr("取消"));
    auto* btnOk = new QPushButton(tr("开始压缩"));
    btnOk->setObjectName(QStringLiteral("PrimaryButton"));
    btnOk->setDefault(true);
    buttons->addWidget(btnCancel);
    buttons->addWidget(btnOk);
    root->addLayout(buttons);

    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnOk, &QPushButton::clicked, this, &CompressDlg::OnAccept);
    connect(btnBrowse, &QPushButton::clicked, this, &CompressDlg::BrowseOutput);
    connect(btnAddFile, &QPushButton::clicked, this, &CompressDlg::AddFiles);
    connect(btnAddDir, &QPushButton::clicked, this, &CompressDlg::AddFolder);
    connect(btnRemove, &QPushButton::clicked, this, &CompressDlg::RemoveSelected);

    connect(m_pShowPassword, &QCheckBox::toggled, this, [this](bool on) {
        m_pPasswordEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(m_pSourceList, &QListWidget::itemSelectionChanged, this, [this] {
        RefreshSummary();
    });
    connect(m_pArchiveEdit, &QLineEdit::textChanged, this, [this] {
        RefreshInputs();
        RefreshSummary();
    });
    connect(m_pFormatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        const QString key = m_pFormatCombo->currentData().toString();
        const QString ext = ArchiveTypes::ExtensionFor(key);
        QString path = m_pArchiveEdit->text().trimmed();
        if (!path.isEmpty())
        {
            const QFileInfo fi(path);
            QString base = fi.absolutePath() + QLatin1Char('/') + fi.completeBaseName();
            if (!fi.suffix().isEmpty())
                path = base + QLatin1Char('.') + ext;
            m_pArchiveEdit->setText(QDir::toNativeSeparators(path));
        }
        RefreshInputs();
    });
}

void CompressDlg::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    // QListWidget 在获得焦点时会把第一行设为 current，这里等事件循环跑完再清掉，
    // 避免对话框一打开就像"选中了一项"。
    QTimer::singleShot(0, this, [this] {
        if (!m_pSourceList->selectionModel())
            return;
        m_pSourceList->selectionModel()->clearSelection();
        m_pSourceList->selectionModel()->clearCurrentIndex();
    });
}

void CompressDlg::InitFromConfig()
{
    AppConfig& cfg = AppConfig::Instance();
    const bool general = cfg.IsGeneral();

    // 格式
    m_pFormatCombo->clear();
    const QStringList formats = cfg.SupportedFormats();
    for (const QString& key : formats)
        m_pFormatCombo->addItem(ArchiveTypes::LabelFor(key), key);

    const bool multiFormat = general && cfg.customAllowFormatChoice;
    m_pFormatCombo->setVisible(multiFormat || formats.size() > 1);
    m_pFormatLabel->setVisible(m_pFormatCombo->isVisible());

    if (m_pFormatCombo->count() <= 1)
    {
        m_pFormatCombo->setEnabled(false);
    }
    else
    {
        const int index = m_pFormatCombo->findData(cfg.ActiveFormatKey());
        if (index >= 0)
            m_pFormatCombo->setCurrentIndex(index);
    }

    // 密码
    const bool allowPassword = general || cfg.customAllowPassword;
    m_pPasswordEdit->setVisible(allowPassword);
    m_pPasswordLabel->setVisible(allowPassword);
    m_pShowPassword->setVisible(allowPassword);

    // 线程数（通用版可选；定制版跟随配置）
    m_pThreadLabel->setVisible(general);
    m_pThreadCombo->setVisible(general);
    {
        const int want = cfg.compressionThreads;
        int index = m_pThreadCombo->findData(want > 0 ? want : 0);
        if (index < 0)
        {
            m_pThreadCombo->addItem(tr("%1 线程").arg(want), want);
            index = m_pThreadCombo->count() - 1;
        }
        m_pThreadCombo->setCurrentIndex(index);
    }

    // 追加
    m_pAppendCheck->setVisible(general || cfg.customAllowUpdate);

    m_pSourceList->setAcceptDrops(false);
}

void CompressDlg::RefreshInputs()
{
    AppConfig& cfg = AppConfig::Instance();
    const QString path = m_pArchiveEdit->text().trimmed();
    const bool exists = !path.isEmpty() && QFileInfo::exists(path);
    m_pAppendCheck->setEnabled(exists);
    if (!exists)
        m_pAppendCheck->setChecked(false);

    // 定制版：后缀锁定
    if (!cfg.IsGeneral() && !path.isEmpty())
    {
        const QFileInfo fi(path);
        if (QLatin1Char('.') + fi.suffix().toLower() != cfg.customExtension)
        {
            const QString fixed = fi.absolutePath() + QLatin1Char('/') + fi.completeBaseName() + cfg.customExtension;
            if (fixed != path)
            {
                const int cursor = m_pArchiveEdit->cursorPosition();
                m_pArchiveEdit->blockSignals(true);
                m_pArchiveEdit->setText(QDir::toNativeSeparators(fixed));
                m_pArchiveEdit->setCursorPosition(cursor);
                m_pArchiveEdit->blockSignals(false);
            }
        }
    }
}

void CompressDlg::RefreshSummary()
{
    const QStringList sources = Sources();
    if (sources.isEmpty())
    {
        m_pSummaryLabel->setText(tr("尚未添加内容"));
        return;
    }

    int files = 0;
    qint64 bytes = 0;
    bool hasFolder = false;
    QuickSummary(sources, &files, &bytes, &hasFolder);

    if (hasFolder)
    {
        m_pSummaryLabel->setText(tr("%1 个项目 · 选中的文件合计 %2（文件夹内容在压缩时统计）")
                                     .arg(sources.size())
                                     .arg(Format::Bytes(bytes)));
    }
    else
    {
        m_pSummaryLabel->setText(tr("%1 个项目 · 共 %2").arg(sources.size()).arg(Format::Bytes(bytes)));
    }
}

void CompressDlg::SetSources(const QStringList& sources)
{
    m_pSourceList->clear();
    QFileIconProvider provider;

    for (const QString& raw : sources)
    {
        const QFileInfo fi(raw);
        if (!fi.exists())
            continue;
        auto* item = new QListWidgetItem(provider.icon(fi), QDir::toNativeSeparators(fi.absoluteFilePath()));
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setToolTip(QDir::toNativeSeparators(fi.absoluteFilePath()));
        m_pSourceList->addItem(item);
    }

    m_pSourceList->clearSelection();
    if (m_pSourceList->selectionModel())
    {
        m_pSourceList->selectionModel()->clearSelection();
        m_pSourceList->selectionModel()->clearCurrentIndex();
    }

    if (m_pArchiveEdit->text().trimmed().isEmpty())
        SuggestArchivePath();

    RefreshInputs();
    RefreshSummary();
    m_pArchiveEdit->setFocus();
}

void CompressDlg::SetArchivePath(const QString& path)
{
    m_pArchiveEdit->setText(QDir::toNativeSeparators(path));
    RefreshInputs();
}

QStringList CompressDlg::Sources() const
{
    QStringList list;
    for (int i = 0; i < m_pSourceList->count(); ++i)
        list << m_pSourceList->item(i)->data(Qt::UserRole).toString();
    return list;
}

QString CompressDlg::SuggestArchivePathFor(const QStringList& sources, const QString& formatKey)
{
    if (sources.isEmpty())
        return {};

    const AppConfig& cfg = AppConfig::Instance();
    const QString fmt = formatKey.isEmpty() ? cfg.ActiveFormatKey() : formatKey;
    const QString ext = cfg.IsGeneral()
                            ? QLatin1Char('.') + ArchiveTypes::ExtensionFor(fmt)
                            : cfg.customExtension;

    QString baseDir;
    QString baseName;

    if (sources.size() == 1)
    {
        const QFileInfo fi(sources.first());
        baseDir = fi.absolutePath();
        baseName = fi.isDir() ? fi.fileName() : fi.completeBaseName();
    }
    else
    {
        // 多选：用"所在文件夹名"命名，和资源管理器多选压缩的习惯一致
        baseDir = QFileInfo(sources.first()).absolutePath();
        baseName = QFileInfo(baseDir).fileName();
        if (baseName.isEmpty())
            baseName = QStringLiteral("archive");
    }

    QString candidate = QDir(baseDir).filePath(baseName + ext);
    int index = 2;
    while (QFileInfo::exists(candidate) && index < 1000)
    {
        candidate = QDir(baseDir).filePath(QStringLiteral("%1 (%2)%3").arg(baseName).arg(index).arg(ext));
        ++index;
    }
    return candidate;
}

void CompressDlg::SuggestArchivePath()
{
    const QStringList sources = Sources();
    if (sources.isEmpty())
        return;

    QString formatKey = m_pFormatCombo->currentData().toString();
    if (formatKey.isEmpty())
        formatKey = AppConfig::Instance().ActiveFormatKey();

    m_pArchiveEdit->setText(QDir::toNativeSeparators(SuggestArchivePathFor(sources, formatKey)));
}

void CompressDlg::BrowseOutput()
{
    const QString current = m_pArchiveEdit->text().trimmed();
    const QString dir = current.isEmpty() ? QDir::homePath() : QFileInfo(current).absolutePath();

    const QString filter = QStringLiteral("%1 (*%2)")
                               .arg(ArchiveTypes::LabelFor(m_pFormatCombo->currentData().toString()))
                               .arg(QFileInfo(current).suffix().isEmpty()
                                        ? QLatin1Char('.') + AppConfig::Instance().ActiveExtension()
                                        : QLatin1Char('.') + QFileInfo(current).suffix());

    const QString path = QFileDialog::getSaveFileName(this, tr("保存为"), current, filter);
    if (path.isEmpty())
        return;

    m_pArchiveEdit->setText(QDir::toNativeSeparators(path));
    RefreshInputs();
}

void CompressDlg::AddFiles()
{
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("选择文件"), QDir::homePath(), tr("所有文件 (*.*)"));
    if (files.isEmpty())
        return;

    QStringList current = Sources();
    for (const QString& f : files)
    {
        if (!current.contains(f))
            current << f;
    }
    SetSources(current);
    if (m_pArchiveEdit->text().trimmed().isEmpty())
        SuggestArchivePath();
}

void CompressDlg::AddFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择文件夹"), QDir::homePath());
    if (dir.isEmpty())
        return;

    QStringList current = Sources();
    if (!current.contains(dir))
        current << dir;
    SetSources(current);
    if (m_pArchiveEdit->text().trimmed().isEmpty())
        SuggestArchivePath();
}

void CompressDlg::RemoveSelected()
{
    const QList<QListWidgetItem*> selected = m_pSourceList->selectedItems();
    for (QListWidgetItem* item : selected)
        delete m_pSourceList->takeItem(m_pSourceList->row(item));
    RefreshSummary();
}

ArchiveTask CompressDlg::Task() const
{
    ArchiveTask task;
    task.kind = ArchiveTask::Kind::Compress;
    task.sources = Sources();
    task.archivePath = QDir::fromNativeSeparators(m_pArchiveEdit->text().trimmed());
    task.formatKey = m_pFormatCombo->currentData().toString();
    if (task.formatKey.isEmpty())
        task.formatKey = AppConfig::Instance().ActiveFormatKey();
    task.level = m_pLevelCombo->currentData().toInt();
    task.threads = m_pThreadCombo->currentData().toInt();
    task.password = m_pPasswordEdit->text();
    task.append = m_pAppendCheck->isChecked() && m_pAppendCheck->isEnabled();
    task.openAfter = m_pOpenFolderCheck->isChecked();
    return task;
}

bool CompressDlg::ValidateInputs()
{
    if (Sources().isEmpty())
    {
        QMessageBox::warning(this, windowTitle(), tr("请先添加要压缩的文件或文件夹。"));
        return false;
    }

    const QString path = m_pArchiveEdit->text().trimmed();
    if (path.isEmpty())
    {
        QMessageBox::warning(this, windowTitle(), tr("请选择压缩包的保存位置。"));
        return false;
    }

    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath()))
    {
        QMessageBox::warning(this, windowTitle(), tr("无法创建输出目录：%1").arg(info.absolutePath()));
        return false;
    }

    // 7-Zip 的 ZIP 加密只接受 ASCII 可打印字符，提前提示，避免走到压缩才报英文错误
    QString formatKey = m_pFormatCombo->currentData().toString();
    if (formatKey.isEmpty())
        formatKey = AppConfig::Instance().ActiveFormatKey();
    if (formatKey == QLatin1String("zip") && !m_pPasswordEdit->text().isEmpty())
    {
        for (const QChar ch : m_pPasswordEdit->text())
        {
            if (ch.unicode() < 0x20 || ch.unicode() > 0x7e)
            {
                QMessageBox::warning(this, windowTitle(),
                                     tr("ZIP 格式的密码只支持 ASCII 可打印字符（字母、数字、符号）。\n"
                                        "请改用 7Z 格式，或把密码改为 ASCII 字符。"));
                m_pPasswordEdit->setFocus();
                return false;
            }
        }
    }

    return true;
}

void CompressDlg::OnAccept()
{
    if (!ValidateInputs())
        return;

    const ArchiveTask task = Task();
    if (!task.append && QFileInfo::exists(task.archivePath))
    {
        const auto answer = QMessageBox::question(
            this, tr("覆盖确认"),
            tr("“%1” 已存在，是否覆盖？").arg(QFileInfo(task.archivePath).fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }

    accept();
}

bool CompressDlg::Ask(QWidget* parent, const QStringList& sources,
                      const QString& defaultArchive, ArchiveTask* task)
{
    CompressDlg dlg(parent);
    dlg.SetSources(sources);
    if (!defaultArchive.isEmpty())
        dlg.SetArchivePath(defaultArchive);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    if (task)
        *task = dlg.Task();
    return true;
}
