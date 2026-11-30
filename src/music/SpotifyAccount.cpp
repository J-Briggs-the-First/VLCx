#include "music/SpotifyAccount.h"

#include "library/Library.h"

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>

namespace {

const char *const kScopes = "user-library-read playlist-read-private playlist-read-collaborative";

QString artistsOf(const QJsonObject &track)
{
    QStringList names;
    for (const QJsonValue &a : track.value(QStringLiteral("artists")).toArray())
        names.append(a.toObject().value(QStringLiteral("name")).toString());
    return names.join(QStringLiteral(", "));
}

// The middle-sized picture (Spotify lists 640, 300, 64 px).
QString imageOf(const QJsonObject &obj)
{
    const QJsonArray images = obj.value(QStringLiteral("images")).toArray();
    if (images.isEmpty())
        return {};
    return images.at(images.size() > 1 ? 1 : 0).toObject().value(QStringLiteral("url")).toString();
}

// Spotify's answer explained in words, from the status and its own message.
QString explain(int status, const QString &message)
{
    if (status == 403 && message.contains(QLatin1String("not registered"), Qt::CaseInsensitive))
        return SpotifyAccount::tr("This Spotify account isn't allowed to use your app yet. In the Spotify developer dashboard, open "
                                  "your app → User Management and add the account's name and e-mail. (Development-mode apps also need "
                                  "the app's owner to have Spotify Premium.)");
    if (status == 403)
        return SpotifyAccount::tr("Spotify refused (403)%1. Since March 2026 apps can only read playlists you own or collaborate on, "
                                  "and the app's owner needs Spotify Premium.").arg(message.isEmpty() ? QString() : QStringLiteral(": ") + message);
    if (status == 401)
        return SpotifyAccount::tr("Spotify signed VLCx out. Connect again.");
    if (status == 404)
        return SpotifyAccount::tr("Spotify couldn't find it (404).");
    return SpotifyAccount::tr("Spotify didn't answer (%1).").arg(message.isEmpty() ? QString::number(status) : message);
}

} // namespace

QVariantMap SpotifyAccount::trackFromItem(const QJsonObject &entry)
{
    // Since February 2026 the song is under "item"; "track" is deprecated (and may be a plain boolean).
    QJsonObject t = entry.value(QStringLiteral("item")).toObject();
    if (t.isEmpty())
        t = entry.value(QStringLiteral("track")).toObject();
    if (t.isEmpty() || t.value(QStringLiteral("type")).toString(QStringLiteral("track")) != QLatin1String("track"))
        return {};   // a removed song, a podcast episode, or something new
    const QJsonObject album = t.value(QStringLiteral("album")).toObject();
    return { { QStringLiteral("id"), t.value(QStringLiteral("id")).toString() },   // "" for Spotify "local files"
             { QStringLiteral("title"), t.value(QStringLiteral("name")).toString() },
             { QStringLiteral("artist"), artistsOf(t) },
             { QStringLiteral("album"), album.value(QStringLiteral("name")).toString() },
             { QStringLiteral("durationMs"), qint64(t.value(QStringLiteral("duration_ms")).toDouble()) },
             { QStringLiteral("isrc"), t.value(QStringLiteral("external_ids")).toObject().value(QStringLiteral("isrc")).toString() },
             { QStringLiteral("image"), imageOf(album) } };
}


SpotifyAccount::SpotifyAccount(QObject *parent)
    : QObject(parent)
    , m_net(new QNetworkAccessManager(this))
{
    m_accounts = qEnvironmentVariable("VLCX_SPOTIFY_ACCOUNTS", QStringLiteral("https://accounts.spotify.com"));
    m_api = qEnvironmentVariable("VLCX_SPOTIFY_API", QStringLiteral("https://api.spotify.com/v1"));
    m_tokenFile = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/spotify.json");
    m_clientId = QSettings().value(QStringLiteral("spotify/clientId")).toString();
    loadToken();
}

SpotifyAccount::~SpotifyAccount() = default;

void SpotifyAccount::setEndpoints(const QString &accounts, const QString &api)
{
    m_accounts = accounts;
    m_api = api;
}

void SpotifyAccount::setTokenFile(const QString &path)
{
    m_tokenFile = path;
    m_accessToken.clear();
    m_refreshToken.clear();
    m_userName.clear();
    setState(QStringLiteral("disconnected"));
    loadToken();
}

