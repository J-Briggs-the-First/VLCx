#pragma once

// VideoSurface - draws libVLC's decoded frames inside the Qt Quick scene so QML controls can float
// over the video on both X11 and Wayland (guardrails/05-architecture.md, rule 3).
//
// libVLC 3 path: "vmem" callbacks decode into a CPU buffer (RV32), which is uploaded as a texture.
// libVLC 4 can later replace this with GPU output callbacks behind the same QML API.

#include <QImage>
#include <QMutex>
#include <QPointer>
#include <QQuickItem>
#include <QRectF>
#include <QSize>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include "engine/VlcPlayer.h"

class VideoSurface : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(VlcPlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(QSize sourceSize READ sourceSize NOTIFY sourceSizeChanged)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY hasFrameChanged)
    // Picture geometry (right-click → Video). Ratios are "W:H" strings; "" means the source's own.
    Q_PROPERTY(QString aspectRatio READ aspectRatio WRITE setAspectRatio NOTIFY geometryChanged)
    Q_PROPERTY(QString crop READ crop WRITE setCrop NOTIFY geometryChanged)
    Q_PROPERTY(bool fill READ fill WRITE setFill NOTIFY geometryChanged) // crop to fill the window
    // Rotation in degrees (0, 90, 180, 270) and mirroring, done in the scene graph (Sidebar → Video).
    Q_PROPERTY(int orientation READ orientation WRITE setOrientation NOTIFY geometryChanged)
    Q_PROPERTY(bool flipHorizontal READ flipHorizontal WRITE setFlipHorizontal NOTIFY geometryChanged)
    Q_PROPERTY(bool flipVertical READ flipVertical WRITE setFlipVertical NOTIFY geometryChanged)

public:
    explicit VideoSurface(QQuickItem *parent = nullptr);
    ~VideoSurface() override;

    VlcPlayer *player() const { return m_player; }
    void setPlayer(VlcPlayer *player);

    QSize sourceSize() const;
    bool hasFrame() const { return m_hasFrame; }

    QString aspectRatio() const { return m_aspect; }
    void setAspectRatio(const QString &ratio);
    QString crop() const { return m_crop; }
    void setCrop(const QString &ratio);
    bool fill() const { return m_fill; }
    void setFill(bool fill);
    int orientation() const { return m_orientation; }
    void setOrientation(int degrees);
    bool flipHorizontal() const { return m_flipH; }
    void setFlipHorizontal(bool on);
    bool flipVertical() const { return m_flipV; }
    void setFlipVertical(bool on);

    // The current frame as a small JPEG data URL with picture adjustments applied, for preset previews
    // ("you need to see a preview of whatever you're doing", brief §5). "" when there is no picture.
    Q_INVOKABLE QString previewDataUrl(const QVariantMap &adjust, int width = 192) const;
    // VLC's adjust filter applied in software (brightness, contrast, saturation, hue, gamma).
    static QImage applyAdjust(const QImage &image, const QVariantMap &adjust);

    // Geometry part of a preset.
    Q_INVOKABLE QVariantMap captureSettings() const;
    Q_INVOKABLE void applySettings(const QVariantMap &settings);

    // Ratios offered by the menus and the A / C hotkeys, in VLC's order.
    Q_INVOKABLE QStringList ratios() const;
    // Saves the current picture as PNG in `directory` (created if needed). Returns the file path, or "".
    Q_INVOKABLE QString saveSnapshot(const QString &directory, const QString &format = QStringLiteral("png")) const;

    // Pure geometry, unit-tested: which part of the source to show and where, for an item of `itemSize`.
    struct Placement { QRectF source; QRectF target; };
    static Placement place(QSizeF visible, double sampleAspect, double aspectOverride, double cropRatio,
                           bool fill, QSizeF itemSize);
    static double parseRatio(const QString &ratio); // "16:9" → 1.777…, "" or invalid → 0
    // place() for a picture turned by `orientation`: the target is the unrotated quad, centred in the item,
    // which the scene graph then rotates about the item's centre.
    static Placement placeOriented(QSizeF visible, double sampleAspect, double aspectOverride, double cropRatio,
                                   bool fill, int orientation, QSizeF itemSize);

signals:
    void playerChanged();
    void sourceSizeChanged();
    void hasFrameChanged();
    void geometryChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    // libVLC vmem callbacks (run on VLC's video output thread).
    static unsigned formatCallback(void **opaque, char *chroma, unsigned *width, unsigned *height,
                                   unsigned *pitches, unsigned *lines);
    static void cleanupCallback(void *opaque);
    static void *lockCallback(void *opaque, void **planes);
    static void unlockCallback(void *opaque, void *picture, void *const *planes);
    static void displayCallback(void *opaque, void *picture);

    void attach();
    void detach();
    void setHasFrame(bool hasFrame);
    void updateVisibleGeometry();

    QPointer<VlcPlayer> m_player;

    mutable QMutex m_mutex;  // guards everything below
    QImage m_decodeBuffer;   // libVLC writes here between lock/unlock
    QImage m_readyBuffer;    // last complete frame, read by the render thread
    bool m_frameDirty = false;
    QSize m_size;            // buffer size (may include decoder padding rows/columns)
    QSize m_visibleSize;     // visible picture inside the buffer, from libVLC
    double m_sampleAspect = 1.0; // pixel aspect ratio (anamorphic video)

    bool m_hasFrame = false; // GUI thread only
    QString m_aspect;        // GUI thread; read in updatePaintNode while the GUI thread is blocked
    QString m_crop;
    bool m_fill = false;
    int m_orientation = 0;
    bool m_flipH = false;
    bool m_flipV = false;
};
