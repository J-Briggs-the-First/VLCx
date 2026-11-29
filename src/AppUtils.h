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
    // A URL or path taken from text (clipboard, typed), or an invalid URL if it doesn't look like one.
    Q_INVOKABLE static QUrl mediaUrlFromText(const QString &text);
    // Video capture devices: [{ mrl: "v4l2:///dev/video0", name }]
    Q_INVOKABLE QVariantList captureDevices() const;
    // The first non-loopback IPv4 address, for "open this URL on another device".
    Q_INVOKABLE QString lanAddress() const;
    // "/videos/movie.mkv" + "mp4" → "/videos/movie (converted).mp4"
    Q_INVOKABLE static QUrl suggestedOutput(const QUrl &source, const QString &extension);
    Q_INVOKABLE QString snapshotDirectory() const;
    Q_INVOKABLE static QString fileName(const QUrl &url);
    Q_INVOKABLE static QUrl localFileUrl(const QString &path) { return QUrl::fromLocalFile(path); }
    Q_INVOKABLE static QString localPath(const QUrl &url) { return url.isLocalFile() ? url.toLocalFile() : url.toString(); }
    Q_INVOKABLE QString version() const;
};