void SpotifyAccount::setClientId(const QString &id)
{
    const QString trimmed = id.trimmed();
    if (trimmed == m_clientId)
        return;
    m_clientId = trimmed;
    QSettings().setValue(QStringLiteral("spotify/clientId"), m_clientId);
    emit clientIdChanged();
}

QString SpotifyAccount::redirectUri() const
{
    return QStringLiteral("http://127.0.0.1:%1/callback").arg(kPort);
}

void SpotifyAccount::setLibrary(Library *library)
{
    if (m_library == library)
        return;
    m_library = library;
    emit libraryChanged();
}

void SpotifyAccount::setState(const QString &s)
{
    if (s == m_state)
        return;
    m_state = s;
    emit stateChanged();
}

void SpotifyAccount::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}

void SpotifyAccount::begin(const QString &status)
{
    ++m_pending;
    m_status = status;
    emit busyChanged();
}

void SpotifyAccount::end()
{
    m_pending = std::max(0, m_pending - 1);
    if (m_pending == 0)
        m_status.clear();
    emit busyChanged();
}

// ---- PKCE ----------------------------------------------------------------------------------------

QString SpotifyAccount::codeVerifier()
{
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~";
    QString out;
    for (int i = 0; i < 64; ++i)
        out += QLatin1Char(alphabet[QRandomGenerator::system()->bounded(int(sizeof(alphabet) - 1))]);
    return out;
}

QString SpotifyAccount::codeChallenge(const QString &verifier)
{
    const QByteArray hash = QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256);
    return QString::fromLatin1(hash.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

// ---- Sign-in -------------------------------------------------------------------------------------

void SpotifyAccount::connectAccount()
{
    setError({});
    if (m_clientId.isEmpty()) {
        setError(tr("Paste your app's Client ID first."));
        return;
    }
    if (!m_listener) {
        m_listener = new QTcpServer(this);
        connect(m_listener, &QTcpServer::newConnection, this, &SpotifyAccount::onCallback);
    }
    if (!m_listener->isListening() && !m_listener->listen(QHostAddress::LocalHost, kPort)) {
        setError(tr("Port %1 on this computer is busy, so Spotify can't send you back. Close whatever uses it and try again.").arg(kPort));
        return;
    }
    m_verifier = codeVerifier();
    m_oauthState = codeVerifier().left(16);
    QUrl url(m_accounts + QStringLiteral("/authorize"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), m_clientId);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("redirect_uri"), redirectUri());
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("code_challenge"), codeChallenge(m_verifier));
    query.addQueryItem(QStringLiteral("state"), m_oauthState);
    query.addQueryItem(QStringLiteral("scope"), QString::fromLatin1(kScopes));
    url.setQuery(query);
    setState(QStringLiteral("waiting"));
    // Nobody answered the consent page (tab closed, wrong account…): stop waiting after 5 minutes.
    QTimer::singleShot(5 * 60 * 1000, this, [this, oauthState = m_oauthState] {
        if (m_state == QLatin1String("waiting") && m_oauthState == oauthState) {
            cancelConnect();
            setError(tr("No answer from Spotify's page after 5 minutes. Press Connect to try again."));
        }
    });

    if (qEnvironmentVariableIntValue("VLCX_SPOTIFY_AUTOLOGIN") == 1) {
        // Tests and the UI check: the fake consent page answers with a redirect to our listener.
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        QNetworkReply *reply = m_net->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            const QUrl next = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
            if (next.isValid())
                m_net->get(QNetworkRequest(next))->setParent(this);
        });
    } else {
        QDesktopServices::openUrl(url);
    }
}

void SpotifyAccount::cancelConnect()
{
    if (m_listener)
        m_listener->close();
    if (m_state == QLatin1String("waiting"))
        setState(m_refreshToken.isEmpty() ? QStringLiteral("disconnected") : QStringLiteral("connected"));
}

