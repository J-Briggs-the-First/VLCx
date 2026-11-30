#pragma once

// VlcPlayer - the only bridge between QML and libVLC playback (guardrails/05-architecture.md, rule 1).
// libVLC events arrive on VLC threads and are forwarded to the GUI thread with queued invocations.

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QHash>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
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
    // Stopped (not just paused): after Stop, until something plays again. The desktop's controls show it.
    Q_PROPERTY(bool stopped READ stopped NOTIFY playingChanged)
    Q_PROPERTY(qint64 time READ time NOTIFY timeChanged)
    Q_PROPERTY(qint64 length READ length NOTIFY lengthChanged)
    Q_PROPERTY(double position READ position NOTIFY timeChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(int maxVolume READ maxVolume CONSTANT)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString title READ title NOTIFY mediaChanged)
    Q_PROPERTY(QString folderName READ folderName NOTIFY mediaChanged)
    Q_PROPERTY(QUrl currentUrl READ currentUrl NOTIFY mediaChanged)
    // Tags of what is playing, for the now-playing view (brief §6: music "with a massive cover art").
    // nowPlaying is a radio station's current song (ICY metadata). artworkUrl is a local file or empty.
    Q_PROPERTY(QVariantMap metadata READ metadata NOTIFY metadataChanged)
    Q_PROPERTY(int queueIndex READ queueIndex NOTIFY navigationChanged)
    Q_PROPERTY(int queueCount READ queueCount NOTIFY queueChanged)
    Q_PROPERTY(bool canPrevious READ canPrevious NOTIFY navigationChanged)
    Q_PROPERTY(bool canNext READ canNext NOTIFY navigationChanged)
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
    // Repeat: "off" | "all" (the playlist / queue) | "album" (the playing song's album) | "one" (the song)
    Q_PROPERTY(QString loopMode READ loopMode WRITE setLoopMode NOTIFY playlistModeChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY playlistModeChanged)
    Q_PROPERTY(int stereoMode READ stereoMode WRITE setStereoMode NOTIFY stereoModeChanged)    // libvlc_audio_output_channel_t
    Q_PROPERTY(QVariantList recentMedia READ recentMedia NOTIFY recentMediaChanged)          // [{ url, name }]

    // ---- Media sidebar (brief §5) ----
    // Preferred track languages: an ISO 639 code ("eng", "fr") or a name ("English"). Applied once per item.
    // "none" for subtitles means "start with subtitles off". Empty = libVLC's choice.
    Q_PROPERTY(QString preferredAudioLanguage READ preferredAudioLanguage WRITE setPreferredAudioLanguage NOTIFY languagesChanged)
    Q_PROPERTY(QString preferredSubtitleLanguage READ preferredSubtitleLanguage WRITE setPreferredSubtitleLanguage NOTIFY languagesChanged)
    // Sleep timer: seconds left, 0 = off, -1 = "at the end of this item".
    Q_PROPERTY(int sleepRemaining READ sleepRemaining NOTIFY sleepTimerChanged)
    // A→B loop points in ms, -1 = unset.
    Q_PROPERTY(qint64 loopA READ loopA NOTIFY abLoopChanged)
    Q_PROPERTY(qint64 loopB READ loopB NOTIFY abLoopChanged)
    // Equalizer: 10 bands in dB (-20..20), preamp in dB, preset index or -1 for custom.
    Q_PROPERTY(bool equalizerEnabled READ equalizerEnabled WRITE setEqualizerEnabled NOTIFY equalizerChanged)
    Q_PROPERTY(QVariantList equalizerBands READ equalizerBands NOTIFY equalizerChanged)
    Q_PROPERTY(double equalizerPreamp READ equalizerPreamp WRITE setEqualizerPreamp NOTIFY equalizerChanged)
    Q_PROPERTY(int equalizerPreset READ equalizerPreset NOTIFY equalizerChanged)
    // Picture adjustments (VLC's adjust filter): brightness/contrast 0..2, saturation 0..3, hue -180..180, gamma 0.01..10.
    Q_PROPERTY(QVariantMap adjust READ adjust NOTIFY adjustChanged)
    Q_PROPERTY(QString deinterlace READ deinterlace WRITE setDeinterlace NOTIFY deinterlaceChanged) // "" = off
    // Subtitle text style. Applying it restarts the engine and keeps position and tracks.
    Q_PROPERTY(QVariantMap subtitleStyle READ subtitleStyle NOTIFY subtitleStyleChanged)

    // ---- Settings (phase 5) ----
    // libVLC options needing an engine restart (normalisation, subtitle auto-loading…); setting new
    // ones restarts the engine in place, keeping position and tracks.
    Q_PROPERTY(QStringList engineOptions READ engineOptions WRITE setEngineOptions NOTIFY engineOptionsChanged)
    // Options added to every item opened (":network-caching=…").
    Q_PROPERTY(QStringList mediaOptions READ mediaOptions WRITE setMediaOptions NOTIFY mediaOptionsChanged)
    Q_PROPERTY(bool autoAdvance READ autoAdvance WRITE setAutoAdvance NOTIFY autoAdvanceChanged)
    // Opening one local file also queues the playable files beside it (top level only, natural order),
    // starting at that file: "off" | "sameKind" (videos with videos, music with music) | "all".
    Q_PROPERTY(QString folderQueue READ folderQueue WRITE setFolderQueue NOTIFY folderQueueChanged)
    Q_PROPERTY(bool rememberRecent READ rememberRecentEnabled WRITE setRememberRecent NOTIFY rememberRecentChanged)
    // Log file for the playback engine ("" = no log); level: "errors" | "warnings" | "everything".
    Q_PROPERTY(QString logFile READ logFile WRITE setLogFile NOTIFY logChanged)
    Q_PROPERTY(QString logLevel READ logLevel WRITE setLogLevel NOTIFY logChanged)

    // ---- Chapters and subtitle files (phase 6, brief §5 and §8) ----
    // Chapters of the current item: [{ index, name, time, duration }] (ms). `chapter` is the one playing, -1 if none.
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int chapter READ chapter NOTIFY chapterChanged)
    // Subtitle files for this item: ones next to it with a matching name, plus any added: [{ url, name }].
    // The subtitle timeline reads its lines from these (libVLC 3 can't hand out embedded subtitle lines).
    Q_PROPERTY(QVariantList subtitleFiles READ subtitleFiles NOTIFY subtitleFilesChanged)

