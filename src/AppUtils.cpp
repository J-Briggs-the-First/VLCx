#include "AppUtils.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <QVariantMap>
#include <QDateTime>
#include <QLocale>

void AppUtils::setClipboardText(const QString &text) const
{
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
}

QString AppUtils::clipboardText() const
{
    const QClipboard *clipboard = QGuiApplication::clipboard();
    return clipboard ? clipboard->text().trimmed() : QString();
}

QUrl AppUtils::mediaUrlFromText(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty() || t.contains(QLatin1Char('\n')))
        return {};
    if (t.startsWith(QLatin1Char('/')) || t.startsWith(QLatin1String("~/"))) {
        const QString path = t.startsWith(QLatin1String("~/")) ? QDir::homePath() + t.mid(1) : t;
        return QFileInfo::exists(path) ? QUrl::fromLocalFile(path) : QUrl();
    }
    const QUrl url(t, QUrl::StrictMode);
    // Anything with a scheme libVLC might handle: http(s), rtsp, rtp, udp, mms, ftp, smb, file, v4l2…
    if (url.isValid() && !url.scheme().isEmpty() && url.scheme().size() > 1)
        return url;
    return {};
}

QVariantList AppUtils::captureDevices() const
{
    QVariantList out;
#if defined(Q_OS_WIN)
    // DirectShow: VLC opens the default camera (and its microphone) itself.
    out.append(QVariantMap { { QStringLiteral("mrl"), QStringLiteral("dshow://") },
                             { QStringLiteral("name"), tr("Default camera (DirectShow)") },
                             { QStringLiteral("soundOption"), QString() } });
    return out;
#elif defined(Q_OS_ANDROID)
    return out;   // no capture devices through libVLC on Android
#endif
    // Linux: Video4Linux devices; sound from the default PulseAudio/PipeWire input.
    const QDir dir(QStringLiteral("/sys/class/video4linux"));
    QStringList entries = dir.entryList({ QStringLiteral("video*") }, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &entry : entries) {
        QFile nameFile(dir.filePath(entry + QStringLiteral("/name")));
        QString name = entry;
        if (nameFile.open(QIODevice::ReadOnly))
            name = QString::fromUtf8(nameFile.readAll()).trimmed();
        out.append(QVariantMap { { QStringLiteral("mrl"), QStringLiteral("v4l2:///dev/") + entry },
                                 { QStringLiteral("name"), QStringLiteral("%1 (/dev/%2)").arg(name, entry) },
                                 { QStringLiteral("soundOption"), QStringLiteral(":input-slave=pulse://") } });
    }
    return out;
}

QString AppUtils::lanAddress() const
{
    for (const QHostAddress &a : QNetworkInterface::allAddresses()) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback() && !a.isLinkLocal())
            return a.toString();
    }
    return QStringLiteral("localhost");
}

QUrl AppUtils::suggestedOutput(const QUrl &source, const QString &extension)
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    QString base = QStringLiteral("converted");
    if (source.isLocalFile()) {
        const QFileInfo info(source.toLocalFile());
        dir = info.absolutePath();
        base = info.completeBaseName() + QStringLiteral(" (converted)");
    } else if (!source.fileName().isEmpty()) {
        base = QFileInfo(source.fileName()).completeBaseName();
    }
    return QUrl::fromLocalFile(QDir(dir).filePath(base + QLatin1Char('.') + extension));
}

QString AppUtils::defaultScreenshotDirectory()
{
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return QDir(downloads.isEmpty() ? QDir::homePath() : downloads).filePath(QStringLiteral("screenshots"));
}

QString AppUtils::snapshotDirectory() const
{
    return defaultScreenshotDirectory();
}

QString AppUtils::fileName(const QUrl &url)
{
    const QString name = url.fileName(QUrl::FullyDecoded);
    return name.isEmpty() ? url.toDisplayString() : name;
}

QString AppUtils::folderOf(const QUrl &url)
{
    return url.isLocalFile() ? QDir::cleanPath(QFileInfo(url.toLocalFile()).absolutePath()) : QString();
}

QString AppUtils::standardFolder(const QString &kind)
{
    const QString p = QStandardPaths::writableLocation(kind == QLatin1String("music") ? QStandardPaths::MusicLocation
                                                                                       : QStandardPaths::MoviesLocation);
    return QFileInfo(p).isDir() ? QDir::cleanPath(p) : QString();
}

QString AppUtils::timeAgo(qint64 secs)
{
    if (secs <= 0)
        return {};
    const QDateTime then = QDateTime::fromSecsSinceEpoch(secs);
    const qint64 d = then.secsTo(QDateTime::currentDateTime());
    if (d < 60)
        return QObject::tr("just now");
    if (d < 3600)
        return QObject::tr("%n min ago", "", int(d / 60));
    if (d < 86400)
        return QObject::tr("%n h ago", "", int(d / 3600));
    if (d < 2 * 86400)
        return QObject::tr("yesterday");
    if (d < 7 * 86400)
        return QObject::tr("%n days ago", "", int(d / 86400));
    return QLocale().toString(then.date(), QLocale::ShortFormat);
}

QString AppUtils::version() const
{
    return QStringLiteral(VLCX_VERSION);
}
