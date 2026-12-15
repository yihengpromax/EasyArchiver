#include "extractdlg.h"

#include "Common/appconfig.h"
#include "Common/archivetypes.h"
#include "Common/formatutils.h"
#include "Common/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

ExtractDlg::ExtractDlg(QWidget* parent)
    : QDialog(parent)
{
    BuildUi();
}

ExtractDlg::~ExtractDlg() = default;

void ExtractDlg::BuildUi()
{
    AppConfig& cfg = AppConfig::Instance();

    setWindowTitle(tr("解压"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setMinimumWidth(600);
    resize(620, 0);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 16);
    root->setSpacing(12);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(10);

    // ---------------------------------------------------------------- 压缩包
    auto* archiveTitle = new QLabel(tr("压缩包"));
    archiveTitle->setObjectName(QStringLiteral("StrongLabel"));
    m_pArchiveEdit = new QLineEdit;
    m_pArchiveEdit->setPlaceholderText(tr("选择要解压的压缩包"));
    auto* btnArchive = new QPushButton(tr("浏览…"));

    grid->addWidget(archiveTitle, 0, 0);
    grid->addWidget(m_pArchiveEdit, 0, 1);
    grid->addWidget(btnArchive, 0, 2);

    // ---------------------------------------------------------------- 输出目录
    auto* outTitle = new QLabel(tr("解压到"));
    outTitle->setObjectName(QStringLiteral("StrongLabel"));
    m_pOutDirEdit = new QLineEdit;
    m_pOutDirEdit->setPlaceholderText(tr("目标文件夹"));
    auto* btnOut = new QPushButton(tr("浏览…"));

    grid->addWidget(outTitle, 1, 0);
    grid->addWidget(m_pOutDirEdit, 1, 1);
    grid->addWidget(btnOut, 1, 2);

    m_pSubfolderCheck = new QCheckBox(tr("解压到以压缩包命名的子文件夹"));
    m_pSubfolderCheck->setChecked(cfg.extractToSubfolder);
    grid->addWidget(m_pSubfolderCheck, 2, 1, 1, 2);

    // ---------------------------------------------------------------- 覆盖策略
    auto* policyTitle = new QLabel(tr("同名文件"));
    m_pPolicyCombo = new QComboBox;
    m_pPolicyCombo->addItem(tr("覆盖"), static_cast<int>(OverwritePolicy::Overwrite));
    m_pPolicyCombo->addItem(tr("跳过"), static_cast<int>(OverwritePolicy::Skip));
    m_pPolicyCombo->addItem(tr("保留两者（自动改名）"), static_cast<int>(OverwritePolicy::Rename));
    grid->addWidget(policyTitle, 3, 0);
    grid->addWidget(m_pPolicyCombo, 3, 1, 1, 2);

    // ---------------------------------------------------------------- 密码
    auto* passwordTitle = new QLabel(tr("密码"));
    m_pPasswordEdit = new QLineEdit;
    m_pPasswordEdit->setEchoMode(QLineEdit::Password);
    m_pPasswordEdit->setPlaceholderText(tr("没有密码请留空"));
    m_pShowPassword = new QCheckBox(tr("显示"));
    auto* passwordRow = new QHBoxLayout;
    passwordRow->setSpacing(8);
    passwordRow->addWidget(m_pPasswordEdit, 1);
    passwordRow->addWidget(m_pShowPassword);

    grid->addWidget(passwordTitle, 4, 0);
    grid->addLayout(passwordRow, 4, 1, 1, 2);

    grid->setColumnStretch(1, 1);
    root->addLayout(grid);

    m_pSummaryLabel = new QLabel;
    m_pSummaryLabel->setObjectName(QStringLiteral("HintLabel"));
    m_pSummaryLabel->setWordWrap(true);
    root->addWidget(m_pSummaryLabel);

    m_pOpenFolderCheck = new QCheckBox(tr("完成后打开解压目录"));
    m_pOpenFolderCheck->setChecked(cfg.openFolderAfterExtract);
    root->addWidget(m_pOpenFolderCheck);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto* btnCancel = new QPushButton(tr("取消"));
    auto* btnOk = new QPushButton(tr("开始解压"));
    btnOk->setObjectName(QStringLiteral("PrimaryButton"));
    btnOk->setDefault(true);
    buttons->addWidget(btnCancel);
    buttons->addWidget(btnOk);
    root->addLayout(buttons);

    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnOk, &QPushButton::clicked, this, &ExtractDlg::OnAccept);
    connect(btnArchive, &QPushButton::clicked, this, &ExtractDlg::BrowseArchive);
    connect(btnOut, &QPushButton::clicked, this, &ExtractDlg::BrowseOutDir);
    connect(m_pShowPassword, &QCheckBox::toggled, this, [this](bool on) {
        m_pPasswordEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(m_pArchiveEdit, &QLineEdit::textChanged, this, [this] { RefreshState(); });
    connect(m_pOutDirEdit, &QLineEdit::textChanged, this, [this] { RefreshState(); });
    connect(m_pSubfolderCheck, &QCheckBox::toggled, this, [this] { RefreshState(); });
}

void ExtractDlg::SetArchivePath(const QString& archivePath)
{
    m_pArchiveEdit->setText(QDir::toNativeSeparators(archivePath));

    if (m_pOutDirEdit->text().trimmed().isEmpty())
    {
        const QFileInfo fi(archivePath);
        m_pOutDirEdit->setText(QDir::toNativeSeparators(fi.absolutePath()));
    }
    RefreshState();
}

void ExtractDlg::SetOutDir(const QString& outDir)
{
    m_pOutDirEdit->setText(QDir::toNativeSeparators(outDir));
    RefreshState();
}

void ExtractDlg::RefreshState()
{
    const QString archive = QDir::fromNativeSeparators(m_pArchiveEdit->text().trimmed());
    const QFileInfo fi(archive);

    if (fi.exists())
    {
        const QString name = ArchiveTypes::BaseNameOfArchive(archive);
        QString target = QDir::fromNativeSeparators(m_pOutDirEdit->text().trimmed());
        if (m_pSubfolderCheck->isChecked())
            target = QDir(target).filePath(name);

        m_pSummaryLabel->setText(tr("压缩包 %1 · 最终位置 %2")
                                     .arg(Format::Bytes(fi.size()))
                                     .arg(QDir::toNativeSeparators(target)));
    }
    else if (!archive.isEmpty())
    {
        m_pSummaryLabel->setText(tr("文件不存在或尚未选择"));
    }
}

void ExtractDlg::BrowseArchive()
{
    AppConfig& cfg = AppConfig::Instance();
    const QString filter = cfg.ArchiveNameFilters().join(QLatin1Char(' '));

    // 定制版只认配置的后缀，别给"所有文件"留口子
    const QString patterns = cfg.IsGeneral()
                                 ? tr("压缩包 (%1);;所有文件 (*.*)").arg(filter)
                                 : tr("%1 压缩包 (%2)").arg(cfg.customExtension, filter);

    const QString path = QFileDialog::getOpenFileName(this, tr("选择压缩包"),
                                                      QDir::homePath(), patterns);
    if (!path.isEmpty())
        SetArchivePath(QDir::fromNativeSeparators(path));
}

void ExtractDlg::BrowseOutDir()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择解压目录"),
                                                          m_pOutDirEdit->text().trimmed());
    if (!dir.isEmpty())
        m_pOutDirEdit->setText(QDir::toNativeSeparators(dir));
}

