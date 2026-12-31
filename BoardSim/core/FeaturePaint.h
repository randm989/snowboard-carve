// How the shapes on a run are painted, shared by the browser page and Unreal. Nothing here changes the ride.
#pragma once
#include "Layout.h"
#include <array>
#include <vector>

namespace board {

// A rock on the run is a low smooth mound to the ride. It is drawn as a few cracked stones on that mound, with snow
// lying over their tops and drifted against the edge, so that no two show the same outline.
struct RockLook {
    double rise;  // above the mound, m
    double tone;  // the grey that the ink pass reads: pale where snow lies, dark on bare stone
};
inline RockLook rockLook(const Feature& f, double x, double y) {
    const auto chance = [](double p, double q) { const double n = std::sin(p * 12.9898 + q * 78.233) * 4375.85; return n - std::floor(n); };
    const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
    const double u = (x - f.x0) / (f.x1 - f.x0) - 0.5, v = (y - f.y0) / (f.y1 - f.y0) - 0.5;
    const double low = std::min(1.0, 4 * (u * u + v * v));  // 0 at the top, 1 at the snow
    // Which stone this is, and how far it is to the crack beside it. They are about 0.7 m across.
    const double a = x * 1.35, b = y * 1.55;
    double first = 9, second = 9, stone = 0;
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j) {
            const double ca = std::floor(a) + i, cb = std::floor(b) + j, away = std::hypot(ca + 0.15 + 0.7 * chance(ca, cb) - a, cb + 0.15 + 0.7 * chance(cb + 7, ca) - b);
            if (away < first) { second = first; first = away; stone = chance(ca + 3, cb + 5); }
            else second = std::min(second, away);
        }
    const double whole = ease((second - first) / 0.22);  // 0 in a crack
    const double wave = std::sin(x * 4.1 + 1.7 * std::sin(y * 2.3)) * 0.6 + std::sin(y * 5.3 + 1.3 * std::sin(x * 3.1 + 2)) * 0.4;
    const double face = ease(0.3 - 2.2 * u);  // the uphill side, which riders see: left barer, or the rock would look like a hole
    const double top = ease((0.5 * wave + 0.9 * stone - 0.32 - 0.3 * low - 0.55 * face) / 0.25) * whole, drift = ease((low + 0.2 * wave * (1 - face) - 0.80 - 0.18 * face) / 0.16);
    const double bare = (0.10 + 0.24 * stone) * (0.35 + 0.65 * whole), snow = std::max(top, drift);
    return {(0.03 + 0.12 * stone) * whole * std::sqrt(1 - low), bare + (0.84 - bare) * snow};
}

struct PaintStrip { double x0, x1, y0, y1; };

// Dye on a jump, as in a real park: a band along the lip and a short line down each side.
inline std::array<PaintStrip, 3> lipPaint(const Feature& f) {
    constexpr double in = 0.02, band = 0.45, line = 0.14, down = 2.2;
    const double lip = f.x1 - in;
    return {{{lip - band, lip, f.y0 + in, f.y1 - in}, {lip - down, lip - band, f.y0 + in, f.y0 + in + line}, {lip - down, lip - band, f.y1 - in - line, f.y1 - in}}};
}

// The worn sheet that a board slides on, between the black edges and ends of a box.
inline PaintStrip boxDeck(const Feature& f) { return {f.x0 + 0.12, f.x1 - 0.12, f.y0 + 0.16, f.y1 - 0.16}; }
inline constexpr double deckTone = 0.42;  // pale enough for the ink pass to leave it grey