void SpotifyAccount::onCallback()
{
    while (QTcpSocket *socket = m_listener->nextPendingConnection()) {
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
            const QByteArray request = socket->readAll();
            const QByteArray line = request.left(request.indexOf("\r\n"));
            const QList<QByteArray> parts = line.split(' ');
            const QUrl url(QString::fromLatin1(parts.value(1)));
            if (!url.path().endsWith(QLatin1String("/callback"))) {
                socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                socket->disconnectFromHost();
                return;
            }
            const QUrlQuery q(url);
            const QString code = q.queryItemValue(QStringLiteral("code"));
            const QString error = q.queryItemValue(QStringLiteral("error"));
            const bool ok = !code.isEmpty() && q.queryItemValue(QStringLiteral("state")) == m_oauthState;
            const QByteArray body = ok
                ? "<!doctype html><meta charset=utf-8><title>VLCx</title><body style='font:16px sans-serif;background:#0E0E0E;color:#E6E6E6;"
                  "text-align:center;padding-top:20vh'><h2 style='color:#D37918'>VLCx is connected to Spotify</h2>"
                  "<p>You can close this tab and go back to VLCx.</p>"
                : "<!doctype html><meta charset=utf-8><title>VLCx</title><body style='font:16px sans-serif;background:#0E0E0E;color:#E6E6E6;"
                  "text-align:center;padding-top:20vh'><h2>VLCx was not connected</h2><p>You can close this tab.</p>";
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
            m_listener->close();   // one answer only
            if (ok) {
                exchangeCode(code);
            } else {
                setState(m_refreshToken.isEmpty() ? QStringLiteral("disconnected") : QStringLiteral("connected"));
                setError(error == QLatin1String("access_denied") ? tr("Spotify access wasn't allowed. Nothing was imported.")
                                                                 : tr("Spotify didn't sign you in (%1).").arg(error.isEmpty() ? tr("unexpected answer") : error));
            }
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }
}

void SpotifyAccount::exchangeCode(const QString &code)
{
    tokenRequest({ { QStringLiteral("grant_type"), QStringLiteral("authorization_code") },
                   { QStringLiteral("code"), code },
                   { QStringLiteral("redirect_uri"), redirectUri() },
                   { QStringLiteral("client_id"), m_clientId },
                   { QStringLiteral("code_verifier"), m_verifier } },
                 [this](bool ok) {
                     if (ok)
                         fetchMe();
                     else
                         setState(QStringLiteral("disconnected"));
                 });
}

void SpotifyAccount::tokenRequest(const QList<QPair<QString, QString>> &form, std::function<void(bool)> done)
{
    QUrlQuery body;
    for (const auto &kv : form)
        body.addQueryItem(kv.first, QString::fromLatin1(QUrl::toPercentEncoding(kv.second)));
    QNetworkRequest req(QUrl(m_accounts + QStringLiteral("/api/token")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    begin(tr("Signing in…"));
    QNetworkReply *reply = m_net->post(req, body.toString(QUrl::FullyEncoded).toLatin1());
    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        reply->deleteLater();
        end();
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() != QNetworkReply::NoError || !o.contains(QStringLiteral("access_token"))) {
            setError(tr("Spotify refused the sign-in: %1").arg(o.value(QStringLiteral("error_description")).toString(reply->errorString())));
            done(false);
            return;
        }
        m_accessToken = o.value(QStringLiteral("access_token")).toString();
        if (o.contains(QStringLiteral("refresh_token")))
            m_refreshToken = o.value(QStringLiteral("refresh_token")).toString();
        m_expires = QDateTime::currentDateTimeUtc().addSecs(qint64(o.value(QStringLiteral("expires_in")).toDouble(3600)) - 60);
        saveToken();
        done(true);
    });
}

void SpotifyAccount::fetchMe()
{
    apiGet(QUrl(m_api + QStringLiteral("/me")), [this](const QJsonObject &me) {
        m_userId = me.value(QStringLiteral("id")).toString();
        m_userName = me.value(QStringLiteral("display_name")).toString(m_userId);
        saveToken();
        setState(QStringLiteral("connected"));
        refreshPlaylists();
    }, [this](int status, const QString &message) {
        // Signed in, but Spotify won't let this account use the app (not on the app's user list).
        setError(explain(status, message));
        m_accessToken.clear();
        m_refreshToken.clear();
        QFile::remove(m_tokenFile);
        setState(QStringLiteral("disconnected"));
    });
}

void SpotifyAccount::disconnectAccount()
{
    cancelConnect();
    QFile::remove(m_tokenFile);
    m_accessToken.clear();
    m_refreshToken.clear();
    m_userName.clear();
    m_userId.clear();
    m_playlists.clear();
    emit playlistsChanged();
    setState(QStringLiteral("disconnected"));
}

