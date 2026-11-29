#pragma once

// MediaConverter - "Convert / Save" and "Stream" (brief §7), each in its own focused dialog.
// Uses a separate libVLC instance with stream output (sout), so a conversion never disturbs playback.

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

struct libvlc_instance_t;
struct libvlc_media_player_t;
struct libvlc_event_t;

class MediaConverter : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)          // "" | "convert" | "stream"
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged) // 0..1, convert only
    Q_PROPERTY(QString errorString READ errorString NOTIFY stateChanged)
    Q_PROPERTY(QString output READ output NOTIFY stateChanged)       // file path or stream URL

public:
    explicit MediaConverter(QObject *parent = nullptr);
    ~MediaConverter() override;

    bool running() const { return m_running; }
    QString mode() const { return m_mode; }
    double progress() const { return m_progress; }
    QString errorString() const { return m_error; }
    QString output() const { return m_output; }

    // Conversion profiles: [{ id, name, extension, audioOnly }]
    Q_INVOKABLE QVariantList profiles() const;
    Q_INVOKABLE QString extensionFor(const QString &profileId) const;

    Q_INVOKABLE bool startConvert(const QUrl &source, const QString &profileId, const QUrl &destination);
    // HTTP stream (MPEG-TS). With transcode=false the original streams are sent unchanged.
    Q_INVOKABLE bool startStream(const QUrl &source, int port, bool transcode, const QString &host);
    Q_INVOKABLE void stop();

    // The sout chain for a profile, exposed for tests. Empty if the profile or path is invalid.
    static QString convertChain(const QString &profileId, const QString &destinationPath);
    static QString streamChain(int port, bool transcode);

signals:
    void stateChanged();
    void progressChanged();
    void finished(bool ok);

private:
    static void handleEvent(const libvlc_event_t *event, void *opaque);
    bool start(const QUrl &source, const QString &chain, bool audioOnly, const QString &mode, const QString &output);
    void finish(bool ok, const QString &error);
    void releasePlayer();

    libvlc_instance_t *m_instance = nullptr;
    libvlc_media_player_t *m_player = nullptr;
    bool m_running = false;
    QString m_mode;
    double m_progress = 0;
    QString m_error;
    QString m_output;
};
