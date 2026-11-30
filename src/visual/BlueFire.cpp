#include "visual/BlueFire.h"

#include <QQuickWindow>
#include <QRandomGenerator>
#include <QSGImageNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kWidth = 360;
constexpr int kHeight = 72;

// Gas-flame colours by heat (0…1): transparent → deep blue → electric blue → cyan → blue-white core.
struct Stop { double at, r, g, b, a; };
constexpr Stop kPalette[] = {
    { 0.00, 0.00, 0.02, 0.10, 0.00 },
    { 0.18, 0.02, 0.06, 0.45, 0.35 },
    { 0.38, 0.05, 0.25, 0.95, 0.75 },
    { 0.62, 0.18, 0.62, 1.00, 0.92 },
    { 0.82, 0.62, 0.90, 1.00, 1.00 },
    { 1.00, 0.95, 0.98, 1.00, 1.00 },
};

void colourOf(double heat, double &r, double &g, double &b, double &a)
{
    heat = std::clamp(heat, 0.0, 1.0);
    for (int i = 1; i < int(std::size(kPalette)); ++i) {
        if (heat <= kPalette[i].at) {
            const Stop &p = kPalette[i - 1], &q = kPalette[i];
            const double m = (heat - p.at) / (q.at - p.at);
            r = p.r + (q.r - p.r) * m;
            g = p.g + (q.g - p.g) * m;
            b = p.b + (q.b - p.b) * m;
            a = p.a + (q.a - p.a) * m;
            return;
        }
    }
    r = g = b = a = 1;
}
}

BlueFire::BlueFire(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    m_table.resize(256 * 256);
    QRandomGenerator gen(424242);
    for (float &v : m_table)
        v = float(gen.generateDouble());
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &BlueFire::tick);
}

void BlueFire::setRunning(bool on)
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

void BlueFire::setLevel(qreal level)
{
    level = std::clamp(level, 0.0, 1.0);
    if (qFuzzyCompare(level, m_level))
        return;
    m_level = level;
    emit levelChanged();
}

double BlueFire::noise2(double x, double y) const
{
    const double fx = std::floor(x), fy = std::floor(y);
    const int ix = int(fx) & 255, iy = int(fy) & 255;
    const double tx = x - fx, ty = y - fy;
    const double sx = tx * tx * (3 - 2 * tx), sy = ty * ty * (3 - 2 * ty);
    auto at = [this](int i, int j) { return double(m_table[(j & 255) * 256 + (i & 255)]); };
    const double a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * sx;
    const double b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * sx;
    return a + (b - a) * sy;
}

double BlueFire::fbm2(double x, double y) const
{
    return noise2(x, y) * 0.5 + noise2(x * 2.02 + 5.2, y * 2.02 + 1.3) * 0.3 + noise2(x * 4.1 + 9.7, y * 4.1 + 3.1) * 0.2;
}

void BlueFire::tick()
{
    const qint64 now = m_clock.elapsed();
    const double dt = std::min(0.1, (now - m_lastMs) / 1000.0);
    m_lastMs = now;
    m_smoothLevel += (m_level - m_smoothLevel) * std::min(1.0, dt * 10.0);
    m_slowLevel += (m_level - m_slowLevel) * std::min(1.0, dt * 0.7);
    m_beatRest = std::max(0.0, m_beatRest - dt);
    if (m_level - m_slowLevel > 0.12 && m_beatRest <= 0) {
        m_flare = std::min(1.0, m_flare + 0.6);
        m_beatRest = 0.2;
    }
    m_flare = std::max(0.0, m_flare - dt * 2.2);
    m_phase += dt * (1.0 + 0.8 * m_smoothLevel);
    update();
}

QImage BlueFire::render(int width, int height, double t, double level, double flare) const
{
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const double lift = 0.5 + 0.42 * level + 0.25 * flare;   // how high the flames reach (share of the height)
    // Tongues along the bar: separate, pointed peaks whose heights wander (a sharpened sine, nudged by noise).
    QVector<double> tongue(width);
    for (int x = 0; x < width; ++x) {
        const double u = double(x) / width;
        const double wave = 0.5 + 0.5 * std::sin(u * 52.0 + noise2(u * 7.0, t * 0.7) * 7.0);
        const double peaks = std::pow(wave, 2.4);
        tongue[x] = std::clamp(lift * (0.28 + 0.72 * peaks) * (0.65 + 0.7 * noise2(u * 14.0 + 3.0, t * 1.6)), 0.06, 1.0);
    }
    for (int y = 0; y < height; ++y) {
        const double h = 1.0 - double(y) / height;   // 0 at the bottom, 1 at the top
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const double u = double(x) / width * 16.0;   // fine across…
            // Domain warp: turbulence pushed sideways by more turbulence makes the curling, licking motion.
            const double wx = fbm2(u * 0.7 + 11.0, h * 1.6 - t * 2.2) - 0.5;
            const double n = fbm2(u + wx * 1.8, h * 1.9 - t * 3.8);   // …stretched upwards, rising fast
            const double shape = 1.0 - h / tongue[x];                  // 1 at the base, 0 at the tongue's tip
            double heat = shape * 1.05 + (n - 0.5) * 1.2;
            heat *= 0.62 + 0.18 * level + 0.22 * flare;   // white stays a thin core, even when loud
            heat += std::max(0.0, 0.25 - h * 3.0) * (0.6 + 0.4 * level);   // the hot root along the bar
            if (heat <= 0.02)
                continue;
            double r, g, b, a;
            colourOf(heat, r, g, b, a);
            const double edge = std::clamp(std::min(double(x), double(width - 1 - x)) / 10.0, 0.0, 1.0);   // soft ends
            a *= edge;
            const int A = int(std::clamp(a, 0.0, 1.0) * 255);
            line[x] = qRgba(int(r * A), int(g * A), int(b * A), A);   // premultiplied
        }
    }
    return img;
}

QSGNode *BlueFire::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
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
    node->setTexture(window()->createTextureFromImage(render(kWidth, kHeight, m_phase, m_smoothLevel, m_flare)));
    node->setRect(boundingRect());
    return node;
}
