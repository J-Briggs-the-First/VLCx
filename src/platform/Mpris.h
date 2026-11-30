#pragma once

// Mpris - VLCx on the Linux desktop bus (D-Bus).
//
// 1. MPRIS 2 (org.mpris.MediaPlayer2 and .Player at /org/mpris/MediaPlayer2, service
//    org.mpris.MediaPlayer2.vlcx): what GNOME's media panel, KDE, the lock screen, media keys,
//    Bluetooth headsets and `playerctl` use. Play, pause, stop, next, previous, seek, position, volume,
//    shuffle, repeat (loop), rate, open a URI, raise, quit; metadata (title, artist, album, length,
//    cover, URL). Changes are announced with PropertiesChanged, seeks with Seeked.
// 2. org.vlcx.VLCx (same object): VLCx's own commands: VolumeUp, VolumeDown, ToggleMute,
//    Jump(seconds), Bookmark, ToggleFullscreen, Screenshot, and Info() with what's playing.
//    `vlcx --remote <command>` calls these from a terminal.
//
// 3. One player at a time (`exclusive`, Settings → General → Desktop, on by default): when VLCx starts
//    playing it asks every other MPRIS player on the desktop (Spotify, a browser, …) to pause, and when
//    another one starts playing, VLCx pauses. Two songs never play over each other.
//
// Linux only (VLCX_HAVE_DBUS, CMake option VLCX_DBUS). On Windows and Android the element still exists so
// Main.qml is the same everywhere, but it does nothing: `registered` stays false.
//
// Created from QML (Main.qml) with the player; commands that need the window (fullscreen, raise,
// screenshot, bookmark) are signals Main.qml answers.

#if VLCX_HAVE_DBUS
#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#endif
#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "engine/VlcPlayer.h"

class Mpris : public QObject, public QQmlParserStatus {
    Q_OBJECT
    QML_ELEMENT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(VlcPlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool registered READ registered NOTIFY registeredChanged)
    Q_PROPERTY(QString artUrl READ artUrl WRITE setArtUrl NOTIFY artUrlChanged)   // cover when the file has none
    Q_PROPERTY(bool fullscreen READ fullscreen WRITE setFullscreen NOTIFY fullscreenChanged)
    Q_PROPERTY(bool exclusive READ exclusive WRITE setExclusive NOTIFY exclusiveChanged)

public:
    explicit Mpris(QObject *parent = nullptr);
    ~Mpris() override;

    VlcPlayer *player() const { return m_player; }
    void setPlayer(VlcPlayer *p);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    bool registered() const { return !m_service.isEmpty(); }
    QString artUrl() const { return m_artUrl; }
    void setArtUrl(const QString &url);
    bool fullscreen() const { return m_fullscreen; }
    void setFullscreen(bool on);
    QString serviceName() const { return m_service; }
    bool exclusive() const { return m_exclusive; }
    void setExclusive(bool on);

    // Asks every other MPRIS player on the session bus to pause (asynchronous; returns how many were asked).
    Q_INVOKABLE int pauseOtherPlayers();

    void classBegin() override {}
    void componentComplete() override;

    // What the adaptors read and do (also used by tests).
    Q_INVOKABLE QVariantMap metadata() const;
    QString playbackStatus() const;
    QString loopStatus() const;
    void setLoopStatus(const QString &s);
    QVariantMap info() const;

    static constexpr const char *kPath = "/org/mpris/MediaPlayer2";
    static constexpr const char *kService = "org.mpris.MediaPlayer2.vlcx";

signals:
    void playerChanged();
    void enabledChanged();
    void registeredChanged();
    void artUrlChanged();
    void fullscreenChanged();
    void exclusiveChanged();
    void pausedForOtherPlayer(const QString &name);   // VLCx paused because another player started
    // For Main.qml: things that need the window.
    void raiseRequested();
    void quitRequested();
    void fullscreenRequested(bool on);
    void commandRequested(const QString &command);   // "bookmark" | "screenshot" | "volume-up" | "volume-down" | "mute"

private:
    void registerService();
    void unregisterService();
    void announce(const QString &interface, const QVariantMap &changed);
    void connectPlayer();
    void watchOtherPlayers(bool on);
#if VLCX_HAVE_DBUS
private slots:
    void otherPlayerChanged(const QDBusMessage &message);
#endif
private:

    QPointer<VlcPlayer> m_player;
    bool m_enabled = true;
    bool m_complete = false;
    QString m_service;
    QString m_artUrl;
    bool m_fullscreen = false;
    bool m_exclusive = true;
    bool m_watching = false;
    QVariantMap m_lastMeta;
};

#if VLCX_HAVE_DBUS
// org.mpris.MediaPlayer2
class MprisRootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit)
    Q_PROPERTY(bool CanRaise READ canRaise)
    Q_PROPERTY(bool CanSetFullscreen READ canSetFullscreen)
    Q_PROPERTY(bool Fullscreen READ fullscreen WRITE setFullscreen)
    Q_PROPERTY(bool HasTrackList READ hasTrackList)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes)
public:
    explicit MprisRootAdaptor(Mpris *m);
    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool canSetFullscreen() const { return true; }
    bool fullscreen() const;
    void setFullscreen(bool on);
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("VLCx"); }
    QString desktopEntry() const { return QStringLiteral("org.vlcx.VLCx"); }
    QStringList supportedUriSchemes() const;
    QStringList supportedMimeTypes() const;
public slots:
    void Raise();
    void Quit();
private:
    Mpris *m;
};

// org.mpris.MediaPlayer2.Player
class MprisPlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus WRITE setLoopStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate)
    Q_PROPERTY(double MaximumRate READ maximumRate)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl)
public:
    explicit MprisPlayerAdaptor(Mpris *m);
    QString playbackStatus() const { return m->playbackStatus(); }
    QString loopStatus() const { return m->loopStatus(); }
    void setLoopStatus(const QString &s) { m->setLoopStatus(s); }
    double rate() const;
    void setRate(double r);
    bool shuffle() const;
    void setShuffle(bool on);
    QVariantMap metadata() const { return m->metadata(); }
    double volume() const;
    void setVolume(double v);
    qlonglong position() const;
    double minimumRate() const { return 0.25; }
    double maximumRate() const { return 4.0; }
    bool canGoNext() const;
    bool canGoPrevious() const;
    bool canPlay() const;
    bool canPause() const { return canPlay(); }
    bool canSeek() const;
    bool canControl() const { return true; }
public slots:
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong offsetUs);
    void SetPosition(const QDBusObjectPath &trackId, qlonglong positionUs);
    void OpenUri(const QString &uri);
signals:
    void Seeked(qlonglong positionUs);
private:
    Mpris *m;
};

// org.vlcx.VLCx: VLCx's own commands
class VlcxAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.vlcx.VLCx")
public:
    explicit VlcxAdaptor(Mpris *m);
public slots:
    void VolumeUp();
    void VolumeDown();
    void ToggleMute();
    void Jump(int seconds);
    void Bookmark();
    void ToggleFullscreen();
    void Screenshot();
    QVariantMap Info() const;
private:
    Mpris *m;
};
#endif // VLCX_HAVE_DBUS
