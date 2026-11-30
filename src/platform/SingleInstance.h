#pragma once

// SingleInstance - one VLCx window per desktop session.
//
// The first VLCx takes the D-Bus name org.vlcx.VLCx and answers org.vlcx.VLCx.Instance at /org/vlcx/VLCx.
// Starting VLCx again (from the menu, "Open with", or `vlcx song.mp3` in a terminal) hands the files to
// that window, which plays them and comes to the front, and the new process exits. Without this, each
// launch was a second player and their songs played over each other.
//
// `vlcx --new-instance` starts a separate one anyway; UI scripts and screenshots (--ui-script, --grab)
// never hand over.

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>

class QWindow;
class VlcPlayer;

class SingleInstance : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.vlcx.VLCx.Instance")

public:
    static constexpr const char *kService = "org.vlcx.VLCx";
    static constexpr const char *kPath = "/org/vlcx/VLCx";

    // Hands `urls` to a running VLCx. True if one took them (this process should then exit).
    static bool handOver(const QList<QUrl> &urls);

    explicit SingleInstance(QObject *parent = nullptr);
    // Takes the name and starts answering; false if another VLCx holds it already.
    bool claim();
    void setTargets(VlcPlayer *player, QWindow *window);

public slots:
    void Open(const QStringList &uris);
    void Raise();

private:
    QPointer<VlcPlayer> m_player;
    QPointer<QWindow> m_window;
};
