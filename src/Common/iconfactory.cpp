#include "iconfactory.h"
#include "appconfig.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QScreen>

namespace {

const QColor kNormal(0x33, 0x3A, 0x45);
const QColor kMuted(0x7A, 0x84, 0x93);

QColor AccentColor()
{
    const QColor c(AppConfig::Instance().accentColor);
    return c.isValid() ? c : QColor(0x2F, 0x6F, 0xEB);
}

void DrawCompress(QPainter& p)
{
    p.drawLine(QPointF(12, 3.5), QPointF(12, 12.6));
    p.drawPolyline(QPolygonF{ QPointF(8.4, 9.2), QPointF(12, 12.8), QPointF(15.6, 9.2) });
    p.drawPolyline(QPolygonF{ QPointF(4.6, 15.2), QPointF(4.6, 19.6), QPointF(19.4, 19.6), QPointF(19.4, 15.2) });
}

void DrawExtract(QPainter& p)
{
    p.drawLine(QPointF(12, 12.8), QPointF(12, 3.9));
    p.drawPolyline(QPolygonF{ QPointF(8.4, 7.5), QPointF(12, 3.9), QPointF(15.6, 7.5) });
    p.drawPolyline(QPolygonF{ QPointF(4.6, 15.2), QPointF(4.6, 19.6), QPointF(19.4, 19.6), QPointF(19.4, 15.2) });
}

void DrawInfo(QPainter& p)
{
    p.drawEllipse(QPointF(12, 12), 8.4, 8.4);
    p.setBrush(p.pen().color());
    p.drawEllipse(QPointF(12, 7.9), 0.95, 0.95);
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(12, 11.0), QPointF(12, 16.6));
}

void DrawDelete(QPainter& p)
{
    p.drawLine(QPointF(4.4, 6.8), QPointF(19.6, 6.8));
    p.drawPolyline(QPolygonF{ QPointF(9.2, 6.8), QPointF(9.2, 4.2), QPointF(14.8, 4.2), QPointF(14.8, 6.8) });
    p.drawPolyline(QPolygonF{ QPointF(6.3, 6.8), QPointF(7.2, 20.0), QPointF(16.8, 20.0), QPointF(17.7, 6.8) });
    p.drawLine(QPointF(10.4, 10.0), QPointF(10.4, 16.8));
    p.drawLine(QPointF(13.6, 10.0), QPointF(13.6, 16.8));
}

void DrawRefresh(QPainter& p)
{
    // 3/4 圆弧 + 箭头
    const QRectF r(4.2, 4.2, 15.6, 15.6);
    p.drawArc(r, 40 * 16, 285 * 16);

    QPainterPath arrow;
    arrow.moveTo(18.2, 3.4);
    arrow.lineTo(18.9, 8.6);
    arrow.lineTo(13.9, 7.2);
    arrow.closeSubpath();
    p.setBrush(p.pen().color());
    p.drawPath(arrow);
    p.setBrush(Qt::NoBrush);
}

void DrawChevronUp(QPainter& p)
{
    p.drawPolyline(QPolygonF{ QPointF(6.5, 14.5), QPointF(12, 9.0), QPointF(17.5, 14.5) });
}

void DrawChevronDown(QPainter& p)
{
    p.drawPolyline(QPolygonF{ QPointF(6.5, 9.5), QPointF(12, 15.0), QPointF(17.5, 9.5) });
}

void DrawChevronLeft(QPainter& p)
{
    p.drawPolyline(QPolygonF{ QPointF(14.5, 5.5), QPointF(9.0, 12.0), QPointF(14.5, 18.5) });
}

void DrawSearch(QPainter& p)
{
    p.drawEllipse(QPointF(10.6, 10.6), 6.0, 6.0);
    p.drawLine(QPointF(15.1, 15.1), QPointF(20.0, 20.0));
}

void DrawSettings(QPainter& p)
{
    // 三条滑块，比齿轮更轻，也更像"设置"
    const qreal ys[3] = { 6.5, 12.0, 17.5 };
    const qreal xs[3] = { 15.0, 9.0, 16.5 };
    for (int i = 0; i < 3; ++i)
    {
        p.drawLine(QPointF(3.6, ys[i]), QPointF(20.4, ys[i]));
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(xs[i], ys[i]), 2.5, 2.5);
        p.setBrush(Qt::NoBrush);
    }
}

void DrawFolderPlus(QPainter& p)
{
    QPainterPath folder;
    folder.moveTo(3.2, 7.0);
    folder.lineTo(9.4, 7.0);
    folder.lineTo(11.0, 9.2);
    folder.lineTo(20.8, 9.2);
    folder.lineTo(20.8, 19.4);
    folder.lineTo(3.2, 19.4);
    folder.closeSubpath();
    p.drawPath(folder);
    p.drawLine(QPointF(12.0, 12.0), QPointF(12.0, 17.2));
    p.drawLine(QPointF(9.4, 14.6), QPointF(14.6, 14.6));
}

