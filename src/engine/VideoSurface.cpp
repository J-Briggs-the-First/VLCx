#include "engine/VideoSurface.h"

#include "engine/VlcPlayer.h"

#include <QMetaObject>
#include <QMutexLocker>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>
#include <QSGTransformNode>
#include <QBuffer>
#include <QMatrix4x4>
#include <QTransform>
#include <QtMath>

#include "engine/LibVlc.h"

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
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = player;
    if (m_player) // a subtitle-style change replaces the libVLC player: hook the new one
        connect(m_player, &VlcPlayer::engineRestarted, this, &VideoSurface::attach, Qt::DirectConnection);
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
    auto *root = static_cast<QSGTransformNode *>(oldNode);
    auto *node = root ? static_cast<QSGImageNode *>(root->firstChild()) : nullptr;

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
        delete root; // deletes the image node too
        return nullptr;
    }

    if (!root) {
        root = new QSGTransformNode;
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
        node->setFlag(QSGNode::OwnedByParent);
        root->appendChildNode(node);
        dirty = true;
    }
    if (dirty || !node->texture())
        node->setTexture(window()->createTextureFromImage(frame));

    // Crop decoder padding, apply aspect/crop/fill, then letterbox inside the item.
    if (!visible.isValid() || visible.width() > frame.width() || visible.height() > frame.height())
        visible = frame.size();
    const Placement p = placeOriented(QSizeF(visible), sampleAspect, parseRatio(m_aspect), parseRatio(m_crop), m_fill,
                                      m_orientation, size());
    node->setRect(p.target);
    node->setSourceRect(p.source);

    // Rotate and mirror about the item's centre.
    QMatrix4x4 m;
    m.translate(float(width() / 2), float(height() / 2));
    m.rotate(float(m_orientation), 0, 0, 1);
    m.scale(m_flipH ? -1.f : 1.f, m_flipV ? -1.f : 1.f);
    m.translate(float(-width() / 2), float(-height() / 2));
    root->setMatrix(m);
    return root;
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

QString VideoSurface::saveSnapshot(const QString &directory, const QString &format) const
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
    // Same order as on screen: mirror, then rotate.
    picture = picture.mirrored(m_flipH, m_flipV);
    if (m_orientation != 0)
        picture = picture.transformed(QTransform().rotate(m_orientation));

    if (!QDir().mkpath(directory))
        return {};
    const QString ext = format == QLatin1String("jpg") ? QStringLiteral("jpg") : QStringLiteral("png");
    const QString file = QDir(directory).filePath(
        QStringLiteral("vlcxsnap-%1.%2").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd-HH'h'mm'm'ss's'zzz")), ext));
    return picture.convertToFormat(QImage::Format_RGB888).save(file, nullptr, ext == QLatin1String("jpg") ? 92 : -1) ? file : QString();
}

// ---- Rotation, mirroring -------------------------------------------------------------------

VideoSurface::Placement VideoSurface::placeOriented(QSizeF visible, double sampleAspect, double aspectOverride,
                                                    double cropRatio, bool fill, int orientation, QSizeF itemSize)
{
    const bool sideways = orientation == 90 || orientation == 270;
    Placement p = place(visible, sampleAspect, aspectOverride, cropRatio, fill, sideways ? itemSize.transposed() : itemSize);
    if (sideways)
        p.target = QRectF((itemSize.width() - p.target.width()) / 2.0, (itemSize.height() - p.target.height()) / 2.0,
                          p.target.width(), p.target.height());
    return p;
}

void VideoSurface::setOrientation(int degrees)
{
    const int d = ((degrees % 360) + 360) % 360;
    const int snapped = (d / 90) * 90;
    if (snapped == m_orientation)
        return;
    m_orientation = snapped;
    emit geometryChanged();
    update();
}

void VideoSurface::setFlipHorizontal(bool on)
{
    if (on == m_flipH)
        return;
    m_flipH = on;
    emit geometryChanged();
    update();
}

void VideoSurface::setFlipVertical(bool on)
{
    if (on == m_flipV)
        return;
    m_flipV = on;
    emit geometryChanged();
    update();
}

QVariantMap VideoSurface::captureSettings() const
{
    return { { QStringLiteral("aspectRatio"), m_aspect }, { QStringLiteral("crop"), m_crop },
             { QStringLiteral("fill"), m_fill }, { QStringLiteral("orientation"), m_orientation },
             { QStringLiteral("flipHorizontal"), m_flipH }, { QStringLiteral("flipVertical"), m_flipV } };
}

