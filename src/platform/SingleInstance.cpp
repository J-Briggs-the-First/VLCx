#include "platform/SingleInstance.h"

#include "engine/VlcPlayer.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QWindow>

bool SingleInstance::handOver(const QList<QUrl> &urls)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface() || !bus.interface()->isServiceRegistered(QString::fromLatin1(kService)).value())
        return false;
    QStringList uris;
    for (const QUrl &url : urls)
        uris << url.toString(QUrl::FullyEncoded);
    QDBusMessage call = QDBusMessage::createMethodCall(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                                                       QStringLiteral("org.vlcx.VLCx.Instance"), QStringLiteral("Open"));
    call << uris;
    const QDBusMessage reply = bus.call(call, QDBus::Block, 5000);
    return reply.type() == QDBusMessage::ReplyMessage;
}

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
{
}

bool SingleInstance::claim()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return true;   // no session bus: nothing to share, run as usual
    if (!bus.registerService(QString::fromLatin1(kService)))
        return false;
    bus.registerObject(QString::fromLatin1(kPath), this, QDBusConnection::ExportAllSlots);
    return true;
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
