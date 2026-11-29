#pragma once

// Thumbnailer - library artwork with VLC's own engine (libVLC 3 has no thumbnailer API).
// Video: parse for the duration, open a quarter of the way in with audio off, grab the first frame
// through vmem callbacks scaled to 320 px wide, save it as JPEG.
// Audio: parse with local art fetching and read the cover path, title, artist and album.
// One job at a time on its own libVLC instance, with a timeout, so playback is never disturbed.

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QTimer>
#include <QVariantMap>

#include <optional>

struct libvlc_instance_t;
struct libvlc_media_player_t;
struct libvlc_media_t;
struct libvlc_event_t;

class Thumbnailer : public QObject {
    Q_OBJECT

public:
    explicit Thumbnailer(QObject *parent = nullptr);
    ~Thumbnailer() override;

    // kind: "video" or "audio". outFile: where a video frame is written (ignored for audio).
    void request(const QString &path, const QString &kind, const QString &outFile);
    bool busy() const { return m_current.has_value() || !m_queue.isEmpty(); }
    int timeoutMs() const { return m_timeout.interval(); }
    void setTimeoutMs(int ms) { m_timeout.setInterval(ms); }

signals:
    // image: the JPEG written for video, the cover file for audio, "" when none.
    // meta: durationMs, and for audio title / artist / album / albumArtist / genre / track / year when tagged.
    void finished(const QString &path, const QString &image, const QVariantMap &meta);

private:
    struct Job { QString path, kind, outFile; };

    static void onMediaEvent(const libvlc_event_t *event, void *opaque);
    static unsigned formatCallback(void **opaque, char *chroma, unsigned *width, unsigned *height,
                                   unsigned *pitches, unsigned *lines);
    static void *lockCallback(void *opaque, void **planes);
    static void displayCallback(void *opaque, void *picture);

    void startNext();
    void onParsed();
    void onFrame(const QImage &frame);
    void finish(const QString &image);
    void cleanup();

    libvlc_instance_t *m_instance = nullptr;
    libvlc_media_t *m_media = nullptr;
    libvlc_media_player_t *m_player = nullptr;
    QQueue<Job> m_queue;
    std::optional<Job> m_current;
    QVariantMap m_meta;
    QTimer m_timeout;
    quint64 m_generation = 0;  // ignores late callbacks from a job that already ended

    QMutex m_mutex;            // guards the frame buffer
    QImage m_buffer;
    bool m_captured = false;
    double m_aspect = 0;       // display aspect of the video track, from parsing (decoder sizes are padded)
};