void DrawOpen(QPainter& p)
{
    p.drawPolyline(QPolygonF{ QPointF(9.6, 4.6), QPointF(4.6, 4.6), QPointF(4.6, 19.4), QPointF(19.4, 19.4), QPointF(19.4, 14.4) });
    p.drawLine(QPointF(12.4, 11.6), QPointF(19.8, 4.2));
    p.drawPolyline(QPolygonF{ QPointF(14.8, 4.2), QPointF(19.8, 4.2), QPointF(19.8, 9.2) });
}

void DrawPackage(QPainter& p)
{
    QPainterPath box;
    box.moveTo(3.4, 8.2);
    box.lineTo(12.0, 4.0);
    box.lineTo(20.6, 8.2);
    box.lineTo(20.6, 16.4);
    box.lineTo(12.0, 20.6);
    box.lineTo(3.4, 16.4);
    box.closeSubpath();
    p.drawPath(box);
    p.drawLine(QPointF(3.4, 8.2), QPointF(12.0, 12.4));
    p.drawLine(QPointF(20.6, 8.2), QPointF(12.0, 12.4));
    p.drawLine(QPointF(12.0, 12.4), QPointF(12.0, 20.6));
}

void DrawClose(QPainter& p)
{
    p.drawLine(QPointF(6.6, 6.6), QPointF(17.4, 17.4));
    p.drawLine(QPointF(17.4, 6.6), QPointF(6.6, 17.4));
}

void DrawCheck(QPainter& p)
{
    p.drawPolyline(QPolygonF{ QPointF(4.8, 12.6), QPointF(9.8, 17.4), QPointF(19.4, 6.8) });
}

void DrawWarning(QPainter& p)
{
    QPainterPath tri;
    tri.moveTo(12.0, 3.6);
    tri.lineTo(21.4, 20.2);
    tri.lineTo(2.6, 20.2);
    tri.closeSubpath();
    p.drawPath(tri);
    p.drawLine(QPointF(12.0, 9.4), QPointF(12.0, 14.4));
    p.setBrush(p.pen().color());
    p.drawEllipse(QPointF(12.0, 17.2), 0.9, 0.9);
    p.setBrush(Qt::NoBrush);
}

void DrawError(QPainter& p)
{
    p.drawEllipse(QPointF(12, 12), 8.4, 8.4);
    p.drawLine(QPointF(9.0, 9.0), QPointF(15.0, 15.0));
    p.drawLine(QPointF(15.0, 9.0), QPointF(9.0, 15.0));
}

void DrawFile(QPainter& p)
{
    QPainterPath doc;
    doc.moveTo(6.0, 3.6);
    doc.lineTo(13.6, 3.6);
    doc.lineTo(18.4, 8.4);
    doc.lineTo(18.4, 20.4);
    doc.lineTo(6.0, 20.4);
    doc.closeSubpath();
    p.drawPath(doc);
    p.drawPolyline(QPolygonF{ QPointF(13.4, 3.6), QPointF(13.4, 8.6), QPointF(18.4, 8.6) });
}

void DrawPlus(QPainter& p)
{
    p.drawLine(QPointF(12, 5.4), QPointF(12, 18.6));
    p.drawLine(QPointF(5.4, 12), QPointF(18.6, 12));
}

void DrawClock(QPainter& p)
{
    p.drawEllipse(QPointF(12, 12), 8.2, 8.2);
    p.drawLine(QPointF(12, 7.0), QPointF(12, 12.2));
    p.drawLine(QPointF(12, 12.2), QPointF(16.0, 14.0));
}

void DrawGlobe(QPainter& p)
{
    p.drawEllipse(QPointF(12, 12), 8.2, 8.2);
    p.drawEllipse(QPointF(12, 12), 3.6, 8.2);
    p.drawLine(QPointF(3.8, 12.0), QPointF(20.2, 12.0));
    p.drawLine(QPointF(5.2, 7.4), QPointF(18.8, 7.4));
    p.drawLine(QPointF(5.2, 16.6), QPointF(18.8, 16.6));
}

void DrawHome(QPainter& p)
{
    p.drawPolyline(QPolygonF{ QPointF(3.4, 11.4), QPointF(12.0, 4.2), QPointF(20.6, 11.4) });
    p.drawPolyline(QPolygonF{ QPointF(5.8, 10.4), QPointF(5.8, 19.8), QPointF(18.2, 19.8), QPointF(18.2, 10.4) });
    p.drawPolyline(QPolygonF{ QPointF(10.2, 19.8), QPointF(10.2, 14.2), QPointF(13.8, 14.2), QPointF(13.8, 19.8) });
}

