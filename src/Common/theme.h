#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QString>

/*!
 * \brief 全局外观
 */
namespace Theme
{
    void ApplyApplicationStyle();     // 字体 / 调色板 / 全局样式表

    QString StyleSheet();

    QColor Accent();
    QColor AccentLight();
    QColor TextPrimary();
    QColor TextSecondary();
    QColor Border();
    QColor PanelBackground();
    QColor WindowBackground();
    QColor Success();
    QColor Warning();
    QColor Danger();
}

#endif // THEME_H
