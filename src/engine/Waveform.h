#pragma once

// Waveform - the loudness of an item over time (brief §5: "waveform on the seek bar"; also drawn under
// the subtitle timeline so lines can be lined up with speech).
// libVLC 3 has no audio-analysis API, so VLC's own stream output transcodes the first audio track
// to 8 kHz mono WAV in the cache (this runs faster than real time and plays nothing), VLCx reduces it to
// one peak per 50 ms, keeps those (~20 bytes a second) and deletes the WAV. Local files only.

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

struct libvlc_instance_t;
struct libvlc_media_player_t;
struct libvlc_event_t;

class Waveform : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    // Analyse only while something wants it (seek-bar setting, subtitle timeline open).
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int revision READ revision NOTIFY readyChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY readyChanged)    // ms covered by the peaks

public:
    static constexpr int kBucketMs = 50;
    static constexpr int kSampleRate = 8000;

    explicit Waveform(QObject *parent = nullptr);
    ~Waveform() override;

    QUrl source() const { return m_source; }
    void setSource(const QUrl &url);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    bool ready() const { return !m_peaks.isEmpty(); }
    bool busy() const { return m_player != nullptr; }
    int revision() const { return m_revision; }
    qint64 duration() const { return qint64(m_peaks.size()) * kBucketMs; }

    // `count` values 0…1 across the whole item (the loudest peak in each part).
    Q_INVOKABLE QVariantList peaks(int count) const;
    // `count` values 0…1 for fromMs…toMs; 0 outside the item.
    Q_INVOKABLE QVariantList range(qint64 fromMs, qint64 toMs, int count) const;

    // Exposed for tests: 16-bit mono PCM WAV bytes → one byte (0…255) per bucket, scaled so the loudest
    // bucket is 255, with a square-root curve so quiet speech still shows.
    static QByteArray peaksFromWav(const QByteArray &wav, int sampleRate = kSampleRate, int bucketMs = kBucketMs);
    static QString cacheRoot();

signals:
    void sourceChanged();
    void enabledChanged();
    void readyChanged();
    void busyChanged();

private:
    static void handleEvent(const libvlc_event_t *event, void *opaque);
    void restart();
    void start();
    void finish(bool ended);
    void stopPlayer();
    QString cacheKey() const;

    QUrl m_source;
    bool m_enabled = false;
    QByteArray m_peaks;
    int m_revision = 0;
    QString m_wavFile;
    QString m_peaksFile;
    quint64 m_generation = 0;
    libvlc_instance_t *m_instance = nullptr;   // created on first use
    libvlc_media_player_t *m_player = nullptr;
    QTimer m_timeout;
};
