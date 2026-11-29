#include "presets/PresetStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

PresetStore::PresetStore(QObject *parent)
    : QObject(parent)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_path = QDir(dir).filePath(QStringLiteral("presets.json"));
    load();
}

void PresetStore::setFilePath(const QString &path)
{
    if (path == m_path)
        return;
    m_path = path;
    load();
    emit changed();
}

QStringList PresetStore::names() const
{
    QStringList n = m_presets.keys();
    n.sort(Qt::CaseInsensitive);
    return n;
}

QVariantMap PresetStore::preset(const QString &name) const
{
    return m_presets.value(name).toMap();
}

bool PresetStore::save(const QString &name, const QVariantMap &settings)
{
    const QString n = name.trimmed();
    if (n.isEmpty())
        return false;
    m_presets.insert(n, settings);
    const bool ok = write();
    emit changed();
    return ok;
}

void PresetStore::remove(const QString &name)
{
    if (!m_presets.remove(name))
        return;
    for (auto it = m_folders.begin(); it != m_folders.end();) {
        if (it.value().toString() == name)
            it = m_folders.erase(it);
        else
            ++it;
    }
    write();
    emit changed();
}

QString PresetStore::folderFor(const QUrl &media)
{
    if (!media.isLocalFile())
        return {};
    const QFileInfo info(media.toLocalFile());
    return QDir::cleanPath(info.isDir() ? info.absoluteFilePath() : info.absolutePath());
}

void PresetStore::assignFolder(const QUrl &media, const QString &name)
{
    const QString folder = folderFor(media);
    if (folder.isEmpty() || !m_presets.contains(name))
        return;
    m_folders.insert(folder, name);
    write();
    emit changed();
}

void PresetStore::unassignFolder(const QUrl &media)
{
    const QString folder = linkedFolder(media);
    if (folder.isEmpty())
        return;
    m_folders.remove(folder);
    write();
    emit changed();
}

QString PresetStore::linkedFolder(const QUrl &media) const
{
    QString folder = folderFor(media);
    // Walk up: a preset on "The Wand" covers "The Wand/S01", "The Wand/S02", …
    while (!folder.isEmpty()) {
        if (m_folders.contains(folder) && m_presets.contains(m_folders.value(folder).toString()))
            return folder;
        const QString parent = QFileInfo(folder).path();
        if (parent == folder)
            break;
        folder = parent;
    }
    return {};
}

QString PresetStore::presetForUrl(const QUrl &media) const
{
    const QString folder = linkedFolder(media);
    return folder.isEmpty() ? QString() : m_folders.value(folder).toString();
}

void PresetStore::load()
{
    m_presets.clear();
    m_folders.clear();
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    m_presets = root.value(QStringLiteral("presets")).toObject().toVariantMap();
    m_folders = root.value(QStringLiteral("folders")).toObject().toVariantMap();
}

bool PresetStore::write() const
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile f(m_path); // atomic: never leaves a half-written file
    if (!f.open(QIODevice::WriteOnly))
        return false;
    const QJsonObject root { { QStringLiteral("version"), 1 },
                             { QStringLiteral("presets"), QJsonObject::fromVariantMap(m_presets) },
                             { QStringLiteral("folders"), QJsonObject::fromVariantMap(m_folders) } };
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}
