#include "library/Library.h"

#include "engine/Waveform.h"
#include "library/SeekPreview.h"
#include "library/Thumbnailer.h"
#include "platform/AndroidSupport.h"

#include <QCollator>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QThread>
#include <QVariantMap>

#include <algorithm>
#include <climits>
#include <memory>

namespace {

// Watched once 92 % has been seen (end credits); resumable from 30 s.
constexpr double kWatchedRatio = 0.92;
constexpr qint64 kMinResumeMs = 30000;
constexpr qint64 kMinTrackMs = 5000;   // ignore opening something for a moment

// Schema migrations, applied in order; the index + 1 is the schema version.
const char *const kMigrations[] = {
    R"(CREATE TABLE roots (path TEXT PRIMARY KEY, kind TEXT NOT NULL, added_at INTEGER NOT NULL);
       CREATE TABLE media (path TEXT PRIMARY KEY, url TEXT NOT NULL, folder TEXT NOT NULL, name TEXT NOT NULL,
                           kind TEXT NOT NULL, size INTEGER, mtime INTEGER, added_at INTEGER NOT NULL,
                           duration_ms INTEGER NOT NULL DEFAULT 0, thumb TEXT NOT NULL DEFAULT '',
                           title TEXT NOT NULL DEFAULT '', artist TEXT NOT NULL DEFAULT '', album TEXT NOT NULL DEFAULT '');
       CREATE INDEX media_folder ON media(folder);
       CREATE INDEX media_url ON media(url);
       CREATE TABLE history (url TEXT PRIMARY KEY, title TEXT NOT NULL DEFAULT '', position_ms INTEGER NOT NULL DEFAULT 0,
                             duration_ms INTEGER NOT NULL DEFAULT 0, watched INTEGER NOT NULL DEFAULT 0,
                             play_count INTEGER NOT NULL DEFAULT 0, last_played INTEGER NOT NULL DEFAULT 0);
       CREATE TABLE playlists (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, created_at INTEGER NOT NULL);
       CREATE TABLE playlist_items (playlist_id INTEGER NOT NULL, pos INTEGER NOT NULL, url TEXT NOT NULL,
                                    title TEXT NOT NULL DEFAULT '', PRIMARY KEY (playlist_id, pos));
       CREATE TABLE streams (id INTEGER PRIMARY KEY AUTOINCREMENT, url TEXT UNIQUE NOT NULL, title TEXT NOT NULL,
                             added_at INTEGER NOT NULL);
       CREATE TABLE pins (kind TEXT NOT NULL, target TEXT NOT NULL, label TEXT NOT NULL, PRIMARY KEY (kind, target));)",
    // v2 (phase 4b): music tags for Albums / Artists / Genres, and whether the tags have been read.
    R"(ALTER TABLE media ADD COLUMN album_artist TEXT NOT NULL DEFAULT '';
       ALTER TABLE media ADD COLUMN genre TEXT NOT NULL DEFAULT '';
       ALTER TABLE media ADD COLUMN track INTEGER NOT NULL DEFAULT 0;
       ALTER TABLE media ADD COLUMN year TEXT NOT NULL DEFAULT '';
       ALTER TABLE media ADD COLUMN tagged INTEGER NOT NULL DEFAULT 0;
       CREATE INDEX media_kind ON media(kind);)",
    // v3 (phase 6): bookmarks, keyed like history (Library::key).
    R"(CREATE TABLE bookmarks (id INTEGER PRIMARY KEY AUTOINCREMENT, url TEXT NOT NULL, time_ms INTEGER NOT NULL,
                               name TEXT NOT NULL DEFAULT '', created_at INTEGER NOT NULL);
       CREATE INDEX bookmarks_url ON bookmarks(url);)",
    // v4 (phase 8): liked songs; imported Spotify playlists and their tracks, matched to local files;
    // manual links ("this file is that track") and rejections, kept across re-imports.
    R"(CREATE TABLE likes (path TEXT PRIMARY KEY, added_at INTEGER NOT NULL);
       CREATE TABLE spotify_playlists (id TEXT PRIMARY KEY, name TEXT NOT NULL, owner TEXT NOT NULL DEFAULT '',
                                       image TEXT NOT NULL DEFAULT '', snapshot TEXT NOT NULL DEFAULT '',
                                       pos INTEGER NOT NULL DEFAULT 0, imported_at INTEGER NOT NULL);
       CREATE TABLE spotify_tracks (playlist_id TEXT NOT NULL, pos INTEGER NOT NULL, track_id TEXT NOT NULL DEFAULT '',
                                    title TEXT NOT NULL, artist TEXT NOT NULL DEFAULT '', album TEXT NOT NULL DEFAULT '',
                                    duration_ms INTEGER NOT NULL DEFAULT 0, isrc TEXT NOT NULL DEFAULT '',
                                    image TEXT NOT NULL DEFAULT '', local_path TEXT NOT NULL DEFAULT '',
                                    score REAL NOT NULL DEFAULT 0, state TEXT NOT NULL DEFAULT 'missing',
                                    PRIMARY KEY (playlist_id, pos));
       CREATE TABLE spotify_links (track_key TEXT PRIMARY KEY, local_path TEXT NOT NULL DEFAULT '', rejected TEXT NOT NULL DEFAULT '');)",
    // v5: your own name, cover and order for playlists (imported ones keep Spotify's as a fallback).
    R"(ALTER TABLE spotify_playlists ADD COLUMN custom_name TEXT NOT NULL DEFAULT '';
       ALTER TABLE spotify_playlists ADD COLUMN custom_image TEXT NOT NULL DEFAULT '';
       ALTER TABLE playlists ADD COLUMN image TEXT NOT NULL DEFAULT '';
       ALTER TABLE playlists ADD COLUMN pos INTEGER NOT NULL DEFAULT 0;)",
};

// Columns every media query returns, in this order (see mediaRow()).
const char *const kMediaColumns =
    "m.path, m.url, m.name, m.kind, m.duration_ms, m.added_at, m.thumb, m.title, m.artist, m.album, "
    "h.position_ms, h.duration_ms, h.watched, h.play_count, h.last_played, h.title, "
    "m.genre, m.track, m.year, m.album_artist, EXISTS(SELECT 1 FROM likes l WHERE l.path = m.path)";
const char *const kHistoryColumns =
    "m.path, h.url, m.name, m.kind, m.duration_ms, m.added_at, m.thumb, m.title, m.artist, m.album, "
    "h.position_ms, h.duration_ms, h.watched, h.play_count, h.last_played, h.title, "
    "m.genre, m.track, m.year, m.album_artist, EXISTS(SELECT 1 FROM likes l WHERE l.path = m.path)";

qint64 now() { return QDateTime::currentSecsSinceEpoch(); }

QString likePrefix(const QString &folder)
{
    QString escaped = folder;
    escaped.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('%'), QLatin1String("\\%"))
        .replace(QLatin1Char('_'), QLatin1String("\\_"));
    return escaped + QLatin1String("/%");
}

QString cleanFolder(const QString &path) { return QDir::cleanPath(QFileInfo(path).absoluteFilePath()); }

bool naturalLess(const QString &a, const QString &b)
{
    static thread_local QCollator collator = [] {
        QCollator c;
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        return c;
    }();
    return collator.compare(a, b) < 0;
}

} // namespace

Library::Library(QObject *parent)
    : QObject(parent)
    , m_connection(QStringLiteral("vlcx-library-%1").arg(quintptr(this)))
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    m_dbPath = QDir(data).filePath(QStringLiteral("library.sqlite"));
    m_thumbDir = QDir(cache).filePath(QStringLiteral("thumbnails"));
    m_thumbnailer = new Thumbnailer(this);
    connect(m_thumbnailer, &Thumbnailer::finished, this, &Library::onThumbnail);
    m_sinceSave.start();

    // A change in a watched folder schedules one rescan; bursts collapse into it.
    m_rescanDelay.setSingleShot(true);
    m_rescanDelay.setInterval(2000);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_rescanDelay.start(); });
    connect(&m_rescanDelay, &QTimer::timeout, this, &Library::rescan);
    open();
}

Library::~Library()
{
    if (m_matchThread)            // a background match still running: let it finish (it touches no database)
        m_matchThread->wait();
    if (m_scanThread) {           // a folder walk still running (quitting right after start): stop it first
        m_scanCancel->store(true);
        m_scanThread->wait();
        delete m_scanThread;
    }
    saveProgress(true);
    close();
}

