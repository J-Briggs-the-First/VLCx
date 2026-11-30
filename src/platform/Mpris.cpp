#include "platform/Mpris.h"

#include <QCoreApplication>
#if VLCX_HAVE_DBUS
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusArgument>
#endif

#include <algorithm>

namespace {
const QString kRoot = QStringLiteral("org.mpris.MediaPlayer2");
const QString kPlayer = QStringLiteral("org.mpris.MediaPlayer2.Player");
}

Mpris::Mpris(QObject *parent)
    : QObject(parent)
{
#if VLCX_HAVE_DBUS
    new MprisRootAdaptor(this);
    new MprisPlayerAdaptor(this);
    new VlcxAdaptor(this);
#endif
}

Mpris::~Mpris()
{
    unregisterService();
}

void Mpris::componentComplete()
{
    m_complete = true;
    if (m_enabled)
        registerService();
    watchOtherPlayers(m_exclusive);
}

void Mpris::setExclusive(bool on)
{
    if (on == m_exclusive)
        return;
    m_exclusive = on;
    if (m_complete)
        watchOtherPlayers(on);
    emit exclusiveChanged();
}

int Mpris::pauseOtherPlayers()
{
#if !VLCX_HAVE_DBUS
    return 0;   // no desktop bus on this system (Windows, Android)
#else
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface())
        return 0;
    const QString self = bus.baseService();
    int asked = 0;
    const QStringList names = bus.interface()->registeredServiceNames().value();
    for (const QString &name : names) {
        if (!name.startsWith(kRoot + QLatin1Char('.')) || bus.interface()->serviceOwner(name).value() == self)
            continue;
        bus.asyncCall(QDBusMessage::createMethodCall(name, QString::fromLatin1(kPath), kPlayer, QStringLiteral("Pause")));
        ++asked;
    }
    return asked;
#endif
}

// Another player's PropertiesChanged: if it started playing while VLCx plays, VLCx pauses.
void Mpris::watchOtherPlayers(bool on)
{
#if !VLCX_HAVE_DBUS
    Q_UNUSED(on)
#else
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (on == m_watching || !bus.isConnected())
        return;
    const QString props = QStringLiteral("org.freedesktop.DBus.Properties");
    if (on)
        m_watching = bus.connect(QString(), QString::fromLatin1(kPath), props, QStringLiteral("PropertiesChanged"), this,
                                 SLOT(otherPlayerChanged(QDBusMessage)));
    else
        m_watching = !bus.disconnect(QString(), QString::fromLatin1(kPath), props, QStringLiteral("PropertiesChanged"), this,
                                     SLOT(otherPlayerChanged(QDBusMessage)));
#endif
}

#if VLCX_HAVE_DBUS
void Mpris::otherPlayerChanged(const QDBusMessage &message)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!m_exclusive || !m_player || !m_player->playing() || message.service() == bus.baseService())
        return;
    const QList<QVariant> args = message.arguments();
    if (args.size() < 2 || args.at(0).toString() != kPlayer)
        return;
    const QVariantMap changed = qdbus_cast<QVariantMap>(args.at(1));
    if (changed.value(QStringLiteral("PlaybackStatus")).toString() != QLatin1String("Playing"))
        return;
    // Which player: the well-known MPRIS name its owner holds, for the message ("Spotify").
    QString name = message.service();
    const QStringList names = bus.interface() ? bus.interface()->registeredServiceNames().value() : QStringList();
    for (const QString &n : names) {
        if (n.startsWith(kRoot + QLatin1Char('.')) && bus.interface()->serviceOwner(n).value() == message.service()) {
            name = n.mid(kRoot.size() + 1).section(QLatin1Char('.'), 0, 0);
            break;
        }
    }
    m_player->pause();
    emit pausedForOtherPlayer(name);
}
#endif

void Mpris::setPlayer(VlcPlayer *p)
{
    if (m_player == p)
        return;
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = p;
    connectPlayer();
    emit playerChanged();
}

void Mpris::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (m_complete) {
        if (on)
            registerService();
        else
            unregisterService();
    }
    emit enabledChanged();
}

void Mpris::setArtUrl(const QString &url)
{
    if (url == m_artUrl)
        return;
    m_artUrl = url;
    emit artUrlChanged();
    announce(kPlayer, { { QStringLiteral("Metadata"), metadata() } });
}

void Mpris::setFullscreen(bool on)
{
    if (on == m_fullscreen)
        return;
    m_fullscreen = on;
    emit fullscreenChanged();
    announce(kRoot, { { QStringLiteral("Fullscreen"), on } });
}