void SpotifyAccount::saveToken() const
{
    QDir().mkpath(QFileInfo(m_tokenFile).absolutePath());
    QFile f(m_tokenFile);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);   // 0600: yours only
    f.write(QJsonDocument(QJsonObject { { QStringLiteral("refresh_token"), m_refreshToken },
                                        { QStringLiteral("user"), m_userName },
                                        { QStringLiteral("user_id"), m_userId },
                                        { QStringLiteral("client_id"), m_clientId } }).toJson());
}

void SpotifyAccount::loadToken()
{
    QFile f(m_tokenFile);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    m_refreshToken = o.value(QStringLiteral("refresh_token")).toString();
    m_userName = o.value(QStringLiteral("user")).toString();
    m_userId = o.value(QStringLiteral("user_id")).toString();
    if (!m_refreshToken.isEmpty())
        setState(QStringLiteral("connected"));   // a fresh access token is fetched on first use
}

// ---- API -----------------------------------------------------------------------------------------

void SpotifyAccount::apiGet(const QUrl &url, std::function<void(const QJsonObject &)> ok,
                            std::function<void(int, const QString &)> failed)
{
    auto send = [this, url, ok, failed](auto &&self, bool retried) -> void {
        if (m_accessToken.isEmpty() || QDateTime::currentDateTimeUtc() >= m_expires) {
            if (m_refreshToken.isEmpty()) {
                setError(tr("Connect to Spotify first."));
                setState(QStringLiteral("disconnected"));
                return;
            }
            tokenRequest({ { QStringLiteral("grant_type"), QStringLiteral("refresh_token") },
                           { QStringLiteral("refresh_token"), m_refreshToken },
                           { QStringLiteral("client_id"), m_clientId } },
                         [this, self, retried](bool fine) {
                             if (fine) self(self, retried);
                             else disconnectAccount();
                         });
            return;
        }
        QNetworkRequest req(url);
        req.setRawHeader("Authorization", "Bearer " + m_accessToken.toLatin1());
        begin(m_status.isEmpty() ? tr("Reading from Spotify…") : m_status);
        QNetworkReply *reply = m_net->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, self, retried, ok, failed] {
            reply->deleteLater();
            end();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (code == 401 && !retried) {          // expired early: refresh once
                m_accessToken.clear();
                self(self, true);
                return;
            }
            if (code == 429) {                      // too many requests: wait as told
                const int wait = std::clamp(reply->rawHeader("Retry-After").toInt(), 1, 60);
                QTimer::singleShot(wait * 1000, this, [self, retried] { self(self, retried); });
                return;
            }
            const QJsonObject body = QJsonDocument::fromJson(reply->readAll()).object();
            if (reply->error() != QNetworkReply::NoError) {
                const QJsonValue err = body.value(QStringLiteral("error"));
                const QString message = err.isObject() ? err.toObject().value(QStringLiteral("message")).toString() : err.toString();
                if (failed)
                    failed(code, message.isEmpty() && !code ? reply->errorString() : message);
                else
                    setError(explain(code, message.isEmpty() && !code ? reply->errorString() : message));
                return;
            }
            ok(body);
        });
    };
    send(send, false);
}

void SpotifyAccount::getAllPages(const QUrl &first, QJsonArray *into, std::function<void()> done,
                                 std::function<void(int, const QString &)> failed)
{
    apiGet(first, [this, into, done, failed](const QJsonObject &page) {
        for (const QJsonValue &v : page.value(QStringLiteral("items")).toArray())
            into->append(v);
        const int total = page.value(QStringLiteral("total")).toInt();
        if (!m_readingName.isEmpty() && total > 0) {   // "Reading “Liked Songs”: 350 of 1,500 songs"
            m_progress = std::min(1.0, double(into->size()) / total);
            m_status = tr("Reading “%1”: %2 of %3 songs").arg(m_readingName, QLocale().toString(qsizetype(into->size())), QLocale().toString(total));
            emit busyChanged();
        }
        const QString next = page.value(QStringLiteral("next")).toString();
        if (next.isEmpty())
            done();
        else
            getAllPages(QUrl(next), into, done, failed);
    }, failed);
}

