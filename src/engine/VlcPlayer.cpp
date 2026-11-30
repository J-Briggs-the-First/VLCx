#include "engine/VlcPlayer.h"

#include "util/TimeFormat.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QSet>
#include <QDateTime>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>

#include <cstdarg>
#include <cstdio>
#include <QSettings>
#include <QMetaObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

#include "engine/LibVlc.h"
#include "platform/AndroidSupport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Engine log file (Settings → General → Diagnostics). libVLC writes to it from its own threads.
struct LogSink {
    QMutex mutex;
    QFile file;
    int minLevel = LIBVLC_ERROR;
};

namespace {

// libVLC options. Video is rendered by VideoSurface, so VLC's own on-video title/OSD are disabled:
// VLCx draws its own OSD (guardrails/04-interaction-and-controls.md).
constexpr std::array kInstanceArgs = {
    "--no-video-title-show",
    "--no-osd",
    "--no-stats",
};

constexpr std::array kEvents = {
    libvlc_MediaPlayerPlaying,
    libvlc_MediaPlayerPaused,
    libvlc_MediaPlayerStopped,
    libvlc_MediaPlayerEndReached,
    libvlc_MediaPlayerEncounteredError,
    libvlc_MediaPlayerTimeChanged,
    libvlc_MediaPlayerLengthChanged,
    libvlc_MediaPlayerMuted,
    libvlc_MediaPlayerUnmuted,
    libvlc_MediaPlayerAudioVolume,
    libvlc_MediaPlayerESAdded,
    libvlc_MediaPlayerESDeleted,
    libvlc_MediaPlayerESSelected,
    libvlc_MediaPlayerAudioDevice,
};

// Converts and releases a libVLC track description list. VLC's "Disable" entry (id -1) becomes "Off".
QVariantList takeTrackList(libvlc_track_description_t *list)
{
    QVariantList out;
    for (const libvlc_track_description_t *t = list; t; t = t->p_next) {
        const QString name = t->i_id < 0 ? VlcPlayer::tr("Off")
            : (t->psz_name ? QString::fromUtf8(t->psz_name) : VlcPlayer::tr("Track %1").arg(t->i_id));
        out.append(QVariantMap { { QStringLiteral("id"), t->i_id }, { QStringLiteral("name"), name } });
    }
    if (list)
        libvlc_track_description_list_release(list);
    return out;
}

// Returns the id after `current` in `tracks`, wrapping around; optionally skips "Off" (-1).
int nextTrackId(const QVariantList &tracks, int current, bool includeOff)
{
    QList<int> ids;
    for (const QVariant &t : tracks) {
        const int id = t.toMap().value(QStringLiteral("id")).toInt();
        if (id >= 0 || includeOff)
            ids.append(id);
    }
    if (ids.isEmpty())
        return current;
    const qsizetype at = ids.indexOf(current);
    return ids.at(at < 0 ? 0 : (at + 1) % ids.size());
}

} // namespace

VlcPlayer::VlcPlayer(QObject *parent)
    : QObject(parent)
{
    m_eqBands = QVector<double>(int(libvlc_audio_equalizer_get_band_count()), 0.0);
    m_sleepTimer.setSingleShot(true);
    m_sleepTimer.setTimerType(Qt::PreciseTimer); // a coarse timer may report more time left than was set
    connect(&m_sleepTimer, &QTimer::timeout, this, [this] {
        m_sleepTick.stop();
        pause();
        emit sleepTimerChanged();
        emit sleepTimerFired();
    });
    m_sleepTick.setInterval(1000);
    connect(&m_sleepTick, &QTimer::timeout, this, &VlcPlayer::sleepTimerChanged);

    createEngine();
    m_recent = QSettings().value(QStringLiteral("recent/media")).toStringList();
}

VlcPlayer::~VlcPlayer()
{
    destroyEngine();
}

bool VlcPlayer::createEngine()
{
    // Base options, then the subtitle style, then extra options for debugging
    // (e.g. VLCX_VLC_ARGS="--verbose=2 --aout=dummy").
    QList<QByteArray> extraArgs;
    for (const QString &arg : styleArguments(m_subStyle))
        extraArgs.append(arg.toUtf8());
    for (const QString &arg : std::as_const(m_engineOptions))
        extraArgs.append(arg.toUtf8());
    for (const QString &arg : qEnvironmentVariable("VLCX_VLC_ARGS").split(QLatin1Char(' '), Qt::SkipEmptyParts))
        extraArgs.append(arg.toLocal8Bit());
    std::vector<const char *> args(kInstanceArgs.begin(), kInstanceArgs.end());
#if defined(Q_OS_ANDROID)
    args.push_back("--aout=opensles");   // needs no Java; the picture comes through VideoSurface as everywhere
#endif
    for (const QByteArray &arg : extraArgs)
        args.push_back(arg.constData());

    m_instance = libvlc_new(int(args.size()), args.data());
    if (!m_instance) {
        m_error = tr("The VLC engine (libVLC) could not start. Is vlc-plugin-base installed?");
        return false;
    }
    startLog();
    libvlc_set_user_agent(m_instance, "VLCx " VLCX_VERSION, "VLCx/" VLCX_VERSION);
    libvlc_set_app_id(m_instance, "org.vlcx.VLCx", VLCX_VERSION, "vlcx");

    m_player = libvlc_media_player_new(m_instance);
    if (!m_player) {
        m_error = tr("The VLC engine could not create a media player.");
        return false;
    }
    attachEvents();
    applyEngineState();
    return true;
}

