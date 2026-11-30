#include "engine/NetworkBrowser.h"

#include "engine/VlcPlayer.h"

#include <QMetaObject>
#include <QVariantMap>

#include "engine/LibVlc.h"

#include <array>

namespace {

QString metaOrName(libvlc_media_t *m)
{
    char *name = libvlc_media_get_meta(m, libvlc_meta_Title);
    QString s = name ? QString::fromUtf8(name) : QString();
    libvlc_free(name);
    if (s.isEmpty()) {
        char *mrl = libvlc_media_get_mrl(m);
        s = mrl ? QUrl::fromEncoded(QByteArray(mrl)).fileName(QUrl::FullyDecoded) : QString();
        libvlc_free(mrl);
    }
    return s;
}

QUrl mrlOf(libvlc_media_t *m)
{
    char *mrl = libvlc_media_get_mrl(m);
    const QUrl url = mrl ? QUrl::fromEncoded(QByteArray(mrl)) : QUrl();
    libvlc_free(mrl);
    return url;
}

} // namespace

NetworkBrowser::NetworkBrowser(QObject *parent)
    : QObject(parent)
{
    std::array args = { "--no-video-title-show", "--no-osd", "--no-stats", "--aout=dummy", "--vout=dummy" };
    m_instance = libvlc_new(int(args.size()), args.data());
    m_browseTimeout.setSingleShot(true);
    connect(&m_browseTimeout, &QTimer::timeout, this, [this] { finishBrowse(tr("No answer: the server may be offline, or need a password.")); });

    if (!m_instance)
        return;
    libvlc_media_discoverer_description_t **list = nullptr;
    const size_t n = libvlc_media_discoverer_list_get(m_instance, libvlc_media_discoverer_lan, &list);
    for (size_t i = 0; i < n; ++i)
        m_services.append(QVariantMap { { QStringLiteral("name"), QString::fromUtf8(list[i]->psz_name) },
                                        { QStringLiteral("label"), QString::fromUtf8(list[i]->psz_longname) } });
    if (list)
        libvlc_media_discoverer_list_release(list, n);
}

NetworkBrowser::~NetworkBrowser()
{
    cancelBrowse();
    stopDiscovery();
    if (m_instance)
        libvlc_release(m_instance);
}

// ---- Discovery ---------------------------------------------------------------------------------------

void NetworkBrowser::startDiscovery()
{
    if (!m_instance || discovering())
        return;
    for (const QVariant &s : std::as_const(m_services)) {
        const QString name = s.toMap().value(QStringLiteral("name")).toString();
        auto *d = new Discoverer { name };
        d->discoverer = libvlc_media_discoverer_new(m_instance, name.toUtf8().constData());
        if (!d->discoverer || libvlc_media_discoverer_start(d->discoverer) != 0) {
            if (d->discoverer)
                libvlc_media_discoverer_release(d->discoverer);
            delete d;
            continue;
        }
        d->list = libvlc_media_discoverer_media_list(d->discoverer);
        libvlc_event_manager_t *em = libvlc_media_list_event_manager(d->list);
        libvlc_event_attach(em, libvlc_MediaListItemAdded, &NetworkBrowser::onListEvent, this);
        libvlc_event_attach(em, libvlc_MediaListItemDeleted, &NetworkBrowser::onListEvent, this);
        m_discoverers.append(d);
    }
    emit discoveringChanged();
    refreshServers();
}

void NetworkBrowser::stopDiscovery()
{
    if (!discovering())
        return;
    for (Discoverer *d : std::as_const(m_discoverers)) {
        libvlc_event_manager_t *em = libvlc_media_list_event_manager(d->list);
        libvlc_event_detach(em, libvlc_MediaListItemAdded, &NetworkBrowser::onListEvent, this);
        libvlc_event_detach(em, libvlc_MediaListItemDeleted, &NetworkBrowser::onListEvent, this);
        libvlc_media_list_release(d->list);
        libvlc_media_discoverer_stop(d->discoverer);
        libvlc_media_discoverer_release(d->discoverer);
        delete d;
    }
    m_discoverers.clear();
    m_servers.clear();
    emit serversChanged();
    emit discoveringChanged();
}

void NetworkBrowser::onListEvent(const libvlc_event_t *, void *opaque)
{
    auto *self = static_cast<NetworkBrowser *>(opaque);
    const QPointer<NetworkBrowser> guard(self);
    QMetaObject::invokeMethod(self, [guard] { if (guard) guard->refreshServers(); }, Qt::QueuedConnection);
}

