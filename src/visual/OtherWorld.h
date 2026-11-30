#pragma once

// OtherWorld - "another world" for the now-playing screen (Settings → Interface → Now-playing scene).
//
// A slow, dreamlike alien landscape across the whole screen: a violet sky with a teal glow at the
// horizon, a drifting nebula and twinkling stars, a huge ringed gas giant low in the sky and two small
// moons crossing it, three ranges of alien spires drifting past at different speeds (as if travelling
// slowly), luminous plants along the nearest ridge, and spores of light rising from the ground.
// The music feeds it: loudness raises the glow, the plants and the spores; beats release bursts of
// spores and now and then a shooting star.
//
// Static layers (sky, nebula, ridges, planet, sprites) are painted once per size; each frame only
// composites them with QPainter at a modest resolution, scaled up smoothly.

#include <QElapsedTimer>
#include <QImage>
#include <QQuickItem>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class OtherWorld : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(qreal level READ level WRITE setLevel NOTIFY levelChanged)

public:
    explicit OtherWorld(QQuickItem *parent = nullptr);

    bool running() const { return m_running; }
    void setRunning(bool on);
    qreal level() const { return m_level; }
    void setLevel(qreal level);

    // One frame at `seconds` (exposed for tests). The scene's state advances only through tick().
    QImage render(int width, int height, double seconds, double level, double flare);

signals:
    void runningChanged();
    void levelChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    struct Spore { double x, y, vx, vy, size, phase, hue, life; };
    struct Star { double x, y, b, phase; };
    struct Meteor { double x, y, vx, vy, life; };

    void tick();
    void build(int width, int height);       // the static layers
    void spawnSpores(int count, bool burst);
    double noise(double x) const;
    double noise2(double x, double y) const;
    double fbm2(double x, double y) const;

    bool m_running = false;
    qreal m_level = 0;
    double m_smoothLevel = 0, m_slowLevel = 0, m_flare = 0, m_beatRest = 0;
    double m_time = 0;
    QElapsedTimer m_clock;
    qint64 m_lastMs = 0;
    QTimer m_timer;
    QVector<float> m_table;

    QSize m_built;
    QImage m_sky, m_nebula, m_planet, m_ridge[3], m_glowSprite;
    QVector<double> m_floraX;   // where the luminous plants sit on the near ridge (0…1 of its width)
    QVector<Star> m_stars;
    QVector<Spore> m_spores;
    QVector<Meteor> m_meteors;
};
