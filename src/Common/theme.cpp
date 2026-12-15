#include "theme.h"
#include "appconfig.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStyleFactory>

namespace {

QColor s_accent;

QColor Blend(const QColor& a, const QColor& b, int weightB)
{
    const int w = qBound(0, weightB, 100);
    return QColor((a.red() * (100 - w) + b.red() * w) / 100,
                  (a.green() * (100 - w) + b.green() * w) / 100,
                  (a.blue() * (100 - w) + b.blue() * w) / 100);
}

} // namespace

namespace Theme {

QColor Accent()
{
    if (!s_accent.isValid())
    {
        const QColor c(AppConfig::Instance().accentColor);
        s_accent = c.isValid() ? c : QColor(0x2F, 0x6F, 0xEB);
    }
    return s_accent;
}

QColor AccentLight()      { return Blend(Accent(), QColor(Qt::white), 88); }
QColor TextPrimary()      { return QColor(0x1F, 0x23, 0x28); }
QColor TextSecondary()    { return QColor(0x6B, 0x72, 0x80); }
QColor Border()           { return QColor(0xE2, 0xE6, 0xEB); }
QColor PanelBackground()  { return QColor(0xFF, 0xFF, 0xFF); }
QColor WindowBackground() { return QColor(0xF6, 0xF7, 0xF9); }
QColor Success()          { return QColor(0x18, 0x9B, 0x54); }
QColor Warning()          { return QColor(0xC4, 0x7A, 0x0B); }
QColor Danger()           { return QColor(0xD1, 0x3A, 0x3A); }

void ApplyApplicationStyle()
{
    AppConfig& cfg = AppConfig::Instance();
    s_accent = QColor();

    QFont font(cfg.fontFamily);
    font.setPointSize(cfg.fontSize);
    font.setHintingPreference(QFont::PreferDefaultHinting);
    QApplication::setFont(font);

    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        QApplication::setStyle(fusion);

    QPalette pal = QApplication::palette();
    pal.setColor(QPalette::Window, WindowBackground());
    pal.setColor(QPalette::Base, PanelBackground());
    pal.setColor(QPalette::Text, TextPrimary());
    pal.setColor(QPalette::WindowText, TextPrimary());
    pal.setColor(QPalette::Highlight, Accent());
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ButtonText, TextPrimary());
    QApplication::setPalette(pal);

    qApp->setStyleSheet(StyleSheet());
}

QString StyleSheet()
{
    const QString accent     = Accent().name();
    const QString accentSoft = AccentLight().name();
    const QString text       = TextPrimary().name();
    const QString textSub    = TextSecondary().name();
    const QString border     = Border().name();
    const QString panel      = PanelBackground().name();
    const QString window     = WindowBackground().name();

    QString sheet = QStringLiteral(R"(
/* ------------------------------------------------------------------ 基础 */
QWidget {
    color: %TEXT%;
    font-family: "%FONT%";
    font-size: %FONTSIZE%pt;
}
QMainWindow, QDialog, QMessageBox {
    background: %WINDOW%;
}
QToolTip {
    background: #2B2F36;
    color: #FFFFFF;
    border: none;
    padding: 5px 8px;
    border-radius: 4px;
}

/* ------------------------------------------------------------------ 顶部工具栏 */
#TopBar {
    background: %PANEL%;
    border-bottom: 1px solid %BORDER%;
}
#TopBar QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 7px;
    padding: 5px 12px 4px 12px;
    color: %TEXT%;
}
#TopBar QToolButton:hover {
    background: %ACCENT_SOFT%;
    border-color: %ACCENT_SOFT%;
}
#TopBar QToolButton:pressed {
    background: %ACCENT_SOFT%;
}
#TopBar QToolButton:disabled {
    color: #B4BAC3;
}
#TopBar QToolButton#AccentButton {
    background: %ACCENT%;
    color: #FFFFFF;
    font-weight: 600;
}
#TopBar QToolButton#AccentButton:hover {
    background: %ACCENT_HOVER%;
}
#TopBar QToolButton#AccentButton:disabled {
    background: #C9D6EE;
    color: #FFFFFF;
}
#TopBar QToolButton#MoreButton {
    padding: 0px;
}

