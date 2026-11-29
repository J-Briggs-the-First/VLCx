#include "engine/VideoSurface.h"

#include "engine/VlcPlayer.h"

#include <QMetaObject>
#include <QMutexLocker>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>

#include <vlc/vlc.h>

#include <QDateTime>
#include <QDir>

#include <cstring>

VideoSurface::VideoSurface(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
}

VideoSurface::~VideoSurface()
{
    detach();
}

void VideoSurface::setPlayer(VlcPlayer *player)
{
    if (m_player == player)
        return;
    detach();
    m_player = player;
    attach();
    emit playerChanged();
}

QSize VideoSurface::sourceSize() const
{
    QMutexLocker lock(&m_mutex);
    return m_visibleSize.isValid() ? m_visibleSize : m_size;
}

void VideoSurface::attach()
{
    if (!m_player || !m_player->handle())
        return;
    libvlc_media_player_t *mp = m_player->handle();
    // Must be set before playback starts; the app opens files only after QML has loaded.
    libvlc_video_set_callbacks(mp, &VideoSurface::lockCallback, &VideoSurface::unlockCallback,
                               &VideoSurface::displayCallback, this);
    libvlc_video_set_format_callbacks(mp, &VideoSurface::formatCallback, &VideoSurface::cleanupCallback);
}

void VideoSurface::detach()
{
    if (!m_player || !m_player->handle())
        return;
    libvlc_media_player_t *mp = m_player->handle();
    // Stopping is synchronous in libVLC 3, so no callback can run after this.
    libvlc_media_player_stop(mp);
    libvlc_video_set_callbacks(mp, nullptr, nullptr, nullptr, nullptr);
    libvlc_video_set_format_callbacks(mp, nullptr, nullptr);
}

// ---- libVLC callbacks (VLC video output thread) --------------------------------------------

unsigned VideoSurface::formatCallback(void **opaque, char *chroma, unsigned *width, unsigned *height,
                                      unsigned *pitches, unsigned *lines)
{
    auto *self = static_cast<VideoSurface *>(*opaque);

    // RV32 = 32-bit 0x00RRGGBB, which matches QImage::Format_RGB32 on every platform.
    std::memcpy(chroma, "RV32", 4);
    const QSize size { int(*width), int(*height) };
    pitches[0] = *width * 4;
    lines[0] = *height;

    {
        QMutexLocker lock(&self->m_mutex);
        self->m_size = size;
        self->m_visibleSize = QSize();
        self->m_sampleAspect = 1.0;
        self->m_decodeBuffer = QImage(size, QImage::Format_RGB32);
        self->m_readyBuffer = QImage(size, QImage::Format_RGB32);
        self->m_readyBuffer.fill(Qt::black);
        self->m_frameDirty = false;
    }
    QMetaObject::invokeMethod(self, &VideoSurface::sourceSizeChanged, Qt::QueuedConnection);
    return 1; // one picture buffer
}

void VideoSurface::cleanupCallback(void *opaque)
{
    auto *self = static_cast<VideoSurface *>(opaque);
    {
        QMutexLocker lock(&self->m_mutex);
        self->m_decodeBuffer = QImage();
        self->m_readyBuffer = QImage();
        self->m_size = QSize();
        self->m_frameDirty = true;
    }
    QMetaObject::invokeMethod(
        self, [self] {
            self->setHasFrame(false);
            emit self->sourceSizeChanged();
            self->update();
        },
        Qt::QueuedConnection);
}

void *VideoSurface::lockCallback(void *opaque, void **planes)
{
    auto *self = static_cast<VideoSurface *>(opaque);
    // Only the VLC thread touches m_decodeBuffer after formatCallback, so no lock is needed here.
    planes[0] = self->m_decodeBuffer.bits();
    return nullptr;
}

void VideoSurface::unlockCallback(void *, void *, void *const *)
{
}

