#include "platform/SingleInstance.h"

#include "engine/VlcPlayer.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QWindow>
#if VLCX_HAVE_DBUS
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#endif

namespace {
QString g_socketName;

QStringList toStrings(const QList<QUrl> &urls)
{
    QStringList uris;
    for (const QUrl &url : urls)
        uris << url.toString(QUrl::FullyEncoded);
    return uris;
}
}

QString SingleInstance::socketName()
{
    if (!g_socketName.isEmpty())
        return g_socketName;
    // Per user, so two people signed in to one Windows PC each get their own VLCx.
    const QByteArray who = QDir::homePath().toUtf8();
    return QStringLiteral("org.vlcx.VLCx-") + QString::fromLatin1(QCryptographicHash::hash(who, QCryptographicHash::Sha1).toHex().left(12));
}

void SingleInstance::setSocketName(const QString &name)
{
    g_socketName = name;
}

bool SingleInstance::handOver(const QList<QUrl> &urls)
{
#if defined(Q_OS_ANDROID)
    Q_UNUSED(urls)
    return false;
#elif VLCX_HAVE_DBUS
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface() || !bus.interface()->isServiceRegistered(QString::fromLatin1(kService)).value())
        return false;
    QDBusMessage call = QDBusMessage::createMethodCall(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                                                       QStringLiteral("org.vlcx.VLCx.Instance"), QStringLiteral("Open"));
    call << toStrings(urls);
    const QDBusMessage reply = bus.call(call, QDBus::Block, 5000);
    return reply.type() == QDBusMessage::ReplyMessage;
#else
    // One line of JSON (the addresses), answered with "ok".
    QLocalSocket socket;
    socket.connectToServer(socketName());
    if (!socket.waitForConnected(1000))
        return false;
    socket.write(QJsonDocument(QJsonArray::fromStringList(toStrings(urls))).toJson(QJsonDocument::Compact) + '\n');
    if (!socket.waitForBytesWritten(2000))
        return false;
    while (!socket.canReadLine()) {
        if (!socket.waitForReadyRead(5000))
            return false;
    }
    return socket.readLine().trimmed() == "ok";
#endif
}

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
{
}

SingleInstance::~SingleInstance() = default;

bool SingleInstance::claim()
{
#if defined(Q_OS_ANDROID)
    return true;
#elif VLCX_HAVE_DBUS
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return true;   // no session bus: nothing to share, run as usual
    if (!bus.registerService(QString::fromLatin1(kService)))
        return false;
    bus.registerObject(QString::fromLatin1(kPath), this, QDBusConnection::ExportAllSlots);
    return true;
#else
    const QString name = socketName();
    {   // Someone answering already: that's the running VLCx.
        QLocalSocket probe;
        probe.connectToServer(name);
        if (probe.waitForConnected(300))
            return false;
    }
    m_server = std::make_unique<QLocalServer>();
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(name)) {
        // A socket file left behind by a VLCx that crashed (Unix); nobody answers on it.
        QLocalServer::removeServer(name);
        if (!m_server->listen(name)) {
            m_server.reset();
            return true;   // can't share; run as usual
        }
    }
    connect(m_server.get(), &QLocalServer::newConnection, this, &SingleInstance::acceptConnection);
    return true;
#endif
}

void SingleInstance::acceptConnection()
{
    while (QLocalSocket *socket = m_server ? m_server->nextPendingConnection() : nullptr) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
            if (!socket->canReadLine())
                return;
            const QJsonArray uris = QJsonDocument::fromJson(socket->readLine()).array();
            QStringList list;
            for (const QJsonValue &v : uris)
                list << v.toString();
            Open(list);
            socket->write("ok\n");
            socket->flush();
            socket->disconnectFromServer();
        });
    }
}

void SingleInstance::setTargets(VlcPlayer *player, QWindow *window)
{
    m_player = player;
    m_window = window;
}

void SingleInstance::Open(const QStringList &uris)
{
    QList<QUrl> urls;
    for (const QString &u : uris) {
        const QUrl url(u);
        if (url.isValid() && !url.isEmpty())
            urls << url;
    }
    if (m_player && !urls.isEmpty())
        m_player->openUrls(urls);
    Raise();
}

void SingleInstance::Raise()
{
    if (!m_window)
        return;
    if (m_window->visibility() == QWindow::Minimized)
        m_window->showNormal();
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
}