/* ------------------------------------------------------------------ 路径栏 */
#NavBar {
    background: %PANEL%;
    border-bottom: 1px solid %BORDER%;
}
#NavBar QToolButton {
    border: 1px solid transparent;
    border-radius: 6px;
    background: transparent;
    padding: 3px;
}
#NavBar QToolButton:hover {
    background: %ACCENT_SOFT%;
}
#NavBar QToolButton:disabled {
    background: transparent;
}

/* ------------------------------------------------------------------ 侧边栏 */
#SideBar {
    background: %WINDOW%;
    border-right: 1px solid %BORDER%;
}
#SideBar QTreeWidget {
    background: transparent;
    border: none;
    outline: 0;
    padding: 4px 6px;
}
#SideBar QTreeWidget::item {
    height: 30px;
    border-radius: 6px;
    padding-left: 4px;
    color: %TEXT%;
}
#SideBar QTreeWidget::item:hover {
    background: %ACCENT_SOFT%;
}
#SideBar QTreeWidget::item:selected {
    background: %ACCENT_SOFT%;
    color: %ACCENT%;
}
#SideBar QLabel#SideHeader {
    color: %TEXT_SUB%;
    font-size: 8pt;
    padding: 10px 12px 4px 12px;
}

/* ------------------------------------------------------------------ 文件列表 */
QTreeView {
    background: %PANEL%;
    border: none;
    outline: 0;
    alternate-background-color: #FBFCFD;
}
QTreeView::item {
    height: 27px;
    border: none;
    padding-left: 2px;
}
QTreeView::item:hover {
    background: %ACCENT_SOFT%;
}
QTreeView::item:selected {
    background: %ACCENT_SOFT%;
    color: %TEXT%;
}
QHeaderView::section {
    background: %PANEL%;
    color: %TEXT_SUB%;
    border: none;
    border-bottom: 1px solid %BORDER%;
    border-right: 1px solid #F0F2F5;
    padding: 6px 8px;
    font-weight: normal;
}
QHeaderView::section:hover {
    background: #F2F5FA;
}

QListWidget {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 6px;
    outline: 0;
    padding: 2px;
}
QListWidget::item {
    height: 28px;
    border-radius: 4px;
    padding-left: 4px;
}
QListWidget::item:hover {
    background: %ACCENT_SOFT%;
}
QListWidget::item:selected {
    background: %ACCENT_SOFT%;
    color: %TEXT%;
}

/* ------------------------------------------------------------------ 输入控件 */
QLineEdit {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 6px;
    padding: 5px 9px;
    selection-background-color: %ACCENT%;
    selection-color: #FFFFFF;
}
QLineEdit:focus {
    border-color: %ACCENT%;
}
QLineEdit:disabled {
    background: #F2F3F5;
    color: #9AA1AB;
}
QComboBox {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 6px;
    padding: 4px 8px;
    min-height: 20px;
}
QComboBox:hover {
    border-color: %ACCENT%;
}
QComboBox::drop-down {
    width: 20px;
    border: none;
}
QComboBox QAbstractItemView {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    padding: 4px;
    outline: 0;
    selection-background-color: %ACCENT_SOFT%;
    selection-color: %TEXT%;
}

/* ------------------------------------------------------------------ 按钮 */
QPushButton {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 6px;
    padding: 6px 18px;
    min-width: 64px;
    color: %TEXT%;
}
QPushButton:hover {
    border-color: %ACCENT%;
    color: %ACCENT%;
}
QPushButton:pressed {
    background: %ACCENT_SOFT%;
}
QPushButton:disabled {
    color: #B4BAC3;
    border-color: #EDEFF2;
}
QPushButton#PrimaryButton {
    background: %ACCENT%;
    border: 1px solid %ACCENT%;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#PrimaryButton:hover {
    background: %ACCENT_HOVER%;
    border-color: %ACCENT_HOVER%;
    color: #FFFFFF;
}
QPushButton#PrimaryButton:disabled {
    background: #C9D6EE;
    border-color: #C9D6EE;
    color: #FFFFFF;
}

/* ------------------------------------------------------------------ 进度条 */
QProgressBar {
    background: #EDEFF3;
    border: none;
    border-radius: 5px;
    height: 10px;
    text-align: center;
    color: transparent;
}
QProgressBar::chunk {
    background: %ACCENT%;
    border-radius: 5px;
}
QProgressBar#StatusProgress {
    height: 6px;
}

