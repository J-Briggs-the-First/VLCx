#pragma once

// Library - the media library (brief §6) on SQLite: folders you add (Videos or Music), their media,
// watch history and progress ("continue where you left off"), playlists, saved network streams and
// pins. QML reads it through invokables returning plain lists; `revision` changes when lists should
// be re-read. Scanning runs on a worker thread; artwork comes from Thumbnailer.

#include <QDateTime>
#include <atomic>
#include <memory>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "engine/VlcPlayer.h"

class Thumbnailer;

class Library : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(VlcPlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(QString databasePath READ databasePath WRITE setDatabasePath NOTIFY revisionChanged)
    Q_PROPERTY(QString thumbnailDirectory READ thumbnailDirectory WRITE setThumbnailDirectory NOTIFY revisionChanged)
    Q_PROPERTY(QVariantList roots READ roots NOTIFY revisionChanged)      // [{ path, kind, name, count }]
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY revisionChanged)              // no folders added yet
    // Rescans by itself when files appear, change or disappear in the library folders.
    Q_PROPERTY(bool watching READ watching NOTIFY watchingChanged)
    // Settings (phase 5): Privacy → remember history; Library → thumbnails, watch folders.
    Q_PROPERTY(bool historyEnabled READ historyEnabled WRITE setHistoryEnabled NOTIFY optionsChanged)
    Q_PROPERTY(bool thumbnailsEnabled READ thumbnailsEnabled WRITE setThumbnailsEnabled NOTIFY optionsChanged)
    Q_PROPERTY(bool watchEnabled READ watchEnabled WRITE setWatchEnabled NOTIFY optionsChanged)
    // Changes whenever a bookmark is added, renamed or removed (bookmarks don't touch `revision`).
    Q_PROPERTY(int bookmarkRevision READ bookmarkRevision NOTIFY bookmarksChanged)
    // Changes with likes and Spotify imports (phase 8).
    Q_PROPERTY(int musicRevision READ musicRevision NOTIFY musicChanged)
    // Matching Spotify songs to files runs in the background (phase 8); progress 0…1.
    Q_PROPERTY(bool matching READ matching NOTIFY matchingChanged)
    Q_PROPERTY(double matchProgress READ matchProgress NOTIFY matchingChanged)