// ---- Database ----------------------------------------------------------------------------------

bool Library::open()
{
    QDir().mkpath(QFileInfo(m_dbPath).absolutePath());
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        qWarning("vlcx: cannot open the library database %s: %s", qPrintable(m_dbPath), qPrintable(db.lastError().text()));
        return false;
    }
    QSqlQuery(db).exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    // With WAL, NORMAL is safe (no corruption; at worst the last moments are lost on a power cut) and
    // spares an fsync on every write: saving progress and history no longer stalls the window.
    QSqlQuery(db).exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    QSqlQuery(db).exec(QStringLiteral("PRAGMA foreign_keys=ON"));
    return migrate();
}

void Library::close()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

bool Library::migrate()
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.exec(QStringLiteral("PRAGMA user_version"));
    int version = q.next() ? q.value(0).toInt() : 0;
    const int target = int(std::size(kMigrations));
    for (; version < target; ++version) {
        db.transaction();
        for (const QString &statement : QString::fromUtf8(kMigrations[version]).split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
            if (statement.trimmed().isEmpty())
                continue;
            if (!q.exec(statement)) {
                qWarning("vlcx: library migration %d failed: %s", version + 1, qPrintable(q.lastError().text()));
                db.rollback();
                return false;
            }
        }
        q.exec(QStringLiteral("PRAGMA user_version = %1").arg(version + 1));
        db.commit();
    }
    return true;
}

void Library::setDatabasePath(const QString &path)
{
    if (path == m_dbPath)
        return;
    saveProgress(true);
    close();
    m_dbPath = path;
    open();
    bump();
}

void Library::setThumbnailDirectory(const QString &dir)
{
    if (dir == m_thumbDir)
        return;
    m_thumbDir = dir;
    m_thumbRequested.clear();
    bump();
}

void Library::bump()
{
    ++m_revision;
    emit revisionChanged();
}

QString Library::key(const QUrl &url)
{
    return url.adjusted(QUrl::NormalizePathSegments).toString(QUrl::FullyEncoded);
}

QVariantMap Library::mediaRow(const QSqlQuery &q) const
{
    const QString url = q.value(1).toString();
    QString path = q.value(0).toString();
    if (path.isEmpty()) {
        const QUrl u = QUrl::fromEncoded(url.toUtf8());
        if (u.isLocalFile())
            path = u.toLocalFile();
    }
    QString name = q.value(2).toString();
    if (name.isEmpty())
        name = q.value(15).toString();
    if (name.isEmpty())
        name = QUrl::fromEncoded(url.toUtf8()).fileName(QUrl::FullyDecoded);
    const qint64 duration = std::max(q.value(4).toLongLong(), q.value(11).toLongLong());
    QString thumb = q.value(6).toString();
    if (thumb == QLatin1String("-"))
        thumb.clear();
    return {
        { QStringLiteral("type"), QStringLiteral("media") },
        { QStringLiteral("path"), path },
        { QStringLiteral("url"), QUrl::fromEncoded(url.toUtf8()) },
        { QStringLiteral("name"), name },
        { QStringLiteral("kind"), q.value(3).toString().isEmpty() ? VlcPlayer::mediaKind(path) : q.value(3).toString() },
        { QStringLiteral("durationMs"), duration },
        { QStringLiteral("addedAt"), q.value(5).toLongLong() },
        { QStringLiteral("thumb"), thumb },
        { QStringLiteral("title"), q.value(7).toString() },
        { QStringLiteral("artist"), q.value(8).toString() },
        { QStringLiteral("album"), q.value(9).toString() },
        { QStringLiteral("positionMs"), q.value(10).toLongLong() },
        { QStringLiteral("watched"), q.value(12).toInt() != 0 },
        { QStringLiteral("playCount"), q.value(13).toInt() },
        { QStringLiteral("lastPlayed"), q.value(14).toLongLong() },
        { QStringLiteral("genre"), q.value(16).toString() },
        { QStringLiteral("track"), q.value(17).toInt() },
        { QStringLiteral("year"), q.value(18).toString() },
        { QStringLiteral("albumArtist"), q.value(19).toString() },
        { QStringLiteral("liked"), q.value(20).toBool() },
    };
}

// ---- Folders and scanning ------------------------------------------------------------------------

QVariantList Library::roots() const
{
    QVariantList out;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.exec(QStringLiteral("SELECT path, kind FROM roots ORDER BY path"));
    while (q.next()) {
        const QString path = q.value(0).toString();
        QSqlQuery c(db);
        c.prepare(QStringLiteral("SELECT COUNT(*) FROM media WHERE folder = :f OR folder LIKE :p ESCAPE '\\'"));
        c.bindValue(QStringLiteral(":f"), path);
        c.bindValue(QStringLiteral(":p"), likePrefix(path));
        c.exec();
        out.append(QVariantMap { { QStringLiteral("path"), path }, { QStringLiteral("kind"), q.value(1).toString() },
                                 { QStringLiteral("name"), QFileInfo(path).fileName() },
                                 { QStringLiteral("count"), c.next() ? c.value(0).toInt() : 0 } });
    }
    return out;
}

bool Library::empty() const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("SELECT COUNT(*) FROM roots"));
    return !q.next() || q.value(0).toInt() == 0;
}

bool Library::addRoot(const QUrl &folder, const QString &kind)
{
    // Android's folder picker answers with a content:// address; the library walks the real path.
    const QString path = cleanFolder(AndroidSupport::folderPath(folder));
    if (!QFileInfo(path).isDir())
        return false;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO roots (path, kind, added_at) VALUES (:p, :k, :t)"));
    q.bindValue(QStringLiteral(":p"), path);
    q.bindValue(QStringLiteral(":k"), kind == QLatin1String("music") ? QStringLiteral("music") : QStringLiteral("video"));
    q.bindValue(QStringLiteral(":t"), now());
    if (!q.exec())
        return false;
    bump();
    rescan();
    return true;
}

void Library::updateWatches(const QStringList &folders)
{
    m_lastWatchFolders = folders;
    if (!m_watchEnabled) {
        if (!m_watcher.directories().isEmpty()) {
            m_watcher.removePaths(m_watcher.directories());
            emit watchingChanged();
        }
        return;
    }
    // inotify watches are a shared system resource: cap them, and rely on manual rescans beyond that.
    constexpr int kMaxWatches = 4000;
    QStringList rootPaths;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("SELECT path FROM roots"));
    while (q.next())
        rootPaths.append(q.value(0).toString());
    QStringList wanted;
    for (const QString &f : folders) {
        const bool underRoot = std::any_of(rootPaths.cbegin(), rootPaths.cend(), [&f](const QString &root) {
            return f == root || f.startsWith(root + QLatin1Char('/'));
        });
        if (underRoot && QFileInfo(f).isDir())
            wanted.append(f);
        if (wanted.size() >= kMaxWatches)
            break;
    }
    const bool was = watching();
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    if (!wanted.isEmpty())
        m_watcher.addPaths(wanted);
    if (was != watching())
        emit watchingChanged();
}

void Library::removeRoot(const QString &path)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM roots WHERE path = :p"));
    q.bindValue(QStringLiteral(":p"), path);
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM media WHERE folder = :f OR folder LIKE :p ESCAPE '\\'"));
    q.bindValue(QStringLiteral(":f"), path);
    q.bindValue(QStringLiteral(":p"), likePrefix(path));
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM pins WHERE kind = 'folder' AND (target = :f OR target LIKE :p ESCAPE '\\')"));
    q.bindValue(QStringLiteral(":f"), path);
    q.bindValue(QStringLiteral(":p"), likePrefix(path));
    q.exec();
    bump();
}

