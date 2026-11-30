#include "engine/Waveform.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QStandardPaths>
#include <QVector>
#include <QtEndian>

#include "engine/LibVlc.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr std::array kEvents = { libvlc_MediaPlayerEndReached, libvlc_MediaPlayerEncounteredError, libvlc_MediaPlayerStopped };
}

Waveform::Waveform(QObject *parent)
    : QObject(parent)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(5 * 60 * 1000);   // a very long item on a slow disk; partial results are kept
    connect(&m_timeout, &QTimer::timeout, this, [this] { finish(true); });
}

Waveform::~Waveform()
{
    stopPlayer();
    if (!m_wavFile.isEmpty())
        QFile::remove(m_wavFile);
    if (m_instance)
        libvlc_release(m_instance);
}

QString Waveform::cacheRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/waveforms");
}

void Waveform::setSource(const QUrl &url)
{
    if (url == m_source)
        return;
    m_source = url;
    restart();
    emit sourceChanged();
}

void Waveform::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (on && m_peaks.isEmpty() && !m_player)
        start();
    emit enabledChanged();
}

QString Waveform::cacheKey() const
{
    const QFileInfo info(m_source.toLocalFile());
    const QByteArray key = (info.absoluteFilePath() + QLatin1Char('|') + QString::number(info.size()) + QLatin1Char('|')
                            + QString::number(info.lastModified().toMSecsSinceEpoch())).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex());
}

void Waveform::restart()
{
    stopPlayer();
    if (!m_wavFile.isEmpty())
        QFile::remove(m_wavFile);
    m_wavFile.clear();
    m_peaksFile.clear();
    const bool had = !m_peaks.isEmpty();
    m_peaks.clear();
    ++m_generation;

    if (m_source.isLocalFile() && QFileInfo(m_source.toLocalFile()).isFile()) {
        m_peaksFile = cacheRoot() + QLatin1Char('/') + cacheKey() + QStringLiteral(".peaks");
        QFile cached(m_peaksFile);
        if (cached.open(QIODevice::ReadOnly))
            m_peaks = cached.readAll();
    }
    if (had || !m_peaks.isEmpty()) {
        ++m_revision;
        emit readyChanged();
    }
    if (m_enabled && m_peaks.isEmpty())
        start();
}

void Waveform::start()
{
    if (m_player || m_peaksFile.isEmpty())
        return;
    if (!m_instance) {
        std::array args = { "--no-video-title-show", "--no-osd", "--no-stats", "--no-spu", "--no-sub-autodetect-file" };
        m_instance = libvlc_new(int(args.size()), args.data());
        if (!m_instance)
            return;
    }
    QDir().mkpath(cacheRoot());
    // The cache path is ours (hex name), so it needs no quoting beyond the sout string's own quotes.
    m_wavFile = cacheRoot() + QLatin1Char('/') + cacheKey() + QStringLiteral(".wav");
    libvlc_media_t *media = libvlc_media_new_path(m_instance, QFile::encodeName(m_source.toLocalFile()).constData());
    if (!media)
        return;
    const QByteArray sout = QStringLiteral(":sout=#transcode{acodec=s16l,channels=1,samplerate=%1}:std{access=file,mux=wav,dst=\"%2\"}")
                                .arg(kSampleRate).arg(m_wavFile).toUtf8();
    libvlc_media_add_option(media, sout.constData());
    libvlc_media_add_option(media, ":no-sout-video");
    libvlc_media_add_option(media, ":no-sout-spu");
    libvlc_media_add_option(media, ":no-sout-all");   // the first audio track
    m_player = libvlc_media_player_new_from_media(media);
    libvlc_media_release(media);
    if (!m_player)
        return;
    libvlc_event_manager_t *em = libvlc_media_player_event_manager(m_player);
    for (auto type : kEvents)
        libvlc_event_attach(em, type, &Waveform::handleEvent, this);
    ++m_generation;
    m_timeout.start();
    emit busyChanged();
    if (libvlc_media_player_play(m_player) != 0)
        finish(false);
}

