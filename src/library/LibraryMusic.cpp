// Library: liked songs and imported Spotify playlists, matched to local files (phase 8).
// Split from Library.cpp to keep it readable. Only the GUI thread touches the database.

#include "library/Library.h"

#include "music/TrackMatcher.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QThread>
#include <QUrl>

namespace {

qint64 nowSecs() { return QDateTime::currentSecsSinceEpoch(); }

// A text value for a NOT NULL column: a missing key must become "", never SQL NULL (the row would be
// rejected without a word).
QString text(const QVariantMap &m, const char *key)
{
    const QString v = m.value(QLatin1String(key)).toString();
    return v.isNull() ? QString::fromLatin1("") : v;
}

// What identifies a Spotify track across re-imports: its id, or for Spotify "local files" (no id)
// the title and artist.
QString trackKey(const QString &id, const QString &title, const QString &artist)
{
    return !id.isEmpty() ? id : (TrackMatcher::normalizeTitle(title) + QLatin1Char('|') + artist.toLower());
}

} // namespace

// ---- Liked songs ---------------------------------------------------------------------------------

bool Library::isLiked(const QString &path) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT 1 FROM likes WHERE path = :p"));
    q.bindValue(QStringLiteral(":p"), path);
    return q.exec() && q.next();
}

void Library::setLiked(const QString &path, bool liked)
{
    if (path.isEmpty() || liked == isLiked(path))
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (liked) {
        q.prepare(QStringLiteral("INSERT OR IGNORE INTO likes (path, added_at) VALUES (:p, :a)"));
        q.bindValue(QStringLiteral(":a"), nowSecs());
    } else {
        q.prepare(QStringLiteral("DELETE FROM likes WHERE path = :p"));
    }
    q.bindValue(QStringLiteral(":p"), path);
    q.exec();
    musicBump();
}

// ---- Spotify playlists ---------------------------------------------------------------------------

