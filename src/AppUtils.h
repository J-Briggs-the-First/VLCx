#pragma once

// AppUtils - small desktop helpers for QML that are not about playback:
// clipboard, capture devices, network address, file-name suggestions.

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class AppUtils : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit AppUtils(QObject *parent = nullptr) : QObject(parent) {}

    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE void setClipboardText(const QString &text) const;
    // A URL or path taken from text (clipboard, typed), or an invalid URL if it doesn't look like one.
    Q_INVOKABLE static QUrl mediaUrlFromText(const QString &text);
    // Video capture devices: [{ mrl: "v4l2:///dev/video0", name }]
    Q_INVOKABLE QVariantList captureDevices() const;
    // The first non-loopback IPv4 address, for "open this URL on another device".
    Q_INVOKABLE QString lanAddress() const;
    // "/videos/movie.mkv" + "mp4" → "/videos/movie (converted).mp4"
    Q_INVOKABLE static QUrl suggestedOutput(const QUrl &source, const QString &extension);
    Q_INVOKABLE QString snapshotDirectory() const;
    // Downloads/screenshots (Settings → Video → Screenshots default), on any OS.
    static QString defaultScreenshotDirectory();
    Q_INVOKABLE static QString fileName(const QUrl &url);
    Q_INVOKABLE static QUrl localFileUrl(const QString &path) { return QUrl::fromLocalFile(path); }
    Q_INVOKABLE static QString localPath(const QUrl &url) { return url.isLocalFile() ? url.toLocalFile() : url.toString(); }
    Q_INVOKABLE QString version() const;
    // The folder holding a local file URL ("" for streams).
    Q_INVOKABLE static QString folderOf(const QUrl &url);
    // Common places to offer when the library is empty.
    Q_INVOKABLE static QString standardFolder(const QString &kind); // "videos" | "music"
    // "3 min ago", "yesterday", "12 Mar" for a time in seconds since the epoch.
    Q_INVOKABLE static QString timeAgo(qint64 secs);
};