void VlcPlayer::destroyEngine()
{
    if (m_watchedMedia) {
        libvlc_event_detach(libvlc_media_event_manager(m_watchedMedia), libvlc_MediaMetaChanged, &VlcPlayer::handleMediaEvent, this);
        libvlc_media_release(m_watchedMedia);
        m_watchedMedia = nullptr;
    }
    if (m_player) {
        // Detach first so no further events are queued to this object, then stop synchronously.
        libvlc_event_manager_t *em = libvlc_media_player_event_manager(m_player);
        for (auto type : kEvents)
            libvlc_event_detach(em, type, &VlcPlayer::handleEvent, this);
        libvlc_media_player_stop(m_player);
        libvlc_media_player_release(m_player);
        m_player = nullptr;
    }
    if (m_instance) {
        libvlc_log_unset(m_instance);
        libvlc_release(m_instance);
        m_instance = nullptr;
    }
    delete m_log;
    m_log = nullptr;
}

void VlcPlayer::attachEvents()
{
    libvlc_event_manager_t *em = libvlc_media_player_event_manager(m_player);
    for (auto type : kEvents)
        libvlc_event_attach(em, type, &VlcPlayer::handleEvent, this);
}

// Runs on a libVLC thread: copy what we need and hop to the GUI thread.
void VlcPlayer::handleEvent(const libvlc_event_t *event, void *opaque)
{
    auto *self = static_cast<VlcPlayer *>(opaque);
    const QPointer<VlcPlayer> guard(self);

    auto post = [self, guard](auto fn) {
        QMetaObject::invokeMethod(
            self, [guard, fn] { if (guard) fn(guard.data()); }, Qt::QueuedConnection);
    };

    switch (event->type) {
    case libvlc_MediaPlayerPlaying:
        post([](VlcPlayer *p) {
            p->setError({});
            p->setPlaying(true);
            p->applyAudioState();
            p->applyEngineState();
            p->applyDelays();
            p->refreshTracks();
            p->refreshMetadata();
            p->refreshChapters();
            if (p->m_restoring) {
                p->m_restoring = false;
                if (p->m_restoreTime > 0)
                    p->jump(p->m_restoreTime - p->m_time);
                if (p->m_restorePaused)
                    p->pause();
            }
        });
        break;
    case libvlc_MediaPlayerESAdded:
    case libvlc_MediaPlayerESDeleted:
    case libvlc_MediaPlayerESSelected:
        // Streams announce tracks in bursts; coalesce them into one refresh.
        post([](VlcPlayer *p) { QTimer::singleShot(50, p, &VlcPlayer::refreshTracks); });
        break;
    case libvlc_MediaPlayerAudioDevice:
        post([](VlcPlayer *p) { p->refreshAudioDevices(); });
        break;
    case libvlc_MediaPlayerPaused:
    case libvlc_MediaPlayerStopped:
        post([](VlcPlayer *p) { p->setPlaying(false); });
        break;
    case libvlc_MediaPlayerEndReached:
        post([](VlcPlayer *p) {
            p->setPlaying(false);
            // A playlist file or folder "ends" right after listing its items: queue them in its place.
            if (p->expandSubitems())
                return;
            emit p->endReached();
            if (p->m_sleepAtEnd) {           // sleep timer "at the end of this item"
                p->m_sleepAtEnd = false;
                emit p->sleepTimerChanged();
                emit p->sleepTimerFired();
                return;
            }
            if (p->m_loopMode == QLatin1String("one"))
                p->playIndex(p->m_index);
            else if (p->m_autoAdvance && p->canNext())
                p->next();
        });
        break;
    case libvlc_MediaPlayerEncounteredError:
        post([](VlcPlayer *p) {
            p->setPlaying(false);
            p->setError(tr("Could not play \"%1\".").arg(p->title()));
        });
        break;
    case libvlc_MediaPlayerTimeChanged: {
        const qint64 t = event->u.media_player_time_changed.new_time;
        post([t](VlcPlayer *p) {
            if (p->m_time != t) {
                p->m_time = t;
                emit p->timeChanged();
                p->updateChapter();
            }
            // A→B loop: back to A once B is passed.
            if (p->m_loopA >= 0 && p->m_loopB > p->m_loopA && t >= p->m_loopB)
                p->jump(p->m_loopA - t);
        });
        break;
    }
    case libvlc_MediaPlayerLengthChanged: {
        const qint64 len = event->u.media_player_length_changed.new_length;
        post([len](VlcPlayer *p) {
            if (p->m_length != len) {
                p->m_length = len;
                emit p->lengthChanged();
                emit p->timeChanged(); // position depends on length
                p->refreshChapters();
            }
        });
        break;
    }
    case libvlc_MediaPlayerMuted:
    case libvlc_MediaPlayerUnmuted: {
        const bool muted = event->type == libvlc_MediaPlayerMuted;
        post([muted](VlcPlayer *p) {
            if (p->m_muted != muted) {
                p->m_muted = muted;
                emit p->mutedChanged();
            }
        });
        break;
    }
    case libvlc_MediaPlayerAudioVolume: {
        const int v = int(std::lround(event->u.media_player_audio_volume.volume * 100.0f));
        post([v](VlcPlayer *p) {
            if (v >= 0 && p->m_volume != v) {
                p->m_volume = std::clamp(v, 0, p->maxVolume());
                emit p->volumeChanged();
            }
        });
        break;
    }
    default:
        break;
    }
}

QString VlcPlayer::title() const
{
    if (m_index < 0)
        return {};
    const QUrl &url = m_queue.at(m_index).url;
    if (!m_queue.at(m_index).title.isEmpty())
        return m_queue.at(m_index).title;
    const QString name = url.fileName(QUrl::FullyDecoded);
    return name.isEmpty() ? url.toDisplayString() : name;
}

QString VlcPlayer::folderName() const
{
    if (m_index < 0)
        return {};
    const QUrl &url = m_queue.at(m_index).url;
    if (url.isLocalFile())
        return QFileInfo(url.toLocalFile()).dir().dirName();
    return url.host();
}

