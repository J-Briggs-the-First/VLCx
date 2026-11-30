#include "visual/Aurora.h"

#include <QQuickWindow>
#include <QRandomGenerator>
#include <QSGImageNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kWidth = 320;      // drawn at this size, then scaled up with smooth filtering
constexpr int kHeight = 200;

struct Curtain {
    double base;     // where the curtain's edge hangs (0 = top)
    double sway;     // how far the edge waves
    double freq;     // waves along the sky
    double speed;    // how fast they drift
    double rays;     // ray density
    double weight;   // brightness
    double tail;     // how far the rays trail down
};
// Curtains hang from the top: each has a sharp, bright lower edge with rays rising from it.
// Tall curtains: edges low in the sky, rays reaching far up (tail = how fast they fade upwards).
constexpr Curtain kCurtains[] = {
    { 0.80, 0.10, 1.1, 0.045, 56.0, 1.00, 1.45 },
    { 0.64, 0.09, 0.8, -0.030, 76.0, 0.62, 1.15 },
    { 0.88, 0.06, 1.7, 0.070, 104.0, 0.42, 2.0 },
};
}

Aurora::Aurora(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    m_table.resize(1024);
    QRandomGenerator gen(20261130);   // the same sky every time
    for (float &v : m_table)
        v = float(gen.generateDouble());
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &Aurora::tick);
}

void Aurora::setRunning(bool on)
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

void Aurora::setLevel(qreal level)
{
    level = std::clamp(level, 0.0, 1.0);
    if (qFuzzyCompare(level, m_level))
        return;
    m_level = level;
    emit levelChanged();
}

void Aurora::setIntensity(qreal v)
{
    if (qFuzzyCompare(v, m_intensity))
        return;
    m_intensity = v;
    emit intensityChanged();
    update();
}

double Aurora::noise(double x) const
{
    const double fl = std::floor(x);
    const int i = int(fl) & 1023;
    const double f = x - fl;
    const double t = f * f * (3 - 2 * f);   // smoothstep
    return m_table[i] + (m_table[(i + 1) & 1023] - m_table[i]) * t;
}

double Aurora::fbm(double x) const
{
    return noise(x) * 0.55 + noise(x * 2.03 + 17.1) * 0.3 + noise(x * 4.11 + 41.7) * 0.15;
}

void Aurora::tick()
{
    const qint64 now = m_clock.elapsed();
    const double dt = std::min(0.1, (now - m_lastMs) / 1000.0);
    m_lastMs = now;
    // Follow the music softly; a sudden rise above the recent average sends a flare.
    m_smoothLevel += (m_level - m_smoothLevel) * std::min(1.0, dt * 8.0);
    m_slowLevel += (m_level - m_slowLevel) * std::min(1.0, dt * 0.7);
    // A beat: a rise above the recent average (with a short rest between beats). It flares the rays
    // and sends a bright pulse travelling along the curtains, as real auroras ripple.
    const double rise = m_level - m_slowLevel;
    m_beatRest = std::max(0.0, m_beatRest - dt);
    if (rise > 0.12 && m_beatRest <= 0) {
        m_flare = std::max(m_flare, std::min(1.0, 0.35 + rise * 2.5));
        m_pulseX = QRandomGenerator::global()->generateDouble() * 0.6 + 0.2;   // where it starts
        m_pulseAge = 0;
        m_beatRest = 0.22;
    }
    m_flare = std::max(0.0, m_flare - dt * 1.8);
    m_pulseAge += dt;
    m_phase += dt * (0.5 + 1.8 * m_smoothLevel);   // loud passages move faster
    update();
}