void SpotifyAccount::refreshPlaylists()
{
    setError({});
    if (m_userId.isEmpty() && !m_refreshToken.isEmpty()) {   // needed to tell your playlists from followed ones
        apiGet(QUrl(m_api + QStringLiteral("/me")), [this](const QJsonObject &me) {
            m_userId = me.value(QStringLiteral("id")).toString();
            if (m_userName.isEmpty())
                m_userName = me.value(QStringLiteral("display_name")).toString(m_userId);
            saveToken();
            if (!m_userId.isEmpty())
                refreshPlaylists();
        });
        return;
    }
    auto *items = new QJsonArray;
    getAllPages(QUrl(m_api + QStringLiteral("/me/playlists?limit=50")), items, [this, items] {
        QVariantList list;
        for (const QJsonValue &v : std::as_const(*items)) {
            const QJsonObject p = v.toObject();
            if (p.isEmpty())
                continue;
            // Song count: "items.total" since February 2026 ("tracks.total" before); absent for followed playlists.
            QJsonObject counts = p.value(QStringLiteral("items")).toObject();
            if (counts.isEmpty())
                counts = p.value(QStringLiteral("tracks")).toObject();
            const QJsonObject owner = p.value(QStringLiteral("owner")).toObject();
            const bool mine = !m_userId.isEmpty() && owner.value(QStringLiteral("id")).toString() == m_userId;
            const bool readable = mine || p.value(QStringLiteral("collaborative")).toBool() || m_userId.isEmpty();
            list.append(QVariantMap { { QStringLiteral("id"), p.value(QStringLiteral("id")).toString() },
                                      { QStringLiteral("name"), p.value(QStringLiteral("name")).toString() },
                                      { QStringLiteral("owner"), owner.value(QStringLiteral("display_name")).toString(owner.value(QStringLiteral("id")).toString()) },
                                      { QStringLiteral("count"), counts.contains(QStringLiteral("total")) ? counts.value(QStringLiteral("total")).toInt() : -1 },
                                      { QStringLiteral("image"), imageOf(p) },
                                      { QStringLiteral("snapshot"), p.value(QStringLiteral("snapshot_id")).toString() },
                                      { QStringLiteral("readable"), readable },
                                      { QStringLiteral("why"), readable ? QString() : tr("Followed, not yours: Spotify only lets apps read playlists you own or collaborate on. Make a copy in Spotify (⋯ → Add to other playlist → New playlist) to import it.") } });
        }
        delete items;
        apiGet(QUrl(m_api + QStringLiteral("/me/tracks?limit=1")), [this, list](const QJsonObject &liked) {
            QVariantList all { QVariantMap { { QStringLiteral("id"), QStringLiteral("liked") }, { QStringLiteral("name"), tr("Liked Songs") },
                                             { QStringLiteral("owner"), m_userName },
                                             { QStringLiteral("count"), liked.value(QStringLiteral("total")).toInt() },
                                             { QStringLiteral("readable"), true }, { QStringLiteral("why"), QString() } } };
            all += list;
            m_playlists = all;
            emit playlistsChanged();
        });
    });
}

void SpotifyAccount::importPlaylists(const QStringList &ids)
{
    setError({});
    m_importQueue = ids;
    m_imported = 0;
    m_importedTracks = 0;
    m_importProblems.clear();
    importNext();
}

void SpotifyAccount::importNext()
{
    if (m_importQueue.isEmpty()) {
        m_readingName.clear();
        m_progress = -1;
        // Keep the covers: every playlist picture and album picture of what was imported.
        if (m_library) {
            QStringList urls;
            for (const QVariant &p : m_library->spotifyPlaylists()) {
                urls.append(p.toMap().value(QStringLiteral("image")).toString());
                for (const QVariant &t : m_library->spotifyTracks(p.toMap().value(QStringLiteral("id")).toString()))
                    urls.append(t.toMap().value(QStringLiteral("image")).toString());
            }
            cacheImages(urls);
        }
        emit importFinished(m_imported, m_importedTracks);
        return;
    }
    const QString id = m_importQueue.takeFirst();
    QVariantMap info { { QStringLiteral("id"), id } };
    for (const QVariant &p : std::as_const(m_playlists))
        if (p.toMap().value(QStringLiteral("id")).toString() == id)
            info = p.toMap();
    m_readingName = info.value(QStringLiteral("name")).toString();
    m_progress = -1;
    m_status = tr("Reading “%1”…").arg(m_readingName);
    emit busyChanged();
    // Liked Songs: GET /me/tracks; a playlist: GET /playlists/{id}/items (both at most 50 a page).
    const QUrl url(id == QLatin1String("liked") ? m_api + QStringLiteral("/me/tracks?limit=50")
                                                 : m_api + QStringLiteral("/playlists/%1/items?limit=50&additional_types=track").arg(id));
    auto *items = new QJsonArray;
    auto failed = [this, items, info](int status, const QString &message) {
        // One playlist that can't be read must not stop the others.
        delete items;
        m_importProblems.append(QVariantMap { { QStringLiteral("id"), info.value(QStringLiteral("id")) },
                                              { QStringLiteral("name"), info.value(QStringLiteral("name")) },
                                              { QStringLiteral("reason"), explain(status, message) } });
        importNext();
    };
    getAllPages(url, items, [this, items, info] {
        QVariantList tracks;
        for (const QJsonValue &v : std::as_const(*items)) {
            const QVariantMap t = trackFromItem(v.toObject());
            if (!t.isEmpty())
                tracks.append(t);
        }
        delete items;
        if (m_library)
            m_library->saveSpotifyPlaylist(info, tracks);
        ++m_imported;
        m_importedTracks += int(tracks.size());
        importNext();
    }, failed);
}