QString VlcPlayer::formatTime(qint64 ms)
{
    return vlcx::formatTime(ms);
}

void VlcPlayer::openUrls(const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    // One file opened (file dialog, drop, Open with, recent media): keep going with the rest of its folder.
    if (urls.size() == 1 && m_folderQueue != QLatin1String("off")) {
        int start = 0;
        const QList<QUrl> folder = folderSiblings(urls.first(), m_folderQueue, &start);
        if (folder.size() > 1) {
            playList(folder, start);
            return;
        }
    }
    cancelRestore();
    m_queue.clear();
    for (const QUrl &url : urls)
        m_queue.append({ url, {}, {} });
    emit queueChanged();
    emit queueReplaced();
    playIndex(0);
}

void VlcPlayer::playList(const QList<QUrl> &urls, int start)
{
    if (urls.isEmpty())
        return;
    cancelRestore();
    m_queue.clear();
    for (const QUrl &url : urls)
        m_queue.append({ url, {}, {} });
    emit queueChanged();
    emit queueReplaced();
    playIndex(std::clamp(start, 0, int(urls.size()) - 1));
}

void VlcPlayer::openWithOptions(const QUrl &url, const QString &title, const QStringList &options)
{
    if (!url.isValid())
        return;
    cancelRestore();
    m_queue = { { url, title, options } };
    emit queueChanged();
    emit queueReplaced();
    playIndex(0);
}

void VlcPlayer::enqueue(const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    const bool wasEmpty = m_queue.isEmpty();
    for (const QUrl &url : urls)
        m_queue.append({ url, {}, {} });
    emit queueChanged();
    if (wasEmpty)
        playIndex(0);
    else
        emit navigationChanged();
}

void VlcPlayer::playNext(const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    if (m_index < 0) {
        enqueue(urls);
        return;
    }
    for (int i = 0; i < urls.size(); ++i)
        m_queue.insert(m_index + 1 + i, { urls.at(i), {}, {} });
    emit queueChanged();
    emit navigationChanged();
}

void VlcPlayer::moveQueueItem(int from, int to)
{
    const int n = int(m_queue.size());
    if (from < 0 || to < 0 || from >= n || to >= n || from == to)
        return;
    m_queue.move(from, to);
    if (m_index == from)
        m_index = to;
    else if (from < m_index && to >= m_index)
        --m_index;
    else if (from > m_index && to <= m_index)
        ++m_index;
    emit queueChanged();
    emit navigationChanged();
}

bool VlcPlayer::removeQueueItem(int index)
{
    if (index < 0 || index >= m_queue.size() || index == m_index)
        return false;
    m_queue.removeAt(index);
    if (index < m_index)
        --m_index;
    emit queueChanged();
    emit navigationChanged();
    return true;
}

void VlcPlayer::clearQueue()
{
    if (m_index >= 0) {
        const QueueEntry current = m_queue.at(m_index);
        m_queue = { current };
        m_index = 0;
    } else {
        m_queue.clear();
    }
    emit queueChanged();
    emit navigationChanged();
}

QVariantList VlcPlayer::queueItems() const
{
    QVariantList out;
    out.reserve(m_queue.size());
    for (const QueueEntry &e : m_queue) {
        const QString name = e.title.isEmpty() ? e.url.fileName(QUrl::FullyDecoded) : e.title;
        out.append(QVariantMap { { QStringLiteral("url"), e.url },
                                 { QStringLiteral("title"), name.isEmpty() ? e.url.toDisplayString() : name } });
    }
    return out;
}

void VlcPlayer::playIndex(int index)
{
    if (!m_player || index < 0 || index >= m_queue.size())
        return;
    if (m_restoring && index != m_restoreIndex)
        cancelRestore();   // another item was chosen before the restored one started

    const QueueEntry &entry = m_queue.at(index);
    const QByteArray mrl = AndroidSupport::mrl(entry.url);   // content:// → fd:// on Android; unchanged elsewhere
    libvlc_media_t *media = libvlc_media_new_location(m_instance, mrl.constData());
    if (!media) {
        setError(tr("Could not open \"%1\".").arg(entry.url.toDisplayString()));
        return;
    }
    for (const QString &opt : std::as_const(m_mediaOptions))   // settings: caching…
        libvlc_media_add_option(media, opt.toUtf8().constData());
    for (const QString &opt : entry.options)
        libvlc_media_add_option(media, opt.toUtf8().constData());
    for (const QString &opt : qEnvironmentVariable("VLCX_MEDIA_OPTS").split(QLatin1Char(' '), Qt::SkipEmptyParts))
        libvlc_media_add_option(media, opt.toLocal8Bit().constData());
    libvlc_media_player_set_media(m_player, media);
    libvlc_media_release(media); // the player holds its own reference
    watchMedia();

    m_index = index;
    m_time = 0;
    m_length = 0;
    if (!m_restoring) {
        // A new item starts clean, like in VLC; presets re-apply per-show settings on mediaChanged.
        m_subtitleDelay = 0;
        m_audioDelay = 0;
        m_loopA = m_loopB = -1;
        m_audioLangPending = !m_prefAudioLang.isEmpty();
        m_subLangPending = !m_prefSubLang.isEmpty();
        emit abLoopChanged();
    }
    m_trackLanguages.clear();
    m_audioTracks.clear();
    m_subtitleTracks.clear();
    m_videoTracks.clear();
    m_audioTrack = m_subtitleTrack = m_videoTrack = -1;
    emit tracksChanged();
    emit delaysChanged();
    resetMarks();
    setError({});
    if (entry.options.isEmpty() && m_rememberRecent) // capture devices and the like are not "recent media"
        rememberRecent(entry.url, title());
    emit mediaChanged();
    emit navigationChanged();
    emit timeChanged();
    emit lengthChanged();

    play();
}

