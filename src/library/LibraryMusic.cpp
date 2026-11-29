// Library: liked songs and imported Spotify playlists, matched to local files (phase 8).
// Split from Library.cpp to keep it readable. Only the GUI thread touches the database.

#include "library/Library.h"

#include "music/TrackMatcher.h"

#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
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
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral(
        "SELECT p.id, p.name, p.owner, p.image, p.imported_at, COUNT(t.pos), "
        "SUM(CASE WHEN t.state IN ('found', 'linked') THEN 1 ELSE 0 END), SUM(CASE WHEN t.state = 'check' THEN 1 ELSE 0 END), "
        "SUM(CASE WHEN t.state = 'missing' THEN 1 ELSE 0 END), "
        "(SELECT image FROM spotify_tracks i WHERE i.playlist_id = p.id AND i.image <> '' ORDER BY i.pos LIMIT 1) "
        "FROM spotify_playlists p LEFT JOIN spotify_tracks t ON t.playlist_id = p.id GROUP BY p.id ORDER BY p.pos, p.name"));
    while (q.next()) {
        QString image = q.value(3).toString();
        if (image.isEmpty())
            image = q.value(9).toString();
        out.append(QVariantMap { { QStringLiteral("type"), QStringLiteral("spotify") }, { QStringLiteral("id"), q.value(0).toString() },
                                 { QStringLiteral("name"), q.value(1).toString() }, { QStringLiteral("owner"), q.value(2).toString() },
                                 { QStringLiteral("image"), image }, { QStringLiteral("importedAt"), q.value(4).toLongLong() },
                                 { QStringLiteral("count"), q.value(5).toInt() }, { QStringLiteral("found"), q.value(6).toInt() },
                                 { QStringLiteral("check"), q.value(7).toInt() }, { QStringLiteral("missing"), q.value(8).toInt() },
                                 { QStringLiteral("location"), QStringLiteral("music:spotify:") + q.value(0).toString() } });
    }
    return out;
}

QVariantMap Library::spotifyPlaylist(const QString &id) const
{
    for (const QVariant &v : spotifyPlaylists())
        if (v.toMap().value(QStringLiteral("id")).toString() == id)
            return v.toMap();
    return {};
}

QVariantList Library::spotifyTracks(const QString &playlistId) const
{
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT t.pos, t.track_id, t.title, t.artist, t.album, t.duration_ms, t.image, t.local_path, t.score, t.state, "
                             "m.thumb FROM spotify_tracks t LEFT JOIN media m ON m.path = t.local_path "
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
            { QStringLiteral("liked"), !path.isEmpty() && isLiked(path) } });
    }
    return out;
}

int Library::reconcileSpotify(const QString &playlistId)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);

    // Every song in the library, with a title and artist even when untagged (from the file name).
    QVector<MatchTrack> locals;
    QSet<QString> localPaths;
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
        locals.append({ path, title, artist, q.value(5).toString(), q.value(6).toLongLong() });
        localPaths.insert(path);
    }
    const TrackMatcher matcher(locals);

    // Manual decisions, by track.
    QHash<QString, QPair<QString, QString>> links;   // key → (linked path, rejected path)
    q.exec(QStringLiteral("SELECT track_key, local_path, rejected FROM spotify_links"));
    while (q.next())
        links.insert(q.value(0).toString(), { q.value(1).toString(), q.value(2).toString() });

    struct Row { QString playlist; int pos; QString id, title, artist, album; qint64 duration; };
    QVector<Row> rows;
    if (playlistId.isEmpty()) {
        q.exec(QStringLiteral("SELECT playlist_id, pos, track_id, title, artist, album, duration_ms FROM spotify_tracks"));
    } else {
        q.prepare(QStringLiteral("SELECT playlist_id, pos, track_id, title, artist, album, duration_ms FROM spotify_tracks WHERE playlist_id = :id"));
        q.bindValue(QStringLiteral(":id"), playlistId);
        q.exec();
    }
    while (q.next())
        rows.append({ q.value(0).toString(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toString(),
                      q.value(4).toString(), q.value(5).toString(), q.value(6).toLongLong() });

    int found = 0;
    db.transaction();
    QSqlQuery up(db);
    up.prepare(QStringLiteral("UPDATE spotify_tracks SET local_path = :p, score = :s, state = :st WHERE playlist_id = :pl AND pos = :pos"));
    for (const Row &r : std::as_const(rows)) {
        const auto link = links.value(trackKey(r.id, r.title, r.artist));
        QString path, state;
        double score = 0;
        if (!link.first.isEmpty() && (localPaths.contains(link.first) || QFileInfo::exists(link.first))) {
            path = link.first;
            state = QStringLiteral("linked");
            score = 1;
        } else {
            const MatchResult m = matcher.best({ r.id, r.title, r.artist, r.album, r.duration });
            path = m.key;
            state = m.state;
            score = m.score;
            if (!path.isEmpty() && path == link.second) {   // "not this one"
                path.clear();
                state = QStringLiteral("missing");
            }
        }
        if (state == QLatin1String("found") || state == QLatin1String("linked"))
            ++found;
        up.bindValue(QStringLiteral(":p"), path.isNull() ? QString::fromLatin1("") : path);   // NOT NULL column
        up.bindValue(QStringLiteral(":s"), score);
        up.bindValue(QStringLiteral(":st"), state);
        up.bindValue(QStringLiteral(":pl"), r.playlist);
        up.bindValue(QStringLiteral(":pos"), r.pos);
        up.exec();
    }
    db.commit();
    musicBump();
    return found;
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
    reconcileSpotify();   // the same track may be in several playlists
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
    reconcileSpotify();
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
