// Spindrift: a horn of rock and snow on the bowl's outer rim, and the black run off it. The wind has worked on it from one side
// for all of winter. The top is scoured to ice and hard snow, a cornice hangs from its edge, and everything that was blown off
// lies in the face below. Only shapes and numbers here; Mountain.h lays them into the ground. Included by Mountain.h.
//
// `u` runs down the face and `v` to the rider's right, in metres, from the start.
#pragma once
#include <algorithm>
#include <cmath>

namespace board::peak {

inline constexpr const char* name = "Spindrift";
inline constexpr double x0 = 235, y0 = -2985, way = 0.7853981634, c = 0.7071067812;
inline double uOf(double x, double y) { return ((x - x0) + (y - y0)) * c; }
inline double vOf(double x, double y) { return ((y - y0) - (x - x0)) * c; }
inline double xAt(double u, double v) { return x0 + (u - v) * c; }
inline double yAt(double u, double v) { return y0 + (u + v) * c; }
inline double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

// The way down, as u and v: along the top, over the cornice where it is low, right of the first band of rock and of the teeth below it, left of the second band.
struct Spot { double u, v; };
inline constexpr Spot line[] = {{4, 0}, {40, 0}, {75, 2}, {105, 10}, {126, 17}, {160, 19}, {215, 20}, {270, 20}, {318, 17}, {362, 17}, {400, 12}, {440, 1}, {480, -12}, {520, -20}, {565, -23}, {590, -17}, {620, -6}, {655, 1}, {680, 0}, {710, -12}, {745, -21}, {775, -13}, {815, -3}, {860, 0}, {900, -2}};

// Bands of rock right across the lower half, one on each of its steps, and the middles of the gaps in them, 9 m wide. No gap lies below another, so there is no way down here without turning hard.
struct Band { double u; double gaps[3]; };
inline constexpr Band bands[] = {{565, {-22, 21, 52}}, {655, {1, -43, 37}}, {745, {-20, 19, -60}}};
inline constexpr double gapHalf = 4.5;

// How high the crest stands, against the top of Long Way Home. The upper half keeps the shape it always had. From the second band of rock on
// the face doesn't lean back any more: it goes down in three steps, each a short breath and then a drop steeper than the last.
inline constexpr double lifted = 42;  // so much higher does it all stand, to have that much to fall
inline double crest(double u) {
    static constexpr double at[][2] = {{-460, -165}, {-42, 218}, {-26, 226}, {14, 222}, {60, 211}, {122, 195.5}, {190, 151.5}, {400, 29}, {450, 8}, {580, -62}, {600, -70}, {672, -113.5}, {690, -122}, {776, -173.5}, {796, -182}, {960, -286}};
    int i = 0;
    while (i < 14 && u > at[i + 1][0]) ++i;
    return lifted + at[i][1] + (at[i + 1][1] - at[i][1]) * (u - at[i][0]) / (at[i + 1][0] - at[i][0]);
}
inline double rounded(double u) { double z = 0; for (int k = -4; k <= 4; ++k) z += crest(u + 3 * k) * (5 - std::abs(k)); return z / 25 - 12.8; }  // everything below the summit lies that much lower since it begins with a drop
// Narrow at the top, wide at the cornice, wider on the face.
inline double half(double u) { return 16 + 31 * ease((u - 45) / 75) + 30 * ease((u - 130) / 130); }
// How far a spot belongs to the face, 0 to 1.
inline double onFace(double u, double v) { return ease((u - 128) / 40) * (1 - ease((u - 430) / 130)) * ease((half(u) + 14 - std::fabs(v)) / 22); }
// A rib of wind-packed snow down the left of the face, and the gully beside it where the blown snow gathers.
inline double rib(double u, double v) { const double d = (v + 34 + 5 * std::sin(u / 38)) / 13; return onFace(u, v) * std::exp(-d * d); }
inline double gully(double u, double v) { const double d = (v - 25 + 6 * std::sin(u / 47)) / 16; return onFace(u, v) * std::exp(-d * d); }

// The lower half, 0 to 1, and how uneven it is: a gully that swings from side to side down its middle, a sharp rib along its left and a rounded one on its right.
inline double below(double u, double v) { return ease((u - 455) / 110) * (1 - ease((u - 830) / 80)) * ease((half(u) + 14 - std::fabs(v)) / 30); }
inline double middle(double u) { return 10 * std::sin((u - 640) / 29); }
inline double folds(double u, double v) {
    const double in = below(u, v), m = middle(u);
    if (in <= 0) return 0;
    const double g = (v - m) / 11, l = std::fabs(v - m + 27) / 13, r = (v - m - 27) / 13, far = (std::fabs(v - m) - 48) / 12;
    return in * (-2.4 * std::exp(-g * g) + 2.6 * std::exp(-l * std::sqrt(l * l + 0.12)) + 2.0 * std::exp(-r * r) - 1.6 * std::exp(-far * far));
}
// The steps don't run straight across. On one side they come sooner, on the other later.
inline double askew(double u, double v) { return ease((u - 500) / 120) * (6 * std::sin(v / 21 + 0.9) + 3 * std::sin(v / 9.5 + u / 60)); }

// The ground once the peak stands on it. It only ever adds, and nothing where the ground is as high already.
inline double raised(double x, double y, double z) {
    const double u = uOf(x, y), v = vOf(x, y);
    if (u < -430 || u > 1010 || std::fabs(v) > 500) return z;
    const double out = std::fabs(v) - half(u), over = out > 5 ? out : out < -5 ? 0 : (out + 5) * (out + 5) / 20;
    const double dish = 1.5 * ease((std::fabs(v - (u > 60 ? 0.12 * (u - 60) : 0)) - 3) / 12) * (1 - ease((u - 95) / 25));  // the top is hollow along its middle, so that nobody slides off its sides
    const double top = rounded(u + askew(u, v)) + folds(u, v) + dish - 0.84 * over + 3.2 * rib(u, v) - 3.0 * gully(u, v), d = top - z, soft = 14;
    return d >= soft ? top : d <= -soft ? z : z + (d + soft) * (d + soft) / (4 * soft);
}

// The cornice: where its edge is, and how far the snow falls away below it.
inline double edge(double v) { return 124 + 2.6 * std::sin(v / 13 + 0.8) + 1.1 * std::sin(v / 5.1) - 0.004 * v * v; }
inline double hang(double v) { return 3.6 * ease((v + 52) / 14) * (1 - ease((v + 4) / 30)) + 1.0 * ease((v + 14) / 14) * (1 - ease((v - 24) / 12)); }
// What it adds to the ground: snow built out toward the edge, then the hollow that the wind keeps scooped below.
inline double cornice(double u, double v) {
    const double a = u - edge(v), h = hang(v);
    if (h <= 0 || a < -16 || a > 46) return 0;
    const double built = 0.32 * h * ease((a + 16) / 15);
    return a <= 0 ? built : built * (1 - ease(a / 0.9)) - 0.68 * h * ease(a / 0.9) * (1 - ease((a - 3) / 43));
}

// How scoured the snow is, 0 to 1: the top and the rib are hard, everything else has soft snow on it.
inline double scoured(double u, double v) {
    const double top = ease((u + 30) / 12) * (1 - ease((u - edge(v) + 2) / 2)) * ease((half(u) + 10 - std::fabs(v)) / 8);
    return std::max(top, ease((rib(u, v) - 0.35) / 0.3));
}
// And how much blown snow lies there, m. Below 0: as much as there was.
inline double blown(double u, double v) {
    const double in = ease((u - edge(v) - 0.5) / 3) * ease((half(u) + 20 - std::fabs(v)) / 14);
    return in <= 0.02 ? -1 : in * (0.16 + 0.14 * gully(u, v)) * (1 - scoured(u, v));
}

// Where the face has run out and the bowl begins, 0 to 1. People come in here faster than anywhere else on the mountain, so the bowl has none of its lips
// here, and the snow changes slowly.
inline double runout(double u, double v) { return ease((u - 880) / 50) * (1 - ease((u - 1160) / 120)) * ease((80 - std::fabs(v)) / 40); }
inline double fromFace(double u) { return 1 - ease((u - 900) / 160); }

// Whether a spot is on the way down, where nothing lies buried that nobody could see.
inline bool ridden(double x, double y) { const double u = uOf(x, y); return u > -40 && u < 920 && std::fabs(vOf(x, y)) < 40; }

}  // namespace board::peak
