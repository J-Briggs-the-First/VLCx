#pragma once

// SeekPreview - thumbnails while seeking (brief §2: "add thumbnails while seeking").
// The item is split into evenly spaced slots; a background Thumbnailer (its own libVLC instance)
// grabs one small frame per slot, coarse to fine, so the whole bar has rough coverage early. The slot
// under the pointer jumps the queue. Frames are cached as JPEGs (~/.cache/VLCx/VLCx/seek-previews/), so a
// file seen before has its previews at once. Local video files only: network items and audio are skipped.

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class Thumbnailer;

class SeekPreview : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(qint64 length READ length WRITE setLength NOTIFY sourceChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    // Slots for this item, and how many have a frame. `revision` changes whenever a frame arrives.
    Q_PROPERTY(int slotCount READ slotCount NOTIFY framesChanged)
    Q_PROPERTY(int readyCount READ readyCount NOTIFY framesChanged)
    Q_PROPERTY(int revision READ revision NOTIFY framesChanged)
    // False for items that get no previews (stream, audio, a file whose frames can't be read).
    Q_PROPERTY(bool available READ available NOTIFY framesChanged)

public:
    explicit SeekPreview(QObject *parent = nullptr);
    ~SeekPreview() override;

    QUrl source() const { return m_source; }
    void setSource(const QUrl &url);
    qint64 length() const { return m_length; }
    void setLength(qint64 ms);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    int slotCount() const { return int(m_ready.size()); }
    int readyCount() const { return m_readyCount; }
    int revision() const { return m_revision; }
    bool available() const { return m_available; }

    // URL of the frame nearest to `ms` that is ready ("" if none yet). Asks for the exact slot first.
    Q_INVOKABLE QString frameAt(qint64 ms);

    // Pure helpers, exposed for tests.
    static int slotsFor(qint64 lengthMs);                // 24 … 200, about one every 15 s
    static qint64 slotTime(int slot, int total, qint64 lengthMs);
    static QVector<int> coarseToFine(int total);         // generation order
    static QString cacheRoot();

signals:
    void sourceChanged();
    void enabledChanged();
    void framesChanged();

private:
    void restart();
    void queueAll();
    void onFinished(const QString &path, const QString &image);
    QString frameFile(int slot) const;

    QUrl m_source;
    QString m_path;              // local file, "" when not previewable
    qint64 m_length = 0;
    bool m_enabled = true;
    bool m_available = false;
    QString m_dir;               // cache folder for this file
    QVector<bool> m_ready;
    QVector<bool> m_asked;
    int m_readyCount = 0;
    int m_failures = 0;
    int m_revision = 0;
    Thumbnailer *m_grabber = nullptr;   // created on first use
};
