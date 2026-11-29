#include "AppUtils.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <QVariantMap>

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
    const QDir dir(QStringLiteral("/sys/class/video4linux"));
    QStringList entries = dir.entryList({ QStringLiteral("video*") }, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &entry : entries) {
        QFile nameFile(dir.filePath(entry + QStringLiteral("/name")));
        QString name = entry;
        if (nameFile.open(QIODevice::ReadOnly))
            name = QString::fromUtf8(nameFile.readAll()).trimmed();
        out.append(QVariantMap { { QStringLiteral("mrl"), QStringLiteral("v4l2:///dev/") + entry },
                                 { QStringLiteral("name"), QStringLiteral("%1 (/dev/%2)").arg(name, entry) } });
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

QString AppUtils::snapshotDirectory() const
{
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return QDir(pictures.isEmpty() ? QDir::homePath() : pictures).filePath(QStringLiteral("VLCx"));
}

QString AppUtils::fileName(const QUrl &url)
{
    const QString name = url.fileName(QUrl::FullyDecoded);
    return name.isEmpty() ? url.toDisplayString() : name;
}

QString AppUtils::version() const
{
    return QStringLiteral(VLCX_VERSION);
}
