#pragma once

// NetworkBrowser - media on the local network (brief §6, Library → Network): media servers found by
// libVLC's discovery services (UPnP/DLNA, Avahi/mDNS-announced shares, SAP multicast streams), and
// browsing into them. Browsing asks libVLC to parse a location over the network and returns its
// children, so the same code also browses SMB/NFS/SFTP/FTP URLs and ordinary folders.

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

struct libvlc_instance_t;
struct libvlc_media_discoverer_t;
struct libvlc_media_list_t;
struct libvlc_media_t;
struct libvlc_event_t;

class NetworkBrowser : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool discovering READ discovering NOTIFY discoveringChanged)
    Q_PROPERTY(QVariantList services READ services CONSTANT)   // [{ name, label }] available on this system
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)  // [{ name, url, service }]

public:
    explicit NetworkBrowser(QObject *parent = nullptr);
    ~NetworkBrowser() override;

    bool discovering() const { return !m_discoverers.isEmpty(); }
    QVariantList services() const { return m_services; }
    QVariantList servers() const { return m_servers; }

    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();

    // Lists what is inside `url` (a server, a share, a folder). Answers with browsed(url, items, error),
    // items: [{ name, url, type: "folder" | "media" }]. Times out after `timeoutMs`.
    Q_INVOKABLE void browse(const QUrl &url, int timeoutMs = 15000);
    Q_INVOKABLE void cancelBrowse();

signals:
    void discoveringChanged();
    void serversChanged();
    void browsed(const QUrl &url, const QVariantList &items, const QString &error);

private:
    struct Discoverer {
        QString service;
        libvlc_media_discoverer_t *discoverer = nullptr;
        libvlc_media_list_t *list = nullptr;
    };
    static void onListEvent(const libvlc_event_t *event, void *opaque);
    static void onMediaEvent(const libvlc_event_t *event, void *opaque);
    void refreshServers();
    void finishBrowse(const QString &error);

    libvlc_instance_t *m_instance = nullptr;
    QVariantList m_services;
    QList<Discoverer *> m_discoverers;
    QVariantList m_servers;

    libvlc_media_t *m_browsing = nullptr;
    QUrl m_browseUrl;
    QTimer m_browseTimeout;
    quint64 m_browseGeneration = 0;
};
