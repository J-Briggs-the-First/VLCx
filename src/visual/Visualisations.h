#pragma once

// Visualisations - the scenes the now-playing screen can show behind the cover.
//
// Two are built in (Aurora, Flames). More can be added without rebuilding VLCx: drop a QML file into a
// visualisations folder and choose *Reload visualisations* in the now-playing menu (docs/visualisations.md).
//
//   <user data>/visualisations/     ~/.local/share/VLCx/VLCx/visualisations on Linux,
//                                   %APPDATA%\VLCx\VLCx\visualisations on Windows
//   <install>/share/vlcx/visualisations  (or visualisations\ beside vlcx.exe): shipped with a package
//
// Each one is either `Name.qml`, or a folder `Name/` with `main.qml` (and anything it uses beside it).
// An optional `Name.json` / `Name/visualisation.json` gives {"name": "Shown name", "description": "…"}.
// Its id is "ext:Name"; the user's folder wins over the shared one when both have the same name.

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Visualisations : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // [{ id, name, description, source (url, "" for built-ins), builtIn }], built-ins first.
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    // Bumped by reload(): QML appends it to sources so a changed file is read again.
    Q_PROPERTY(int revision READ revision NOTIFY listChanged)
    Q_PROPERTY(QString userFolder READ userFolder CONSTANT)
    // Where to look (tests set this; default: the user's folder, then the shared one).
    Q_PROPERTY(QStringList folders READ folders WRITE setFolders NOTIFY foldersChanged)

public:
    explicit Visualisations(QObject *parent = nullptr);

    QVariantList list() const { return m_list; }
    int revision() const { return m_revision; }
    QString userFolder() const;
    QStringList folders() const { return m_folders; }
    void setFolders(const QStringList &folders);

    static QStringList defaultFolders();
    static bool isBuiltIn(const QString &id) { return id == QLatin1String("aurora") || id == QLatin1String("flames"); }

    // Scans the folders again and drops QML's cached copies, so edited files load fresh.
    Q_INVOKABLE void reload();
    // The entry for an id, or an empty map.
    Q_INVOKABLE QVariantMap find(const QString &id) const;
    // Creates the user's folder (with a short README) and opens it in the file manager.
    Q_INVOKABLE void openFolder();

signals:
    void listChanged();
    void foldersChanged();

private:
    void scan();

    QStringList m_folders;
    QVariantList m_list;
    int m_revision = 0;
};
