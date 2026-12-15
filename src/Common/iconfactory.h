#ifndef ICONFACTORY_H
#define ICONFACTORY_H

#include <QColor>
#include <QIcon>
#include <QPixmap>

/*!
 * \brief 矢量图标工厂
 *
 * 全部图标用 QPainter 在 24x24 坐标系内绘制，任意尺寸/DPI 都清晰，
 * 单文件发布时不需要额外的图片资源与 svg 插件。
 */
namespace Icons
{
    enum class Glyph
    {
        Compress,     // 向下装入托盘
        Extract,      // 从托盘向上取出
        Info,
        Delete,
        Refresh,
        Up,
        Back,
        Search,
        Settings,
        FolderPlus,
        Open,
        Package,
        Close,
        Check,
        Warning,
        Error,
        File,
        Plus,
        ArrowDown,
        Clock,
        Globe,
        Home,
        Archive,
        Image,
        Music,
        Video
    };

    QPixmap Pixmap(Glyph glyph, const QColor& color, int size, qreal dpr = 0.0);
    QIcon   Get(Glyph glyph, const QColor& color, int size = 20);
    QIcon   Accent(Glyph glyph, int size = 20);
    QIcon   Normal(Glyph glyph, int size = 20);
    QIcon   Muted(Glyph glyph, int size = 20);
}

#endif // ICONFACTORY_H