void VlcPlayer::play()
{
    if (m_player && hasMedia()) {
        m_stopped = false;
        libvlc_media_player_play(m_player);
    }
}

void VlcPlayer::pause()
{
    if (m_player)
        libvlc_media_player_set_pause(m_player, 1);
}

void VlcPlayer::togglePause()
{
    if (!m_player || !hasMedia())
        return;
    const libvlc_state_t state = libvlc_media_player_get_state(m_player);
    if (state == libvlc_Ended || state == libvlc_Stopped || state == libvlc_Error || state == libvlc_NothingSpecial)
        playIndex(m_index); // restart the current item
    else
        libvlc_media_player_pause(m_player);
}

void VlcPlayer::stop()
{
    if (!m_player)
        return;
    libvlc_media_player_stop(m_player);
    m_time = 0;
    m_stopped = true;
    emit timeChanged();
    emit playingChanged();
}

QString VlcPlayer::albumOf(int index) const
{
    return index >= 0 && index < m_queue.size() ? m_queue.at(index).album : QString();
}

void VlcPlayer::setQueueAlbums(const QStringList &albums)
{
    for (int i = 0; i < m_queue.size() && i < albums.size(); ++i)
        m_queue[i].album = albums.at(i);
    emit navigationChanged();
}

void VlcPlayer::reshuffleFrom(int first) const
{
    // Fisher-Yates over everything but `first`, which leads.
    QVector<int> rest;
    rest.reserve(m_queue.size());
    for (int i = 0; i < m_queue.size(); ++i)
        if (i != first)
            rest.append(i);
    for (int i = int(rest.size()) - 1; i > 0; --i)
        std::swap(rest[i], rest[int(QRandomGenerator::global()->bounded(i + 1))]);
    m_order = { first };
    m_order += rest;
    m_orderPos = 0;
}

void VlcPlayer::ensureOrder() const
{
    if (!m_shuffle || m_index < 0)
        return;
    if (m_order.size() != m_queue.size() || m_orderPos < 0 || m_orderPos >= m_order.size() || m_order.at(m_orderPos) != m_index) {
        const int at = int(m_order.indexOf(m_index));
        if (m_order.size() == m_queue.size() && at >= 0)
            m_orderPos = at;                 // the user picked another item: carry on from there
        else
            reshuffleFrom(m_index);          // new or changed queue
    }
}

int VlcPlayer::nextIndex() const
{
    const int count = int(m_queue.size());
    if (m_index < 0 || count == 0)
        return -1;
    const QString album = m_loopMode == QLatin1String("album") ? albumOf(m_index) : QString();
    if (m_shuffle && count > 1) {
        ensureOrder();
        for (int p = m_orderPos + 1; p < m_order.size(); ++p)
            if (album.isEmpty() || albumOf(m_order.at(p)) == album)
                return m_order.at(p);
        // End of the shuffled order: repeat starts a fresh one (never the same item first).
        if (m_loopMode == QLatin1String("all") || (m_loopMode == QLatin1String("album") && album.isEmpty()))
            return m_order.value(0) == m_index && count > 1 ? m_order.value(1) : m_order.value(0);
        if (!album.isEmpty())
            for (int p = 0; p < m_order.size(); ++p)
                if (m_order.at(p) != m_index && albumOf(m_order.at(p)) == album)
                    return m_order.at(p);
        return -1;
    }
    if (!album.isEmpty()) {
        if (m_index + 1 < count && albumOf(m_index + 1) == album)
            return m_index + 1;
        int start = m_index;                 // back to the album's first song in the queue
        while (start > 0 && albumOf(start - 1) == album)
            --start;
        return start;
    }
    if (m_index + 1 < count)
        return m_index + 1;
    if (m_loopMode == QLatin1String("all") || m_loopMode == QLatin1String("album"))
        return 0;
    return -1;
}

bool VlcPlayer::canPrevious() const
{
    if (m_shuffle) {
        ensureOrder();
        return m_orderPos > 0;
    }
    return m_index > 0 || ((m_loopMode == QLatin1String("all") || m_loopMode == QLatin1String("album")) && m_queue.size() > 1);
}

void VlcPlayer::next()
{
    const int target = nextIndex();
    if (target < 0)
        return;
    if (m_shuffle && m_queue.size() > 1) {
        ensureOrder();
        int at = int(m_order.indexOf(target));
        if (at <= m_orderPos) {              // wrapped: a fresh permutation, starting from here
            reshuffleFrom(m_index);
            at = int(m_order.indexOf(target));
            if (at <= 0) {                   // keep `target` right after the current item
                m_order.removeAll(target);
                m_order.insert(1, target);
                at = 1;
            }
        }
        m_orderPos = at;
    }
    playIndex(target);
}

void VlcPlayer::previous()
{
    // Like VLC: restart the current item when more than a few seconds in.
    if (m_time > 3000 || !canPrevious()) {
        seek(0.0);
        return;
    }
    if (m_shuffle) {
        ensureOrder();
        playIndex(m_order.at(--m_orderPos));   // back through what played
        return;
    }
    const QString album = m_loopMode == QLatin1String("album") ? albumOf(m_index) : QString();
    if (!album.isEmpty() && (m_index == 0 || albumOf(m_index - 1) != album)) {
        int end = m_index;                   // from the album's first song back to its last
        while (end + 1 < m_queue.size() && albumOf(end + 1) == album)
            ++end;
        playIndex(end);
        return;
    }
    playIndex(m_index > 0 ? m_index - 1 : int(m_queue.size()) - 1);
}

void VlcPlayer::seek(double position)
{
    if (!m_player || !hasMedia())
        return;
    position = std::clamp(position, 0.0, 1.0);
    libvlc_media_player_set_position(m_player, float(position));
    if (m_length > 0) {
        m_time = qint64(position * double(m_length));
        emit timeChanged();
        updateChapter();   // paused: libVLC sends no time event, so follow the seek here
    }
}