void DrawArchive(QPainter& p)
{
    // 圆角包体 + 中间一条拉链
    p.drawRoundedRect(QRectF(5.0, 3.2, 14.0, 17.6), 2.6, 2.6);

    p.drawLine(QPointF(12.0, 5.0), QPointF(12.0, 9.0));
    p.drawLine(QPointF(10.4, 6.6), QPointF(13.6, 6.6));
    p.drawLine(QPointF(10.4, 9.0), QPointF(13.6, 9.0));

    // 拉链头
    p.drawRoundedRect(QRectF(10.5, 10.6, 3.0, 5.2), 1.2, 1.2);
    p.drawLine(QPointF(12.0, 12.6), QPointF(12.0, 15.4));
}

void DrawImage(QPainter& p)
{
    p.drawRoundedRect(QRectF(3.4, 5.0, 17.2, 14.0), 2.4, 2.4);
    p.drawEllipse(QPointF(8.2, 9.2), 1.4, 1.4);
    p.drawPolyline(QPolygonF{ QPointF(4.6, 17.6), QPointF(9.6, 12.0), QPointF(13.2, 15.8),
                              QPointF(16.2, 12.8), QPointF(19.4, 16.6) });
}

void DrawMusic(QPainter& p)
{
    p.drawLine(QPointF(9.4, 16.4), QPointF(9.4, 6.2));
    p.drawLine(QPointF(9.4, 6.2), QPointF(18.0, 4.4));
    p.drawLine(QPointF(18.0, 4.4), QPointF(18.0, 14.0));
    p.drawEllipse(QPointF(7.4, 17.0), 2.0, 1.7);
    p.drawEllipse(QPointF(16.0, 14.6), 2.0, 1.7);
}

void DrawVideo(QPainter& p)
{
    p.drawRoundedRect(QRectF(3.4, 5.4, 17.2, 13.2), 2.4, 2.4);
    QPainterPath play;
    play.moveTo(10.2, 9.2);
    play.lineTo(15.4, 12.0);
    play.lineTo(10.2, 14.8);
    play.closeSubpath();
    p.setBrush(p.pen().color());
    p.drawPath(play);
    p.setBrush(Qt::NoBrush);
}

} // namespace

namespace Icons {

QPixmap Pixmap(Glyph glyph, const QColor& color, int size, qreal dpr)
{
    if (dpr <= 0.0)
    {
        dpr = 1.0;
        if (QGuiApplication::instance() && qApp->primaryScreen())
            dpr = qApp->primaryScreen()->devicePixelRatio();
    }

    QPixmap pm(QSize(qRound(size * dpr), qRound(size * dpr)));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 24.0, size / 24.0);

    QPen pen(color);
    pen.setWidthF(1.85);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (glyph)
    {
    case Glyph::Compress:    DrawCompress(p);    break;
    case Glyph::Extract:     DrawExtract(p);     break;
    case Glyph::Info:        DrawInfo(p);        break;
    case Glyph::Delete:      DrawDelete(p);      break;
    case Glyph::Refresh:     DrawRefresh(p);     break;
    case Glyph::Up:          DrawChevronUp(p);   break;
    case Glyph::Back:        DrawChevronLeft(p); break;
    case Glyph::Search:      DrawSearch(p);      break;
    case Glyph::Settings:    DrawSettings(p);    break;
    case Glyph::FolderPlus:  DrawFolderPlus(p);  break;
    case Glyph::Open:        DrawOpen(p);        break;
    case Glyph::Package:     DrawPackage(p);     break;
    case Glyph::Close:       DrawClose(p);       break;
    case Glyph::Check:       DrawCheck(p);       break;
    case Glyph::Warning:     DrawWarning(p);     break;
    case Glyph::Error:       DrawError(p);       break;
    case Glyph::File:        DrawFile(p);        break;
    case Glyph::Plus:        DrawPlus(p);        break;
    case Glyph::ArrowDown:   DrawChevronDown(p); break;
    case Glyph::Clock:       DrawClock(p);       break;
    case Glyph::Globe:       DrawGlobe(p);       break;
    case Glyph::Home:        DrawHome(p);        break;
    case Glyph::Archive:     DrawArchive(p);     break;
    case Glyph::Image:       DrawImage(p);       break;
    case Glyph::Music:       DrawMusic(p);       break;
    case Glyph::Video:       DrawVideo(p);       break;
    }
    p.end();
    return pm;
}

QIcon Get(Glyph glyph, const QColor& color, int size)
{
    QIcon icon;
    icon.addPixmap(Pixmap(glyph, color, size, 1.0), QIcon::Normal);
    icon.addPixmap(Pixmap(glyph, color, size, 2.0), QIcon::Normal);
    return icon;
}

QIcon Accent(Glyph glyph, int size)
{
    return Get(glyph, AccentColor(), size);
}

QIcon Normal(Glyph glyph, int size)
{
    return Get(glyph, kNormal, size);
}

QIcon Muted(Glyph glyph, int size)
{
    return Get(glyph, kMuted, size);
}

} // namespace Icons
