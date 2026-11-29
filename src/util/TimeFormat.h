#pragma once

#include <QString>
#include <QtGlobal>

namespace vlcx {

// Formats a duration as HH:MM:SS, the form used in the Figma player (00:02:10 / 00:25:40).
// Negative or unknown values render as --:--:--.
inline QString formatTime(qint64 ms)
{
    if (ms < 0)
        return QStringLiteral("--:--:--");
    const qint64 totalSeconds = ms / 1000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds / 60) % 60;
    const qint64 seconds = totalSeconds % 60;
    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

} // namespace vlcx