void Library::rescan()
{
    if (m_scanning) {
        m_rescanPending = true;
        return;
    }
    QStringList rootPaths;
    for (const QVariant &r : roots())
        rootPaths.append(r.toMap().value(QStringLiteral("path")).toString());
    m_scanning = true;
    emit scanningChanged();

    // Walk the folders off the GUI thread; write to the database back on it.
    auto found = std::make_shared<QVariantList>();
    auto cancel = m_scanCancel;
    QThread *worker = QThread::create([rootPaths, found, cancel] {
        for (const QString &root : rootPaths) {
            QDirIterator it(root, QDir::Files | QDir::Readable, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
            while (it.hasNext() && found->size() < 200000 && !cancel->load()) {
                const QString path = it.next();
                const QString kind = VlcPlayer::mediaKind(path);
                if (kind.isEmpty())
                    continue;
                const QFileInfo info = it.fileInfo();
                found->append(QVariantMap { { QStringLiteral("path"), QDir::cleanPath(info.absoluteFilePath()) },
                                            { QStringLiteral("folder"), QDir::cleanPath(info.absolutePath()) },
                                            { QStringLiteral("name"), info.fileName() },
                                            { QStringLiteral("kind"), kind },
                                            { QStringLiteral("size"), info.size() },
                                            { QStringLiteral("mtime"), info.lastModified().toSecsSinceEpoch() } });
            }
        }
    });
    m_scanThread = worker;
    connect(worker, &QThread::finished, this, [this, worker, found, rootPaths] {
        m_scanThread = nullptr;
        worker->deleteLater();
        applyScan(*found, rootPaths);
        // Watch the roots and every folder that holds media (and the folders between).
        QSet<QString> folders(rootPaths.cbegin(), rootPaths.cend());
        for (const QVariant &v : std::as_const(*found)) {
            QString f = v.toMap().value(QStringLiteral("folder")).toString();
            while (!f.isEmpty() && !folders.contains(f)) {
                folders.insert(f);
                const QString parent = QFileInfo(f).path();
                if (parent == f)
                    break;
                f = parent;
            }
        }
        updateWatches(QStringList(folders.cbegin(), folders.cend()));
        m_scanning = false;
        emit scanningChanged();
        if (m_rescanPending) {
            m_rescanPending = false;
            m_rescanDelay.start();
        }
    });
    worker->start(QThread::LowPriority);
}

void Library::applyScan(const QVariantList &found, const QStringList &scannedRoots)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();

    // What the database has under the scanned roots: path → "size:mtime".
    QHash<QString, QString> existing;
    QSqlQuery q(db);
    for (const QString &root : scannedRoots) {
        q.prepare(QStringLiteral("SELECT path, size, mtime FROM media WHERE folder = :f OR folder LIKE :p ESCAPE '\\'"));
        q.bindValue(QStringLiteral(":f"), root);
        q.bindValue(QStringLiteral(":p"), likePrefix(root));
        q.exec();
        while (q.next())
            existing.insert(q.value(0).toString(), q.value(1).toString() + QLatin1Char(':') + q.value(2).toString());
    }

    int added = 0;
    const qint64 t = now();
    QSqlQuery insert(db);
    insert.prepare(QStringLiteral("INSERT OR IGNORE INTO media (path, url, folder, name, kind, size, mtime, added_at) "
                                  "VALUES (:path, :url, :folder, :name, :kind, :size, :mtime, :added)"));
    QSqlQuery update(db);
    update.prepare(QStringLiteral("UPDATE media SET size = :size, mtime = :mtime, thumb = '' WHERE path = :path"));
    for (const QVariant &v : found) {
        const QVariantMap f = v.toMap();
        const QString path = f.value(QStringLiteral("path")).toString();
        const QString stamp = f.value(QStringLiteral("size")).toString() + QLatin1Char(':') + f.value(QStringLiteral("mtime")).toString();
        auto it = existing.find(path);
        if (it == existing.end()) {
            insert.bindValue(QStringLiteral(":path"), path);
            insert.bindValue(QStringLiteral(":url"), key(QUrl::fromLocalFile(path)));
            insert.bindValue(QStringLiteral(":folder"), f.value(QStringLiteral("folder")));
            insert.bindValue(QStringLiteral(":name"), f.value(QStringLiteral("name")));
            insert.bindValue(QStringLiteral(":kind"), f.value(QStringLiteral("kind")));
            insert.bindValue(QStringLiteral(":size"), f.value(QStringLiteral("size")));
            insert.bindValue(QStringLiteral(":mtime"), f.value(QStringLiteral("mtime")));
            insert.bindValue(QStringLiteral(":added"), t);
            if (insert.exec() && insert.numRowsAffected() > 0)
                ++added;
        } else {
            if (it.value() != stamp) { // changed on disk: refresh its artwork too
                update.bindValue(QStringLiteral(":size"), f.value(QStringLiteral("size")));
                update.bindValue(QStringLiteral(":mtime"), f.value(QStringLiteral("mtime")));
                update.bindValue(QStringLiteral(":path"), path);
                update.exec();
            }
            existing.erase(it);
        }
    }

    // Whatever is left is gone from disk.
    QSqlQuery remove(db);
    remove.prepare(QStringLiteral("DELETE FROM media WHERE path = :path"));
    for (auto it = existing.cbegin(); it != existing.cend(); ++it) {
        remove.bindValue(QStringLiteral(":path"), it.key());
        remove.exec();
    }
    db.commit();
    emit scanFinished(added, int(existing.size()));
    bump();
    sweepTags();
}

// ---- Browsing -------------------------------------------------------------------------------------

// With a single folder in a section, the section shows that folder's contents directly
// (no "Videos › Videos" in the address bar).
static QString singleRoot(const QVariantList &roots, const QString &section)
{
    const QString kind = section == QLatin1String("music") ? QStringLiteral("music") : QStringLiteral("video");
    QString found;
    for (const QVariant &r : roots) {
        const QVariantMap m = r.toMap();
        if (m.value(QStringLiteral("kind")).toString() != kind)
            continue;
        if (!found.isEmpty())
            return {};
        found = m.value(QStringLiteral("path")).toString();
    }
    return found;
}

QString Library::sectionOf(const QString &location) const
{
    if (location == QLatin1String("videos") || location == QLatin1String("music"))
        return location;
    if (location.startsWith(QLatin1String("music:")))
        return QStringLiteral("music");
    QString best;
    QString kind;
    for (const QVariant &r : roots()) {
        const QVariantMap m = r.toMap();
        const QString root = m.value(QStringLiteral("path")).toString();
        if ((location == root || location.startsWith(root + QLatin1Char('/'))) && root.size() > best.size()) {
            best = root;
            kind = m.value(QStringLiteral("kind")).toString();
        }
    }
    return best.isEmpty() ? QString() : (kind == QLatin1String("music") ? QStringLiteral("music") : QStringLiteral("videos"));
}

