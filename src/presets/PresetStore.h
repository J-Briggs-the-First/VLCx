#pragma once

// PresetStore - named playback presets and which folders (shows) use them (brief §5:
// "save all these settings for this specific show through a preset").
// Stored as JSON in the app data folder: { "presets": { name: settings }, "folders": { path: name } }.

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class PresetStore : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    Q_PROPERTY(QString filePath READ filePath WRITE setFilePath NOTIFY changed)

public:
    explicit PresetStore(QObject *parent = nullptr);

    QStringList names() const;
    QString filePath() const { return m_path; }
    void setFilePath(const QString &path); // reloads; tests point this at a temporary file

    Q_INVOKABLE QVariantMap preset(const QString &name) const;
    Q_INVOKABLE bool save(const QString &name, const QVariantMap &settings);
    Q_INVOKABLE void remove(const QString &name);

    // Links the folder of `media` (or `media` itself if it is a folder) to a preset.
    Q_INVOKABLE void assignFolder(const QUrl &media, const QString &name);
    Q_INVOKABLE void unassignFolder(const QUrl &media);
    // The preset linked to the nearest folder containing `media`, or "".
    Q_INVOKABLE QString presetForUrl(const QUrl &media) const;
    // The folder a link would be made for, as shown in the UI ("…/The Wand").
    Q_INVOKABLE static QString folderFor(const QUrl &media);
    Q_INVOKABLE QString linkedFolder(const QUrl &media) const; // the folder that matched, or ""

signals:
    void changed();

private:
    void load();
    bool write() const;

    QString m_path;
    QVariantMap m_presets;  // name → settings
    QVariantMap m_folders;  // absolute folder path → name
};