void NetworkBrowser::refreshServers()
{
    QVariantList servers;
    for (Discoverer *d : std::as_const(m_discoverers)) {
        libvlc_media_list_lock(d->list);
        const int n = libvlc_media_list_count(d->list);
        for (int i = 0; i < n; ++i) {
            libvlc_media_t *m = libvlc_media_list_item_at_index(d->list, i);
            if (!m)
                continue;
            servers.append(QVariantMap { { QStringLiteral("name"), metaOrName(m) }, { QStringLiteral("url"), mrlOf(m) },
                                         { QStringLiteral("service"), d->service } });
            libvlc_media_release(m);
        }
        libvlc_media_list_unlock(d->list);
    }
    if (servers != m_servers) {
        m_servers = servers;
        emit serversChanged();
    }
}

// ---- Browsing ----------------------------------------------------------------------------------------

void NetworkBrowser::browse(const QUrl &url, int timeoutMs)
{
    cancelBrowse();
    if (!m_instance || !url.isValid()) {
        emit browsed(url, {}, tr("Not a valid address."));
        return;
    }
    m_browseUrl = url;
    m_browsing = libvlc_media_new_location(m_instance, url.toEncoded().constData());
    if (!m_browsing) {
        emit browsed(url, {}, tr("Could not open that address."));
        return;
    }
    ++m_browseGeneration;
    libvlc_event_attach(libvlc_media_event_manager(m_browsing), libvlc_MediaParsedChanged, &NetworkBrowser::onMediaEvent, this);
    m_browseTimeout.start(timeoutMs);
    const auto flags = libvlc_media_parse_flag_t(libvlc_media_parse_local | libvlc_media_parse_network);
    if (libvlc_media_parse_with_options(m_browsing, flags, timeoutMs) != 0)
        finishBrowse(tr("Could not read that address."));
}

void NetworkBrowser::onMediaEvent(const libvlc_event_t *event, void *opaque)
{
    if (event->type != libvlc_MediaParsedChanged)
        return;
    auto *self = static_cast<NetworkBrowser *>(opaque);
    const QPointer<NetworkBrowser> guard(self);
    const quint64 generation = self->m_browseGeneration;
    const int status = event->u.media_parsed_changed.new_status;
    QMetaObject::invokeMethod(self, [guard, generation, status] {
        if (!guard || guard->m_browseGeneration != generation || !guard->m_browsing)
            return;
        guard->finishBrowse(status == libvlc_media_parsed_status_done ? QString()
                            : status == libvlc_media_parsed_status_timeout ? tr("No answer: the server may be offline.")
                                                                           : tr("Could not read that address."));
    }, Qt::QueuedConnection);
}

void NetworkBrowser::finishBrowse(const QString &error)
{
    if (!m_browsing)
        return;
    m_browseTimeout.stop();
    QVariantList items;
    if (error.isEmpty()) {
        if (libvlc_media_list_t *subs = libvlc_media_subitems(m_browsing)) {
            libvlc_media_list_lock(subs);
            const int n = libvlc_media_list_count(subs);
            for (int i = 0; i < n; ++i) {
                libvlc_media_t *m = libvlc_media_list_item_at_index(subs, i);
                if (!m)
                    continue;
                const libvlc_media_type_t type = libvlc_media_get_type(m);
                const QUrl url = mrlOf(m);
                const QString name = metaOrName(m);
                const bool folder = type == libvlc_media_type_directory || type == libvlc_media_type_playlist;
                // Plain folders list every file: keep only what can be played (and sub-folders).
                if (folder || !url.isLocalFile() || VlcPlayer::isMediaFile(name))
                    items.append(QVariantMap { { QStringLiteral("name"), name }, { QStringLiteral("url"), url },
                                               { QStringLiteral("type"), folder ? QStringLiteral("folder") : QStringLiteral("media") } });
                libvlc_media_release(m);
            }
            libvlc_media_list_unlock(subs);
            libvlc_media_list_release(subs);
        }
    }
    libvlc_event_detach(libvlc_media_event_manager(m_browsing), libvlc_MediaParsedChanged, &NetworkBrowser::onMediaEvent, this);
    libvlc_media_parse_stop(m_browsing);
    libvlc_media_release(m_browsing);
    m_browsing = nullptr;
    ++m_browseGeneration;
    const QUrl url = m_browseUrl;
    emit browsed(url, items, error);
}

void NetworkBrowser::cancelBrowse()
{
    if (!m_browsing)
        return;
    m_browseTimeout.stop();
    libvlc_event_detach(libvlc_media_event_manager(m_browsing), libvlc_MediaParsedChanged, &NetworkBrowser::onMediaEvent, this);
    libvlc_media_parse_stop(m_browsing);
    libvlc_media_release(m_browsing);
    m_browsing = nullptr;
    ++m_browseGeneration;
}