QVariantList Library::breadcrumbs(const QString &location) const
{
    QVariantList out;
    auto crumb = [](const QString &name, const QString &loc) {
        return QVariantMap { { QStringLiteral("name"), name }, { QStringLiteral("location"), loc } };
    };
    if (location == QLatin1String("videos"))
        return { crumb(tr("Videos"), location) };
    if (location == QLatin1String("music") || location == QLatin1String("music:albums"))
        return { crumb(tr("Music"), QStringLiteral("music")), crumb(tr("Albums"), QStringLiteral("music:albums")) };
    if (location.startsWith(QLatin1String("music:"))) {
        const QString rest = location.mid(6);
        const QVariantList music { crumb(tr("Music"), QStringLiteral("music")) };
        if (rest == QLatin1String("songs")) return music + QVariantList { crumb(tr("Songs"), location) };
        if (rest == QLatin1String("liked")) return music + QVariantList { crumb(tr("Liked songs"), location) };
        if (rest == QLatin1String("playlists")) return music + QVariantList { crumb(tr("Playlists"), location) };
        if (rest.startsWith(QLatin1String("spotify:")))
            return music + QVariantList { crumb(tr("Playlists"), QStringLiteral("music:playlists")),
                                          crumb(spotifyPlaylist(rest.mid(8)).value(QStringLiteral("name")).toString(), location) };
        if (rest == QLatin1String("artists")) return music + QVariantList { crumb(tr("Artists"), location) };
        if (rest == QLatin1String("genres")) return music + QVariantList { crumb(tr("Genres"), location) };
        if (rest == QLatin1String("folders")) return music + QVariantList { crumb(tr("Folders"), location) };
        if (rest.startsWith(QLatin1String("album:"))) {
            const QString album = rest.mid(6).section(QLatin1Char('\t'), 1);
            return music + QVariantList { crumb(tr("Albums"), QStringLiteral("music:albums")),
                                          crumb(album.isEmpty() ? tr("Unknown album") : album, location) };
        }
        if (rest.startsWith(QLatin1String("artist:"))) {
            const QString artist = rest.mid(7);
            return music + QVariantList { crumb(tr("Artists"), QStringLiteral("music:artists")),
                                          crumb(artist.isEmpty() ? tr("Unknown artist") : artist, location) };
        }
        if (rest.startsWith(QLatin1String("genre:"))) {
            const QString genre = rest.mid(6);
            return music + QVariantList { crumb(tr("Genres"), QStringLiteral("music:genres")),
                                          crumb(genre.isEmpty() ? tr("Unknown genre") : genre, location) };
        }
        return music;
    }
    const QVariantList allRoots = roots();

    QString root;
    QString kind;
    for (const QVariant &r : roots()) {
        const QVariantMap m = r.toMap();
        const QString p = m.value(QStringLiteral("path")).toString();
        if ((location == p || location.startsWith(p + QLatin1Char('/'))) && p.size() > root.size()) {
            root = p;
            kind = m.value(QStringLiteral("kind")).toString();
        }
    }
    if (root.isEmpty()) // a folder outside the library: just its name
        return { crumb(QFileInfo(location).fileName(), location) };

    const QString section = kind == QLatin1String("music") ? QStringLiteral("music") : QStringLiteral("videos");
    out.append(crumb(section == QLatin1String("music") ? tr("Music") : tr("Videos"), section));
    if (section == QLatin1String("music"))
        out.append(crumb(tr("Folders"), QStringLiteral("music:folders")));
    if (singleRoot(allRoots, section) != root)   // the section already is this folder otherwise
        out.append(crumb(QFileInfo(root).fileName(), root));
    QString path = root;
    for (const QString &part : location.mid(root.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        path += QLatin1Char('/') + part;
        out.append(crumb(part, path));
    }
    return out;
}

QVariantList Library::browse(const QString &location, const QString &sort, const QString &filter) const
{
    if (location == QLatin1String("music") || (location.startsWith(QLatin1String("music:")) && location != QLatin1String("music:folders")))
        return browseMusic(location, sort, filter);
    if (location == QLatin1String("music:folders"))
        return browse(QStringLiteral("music-folders"), sort, filter);

    QVariantList folders;
    QVariantList media;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    const auto matches = [&filter](const QString &name) { return filter.isEmpty() || name.contains(filter, Qt::CaseInsensitive); };

    auto watchedIn = [&db](const QString &folder) {
        QSqlQuery c(db);
        c.prepare(QStringLiteral("SELECT COUNT(*) FROM media m JOIN history h ON h.url = m.url "
                                 "WHERE h.watched = 1 AND (m.folder = :f OR m.folder LIKE :p ESCAPE '\\')"));
        c.bindValue(QStringLiteral(":f"), folder);
        c.bindValue(QStringLiteral(":p"), likePrefix(folder));
        c.exec();
        return c.next() ? c.value(0).toInt() : 0;
    };

    if (location == QLatin1String("videos") || location == QLatin1String("music-folders")) {
        const QString section = location == QLatin1String("videos") ? location : QStringLiteral("music");
        const QString only = singleRoot(roots(), section);
        if (!only.isEmpty())
            return browse(only, sort, filter);
        const QString kind = section == QLatin1String("music") ? QStringLiteral("music") : QStringLiteral("video");
        for (const QVariant &r : roots()) {
            QVariantMap m = r.toMap();
            if (m.value(QStringLiteral("kind")).toString() != kind || !matches(m.value(QStringLiteral("name")).toString()))
                continue;
            m.insert(QStringLiteral("type"), QStringLiteral("folder"));
            m.insert(QStringLiteral("watchedCount"), watchedIn(m.value(QStringLiteral("path")).toString()));
            folders.append(m);
        }
    } else if (!sectionOf(location).isEmpty()) {
        // Sub-folders that contain media, with counts.
        QSqlQuery q(db);
        q.prepare(QStringLiteral("SELECT m.folder, COUNT(*), SUM(COALESCE(h.watched, 0)) FROM media m "
                                 "LEFT JOIN history h ON h.url = m.url WHERE m.folder LIKE :p ESCAPE '\\' GROUP BY m.folder"));
        q.bindValue(QStringLiteral(":p"), likePrefix(location));
        q.exec();
        QHash<QString, QPair<int, int>> children;
        while (q.next()) {
            const QString child = q.value(0).toString().mid(location.size() + 1).section(QLatin1Char('/'), 0, 0);
            auto &c = children[child];
            c.first += q.value(1).toInt();
            c.second += q.value(2).toInt();
        }
        for (auto it = children.cbegin(); it != children.cend(); ++it) {
            if (!matches(it.key()))
                continue;
            folders.append(QVariantMap { { QStringLiteral("type"), QStringLiteral("folder") },
                                         { QStringLiteral("path"), location + QLatin1Char('/') + it.key() },
                                         { QStringLiteral("name"), it.key() },
                                         { QStringLiteral("count"), it.value().first },
                                         { QStringLiteral("watchedCount"), it.value().second } });
        }
        q.prepare(QStringLiteral("SELECT %1 FROM media m LEFT JOIN history h ON h.url = m.url WHERE m.folder = :f")
                      .arg(QLatin1String(kMediaColumns)));
        q.bindValue(QStringLiteral(":f"), location);
        q.exec();
        while (q.next()) {
            const QVariantMap row = mediaRow(q);
            if (matches(row.value(QStringLiteral("name")).toString()))
                media.append(row);
        }
    } else if (QFileInfo(location).isDir()) {
        // A folder outside the library (e.g. the compact panel for a file opened from elsewhere):
        // list it from disk, with history where there is some.
        const QDir dir(location);
        for (const QFileInfo &info : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable)) {
            if (matches(info.fileName()))
                folders.append(QVariantMap { { QStringLiteral("type"), QStringLiteral("folder") },
                                             { QStringLiteral("path"), QDir::cleanPath(info.absoluteFilePath()) },
                                             { QStringLiteral("name"), info.fileName() },
                                             { QStringLiteral("count"), -1 }, { QStringLiteral("watchedCount"), 0 } });
        }
        QSqlQuery q(db);
        q.prepare(QStringLiteral("SELECT %1 FROM history h LEFT JOIN media m ON m.url = h.url WHERE h.url = :u")
                      .arg(QLatin1String(kHistoryColumns)));
        for (const QFileInfo &info : dir.entryInfoList(QDir::Files | QDir::Readable)) {
            if (!VlcPlayer::isMediaFile(info.fileName()) || !matches(info.fileName()))
                continue;
            const QUrl url = QUrl::fromLocalFile(info.absoluteFilePath());
            q.bindValue(QStringLiteral(":u"), key(url));
            q.exec();
            QVariantMap row;
            if (q.next()) {
                row = mediaRow(q);
            } else {
                row = { { QStringLiteral("type"), QStringLiteral("media") }, { QStringLiteral("url"), url },
                        { QStringLiteral("durationMs"), 0 }, { QStringLiteral("positionMs"), 0 },
                        { QStringLiteral("watched"), false }, { QStringLiteral("playCount"), 0 },
                        { QStringLiteral("lastPlayed"), 0 }, { QStringLiteral("thumb"), QString() } };
            }
            row.insert(QStringLiteral("path"), QDir::cleanPath(info.absoluteFilePath()));
            row.insert(QStringLiteral("name"), info.fileName());
            row.insert(QStringLiteral("kind"), VlcPlayer::mediaKind(info.fileName()));
            row.insert(QStringLiteral("addedAt"), info.birthTime().isValid() ? info.birthTime().toSecsSinceEpoch()
                                                                              : info.lastModified().toSecsSinceEpoch());
            media.append(row);
        }
    }

    // Folders first, by name; media by the chosen order (names break ties).
    std::sort(folders.begin(), folders.end(), [](const QVariant &a, const QVariant &b) {
        return naturalLess(a.toMap().value(QStringLiteral("name")).toString(), b.toMap().value(QStringLiteral("name")).toString());
    });
    std::sort(media.begin(), media.end(), [&sort](const QVariant &va, const QVariant &vb) {
        const QVariantMap a = va.toMap(), b = vb.toMap();
        auto num = [](const QVariantMap &m, const char *k) { return m.value(QLatin1String(k)).toLongLong(); };
        auto watched = [](const QVariantMap &m) { return m.value(QStringLiteral("watched")).toBool(); };
        if (sort == QLatin1String("added") && num(a, "addedAt") != num(b, "addedAt"))
            return num(a, "addedAt") > num(b, "addedAt");
        if (sort == QLatin1String("duration") && num(a, "durationMs") != num(b, "durationMs"))
            return num(a, "durationMs") > num(b, "durationMs");
        if (sort == QLatin1String("recent") && num(a, "lastPlayed") != num(b, "lastPlayed"))
            return num(a, "lastPlayed") > num(b, "lastPlayed");
        if (sort == QLatin1String("unwatched") && watched(a) != watched(b))
            return !watched(a);
        if (sort == QLatin1String("watched") && watched(a) != watched(b))
            return watched(a);
        return naturalLess(a.value(QStringLiteral("name")).toString(), b.value(QStringLiteral("name")).toString());
    });
    return folders + media;
}