void VlcPlayer::jump(qint64 deltaMs)
{
    if (!m_player || !hasMedia())
        return;
    qint64 target = std::max<qint64>(0, m_time + deltaMs);
    if (m_length > 0)
        target = std::min(target, m_length - 1);
    libvlc_media_player_set_time(m_player, target);
    m_time = target;
    emit timeChanged();
    updateChapter();
}

void VlcPlayer::setVolume(int volume)
{
    volume = std::clamp(volume, 0, maxVolume());
    if (volume == m_volume)
        return;
    m_volume = volume;
    if (m_player)
        libvlc_audio_set_volume(m_player, m_volume);
    emit volumeChanged();
}

void VlcPlayer::changeVolume(int delta)
{
    if (m_muted && delta > 0)
        setMuted(false);
    setVolume(m_volume + delta);
}

void VlcPlayer::setMuted(bool muted)
{
    if (muted == m_muted)
        return;
    m_muted = muted;
    if (m_player)
        libvlc_audio_set_mute(m_player, m_muted ? 1 : 0);
    emit mutedChanged();
}

// The audio output only exists once playback starts, so re-apply the user's volume/mute then.
void VlcPlayer::applyAudioState()
{
    if (!m_player)
        return;
    libvlc_audio_set_volume(m_player, m_volume);
    libvlc_audio_set_mute(m_player, m_muted ? 1 : 0);
    if (m_stereoMode > 0)
        libvlc_audio_set_channel(m_player, m_stereoMode);
}

void VlcPlayer::setPlaying(bool playing)
{
    if (m_playing == playing)
        return;
    m_playing = playing;
    emit playingChanged();
}

void VlcPlayer::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorStringChanged();
}

// ---- Tracks --------------------------------------------------------------------------------

void VlcPlayer::refreshTracks()
{
    if (!m_player)
        return;
    QVariantList audio = takeTrackList(libvlc_audio_get_track_description(m_player));
    QVariantList subs = takeTrackList(libvlc_video_get_spu_description(m_player));
    QVariantList video = takeTrackList(libvlc_video_get_track_description(m_player));
    const int audioId = libvlc_audio_get_track(m_player);
    const int subId = libvlc_video_get_spu(m_player);
    const int videoId = libvlc_video_get_track(m_player);

    // Always offer "Off" for subtitles, even before the stream lists any track.
    if (subs.isEmpty() && hasMedia())
        subs.append(QVariantMap { { QStringLiteral("id"), -1 }, { QStringLiteral("name"), tr("Off") } });

    if (audio != m_audioTracks || subs != m_subtitleTracks || video != m_videoTracks
        || audioId != m_audioTrack || subId != m_subtitleTrack || videoId != m_videoTrack) {
        m_audioTracks = std::move(audio);
        m_subtitleTracks = std::move(subs);
        m_videoTracks = std::move(video);
        m_audioTrack = audioId;
        m_subtitleTrack = subId;
        m_videoTrack = videoId;
        emit tracksChanged();
    }
    applyPreferredTracks();
}

void VlcPlayer::setAudioTrack(int id)
{
    if (!m_player || !hasMedia() || libvlc_audio_set_track(m_player, id) != 0)
        return;
    m_audioTrack = id;
    emit tracksChanged();
}

void VlcPlayer::setSubtitleTrack(int id)
{
    if (!m_player || !hasMedia() || libvlc_video_set_spu(m_player, id) != 0)
        return;
    m_subtitleTrack = id;
    emit tracksChanged();
}

void VlcPlayer::setVideoTrack(int id)
{
    if (!m_player || !hasMedia() || libvlc_video_set_track(m_player, id) != 0)
        return;
    m_videoTrack = id;
    emit tracksChanged();
}

QString VlcPlayer::trackName(const QVariantList &tracks, int id) const
{
    for (const QVariant &t : tracks) {
        const QVariantMap m = t.toMap();
        if (m.value(QStringLiteral("id")).toInt() == id)
            return m.value(QStringLiteral("name")).toString();
    }
    return {};
}

// Like VLC's B key, but skipping "Off": cycling into silence is never what people want.
QString VlcPlayer::cycleAudioTrack()
{
    refreshTracks();
    const int next = nextTrackId(m_audioTracks, m_audioTrack, false);
    if (next == m_audioTrack && m_audioTracks.size() < 2)
        return trackName(m_audioTracks, m_audioTrack);
    setAudioTrack(next);
    return trackName(m_audioTracks, m_audioTrack);
}

// Like VLC's V key: cycles through every subtitle track, then "Off".
QString VlcPlayer::cycleSubtitleTrack()
{
    refreshTracks();
    setSubtitleTrack(nextTrackId(m_subtitleTracks, m_subtitleTrack, true));
    return trackName(m_subtitleTracks, m_subtitleTrack);
}

bool VlcPlayer::addSubtitleFile(const QUrl &url)
{
    if (!m_player || !hasMedia() || !url.isValid())
        return false;
    const QByteArray uri = url.toEncoded();
    const bool ok = libvlc_media_player_add_slave(m_player, libvlc_media_slave_type_subtitle, uri.constData(), true) == 0;
    if (!ok) {
        setError(tr("Could not load the subtitle file \"%1\".").arg(url.fileName()));
        return false;
    }
    if (url.isLocalFile()) {
        // Newest first: the timeline follows the file just added.
        for (qsizetype i = 0; i < m_subtitleFiles.size(); ++i)
            if (m_subtitleFiles.at(i).toMap().value(QStringLiteral("url")).toUrl() == url)
                m_subtitleFiles.removeAt(i--);
        m_subtitleFiles.prepend(QVariantMap { { QStringLiteral("url"), url }, { QStringLiteral("name"), url.fileName() } });
        emit subtitleFilesChanged();
    }
    return true;
}