void Library::saveSpotifyPlaylist(const QVariantMap &playlist, const QVariantList &tracks)
{
    const QString id = text(playlist, "id");
    if (id.isEmpty())
        return;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    // Keep its place in the list when re-importing; Liked Songs always first.
    int pos = -1;
    q.prepare(QStringLiteral("SELECT pos FROM spotify_playlists WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    if (q.exec() && q.next()) {
        pos = q.value(0).toInt();
    } else if (id != QLatin1String("liked")) {
        q.exec(QStringLiteral("SELECT COALESCE(MAX(pos), 0) + 1 FROM spotify_playlists"));
        pos = q.next() ? q.value(0).toInt() : 1;
    }
    if (id == QLatin1String("liked"))
        pos = 0;
    q.prepare(QStringLiteral("INSERT INTO spotify_playlists (id, name, owner, image, snapshot, pos, imported_at) "
                             "VALUES (:id, :n, :o, :i, :s, :p, :a) ON CONFLICT(id) DO UPDATE SET "
                             "name = :n, owner = :o, image = :i, snapshot = :s, imported_at = :a"));
    q.bindValue(QStringLiteral(":id"), id);
    q.bindValue(QStringLiteral(":n"), text(playlist, "name"));
    q.bindValue(QStringLiteral(":o"), text(playlist, "owner"));
    q.bindValue(QStringLiteral(":i"), text(playlist, "image"));
    q.bindValue(QStringLiteral(":s"), text(playlist, "snapshot"));
    q.bindValue(QStringLiteral(":p"), pos);
    q.bindValue(QStringLiteral(":a"), nowSecs());
    q.exec();

    q.prepare(QStringLiteral("DELETE FROM spotify_tracks WHERE playlist_id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    q.prepare(QStringLiteral("INSERT INTO spotify_tracks (playlist_id, pos, track_id, title, artist, album, duration_ms, isrc, image) "
                             "VALUES (:pl, :pos, :id, :t, :ar, :al, :d, :isrc, :img)"));
    int n = 0;
    for (const QVariant &v : tracks) {
        const QVariantMap t = v.toMap();
        q.bindValue(QStringLiteral(":pl"), id);
        q.bindValue(QStringLiteral(":pos"), n++);
        q.bindValue(QStringLiteral(":id"), text(t, "id"));
        q.bindValue(QStringLiteral(":t"), text(t, "title"));
        q.bindValue(QStringLiteral(":ar"), text(t, "artist"));
        q.bindValue(QStringLiteral(":al"), text(t, "album"));
        q.bindValue(QStringLiteral(":d"), t.value(QStringLiteral("durationMs")).toLongLong());
        q.bindValue(QStringLiteral(":isrc"), text(t, "isrc"));
        q.bindValue(QStringLiteral(":img"), text(t, "image"));
        q.exec();
    }
    db.commit();
    reconcileSpotify(id);   // bumps
}

QVariantList Library::spotifyPlaylists() const
{
    return spotifyPlaylistRows({});
}

QVariantList Library::spotifyPlaylistRows(const QString &only) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "SELECT p.id, CASE WHEN p.custom_name <> '' THEN p.custom_name ELSE p.name END, p.owner, "
        "p.image, p.imported_at, COUNT(t.pos), "
        "SUM(CASE WHEN t.state IN ('found', 'linked') THEN 1 ELSE 0 END), SUM(CASE WHEN t.state = 'check' THEN 1 ELSE 0 END), "
        "SUM(CASE WHEN t.state = 'missing' THEN 1 ELSE 0 END), "
        "(SELECT image FROM spotify_tracks i WHERE i.playlist_id = p.id AND i.image <> '' ORDER BY i.pos LIMIT 1), "
        "p.name, p.custom_image "
        "FROM spotify_playlists p LEFT JOIN spotify_tracks t ON t.playlist_id = p.id "
        "WHERE (:only = '' OR p.id = :only) GROUP BY p.id ORDER BY p.pos, p.name"));
    q.bindValue(QStringLiteral(":only"), only.isNull() ? QString::fromLatin1("") : only);
    q.exec();
    while (q.next()) {
        // Two independent covers: Spotify's (from the last sync; else the first song's album art) and
        // yours (set in VLCx, never sent to Spotify, never touched by a sync). Shown: yours, else Spotify's.
        QString spotifyImage = q.value(3).toString();
        if (spotifyImage.isEmpty())
            spotifyImage = q.value(9).toString();
        const QString customImage = q.value(11).toString();
        const QString image = customImage.isEmpty() ? spotifyImage : customImage;
        out.append(QVariantMap { { QStringLiteral("type"), QStringLiteral("spotify") }, { QStringLiteral("id"), q.value(0).toString() },
                                 { QStringLiteral("name"), q.value(1).toString() }, { QStringLiteral("owner"), q.value(2).toString() },
                                 { QStringLiteral("image"), image }, { QStringLiteral("importedAt"), q.value(4).toLongLong() },
                                 { QStringLiteral("count"), q.value(5).toInt() }, { QStringLiteral("found"), q.value(6).toInt() },
                                 { QStringLiteral("check"), q.value(7).toInt() }, { QStringLiteral("missing"), q.value(8).toInt() },
                                 { QStringLiteral("location"), QStringLiteral("music:spotify:") + q.value(0).toString() },
                                 { QStringLiteral("spotifyName"), q.value(10).toString() },
                                 { QStringLiteral("spotifyImage"), spotifyImage },
                                 { QStringLiteral("customImage"), customImage },
                                 { QStringLiteral("customCover"), !customImage.isEmpty() } });
    }
    return out;
}

QVariantMap Library::spotifyPlaylist(const QString &id) const
{
    const QVariantList one = spotifyPlaylistRows(id.isEmpty() ? QStringLiteral("-") : id);
    return one.isEmpty() ? QVariantMap() : one.first().toMap();
}

QVariantList Library::spotifyTracks(const QString &playlistId) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT t.pos, t.track_id, t.title, t.artist, t.album, t.duration_ms, t.image, t.local_path, t.score, t.state, "
                             "m.thumb, l.path IS NOT NULL FROM spotify_tracks t LEFT JOIN media m ON m.path = t.local_path "
                             "LEFT JOIN likes l ON l.path = t.local_path AND t.local_path <> '' "
                             "WHERE t.playlist_id = :id ORDER BY t.pos"));
    q.bindValue(QStringLiteral(":id"), playlistId);
    q.exec();
    while (q.next()) {
        const QString path = q.value(7).toString();
        QString thumb = q.value(10).toString();
        if (thumb == QLatin1String("-"))
            thumb.clear();
        out.append(QVariantMap {
            { QStringLiteral("pos"), q.value(0).toInt() }, { QStringLiteral("id"), q.value(1).toString() },
            { QStringLiteral("title"), q.value(2).toString() }, { QStringLiteral("artist"), q.value(3).toString() },
            { QStringLiteral("album"), q.value(4).toString() }, { QStringLiteral("durationMs"), q.value(5).toLongLong() },
            { QStringLiteral("image"), q.value(6).toString() }, { QStringLiteral("path"), path },
            { QStringLiteral("url"), path.isEmpty() ? QUrl() : QUrl::fromLocalFile(path) },
            { QStringLiteral("thumb"), thumb },
            { QStringLiteral("score"), q.value(8).toDouble() }, { QStringLiteral("state"), q.value(9).toString() },
            { QStringLiteral("liked"), q.value(11).toBool() } });
    }
    return out;
}

