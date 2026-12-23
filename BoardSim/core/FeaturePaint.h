// How the shapes on a run are painted, shared by the browser page and Unreal. Nothing here changes the ride.
#pragma once
#include "Layout.h"
#include <array>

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

}  // namespace board
