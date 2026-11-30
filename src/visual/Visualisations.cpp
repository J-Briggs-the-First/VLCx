#include "visual/Visualisations.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>

namespace {
QVariantMap readInfo(const QString &jsonPath)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
}

// "my_cool-scene" → "My cool scene"
QString prettyName(const QString &base)
{
    QString s = base;
    s.replace(QLatin1Char('_'), QLatin1Char(' ')).replace(QLatin1Char('-'), QLatin1Char(' '));
    if (!s.isEmpty())
        s[0] = s.at(0).toUpper();
    return s;
}

constexpr const char *kReadme =
    "VLCx visualisations\n"
    "===================\n\n"
    "Put a visualisation here as Name.qml, or as a folder Name/ with main.qml inside.\n"
    "Then choose \"Reload visualisations\" in the menu at the top right of the now-playing screen.\n\n"
    "VLCx sets these properties on it when it has them: level (0-1, the music's loudness now),\n"
    "playing (bool), title, artist, album, art (the cover's address).\n\n"
    "See docs/visualisations.md in the VLCx source for an example.\n";
}

Visualisations::Visualisations(QObject *parent)
    : QObject(parent)
    , m_folders(defaultFolders())
{
    scan();
}

QString Visualisations::userFolder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/visualisations");
}

QStringList Visualisations::defaultFolders()
{
    QStringList out { QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/visualisations") };
    const QString appDir = QCoreApplication::applicationDirPath();
#if defined(Q_OS_WIN)
    out << appDir + QStringLiteral("/visualisations");
#elif !defined(Q_OS_ANDROID)
    out << QDir::cleanPath(appDir + QStringLiteral("/../share/vlcx/visualisations"));
#endif
    return out;
}

void Visualisations::setFolders(const QStringList &folders)
{
    if (folders == m_folders)
        return;
    m_folders = folders;
    emit foldersChanged();
    scan();
}

void Visualisations::scan()
{
    QVariantList list {
        QVariantMap { { "id", "aurora" }, { "name", tr("Aurora") }, { "builtIn", true }, { "source", QString() },
                      { "description", tr("Northern lights hanging below the top bar.") } },
        QVariantMap { { "id", "flames" }, { "name", tr("Flames") }, { "builtIn", true }, { "source", QString() },
                      { "description", tr("Blue flames and smoke rising from the bottom of the screen.") } },
    };
    QSet<QString> seen;
    for (const QString &folder : std::as_const(m_folders)) {
        QDir dir(folder);
        if (!dir.exists())
            continue;
        QList<QPair<QString, QVariantMap>> found;
        for (const QFileInfo &fi : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)) {
            QString base, qml, json;
            if (fi.isDir()) {
                base = fi.fileName();
                qml = fi.absoluteFilePath() + QStringLiteral("/main.qml");
                json = fi.absoluteFilePath() + QStringLiteral("/visualisation.json");
            } else if (fi.suffix().compare(QLatin1String("qml"), Qt::CaseInsensitive) == 0) {
                base = fi.completeBaseName();
                qml = fi.absoluteFilePath();
                json = fi.absolutePath() + QLatin1Char('/') + base + QStringLiteral(".json");
            } else {
                continue;
            }
            if (!QFileInfo::exists(qml) || base.startsWith(QLatin1Char('.')))
                continue;
            const QString id = QStringLiteral("ext:") + base;
            if (seen.contains(id))
                continue;   // the user's copy (scanned first) wins
            seen.insert(id);
            const QVariantMap info = readInfo(json);
            const QString name = info.value(QStringLiteral("name")).toString().trimmed();
            list << QVariantMap { { "id", id }, { "name", name.isEmpty() ? prettyName(base) : name }, { "builtIn", false },
                                  { "source", QUrl::fromLocalFile(qml).toString() },
                                  { "description", info.value(QStringLiteral("description")).toString() } };
        }
    }
    m_list = list;
    emit listChanged();
}

void Visualisations::reload()
{
    if (QQmlEngine *engine = qmlEngine(this))
        engine->clearComponentCache();
    ++m_revision;
    scan();
}

QVariantMap Visualisations::find(const QString &id) const
{
    for (const QVariant &v : m_list) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == id)
            return m;
    }
    return {};
}

void Visualisations::openFolder()
{
    const QString folder = userFolder();
    QDir().mkpath(folder);
    const QString readme = folder + QStringLiteral("/README.txt");
    if (!QFileInfo::exists(readme)) {
        QFile f(readme);
        if (f.open(QIODevice::WriteOnly | QIODevice::Text))
            f.write(kReadme);
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}