// ---- Audio output ------------------------------------------------------------------------

void VlcPlayer::refreshAudioDevices()
{
    if (!m_player)
        return;
    QVariantList devices;
    libvlc_audio_output_device_t *list = libvlc_audio_output_device_enum(m_player);
    for (const libvlc_audio_output_device_t *d = list; d; d = d->p_next) {
        const QString id = QString::fromUtf8(d->psz_device ? d->psz_device : "");
        const QString name = d->psz_description ? QString::fromUtf8(d->psz_description) : id;
        devices.append(QVariantMap { { QStringLiteral("id"), id }, { QStringLiteral("name"), name } });
    }
    if (list)
        libvlc_audio_output_device_list_release(list);

    QString current;
    if (char *dev = libvlc_audio_output_device_get(m_player)) {
        current = QString::fromUtf8(dev);
        libvlc_free(dev);
    }

    if (devices == m_audioDevices && current == m_audioDevice)
        return;
    m_audioDevices = std::move(devices);
    m_audioDevice = current;
    emit audioDevicesChanged();
}

void VlcPlayer::setAudioDevice(const QString &id)
{
    if (!m_player)
        return;
    libvlc_audio_output_device_set(m_player, nullptr, id.toUtf8().constData());
    m_audioDevice = id;
    emit audioDevicesChanged();
}

// ---- Synchronisation ---------------------------------------------------------------------

// Delays are kept even before playback starts (presets set them on mediaChanged) and applied on Playing.
void VlcPlayer::setSubtitleDelay(qint64 ms)
{
    if (!hasMedia() || ms == m_subtitleDelay)
        return;
    m_subtitleDelay = ms;
    if (m_player && m_playing)
        libvlc_video_set_spu_delay(m_player, ms * 1000);
    emit delaysChanged();
}

void VlcPlayer::setAudioDelay(qint64 ms)
{
    if (!hasMedia() || ms == m_audioDelay)
        return;
    m_audioDelay = ms;
    if (m_player && m_playing)
        libvlc_audio_set_delay(m_player, ms * 1000);
    emit delaysChanged();
}

void VlcPlayer::applyDelays()
{
    if (!m_player)
        return;
    libvlc_video_set_spu_delay(m_player, m_subtitleDelay * 1000);
    libvlc_audio_set_delay(m_player, m_audioDelay * 1000);
}

// ---- Speed, loop, shuffle, stereo ----------------------------------------------------------

const QList<double> &VlcPlayer::rateSteps()
{
    static const QList<double> steps { 0.25, 0.5, 0.67, 0.8, 1.0, 1.25, 1.5, 2.0, 3.0, 4.0 };
    return steps;
}

void VlcPlayer::setRate(double rate)
{
    rate = std::clamp(rate, 0.25, 4.0);
    if (qFuzzyCompare(rate, m_rate))
        return;
    m_rate = rate;
    if (m_player && hasMedia())
        libvlc_media_player_set_rate(m_player, float(m_rate));
    emit rateChanged();
}

double VlcPlayer::faster()
{
    for (double step : rateSteps()) {
        if (step > m_rate + 0.001) {
            setRate(step);
            break;
        }
    }
    return m_rate;
}

double VlcPlayer::slower()
{
    const QList<double> &steps = rateSteps();
    for (auto it = steps.crbegin(); it != steps.crend(); ++it) {
        if (*it < m_rate - 0.001) {
            setRate(*it);
            break;
        }
    }
    return m_rate;
}

void VlcPlayer::setLoopMode(const QString &mode)
{
    const QString m = (mode == QLatin1String("all") || mode == QLatin1String("one") || mode == QLatin1String("album")) ? mode : QStringLiteral("off");
    if (m == m_loopMode)
        return;
    m_loopMode = m;
    emit playlistModeChanged();
    emit navigationChanged();
}

QString VlcPlayer::cycleLoopMode()
{
    // L (VLC: off → all → one) with "album" between: off → playlist → album → song → off
    setLoopMode(m_loopMode == QLatin1String("off") ? QStringLiteral("all")
                : m_loopMode == QLatin1String("all") ? QStringLiteral("album")
                : m_loopMode == QLatin1String("album") ? QStringLiteral("one") : QStringLiteral("off"));
    return m_loopMode;
}

void VlcPlayer::setShuffle(bool shuffle)
{
    if (shuffle == m_shuffle)
        return;
    m_shuffle = shuffle;
    m_order.clear();                         // a fresh permutation from the playing item
    m_orderPos = -1;
    emit playlistModeChanged();
    emit navigationChanged();
}

void VlcPlayer::setStereoMode(int mode)
{
    if (mode == m_stereoMode)
        return;
    m_stereoMode = mode;
    if (m_player && m_stereoMode > 0)
        libvlc_audio_set_channel(m_player, m_stereoMode);
    emit stereoModeChanged();
}

// ---- Folders, playlists, recent ----------------------------------------------------------

QString VlcPlayer::mediaKind(const QString &fileName)
{
    static const QSet<QString> video {
        "3g2", "3gp", "asf", "avi", "divx", "f4v", "flv", "m2ts", "m2v", "m4v", "mkv", "mov", "mp4", "mpeg",
        "mpg", "mts", "mxf", "ogm", "ogv", "rm", "rmvb", "ts", "vob", "webm", "wmv",
    };
    static const QSet<QString> audio {
        "aac", "ac3", "aif", "aiff", "alac", "ape", "dts", "flac", "m4a", "mka", "mp2", "mp3", "mpc", "oga",
        "ogg", "opus", "wav", "wma", "wv",
    };
    const QString ext = QFileInfo(fileName).suffix().toLower();
    return video.contains(ext) ? QStringLiteral("video") : audio.contains(ext) ? QStringLiteral("audio") : QString();
}

