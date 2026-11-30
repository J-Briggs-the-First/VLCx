#pragma once

// SingleInstance - one VLCx window per desktop session.
//
// Linux: the first VLCx takes the D-Bus name org.vlcx.VLCx and answers org.vlcx.VLCx.Instance at
// /org/vlcx/VLCx. Windows (and Linux built without D-Bus): the same over a local socket (a named pipe on
// Windows) named for the user. Android: the system keeps one VLCx already, so nothing is needed.
// Starting VLCx again (from the menu, "Open with", or `vlcx song.mp3` in a terminal) hands the files to
// that window, which plays them and comes to the front, and the new process exits. Without this, each
// launch was a second player and their songs played over each other.
//
// `vlcx --new-instance` starts a separate one anyway; UI scripts and screenshots (--ui-script, --grab)
// never hand over.

#include <QObject>
#include <QPointer>
#include <memory>
#include <QStringList>
#include <QUrl>

class QLocalServer;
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
    ~SingleInstance() override;
    // The local socket's name (non-D-Bus builds), per user. Tests may change it before claim().
    static QString socketName();
    static void setSocketName(const QString &name);
    // Takes the name and starts answering; false if another VLCx holds it already.
    bool claim();
    void setTargets(VlcPlayer *player, QWindow *window);

public slots:
    void Open(const QStringList &uris);
    void Raise();

private:
    void acceptConnection();
    std::unique_ptr<QLocalServer> m_server;
    QPointer<VlcPlayer> m_player;
    QPointer<QWindow> m_window;
};
