#pragma once

// Aurora - an aurora borealis that hangs below the top bar while music plays (phase 8 follow-up).
//
// Drawn on the CPU at low resolution and scaled up smoothly (aurora is soft, so this looks natural and
// costs little): three curtains that sway on slow noise, each with a sharp upper edge and long rays
// trailing down; green at the core, teal and blue above, a violet fringe at the foot of the rays, as
// real auroras are (oxygen green, nitrogen blue and red). `level` (0…1, the music's loudness now)
// brightens and quickens it; a sudden rise sends a brief flare through the rays.

#include <QElapsedTimer>
#include <QImage>
#include <QQuickItem>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class Aurora : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(qreal level READ level WRITE setLevel NOTIFY levelChanged)   // loudness now, 0…1
    Q_PROPERTY(qreal intensity READ intensity WRITE setIntensity NOTIFY intensityChanged)   // overall strength

public:
    explicit Aurora(QQuickItem *parent = nullptr);

    bool running() const { return m_running; }
    void setRunning(bool on);
    qreal level() const { return m_level; }
    void setLevel(qreal level);
    qreal intensity() const { return m_intensity; }
    void setIntensity(qreal v);

    // Renders one frame at `seconds` into an image of the given size (exposed for tests).
    QImage render(int width, int height, double seconds, double level, double flare, double pulseX = 0.5, double pulseAge = 99) const;

signals:
    void runningChanged();
    void levelChanged();
    void intensityChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void tick();
    double noise(double x) const;     // smooth 1D value noise, 0…1
    double fbm(double x) const;       // three octaves

    bool m_running = false;
    qreal m_level = 0;
    qreal m_intensity = 1;
    double m_smoothLevel = 0;         // follows the music, softened
    double m_slowLevel = 0;           // the recent average, for spotting rises
    double m_flare = 0;
    double m_beatRest = 0;            // seconds until another beat can count
    double m_pulseX = 0.5;            // where the last beat's pulse started (0…1)
    double m_pulseAge = 99;           // seconds since it started
    double m_phase = 0;               // animation time, sped up by loud passages
    QElapsedTimer m_clock;
    qint64 m_lastMs = 0;
    QTimer m_timer;
    QImage m_frame;
    QVector<float> m_table;           // random values for the noise
};