QList<QUrl> Library::mediaUrlsUnder(const QString &folder) const
{
    if (folder.startsWith(QLatin1String("music:")) && folder != QLatin1String("music:folders")) {
        // Album, artist, genre or all songs: in the order the view shows them.
        QList<QUrl> out;
        for (const QVariant &v : browseMusic(folder.startsWith(QLatin1String("music:album:")) || folder.startsWith(QLatin1String("music:genre:"))
                                                 ? folder : (folder.startsWith(QLatin1String("music:artist:")) ? folder : QStringLiteral("music:songs")),
                                             QStringLiteral("name"), QString())) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("type")).toString() == QLatin1String("media"))
                out.append(m.value(QStringLiteral("url")).toUrl());
        }
        return out;
    }
    QStringList paths;
    if (!sectionOf(folder).isEmpty()) {
        QSqlQuery q(QSqlDatabase::database(m_connection));
        q.prepare(QStringLiteral("SELECT path FROM media WHERE folder = :f OR folder LIKE :p ESCAPE '\\'"));
        q.bindValue(QStringLiteral(":f"), folder);
        q.bindValue(QStringLiteral(":p"), likePrefix(folder));
        q.exec();
        while (q.next())
            paths.append(q.value(0).toString());
    } else {
        QDirIterator it(folder, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext() && paths.size() < 10000) {
            const QString p = it.next();
            if (VlcPlayer::isMediaFile(p))
                paths.append(p);
        }
    }
    std::sort(paths.begin(), paths.end(), naturalLess);
    QList<QUrl> out;
    for (const QString &p : paths)
        out.append(QUrl::fromLocalFile(p));
    return out;
}

QVariantList Library::search(const QString &query, int limit) const
{
    QVariantList out;
    const QString q0 = query.trimmed();
    if (q0.isEmpty())
        return out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT %1 FROM media m LEFT JOIN history h ON h.url = m.url "
                             "WHERE m.name LIKE :q ESCAPE '\\' OR m.title LIKE :q ESCAPE '\\' OR m.artist LIKE :q ESCAPE '\\' "
                             "OR m.album LIKE :q ESCAPE '\\' ORDER BY m.name LIMIT :n").arg(QLatin1String(kMediaColumns)));
    QString like = q0;
    like.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('%'), QLatin1String("\\%")).replace(QLatin1Char('_'), QLatin1String("\\_"));
    q.bindValue(QStringLiteral(":q"), QLatin1Char('%') + like + QLatin1Char('%'));
    q.bindValue(QStringLiteral(":n"), limit);
    q.exec();
    while (q.next())
        out.append(mediaRow(q));
    return out;
}

QVariantList Library::recentlyAdded(int limit) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT %1 FROM media m LEFT JOIN history h ON h.url = m.url "
                             "ORDER BY m.added_at DESC, m.name LIMIT :n").arg(QLatin1String(kMediaColumns)));
    q.bindValue(QStringLiteral(":n"), limit);
    q.exec();
    while (q.next())
        out.append(mediaRow(q));
    return out;
}

// ---- History and progress -------------------------------------------------------------------------

QVariantList Library::continueWatching(int limit) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT %1 FROM history h LEFT JOIN media m ON m.url = h.url "
                             "WHERE h.watched = 0 AND h.duration_ms > 0 AND h.position_ms >= :min "
                             "AND h.position_ms < h.duration_ms * :ratio ORDER BY h.last_played DESC LIMIT :n")
                  .arg(QLatin1String(kHistoryColumns)));
    q.bindValue(QStringLiteral(":min"), kMinResumeMs);
    q.bindValue(QStringLiteral(":ratio"), kWatchedRatio);
    q.bindValue(QStringLiteral(":n"), limit);
    q.exec();
    while (q.next())
        out.append(mediaRow(q));
    return out;
}

QVariantList Library::history(int limit) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT %1 FROM history h LEFT JOIN media m ON m.url = h.url "
                             "ORDER BY h.last_played DESC LIMIT :n").arg(QLatin1String(kHistoryColumns)));
    q.bindValue(QStringLiteral(":n"), limit);
    q.exec();
    while (q.next())
        out.append(mediaRow(q));
    return out;
}

void Library::clearHistory()
{
    QSqlQuery(QSqlDatabase::database(m_connection)).exec(QStringLiteral("DELETE FROM history"));
    m_trackedUrl.clear();
    bump();
}

qint64 Library::resumePosition(const QUrl &url) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT position_ms, duration_ms, watched FROM history WHERE url = :u"));
    q.bindValue(QStringLiteral(":u"), key(url));
    q.exec();
    if (!q.next())
        return 0;
    const qint64 pos = q.value(0).toLongLong(), len = q.value(1).toLongLong();
    if (q.value(2).toInt() != 0 || len <= 0 || pos < kMinResumeMs || pos >= qint64(len * kWatchedRatio))
        return 0;
    return pos;
}

void Library::setWatched(const QUrl &url, bool watched)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO history (url, watched, position_ms, last_played) VALUES (:u, :w, 0, :t) "
                             "ON CONFLICT(url) DO UPDATE SET watched = :w, position_ms = 0"));
    q.bindValue(QStringLiteral(":u"), key(url));
    q.bindValue(QStringLiteral(":w"), watched ? 1 : 0);
    q.bindValue(QStringLiteral(":t"), now());
    q.exec();
    bump();
}

void Library::setPlayer(VlcPlayer *player)
{
    if (m_player == player)
        return;
    if (m_player) {
        saveProgress(true);
        disconnect(m_player, nullptr, this, nullptr);
    }
    m_player = player;
    if (m_player) {
        connect(m_player, &VlcPlayer::mediaChanged, this, &Library::onMediaChanged);
        connect(m_player, &VlcPlayer::timeChanged, this, &Library::onTimeChanged);
        connect(m_player, &VlcPlayer::endReached, this, &Library::onEndReached);
        connect(m_player, &VlcPlayer::playingChanged, this, [this] { if (m_player && !m_player->playing()) saveProgress(false); });
        onMediaChanged();
    }
    emit playerChanged();
}

void Library::onMediaChanged()
{
    const QUrl url = m_player ? m_player->currentUrl() : QUrl();
    if (key(url) == key(m_trackedUrl))   // same item (engine restart, loop): keep tracking
        return;
    saveProgress(true);
    m_trackedUrl = url;
    m_trackedTitle = m_player ? m_player->title() : QString();
    m_trackedTime = 0;
    m_trackedLength = 0;
    if (url.isValid() && !url.isEmpty())
        startedPlaying(url, m_trackedTitle);
}

void Library::startedPlaying(const QUrl &url, const QString &title)
{
    if (!m_historyEnabled)
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO history (url, title, play_count, last_played) VALUES (:u, :title, 1, :t) "
                             "ON CONFLICT(url) DO UPDATE SET play_count = play_count + 1, last_played = :t, title = :title"));
    q.bindValue(QStringLiteral(":u"), key(url));
    q.bindValue(QStringLiteral(":title"), title.isNull() ? QStringLiteral("") : title); // NOT NULL column
    q.bindValue(QStringLiteral(":t"), now());
    q.exec();
    m_sinceSave.restart();
    bump();
}

