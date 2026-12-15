#include "archiverinfodlg.h"

#include "Common/archivemetadata.h"
#include "Common/formatutils.h"
#include "Common/theme.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

class NumericItem final : public QTableWidgetItem
{
public:
    explicit NumericItem(qint64 value)
        : QTableWidgetItem(Format::Bytes(value))
    {
        setData(Qt::UserRole, value);
        setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    }

    bool operator<(const QTableWidgetItem& other) const override
    {
        return data(Qt::UserRole).toLongLong() < other.data(Qt::UserRole).toLongLong();
    }
};

} // namespace

ArchiverInfoDlg::ArchiverInfoDlg(QWidget* parent)
    : QDialog(parent)
{
    BuildUi();
}

ArchiverInfoDlg::~ArchiverInfoDlg() = default;

void ArchiverInfoDlg::BuildUi()
{
    setWindowTitle(tr("压缩包信息"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setMinimumSize(720, 500);
    resize(820, 560);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 14);
    root->setSpacing(10);

    m_pTitle = new QLabel(tr("压缩包"));
    QFont titleFont = m_pTitle->font();
    titleFont.setBold(true);
    m_pTitle->setFont(titleFont);
    root->addWidget(m_pTitle);

    m_pSummary = new QLabel;
    m_pSummary->setObjectName(QStringLiteral("HintLabel"));
    m_pSummary->setWordWrap(true);
    root->addWidget(m_pSummary);

    auto* filterRow = new QHBoxLayout;
    filterRow->setSpacing(8);
    m_pFilter = new QLineEdit;
    m_pFilter->setPlaceholderText(tr("在文件名中搜索…"));
    m_pFilter->setClearButtonEnabled(true);
    filterRow->addWidget(m_pFilter, 1);
    root->addLayout(filterRow);

    m_pTable = new QTableWidget(0, 4);
    m_pTable->setHorizontalHeaderLabels({ tr("名称"), tr("大小"), tr("压缩后"), tr("CRC") });
    m_pTable->verticalHeader()->setVisible(false);
    m_pTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_pTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_pTable->setAlternatingRowColors(true);
    m_pTable->setSortingEnabled(true);
    m_pTable->setShowGrid(false);
    m_pTable->verticalHeader()->setDefaultSectionSize(26);
    m_pTable->horizontalHeader()->setStretchLastSection(false);
    m_pTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_pTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    m_pTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_pTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_pTable->setColumnWidth(1, 100);
    m_pTable->setColumnWidth(2, 100);
    m_pTable->setColumnWidth(3, 110);
    root->addWidget(m_pTable, 1);

    m_pState = new QLabel;
    m_pState->setObjectName(QStringLiteral("HintLabel"));
    root->addWidget(m_pState);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto* btnExtract = new QPushButton(tr("解压全部…"));
    btnExtract->setObjectName(QStringLiteral("PrimaryButton"));
    auto* btnClose = new QPushButton(tr("关闭"));
    buttons->addWidget(btnExtract);
    buttons->addWidget(btnClose);
    root->addLayout(buttons);

    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);
    connect(btnExtract, &QPushButton::clicked, this, [this] {
        setProperty("extractRequested", true);
        accept();
    });
    connect(m_pFilter, &QLineEdit::textChanged, this, &ArchiverInfoDlg::ApplyFilter);
}

void ArchiverInfoDlg::SetArchive(const QString& archivePath)
{
    m_archivePath = archivePath;
    setWindowTitle(tr("压缩包信息 - %1").arg(QFileInfo(archivePath).fileName()));
    m_pTitle->setText(QFileInfo(archivePath).fileName());
    m_pState->setText(tr("正在读取…"));
}

void ArchiverInfoDlg::SetLoading()
{
    m_pTable->setRowCount(0);
    m_pState->setText(tr("正在读取压缩包结构…"));
}

void ArchiverInfoDlg::SetError(const QString& message)
{
    m_pTable->setRowCount(0);
    m_pState->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Danger().name()));
    m_pState->setText(message);
}

void ArchiverInfoDlg::SetResult(const TaskResultInfo& result)
{
    m_pState->setStyleSheet(QString());
    m_pFilter->clear();
    m_pTable->setSortingEnabled(false);
    m_pTable->setRowCount(0);

    const ArchiveMetadata meta = ArchiveMetadataParser::Parse(result.metaText, result.itemInfos);
    m_files = meta.files;
    m_folders = meta.folders;
    m_size = meta.size;
    m_packed = meta.packedSize;

    m_pTable->setUpdatesEnabled(false);
    int row = 0;
    for (const ArchiveItemInfo& item : meta.itemList)
    {
        m_pTable->insertRow(row);

        auto* nameItem = new QTableWidgetItem(item.path);
        if (item.isDir)
            nameItem->setIcon(style()->standardIcon(QStyle::SP_DirIcon));
        else
            nameItem->setIcon(style()->standardIcon(QStyle::SP_FileIcon));
        m_pTable->setItem(row, 0, nameItem);

        m_pTable->setItem(row, 1, new NumericItem(item.size));
        m_pTable->setItem(row, 2, new NumericItem(item.packedSize));

        auto* crcItem = new QTableWidgetItem(item.isDir ? QStringLiteral("-") : item.crc);
        crcItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_pTable->setItem(row, 3, crcItem);

        ++row;
    }
    m_pTable->setUpdatesEnabled(true);
    m_pTable->setSortingEnabled(true);
    m_pTable->sortItems(0, Qt::AscendingOrder);

    m_pTitle->setText(QFileInfo(result.archivePath.isEmpty() ? m_archivePath : result.archivePath).fileName());
    m_pState->setText(tr("共 %1 个条目").arg(meta.itemsCount));
    UpdateSummary();
}

void ArchiverInfoDlg::UpdateSummary()
{
    QString text = tr("%1 个文件 · %2 个文件夹").arg(m_files).arg(m_folders);

    if (m_size > 0)
    {
        text += tr(" · 解压后 %1").arg(Format::Bytes(m_size));
        if (m_packed > 0)
        {
            text += tr(" · 压缩后 %1").arg(Format::Bytes(m_packed));
            text += tr(" · 压缩率 %1%").arg(static_cast<int>(m_packed * 100 / m_size));
        }
    }

    const QFileInfo fi(m_archivePath);
    if (fi.exists())
        text += tr(" · 文件大小 %1").arg(Format::Bytes(fi.size()));

    m_pSummary->setText(text);
}

void ArchiverInfoDlg::ApplyFilter(const QString& text)
{
    const QString key = text.trimmed();
    for (int row = 0; row < m_pTable->rowCount(); ++row)
    {
        QTableWidgetItem* item = m_pTable->item(row, 0);
        const bool match = key.isEmpty() || (item && item->text().contains(key, Qt::CaseInsensitive));
        m_pTable->setRowHidden(row, !match);
    }
}