void Library::reconcileSpotify(const QString &playlistId)
{
    if (playlistId.isEmpty())
        m_matchQueue = { QString() };                 // "all" covers anything already waiting
    else if (!m_matchQueue.contains(playlistId) && !m_matchQueue.contains(QString()))
        m_matchQueue.append(playlistId);
    if (!m_matchThread)
        startNextMatch();
}

double Library::matchProgress() const
{
    if (!m_matchThread || m_matchTotal <= 0 || !m_matchDone)
        return 0;
    return std::min(1.0, double(m_matchDone->load()) / m_matchTotal);
}

namespace {
struct MatchRow { QString playlist; int pos; QString id, title, artist, album; qint64 duration; QString linked, rejected; };
struct MatchOut { QString playlist; int pos; QString path, state; double score; };
}

void Library::startNextMatch()
{
    if (m_matchThread || m_matchQueue.isEmpty())
        return;
    const QString playlistId = m_matchQueue.takeFirst();
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);

    // Snapshot on this thread: every song in the library (a title and artist even when untagged, from
    // the file name), the manual decisions, and the rows to match.
    auto locals = std::make_shared<QVector<MatchTrack>>();
    auto localPaths = std::make_shared<QSet<QString>>();
    q.exec(QStringLiteral("SELECT path, name, title, artist, album_artist, album, duration_ms FROM media WHERE kind = 'audio'"));
    while (q.next()) {
        const QString path = q.value(0).toString(), name = q.value(1).toString();
        QString title = q.value(2).toString(), artist = q.value(3).toString();
        if (title.isEmpty())
            title = TrackMatcher::titleFromFileName(name.isEmpty() ? path : name);
        if (artist.isEmpty())
            artist = q.value(4).toString();
        if (artist.isEmpty())
            artist = TrackMatcher::artistFromFileName(name.isEmpty() ? path : name);
        locals->append({ path, title, artist, q.value(5).toString(), q.value(6).toLongLong() });
        localPaths->insert(path);
    }
    QHash<QString, QPair<QString, QString>> links;   // key → (linked path, rejected path)
    q.exec(QStringLiteral("SELECT track_key, local_path, rejected FROM spotify_links"));
    while (q.next())
        links.insert(q.value(0).toString(), { q.value(1).toString(), q.value(2).toString() });
    auto rows = std::make_shared<QVector<MatchRow>>();
    if (playlistId.isEmpty()) {
        q.exec(QStringLiteral("SELECT playlist_id, pos, track_id, title, artist, album, duration_ms FROM spotify_tracks"));
    } else {
        q.prepare(QStringLiteral("SELECT playlist_id, pos, track_id, title, artist, album, duration_ms FROM spotify_tracks WHERE playlist_id = :id"));
        q.bindValue(QStringLiteral(":id"), playlistId);
        q.exec();
    }
    while (q.next()) {
        MatchRow r { q.value(0).toString(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toString(),
                     q.value(4).toString(), q.value(5).toString(), q.value(6).toLongLong(), {}, {} };
        const auto link = links.value(trackKey(r.id, r.title, r.artist));
        r.linked = link.first;
        r.rejected = link.second;
        rows->append(r);
    }

    // Matching on a worker thread: pure computation on the snapshot, nothing shared but the counter.
    auto out = std::make_shared<QVector<MatchOut>>();
    m_matchDone = std::make_shared<std::atomic<int>>(0);
    m_matchTotal = int(rows->size());
    auto done = m_matchDone;
    m_matchThread = QThread::create([locals, localPaths, rows, out, done] {
        const TrackMatcher matcher(*locals);
        out->reserve(rows->size());
        for (const MatchRow &r : std::as_const(*rows)) {
            MatchOut o { r.playlist, r.pos, {}, {}, 0 };
            if (!r.linked.isEmpty() && (localPaths->contains(r.linked) || QFileInfo::exists(r.linked))) {
                o.path = r.linked;
                o.state = QStringLiteral("linked");
                o.score = 1;
            } else {
                const MatchResult m = matcher.best({ r.id, r.title, r.artist, r.album, r.duration });
                o.path = m.key;
                o.state = m.state;
                o.score = m.score;
                if (!o.path.isEmpty() && o.path == r.rejected) {   // "not this one"
                    o.path.clear();
                    o.state = QStringLiteral("missing");
                }
            }
            out->append(o);
            done->fetch_add(1);
        }
    });
    m_matchTick.setInterval(150);
    connect(&m_matchTick, &QTimer::timeout, this, &Library::matchingChanged, Qt::UniqueConnection);
    m_matchTick.start();
    connect(m_matchThread, &QThread::finished, this, [this, out, playlistId] {
        m_matchTick.stop();
        m_matchThread->deleteLater();
        m_matchThread = nullptr;
        // Back on this thread: write the results. Rows replaced meanwhile (a new import) are matched again
        // by that import's own request, so a stale write is harmless: it's overwritten right after.
        QSqlDatabase db = QSqlDatabase::database(m_connection);
        db.transaction();
        QSqlQuery up(db);
        up.prepare(QStringLiteral("UPDATE spotify_tracks SET local_path = :p, score = :s, state = :st WHERE playlist_id = :pl AND pos = :pos"));
        int found = 0;
        for (const MatchOut &o : std::as_const(*out)) {
            if (o.state == QLatin1String("found") || o.state == QLatin1String("linked"))
                ++found;
            up.bindValue(QStringLiteral(":p"), o.path.isNull() ? QString::fromLatin1("") : o.path);   // NOT NULL column
            up.bindValue(QStringLiteral(":s"), o.score);
            up.bindValue(QStringLiteral(":st"), o.state);
            up.bindValue(QStringLiteral(":pl"), o.playlist);
            up.bindValue(QStringLiteral(":pos"), o.pos);
            up.exec();
        }
        db.commit();
        emit matchingChanged();
        musicBump();
        emit reconcileFinished(playlistId, found);
        startNextMatch();
    });
    emit matchingChanged();
    m_matchThread->start(QThread::LowPriority);
}

