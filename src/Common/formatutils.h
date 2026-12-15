#ifndef FORMATUTILS_H
#define FORMATUTILS_H

#include <QString>
#include <QtGlobal>

/*!
 * \brief 展示用的格式化助手
 */
namespace Format
{
    inline QString Bytes(qint64 value)
    {
        if (value < 0)
            return QStringLiteral("--");
        if (value < 1024)
            return QStringLiteral("%1 B").arg(value);

        static const char* kUnits[] = { "KB", "MB", "GB", "TB", "PB" };
        double v = static_cast<double>(value);
        int unit = -1;
        do
        {
            v /= 1024.0;
            ++unit;
        } while (v >= 1024.0 && unit < 4);

        return QStringLiteral("%1 %2").arg(v, 0, 'f', v < 10.0 ? 2 : 1).arg(QLatin1String(kUnits[unit]));
    }

    inline QString Speed(double bytesPerSecond)
    {
        if (bytesPerSecond <= 1.0)
            return QStringLiteral("--");
        return Bytes(static_cast<qint64>(bytesPerSecond)) + QStringLiteral("/s");
    }

    inline QString Duration(qint64 milliseconds)
    {
        if (milliseconds < 0)
            return QStringLiteral("--");

        const qint64 totalSeconds = milliseconds / 1000;
        const qint64 hours   = totalSeconds / 3600;
        const qint64 minutes = (totalSeconds % 3600) / 60;
        const qint64 seconds = totalSeconds % 60;

        if (hours > 0)
            return QStringLiteral("%1:%2:%3")
                .arg(hours)
                .arg(minutes, 2, 10, QLatin1Char('0'))
                .arg(seconds, 2, 10, QLatin1Char('0'));

        return QStringLiteral("%1:%2")
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }

    inline QString Percent(int value)
    {
        return QStringLiteral("%1%").arg(value);
    }
}

#endif // FORMATUTILS_H
