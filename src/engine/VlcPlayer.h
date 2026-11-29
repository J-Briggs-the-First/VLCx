#pragma once

// VlcPlayer - the only bridge between QML and libVLC playback (guardrails/05-architecture.md, rule 1).
// libVLC events arrive on VLC threads and are forwarded to the GUI thread with queued invocations.

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QHash>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

struct libvlc_instance_t;
struct libvlc_media_player_t;
struct libvlc_event_t;

class VlcPlayer : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("VlcPlayer is created by the application and passed to Main.qml")

    Q_PROPERTY(bool ready READ ready CONSTANT)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY mediaChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(qint64 time READ time NOTIFY timeChanged)
    Q_PROPERTY(qint64 length READ length NOTIFY lengthChanged)
    Q_PROPERTY(double position READ position NOTIFY timeChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(int maxVolume READ maxVolume CONSTANT)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString title READ title NOTIFY mediaChanged)
    Q_PROPERTY(QString folderName READ folderName NOTIFY mediaChanged)
    Q_PROPERTY(QUrl currentUrl READ currentUrl NOTIFY mediaChanged)
    Q_PROPERTY(int queueIndex READ queueIndex NOTIFY mediaChanged)
    Q_PROPERTY(int queueCount READ queueCount NOTIFY queueChanged)
    Q_PROPERTY(bool canPrevious READ canPrevious NOTIFY mediaChanged)
    Q_PROPERTY(bool canNext READ canNext NOTIFY mediaChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)

    // Tracks (brief §3). Each list holds { id: int, name: string }; id -1 means "Off".
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList videoTracks READ videoTracks NOTIFY tracksChanged)
    Q_PROPERTY(int audioTrack READ audioTrack WRITE setAudioTrack NOTIFY tracksChanged)
    Q_PROPERTY(int subtitleTrack READ subtitleTrack WRITE setSubtitleTrack NOTIFY tracksChanged)
    Q_PROPERTY(int videoTrack READ videoTrack WRITE setVideoTrack NOTIFY tracksChanged)

    // Audio output devices: { id: string, name: string }. An empty id is the system default.
    Q_PROPERTY(QVariantList audioDevices READ audioDevices NOTIFY audioDevicesChanged)
    Q_PROPERTY(QString audioDevice READ audioDevice WRITE setAudioDevice NOTIFY audioDevicesChanged)

    // Synchronisation, in milliseconds (positive = later). Reset for each new item, like VLC.
    Q_PROPERTY(qint64 subtitleDelay READ subtitleDelay WRITE setSubtitleDelay NOTIFY delaysChanged)
    Q_PROPERTY(qint64 audioDelay READ audioDelay WRITE setAudioDelay NOTIFY delaysChanged)

    // Playback (right-click → Playback / Playlist / Audio, brief §3)
    Q_PROPERTY(double rate READ rate WRITE setRate NOTIFY rateChanged)
    Q_PROPERTY(QString loopMode READ loopMode WRITE setLoopMode NOTIFY playlistModeChanged) // "off" | "all" | "one"
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY playlistModeChanged)
    Q_PROPERTY(int stereoMode READ stereoMode WRITE setStereoMode NOTIFY stereoModeChanged)    // libvlc_audio_output_channel_t
    Q_PROPERTY(QVariantList recentMedia READ recentMedia NOTIFY recentMediaChanged)          // [{ url, name }]

public:
    explicit VlcPlayer(QObject *parent = nullptr);
    ~VlcPlayer() override;

    bool ready() const { return m_player != nullptr; }
    bool hasMedia() const { return m_index >= 0; }
    bool playing() const { return m_playing; }
    qint64 time() const { return m_time; }
    qint64 length() const { return m_length; }
    double position() const { return m_length > 0 ? double(m_time) / double(m_length) : 0.0; }
    int volume() const { return m_volume; }
    int maxVolume() const { return 125; } // VLC's Qt interface also tops out at 125 %
    bool muted() const { return m_muted; }
    QString title() const;
    QString folderName() const;
    QUrl currentUrl() const { return m_index >= 0 ? m_queue.at(m_index).url : QUrl(); }
    int queueIndex() const { return m_index; }
    int queueCount() const { return int(m_queue.size()); }
    bool canPrevious() const { return m_index > 0 || (m_loopMode == QLatin1String("all") && m_queue.size() > 1); }
    bool canNext() const { return nextIndex() >= 0; }
    QString errorString() const { return m_error; }

    void setVolume(int volume);
    void setMuted(bool muted);

    QVariantList audioTracks() const { return m_audioTracks; }
    QVariantList subtitleTracks() const { return m_subtitleTracks; }
    QVariantList videoTracks() const { return m_videoTracks; }
    int audioTrack() const { return m_audioTrack; }
    int subtitleTrack() const { return m_subtitleTrack; }
    int videoTrack() const { return m_videoTrack; }
    void setAudioTrack(int id);
    void setSubtitleTrack(int id);
    void setVideoTrack(int id);

    QVariantList audioDevices() const { return m_audioDevices; }
    QString audioDevice() const { return m_audioDevice; }
    void setAudioDevice(const QString &id);

    qint64 subtitleDelay() const { return m_subtitleDelay; }
    qint64 audioDelay() const { return m_audioDelay; }
    void setSubtitleDelay(qint64 ms);
    void setAudioDelay(qint64 ms);

    double rate() const { return m_rate; }
    void setRate(double rate);
    QString loopMode() const { return m_loopMode; }
    void setLoopMode(const QString &mode);
    bool shuffle() const { return m_shuffle; }
    void setShuffle(bool shuffle);
    int stereoMode() const { return m_stereoMode; }
    void setStereoMode(int mode);
    QVariantList recentMedia() const;

    // Playback speeds offered by the menus and the + / - hotkeys (VLC-like steps).
    static const QList<double> &rateSteps();

    // For VideoSurface only (same engine folder); never exposed to QML.
    libvlc_media_player_t *handle() const { return m_player; }