void Library::updateSpotifyRows(const QString &key, const QString &path, const QString &state, double score)
{
    // Every row of this track, in every playlist (by id, or by title and artist for Spotify local files).
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("SELECT playlist_id, pos, track_id, title, artist FROM spotify_tracks"));
    QVector<QPair<QString, int>> hits;
    while (q.next())
        if (trackKey(q.value(2).toString(), q.value(3).toString(), q.value(4).toString()) == key)
            hits.append({ q.value(0).toString(), q.value(1).toInt() });
    QSqlQuery up(QSqlDatabase::database(m_connection));
    up.prepare(QStringLiteral("UPDATE spotify_tracks SET local_path = :p, score = :s, state = :st WHERE playlist_id = :pl AND pos = :pos"));
    for (const auto &h : std::as_const(hits)) {
        up.bindValue(QStringLiteral(":p"), path.isNull() ? QString::fromLatin1("") : path);
        up.bindValue(QStringLiteral(":s"), score);
        up.bindValue(QStringLiteral(":st"), state);
        up.bindValue(QStringLiteral(":pl"), h.first);
        up.bindValue(QStringLiteral(":pos"), h.second);
        up.exec();
    }
    musicBump();
}

namespace {
struct TrackRef { QString id, title, artist, path; };
}

static TrackRef trackAt(const QString &connection, const QString &playlistId, int pos)
{
    QSqlQuery q(QSqlDatabase::database(connection));
    q.prepare(QStringLiteral("SELECT track_id, title, artist, local_path FROM spotify_tracks WHERE playlist_id = :id AND pos = :pos"));
    q.bindValue(QStringLiteral(":id"), playlistId);
    q.bindValue(QStringLiteral(":pos"), pos);
    if (!q.exec() || !q.next())
        return {};
    return { q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString() };
}