public:
    explicit Library(QObject *parent = nullptr);
    ~Library() override;

    VlcPlayer *player() const { return m_player; }
    void setPlayer(VlcPlayer *player);
    QString databasePath() const { return m_dbPath; }
    void setDatabasePath(const QString &path);   // tests use a temporary file
    QString thumbnailDirectory() const { return m_thumbDir; }
    void setThumbnailDirectory(const QString &dir);
    QVariantList roots() const;
    bool scanning() const { return m_scanning; }
    int revision() const { return m_revision; }
    bool empty() const;
    bool watching() const { return !m_watcher.directories().isEmpty(); }
    bool historyEnabled() const { return m_historyEnabled; }
    void setHistoryEnabled(bool on);
    bool thumbnailsEnabled() const { return m_thumbnailsEnabled; }
    void setThumbnailsEnabled(bool on);
    bool watchEnabled() const { return m_watchEnabled; }
    void setWatchEnabled(bool on);
    // Deletes the cached thumbnails (they are made again when needed). Returns how many files.
    Q_INVOKABLE int clearThumbnails();
    // Debounce for change bursts (copying a season); tests shorten it.
    void setRescanDelay(int ms) { m_rescanDelay.setInterval(ms); }

    // --- Folders ---
    Q_INVOKABLE bool addRoot(const QUrl &folder, const QString &kind); // kind: "video" | "music"
    Q_INVOKABLE void removeRoot(const QString &path);
    Q_INVOKABLE void rescan();

    // --- Browsing ---
    // location: "videos", "music" (that section's folders) or an absolute folder path.
    // sort: "name" | "added" | "duration" | "unwatched" | "watched" | "recent". filter: substring of the name.
    // Items: { type: "folder", path, name, count, watchedCount } or
    //        { type: "media", path, url, name, kind, durationMs, positionMs, watched, playCount, lastPlayed,
    //          addedAt, thumb, title, artist, album }
    Q_INVOKABLE QVariantList browse(const QString &location, const QString &sort = QStringLiteral("name"),
                                    const QString &filter = QString()) const;
    Q_INVOKABLE QVariantList breadcrumbs(const QString &location) const;   // [{ name, location }]
    Q_INVOKABLE QString sectionOf(const QString &location) const;          // "videos" | "music" | ""
    Q_INVOKABLE QVariantList search(const QString &query, int limit = 200) const;
    Q_INVOKABLE QVariantList recentlyAdded(int limit = 20) const;
    // Every media file under a folder, in natural order ("Play all" on a show or season).
    Q_INVOKABLE QList<QUrl> mediaUrlsUnder(const QString &folder) const;

    // --- History and progress ---
    Q_INVOKABLE QVariantList continueWatching(int limit = 20) const;       // in progress, newest first
    Q_INVOKABLE QVariantList history(int limit = 100) const;               // everything played, newest first
    Q_INVOKABLE void clearHistory();
    // Where to resume, in ms: 0 unless the item was left between 30 s and 92 % and not finished.
    Q_INVOKABLE qint64 resumePosition(const QUrl &url) const;
    Q_INVOKABLE void setWatched(const QUrl &url, bool watched);

    // --- Playlists (saved collections, not the queue) ---
    Q_INVOKABLE QVariantList playlists() const;                            // [{ id, name, count }]
    Q_INVOKABLE QVariantList playlistItems(int id) const;                  // [{ pos, url, title }]
    Q_INVOKABLE int createPlaylist(const QString &name, const QList<QUrl> &urls = {});
    Q_INVOKABLE void addToPlaylist(int id, const QList<QUrl> &urls);
    Q_INVOKABLE void removeFromPlaylist(int id, int pos);
    Q_INVOKABLE void renamePlaylist(int id, const QString &name);
    Q_INVOKABLE void deletePlaylist(int id);
    Q_INVOKABLE QList<QUrl> playlistUrls(int id) const;

    // --- Network streams ---
    Q_INVOKABLE QVariantList streams() const;                              // [{ id, url, title }]
    Q_INVOKABLE bool addStream(const QUrl &url, const QString &title);
    Q_INVOKABLE void removeStream(int id);

    // --- Bookmarks (brief §8: Ctrl+B adds one instantly; listed in the sidebar) ---
    Q_INVOKABLE QVariantList bookmarks(const QUrl &url) const;             // [{ id, time, name }] by time
    // Adds a bookmark; an empty name becomes "Bookmark N". Returns its id (-1 on failure).
    Q_INVOKABLE int addBookmark(const QUrl &url, qint64 timeMs, const QString &name = {});
    Q_INVOKABLE void renameBookmark(int id, const QString &name);
    Q_INVOKABLE void removeBookmark(int id);
    int bookmarkRevision() const { return m_bookmarkRevision; }

    // --- Music (phase 8): liked songs and imported Spotify playlists -------------------------------
    // Locations: "music:liked", "music:playlists", "music:spotify:<playlist id>" (the id "liked" is
    // Spotify's Liked Songs).
    Q_INVOKABLE bool isLiked(const QString &path) const;
    Q_INVOKABLE void setLiked(const QString &path, bool liked);
    // Saves one imported playlist (replacing an earlier import of it) and matches it to local files.
    // playlist: { id, name, owner, image, snapshot }; tracks: [{ id, title, artist, album, durationMs, isrc, image }]
    Q_INVOKABLE void saveSpotifyPlaylist(const QVariantMap &playlist, const QVariantList &tracks);
    // [{ id, name, owner, image, count, found, check, missing, importedAt }] in Spotify's order
    Q_INVOKABLE QVariantList spotifyPlaylists() const;
    Q_INVOKABLE QVariantMap spotifyPlaylist(const QString &id) const;
    QVariantList spotifyPlaylistRows(const QString &only) const;   // "" = all
    // [{ pos, id, title, artist, album, durationMs, image, path, url, score, state }]; state: found | check | linked | missing
    Q_INVOKABLE QVariantList spotifyTracks(const QString &playlistId) const;
    // Re-matches one playlist ("" = all) against the music in the library, on a worker thread (the
    // database stays on this one). Emits reconcileFinished(playlistId, found); `matching` and
    // `matchProgress` follow it. Requests made meanwhile run afterwards.
    Q_INVOKABLE void reconcileSpotify(const QString &playlistId = {});
    bool matching() const { return m_matchThread != nullptr; }
    double matchProgress() const;
    Q_INVOKABLE void linkSpotifyTrack(const QString &playlistId, int pos, const QString &localPath);   // "this file"
    Q_INVOKABLE void confirmSpotifyMatch(const QString &playlistId, int pos);                           // "yes, that one"
    Q_INVOKABLE void rejectSpotifyMatch(const QString &playlistId, int pos);                            // "not this one"
    Q_INVOKABLE void removeSpotifyPlaylist(const QString &id);
    // Your own name, cover and order (imported playlists keep Spotify's as the fallback: "" restores it).
    Q_INVOKABLE void renameSpotifyPlaylist(const QString &id, const QString &name);
    Q_INVOKABLE void setSpotifyPlaylistCover(const QString &id, const QString &imagePath);
    Q_INVOKABLE void moveSpotifyPlaylist(const QString &id, int to);
    Q_INVOKABLE void setPlaylistCover(int id, const QString &imagePath);
    // Pictures to choose a cover from: the album art of the playlist's songs, each once ([{ url, label }]).
    Q_INVOKABLE QVariantList playlistArtChoices(const QString &spotifyId, int playlistId = -1) const;
    Q_INVOKABLE void movePlaylist(int id, int to);
    // Spotify's album picture for a local file that a Spotify track matched ("" if none): the cover
    // for songs without one of their own.
    Q_INVOKABLE QString spotifyArtFor(const QString &localPath) const;
    // Local files of a playlist in order, skipping what's missing (for playback).
    Q_INVOKABLE QList<QUrl> spotifyPlaylistUrls(const QString &playlistId) const;
    int musicRevision() const { return m_musicRevision; }

    // --- Pins (favourite folders and playlists in the navigation) ---
    Q_INVOKABLE QVariantList pins() const;                                 // [{ id, kind, target, label }]
    Q_INVOKABLE void pin(const QString &kind, const QString &target, const QString &label);
    Q_INVOKABLE void unpin(const QString &kind, const QString &target);
    Q_INVOKABLE bool isPinned(const QString &kind, const QString &target) const;

    // --- Artwork ---
    // The cached thumbnail or cover for a library item, "" if none yet; queues generation when missing.
    Q_INVOKABLE QString thumbnail(const QString &path);

    // Stable key for a media URL (history rows are keyed by it).
    static QString key(const QUrl &url);