void Library::onTimeChanged()
{
    if (!m_player || key(m_player->currentUrl()) != key(m_trackedUrl))
        return;
    m_trackedTime = m_player->time();
    m_trackedLength = m_player->length();
    if (m_sinceSave.elapsed() > 5000)
        saveProgress(false);
}

void Library::onEndReached()
{
    if (!m_historyEnabled || m_trackedUrl.isEmpty())
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE history SET watched = 1, position_ms = 0, duration_ms = MAX(duration_ms, :d), "
                             "last_played = :t WHERE url = :u"));
    q.bindValue(QStringLiteral(":d"), m_trackedLength);
    q.bindValue(QStringLiteral(":t"), now());
    q.bindValue(QStringLiteral(":u"), key(m_trackedUrl));
    q.exec();
    m_trackedTime = -1;   // finished: the final save on the next change must not undo "watched"
    bump();
}

void Library::saveProgress(bool final)
{
    if (!m_historyEnabled || m_trackedUrl.isEmpty() || m_trackedTime < kMinTrackMs || m_trackedLength <= 0)
        return; // barely started, finished, or live: keep what is stored
    const bool watched = m_trackedTime >= qint64(m_trackedLength * kWatchedRatio);
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE history SET position_ms = :p, duration_ms = :d, watched = :w, last_played = :t WHERE url = :u"));
    q.bindValue(QStringLiteral(":p"), watched ? 0 : m_trackedTime);
    q.bindValue(QStringLiteral(":d"), m_trackedLength);
    q.bindValue(QStringLiteral(":w"), watched ? 1 : 0);
    q.bindValue(QStringLiteral(":t"), now());
    q.bindValue(QStringLiteral(":u"), key(m_trackedUrl));
    q.exec();
    m_sinceSave.restart();
    if (final)
        bump();
}

// ---- Playlists --------------------------------------------------------------------------------------

QVariantList Library::playlists() const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    // Your order (moved by hand), then by name.
    q.exec(QStringLiteral("SELECT p.id, p.name, COUNT(i.pos), p.image FROM playlists p LEFT JOIN playlist_items i "
                          "ON i.playlist_id = p.id GROUP BY p.id ORDER BY p.pos, p.name COLLATE NOCASE"));
    while (q.next())
        out.append(QVariantMap { { QStringLiteral("id"), q.value(0).toInt() }, { QStringLiteral("name"), q.value(1).toString() },
                                 { QStringLiteral("count"), q.value(2).toInt() }, { QStringLiteral("image"), q.value(3).toString() } });
    return out;
}

QVariantList Library::playlistItems(int id) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT i.pos, i.url, i.title, COALESCE(m.path, ''), COALESCE(m.thumb, ''), "
                             "COALESCE(h.position_ms, 0), COALESCE(h.duration_ms, m.duration_ms, 0), COALESCE(h.watched, 0) "
                             "FROM playlist_items i LEFT JOIN media m ON m.url = i.url LEFT JOIN history h ON h.url = i.url "
                             "WHERE i.playlist_id = :id ORDER BY i.pos"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    while (q.next())
        out.append(QVariantMap { { QStringLiteral("type"), QStringLiteral("media") },
                                 { QStringLiteral("pos"), q.value(0).toInt() },
                                 { QStringLiteral("url"), QUrl::fromEncoded(q.value(1).toByteArray()) },
                                 { QStringLiteral("name"), q.value(2).toString() },
                                 { QStringLiteral("path"), q.value(3).toString() },
                                 { QStringLiteral("thumb"), q.value(4).toString() == QLatin1String("-") ? QString() : q.value(4).toString() },
                                 { QStringLiteral("positionMs"), q.value(5).toLongLong() },
                                 { QStringLiteral("durationMs"), q.value(6).toLongLong() },
                                 { QStringLiteral("watched"), q.value(7).toInt() != 0 },
                                 { QStringLiteral("kind"), VlcPlayer::mediaKind(q.value(2).toString()) } });
    return out;
}

QList<QUrl> Library::playlistUrls(int id) const
{
    QList<QUrl> out;
    for (const QVariant &v : playlistItems(id))
        out.append(v.toMap().value(QStringLiteral("url")).toUrl());
    return out;
}

int Library::createPlaylist(const QString &name, const QList<QUrl> &urls)
{
    const QString n = name.trimmed();
    if (n.isEmpty())
        return -1;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO playlists (name, created_at) VALUES (:n, :t)"));
    q.bindValue(QStringLiteral(":n"), n);
    q.bindValue(QStringLiteral(":t"), now());
    if (!q.exec())
        return -1;
    const int id = q.lastInsertId().toInt();
    addToPlaylist(id, urls);
    bump();
    return id;
}

void Library::addToPlaylist(int id, const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT COALESCE(MAX(pos) + 1, 0) FROM playlist_items WHERE playlist_id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    int pos = q.next() ? q.value(0).toInt() : 0;
    db.transaction();
    q.prepare(QStringLiteral("INSERT INTO playlist_items (playlist_id, pos, url, title) VALUES (:id, :pos, :url, :title)"));
    for (const QUrl &url : urls) {
        q.bindValue(QStringLiteral(":id"), id);
        q.bindValue(QStringLiteral(":pos"), pos++);
        q.bindValue(QStringLiteral(":url"), key(url));
        const QString name = url.fileName(QUrl::FullyDecoded);
        q.bindValue(QStringLiteral(":title"), name.isEmpty() ? url.toDisplayString() : name);
        q.exec();
    }
    db.commit();
    bump();
}

void Library::removeFromPlaylist(int id, int pos)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM playlist_items WHERE playlist_id = :id AND pos = :pos"));
    q.bindValue(QStringLiteral(":id"), id);
    q.bindValue(QStringLiteral(":pos"), pos);
    q.exec();
    // Close the gap. Two steps avoid primary-key clashes while renumbering.
    q.prepare(QStringLiteral("UPDATE playlist_items SET pos = -(pos - 1) WHERE playlist_id = :id AND pos > :pos"));
    q.bindValue(QStringLiteral(":id"), id);
    q.bindValue(QStringLiteral(":pos"), pos);
    q.exec();
    q.prepare(QStringLiteral("UPDATE playlist_items SET pos = -pos WHERE playlist_id = :id AND pos < 0"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    db.commit();
    bump();
}

void Library::renamePlaylist(int id, const QString &name)
{
    if (name.trimmed().isEmpty())
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE playlists SET name = :n WHERE id = :id"));
    q.bindValue(QStringLiteral(":n"), name.trimmed());
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    bump();
}

void Library::deletePlaylist(int id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM playlist_items WHERE playlist_id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM playlists WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM pins WHERE kind = 'playlist' AND target = :id"));
    q.bindValue(QStringLiteral(":id"), QString::number(id));
    q.exec();
    bump();
}

// ---- Streams and pins ------------------------------------------------------------------------------

QVariantList Library::streams() const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("SELECT id, url, title FROM streams ORDER BY title COLLATE NOCASE"));
    while (q.next())
        out.append(QVariantMap { { QStringLiteral("id"), q.value(0).toInt() },
                                 { QStringLiteral("url"), QUrl::fromEncoded(q.value(1).toByteArray()) },
                                 { QStringLiteral("title"), q.value(2).toString() } });
    return out;
}

bool Library::addStream(const QUrl &url, const QString &title)
{
    if (!url.isValid() || url.scheme().isEmpty())
        return false;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO streams (url, title, added_at) VALUES (:u, :t, :a) "
                             "ON CONFLICT(url) DO UPDATE SET title = :t"));
    q.bindValue(QStringLiteral(":u"), key(url));
    q.bindValue(QStringLiteral(":t"), title.trimmed().isEmpty() ? (url.host().isEmpty() ? url.toDisplayString() : url.host()) : title.trimmed());
    q.bindValue(QStringLiteral(":a"), now());
    const bool ok = q.exec();
    bump();
    return ok;
}

void Library::removeStream(int id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM streams WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    bump();
}

QVariantList Library::bookmarks(const QUrl &url) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT id, time_ms, name FROM bookmarks WHERE url = :u ORDER BY time_ms, id"));
    q.bindValue(QStringLiteral(":u"), key(url));
    q.exec();
    while (q.next())
        out.append(QVariantMap { { QStringLiteral("id"), q.value(0).toInt() }, { QStringLiteral("time"), q.value(1).toLongLong() },
                                 { QStringLiteral("name"), q.value(2).toString() } });
    return out;
}