void Waveform::handleEvent(const libvlc_event_t *event, void *opaque)
{
    auto *self = static_cast<Waveform *>(opaque);
    const QPointer<Waveform> guard(self);
    const quint64 generation = self->m_generation;
    const bool ended = event->type == libvlc_MediaPlayerEndReached;
    QMetaObject::invokeMethod(self, [guard, generation, ended] {
        if (guard && guard->m_generation == generation && guard->m_player)
            guard->finish(ended);
    }, Qt::QueuedConnection);
}

void Waveform::stopPlayer()
{
    m_timeout.stop();
    if (!m_player)
        return;
    libvlc_event_manager_t *em = libvlc_media_player_event_manager(m_player);
    for (auto type : kEvents)
        libvlc_event_detach(em, type, &Waveform::handleEvent, this);
    libvlc_media_player_stop(m_player);   // synchronous: the WAV is complete and closed afterwards
    libvlc_media_player_release(m_player);
    m_player = nullptr;
    emit busyChanged();
}

void Waveform::finish(bool ended)
{
    stopPlayer();
    ++m_generation;
    QFile wav(m_wavFile);
    if (ended && wav.open(QIODevice::ReadOnly)) {
        m_peaks = peaksFromWav(wav.readAll());
        wav.close();
        if (!m_peaks.isEmpty()) {
            QFile out(m_peaksFile);
            if (out.open(QIODevice::WriteOnly))
                out.write(m_peaks);
            ++m_revision;
            emit readyChanged();
        }
    }
    QFile::remove(m_wavFile);
    m_wavFile.clear();
}

QByteArray Waveform::peaksFromWav(const QByteArray &wav, int sampleRate, int bucketMs)
{
    // RIFF header, then chunks; samples are in "data". Stream output may leave the size as 0 or
    // too large when it was cut short, so read what is there.
    if (wav.size() < 12 || !wav.startsWith("RIFF") || wav.mid(8, 4) != "WAVE")
        return {};
    qsizetype pos = 12;
    qsizetype dataStart = -1, dataSize = 0;
    while (pos + 8 <= wav.size()) {
        const QByteArray id = wav.mid(pos, 4);
        const quint32 size = qFromLittleEndian<quint32>(wav.constData() + pos + 4);
        if (id == "data") {
            dataStart = pos + 8;
            dataSize = (size == 0 || dataStart + qsizetype(size) > wav.size()) ? wav.size() - dataStart : qsizetype(size);
            break;
        }
        pos += 8 + qsizetype(size) + (size & 1);
    }
    if (dataStart < 0)
        return {};
    const qsizetype samples = dataSize / 2;
    const qsizetype perBucket = std::max<qsizetype>(1, qsizetype(sampleRate) * bucketMs / 1000);
    const qsizetype buckets = (samples + perBucket - 1) / perBucket;
    if (buckets == 0)
        return {};
    QVector<int> raw(buckets, 0);
    const char *data = wav.constData() + dataStart;
    for (qsizetype i = 0; i < samples; ++i) {
        const int v = std::abs(int(qFromLittleEndian<qint16>(data + 2 * i)));
        int &peak = raw[i / perBucket];
        peak = std::max(peak, v);
    }
    const int loudest = *std::max_element(raw.cbegin(), raw.cend());
    QByteArray out(buckets, '\0');
    if (loudest == 0)
        return out;
    for (qsizetype b = 0; b < buckets; ++b)
        out[b] = char(quint8(std::lround(std::sqrt(double(raw[b]) / loudest) * 255.0)));
    return out;
}

QVariantList Waveform::range(qint64 fromMs, qint64 toMs, int count) const
{
    QVariantList out;
    if (count <= 0 || toMs <= fromMs)
        return out;
    out.reserve(count);
    const double span = double(toMs - fromMs) / count;
    for (int i = 0; i < count; ++i) {
        const qint64 a = qint64(std::floor((fromMs + i * span) / kBucketMs));
        const qint64 b = std::max(a + 1, qint64(std::ceil((fromMs + (i + 1) * span) / kBucketMs)));
        int peak = 0;
        for (qint64 k = std::max<qint64>(a, 0); k < std::min<qint64>(b, m_peaks.size()); ++k)
            peak = std::max(peak, int(quint8(m_peaks.at(k))));
        out.append(peak / 255.0);
    }
    return out;
}

QVariantList Waveform::peaks(int count) const
{
    return range(0, duration(), count);
}
