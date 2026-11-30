#include "visual/BlueFlames.h"

#include <QQuickWindow>
#include <QRandomGenerator>
#include <QSGImageNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kWidth = 320;          // drawn this wide and scaled up; the height follows the item's shape
constexpr double kTau = 6.283185307179586;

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

double smoothstep(double e0, double e1, double x)
{
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

struct Px { float r = 0, g = 0, b = 0, a = 0; };   // premultiplied
}

BlueFlames::BlueFlames(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    m_table.resize(256 * 256);
    QRandomGenerator gen(424242);
    for (float &v : m_table)
        v = float(gen.generateDouble());
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &BlueFlames::tick);
}

void BlueFlames::setRunning(bool on)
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

void BlueFlames::setLevel(qreal level)
{
    level = std::clamp(level, 0.0, 1.0);
    if (qFuzzyCompare(level, m_level))
        return;
    m_level = level;
    emit levelChanged();
}

double BlueFlames::noise2(double x, double y) const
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

double BlueFlames::fbm2(double x, double y) const
{
    return noise2(x, y) * 0.5 + noise2(x * 2.02 + 5.2, y * 2.02 + 1.3) * 0.3 + noise2(x * 4.1 + 9.7, y * 4.1 + 3.1) * 0.2;
}

double BlueFlames::fbmSoft(double x, double y) const
{
    return noise2(x, y) * 0.65 + noise2(x * 2.1 + 3.7, y * 2.1 + 8.2) * 0.35;
}

void BlueFlames::tick()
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

    // Sparks: a few always, more when loud, a burst on each beat.
    auto *rng = QRandomGenerator::global();
    const double lift = 0.30 + 0.16 * m_smoothLevel + 0.10 * m_flare;
    // Embers leave from inside the flames and burn out before they climb far.
    m_sparkDebt += dt * (1.0 + 9.0 * m_smoothLevel + 30.0 * m_flare);
    while (m_sparkDebt >= 1.0 && m_sparks.size() < 90) {
        m_sparkDebt -= 1.0;
        m_sparks.append({ float(rng->generateDouble()), float(lift * (0.25 + 0.6 * rng->generateDouble())),
                          float((rng->generateDouble() - 0.5) * 0.05), float(0.22 + 0.30 * rng->generateDouble()),
                          float(0.5 + 0.9 * rng->generateDouble()), 0.0f });
    }
    m_sparkDebt = std::min(m_sparkDebt, 1.0);
    for (Spark &s : m_sparks) {
        s.age += float(dt);
        s.x += float((s.vx + 0.025 * std::sin(s.age * 3.1 + s.life * 7.0)) * dt);
        s.y += float(s.vy * dt);
        s.vy *= float(1.0 - 0.18 * dt);
    }
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(),
                                  [](const Spark &s) { return s.age >= s.life || s.y > 1.0f || s.x < 0 || s.x > 1; }),
                   m_sparks.end());
    update();
}

