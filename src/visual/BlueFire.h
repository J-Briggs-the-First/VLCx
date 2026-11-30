#pragma once

// BlueFire - blue gas flames burning along the bottom bar while music plays (Settings → Interface,
// off by default). Drawn on the CPU at low resolution and scaled up smoothly, like the aurora.
//
// Realism comes from rising, domain-warped turbulence (the warp makes the licking, curling tongues),
// shaped into separate tongues whose heights wander, with flickering tips, and coloured like a gas
// flame: a near-white core at the base, electric blue and cyan in the body, deep blue at the fringes.
// The music's loudness raises and brightens the flames; a beat sends a flare.

#include <QElapsedTimer>
#include <QImage>
#include <QQuickItem>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class BlueFire : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(qreal level READ level WRITE setLevel NOTIFY levelChanged)   // loudness now, 0…1

public:
    explicit BlueFire(QQuickItem *parent = nullptr);

    bool running() const { return m_running; }
    void setRunning(bool on);
    qreal level() const { return m_level; }
    void setLevel(qreal level);

    // One frame (exposed for tests): y = 0 is the top; flames rise from the bottom row.
    QImage render(int width, int height, double seconds, double level, double flare) const;

signals:
    void runningChanged();
    void levelChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void tick();
    double noise2(double x, double y) const;   // smooth 2D value noise, 0…1
    double fbm2(double x, double y) const;

    bool m_running = false;
    qreal m_level = 0;
    double m_smoothLevel = 0;
    double m_slowLevel = 0;
    double m_flare = 0;
    double m_beatRest = 0;
    double m_phase = 0;
    QElapsedTimer m_clock;
    qint64 m_lastMs = 0;
    QTimer m_timer;
    QVector<float> m_table;   // 256 x 256 random values
};
