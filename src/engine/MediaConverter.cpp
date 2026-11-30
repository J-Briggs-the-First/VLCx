#include "engine/MediaConverter.h"

#include <QMetaObject>
#include <QPointer>
#include <QVariantMap>

#include "engine/LibVlc.h"

#include <array>

namespace {

struct Profile {
    const char *id;
    const char *name;
    const char *extension;
    bool audioOnly;
    const char *transcode; // the #transcode{...} options
    const char *mux;
};

// Mirrors VLC's own default conversion profiles, limited to encoders Ubuntu's libVLC ships.
constexpr std::array kProfiles = {
    Profile { "mp4-h264", "Video — H.264 + AAC (MP4)", "mp4", false,
              "vcodec=h264,venc=x264{preset=veryfast},acodec=mp4a,ab=160,channels=2,samplerate=48000,scodec=none", "mp4" },
    Profile { "mkv-h265", "Video — H.265 + AAC (MKV)", "mkv", false,
              "vcodec=hevc,acodec=mp4a,ab=160,channels=2,samplerate=48000,scodec=none", "mkv" },
    Profile { "mp3", "Audio — MP3", "mp3", true,
              "vcodec=none,acodec=mp3,ab=192,channels=2,samplerate=44100,scodec=none", "raw" },
    Profile { "flac", "Audio — FLAC", "flac", true,
              "vcodec=none,acodec=flac,scodec=none", "raw" },
    Profile { "ogg-vorbis", "Audio — Vorbis (OGG)", "ogg", true,
              "vcodec=none,acodec=vorb,ab=192,channels=2,samplerate=44100,scodec=none", "ogg" },
};

const Profile *findProfile(const QString &id)
{
    for (const Profile &p : kProfiles)
        if (id == QLatin1String(p.id))
            return &p;
    return nullptr;
}

constexpr std::array kEvents = {
    libvlc_MediaPlayerPlaying,
    libvlc_MediaPlayerPositionChanged,
    libvlc_MediaPlayerEndReached,
    libvlc_MediaPlayerEncounteredError,
};

} // namespace

MediaConverter::MediaConverter(QObject *parent)
    : QObject(parent)
{
    // Stream output needs no window or sound card: nothing is displayed or played here.
    std::array args = { "--no-video-title-show", "--no-osd", "--no-stats" };
    m_instance = libvlc_new(int(args.size()), args.data());
}

MediaConverter::~MediaConverter()
{
    releasePlayer();
    if (m_instance)
        libvlc_release(m_instance);
}

QVariantList MediaConverter::profiles() const
{
    QVariantList out;
    for (const Profile &p : kProfiles)
        out.append(QVariantMap { { QStringLiteral("id"), QString::fromLatin1(p.id) },
                                 { QStringLiteral("name"), QString::fromUtf8(p.name) },
                                 { QStringLiteral("extension"), QString::fromLatin1(p.extension) },
                                 { QStringLiteral("audioOnly"), p.audioOnly } });
    return out;
}

QString MediaConverter::extensionFor(const QString &profileId) const
{
    const Profile *p = findProfile(profileId);
    return p ? QString::fromLatin1(p->extension) : QString();
}

QString MediaConverter::convertChain(const QString &profileId, const QString &destinationPath)
{
    const Profile *p = findProfile(profileId);
    // The sout parser has no escape for double quotes inside a quoted value.
    if (!p || destinationPath.isEmpty() || destinationPath.contains(QLatin1Char('"')))
        return {};
    return QStringLiteral("#transcode{%1}:std{access=file,mux=%2,dst=\"%3\"}")
        .arg(QLatin1String(p->transcode), QLatin1String(p->mux), destinationPath);
}

QString MediaConverter::streamChain(int port, bool transcode)
{
    if (port < 1024 || port > 65535)
        return {};
    const QString http = QStringLiteral("http{mux=ts,dst=:%1/stream}").arg(port);
    if (!transcode)
        return QStringLiteral("#") + http;
    return QStringLiteral("#transcode{vcodec=h264,venc=x264{preset=veryfast,tune=zerolatency},vb=2500,"
                          "acodec=mp4a,ab=160,channels=2,samplerate=48000,scodec=none}:")
        + http;
}

