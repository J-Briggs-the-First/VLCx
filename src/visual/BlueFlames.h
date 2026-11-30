#pragma once

// BlueFlames - the "Flames" visualisation: blue gas flames burning up from the bottom of the now-playing
// screen, smoke curling up from their tips, and sparks drifting up through it. The flames burn behind the
// control bar (which turns see-through) and keep burning when the bar hides.
//
// Drawn on the CPU at low resolution and scaled up smoothly, like the aurora:
// - flames: rising, domain-warped turbulence (the warp makes the licking, curling tongues), shaped into
//   separate pointed tongues of two sizes whose heights wander, coloured like a gas flame: a thin
//   blue-white core at the root, electric blue and cyan in the body, deep blue at the fringes;
// - smoke: slower, larger turbulence rising from the tongues' tips, lit blue from below and turning grey
//   as it climbs and thins out towards the top;
// - sparks: short-lived embers thrown up on loud passages and beats;
// - a faint blue glow on the ground and in the air around the fire.
// The music's loudness raises and brightens the flames and thickens the smoke; a beat sends a flare.

#include <QElapsedTimer>
#include <QImage>
#include <QQuickItem>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class BlueFlames : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(qreal level READ level WRITE setLevel NOTIFY levelChanged)   // loudness now, 0…1

public:
    explicit BlueFlames(QQuickItem *parent = nullptr);

    bool running() const { return m_running; }
    void setRunning(bool on);
    qreal level() const { return m_level; }
    void setLevel(qreal level);

    struct Spark {
        float x, y;      // 0…1 across, 0…1 up from the bottom
        float vx, vy;    // per second
        float life, age; // seconds
    };

    // One frame (exposed for tests): y = 0 is the top; flames rise from the bottom row.
    QImage render(int width, int height, double seconds, double level, double flare,
                  const QVector<Spark> &sparks = {}) const;

signals:
    void runningChanged();
    void levelChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void tick();
    double noise2(double x, double y) const;   // smooth 2D value noise, 0…1
    double fbm2(double x, double y) const;     // three octaves
    double fbmSoft(double x, double y) const;  // two octaves, for smoke

    bool m_running = false;
    qreal m_level = 0;
    double m_smoothLevel = 0;
    double m_slowLevel = 0;
    double m_flare = 0;
    double m_beatRest = 0;
    double m_phase = 0;
    double m_sparkDebt = 0;
    QElapsedTimer m_clock;
    qint64 m_lastMs = 0;
    QTimer m_timer;
    QVector<float> m_table;   // 256 x 256 random values
    QVector<Spark> m_sparks;
    quint32 m_seed = 7;
};