bool VlcPlayer::isMediaFile(const QString &fileName)
{
    return !mediaKind(fileName).isEmpty();
}

void VlcPlayer::setFolderQueue(const QString &mode)
{
    const QString m = (mode == QLatin1String("all") || mode == QLatin1String("sameKind")) ? mode : QStringLiteral("off");
    if (m == m_folderQueue)
        return;
    m_folderQueue = m;
    emit folderQueueChanged();
}

QList<QUrl> VlcPlayer::folderSiblings(const QUrl &file, const QString &mode, int *index)
{
    *index = 0;
    const QFileInfo info(file.isLocalFile() ? file.toLocalFile() : QString());
    const QString kind = info.isFile() ? mediaKind(info.fileName()) : QString();
    if (kind.isEmpty() || mode == QLatin1String("off"))   // streams, playlists, unknown files: as they are
        return { file };

    QStringList names;
    const QStringList entries = info.dir().entryList(QDir::Files | QDir::Readable);   // this folder only
    for (const QString &name : entries) {
        if (names.size() >= 5000)
            break;
        const QString k = mediaKind(name);
        if (!k.isEmpty() && (mode == QLatin1String("all") || k == kind))
            names.append(name);
    }
    if (!names.contains(info.fileName()))
        names.append(info.fileName());
    QCollator collator;   // natural order: "Episode 2" before "Episode 10"
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(names.begin(), names.end(), [&](const QString &a, const QString &b) { return collator.compare(a, b) < 0; });

    QList<QUrl> urls;
    urls.reserve(names.size());
    for (const QString &name : std::as_const(names)) {
        if (name == info.fileName())
            *index = int(urls.size());
        urls.append(QUrl::fromLocalFile(info.dir().absoluteFilePath(name)));
    }
    return urls;
}