void Library::linkSpotifyTrack(const QString &playlistId, int pos, const QString &localPath)
{
    const TrackRef t = trackAt(m_connection, playlistId, pos);
    if (t.title.isEmpty() && t.id.isEmpty())
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO spotify_links (track_key, local_path, rejected) VALUES (:k, :p, '') "
                             "ON CONFLICT(track_key) DO UPDATE SET local_path = :p"));
    q.bindValue(QStringLiteral(":k"), trackKey(t.id, t.title, t.artist));
    q.bindValue(QStringLiteral(":p"), localPath);
    q.exec();
    updateSpotifyRows(trackKey(t.id, t.title, t.artist), localPath, QStringLiteral("linked"), 1);   // in every playlist
}

void Library::confirmSpotifyMatch(const QString &playlistId, int pos)
{
    const TrackRef t = trackAt(m_connection, playlistId, pos);
    if (!t.path.isEmpty())
        linkSpotifyTrack(playlistId, pos, t.path);
}

void Library::rejectSpotifyMatch(const QString &playlistId, int pos)
{
    const TrackRef t = trackAt(m_connection, playlistId, pos);
    if (t.path.isEmpty())
        return;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO spotify_links (track_key, local_path, rejected) VALUES (:k, '', :r) "
                             "ON CONFLICT(track_key) DO UPDATE SET local_path = '', rejected = :r"));
    q.bindValue(QStringLiteral(":k"), trackKey(t.id, t.title, t.artist));
    q.bindValue(QStringLiteral(":r"), t.path);
    q.exec();
    updateSpotifyRows(trackKey(t.id, t.title, t.artist), {}, QStringLiteral("missing"), 0);
}

void Library::removeSpotifyPlaylist(const QString &id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM spotify_tracks WHERE playlist_id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM spotify_playlists WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    musicBump();
}

// ---- Your names, covers and order for playlists --------------------------------------------------

namespace {
// A picture you chose for a playlist is copied into the app's data, so it stays if the original moves.
// Each choice gets its own file name (no stale picture in caches; choosing a picture that is already a
// cover can't delete itself), and the previous cover file is removed afterwards. A web address (a
// song's Spotify album art) is kept as it is.
QString keepCover(const QString &imagePath, const QString &name, const QString &previous)
{
    if (imagePath.isEmpty())
        return {};
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/covers");
    const QString old = previous.startsWith(QLatin1String("file:")) ? QUrl(previous).toLocalFile() : QString();
    if (imagePath.startsWith(QLatin1String("http"))) {
        if (!old.isEmpty() && old.startsWith(dir))
            QFile::remove(old);
        return imagePath;
    }
    const QString source = imagePath.startsWith(QLatin1String("file:")) ? QUrl(imagePath).toLocalFile() : imagePath;
    QDir().mkpath(dir);
    QString suffix = QFileInfo(source).suffix().toLower();
    if (suffix.isEmpty() || suffix == QLatin1String("img"))
        suffix = QStringLiteral("jpg");
    const QString target = dir + QLatin1Char('/') + name + QLatin1Char('-') + QString::number(QDateTime::currentMSecsSinceEpoch())
                           + QLatin1Char('.') + suffix;
    if (!QFile::copy(source, target))
        return {};
    if (!old.isEmpty() && old.startsWith(dir) && old != target)
        QFile::remove(old);
    return QUrl::fromLocalFile(target).toString();
}
}

void Library::renameSpotifyPlaylist(const QString &id, const QString &name)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE spotify_playlists SET custom_name = :n WHERE id = :id"));
    q.bindValue(QStringLiteral(":n"), name.trimmed().isNull() ? QString::fromLatin1("") : name.trimmed());   // "" = Spotify's name again
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    musicBump();
}

void Library::setSpotifyPlaylistCover(const QString &id, const QString &imagePath)
{
    const QString previous = spotifyPlaylist(id).value(QStringLiteral("customImage")).toString();
    const QString kept = keepCover(imagePath, QStringLiteral("spotify-") + id, previous);
    if (imagePath.isEmpty() && previous.startsWith(QLatin1String("file:")))
        QFile::remove(QUrl(previous).toLocalFile());   // back to Spotify's cover: drop the file
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE spotify_playlists SET custom_image = :i WHERE id = :id"));
    q.bindValue(QStringLiteral(":i"), kept.isNull() ? QString::fromLatin1("") : kept);   // "" = Spotify's cover again
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    musicBump();
}