QImage Aurora::render(int width, int height, double t, double level, double flare, double pulseX, double pulseAge) const
{
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const double glow = (0.30 + 0.62 * level + 0.32 * flare) * m_intensity;
    // Loud music stretches the rays higher and widens the sway.
    const double reach = 1.0 - 0.35 * level - 0.15 * flare;
    const double swing = 1.0 + 0.8 * level;

    // Per column: each curtain's edge height and ray strength (the curtains vary mostly across the sky).
    struct Column { double edge[3]; double ray[3]; double fold[3]; };
    QVector<Column> cols(width);
    for (int x = 0; x < width; ++x) {
        const double u = double(x) / width;
        for (int k = 0; k < 3; ++k) {
            const Curtain &c = kCurtains[k];
            cols[x].edge[k] = c.base + c.sway * swing * (fbm(u * c.freq * 6.0 + t * c.speed * 6.0 + k * 31.0) - 0.5) * 2.0
                              + 0.03 * std::sin(u * 9.0 + t * 0.7 + k);
            // Rays: fine vertical striations that shimmer sideways; the flare makes them sharper.
            const double r = noise(u * c.rays + t * (0.9 + 0.6 * k) + k * 101.0);
            cols[x].ray[k] = std::pow(r, 1.6 - 0.6 * flare);
            // Folds: brighter and dimmer stretches along the curtain, drifting slowly.
            cols[x].fold[k] = 0.25 + 0.95 * std::pow(fbm(u * 2.2 - t * 0.12 + k * 13.0), 1.6);
            // The beat's pulse: two bright fronts running outwards along the curtain, fading as they go.
            if (pulseAge < 1.4) {
                const double d = std::abs(u - pulseX) - pulseAge * 0.55;
                cols[x].fold[k] += 0.7 * std::exp(-d * d * 260.0) * (1.0 - pulseAge / 1.4);
            }
        }
    }

    for (int y = 0; y < height; ++y) {
        const double v = double(y) / height;
        // Fade in just below the top bar and out under the lowest edge, so it melts into the page.
        const double vmask = std::clamp(v * 14.0, 0.0, 1.0) * std::clamp((1.0 - v) * 6.0, 0.0, 1.0);
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const double u = double(x) / width;
            const double hmask = std::clamp(std::min(u, 1.0 - u) * 6.0, 0.0, 1.0);
            double r = 0, g = 0, b = 0;
            for (int k = 0; k < 3; ++k) {
                const Curtain &c = kCurtains[k];
                const double h = cols[x].edge[k] - v;   // height above the curtain's lower edge
                double i, cr, cg, cb;
                if (h < 0) {
                    // Just below the edge: the glow softens out, through a faint pink-violet fringe (nitrogen).
                    const double fall = std::exp(-h * h * 700.0);
                    const double rays = 0.25 + 0.75 * cols[x].ray[k];
                    i = fall * rays * 0.9;
                    const double m = std::clamp(-h / 0.06, 0.0, 1.0);   // 0 at the edge → 1 a little below
                    cr = 0.55 + 0.30 * m; cg = 1.0 - 0.75 * m; cb = 0.78 - 0.13 * m;
                } else {
                    // The curtain: brightest at the edge, rays rising and fading upwards.
                    const double rays = 0.25 + 0.75 * cols[x].ray[k];
                    i = std::exp(-h * c.tail * reach) * rays * (0.55 + 0.45 * std::exp(-h * 18.0));
                    if (h < 0.05) {                       // the edge: green-white
                        const double m = h / 0.05;
                        cr = 0.55 - 0.40 * m; cg = 1.0; cb = 0.78 - 0.30 * m;
                    } else if (h < 0.38) {                // oxygen green
                        cr = 0.15; cg = 0.95; cb = 0.48;
                    } else {                              // high up: towards red and violet, faint
                        const double m = std::min(1.0, (h - 0.38) / 0.35);
                        cr = 0.15 + 0.55 * m; cg = 0.95 - 0.70 * m; cb = 0.48 + 0.20 * m;
                    }
                }
                i *= c.weight * cols[x].fold[k];
                r += cr * i; g += cg * i; b += cb * i;
            }
            const double m = glow * vmask * hmask;
            const double a = std::clamp(std::max({ r, g, b }) * m, 0.0, 0.9);
            if (a <= 0.004)
                continue;
            auto ch = [m](double c) { return int(std::clamp(c * m, 0.0, 1.0) * 255.0); };
            const int A = int(a * 255.0);
            line[x] = qRgba(std::min(ch(r), A), std::min(ch(g), A), std::min(ch(b), A), A);   // premultiplied
        }
    }
    return img;
}

QSGNode *Aurora::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(old);
    if (width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    const QImage frame = render(kWidth, kHeight, m_phase, m_smoothLevel, m_flare, m_pulseX, m_pulseAge);
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);   // smooth scaling is the point
    }
    node->setTexture(window()->createTextureFromImage(frame));
    node->setRect(boundingRect());
    return node;
}