// ---- Cover art cache -----------------------------------------------------------------------------

QString SpotifyAccount::imageCacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/spotify-art");
}

static QString cacheFileFor(const QString &url)
{
    return SpotifyAccount::imageCacheDir() + QLatin1Char('/')
           + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex()) + QStringLiteral(".img");
}

QString SpotifyAccount::imageSource(const QString &url) const
{
    if (url.isEmpty() || !url.startsWith(QLatin1String("http")))
        return url;
    const QString file = cacheFileFor(url);
    return QFileInfo::exists(file) ? QUrl::fromLocalFile(file).toString() : url;
}

void SpotifyAccount::cacheImages(const QStringList &urls)
{
    for (const QString &u : urls)
        if (u.startsWith(QLatin1String("http")) && !m_imageQueue.contains(u) && !QFileInfo::exists(cacheFileFor(u)))
            m_imageQueue.append(u);
    QDir().mkpath(imageCacheDir());
    while (m_imageDownloads < 4 && !m_imageQueue.isEmpty())
        downloadNextImage();
}

void SpotifyAccount::downloadNextImage()
{
    const QString url = m_imageQueue.takeFirst();
    ++m_imageDownloads;
    QNetworkReply *reply = m_net->get(QNetworkRequest(QUrl(url)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, url] {
        reply->deleteLater();
        --m_imageDownloads;
        const QByteArray data = reply->readAll();
        if (reply->error() == QNetworkReply::NoError && !data.isEmpty()) {
            QFile f(cacheFileFor(url));
            if (f.open(QIODevice::WriteOnly))
                f.write(data);
        }
        if (!m_imageQueue.isEmpty())
            downloadNextImage();
        else if (m_imageDownloads == 0)
            emit imagesCached();
    });
}

// ---- Links for gaps ------------------------------------------------------------------------------

QUrl SpotifyAccount::spotifyTrackUrl(const QString &trackId)
{
    return QUrl(QStringLiteral("https://open.spotify.com/track/") + trackId);
}

QUrl SpotifyAccount::youTubeMusicSearchUrl(const QString &artist, const QString &title)
{
    QUrl url(QStringLiteral("https://music.youtube.com/search"));
    url.setQuery(QUrlQuery { { QStringLiteral("q"), artist + QStringLiteral(" ") + title } });
    return url;
}

QVariantList SpotifyAccount::storeSearchUrls(const QString &artist, const QString &title)
{
    const QString q = QString::fromLatin1(QUrl::toPercentEncoding(artist + QLatin1Char(' ') + title));
    return {
        QVariantMap { { QStringLiteral("name"), QStringLiteral("Bandcamp") }, { QStringLiteral("url"), QUrl(QStringLiteral("https://bandcamp.com/search?q=") + q) } },
        QVariantMap { { QStringLiteral("name"), QStringLiteral("Qobuz") }, { QStringLiteral("url"), QUrl(QStringLiteral("https://www.qobuz.com/search?q=") + q) } },
        QVariantMap { { QStringLiteral("name"), QStringLiteral("7digital") }, { QStringLiteral("url"), QUrl(QStringLiteral("https://us.7digital.com/search?q=") + q) } },
        QVariantMap { { QStringLiteral("name"), QStringLiteral("Amazon Music") }, { QStringLiteral("url"), QUrl(QStringLiteral("https://www.amazon.com/s?i=digital-music&k=") + q) } },
    };
}
