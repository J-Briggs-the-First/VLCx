#pragma once

// SpotifyAccount - reads your Spotify Liked Songs and playlists so VLCx can rebuild them from your own
// music files (phase 8, docs/roadmap.md). Read-only, off until you connect (guardrails/07).
//
// Sign-in is OAuth 2.0 "authorization code with PKCE": VLCx opens Spotify's consent page in your
// browser; Spotify sends the browser back to a one-off listener on http://127.0.0.1:43827/callback.
// No password and no client secret ever reach VLCx. Spotify requires every app to be registered, so
// you create a (free) app at developer.spotify.com and paste its Client ID; the connect dialog walks
// through it. The refresh token is kept in <app data>/spotify.json, readable only by you (0600);
// Disconnect deletes it.
//
// Spotify Web API as of the February 2026 changes (enforced 9 March 2026 for all development-mode apps):
// playlist songs come from GET /playlists/{id}/items (max 50 a page, the song under "item"); only
// playlists you own or collaborate on can be read (others answer 403); the playlist's song count is
// "items.total". A development-mode app needs its owner to have Premium, and each listener must be
// added under User Management in the dashboard (up to 5 for new apps).
//
// Endpoints can be redirected for tests (VLCX_SPOTIFY_ACCOUNTS, VLCX_SPOTIFY_API, or setEndpoints);
// with VLCX_SPOTIFY_AUTOLOGIN=1 the consent page is followed by VLCx itself instead of a browser
// (tools/fake-spotify.py answers it at once).

#include "library/Library.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QTcpServer;

class SpotifyAccount : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString clientId READ clientId WRITE setClientId NOTIFY clientIdChanged)
    Q_PROPERTY(QString redirectUri READ redirectUri CONSTANT)
    // "disconnected" | "waiting" (consent page open) | "connected"
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY busyChanged)        // what it's doing, in words
    // Reading a playlist: share read so far (0…1), or -1 when unknown.
    Q_PROPERTY(double progress READ progress NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // Your playlists and Liked Songs: [{ id, name, owner, count, image, snapshot, readable, why }]; Liked Songs is
    // id "liked". readable is false for playlists you follow but don't own or collaborate on (Spotify
    // doesn't let apps read those since March 2026); why says so. count is -1 when Spotify doesn't say.
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)
    Q_PROPERTY(Library *library READ library WRITE setLibrary NOTIFY libraryChanged)
    // After an import: playlists that couldn't be read, [{ id, name, reason }].
    Q_PROPERTY(QVariantList importProblems READ importProblems NOTIFY importFinished)

public:
    static constexpr quint16 kPort = 43827;

    explicit SpotifyAccount(QObject *parent = nullptr);
    ~SpotifyAccount() override;

    QString clientId() const { return m_clientId; }
    void setClientId(const QString &id);
    QString redirectUri() const;
    QString state() const { return m_state; }
    QString userName() const { return m_userName; }
    bool busy() const { return m_pending > 0; }
    QString status() const { return m_status; }
    double progress() const { return m_progress; }
    QString error() const { return m_error; }
    QVariantList playlists() const { return m_playlists; }
    QVariantList importProblems() const { return m_importProblems; }
    Library *library() const { return m_library; }
    void setLibrary(Library *library);

    // Opens Spotify's consent page (browser) and waits for the answer.
    Q_INVOKABLE void connectAccount();
    Q_INVOKABLE void cancelConnect();
    // Forgets the account (deletes the stored token). Imported playlists stay in the library.
    Q_INVOKABLE void disconnectAccount();
    // Re-reads your playlists and the Liked Songs count.
    Q_INVOKABLE void refreshPlaylists();
    // Reads the chosen playlists ("liked" = Liked Songs) and saves each into the library, which matches
    // them to your files. Emits importFinished.
    Q_INVOKABLE void importPlaylists(const QStringList &ids);
    // Cover art: Spotify's pictures are saved to the cache after an import (so they show at once and
    // offline). imageSource gives the cached copy when there is one, else the web address.
    Q_INVOKABLE QString imageSource(const QString &url) const;
    static QString imageCacheDir();
    // Links for gaps (phase 8): the track in Spotify, a YouTube Music search, store searches.
    Q_INVOKABLE static QUrl spotifyTrackUrl(const QString &trackId);
    Q_INVOKABLE static QUrl youTubeMusicSearchUrl(const QString &artist, const QString &title);
    Q_INVOKABLE static QVariantList storeSearchUrls(const QString &artist, const QString &title);   // [{ name, url }]

    void setEndpoints(const QString &accounts, const QString &api);   // tests
    void setTokenFile(const QString &path);                           // tests

    // One entry of a playlist's "items" (or Liked Songs) → { id, title, artist, album, durationMs, isrc, image },
    // or {} for episodes, removed songs and unknown shapes. Exposed for tests.
    static QVariantMap trackFromItem(const QJsonObject &entry);
    // PKCE helpers, exposed for tests.
    static QString codeVerifier();
    static QString codeChallenge(const QString &verifier);

signals:
    void imagesCached();
    void clientIdChanged();
    void stateChanged();
    void busyChanged();
    void errorChanged();
    void playlistsChanged();
    void libraryChanged();
    void importFinished(int playlists, int tracks);

private:
    void setState(const QString &s);
    void setError(const QString &e);
    void begin(const QString &status);
    void end();
    void onCallback();
    void exchangeCode(const QString &code);
    void tokenRequest(const QList<QPair<QString, QString>> &form, std::function<void(bool)> done);
    void saveToken() const;
    void loadToken();
    void fetchMe();
    // GET with the access token: refreshes once on 401, waits on 429 (Retry-After), follows `next` pages.
    // `failed` (optional) gets the HTTP status and Spotify's message; without it the error is shown.
    void apiGet(const QUrl &url, std::function<void(const QJsonObject &)> ok,
                std::function<void(int, const QString &)> failed = {});
    void getAllPages(const QUrl &first, QJsonArray *into, std::function<void()> done,
                     std::function<void(int, const QString &)> failed = {});
    void importNext();
    void cacheImages(const QStringList &urls);
    void downloadNextImage();
    QStringList m_imageQueue;
    int m_imageDownloads = 0;

    QNetworkAccessManager *m_net = nullptr;
    QTcpServer *m_listener = nullptr;
    QString m_accounts;
    QString m_api;
    QString m_tokenFile;
    QString m_clientId;
    QString m_state = QStringLiteral("disconnected");
    QString m_userName;
    QString m_userId;
    QVariantList m_importProblems;
    QString m_status;
    QString m_error;
    QVariantList m_playlists;
    QPointer<Library> m_library;
    int m_pending = 0;

    QString m_verifier;
    QString m_oauthState;
    QString m_accessToken;
    QString m_refreshToken;
    QDateTime m_expires;

    QString m_readingName;     // playlist being read, for the status line
    double m_progress = -1;
    QStringList m_importQueue;
    int m_imported = 0;
    int m_importedTracks = 0;
};