// A rail as it is drawn: one round tube, or two side by side when it is wide, on posts. Three corners to a triangle, and
// cross(b - c, a - c) points out of the metal. `hill` gives the height of the snow.
template <class Hill> std::vector<Vec3> railShape(const Feature& f, Hill hill) {
    std::vector<Vec3> all;
    constexpr int sides = 8;
    const auto tube = [&](const Vec3& a, const Vec3& b, const Vec3& across, const Vec3& over, double r) {
        const auto at = [&](const Vec3& c, int i) { const double t = 6.28318530718 * i / sides; return c + across * (r * std::cos(t)) + over * (r * std::sin(t)); };
        const auto add = [&](const Vec3& p, const Vec3& q, const Vec3& s, const Vec3& out) { const bool right = dot(cross(q - s, p - s), out) > 0; all.push_back(p); all.push_back(right ? q : s); all.push_back(right ? s : q); };
        for (int i = 0; i < sides; ++i) {
            const Vec3 out = at(a, i) + at(a, i + 1) - a * 2;
            add(at(a, i), at(b, i), at(a, i + 1), out);
            add(at(a, i + 1), at(b, i), at(b, i + 1), out);
            add(a, at(a, i), at(a, i + 1), a - b);
            add(b, at(b, i), at(b, i + 1), b - a);
        }
    };
    const double middle = (f.y0 + f.y1) / 2, r = f.bar < 0.2 ? f.bar / 2 : 0.045, out = f.bar / 2 - r;
    const int parts = std::max(1, int(std::ceil(f.x1 - f.x0)));  // it follows the hill, a metre at a time
    for (int which = 0; which < (out > 0.01 ? 2 : 1); ++which) {
        const double y = middle + (which ? out : -out);
        const auto top = [&](int i) { const double x = f.x0 + (f.x1 - f.x0) * i / parts; return Vec3{x, y, hill(x, middle) + f.height - r}; };
        for (int i = 0; i < parts; ++i) tube(top(i), top(i + 1), {0, 1, 0}, {0, 0, 1}, r);
        const int posts = std::max(2, int((f.x1 - f.x0) / 2.5 + 0.5) + 1);
        for (int i = 0; i < posts; ++i) {
            const double x = f.x0 + 0.3 + (f.x1 - f.x0 - 0.6) * i / (posts - 1);
            tube({x, y, hill(x, middle) - 0.15}, {x, y, hill(x, middle) + f.height - r}, {0, 1, 0}, {1, 0, 0}, 0.03);
        }
    }
    return all;
}

// A painted line as it lies on the hill, just above it: three corners after three. A brush leaves no straight edge, so its width wavers a little.
template <class Hill> std::vector<Vec3> dyeShape(const Dye& d, Hill hill) {
    std::vector<Vec3> at, out;
    for (size_t i = 0; i + 1 < d.through.size(); ++i) {
        const Vec3 &a = d.through[i], &b = d.through[i + 1];
        const int n = std::max(1, int(std::ceil(std::hypot(b.x - a.x, b.y - a.y) / 0.5)));
        for (int k = i ? 1 : 0; k <= n; ++k) at.push_back({a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n, 0});
    }
    constexpr double above = 0.04;
    const int across = std::max(1, int(std::ceil(d.wide / 0.4)));
    std::vector<Vec3> row, last;
    for (size_t i = 0; i < at.size(); ++i) {
        const Vec3 &a = at[i ? i - 1 : 0], &b = at[std::min(i + 1, at.size() - 1)];
        const double l = std::max(1e-6, std::hypot(b.x - a.x, b.y - a.y)), nx = -(b.y - a.y) / l, ny = (b.x - a.x) / l;
        const auto waver = [&](double side) { return d.wide / 2 * (d.wide < 0.9 ? 1 + 0.12 * std::sin(1.9 * at[i].x + 2.3 * at[i].y + 2 * side) + 0.08 * std::sin(4.7 * at[i].x - 3.1 * at[i].y + side) : 1); };
        const double left = -waver(-1), right = waver(1);
        row.clear();
        for (int k = 0; k <= across; ++k) { const double o = left + (right - left) * k / across, x = at[i].x + nx * o, y = at[i].y + ny * o; row.push_back({x, y, hill(x, y) + above}); }
        if (i) for (int k = 0; k < across; ++k) for (const Vec3& p : {last[size_t(k)], last[size_t(k) + 1], row[size_t(k)], last[size_t(k) + 1], row[size_t(k) + 1], row[size_t(k)]}) out.push_back(p);
        last = row;
    }
    return out;
}

}  // namespace board