ArchiveTask ExtractDlg::Task() const
{
    ArchiveTask task;
    task.kind = ArchiveTask::Kind::Extract;
    task.archivePath = QDir::fromNativeSeparators(m_pArchiveEdit->text().trimmed());
    task.outDir = QDir::fromNativeSeparators(m_pOutDirEdit->text().trimmed());
    task.password = m_pPasswordEdit->text();
    task.createSubfolder = m_pSubfolderCheck->isChecked();
    task.openAfter = m_pOpenFolderCheck->isChecked();
    task.overwritePolicy = static_cast<OverwritePolicy>(m_pPolicyCombo->currentData().toInt());
    return task;
}

bool ExtractDlg::ValidateInputs()
{
    const QFileInfo info(QDir::fromNativeSeparators(m_pArchiveEdit->text().trimmed()));
    if (!info.exists() || !info.isFile())
    {
        QMessageBox::warning(this, windowTitle(), tr("请选择有效的压缩包。"));
        return false;
    }

    const AppConfig& cfg = AppConfig::Instance();
    if (!cfg.AcceptsArchive(info.absoluteFilePath()))
    {
        QMessageBox::warning(this, windowTitle(),
                             tr("只能处理 %1 格式的压缩包。").arg(cfg.customExtension));
        return false;
    }

    if (m_pOutDirEdit->text().trimmed().isEmpty())
    {
        QMessageBox::warning(this, windowTitle(), tr("请选择解压目录。"));
        return false;
    }

    return true;
}

void ExtractDlg::OnAccept()
{
    if (!ValidateInputs())
        return;
    accept();
}

bool ExtractDlg::Ask(QWidget* parent, const QString& archivePath, const QString& outDir, ArchiveTask* task)
{
    ExtractDlg dlg(parent);
    if (!archivePath.isEmpty())
        dlg.SetArchivePath(archivePath);
    if (!outDir.isEmpty())
        dlg.SetOutDir(outDir);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    if (task)
        *task = dlg.Task();
    return true;
}