int VlcPlayer::openFolder(const QUrl &folder)
{
    const QString root = folder.toLocalFile();
    if (root.isEmpty() || !QFileInfo(root).isDir())
        return 0;

    QStringList files;
    QDirIterator it(root, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
    while (it.hasNext() && files.size() < 10000) {
        const QString path = it.next();
        if (isMediaFile(path))
            files.append(path);
    }
    // Natural order, so "Episode 2" comes before "Episode 10".
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(files.begin(), files.end(), [&](const QString &a, const QString &b) { return collator.compare(a, b) < 0; });

    QList<QUrl> urls;
    urls.reserve(files.size());
    for (const QString &f : files)
        urls.append(QUrl::fromLocalFile(f));
    openUrls(urls);
    return int(urls.size());
}

// Replaces the current queue entry with the items a playlist (M3U, PLS, XSPF…) expanded into.
bool VlcPlayer::expandSubitems()
{
    if (!m_player || m_index < 0)
        return false;
    libvlc_media_t *media = libvlc_media_player_get_media(m_player);
    if (!media)
        return false;

    QList<QUrl> urls;
    QStringList titles;
    if (libvlc_media_list_t *subs = libvlc_media_subitems(media)) {
        libvlc_media_list_lock(subs);
        const int count = libvlc_media_list_count(subs);
        for (int i = 0; i < count; ++i) {
            libvlc_media_t *item = libvlc_media_list_item_at_index(subs, i);
            if (!item)
                continue;
            if (char *mrl = libvlc_media_get_mrl(item)) {
                urls.append(QUrl::fromEncoded(QByteArray(mrl)));
                QString title;
                if (char *name = libvlc_media_get_meta(item, libvlc_meta_Title)) {
                    title = QString::fromUtf8(name);
                    libvlc_free(name);
                }
                // libVLC falls back to the file name; keep only real titles.
                titles.append(title == QUrl::fromEncoded(QByteArray(mrl)).fileName(QUrl::FullyDecoded) ? QString() : title);
                libvlc_free(mrl);
            }
            libvlc_media_release(item);
        }
        libvlc_media_list_unlock(subs);
        libvlc_media_list_release(subs);
    }
    libvlc_media_release(media);

    if (urls.isEmpty())
        return false;
    const int at = m_index;
    m_queue.removeAt(at);
    for (int i = 0; i < urls.size(); ++i)
        m_queue.insert(at + i, { urls.at(i), titles.at(i), {} });
    emit queueChanged();
    playIndex(at);
    return true;
}

void VlcPlayer::rememberRecent(const QUrl &url, const QString &name)
{
    const QString key = url.toString();
    m_recent.erase(std::remove_if(m_recent.begin(), m_recent.end(),
                                  [&](const QString &e) { return e.section(QLatin1Char('\t'), 0, 0) == key; }),
                   m_recent.end());
    m_recent.prepend(key + QLatin1Char('\t') + name);
    while (m_recent.size() > 15)
        m_recent.removeLast();
    QSettings().setValue(QStringLiteral("recent/media"), m_recent);
    emit recentMediaChanged();
}

QVariantList VlcPlayer::recentMedia() const
{
    QVariantList out;
    for (const QString &e : m_recent) {
        const QString url = e.section(QLatin1Char('\t'), 0, 0);
        const QString name = e.section(QLatin1Char('\t'), 1);
        out.append(QVariantMap { { QStringLiteral("url"), QUrl(url) },
                                 { QStringLiteral("name"), name.isEmpty() ? url : name } });
    }
    return out;
}

void VlcPlayer::clearRecent()
{
    m_recent.clear();
    QSettings().remove(QStringLiteral("recent/media"));
    emit recentMediaChanged();
}

// ---- Now-playing metadata --------------------------------------------------------------------------

void VlcPlayer::watchMedia()
{
    if (m_watchedMedia) {
        libvlc_event_detach(libvlc_media_event_manager(m_watchedMedia), libvlc_MediaMetaChanged, &VlcPlayer::handleMediaEvent, this);
        libvlc_media_release(m_watchedMedia);
        m_watchedMedia = nullptr;
    }
    if (m_player)
        m_watchedMedia = libvlc_media_player_get_media(m_player); // a new reference
    if (m_watchedMedia)
        libvlc_event_attach(libvlc_media_event_manager(m_watchedMedia), libvlc_MediaMetaChanged, &VlcPlayer::handleMediaEvent, this);
    if (!m_meta.isEmpty()) {
        m_meta.clear();
        emit metadataChanged();
    }
}

void VlcPlayer::handleMediaEvent(const libvlc_event_t *event, void *opaque)
{
    if (event->type != libvlc_MediaMetaChanged)
        return;
    auto *self = static_cast<VlcPlayer *>(opaque);
    const QPointer<VlcPlayer> guard(self);
    // Tags often arrive several at a time: refresh once, shortly after.
    QMetaObject::invokeMethod(self, [guard] { if (guard) QTimer::singleShot(30, guard.data(), &VlcPlayer::refreshMetadata); },
                              Qt::QueuedConnection);
}

void VlcPlayer::refreshMetadata()
{
    if (!m_watchedMedia)
        return;
    auto meta = [this](libvlc_meta_t key) {
        char *v = libvlc_media_get_meta(m_watchedMedia, key);
        const QString s = v ? QString::fromUtf8(v).trimmed() : QString();
        libvlc_free(v);
        return s;
    };
    QVariantMap m;
    const QString title = meta(libvlc_meta_Title);
    if (!title.isEmpty() && title != currentUrl().fileName(QUrl::FullyDecoded))
        m.insert(QStringLiteral("title"), title);
    for (auto [key, name] : { std::pair { libvlc_meta_Artist, "artist" }, std::pair { libvlc_meta_Album, "album" },
                              std::pair { libvlc_meta_Genre, "genre" }, std::pair { libvlc_meta_Date, "year" },
                              std::pair { libvlc_meta_NowPlaying, "nowPlaying" } }) {
        const QString v = meta(key);
        if (!v.isEmpty())
            m.insert(QLatin1String(name), v);
    }
    const QUrl art(meta(libvlc_meta_ArtworkURL));
    if (art.isLocalFile() && QFileInfo::exists(art.toLocalFile()))
        m.insert(QStringLiteral("artworkUrl"), art);
    if (m_index >= 0 && m_index < m_queue.size() && m_queue[m_index].album.isEmpty())
        m_queue[m_index].album = m.value(QStringLiteral("album")).toString();   // for "repeat album"
    if (m != m_meta) {
        m_meta = m;
        emit metadataChanged();
    }
}

// ---- Settings: engine and media options, auto-advance, recent, log -----------------------------------

void VlcPlayer::setEngineOptions(const QStringList &options)
{
    if (options == m_engineOptions)
        return;
    m_engineOptions = options;
    emit engineOptionsChanged();
    if (m_instance)
        restartEngine();   // libVLC reads these only when it starts
}

void VlcPlayer::setMediaOptions(const QStringList &options)
{
    if (options == m_mediaOptions)
        return;
    m_mediaOptions = options;
    emit mediaOptionsChanged();
}

void VlcPlayer::setAutoAdvance(bool on)
{
    if (on == m_autoAdvance)
        return;
    m_autoAdvance = on;
    emit autoAdvanceChanged();
}

void VlcPlayer::setRememberRecent(bool on)
{
    if (on == m_rememberRecent)
        return;
    m_rememberRecent = on;
    emit rememberRecentChanged();
}

void VlcPlayer::setLogFile(const QString &path)
{
    if (path == m_logFile)
        return;
    m_logFile = path;
    emit logChanged();
    if (m_instance)
        restartEngine();
}

void VlcPlayer::setLogLevel(const QString &level)
{
    if (level == m_logLevel)
        return;
    m_logLevel = level;
    emit logChanged();
    if (m_instance && !m_logFile.isEmpty())
        restartEngine();
}


static void logCallback(void *data, int level, const libvlc_log_t *ctx, const char *fmt, va_list args)
{
    auto *sink = static_cast<LogSink *>(data);
    if (level < sink->minLevel)
        return;
    char message[2048];
    vsnprintf(message, sizeof message, fmt, args);
    const char *module = nullptr, *file = nullptr;
    unsigned line = 0;
    libvlc_log_get_context(ctx, &module, &file, &line);
    static const char *names[] = { "debug", "", "info", "warning", "error" };
    const QByteArray out = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")).toUtf8() + ' '
        + (level >= 0 && level <= 4 ? names[level] : "") + ' ' + (module ? module : "?") + ": " + message + '\n';
    QMutexLocker lock(&sink->mutex);
    sink->file.write(out);
    sink->file.flush();
}

void VlcPlayer::startLog()
{
    if (!m_instance || m_logFile.isEmpty())
        return;
    auto *sink = new LogSink;
    QDir().mkpath(QFileInfo(m_logFile).absolutePath());
    sink->file.setFileName(m_logFile);
    if (!sink->file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        delete sink;
        return;
    }
    sink->minLevel = m_logLevel == QLatin1String("everything") ? LIBVLC_DEBUG
                   : m_logLevel == QLatin1String("warnings") ? LIBVLC_WARNING : LIBVLC_ERROR;
    m_log = sink;
    libvlc_log_set(m_instance, &logCallback, sink);
}

void VlcPlayer::cancelRestore()
{
    m_restoring = false;
    m_restoreIndex = -1;
    m_restoreTime = 0;
    m_restoreAudio = -1;
    m_restoreSub = -2;
    m_restorePaused = false;
}