bool MediaConverter::startConvert(const QUrl &source, const QString &profileId, const QUrl &destination)
{
    const QString path = destination.isLocalFile() ? destination.toLocalFile() : destination.toString();
    const QString chain = convertChain(profileId, path);
    if (chain.isEmpty()) {
        m_error = tr("Choose a profile and a file name without double quotes.");
        emit stateChanged();
        return false;
    }
    if (source.isLocalFile() && destination.isLocalFile() && source.toLocalFile() == path) {
        m_error = tr("The destination must be a different file from the source.");
        emit stateChanged();
        return false;
    }
    return start(source, chain, findProfile(profileId)->audioOnly, QStringLiteral("convert"), path);
}

bool MediaConverter::startStream(const QUrl &source, int port, bool transcode, const QString &host)
{
    const QString chain = streamChain(port, transcode);
    if (chain.isEmpty()) {
        m_error = tr("Use a port between 1024 and 65535.");
        emit stateChanged();
        return false;
    }
    const QString url = QStringLiteral("http://%1:%2/stream").arg(host.isEmpty() ? QStringLiteral("localhost") : host).arg(port);
    return start(source, chain, false, QStringLiteral("stream"), url);
}

bool MediaConverter::start(const QUrl &source, const QString &chain, bool audioOnly, const QString &mode,
                           const QString &output)
{
    stop();
    m_error.clear();
    if (!m_instance || !source.isValid()) {
        m_error = m_instance ? tr("Choose something to convert or stream.") : tr("The VLC engine could not start.");
        emit stateChanged();
        return false;
    }

    libvlc_media_t *media = libvlc_media_new_location(m_instance, source.toEncoded().constData());
    if (!media) {
        m_error = tr("Could not open the source.");
        emit stateChanged();
        return false;
    }
    const QByteArray soutOption = (QStringLiteral(":sout=") + chain).toUtf8();
    libvlc_media_add_option(media, soutOption.constData());
    libvlc_media_add_option(media, ":sout-keep");
    libvlc_media_add_option(media, ":no-sout-all");   // first audio + first video only
    if (audioOnly)
        libvlc_media_add_option(media, ":no-sout-video");

    m_player = libvlc_media_player_new_from_media(media);
    libvlc_media_release(media);
    if (!m_player) {
        m_error = tr("Could not start the conversion.");
        emit stateChanged();
        return false;
    }
    libvlc_event_manager_t *em = libvlc_media_player_event_manager(m_player);
    for (auto type : kEvents)
        libvlc_event_attach(em, type, &MediaConverter::handleEvent, this);

    m_mode = mode;
    m_output = output;
    m_progress = 0;
    m_running = true;
    emit progressChanged();
    emit stateChanged();

    if (libvlc_media_player_play(m_player) != 0) {
        finish(false, tr("Could not start the conversion."));
        return false;
    }
    return true;
}

void MediaConverter::handleEvent(const libvlc_event_t *event, void *opaque)
{
    auto *self = static_cast<MediaConverter *>(opaque);
    const QPointer<MediaConverter> guard(self);
    auto post = [self, guard](auto fn) {
        QMetaObject::invokeMethod(self, [guard, fn] { if (guard) fn(guard.data()); }, Qt::QueuedConnection);
    };

    switch (event->type) {
    case libvlc_MediaPlayerPositionChanged: {
        const double pos = event->u.media_player_position_changed.new_position;
        post([pos](MediaConverter *c) {
            if (c->m_running && pos > c->m_progress) {
                c->m_progress = pos;
                emit c->progressChanged();
            }
        });
        break;
    }
    case libvlc_MediaPlayerEndReached:
        post([](MediaConverter *c) { c->finish(true, {}); });
        break;
    case libvlc_MediaPlayerEncounteredError:
        post([](MediaConverter *c) { c->finish(false, tr("The conversion failed. The source may be unreadable, or the format unsupported.")); });
        break;
    default:
        break;
    }
}

void MediaConverter::finish(bool ok, const QString &error)
{
    if (!m_running)
        return;
    releasePlayer();
    m_running = false;
    m_error = error;
    if (ok) {
        m_progress = 1.0;
        emit progressChanged();
    }
    emit stateChanged();
    emit finished(ok);
}

void MediaConverter::stop()
{
    if (!m_running) {
        releasePlayer();
        return;
    }
    releasePlayer();
    m_running = false;
    emit stateChanged();
    emit finished(false);
}

void MediaConverter::releasePlayer()
{
    if (!m_player)
        return;
    libvlc_event_manager_t *em = libvlc_media_player_event_manager(m_player);
    for (auto type : kEvents)
        libvlc_event_detach(em, type, &MediaConverter::handleEvent, this);
    libvlc_media_player_stop(m_player); // synchronous: the output file is closed after this
    libvlc_media_player_release(m_player);
    m_player = nullptr;
}