int Library::addBookmark(const QUrl &url, qint64 timeMs, const QString &name)
{
    if (!url.isValid() || url.isEmpty())
        return -1;
    QString label = name.trimmed();
    if (label.isEmpty()) {
        // "Bookmark N", one more than the highest number already used for this item.
        int highest = 0;
        static const QRegularExpression numbered(QStringLiteral("^%1 (\\d+)$").arg(QRegularExpression::escape(tr("Bookmark"))));
        for (const QVariant &b : bookmarks(url)) {
            const QRegularExpressionMatch m = numbered.match(b.toMap().value(QStringLiteral("name")).toString());
            if (m.hasMatch())
                highest = std::max(highest, m.captured(1).toInt());
        }
        label = tr("Bookmark %1").arg(highest + 1);
    }
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO bookmarks (url, time_ms, name, created_at) VALUES (:u, :t, :n, :a)"));
    q.bindValue(QStringLiteral(":u"), key(url));
    q.bindValue(QStringLiteral(":t"), std::max<qint64>(0, timeMs));
    q.bindValue(QStringLiteral(":n"), label);
    q.bindValue(QStringLiteral(":a"), now());
    if (!q.exec())
        return -1;
    ++m_bookmarkRevision;
    emit bookmarksChanged();
    return q.lastInsertId().toInt();
}

void Library::renameBookmark(int id, const QString &name)
{
    if (name.trimmed().isEmpty())
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE bookmarks SET name = :n WHERE id = :id"));
    q.bindValue(QStringLiteral(":n"), name.trimmed());
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    ++m_bookmarkRevision;
    emit bookmarksChanged();
}

void Library::removeBookmark(int id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM bookmarks WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    ++m_bookmarkRevision;
    emit bookmarksChanged();
}

QVariantList Library::pins() const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("SELECT kind, target, label FROM pins ORDER BY label COLLATE NOCASE"));
    while (q.next())
        out.append(QVariantMap { { QStringLiteral("kind"), q.value(0).toString() }, { QStringLiteral("target"), q.value(1).toString() },
                                 { QStringLiteral("label"), q.value(2).toString() } });
    return out;
}

void Library::pin(const QString &kind, const QString &target, const QString &label)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO pins (kind, target, label) VALUES (:k, :t, :l)"));
    q.bindValue(QStringLiteral(":k"), kind);
    q.bindValue(QStringLiteral(":t"), target);
    q.bindValue(QStringLiteral(":l"), label);
    q.exec();
    bump();
}

void Library::unpin(const QString &kind, const QString &target)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM pins WHERE kind = :k AND target = :t"));
    q.bindValue(QStringLiteral(":k"), kind);
    q.bindValue(QStringLiteral(":t"), target);
    q.exec();
    bump();
}

bool Library::isPinned(const QString &kind, const QString &target) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT 1 FROM pins WHERE kind = :k AND target = :t"));
    q.bindValue(QStringLiteral(":k"), kind);
    q.bindValue(QStringLiteral(":t"), target);
    q.exec();
    return q.next();
}

// ---- Artwork ------------------------------------------------------------------------------------------

QString Library::thumbnail(const QString &path)
{
    if (path.isEmpty())
        return {};
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT thumb, kind FROM media WHERE path = :p"));
    q.bindValue(QStringLiteral(":p"), path);
    q.exec();
    QString kind = VlcPlayer::mediaKind(path);
    if (q.next()) {
        const QString stored = q.value(0).toString();
        if (stored == QLatin1String("-"))
            return {};                     // tried before: none
        if (!stored.isEmpty() && QFileInfo::exists(stored))
            return stored;
        kind = q.value(1).toString();
    }
    // Cache file named after the path and modification time, so edits get a fresh picture.
    const QFileInfo info(path);
    if (!info.exists() || kind.isEmpty())
        return {};
    const QByteArray id = QCryptographicHash::hash((path + QString::number(info.lastModified().toSecsSinceEpoch())).toUtf8(),
                                                   QCryptographicHash::Sha1).toHex();
    const QString out = QDir(m_thumbDir).filePath(QString::fromLatin1(id) + QStringLiteral(".jpg"));
    if (kind == QLatin1String("video") && QFileInfo::exists(out))
        return out;
    if (!m_thumbnailsEnabled && kind == QLatin1String("video"))
        return {};                         // Settings → Library → Make thumbnails is off
    if (!m_thumbRequested.contains(path)) {
        m_thumbRequested.insert(path);
        m_thumbnailer->request(path, kind, out);
    }
    return {};
}

void Library::onThumbnail(const QString &path, const QString &image, const QVariantMap &meta)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE media SET thumb = :thumb, duration_ms = MAX(duration_ms, :d), tagged = 1, "
                             "title = CASE WHEN :title = '' THEN title ELSE :title END, "
                             "artist = CASE WHEN :artist = '' THEN artist ELSE :artist END, "
                             "album = CASE WHEN :album = '' THEN album ELSE :album END, "
                             "album_artist = CASE WHEN :aa = '' THEN album_artist ELSE :aa END, "
                             "genre = CASE WHEN :genre = '' THEN genre ELSE :genre END, "
                             "track = CASE WHEN :track = 0 THEN track ELSE :track END, "
                             "year = CASE WHEN :year = '' THEN year ELSE :year END WHERE path = :p"));
    // A missing tag must bind as '' rather than NULL (a null QString), or the NOT NULL columns refuse the row.
    auto tag = [&meta](const char *key) { const QString v = meta.value(QLatin1String(key)).toString(); return v.isNull() ? QStringLiteral("") : v; };
    q.bindValue(QStringLiteral(":aa"), tag("albumArtist"));
    q.bindValue(QStringLiteral(":genre"), tag("genre"));
    q.bindValue(QStringLiteral(":track"), meta.value(QStringLiteral("track")).toString().section(QLatin1Char('/'), 0, 0).toInt());
    q.bindValue(QStringLiteral(":year"), tag("year").left(4));
    q.bindValue(QStringLiteral(":thumb"), image.isEmpty() ? QStringLiteral("-") : image);
    q.bindValue(QStringLiteral(":d"), meta.value(QStringLiteral("durationMs")).toLongLong());
    q.bindValue(QStringLiteral(":title"), tag("title"));
    q.bindValue(QStringLiteral(":artist"), tag("artist"));
    q.bindValue(QStringLiteral(":album"), tag("album"));
    q.bindValue(QStringLiteral(":p"), path);
    if (!q.exec())
        qWarning("vlcx: could not store artwork/tags for %s: %s", qPrintable(path), qPrintable(q.lastError().text()));
    emit thumbnailReady(path, image);
    if (meta.contains(QStringLiteral("artist")) || meta.contains(QStringLiteral("album")) || meta.contains(QStringLiteral("genre")))
        m_tagsChanged = true;
    if (m_tagsChanged && !m_thumbnailer->busy()) {   // music views refresh once the sweep is done
        m_tagsChanged = false;
        bump();
    }
}

// Read the tags of every song that hasn't been read yet, in the background, so Albums / Artists /
// Genres are complete without visiting each song first.
void Library::sweepTags()
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("SELECT path FROM media WHERE kind = 'audio' AND tagged = 0"));
    while (q.next()) {
        const QString path = q.value(0).toString();
        if (m_thumbRequested.contains(path))
            continue;
        m_thumbRequested.insert(path);
        m_thumbnailer->request(path, QStringLiteral("audio"), QString());
    }
}

// ---- Music: albums, artists, genres, songs (brief §6) ----------------------------------------------