void VideoSurface::displayCallback(void *opaque, void *)
{
    auto *self = static_cast<VideoSurface *>(opaque);
    {
        QMutexLocker lock(&self->m_mutex);
        if (self->m_readyBuffer.size() != self->m_decodeBuffer.size())
            return;
        // bits() detaches if the render thread still holds the previous frame, so this never races.
        std::memcpy(self->m_readyBuffer.bits(), self->m_decodeBuffer.constBits(),
                    size_t(self->m_decodeBuffer.sizeInBytes()));
        self->m_frameDirty = true;
    }
    QMetaObject::invokeMethod(
        self, [self] {
            if (!self->m_hasFrame)
                self->updateVisibleGeometry(); // the vout exists now, so libVLC can report it
            self->setHasFrame(true);
            self->update();
        },
        Qt::QueuedConnection);
}

// ---- Rendering (Qt Quick render thread, GUI thread blocked) --------------------------------

QSGNode *VideoSurface::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(oldNode);

    QImage frame;
    bool dirty = false;
    QSize visible;
    double sampleAspect = 1.0;
    {
        QMutexLocker lock(&m_mutex);
        dirty = m_frameDirty;
        frame = m_readyBuffer; // shallow copy
        visible = m_visibleSize;
        sampleAspect = m_sampleAspect;
        m_frameDirty = false;
    }

    if (frame.isNull() || width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }

    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
        dirty = true;
    }
    if (dirty || !node->texture())
        node->setTexture(window()->createTextureFromImage(frame));

    // Crop decoder padding, apply aspect/crop/fill, then letterbox inside the item.
    if (!visible.isValid() || visible.width() > frame.width() || visible.height() > frame.height())
        visible = frame.size();
    const Placement p = place(QSizeF(visible), sampleAspect, parseRatio(m_aspect), parseRatio(m_crop), m_fill, size());
    node->setRect(p.target);
    node->setSourceRect(p.source);
    return node;
}

// GUI thread: ask libVLC for the visible picture size and the sample aspect ratio of the video track.
void VideoSurface::updateVisibleGeometry()
{
    if (!m_player || !m_player->handle())
        return;
    libvlc_media_player_t *mp = m_player->handle();

    unsigned w = 0, h = 0;
    if (libvlc_video_get_size(mp, 0, &w, &h) != 0)
        w = h = 0;

    double sar = 1.0;
    if (libvlc_media_t *media = libvlc_media_player_get_media(mp)) {
        libvlc_media_track_t **tracks = nullptr;
        const unsigned count = libvlc_media_tracks_get(media, &tracks);
        for (unsigned i = 0; i < count; ++i) {
            const libvlc_media_track_t *t = tracks[i];
            if (t->i_type == libvlc_track_video && t->video && t->video->i_sar_num && t->video->i_sar_den) {
                sar = double(t->video->i_sar_num) / double(t->video->i_sar_den);
                break;
            }
        }
        if (tracks)
            libvlc_media_tracks_release(tracks, count);
        libvlc_media_release(media);
    }

    {
        QMutexLocker lock(&m_mutex);
        m_visibleSize = (w && h) ? QSize(int(w), int(h)) : QSize();
        m_sampleAspect = sar;
    }
    emit sourceSizeChanged();
    update();
}

void VideoSurface::setHasFrame(bool hasFrame)
{
    if (m_hasFrame == hasFrame)
        return;
    m_hasFrame = hasFrame;
    emit hasFrameChanged();
}

// ---- Geometry ----------------------------------------------------------------------------

double VideoSurface::parseRatio(const QString &ratio)
{
    const QStringList parts = ratio.split(QLatin1Char(':'));
    if (parts.size() != 2)
        return 0.0;
    bool okW = false, okH = false;
    const double w = parts.at(0).toDouble(&okW);
    const double h = parts.at(1).toDouble(&okH);
    return (okW && okH && w > 0 && h > 0) ? w / h : 0.0;
}

QStringList VideoSurface::ratios() const
{
    return { QStringLiteral("16:9"), QStringLiteral("4:3"), QStringLiteral("1:1"), QStringLiteral("16:10"),
             QStringLiteral("2.21:1"), QStringLiteral("2.35:1"), QStringLiteral("2.39:1"), QStringLiteral("5:4") };
}