/* ------------------------------------------------------------------ 菜单 */
QMenu {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    padding: 6px;
}
QMenu::item {
    padding: 6px 28px 6px 30px;
    border-radius: 5px;
    color: %TEXT%;
}
QMenu::item:selected {
    background: %ACCENT_SOFT%;
    color: %ACCENT%;
}
QMenu::item:disabled {
    color: #B4BAC3;
}
QMenu::separator {
    height: 1px;
    background: %BORDER%;
    margin: 5px 10px;
}
QMenu::icon {
    padding-left: 8px;
}

/* ------------------------------------------------------------------ 滚动条 */
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #C9CDD4;
    border-radius: 5px;
    min-height: 30px;
}
QScrollBar::handle:vertical:hover {
    background: #AEB4BE;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: #C9CDD4;
    border-radius: 5px;
    min-width: 30px;
}
QScrollBar::handle:horizontal:hover {
    background: #AEB4BE;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: transparent;
}

/* ------------------------------------------------------------------ 状态栏 */
#StatusBar {
    background: %PANEL%;
    border-top: 1px solid %BORDER%;
}
#StatusBar QLabel {
    color: %TEXT_SUB%;
}
#StatusBar QLabel#StatusStrong {
    color: %TEXT%;
}
#StatusBar QToolButton {
    border: none;
    background: transparent;
    padding: 2px;
    border-radius: 4px;
}
#StatusBar QToolButton:hover {
    background: %ACCENT_SOFT%;
}

/* ------------------------------------------------------------------ 日志面板 */
#LogPanel {
    background: #FBFCFD;
    border-top: 1px solid %BORDER%;
}
QPlainTextEdit#LogView {
    background: transparent;
    border: none;
    color: #4A5160;
    font-family: "Consolas", "Microsoft YaHei UI";
    font-size: 9pt;
    selection-background-color: %ACCENT%;
}
QLabel#LogTitle {
    color: %TEXT_SUB%;
    padding: 4px 8px;
}

/* ------------------------------------------------------------------ 指令输入条 */
#CommandPopup {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 10px;
}
#CommandHint {
    color: #D13A3A;
    padding-left: 2px;
}

/* ------------------------------------------------------------------ 拖拽覆盖层 */
#DropOverlay {
    background: rgba(47, 111, 235, 0.06);
    border: 2px dashed %ACCENT%;
    border-radius: 12px;
}

/* ------------------------------------------------------------------ 其他 */
QSplitter::handle {
    background: %BORDER%;
}
QSplitter::handle:horizontal {
    width: 1px;
}
QCheckBox, QRadioButton {
    spacing: 7px;
}
QCheckBox::indicator, QRadioButton::indicator {
    width: 16px;
    height: 16px;
}
QGroupBox {
    border: 1px solid %BORDER%;
    border-radius: 8px;
    margin-top: 12px;
    padding-top: 10px;
    background: %PANEL%;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 12px;
    padding: 0 4px;
    color: %TEXT_SUB%;
}
QTableWidget, QTableView {
    background: %PANEL%;
    border: 1px solid %BORDER%;
    border-radius: 6px;
    gridline-color: #F0F2F5;
    selection-background-color: %ACCENT_SOFT%;
    selection-color: %TEXT%;
    alternate-background-color: #FAFBFD;
}
QTableWidget::item, QTableView::item {
    padding: 5px 6px;
}
QLabel#HintLabel {
    color: %TEXT_SUB%;
}
QLabel#StrongLabel {
    color: %TEXT%;
    font-weight: 600;
}
QLabel#PathLabel {
    color: %TEXT_SUB%;
}
)");

    sheet.replace(QStringLiteral("%TEXT%"),         text);
    sheet.replace(QStringLiteral("%TEXT_SUB%"),     textSub);
    sheet.replace(QStringLiteral("%BORDER%"),       border);
    sheet.replace(QStringLiteral("%PANEL%"),        panel);
    sheet.replace(QStringLiteral("%WINDOW%"),       window);
    sheet.replace(QStringLiteral("%ACCENT_SOFT%"),  accentSoft);
    sheet.replace(QStringLiteral("%ACCENT_HOVER%"), Blend(Accent(), QColor(Qt::black), 12).name());
    sheet.replace(QStringLiteral("%ACCENT%"),       accent);
    sheet.replace(QStringLiteral("%FONT%"),         AppConfig::Instance().fontFamily);
    sheet.replace(QStringLiteral("%FONTSIZE%"),     QString::number(AppConfig::Instance().fontSize));
    return sheet;
}

} // namespace Theme
