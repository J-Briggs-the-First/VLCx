#include "library/Thumbnailer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QMutexLocker>
#include <QPointer>
#include <QUrl>

#include "engine/LibVlc.h"

#include <array>
#include <cstring>

namespace {
constexpr int kThumbWidth = 320;
}

Thumbnailer::Thumbnailer(QObject *parent)
    : QObject(parent)
{
    // No sound card, no subtitles, no on-screen text: frames only.
    std::array args = { "--no-video-title-show", "--no-osd", "--no-stats", "--no-spu", "--no-sub-autodetect-file",
                        "--aout=dummy" };
    m_instance = libvlc_new(int(args.size()), args.data());
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(10000);
    connect(&m_timeout, &QTimer::timeout, this, [this] { finish({}); });
}

Thumbnailer::~Thumbnailer()
{
    m_queue.clear();
    cleanup();
    if (m_instance)
        libvlc_release(m_instance);
}

void Thumbnailer::requestFrame(const QString &path, qint64 atMs, const QString &outFile, int width, bool urgent)
{
    if (m_current && m_current->outFile == outFile)
        return;
    for (qsizetype i = 0; i < m_queue.size(); ++i) {
        if (m_queue.at(i).outFile == outFile) {
            if (!urgent)
                return;
            m_queue.removeAt(i);
            break;
        }
    }
    Job job { path, QStringLiteral("frame"), outFile, std::max<qint64>(0, atMs), width };
    if (urgent)
        m_queue.prepend(job);
    else
        m_queue.enqueue(job);
    if (!m_current)
        QMetaObject::invokeMethod(this, &Thumbnailer::startNext, Qt::QueuedConnection);
}

void Thumbnailer::request(const QString &path, const QString &kind, const QString &outFile)
{
    if ((m_current && m_current->path == path))
        return;
    for (const Job &j : std::as_const(m_queue))
        if (j.path == path)
            return;
    m_queue.enqueue({ path, kind, outFile });
    if (!m_current)
        QMetaObject::invokeMethod(this, &Thumbnailer::startNext, Qt::QueuedConnection);
}

void Thumbnailer::startNext()
{
    if (m_current || m_queue.isEmpty())
        return;
    if (!m_instance) {
        const Job job = m_queue.dequeue();
        emit finished(job.path, {}, {});
        return;
    }
    m_current = m_queue.dequeue();
    ++m_generation;
    m_meta.clear();
    m_captured = false;

    m_media = libvlc_media_new_path(m_instance, QFile::encodeName(m_current->path).constData());
    if (!m_media) {
        finish({});
        return;
    }
    libvlc_event_attach(libvlc_media_event_manager(m_media), libvlc_MediaParsedChanged, &Thumbnailer::onMediaEvent, this);
    m_timeout.start();
    const auto flags = libvlc_media_parse_flag_t(libvlc_media_parse_local | libvlc_media_fetch_local);
    if (libvlc_media_parse_with_options(m_media, flags, 5000) != 0)
        finish({});
}

void Thumbnailer::onMediaEvent(const libvlc_event_t *event, void *opaque)
{
    if (event->type != libvlc_MediaParsedChanged)
        return;
    auto *self = static_cast<Thumbnailer *>(opaque);
    const quint64 generation = self->m_generation;
    const QPointer<Thumbnailer> guard(self);
    QMetaObject::invokeMethod(self, [guard, generation] {
        if (guard && guard->m_generation == generation && guard->m_current)
            guard->onParsed();
    }, Qt::QueuedConnection);
}