void Mpris::registerService()
{
#if VLCX_HAVE_DBUS
    if (!m_service.isEmpty())
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    if (!bus.registerObject(QString::fromLatin1(kPath), this, QDBusConnection::ExportAdaptors))
        return;
    // A second VLCx gets its own name, as the MPRIS spec suggests.
    QString name = QString::fromLatin1(kService);
    if (!bus.registerService(name)) {
        name += QStringLiteral(".instance") + QString::number(QCoreApplication::applicationPid());
        if (!bus.registerService(name)) {
            bus.unregisterObject(QString::fromLatin1(kPath));
            return;
        }
    }
    m_service = name;
    emit registeredChanged();
#endif
}

void Mpris::unregisterService()
{
#if VLCX_HAVE_DBUS
    if (m_service.isEmpty())
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterService(m_service);
    bus.unregisterObject(QString::fromLatin1(kPath));
    m_service.clear();
    emit registeredChanged();
#endif
}

void Mpris::announce(const QString &interface, const QVariantMap &changed)
{
#if !VLCX_HAVE_DBUS
    Q_UNUSED(interface)
    Q_UNUSED(changed)
#else
    if (m_service.isEmpty() || changed.isEmpty())
        return;
    QDBusMessage signal = QDBusMessage::createSignal(QString::fromLatin1(kPath), QStringLiteral("org.freedesktop.DBus.Properties"),
                                                     QStringLiteral("PropertiesChanged"));
    signal << interface << changed << QStringList();
    QDBusConnection::sessionBus().send(signal);
#endif
}

void Mpris::connectPlayer()
{
    if (!m_player)
        return;
    VlcPlayer *p = m_player;
    connect(p, &VlcPlayer::playingChanged, this, [this] {
        announce(kPlayer, { { QStringLiteral("PlaybackStatus"), playbackStatus() } });
        if (m_exclusive && m_player->playing())
            pauseOtherPlayers();
    });
    auto metaChanged = [this] {
        const QVariantMap meta = metadata();
        if (meta == m_lastMeta)
            return;
        m_lastMeta = meta;
        announce(kPlayer, { { QStringLiteral("Metadata"), meta }, { QStringLiteral("PlaybackStatus"), playbackStatus() },
                            { QStringLiteral("CanPlay"), m_player && m_player->hasMedia() },
                            { QStringLiteral("CanSeek"), m_player && m_player->length() > 0 } });
    };
    connect(p, &VlcPlayer::mediaChanged, this, metaChanged);
    connect(p, &VlcPlayer::metadataChanged, this, metaChanged);
    connect(p, &VlcPlayer::lengthChanged, this, metaChanged);
    connect(p, &VlcPlayer::volumeChanged, this, [this] {
        announce(kPlayer, { { QStringLiteral("Volume"), m_player->volume() / 100.0 } });
    });
    connect(p, &VlcPlayer::rateChanged, this, [this] { announce(kPlayer, { { QStringLiteral("Rate"), m_player->rate() } }); });
    connect(p, &VlcPlayer::playlistModeChanged, this, [this] {
        announce(kPlayer, { { QStringLiteral("LoopStatus"), loopStatus() }, { QStringLiteral("Shuffle"), m_player->shuffle() } });
    });
    connect(p, &VlcPlayer::navigationChanged, this, [this] {
        announce(kPlayer, { { QStringLiteral("CanGoNext"), m_player->canNext() }, { QStringLiteral("CanGoPrevious"), m_player->canPrevious() } });
    });
}

QString Mpris::playbackStatus() const
{
    if (!m_player || !m_player->hasMedia() || m_player->stopped())
        return QStringLiteral("Stopped");
    return m_player->playing() ? QStringLiteral("Playing") : QStringLiteral("Paused");
}

QString Mpris::loopStatus() const
{
    const QString mode = m_player ? m_player->loopMode() : QString();
    return mode == QLatin1String("one") ? QStringLiteral("Track")
         : (mode == QLatin1String("all") || mode == QLatin1String("album")) ? QStringLiteral("Playlist") : QStringLiteral("None");
}

void Mpris::setLoopStatus(const QString &s)
{
    if (m_player)
        m_player->setLoopMode(s == QLatin1String("Track") ? QStringLiteral("one") : s == QLatin1String("Playlist") ? QStringLiteral("all")
                                                                                                                   : QStringLiteral("off"));
}

