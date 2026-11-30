#include "visual/OtherWorld.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QSGImageNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kWidth = 640;   // drawn at this size, scaled up smoothly
constexpr int kHeight = 360;
constexpr int kMaxSpores = 180;

QColor mix(const QColor &a, const QColor &b, double m)
{
    m = std::clamp(m, 0.0, 1.0);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * m, a.greenF() + (b.greenF() - a.greenF()) * m,
                            a.blueF() + (b.blueF() - a.blueF()) * m, a.alphaF() + (b.alphaF() - a.alphaF()) * m);
}
}

OtherWorld::OtherWorld(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    m_table.resize(256 * 256);
    QRandomGenerator gen(7331);
    for (float &v : m_table)
        v = float(gen.generateDouble());
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &OtherWorld::tick);
}

void OtherWorld::setRunning(bool on)
{
    if (on == m_running)
        return;
    m_running = on;
    if (on) {
        m_clock.start();
        m_lastMs = 0;
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit runningChanged();
}

void OtherWorld::setLevel(qreal level)
{
    level = std::clamp(level, 0.0, 1.0);
    if (qFuzzyCompare(level, m_level))
        return;
    m_level = level;
    emit levelChanged();
}

double OtherWorld::noise(double x) const
{
    const double f = std::floor(x);
    const int i = int(f) & 255;
    const double t = x - f, s = t * t * (3 - 2 * t);
    return m_table[i] + (m_table[(i + 1) & 255] - m_table[i]) * s;
}

double OtherWorld::noise2(double x, double y) const
{
    const double fx = std::floor(x), fy = std::floor(y);
    const int ix = int(fx) & 255, iy = int(fy) & 255;
    const double tx = x - fx, ty = y - fy, sx = tx * tx * (3 - 2 * tx), sy = ty * ty * (3 - 2 * ty);
    auto at = [this](int i, int j) { return double(m_table[(j & 255) * 256 + (i & 255)]); };
    const double a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * sx;
    const double b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * sx;
    return a + (b - a) * sy;
}

double OtherWorld::fbm2(double x, double y) const
{
    double v = 0, amp = 0.5, f = 1;
    for (int o = 0; o < 5; ++o) {
        v += noise2(x * f + o * 17.0, y * f + o * 9.0) * amp;
        f *= 2.03;
        amp *= 0.5;
    }
    return v;
}

void OtherWorld::build(int w, int h)
{
    m_built = QSize(w, h);
    QRandomGenerator gen(20261130);
    const double horizon = h * 0.62;

    // Sky: deep violet above, a teal glow at the horizon.
    m_sky = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
    {
        QPainter p(&m_sky);
        QLinearGradient g(0, 0, 0, horizon);
        g.setColorAt(0.0, QColor("#040312"));
        g.setColorAt(0.45, QColor("#140a33"));
        g.setColorAt(0.8, QColor("#2a1352"));
        g.setColorAt(1.0, QColor("#1f6f7a"));
        p.fillRect(0, 0, w, h, g);
        QRadialGradient glow(w * 0.35, horizon, w * 0.6);
        glow.setColorAt(0.0, QColor(80, 220, 210, 90));
        glow.setColorAt(1.0, QColor(80, 220, 210, 0));
        p.fillRect(0, 0, w, h, glow);
    }

    // Nebula: wisps of magenta and cyan, wider than the screen so it can drift.
    m_nebula = QImage(w * 3 / 2, int(horizon), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < m_nebula.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(m_nebula.scanLine(y));
        for (int x = 0; x < m_nebula.width(); ++x) {
            const double u = double(x) / 140.0, v = double(y) / 140.0;
            const double n = fbm2(u, v);
            const double d = std::pow(std::clamp((n - 0.45) * 2.6, 0.0, 1.0), 1.7);
            const double hue = fbm2(u * 0.5 + 40.0, v * 0.5);
            const double fade = std::clamp(1.0 - double(y) / m_nebula.height() * 0.8, 0.0, 1.0);
            const double a = d * 0.55 * fade;
            const double r = (0.75 * (1 - hue) + 0.15 * hue), g = (0.18 * (1 - hue) + 0.75 * hue), b = 0.85;
            const int A = int(a * 255);
            line[x] = qRgba(int(r * A), int(g * A), int(b * A), A);
        }
    }

    // Stars.
    m_stars.clear();
    for (int i = 0; i < 420; ++i)
        m_stars.append({ gen.generateDouble(), std::pow(gen.generateDouble(), 1.4) * 0.6, 0.25 + 0.75 * gen.generateDouble(),
                         gen.generateDouble() * 6.28 });

    // A ringed gas giant: banded, lit from the left, its night side to the right, with tilted rings.
    const int R = int(h * 0.42);
    m_planet = QImage(R * 4, R * 3, QImage::Format_ARGB32_Premultiplied);
    m_planet.fill(Qt::transparent);
    {
        const QPointF c(m_planet.width() / 2.0, m_planet.height() / 2.0);
        QPainter p(&m_planet);
        p.setRenderHint(QPainter::Antialiasing);
        auto ring = [&](bool front) {
            // The ring is an ellipse; the half behind the planet is drawn first, the front half after.
            p.save();
            p.translate(c);
            p.rotate(-14);
            for (int k = 0; k < 26; ++k) {
                const double rr = R * (1.35 + k * 0.035);
                const double alpha = 40 + 70 * noise(k * 0.9) ;
                QPen pen(QColor(200, 180, 255, int(alpha)), R * 0.03);
                p.setPen(pen);
                const QRectF box(-rr, -rr * 0.22, rr * 2, rr * 0.44);
                p.drawArc(box, front ? 180 * 16 : 0, 180 * 16);
            }
            p.restore();
        };
        ring(false);
        QImage body(2 * R, 2 * R, QImage::Format_ARGB32_Premultiplied);
        body.fill(Qt::transparent);
        for (int y = 0; y < 2 * R; ++y) {
            auto *line = reinterpret_cast<QRgb *>(body.scanLine(y));
            for (int x = 0; x < 2 * R; ++x) {
                const double nx = (x - R + 0.5) / R, ny = (y - R + 0.5) / R;
                const double rr = nx * nx + ny * ny;
                if (rr > 1)
                    continue;
                const double nz = std::sqrt(1 - rr);
                const double lat = ny + 0.08 * (fbm2(nx * 3.0, ny * 12.0) - 0.5);
                const double band = 0.5 + 0.5 * std::sin(lat * 22.0 + 2.0 * fbm2(nx * 2.0 + 5.0, ny * 6.0));
                QColor col = mix(QColor("#3c2a7a"), QColor("#c48cc7"), band);
                col = mix(col, QColor("#58d0c8"), std::clamp(fbm2(nx * 4.0 + 20.0, ny * 18.0) - 0.45, 0.0, 1.0) * 1.4);
                // Light from the upper left; a soft terminator; limb darkening; an atmosphere rim.
                const double light = std::clamp(-0.75 * nx - 0.3 * ny + 0.45 * nz, 0.0, 1.0);
                const double shade = 0.04 + 0.96 * std::pow(light, 0.9);
                // Atmosphere: a thin glowing rim on the lit side only, so the night side stays dark.
                const double rim = std::pow(1 - nz, 4.0) * std::clamp(0.55 - 0.6 * nx, 0.0, 1.0);
                const double r = std::min(1.0, col.redF() * shade + rim * 0.35);
                const double g = std::min(1.0, col.greenF() * shade + rim * 0.55);
                const double b = std::min(1.0, col.blueF() * shade + rim * 0.85);
                const double a = std::clamp((1 - rr) * 40.0, 0.0, 1.0);   // smooth edge
                line[x] = qRgba(int(r * a * 255), int(g * a * 255), int(b * a * 255), int(a * 255));
            }
        }
        p.drawImage(QPointF(c.x() - R, c.y() - R), body);
        ring(true);
    }

    // Three ranges of spires: far (pale, hazy), middle, near (almost black), wider than the screen.
    const QColor ridgeColour[3] = { QColor("#3b2a63"), QColor("#1e1436"), QColor("#07050d") };
    const double ridgeBase[3] = { 0.60, 0.70, 0.83 };
    const double ridgeAmp[3] = { 0.10, 0.16, 0.22 };
    for (int k = 0; k < 3; ++k) {
        m_ridge[k] = QImage(w * 2, h, QImage::Format_ARGB32_Premultiplied);
        m_ridge[k].fill(Qt::transparent);
        QPainter p(&m_ridge[k]);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.moveTo(0, h);
        for (int x = 0; x <= m_ridge[k].width(); x += 2) {
            const double u = double(x) / (90.0 + k * 40.0);
            double top = fbm2(u, k * 13.0);
            // Spires: sharp peaks rising from the ridge.
            const double spire = std::pow(std::max(0.0, noise(u * 3.1 + k * 50.0) - 0.62) * 2.6, 2.2);
            top = ridgeBase[k] - ridgeAmp[k] * (top - 0.3) - spire * (0.18 + 0.06 * k);
            path.lineTo(x, top * h);
        }
        path.lineTo(m_ridge[k].width(), h);
        path.closeSubpath();
        QLinearGradient g(0, h * (ridgeBase[k] - ridgeAmp[k]), 0, h);
        g.setColorAt(0, ridgeColour[k]);
        g.setColorAt(1, ridgeColour[k].darker(170));
        p.fillPath(path, g);
    }
    m_floraX.clear();
    for (int i = 0; i < 70; ++i)
        m_floraX.append(gen.generateDouble());

    // A soft glow sprite for spores, plants and stars.
    m_glowSprite = QImage(32, 32, QImage::Format_ARGB32_Premultiplied);
    m_glowSprite.fill(Qt::transparent);
    {
        QPainter p(&m_glowSprite);
        QRadialGradient g(16, 16, 16);
        g.setColorAt(0.0, QColor(255, 255, 255, 255));
        g.setColorAt(0.25, QColor(255, 255, 255, 140));
        g.setColorAt(1.0, QColor(255, 255, 255, 0));
        p.fillRect(0, 0, 32, 32, g);
    }
    m_spores.clear();
    spawnSpores(90, false);
}

void OtherWorld::spawnSpores(int count, bool burst)
{
    auto *gen = QRandomGenerator::global();
    for (int i = 0; i < count && m_spores.size() < kMaxSpores; ++i) {
        const double x = gen->generateDouble();
        m_spores.append({ x, burst ? 0.85 + 0.1 * gen->generateDouble() : 0.3 + 0.7 * gen->generateDouble(),
                          (gen->generateDouble() - 0.5) * 0.01, -(0.008 + 0.02 * gen->generateDouble()) * (burst ? 2.2 : 1.0),
                          0.4 + gen->generateDouble() * (burst ? 1.4 : 1.0), gen->generateDouble() * 6.28, gen->generateDouble(),
                          1.0 });
    }
}

void OtherWorld::tick()
{
    const qint64 now = m_clock.elapsed();
    const double dt = std::min(0.1, (now - m_lastMs) / 1000.0);
    m_lastMs = now;
    m_time += dt;
    m_smoothLevel += (m_level - m_smoothLevel) * std::min(1.0, dt * 6.0);
    m_slowLevel += (m_level - m_slowLevel) * std::min(1.0, dt * 0.7);
    m_beatRest = std::max(0.0, m_beatRest - dt);
    if (m_level - m_slowLevel > 0.12 && m_beatRest <= 0) {
        m_flare = 1.0;
        m_beatRest = 0.3;
        spawnSpores(10 + int(m_level * 18), true);
        if (QRandomGenerator::global()->generateDouble() < 0.18 + 0.3 * m_level) {   // now and then, a shooting star
            auto *g = QRandomGenerator::global();
            m_meteors.append({ 0.2 + 0.7 * g->generateDouble(), 0.05 + 0.2 * g->generateDouble(), -(0.5 + 0.4 * g->generateDouble()),
                               0.18 + 0.1 * g->generateDouble(), 1.0 });
        }
    }
    m_flare = std::max(0.0, m_flare - dt * 1.5);
    // Spores drift up and sway; they fade as they rise. A few new ones always come up from the ground.
    for (Spore &s : m_spores) {
        s.x += (s.vx + 0.004 * std::sin(m_time * 0.8 + s.phase)) * dt * 3.0;
        s.y += s.vy * dt * 3.0 * (1.0 + 1.5 * m_smoothLevel);
        s.life -= dt * 0.06;
    }
    m_spores.erase(std::remove_if(m_spores.begin(), m_spores.end(), [](const Spore &s) { return s.y < 0.05 || s.life <= 0; }),
                   m_spores.end());
    if (m_spores.size() < 70)
        spawnSpores(2, false);
    for (Meteor &m : m_meteors) {
        m.x += m.vx * dt;
        m.y += m.vy * dt;
        m.life -= dt * 1.2;
    }
    m_meteors.erase(std::remove_if(m_meteors.begin(), m_meteors.end(), [](const Meteor &m) { return m.life <= 0; }), m_meteors.end());
    update();
}

QImage OtherWorld::render(int w, int h, double t, double level, double flare)
{
    if (m_built != QSize(w, h))
        build(w, h);
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&img);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(0, 0, m_sky);

    // The nebula drifts and breathes with the music.
    p.setOpacity(0.55 + 0.35 * level + 0.2 * flare);
    p.drawImage(QPointF(-std::fmod(t * 2.0, double(m_nebula.width() - w)), 0), m_nebula);
    p.setOpacity(1);

    // Stars twinkle.
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    for (const Star &s : std::as_const(m_stars)) {
        const double tw = 0.55 + 0.45 * std::sin(t * (1.2 + s.b) + s.phase);
        p.setOpacity(std::clamp(s.b * tw, 0.0, 1.0));
        const double size = 1.0 + 1.6 * s.b;
        p.drawImage(QRectF(s.x * w - size, s.y * h - size, size * 2, size * 2), m_glowSprite);
    }
    // Shooting stars.
    for (const Meteor &m : std::as_const(m_meteors)) {
        QLinearGradient g(m.x * w, m.y * h, (m.x - m.vx * 0.25) * w, (m.y - m.vy * 0.25) * h);
        g.setColorAt(0, QColor(220, 240, 255, int(220 * m.life)));
        g.setColorAt(1, QColor(220, 240, 255, 0));
        p.setOpacity(1);
        p.setPen(QPen(QBrush(g), 1.6));
        p.drawLine(QPointF(m.x * w, m.y * h), QPointF((m.x - m.vx * 0.25) * w, (m.y - m.vy * 0.25) * h));
    }
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setOpacity(1);

    // Two small moons crossing the sky.
    auto moon = [&](double speed, double y, double r, const QColor &c) {
        const double x = std::fmod(0.15 + t * speed, 1.3) - 0.15;
        QRadialGradient g(x * w - r * 0.4, y * h - r * 0.4, r * 1.4);
        g.setColorAt(0, c.lighter(150));
        g.setColorAt(0.6, c);
        g.setColorAt(1, c.darker(300));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(QPointF(x * w, y * h), r, r);
    };
    p.setRenderHint(QPainter::Antialiasing);
    moon(0.004, 0.16, h * 0.022, QColor("#d9c7ff"));
    moon(0.0065, 0.28, h * 0.013, QColor("#9ee8de"));

    // The gas giant, low over the horizon, rising and setting very slowly; its glow pulses with the music.
    const double py = h * (0.40 + 0.04 * std::sin(t * 0.02));
    const QPointF pc(w * 0.70, py);
    QRadialGradient halo(pc, m_planet.height() * 0.55);
    halo.setColorAt(0.0, QColor(150, 120, 255, int(40 + 50 * level)));
    halo.setColorAt(1.0, QColor(150, 120, 255, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(pc, m_planet.height() * 0.55, m_planet.height() * 0.55);
    p.drawImage(QPointF(pc.x() - m_planet.width() / 2.0, pc.y() - m_planet.height() / 2.0), m_planet);

    // The ridges drift past at different speeds (parallax): it feels like travelling slowly.
    const double speeds[3] = { 1.5, 3.5, 7.0 };
    for (int k = 0; k < 3; ++k) {
        const double off = std::fmod(t * speeds[k], double(m_ridge[k].width() - w));
        p.drawImage(QPointF(-off, 0), m_ridge[k]);
        if (k == 1) {   // haze between the far ranges and the near one
            QLinearGradient haze(0, h * 0.55, 0, h);
            haze.setColorAt(0, QColor(90, 220, 210, 0));
            haze.setColorAt(1, QColor(90, 220, 210, int(30 + 30 * level)));
            p.fillRect(0, 0, w, h, haze);
        }
    }
    // Luminous plants on the near ridge, pulsing with the music.
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    const double nearOff = std::fmod(t * speeds[2], double(m_ridge[2].width() - w));
    for (int i = 0; i < m_floraX.size(); ++i) {
        const double x = m_floraX[i] * m_ridge[2].width() - nearOff;
        if (x < -10 || x > w + 10)
            continue;
        // Find the ridge's top here by sampling its alpha.
        int y = int(h * 0.6);
        const int xi = std::clamp(int(x + nearOff), 0, m_ridge[2].width() - 1);
        while (y < h - 1 && qAlpha(m_ridge[2].pixel(xi, y)) < 128)
            ++y;
        const double pulse = 0.4 + 0.6 * (0.5 + 0.5 * std::sin(t * 2.0 + i)) * (0.4 + level) + 0.5 * flare;
        p.setOpacity(std::clamp(pulse, 0.0, 1.0));
        const double size = 3.0 + 3.0 * (i % 3) + 5.0 * level;
        const QColor tint = i % 4 == 0 ? QColor(255, 120, 230) : QColor(80, 255, 220);
        QImage sprite = m_glowSprite;
        {
            QPainter sp(&sprite);
            sp.setCompositionMode(QPainter::CompositionMode_SourceIn);
            sp.fillRect(sprite.rect(), tint);
        }
        p.drawImage(QRectF(x - size, y - size * 0.9, size * 2, size * 2), sprite);
    }
    // Spores of light rising from the ground.
    for (const Spore &s : std::as_const(m_spores)) {
        const double glowAmt = std::clamp(s.life * (0.45 + 0.55 * level + 0.4 * flare) * (0.6 + 0.4 * std::sin(t * 3 + s.phase)), 0.0, 1.0);
        p.setOpacity(glowAmt);
        const double size = (2.0 + 4.5 * s.size) * (1.0 + 0.6 * level);
        p.drawImage(QRectF(s.x * w - size, s.y * h - size, size * 2, size * 2), m_glowSprite);
    }
    p.end();
    return img;
}

QSGNode *OtherWorld::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(old);
    if (width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
    }
    // Keep the screen's shape: render at a height of 360 and the matching width.
    const int h = kHeight;
    const int w = std::clamp(int(kHeight * width() / std::max(1.0, height())), 320, 1280);
    Q_UNUSED(kWidth)
    node->setTexture(window()->createTextureFromImage(render(w, h, m_time, m_smoothLevel, m_flare)));
    node->setRect(boundingRect());
    return node;
}
