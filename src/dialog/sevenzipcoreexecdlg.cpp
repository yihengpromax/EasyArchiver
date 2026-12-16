#include "sevenzipcoreexecdlg.h"

#include "Common/formatutils.h"
#include "Common/iconfactory.h"
#include "Common/theme.h"

#include <QCloseEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace {

QLabel* MakeCaption(const QString& text)
{
    auto* label = new QLabel(text);
    label->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextSecondary().name()));
    return label;
}

QLabel* MakeValue(const QString& text)
{
    auto* label = new QLabel(text);
    label->setObjectName(QStringLiteral("StrongLabel"));
    return label;
}

} // namespace

SevenZipCoreExecDlg::SevenZipCoreExecDlg(QWidget* parent)
    : QDialog(parent)
{
    BuildUi();
}

SevenZipCoreExecDlg::~SevenZipCoreExecDlg() = default;

void SevenZipCoreExecDlg::BuildUi()
{
    setWindowTitle(tr("任务进度"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setMinimumWidth(520);
    setModal(false);
    resize(560, 330);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(14);

    // ---------------------------------------------------------------- 标题区
    auto* header = new QHBoxLayout;
    header->setSpacing(12);

    m_pTitle = new QLabel(tr("正在处理"));
    QFont titleFont = m_pTitle->font();
    titleFont.setPointSize(titleFont.pointSize() + 2);
    titleFont.setBold(true);
    m_pTitle->setFont(titleFont);

    m_pSubtitle = new QLabel;
    m_pSubtitle->setObjectName(QStringLiteral("HintLabel"));

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(2);
    titleBox->addWidget(m_pTitle);
    titleBox->addWidget(m_pSubtitle);

    header->addLayout(titleBox, 1);
    root->addLayout(header);

    // ---------------------------------------------------------------- 进度
    auto* progressRow = new QHBoxLayout;
    progressRow->setSpacing(10);

    m_pProgress = new QProgressBar;
    m_pProgress->setRange(0, 100);
    m_pProgress->setValue(0);
    m_pProgress->setTextVisible(false);
    m_pProgress->setFixedHeight(12);
    m_pProgress->setStyleSheet(QStringLiteral(
        "QProgressBar { background:#EDEFF3; border:none; border-radius:6px; }"
        "QProgressBar::chunk { background:%1; border-radius:6px; }").arg(Theme::Accent().name()));

    m_pPercent = new QLabel(QStringLiteral("0%"));
    m_pPercent->setMinimumWidth(46);
    m_pPercent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont percentFont = m_pPercent->font();
    percentFont.setBold(true);
    m_pPercent->setFont(percentFont);

    progressRow->addWidget(m_pProgress, 1);
    progressRow->addWidget(m_pPercent);
    root->addLayout(progressRow);

    // ---------------------------------------------------------------- 数据区
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(8);

    m_pValueElapsed   = MakeValue(QStringLiteral("--"));
    m_pValueRemaining = MakeValue(QStringLiteral("--"));
    m_pValueCount     = MakeValue(QStringLiteral("--"));
    m_pValueSpeed     = MakeValue(QStringLiteral("--"));
    m_pValueProcessed = MakeValue(QStringLiteral("--"));
    m_pValueTotal     = MakeValue(QStringLiteral("--"));
    m_pValueOutput    = MakeValue(QStringLiteral("--"));
    m_pValueRatio     = MakeValue(QStringLiteral("--"));

    int row = 0;
    grid->addWidget(MakeCaption(tr("已用时间")), row, 0);
    grid->addWidget(m_pValueElapsed,              row, 1);
    grid->addWidget(MakeCaption(tr("剩余时间")), row, 2);
    grid->addWidget(m_pValueRemaining,            row, 3);
    ++row;
    grid->addWidget(MakeCaption(tr("速度")),     row, 0);
    grid->addWidget(m_pValueSpeed,                row, 1);
    grid->addWidget(MakeCaption(tr("文件数量")), row, 2);
    grid->addWidget(m_pValueCount,                row, 3);
    ++row;
    grid->addWidget(MakeCaption(tr("已处理")),   row, 0);
    grid->addWidget(m_pValueProcessed,            row, 1);
    grid->addWidget(MakeCaption(tr("总大小")),   row, 2);
    grid->addWidget(m_pValueTotal,                row, 3);
    ++row;
    grid->addWidget(MakeCaption(tr("压缩后")),   row, 0);
    grid->addWidget(m_pValueOutput,               row, 1);
    grid->addWidget(MakeCaption(tr("压缩率")),   row, 2);
    grid->addWidget(m_pValueRatio,                row, 3);

    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    root->addLayout(grid);

    // ---------------------------------------------------------------- 当前文件 / 错误
    m_pCurrentFile = new QLabel;
    m_pCurrentFile->setObjectName(QStringLiteral("PathLabel"));
    root->addWidget(m_pCurrentFile);

    m_pErrorLabel = new QLabel;
    m_pErrorLabel->setWordWrap(true);
    m_pErrorLabel->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Danger().name()));
    m_pErrorLabel->hide();
    root->addWidget(m_pErrorLabel);

    root->addStretch(1);

    // ---------------------------------------------------------------- 按钮
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch(1);

    m_pBtnBackground = new QPushButton(tr("后台运行"));
    m_pBtnBackground->setObjectName(QStringLiteral("BackgroundButton"));
    m_pBtnCancel     = new QPushButton(tr("取消"));
    m_pBtnCancel->setObjectName(QStringLiteral("CancelButton"));

    buttons->addWidget(m_pBtnBackground);
    buttons->addWidget(m_pBtnCancel);
    root->addLayout(buttons);

    connect(m_pBtnBackground, &QPushButton::clicked, this, [this] {
        hide();
        emit MovedToBackground();
    });
    connect(m_pBtnCancel, &QPushButton::clicked, this, [this] {
        if (!m_running)
        {
            close();
            return;
        }
        m_pBtnCancel->setEnabled(false);
        m_pBtnCancel->setText(tr("正在取消…"));
        emit CancelRequested();
    });
}