signals:
    void bookmarksChanged();
    void musicChanged();
    void matchingChanged();
    void reconcileFinished(const QString &playlistId, int found);
    void playerChanged();
    void revisionChanged();
    void scanningChanged();
    void scanFinished(int added, int removed);
    void watchingChanged();
    void optionsChanged();
    void thumbnailReady(const QString &path, const QString &image);

private:
    bool open();
    void close();
    bool migrate();
    void bump();
    void applyScan(const QVariantList &found, const QStringList &scannedRoots);
    void onThumbnail(const QString &path, const QString &image, const QVariantMap &meta);
    void sweepTags();
    void updateWatches(const QStringList &folders);
    QVariantList browseMusic(const QString &location, const QString &sort, const QString &filter) const;

    // Progress tracking
    void onMediaChanged();
    void onTimeChanged();
    void onEndReached();
    void saveProgress(bool final);
    void startedPlaying(const QUrl &url, const QString &title);

    QVariantMap mediaRow(const class QSqlQuery &q) const;

    QPointer<VlcPlayer> m_player;
    QString m_dbPath;
    QString m_thumbDir;
    QString m_connection;
    bool m_scanning = false;
    int m_revision = 0;
    Thumbnailer *m_thumbnailer = nullptr;
    QSet<QString> m_thumbRequested;
    bool m_tagsChanged = false;
    QFileSystemWatcher m_watcher;
    QTimer m_rescanDelay;
    bool m_rescanPending = false;      // a change arrived during a scan
    bool m_historyEnabled = true;
    bool m_thumbnailsEnabled = true;
    bool m_watchEnabled = true;
    QStringList m_lastWatchFolders;    // re-applied when watching is switched back on

    // Item currently tracked for progress
    QUrl m_trackedUrl;
    QString m_trackedTitle;
    qint64 m_trackedTime = 0;
    qint64 m_trackedLength = 0;
    QElapsedTimer m_sinceSave;
    int m_bookmarkRevision = 0;
    int m_musicRevision = 0;
    void musicBump() { ++m_musicRevision; emit musicChanged(); bump(); }
    // Background matching (LibraryMusic.cpp)
    void startNextMatch();
    void updateSpotifyRows(const QString &trackKey, const QString &path, const QString &state, double score);
    class QThread *m_matchThread = nullptr;
    QPointer<class QThread> m_scanThread;           // the folder walk (Library.cpp, rescan)
    std::shared_ptr<std::atomic<bool>> m_scanCancel = std::make_shared<std::atomic<bool>>(false);
    QStringList m_matchQueue;              // playlist ids waiting ("" = all)
    std::shared_ptr<std::atomic<int>> m_matchDone;
    int m_matchTotal = 0;
    QTimer m_matchTick;
};