public:
    explicit VlcPlayer(QObject *parent = nullptr);
    ~VlcPlayer() override;

    bool ready() const { return m_player != nullptr; }
    bool hasMedia() const { return m_index >= 0; }
    bool playing() const { return m_playing; }
    bool stopped() const { return m_stopped; }
    qint64 time() const { return m_time; }
    qint64 length() const { return m_length; }
    double position() const { return m_length > 0 ? double(m_time) / double(m_length) : 0.0; }
    int volume() const { return m_volume; }
    int maxVolume() const { return 125; } // VLC's Qt interface also tops out at 125 %
    bool muted() const { return m_muted; }
    QString title() const;
    QString folderName() const;
    QUrl currentUrl() const { return m_index >= 0 ? m_queue.at(m_index).url : QUrl(); }
    QVariantMap metadata() const { return m_meta; }
    int queueIndex() const { return m_index; }
    int queueCount() const { return int(m_queue.size()); }
    bool canPrevious() const;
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

    QString preferredAudioLanguage() const { return m_prefAudioLang; }
    void setPreferredAudioLanguage(const QString &lang);
    QString preferredSubtitleLanguage() const { return m_prefSubLang; }
    void setPreferredSubtitleLanguage(const QString &lang);
    int sleepRemaining() const;
    qint64 loopA() const { return m_loopA; }
    qint64 loopB() const { return m_loopB; }
    bool equalizerEnabled() const { return m_eqEnabled; }
    void setEqualizerEnabled(bool on);
    QVariantList equalizerBands() const;
    double equalizerPreamp() const { return m_eqPreamp; }
    void setEqualizerPreamp(double db);
    int equalizerPreset() const { return m_eqPreset; }
    QVariantMap adjust() const;
    QString deinterlace() const { return m_deinterlace; }
    void setDeinterlace(const QString &mode);
    QVariantMap subtitleStyle() const { return m_subStyle; }

    QStringList engineOptions() const { return m_engineOptions; }
    void setEngineOptions(const QStringList &options);
    QStringList mediaOptions() const { return m_mediaOptions; }
    void setMediaOptions(const QStringList &options);
    bool autoAdvance() const { return m_autoAdvance; }
    void setAutoAdvance(bool on);
    QString folderQueue() const { return m_folderQueue; }
    void setFolderQueue(const QString &mode);
    // The files openUrls() queues for one file (exposed for tests): the file's folder, not its
    // subfolders, in natural order; *index is the file's place. Just the file when there's nothing to add.
    static QList<QUrl> folderSiblings(const QUrl &file, const QString &mode, int *index);
    bool rememberRecentEnabled() const { return m_rememberRecent; }
    void setRememberRecent(bool on);
    QString logFile() const { return m_logFile; }
    void setLogFile(const QString &path);
    QString logLevel() const { return m_logLevel; }
    void setLogLevel(const QString &level);
    QVariantList chapters() const { return m_chapters; }
    int chapter() const { return m_chapter; }
    QVariantList subtitleFiles() const { return m_subtitleFiles; }

    // Matching rule for preferred languages, exposed for tests: code ("eng"/"en"), or name inside the label.
    static bool languageMatches(const QString &preferred, const QString &trackLanguage, const QString &trackName);
    // libVLC options for a subtitle style map (see setSubtitleStyle), exposed for tests.
    static QStringList styleArguments(const QVariantMap &style);

    // For VideoSurface only (same engine folder); never exposed to QML.
    libvlc_media_player_t *handle() const { return m_player; }