void SevenZipCoreExecDlg::BeginTask(const ArchiveTask& task)
{
    m_running = true;
    m_fullPath = task.kind == ArchiveTask::Kind::Extract ? task.archivePath : task.archivePath;

    m_pTitle->setText(task.kind == ArchiveTask::Kind::Extract ? tr("正在解压") : tr("正在压缩"));
    m_pSubtitle->setText(m_fullPath);
    m_pSubtitle->setToolTip(m_fullPath);

    m_pProgress->setRange(0, 100);
    m_pProgress->setValue(0);
    m_pPercent->setText(QStringLiteral("0%"));

    m_pValueElapsed->setText(QStringLiteral("0:00"));
    m_pValueRemaining->setText(QStringLiteral("--"));
    m_pValueCount->setText(QStringLiteral("--"));
    m_pValueSpeed->setText(QStringLiteral("--"));
    m_pValueProcessed->setText(QStringLiteral("--"));
    m_pValueTotal->setText(QStringLiteral("--"));
    m_pValueOutput->setText(QStringLiteral("--"));
    m_pValueRatio->setText(QStringLiteral("--"));

    m_pCurrentFile->setText(tr("准备中…"));
    m_pErrorLabel->hide();

    m_pBtnCancel->setEnabled(true);
    m_pBtnCancel->setText(tr("取消"));
    m_pBtnBackground->setVisible(true);
}

void SevenZipCoreExecDlg::ApplyProgress(const TaskProgressInfo& info)
{
    if (!m_running)
        return;

    if (info.total > 0)
    {
        m_pProgress->setRange(0, 100);
        m_pProgress->setValue(qBound(0, info.percent, 100));
        m_pPercent->setText(Format::Percent(info.percent));
        m_pValueTotal->setText(Format::Bytes(info.total));
        m_pValueRemaining->setText(Format::Duration(info.remainingMs));
    }
    else
    {
        m_pProgress->setRange(0, 0);   // 未知总量：忙等待
        m_pPercent->setText(QStringLiteral("--"));
    }

    m_pValueElapsed->setText(Format::Duration(info.elapsedMs));
    m_pValueSpeed->setText(Format::Speed(info.speed));
    m_pValueProcessed->setText(Format::Bytes(info.processed));

    if (info.outputBytes > 0)
    {
        m_pValueOutput->setText(Format::Bytes(info.outputBytes));
        if (info.processed > 0)
        {
            const int ratio = static_cast<int>(info.outputBytes * 100 / info.processed);
            m_pValueRatio->setText(Format::Percent(ratio));
        }
    }

    if (!info.currentFile.isEmpty())
        SetDetail(info.currentFile);
}

void SevenZipCoreExecDlg::ApplyResult(const TaskResultInfo& result)
{
    m_running = false;
    m_pBtnBackground->setVisible(false);
    m_pBtnCancel->setEnabled(true);

    if (result.cancelled)
    {
        m_pTitle->setText(tr("已取消"));
        m_pProgress->setRange(0, 100);
        m_pPercent->setText(QStringLiteral("--"));
        m_pBtnCancel->setText(tr("关闭"));
        return;
    }

    if (!result.success)
    {
        m_pTitle->setText(result.title.isEmpty() ? tr("任务失败") : tr("任务失败"));
        m_pBtnCancel->setText(tr("关闭"));
        SetError(result.error.isEmpty() ? tr("未知错误") : result.error);
        return;
    }

    m_pProgress->setRange(0, 100);
    m_pProgress->setValue(100);
    m_pPercent->setText(QStringLiteral("100%"));
    m_pValueElapsed->setText(Format::Duration(result.elapsedMs));
    m_pValueRemaining->setText(QStringLiteral("0:00"));
    if (result.items > 0)
        m_pValueCount->setText(QString::number(result.items));
    if (result.outputBytes > 0)
        m_pValueOutput->setText(Format::Bytes(result.outputBytes));
    if (result.inputBytes > 0)
        m_pValueTotal->setText(Format::Bytes(result.inputBytes));
    if (result.inputBytes > 0 && result.outputBytes > 0)
        m_pValueRatio->setText(Format::Percent(static_cast<int>(result.outputBytes * 100 / result.inputBytes)));

    m_pTitle->setText(result.title == QStringLiteral("解压") ? tr("解压完成") : tr("压缩完成"));
    m_pCurrentFile->setText(result.outDir.isEmpty() ? result.archivePath : result.outDir);
    m_pBtnCancel->setText(tr("完成"));
}

void SevenZipCoreExecDlg::SetDetail(const QString& text)
{
    m_fullPath = text;
    const int width = qMax(200, m_pCurrentFile->width());
    const QString elided = m_pCurrentFile->fontMetrics().elidedText(text, Qt::ElideMiddle, width);
    m_pCurrentFile->setText(elided);
    m_pCurrentFile->setToolTip(text);
}

void SevenZipCoreExecDlg::SetError(const QString& text)
{
    m_pErrorLabel->setText(text);
    m_pErrorLabel->show();
}

void SevenZipCoreExecDlg::closeEvent(QCloseEvent* event)
{
    if (m_running)
    {
        // 关闭窗口不等于取消任务：转后台继续
        hide();
        emit MovedToBackground();
        event->ignore();
        return;
    }
    QDialog::closeEvent(event);
}

void SevenZipCoreExecDlg::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    if (!m_fullPath.isEmpty())
        SetDetail(m_fullPath);
}