void VideoSurface::applySettings(const QVariantMap &s)
{
    if (s.contains(QStringLiteral("aspectRatio")))
        setAspectRatio(s.value(QStringLiteral("aspectRatio")).toString());
    if (s.contains(QStringLiteral("crop")))
        setCrop(s.value(QStringLiteral("crop")).toString());
    if (s.contains(QStringLiteral("fill")))
        setFill(s.value(QStringLiteral("fill")).toBool());
    if (s.contains(QStringLiteral("orientation")))
        setOrientation(s.value(QStringLiteral("orientation")).toInt());
    if (s.contains(QStringLiteral("flipHorizontal")))
        setFlipHorizontal(s.value(QStringLiteral("flipHorizontal")).toBool());
    if (s.contains(QStringLiteral("flipVertical")))
        setFlipVertical(s.value(QStringLiteral("flipVertical")).toBool());
}

// ---- Adjustment previews -------------------------------------------------------------------

// Mirrors VLC's adjust filter (modules/video_filter/adjust.c): contrast about mid-grey plus brightness
// offset and gamma on luma; hue rotation and saturation on chroma.
QImage VideoSurface::applyAdjust(const QImage &image, const QVariantMap &adjust)
{
    const double b = adjust.value(QStringLiteral("brightness"), 1.0).toDouble();
    const double c = adjust.value(QStringLiteral("contrast"), 1.0).toDouble();
    const double s = adjust.value(QStringLiteral("saturation"), 1.0).toDouble();
    const double h = qDegreesToRadians(adjust.value(QStringLiteral("hue"), 0.0).toDouble());
    const double g = std::max(0.01, adjust.value(QStringLiteral("gamma"), 1.0).toDouble());

    uint8_t luma[256];
    const double cont = c * 255.0;
    const double lum = (b - 1.0) * 255.0 + 128.0 - cont / 2.0;
    for (int i = 0; i < 256; ++i) {
        const double y = std::clamp(lum + cont * i / 256.0, 0.0, 255.0);
        luma[i] = uint8_t(std::clamp(std::pow(y / 255.0, 1.0 / g) * 255.0, 0.0, 255.0));
    }
    const double cosH = std::cos(h) * s, sinH = std::sin(h) * s;

    QImage out = image.convertToFormat(QImage::Format_RGB32);
    for (int yRow = 0; yRow < out.height(); ++yRow) {
        auto *px = reinterpret_cast<QRgb *>(out.scanLine(yRow));
        for (int x = 0; x < out.width(); ++x) {
            const double r = qRed(px[x]), gr = qGreen(px[x]), bl = qBlue(px[x]);
            // BT.601 full range
            const double Y = 0.299 * r + 0.587 * gr + 0.114 * bl;
            const double U = -0.168736 * r - 0.331264 * gr + 0.5 * bl;
            const double V = 0.5 * r - 0.418688 * gr - 0.081312 * bl;
            const double y2 = luma[int(std::clamp(Y, 0.0, 255.0))];
            const double u2 = U * cosH + V * sinH;
            const double v2 = V * cosH - U * sinH;
            px[x] = qRgb(int(std::clamp(y2 + 1.402 * v2, 0.0, 255.0)),
                         int(std::clamp(y2 - 0.344136 * u2 - 0.714136 * v2, 0.0, 255.0)),
                         int(std::clamp(y2 + 1.772 * u2, 0.0, 255.0)));
        }
    }
    return out;
}

QString VideoSurface::previewDataUrl(const QVariantMap &adjust, int width) const
{
    QImage frame;
    QSize visible;
    {
        QMutexLocker lock(&m_mutex);
        frame = m_readyBuffer;
        visible = m_visibleSize;
    }
    if (frame.isNull() || !m_hasFrame || width <= 0)
        return {};
    if (visible.isValid() && visible.width() <= frame.width() && visible.height() <= frame.height())
        frame = frame.copy(QRect(QPoint(0, 0), visible));
    const QSize tile(width, width * 9 / 16);
    QImage scaled = frame.scaled(tile, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    scaled = scaled.copy((scaled.width() - tile.width()) / 2, (scaled.height() - tile.height()) / 2, tile.width(), tile.height());

    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    applyAdjust(scaled, adjust).save(&buffer, "JPG", 85);
    return QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(bytes.toBase64());
}