public slots:
    // Replaces the queue with these items and plays the first one.
    void openUrls(const QList<QUrl> &urls);
    void openUrl(const QUrl &url) { openUrls({ url }); }
    // Replaces the queue with these items and plays the one at `start` (library: play an episode, queue its season).
    void playList(const QList<QUrl> &urls, int start);
    // Opens one item with a display title and libVLC media options (capture devices, network tweaks).
    void openWithOptions(const QUrl &url, const QString &title, const QStringList &options);
    void enqueue(const QList<QUrl> &urls);
    // Inserts right after the current item ("Play next").
    void playNext(const QList<QUrl> &urls);
    // Queue editing for the queue panel. The current item can be moved but not removed.
    void moveQueueItem(int from, int to);
    bool removeQueueItem(int index);
    void clearQueue(); // keeps the current item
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
    // Audio and video filters in this computer's libVLC (Settings → Extensions): [{ name, label, kind }]
    Q_INVOKABLE QVariantList availableModules() const;
    // Snapshot of the queue: [{ url, title }]
    Q_INVOKABLE QVariantList queueItems() const;

    // Sleep timer: minutes > 0 pauses after that long; -1 pauses at the end of the current item; 0 cancels.
    Q_INVOKABLE void setSleepTimer(int minutes);
    Q_INVOKABLE void setSleepTimerSeconds(int seconds); // finer control, used by tests
    // A→B loop like VLC: first call sets A, second sets B, third clears. Returns "a", "ab" or "".
    Q_INVOKABLE QString toggleAbLoop();
    Q_INVOKABLE void clearAbLoop();

    Q_INVOKABLE QVariantList equalizerPresets() const;      // [{ index, name, bands: [dB…], preamp }]
    Q_INVOKABLE QVariantList equalizerFrequencies() const;  // Hz for each band
    Q_INVOKABLE void setEqualizerPreset(int index);
    // Albums of the queue's items, in queue order (the library passes them when it plays a list), for
    // "repeat album". Items without one learn it from their tags when they play.
    Q_INVOKABLE void setQueueAlbums(const QStringList &albums);
    Q_INVOKABLE void setEqualizerBand(int band, double db);

    Q_INVOKABLE void setAdjust(const QString &name, double value); // "brightness", "contrast", "saturation", "hue", "gamma"
    Q_INVOKABLE void resetAdjust();
    Q_INVOKABLE QStringList deinterlaceModes() const;

    // Media information for the sidebar: [{ section, label, value }]
    Q_INVOKABLE QVariantList mediaInfo() const;

    // Keys: size ("auto" | "smaller" | "small" | "normal" | "large" | "larger"), fontSize (px, 0 = relative),
    // color / outlineColor / backgroundColor ("#RRGGBB"), outline ("none"|"thin"|"normal"|"thick"),
    // backgroundOpacity (0..255), bold (bool), font (family), margin (px from the bottom).
    Q_INVOKABLE void setSubtitleStyle(const QVariantMap &style);

    // Everything a preset stores, and applying it back (brief §5 "presets per show").
    Q_INVOKABLE QVariantMap captureSettings() const;
    Q_INVOKABLE void applySettings(const QVariantMap &settings);

    // Chapters (VLC hotkeys Shift+N / Shift+P). The step functions return the new chapter's name for the OSD.
    Q_INVOKABLE void setChapter(int index);
    Q_INVOKABLE QString nextChapter();
    Q_INVOKABLE QString previousChapter();
    // Subtitle files next to a media file whose names start like it ("Film.srt", "Film.en.ass"), exposed for tests.
    static QStringList siblingSubtitleFiles(const QString &mediaFile);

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
    // "video", "audio" or "" from the file extension.
    Q_INVOKABLE static QString mediaKind(const QString &fileName);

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
    void navigationChanged();   // queueIndex, canNext, canPrevious
    void queueReplaced();       // something new was opened (not an edit, not advancing)
    void metadataChanged();
    void tracksChanged();
    void audioDevicesChanged();
    void delaysChanged();
    void rateChanged();
    void playlistModeChanged();
    void stereoModeChanged();
    void recentMediaChanged();
    void languagesChanged();
    void sleepTimerChanged();
    void sleepTimerFired();
    void abLoopChanged();
    void equalizerChanged();
    void adjustChanged();
    void deinterlaceChanged();
    void subtitleStyleChanged();
    void engineOptionsChanged();
    void mediaOptionsChanged();
    void autoAdvanceChanged();
    void folderQueueChanged();
    void rememberRecentChanged();
    void logChanged();
    void chaptersChanged();
    void chapterChanged();
    void subtitleFilesChanged();
    // The libVLC instance was replaced (subtitle style). VideoSurface re-attaches on this.
    void engineRestarted();