QVariantList Library::browseMusic(const QString &location, const QString &sort, const QString &filter) const
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    const QString who = QStringLiteral("(CASE WHEN m.album_artist <> '' THEN m.album_artist ELSE m.artist END)");
    const QString art = QStringLiteral("MAX(CASE WHEN m.thumb NOT IN ('', '-') THEN m.thumb END)");
    const auto matches = [&filter](const QString &s) { return filter.isEmpty() || s.contains(filter, Qt::CaseInsensitive); };
    const QString rest = location == QLatin1String("music") ? QStringLiteral("albums") : location.mid(6);
    QVariantList groups;
    QVariantList songs;

    auto songsWhere = [&](const QString &where, const QList<QPair<QString, QVariant>> &binds, bool byTrack) {
        q.prepare(QStringLiteral("SELECT %1 FROM media m LEFT JOIN history h ON h.url = m.url WHERE m.kind = 'audio' %2")
                      .arg(QLatin1String(kMediaColumns), where));
        for (const auto &b : binds)
            q.bindValue(b.first, b.second);
        q.exec();
        while (q.next()) {
            QVariantMap row = mediaRow(q);
            if (!matches(row.value(QStringLiteral("title")).toString() + QLatin1Char(' ') + row.value(QStringLiteral("name")).toString()
                         + QLatin1Char(' ') + row.value(QStringLiteral("artist")).toString()))
                continue;
            songs.append(row);
        }
        std::sort(songs.begin(), songs.end(), [byTrack, &sort](const QVariant &va, const QVariant &vb) {
            const QVariantMap a = va.toMap(), b = vb.toMap();
            if (sort == QLatin1String("added") && a.value(QStringLiteral("addedAt")) != b.value(QStringLiteral("addedAt")))
                return a.value(QStringLiteral("addedAt")).toLongLong() > b.value(QStringLiteral("addedAt")).toLongLong();
            if (sort == QLatin1String("recent") && a.value(QStringLiteral("lastPlayed")) != b.value(QStringLiteral("lastPlayed")))
                return a.value(QStringLiteral("lastPlayed")).toLongLong() > b.value(QStringLiteral("lastPlayed")).toLongLong();
            if (byTrack) {
                if (a.value(QStringLiteral("album")) != b.value(QStringLiteral("album")))
                    return naturalLess(a.value(QStringLiteral("album")).toString(), b.value(QStringLiteral("album")).toString());
                const int ta = a.value(QStringLiteral("track")).toInt(), tb = b.value(QStringLiteral("track")).toInt();
                if (ta != tb)
                    return (ta == 0 ? INT_MAX : ta) < (tb == 0 ? INT_MAX : tb);
            }
            auto label = [](const QVariantMap &m) {
                const QString t = m.value(QStringLiteral("title")).toString();
                return t.isEmpty() ? m.value(QStringLiteral("name")).toString() : t;
            };
            return naturalLess(label(a), label(b));
        });
    };

    auto group = [&](const QString &type, const QString &name, const QString &fallback, int count, const QString &thumb,
                     const QString &loc, const QVariantMap &extra) {
        QVariantMap g { { QStringLiteral("type"), type }, { QStringLiteral("kind"), QStringLiteral("audio") },
                        { QStringLiteral("name"), name.isEmpty() ? fallback : name }, { QStringLiteral("count"), count },
                        { QStringLiteral("thumb"), thumb }, { QStringLiteral("location"), loc } };
        g.insert(extra);
        if (matches(g.value(QStringLiteral("name")).toString() + QLatin1Char(' ') + extra.value(QStringLiteral("artist")).toString()))
            groups.append(g);
    };

    auto albumsWhere = [&](const QString &where, const QList<QPair<QString, QVariant>> &binds) {
        q.prepare(QStringLiteral("SELECT %1 AS who, m.album, COUNT(*), %2, MAX(m.year), MAX(m.added_at) FROM media m "
                                 "WHERE m.kind = 'audio' %3 GROUP BY who, m.album").arg(who, art, where));
        for (const auto &b : binds)
            q.bindValue(b.first, b.second);
        q.exec();
        while (q.next()) {
            const QString artist = q.value(0).toString(), album = q.value(1).toString();
            group(QStringLiteral("album"), album, tr("Unknown album"), q.value(2).toInt(), q.value(3).toString(),
                  QStringLiteral("music:album:") + artist + QLatin1Char('\t') + album,
                  { { QStringLiteral("artist"), artist.isEmpty() ? tr("Unknown artist") : artist },
                    { QStringLiteral("year"), q.value(4).toString() }, { QStringLiteral("addedAt"), q.value(5).toLongLong() } });
        }
    };

    if (rest == QLatin1String("albums")) {
        albumsWhere(QString(), {});
    } else if (rest == QLatin1String("artists")) {
        q.exec(QStringLiteral("SELECT %1 AS who, COUNT(*), COUNT(DISTINCT m.album), %2 FROM media m WHERE m.kind = 'audio' GROUP BY who")
                   .arg(who, art));
        while (q.next())
            group(QStringLiteral("artist"), q.value(0).toString(), tr("Unknown artist"), q.value(1).toInt(), q.value(3).toString(),
                  QStringLiteral("music:artist:") + q.value(0).toString(), { { QStringLiteral("albums"), q.value(2).toInt() } });
    } else if (rest == QLatin1String("genres")) {
        q.exec(QStringLiteral("SELECT m.genre, COUNT(*), %1 FROM media m WHERE m.kind = 'audio' GROUP BY m.genre").arg(art));
        while (q.next())
            group(QStringLiteral("genre"), q.value(0).toString(), tr("Unknown genre"), q.value(1).toInt(), q.value(2).toString(),
                  QStringLiteral("music:genre:") + q.value(0).toString(), {});
    } else if (rest == QLatin1String("songs")) {
        songsWhere(QString(), {}, false);
    } else if (rest.startsWith(QLatin1String("album:"))) {
        const QString key = rest.mid(6);
        songsWhere(QStringLiteral("AND %1 = :who AND m.album = :album").arg(who),
                   { { QStringLiteral(":who"), key.section(QLatin1Char('\t'), 0, 0) }, { QStringLiteral(":album"), key.section(QLatin1Char('\t'), 1) } },
                   true);
    } else if (rest.startsWith(QLatin1String("artist:"))) {
        const QString artist = rest.mid(7);
        albumsWhere(QStringLiteral("AND %1 = :who").arg(who), { { QStringLiteral(":who"), artist } });
        if (groups.size() < 2)
            groups.clear();   // one album: just list its songs
        songsWhere(QStringLiteral("AND %1 = :who").arg(who), { { QStringLiteral(":who"), artist } }, true);
    } else if (rest.startsWith(QLatin1String("genre:"))) {
        songsWhere(QStringLiteral("AND m.genre = :g"), { { QStringLiteral(":g"), rest.mid(6) } }, false);
    } else if (rest == QLatin1String("liked")) {
        songsWhere(QStringLiteral("AND m.path IN (SELECT path FROM likes)"), {}, false);
    }

    std::sort(groups.begin(), groups.end(), [&sort](const QVariant &va, const QVariant &vb) {
        const QVariantMap a = va.toMap(), b = vb.toMap();
        if (sort == QLatin1String("added") && a.value(QStringLiteral("addedAt")) != b.value(QStringLiteral("addedAt")))
            return a.value(QStringLiteral("addedAt")).toLongLong() > b.value(QStringLiteral("addedAt")).toLongLong();
        return naturalLess(a.value(QStringLiteral("name")).toString(), b.value(QStringLiteral("name")).toString());
    });
    return groups + songs;
}

// ---- Settings ------------------------------------------------------------------------------------

void Library::setHistoryEnabled(bool on)
{
    if (on == m_historyEnabled)
        return;
    if (!on)
        saveProgress(true);   // keep what was there up to now; record nothing new
    m_historyEnabled = on;
    emit optionsChanged();
}

void Library::setThumbnailsEnabled(bool on)
{
    if (on == m_thumbnailsEnabled)
        return;
    m_thumbnailsEnabled = on;
    emit optionsChanged();
    bump();
}

void Library::setWatchEnabled(bool on)
{
    if (on == m_watchEnabled)
        return;
    m_watchEnabled = on;
    emit optionsChanged();
    updateWatches(m_lastWatchFolders);
}

int Library::clearThumbnails()
{
    int removed = 0;
    QDir dir(m_thumbDir);
    for (const QString &f : dir.entryList({ QStringLiteral("*.jpg") }, QDir::Files))
        if (dir.remove(f))
            ++removed;
    QSqlQuery(QSqlDatabase::database(m_connection)).exec(QStringLiteral("UPDATE media SET thumb = '' WHERE kind = 'video'"));
    // Seek-bar previews and waveforms are pictures of your media too (Settings → Privacy).
    QDir(SeekPreview::cacheRoot()).removeRecursively();
    QDir(Waveform::cacheRoot()).removeRecursively();
    QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/spotify-art")).removeRecursively();
    m_thumbRequested.clear();
    bump();
    return removed;
}