void Thumbnailer::onParsed()
{
    const libvlc_time_t duration = libvlc_media_get_duration(m_media);
    if (duration > 0)
        m_meta.insert(QStringLiteral("durationMs"), qint64(duration));

    auto meta = [this](libvlc_meta_t key) {
        char *v = libvlc_media_get_meta(m_media, key);
        const QString s = v ? QString::fromUtf8(v) : QString();
        libvlc_free(v);
        return s;
    };

    if (m_current->kind == QLatin1String("audio")) {
        const QString title = meta(libvlc_meta_Title);
        if (!title.isEmpty() && title != QFileInfo(m_current->path).fileName())
            m_meta.insert(QStringLiteral("title"), title);
        for (auto [key, name] : { std::pair { libvlc_meta_Artist, "artist" }, std::pair { libvlc_meta_Album, "album" },
                                  std::pair { libvlc_meta_AlbumArtist, "albumArtist" }, std::pair { libvlc_meta_Genre, "genre" },
                                  std::pair { libvlc_meta_TrackNumber, "track" }, std::pair { libvlc_meta_Date, "year" } }) {
            const QString v = meta(key);
            if (!v.isEmpty())
                m_meta.insert(QLatin1String(name), v);
        }
        const QUrl art(meta(libvlc_meta_ArtworkURL));
        finish(art.isLocalFile() && QFileInfo::exists(art.toLocalFile()) ? art.toLocalFile() : QString());
        return;
    }

    // The real picture shape: the format callback only sees the decoder's padded buffer size.
    m_aspect = 0;
    libvlc_media_track_t **tracks = nullptr;
    const unsigned count = libvlc_media_tracks_get(m_media, &tracks);
    for (unsigned i = 0; i < count; ++i) {
        const libvlc_media_track_t *t = tracks[i];
        if (t->i_type == libvlc_track_video && t->video && t->video->i_width && t->video->i_height) {
            const double sar = (t->video->i_sar_num && t->video->i_sar_den) ? double(t->video->i_sar_num) / t->video->i_sar_den : 1.0;
            m_aspect = double(t->video->i_width) * sar / t->video->i_height;
            break;
        }
    }
    if (tracks)
        libvlc_media_tracks_release(tracks, count);

    // Video: start a quarter of the way in (opening credits are often black), at most 10 minutes.
    // Frames: exactly where asked, kept inside the item.
    double startSec = duration > 0 ? std::min(duration / 4000.0, 600.0) : 5.0;
    if (m_current->atMs >= 0)
        startSec = (duration > 0 ? std::min(m_current->atMs, qint64(duration) - 500) : m_current->atMs) / 1000.0;
    startSec = std::max(0.0, startSec);
    const QByteArray start = QStringLiteral(":start-time=%1").arg(startSec, 0, 'f', 2).toUtf8();
    libvlc_media_add_option(m_media, start.constData());
    libvlc_media_add_option(m_media, ":no-audio");
    m_player = libvlc_media_player_new_from_media(m_media);
    if (!m_player) {
        finish({});
        return;
    }
    libvlc_video_set_callbacks(m_player, &Thumbnailer::lockCallback, nullptr, &Thumbnailer::displayCallback, this);
    libvlc_video_set_format_callbacks(m_player, &Thumbnailer::formatCallback, nullptr);
    libvlc_media_player_play(m_player);
}

unsigned Thumbnailer::formatCallback(void **opaque, char *chroma, unsigned *width, unsigned *height,
                                     unsigned *pitches, unsigned *lines)
{
    auto *self = static_cast<Thumbnailer *>(*opaque);
    std::memcpy(chroma, "RV32", 4);
    // Ask VLC to scale to the thumbnail size, keeping the aspect ratio.
    const unsigned w = self->m_current && self->m_current->width > 0 ? unsigned(self->m_current->width) : kThumbWidth;
    const double aspect = self->m_aspect > 0 ? self->m_aspect : (*height ? double(*width) / *height : 16.0 / 9.0);
    unsigned h = unsigned(w / aspect + 0.5);
    h = std::max(2u, h & ~1u);
    *width = w;
    *height = h;
    pitches[0] = w * 4;
    lines[0] = h;
    QMutexLocker lock(&self->m_mutex);
    self->m_buffer = QImage(int(w), int(h), QImage::Format_RGB32);
    return 1;
}

void *Thumbnailer::lockCallback(void *opaque, void **planes)
{
    auto *self = static_cast<Thumbnailer *>(opaque);
    planes[0] = self->m_buffer.bits();
    return nullptr;
}

void Thumbnailer::displayCallback(void *opaque, void *)
{
    auto *self = static_cast<Thumbnailer *>(opaque);
    QImage frame;
    {
        QMutexLocker lock(&self->m_mutex);
        if (self->m_captured)
            return;
        self->m_captured = true;
        frame = self->m_buffer.copy();
    }
    const quint64 generation = self->m_generation;
    const QPointer<Thumbnailer> guard(self);
    QMetaObject::invokeMethod(self, [guard, generation, frame] {
        if (guard && guard->m_generation == generation && guard->m_current)
            guard->onFrame(frame);
    }, Qt::QueuedConnection);
}

void Thumbnailer::onFrame(const QImage &frame)
{
    const QString out = m_current->outFile;
    QDir().mkpath(QFileInfo(out).absolutePath());
    finish(frame.convertToFormat(QImage::Format_RGB888).save(out, "JPG", 82) ? out : QString());
}

void Thumbnailer::finish(const QString &image)
{
    if (!m_current)
        return;
    m_timeout.stop();
    const Job job = *m_current;
    const QVariantMap meta = m_meta;
    cleanup();
    m_current.reset();
    ++m_generation;
    emit finished(job.path, image, meta);
    QMetaObject::invokeMethod(this, &Thumbnailer::startNext, Qt::QueuedConnection);
}

void Thumbnailer::cleanup()
{
    if (m_player) {
        libvlc_media_player_stop(m_player); // synchronous: no callback runs after this
        libvlc_media_player_release(m_player);
        m_player = nullptr;
    }
    if (m_media) {
        libvlc_event_detach(libvlc_media_event_manager(m_media), libvlc_MediaParsedChanged, &Thumbnailer::onMediaEvent, this);
        libvlc_media_parse_stop(m_media);
        libvlc_media_release(m_media);
        m_media = nullptr;
    }
}