public slots:
    // Replaces the queue with these items and plays the first one.
    void openUrls(const QList<QUrl> &urls);
    void openUrl(const QUrl &url) { openUrls({ url }); }
    // Opens one item with a display title and libVLC media options (capture devices, network tweaks).
    void openWithOptions(const QUrl &url, const QString &title, const QStringList &options);
    void enqueue(const QList<QUrl> &urls);
    void playIndex(int index);
    void play();
    void pause();
    void togglePause();
    void stop();
    void next();
    void previous();
    void seek(double position);        // 0.0 - 1.0
    void jump(qint64 deltaMs);          // relative seek
    void changeVolume(int delta);
    void refreshTracks();
    void refreshAudioDevices();
    void clearRecent();

public:
    Q_INVOKABLE static QString formatTime(qint64 ms);

    // Hotkeys B / V: select the next track and return its name for the OSD ("" if there is nothing to cycle).
    Q_INVOKABLE QString cycleAudioTrack();
    Q_INVOKABLE QString cycleSubtitleTrack();
    // Loads an external subtitle file into the current item and selects it.
    Q_INVOKABLE bool addSubtitleFile(const QUrl &url);
    // Name of the selected track in a list, for the OSD.
    Q_INVOKABLE QString trackName(const QVariantList &tracks, int id) const;

    // Hotkeys + / - / = : step the speed and return the new rate.
    Q_INVOKABLE double faster();
    Q_INVOKABLE double slower();
    Q_INVOKABLE QList<double> speeds() const { return rateSteps(); }
    // Hotkey L: off → all → one → off. Returns the new mode.
    Q_INVOKABLE QString cycleLoopMode();
    // Queues every media file in a folder (recursively, natural order) and plays the first. Returns the count.
    Q_INVOKABLE int openFolder(const QUrl &folder);
    // True if the file name looks like audio or video VLCx can open from a folder scan.
    Q_INVOKABLE static bool isMediaFile(const QString &fileName);

signals:
    void mediaChanged();
    void queueChanged();
    void playingChanged();
    void timeChanged();
    void lengthChanged();
    void volumeChanged();
    void mutedChanged();
    void errorStringChanged();
    void endReached();
    void tracksChanged();
    void audioDevicesChanged();
    void delaysChanged();
    void rateChanged();
    void playlistModeChanged();
    void stereoModeChanged();
    void recentMediaChanged();

private:
    static void handleEvent(const libvlc_event_t *event, void *opaque);
    void attachEvents();
    void setPlaying(bool playing);
    void setError(const QString &error);
    void applyAudioState();
    bool expandSubitems();
    void rememberRecent(const QUrl &url, const QString &name);
    int nextIndex() const;

    libvlc_instance_t *m_instance = nullptr;
    libvlc_media_player_t *m_player = nullptr;

    struct QueueEntry {
        QUrl url;
        QString title;        // from a playlist (#EXTINF) or a dialog; empty = use the file name
        QStringList options;  // per-item libVLC options, e.g. ":input-slave=pulse://"
    };
    QList<QueueEntry> m_queue;
    int m_index = -1;
    bool m_playing = false;
    qint64 m_time = 0;
    qint64 m_length = 0;
    int m_volume = 100;
    bool m_muted = false;
    QString m_error;

    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    QVariantList m_videoTracks;
    int m_audioTrack = -1;
    int m_subtitleTrack = -1;
    int m_videoTrack = -1;
    QVariantList m_audioDevices;
    QString m_audioDevice;
    qint64 m_subtitleDelay = 0;
    qint64 m_audioDelay = 0;

    double m_rate = 1.0;
    QString m_loopMode = QStringLiteral("off");
    bool m_shuffle = false;
    int m_stereoMode = 0;          // 0 = leave libVLC's choice
    QStringList m_recent;          // most recent first, stored as "url\tname"
};