// A D-Bus object path where there is a bus; plain text elsewhere (nothing reads it there).
static QVariant trackId(const QString &path)
{
#if VLCX_HAVE_DBUS
    return QVariant::fromValue(QDBusObjectPath(path));
#else
    return path;
#endif
}

QVariantMap Mpris::metadata() const
{
    QVariantMap out;
    if (!m_player || !m_player->hasMedia()) {
        out.insert(QStringLiteral("mpris:trackid"), trackId(QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack")));
        return out;
    }
    const QVariantMap meta = m_player->metadata();
    out.insert(QStringLiteral("mpris:trackid"), trackId(QStringLiteral("/org/vlcx/track/%1").arg(m_player->queueIndex())));
    if (m_player->length() > 0)
        out.insert(QStringLiteral("mpris:length"), qlonglong(m_player->length()) * 1000);   // µs
    out.insert(QStringLiteral("xesam:title"), meta.value(QStringLiteral("title"), m_player->title()).toString());
    if (meta.contains(QStringLiteral("artist")))
        out.insert(QStringLiteral("xesam:artist"), QStringList { meta.value(QStringLiteral("artist")).toString() });
    if (meta.contains(QStringLiteral("album")))
        out.insert(QStringLiteral("xesam:album"), meta.value(QStringLiteral("album")).toString());
    if (meta.contains(QStringLiteral("genre")))
        out.insert(QStringLiteral("xesam:genre"), QStringList { meta.value(QStringLiteral("genre")).toString() });
    out.insert(QStringLiteral("xesam:url"), m_player->currentUrl().toString());
    const QString art = meta.value(QStringLiteral("artworkUrl")).toUrl().toString();
    if (!art.isEmpty())
        out.insert(QStringLiteral("mpris:artUrl"), art);
    else if (!m_artUrl.isEmpty())
        out.insert(QStringLiteral("mpris:artUrl"), m_artUrl);
    return out;
}

QVariantMap Mpris::info() const
{
    QVariantMap out;
    if (!m_player)
        return out;
    const QVariantMap meta = m_player->metadata();
    out.insert(QStringLiteral("title"), meta.value(QStringLiteral("title"), m_player->title()).toString());
    for (const char *k : { "artist", "album", "genre", "year" })
        if (meta.contains(QLatin1String(k)))
            out.insert(QLatin1String(k), meta.value(QLatin1String(k)).toString());
    out.insert(QStringLiteral("url"), m_player->currentUrl().toString());
    out.insert(QStringLiteral("kind"), m_player->hasMedia() ? VlcPlayer::mediaKind(m_player->currentUrl().fileName()) : QString());
    out.insert(QStringLiteral("status"), playbackStatus());
    out.insert(QStringLiteral("time_ms"), qlonglong(m_player->time()));
    out.insert(QStringLiteral("length_ms"), qlonglong(m_player->length()));
    out.insert(QStringLiteral("volume"), m_player->volume());
    out.insert(QStringLiteral("muted"), m_player->muted());
    out.insert(QStringLiteral("queue_index"), m_player->queueIndex());
    out.insert(QStringLiteral("queue_count"), m_player->queueCount());
    out.insert(QStringLiteral("repeat"), m_player->loopMode());
    out.insert(QStringLiteral("shuffle"), m_player->shuffle());
    return out;
}

#if VLCX_HAVE_DBUS
// ---- org.mpris.MediaPlayer2 ---------------------------------------------------------------------

MprisRootAdaptor::MprisRootAdaptor(Mpris *mpris) : QDBusAbstractAdaptor(mpris), m(mpris) {}
bool MprisRootAdaptor::fullscreen() const { return m->fullscreen(); }
void MprisRootAdaptor::setFullscreen(bool on) { emit m->fullscreenRequested(on); }
void MprisRootAdaptor::Raise() { emit m->raiseRequested(); }
void MprisRootAdaptor::Quit() { emit m->quitRequested(); }
QStringList MprisRootAdaptor::supportedUriSchemes() const
{
    return { QStringLiteral("file"), QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("rtsp"), QStringLiteral("rtmp"),
             QStringLiteral("mms"), QStringLiteral("smb"), QStringLiteral("sftp"), QStringLiteral("nfs"), QStringLiteral("ftp") };
}
QStringList MprisRootAdaptor::supportedMimeTypes() const
{
    return { QStringLiteral("video/mp4"), QStringLiteral("video/x-matroska"), QStringLiteral("video/webm"), QStringLiteral("video/quicktime"),
             QStringLiteral("video/x-msvideo"), QStringLiteral("audio/mpeg"), QStringLiteral("audio/flac"), QStringLiteral("audio/ogg"),
             QStringLiteral("audio/mp4"), QStringLiteral("audio/x-wav"), QStringLiteral("application/x-mpegurl") };
}

// ---- org.mpris.MediaPlayer2.Player --------------------------------------------------------------

MprisPlayerAdaptor::MprisPlayerAdaptor(Mpris *mpris) : QDBusAbstractAdaptor(mpris), m(mpris) {}
double MprisPlayerAdaptor::rate() const { return m->player() ? m->player()->rate() : 1.0; }
void MprisPlayerAdaptor::setRate(double r) { if (m->player() && r > 0) m->player()->setRate(std::clamp(r, 0.25, 4.0)); }
bool MprisPlayerAdaptor::shuffle() const { return m->player() && m->player()->shuffle(); }
void MprisPlayerAdaptor::setShuffle(bool on) { if (m->player()) m->player()->setShuffle(on); }
double MprisPlayerAdaptor::volume() const { return m->player() ? m->player()->volume() / 100.0 : 0; }
void MprisPlayerAdaptor::setVolume(double v) { if (m->player()) m->player()->setVolume(int(std::lround(std::clamp(v, 0.0, 1.25) * 100))); }
qlonglong MprisPlayerAdaptor::position() const { return m->player() ? qlonglong(m->player()->time()) * 1000 : 0; }
bool MprisPlayerAdaptor::canGoNext() const { return m->player() && m->player()->canNext(); }
bool MprisPlayerAdaptor::canGoPrevious() const { return m->player() && m->player()->hasMedia(); }
bool MprisPlayerAdaptor::canPlay() const { return m->player() && m->player()->hasMedia(); }
bool MprisPlayerAdaptor::canSeek() const { return m->player() && m->player()->length() > 0; }
void MprisPlayerAdaptor::Next() { if (m->player()) m->player()->next(); }
void MprisPlayerAdaptor::Previous() { if (m->player()) m->player()->previous(); }
void MprisPlayerAdaptor::Pause() { if (m->player()) m->player()->pause(); }
void MprisPlayerAdaptor::PlayPause() { if (m->player()) m->player()->togglePause(); }
void MprisPlayerAdaptor::Stop() { if (m->player()) m->player()->stop(); }
void MprisPlayerAdaptor::Play() { if (m->player()) m->player()->play(); }
void MprisPlayerAdaptor::Seek(qlonglong offsetUs)
{
    if (!m->player())
        return;
    m->player()->jump(offsetUs / 1000);
    emit Seeked(qlonglong(m->player()->time()) * 1000);
}
void MprisPlayerAdaptor::SetPosition(const QDBusObjectPath &trackId, qlonglong positionUs)
{
    VlcPlayer *p = m->player();
    // Ignored unless it names the current track, as the spec requires.
    if (!p || trackId.path() != QStringLiteral("/org/vlcx/track/%1").arg(p->queueIndex()) || positionUs < 0 || p->length() <= 0
        || positionUs / 1000 > p->length())
        return;
    p->jump(positionUs / 1000 - p->time());
    emit Seeked(qlonglong(p->time()) * 1000);
}
void MprisPlayerAdaptor::OpenUri(const QString &uri)
{
    if (m->player())
        m->player()->openUrls({ QUrl::fromUserInput(uri, QString(), QUrl::AssumeLocalFile) });
}

// ---- org.vlcx.VLCx ------------------------------------------------------------------------------

VlcxAdaptor::VlcxAdaptor(Mpris *mpris) : QDBusAbstractAdaptor(mpris), m(mpris) {}
void VlcxAdaptor::VolumeUp() { emit m->commandRequested(QStringLiteral("volume-up")); }
void VlcxAdaptor::VolumeDown() { emit m->commandRequested(QStringLiteral("volume-down")); }
void VlcxAdaptor::ToggleMute() { emit m->commandRequested(QStringLiteral("mute")); }
void VlcxAdaptor::Jump(int seconds) { if (m->player()) m->player()->jump(qint64(seconds) * 1000); }
void VlcxAdaptor::Bookmark() { emit m->commandRequested(QStringLiteral("bookmark")); }
void VlcxAdaptor::ToggleFullscreen() { emit m->fullscreenRequested(!m->fullscreen()); }
void VlcxAdaptor::Screenshot() { emit m->commandRequested(QStringLiteral("screenshot")); }
QVariantMap VlcxAdaptor::Info() const { return m->info(); }
#endif // VLCX_HAVE_DBUS