void Library::moveSpotifyPlaylist(const QString &id, int to)
{
    QStringList order;
    for (const QVariant &p : spotifyPlaylists())
        order.append(p.toMap().value(QStringLiteral("id")).toString());
    const qsizetype from = order.indexOf(id);
    if (from < 0)
        return;
    order.move(from, std::clamp<qsizetype>(to, 0, order.size() - 1));
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE spotify_playlists SET pos = :p WHERE id = :id"));
    for (int i = 0; i < order.size(); ++i) {
        q.bindValue(QStringLiteral(":p"), i);
        q.bindValue(QStringLiteral(":id"), order.at(i));
        q.exec();
    }
    db.commit();
    musicBump();
}

void Library::setPlaylistCover(int id, const QString &imagePath)
{
    QString previous;
    for (const QVariant &p : playlists())
        if (p.toMap().value(QStringLiteral("id")).toInt() == id)
            previous = p.toMap().value(QStringLiteral("image")).toString();
    const QString kept = keepCover(imagePath, QStringLiteral("playlist-") + QString::number(id), previous);
    if (imagePath.isEmpty() && previous.startsWith(QLatin1String("file:")))
        QFile::remove(QUrl(previous).toLocalFile());
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE playlists SET image = :i WHERE id = :id"));
    q.bindValue(QStringLiteral(":i"), kept.isNull() ? QString::fromLatin1("") : kept);
    q.bindValue(QStringLiteral(":id"), id);
    q.exec();
    musicBump();
}

void Library::movePlaylist(int id, int to)
{
    QList<int> order;
    for (const QVariant &p : playlists())
        order.append(p.toMap().value(QStringLiteral("id")).toInt());
    const qsizetype from = order.indexOf(id);
    if (from < 0)
        return;
    order.move(from, std::clamp<qsizetype>(to, 0, order.size() - 1));
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE playlists SET pos = :p WHERE id = :id"));
    for (int i = 0; i < order.size(); ++i) {
        q.bindValue(QStringLiteral(":p"), i);
        q.bindValue(QStringLiteral(":id"), order.at(i));
        q.exec();
    }
    db.commit();
    musicBump();
}

QVariantList Library::playlistArtChoices(const QString &spotifyId, int playlistId) const
{
    // Album pictures of the playlist's songs, each once (for "use a song's album art").
    QStringList seen;
    QVariantList out;
    auto add = [&](const QString &url, const QString &label) {
        if (url.isEmpty() || seen.contains(url) || out.size() >= 24)
            return;
        seen.append(url);
        out.append(QVariantMap { { QStringLiteral("url"), url }, { QStringLiteral("label"), label } });
    };
    if (!spotifyId.isEmpty()) {
        for (const QVariant &v : spotifyTracks(spotifyId)) {
            const QVariantMap t = v.toMap();
            add(t.value(QStringLiteral("image")).toString(), t.value(QStringLiteral("album")).toString());
            const QString thumb = t.value(QStringLiteral("thumb")).toString();
            if (!thumb.isEmpty())
                add(QUrl::fromLocalFile(thumb).toString(), t.value(QStringLiteral("album")).toString());
        }
    } else if (playlistId >= 0) {
        QSqlQuery q(QSqlDatabase::database(m_connection));
        q.prepare(QStringLiteral("SELECT m.thumb, m.album FROM playlist_items i JOIN media m ON m.url = i.url "
                                 "WHERE i.playlist_id = :id AND m.thumb NOT IN ('', '-') ORDER BY i.pos"));
        q.bindValue(QStringLiteral(":id"), playlistId);
        q.exec();
        while (q.next())
            add(QUrl::fromLocalFile(q.value(0).toString()).toString(), q.value(1).toString());
    }
    return out;
}

QString Library::spotifyArtFor(const QString &localPath) const
{
    if (localPath.isEmpty())
        return {};
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT image FROM spotify_tracks WHERE local_path = :p AND image <> '' LIMIT 1"));
    q.bindValue(QStringLiteral(":p"), localPath);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

QList<QUrl> Library::spotifyPlaylistUrls(const QString &playlistId) const
{
    QList<QUrl> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT local_path FROM spotify_tracks WHERE playlist_id = :id AND local_path <> '' "
                             "AND state IN ('found', 'linked', 'check') ORDER BY pos"));
    q.bindValue(QStringLiteral(":id"), playlistId);
    q.exec();
    while (q.next())
        out.append(QUrl::fromLocalFile(q.value(0).toString()));
    return out;
}