private:
    static void handleEvent(const libvlc_event_t *event, void *opaque);
    void attachEvents();
    void setPlaying(bool playing);
    void setError(const QString &error);
    void applyAudioState();
    bool expandSubitems();
    void watchMedia();           // follow the current media's tag changes
    void refreshMetadata();
    static void handleMediaEvent(const libvlc_event_t *event, void *opaque);
    bool createEngine();
    void destroyEngine();
    void restartEngine();
    void applyEngineState();     // equalizer, adjust, deinterlace, rate: after (re)start and on Playing
    void applyEqualizer();
    void applyAdjust();
    void applyPreferredTracks();
    void applyDelays();
    void startLog();
    void cancelRestore();        // new media replaces whatever an engine restart was restoring
    void rememberRecent(const QUrl &url, const QString &name);
    void refreshChapters();
    void updateChapter();
    void resetMarks();           // new item: no chapters yet, its sibling subtitle files
    int nextIndex() const;

    libvlc_instance_t *m_instance = nullptr;
    libvlc_media_player_t *m_player = nullptr;

    struct QueueEntry {
        QUrl url;
        QString title;        // from a playlist (#EXTINF) or a dialog; empty = use the file name
        QStringList options;  // per-item libVLC options, e.g. ":input-slave=pulse://"
        QString album;        // for "repeat album": from the library (setQueueAlbums) or the song's tags
    };
    // Shuffle: a real permutation of the queue (Fisher-Yates). Every item plays once before any repeats;
    // Previous walks back through what played. Rebuilt when the queue changes.
    mutable QVector<int> m_order;
    mutable int m_orderPos = -1;
    void ensureOrder() const;
    void reshuffleFrom(int first) const;   // a new permutation that starts with `first`
    QString albumOf(int index) const;
    QList<QueueEntry> m_queue;
    int m_index = -1;
    bool m_playing = false;
    bool m_stopped = false;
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
    struct libvlc_media_t *m_watchedMedia = nullptr;
    QVariantMap m_meta;

    QString m_prefAudioLang;
    QString m_prefSubLang;
    bool m_audioLangPending = false;   // preferred language still to apply for this item
    bool m_subLangPending = false;
    QHash<int, QString> m_trackLanguages; // ES id → ISO 639 code, for preferred-language matching

    QTimer m_sleepTimer;               // single shot: pause when it fires
    QTimer m_sleepTick;                // 1 s: refreshes sleepRemaining
    bool m_sleepAtEnd = false;

    qint64 m_loopA = -1;
    qint64 m_loopB = -1;

    bool m_eqEnabled = false;
    QVector<double> m_eqBands;         // dB
    double m_eqPreamp = 0;
    int m_eqPreset = -1;

    bool m_adjustEnabled = false;
    double m_brightness = 1.0, m_contrast = 1.0, m_saturation = 1.0, m_hue = 0.0, m_gamma = 1.0;
    QString m_deinterlace;

    QVariantMap m_subStyle;
    QStringList m_engineOptions;
    QStringList m_mediaOptions;
    bool m_autoAdvance = true;
    QString m_folderQueue = QStringLiteral("off");   // Main binds Settings → Playback (default "sameKind")
    bool m_rememberRecent = true;
    QString m_logFile;
    QString m_logLevel = QStringLiteral("errors");
    QVariantList m_chapters;
    int m_chapter = -1;
    QVariantList m_subtitleFiles;
    struct LogSink *m_log = nullptr;   // engine log file, written from libVLC threads
    // Restoring after an engine restart
    bool m_restoring = false;
    qint64 m_restoreTime = 0;
    int m_restoreAudio = -1;
    int m_restoreSub = -2;             // -2 = nothing to restore
    bool m_restorePaused = false;
    int m_restoreIndex = -1;
};