QImage BlueFlames::render(int width, int height, double t, double level, double flare, const QVector<Spark> &sparks) const
{
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    if (width < 4 || height < 4)
        return img;

    const double lift = 0.30 + 0.16 * level + 0.10 * flare;   // the tallest tongues reach this share of the height

    // Tongues: big, slow ones and small, quick ones between them; separate, pointed peaks (sharpened sines,
    // nudged by noise) whose heights wander.
    QVector<double> tongue(width);
    double tallest = 0;
    for (int x = 0; x < width; ++x) {
        const double u = double(x) / width;
        const double big = std::pow(0.5 + 0.5 * std::sin(u * kTau * 5.5 + noise2(u * 4.0, t * 0.5) * 6.0), 2.2);
        const double small = std::pow(0.5 + 0.5 * std::sin(u * kTau * 15.0 + noise2(u * 9.0 + 3.0, t * 0.9) * 7.0), 2.6);
        const double shape = std::max(0.35 + 0.65 * big, 0.25 + 0.45 * small);
        tongue[x] = std::clamp(lift * shape * (0.7 + 0.6 * noise2(u * 12.0 + 3.0, t * 1.6)), 0.04, 1.0);
        tallest = std::max(tallest, tongue[x]);
    }

    // Smoke, at half resolution (it is soft anyway), rising from the tongues' tips.
    const int sw = std::max(2, width / 2), sh = std::max(2, height / 2);
    QVector<Px> smoke(sw * sh);
    const double smokeFrom = lift * 0.45;
    const double thickness = 0.50 + 0.35 * level + 0.15 * flare;
    for (int y = 0; y < sh; ++y) {
        const double h = 1.0 - (y + 0.5) / sh;
        if (h < smokeFrom)
            continue;
        const double rise = smoothstep(smokeFrom, smokeFrom + lift * 0.9, h);   // fades in above the flames
        const double thin = std::pow(1.0 - h, 1.3);                            // and thins out towards the top
        const double lit = std::clamp(1.0 - (h - lift) / 0.35, 0.0, 1.0);     // lit blue from below
        const double cr = 0.52 - 0.24 * lit, cg = 0.56 - 0.10 * lit, cb = 0.64 + 0.26 * lit;
        for (int x = 0; x < sw; ++x) {
            const double px = double(x) / sw * 4.5;
            const double warp = fbmSoft(px * 0.9 + 21.0, h * 2.2 - t * 0.16) - 0.5;
            const double d = fbm2(px + warp * 2.4 + t * 0.03, h * 2.6 - t * 0.45);
            // Billows, plus thin curling wisps along the turbulence's ridges.
            const double ridge = 1.0 - std::abs(2.0 * fbmSoft(px * 1.6 + warp * 3.0 + 7.0, h * 3.4 - t * 0.6) - 1.0);
            const double wisps = ridge * ridge * ridge * ridge;
            const double column = 0.55 + 0.45 * noise2(px * 1.3 + 40.0, t * 0.2);
            const double a = (smoothstep(0.46, 0.78, d) * 0.7 + wisps * 0.45) * column * rise * thin * thickness;
            if (a <= 0.003)
                continue;
            smoke[y * sw + x] = { float(cr * a), float(cg * a), float(cb * a), float(a) };
        }
    }

    const double glowStrength = 0.16 + 0.22 * level + 0.15 * flare;
    for (int y = 0; y < height; ++y) {
        const double h = 1.0 - double(y) / height;   // 0 at the bottom, 1 at the top
        const double hn = h / lift;                  // turbulence scaled to the flames' height
        const double glow = std::exp(-h / (lift * 0.8)) * glowStrength;
        // Where this row falls in the smoke buffer (bilinear).
        const double sy = std::clamp((y + 0.5) / height * sh - 0.5, 0.0, double(sh - 1));
        const int sy0 = int(sy), sy1 = std::min(sh - 1, sy0 + 1);
        const float fy = float(sy - sy0);
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < width; ++x) {
            // Glow on the ground and in the air around the fire.
            Px out { float(0.05 * glow), float(0.20 * glow), float(0.72 * glow), float(glow * 0.9) };
            // Smoke over the glow.
            const double sx = std::clamp((x + 0.5) / width * sw - 0.5, 0.0, double(sw - 1));
            const int sx0 = int(sx), sx1 = std::min(sw - 1, sx0 + 1);
            const float fx = float(sx - sx0);
            const Px &p00 = smoke[sy0 * sw + sx0], &p10 = smoke[sy0 * sw + sx1];
            const Px &p01 = smoke[sy1 * sw + sx0], &p11 = smoke[sy1 * sw + sx1];
            auto mix = [&](float Px::*c) {
                return (p00.*c * (1 - fx) + p10.*c * fx) * (1 - fy) + (p01.*c * (1 - fx) + p11.*c * fx) * fy;
            };
            const float sa = mix(&Px::a);
            if (sa > 0) {
                out = { mix(&Px::r) + out.r * (1 - sa), mix(&Px::g) + out.g * (1 - sa), mix(&Px::b) + out.b * (1 - sa),
                        sa + out.a * (1 - sa) };
            }
            // Flames over everything.
            if (h < tallest * 1.25) {
                const double u = double(x) / width * 12.0;
                // Domain warp: turbulence pushed sideways by more turbulence makes the curling, licking motion.
                const double wx = fbm2(u * 0.7 + 11.0, hn * 1.6 - t * 2.2) - 0.5;
                const double n = fbm2(u + wx * 1.8, hn * 1.9 - t * 3.8);   // stretched upwards, rising fast
                const double shape = 1.0 - h / tongue[x];                  // 1 at the root, 0 at the tongue's tip
                double heat = shape * 1.05 + (n - 0.5) * 1.2;
                heat *= 0.60 + 0.12 * level + 0.20 * flare;                 // white stays a thin core, even when loud
                heat += std::max(0.0, 0.16 - hn * 2.0) * (0.6 + 0.25 * level);   // the hot root along the bottom
                if (heat > 0.02) {
                    double r, g, b, a;
                    colourOf(heat, r, g, b, a);
                    const float fa = float(std::clamp(a, 0.0, 1.0));
                    out = { float(r * fa) + out.r * (1 - fa), float(g * fa) + out.g * (1 - fa),
                            float(b * fa) + out.b * (1 - fa), fa + out.a * (1 - fa) };
                }
            }
            if (out.a <= 0.002)
                continue;
            const auto c = [](float v) { return int(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            line[x] = qRgba(c(out.r), c(out.g), c(out.b), c(out.a));
        }
    }

    // Sparks: small bright embers, fading as they cool.
    auto add = [&](int x, int y, double v) {
        if (x < 0 || y < 0 || x >= width || y >= height || v <= 0)
            return;
        QRgb &p = reinterpret_cast<QRgb *>(img.scanLine(y))[x];
        const auto up = [v](int c, double k) { return std::min(255, c + int(v * k * 255)); };
        p = qRgba(up(qRed(p), 0.62), up(qGreen(p), 0.86), up(qBlue(p), 1.0), up(qAlpha(p), 1.0));
    };
    for (const Spark &s : sparks) {
        const double left = std::clamp(1.0 - s.age / s.life, 0.0, 1.0);
        const double v = left * left * (0.6 + 0.4 * level);   // cools quickly
        const int x = int(s.x * width), y = int((1.0 - s.y) * height);
        add(x, y, v);
        add(x, y + 1, v * 0.5);    // a short streak below, the way it came
        add(x, y + 2, v * 0.2);
    }
    return img;
}

QSGNode *BlueFlames::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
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
    const int h = std::clamp(int(std::lround(kWidth * height() / width())), 90, 320);
    node->setTexture(window()->createTextureFromImage(render(kWidth, h, m_phase, m_smoothLevel, m_flare, m_sparks)));
    node->setRect(boundingRect());
    return node;
}