VideoSurface::Placement VideoSurface::place(QSizeF visible, double sampleAspect, double aspectOverride,
                                            double cropRatio, bool fill, QSizeF itemSize)
{
    Placement p;
    if (visible.isEmpty() || itemSize.isEmpty())
        return p;
    if (sampleAspect <= 0)
        sampleAspect = 1.0;

    // Horizontal stretch from source pixels to display units.
    const double displayAspect = aspectOverride > 0 ? aspectOverride : visible.width() * sampleAspect / visible.height();
    const double stretch = displayAspect * visible.height() / visible.width();

    // Crop to a ratio (in display units), centred.
    QRectF src(QPointF(0, 0), visible);
    if (cropRatio > 0) {
        if (displayAspect > cropRatio) {
            const double w = cropRatio * visible.height() / stretch;
            src = QRectF((visible.width() - w) / 2.0, 0, w, visible.height());
        } else if (displayAspect < cropRatio) {
            const double h = visible.width() * stretch / cropRatio;
            src = QRectF(0, (visible.height() - h) / 2.0, visible.width(), h);
        }
    }

    const QSizeF display(src.width() * stretch, src.height());
    QSizeF scaled = display.scaled(itemSize, fill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);

    // Fill: trim what would fall outside the item instead of drawing past it.
    if (scaled.width() > itemSize.width() + 0.5) {
        const double keep = itemSize.width() / scaled.width();
        src = QRectF(src.x() + src.width() * (1 - keep) / 2.0, src.y(), src.width() * keep, src.height());
        scaled.setWidth(itemSize.width());
    }
    if (scaled.height() > itemSize.height() + 0.5) {
        const double keep = itemSize.height() / scaled.height();
        src = QRectF(src.x(), src.y() + src.height() * (1 - keep) / 2.0, src.width(), src.height() * keep);
        scaled.setHeight(itemSize.height());
    }

    p.source = src;
    p.target = QRectF((itemSize.width() - scaled.width()) / 2.0, (itemSize.height() - scaled.height()) / 2.0,
                      scaled.width(), scaled.height());
    return p;
}

void VideoSurface::setAspectRatio(const QString &ratio)
{
    const QString r = parseRatio(ratio) > 0 ? ratio : QString();
    if (r == m_aspect)
        return;
    m_aspect = r;
    emit geometryChanged();
    update();
}

void VideoSurface::setCrop(const QString &ratio)
{
    const QString r = parseRatio(ratio) > 0 ? ratio : QString();
    if (r == m_crop)
        return;
    m_crop = r;
    emit geometryChanged();
    update();
}

void VideoSurface::setFill(bool fill)
{
    if (fill == m_fill)
        return;
    m_fill = fill;
    emit geometryChanged();
    update();
}

// ---- Snapshot (Shift+S) ------------------------------------------------------------------

QString VideoSurface::saveSnapshot(const QString &directory) const
{
    QImage frame;
    QSize visible;
    double sar = 1.0;
    {
        QMutexLocker lock(&m_mutex);
        frame = m_readyBuffer.copy();
        visible = m_visibleSize;
        sar = m_sampleAspect;
    }
    if (frame.isNull() || !m_hasFrame)
        return {};
    if (visible.isValid() && visible.width() <= frame.width() && visible.height() <= frame.height())
        frame = frame.copy(QRect(QPoint(0, 0), visible));
    // Save what the viewer sees: apply the pixel aspect and any aspect/crop override (no fill trimming).
    const Placement p = place(QSizeF(frame.size()), sar, parseRatio(m_aspect), parseRatio(m_crop), false,
                              QSizeF(frame.size()) * 4);
    QImage picture = frame.copy(p.source.toAlignedRect());
    const double stretch = p.target.width() / p.target.height() * p.source.height() / p.source.width();
    if (std::abs(stretch - 1.0) > 0.01)
        picture = picture.scaled(qRound(picture.width() * stretch), picture.height(), Qt::IgnoreAspectRatio,
                                 Qt::SmoothTransformation);

    if (!QDir().mkpath(directory))
        return {};
    const QString file = QDir(directory).filePath(
        QStringLiteral("vlcxsnap-%1.png").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd-HH'h'mm'm'ss's'zzz"))));
    return picture.convertToFormat(QImage::Format_RGB888).save(file) ? file : QString();
}
