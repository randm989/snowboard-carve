// How the shapes on a run are painted, shared by the browser page and Unreal. Nothing here changes the ride.
#pragma once
#include "Layout.h"
#include <array>

namespace board {

// A rock on the run is a low smooth mound to the ride. It is drawn as a few broken blocks on that mound.
struct RockLook {
    double rise;  // above the mound, m
    double tone;  // the grey that the ink pass reads: pale where snow lies on a block, dark on bare stone
};
inline RockLook rockLook(const Feature& f, double x, double y) {
    const auto chance = [](double p, double q) { const double n = std::sin(p * 12.9898 + q * 78.233) * 4375.85; return n - std::floor(n); };
    const double u = (x - f.x0) / (f.x1 - f.x0) - 0.5, v = (y - f.y0) / (f.y1 - f.y0) - 0.5;
    const double low = std::min(1.0, 4 * (u * u + v * v));  // 0 at the top, 1 at the snow
    // Blocks about half a metre wide, turned a little so that they do not line up with the hill.
    const double a = (x * 0.86 + y * 0.5) * 1.9, b = (y * 0.86 - x * 0.5) * 2.3, block = chance(std::floor(a), std::floor(b));
    const double edge = std::min(std::min(a - std::floor(a), std::floor(a) + 1 - a), std::min(b - std::floor(b), std::floor(b) + 1 - b));
    const bool snowy = block > 0.35 && low < 0.8 && edge > 0.16;
    return {(0.03 + 0.15 * block) * std::sqrt(1 - low), snowy ? 0.82 : 0.05 + 0.24 * chance(std::floor(a * 2) + 3, std::floor(b * 2))};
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
