// The scarf colours that tell riders apart in company. Nothing else in the picture is coloured, so
// each is one strong dye that Look/ink.hlsl lets through. The first is the red that everybody wears
// alone. Standard C++17, no engine dependency.
#pragma once
#include <cmath>

namespace scarf {

struct Dye {
    const char* name;
    float worn[3];   // the cloth, before light falls on it
    float shown[3];  // the same colour as it comes out on the paper, for menus and names. Display values.
};
constexpr int dyes = 8;  // as many as Together::seats
inline constexpr Dye dye[dyes] = {
    {"red", {0.53f, 0.20f, 0.10f}, {0.74f, 0.23f, 0.12f}},
    {"blue", {0.03f, 0.13f, 0.62f}, {0.13f, 0.30f, 0.66f}},
    {"yellow", {0.68f, 0.47f, 0.02f}, {0.78f, 0.57f, 0.09f}},
    {"green", {0.05f, 0.40f, 0.07f}, {0.17f, 0.46f, 0.20f}},
    {"purple", {0.26f, 0.05f, 0.46f}, {0.42f, 0.20f, 0.56f}},
    {"turquoise", {0.02f, 0.44f, 0.40f}, {0.08f, 0.50f, 0.50f}},
    {"pink", {0.70f, 0.10f, 0.32f}, {0.83f, 0.31f, 0.50f}},
    {"lime", {0.34f, 0.52f, 0.02f}, {0.45f, 0.58f, 0.10f}},
};
inline const Dye& of(int which) { return dye[which >= 0 && which < dyes ? which : 0]; }

// The other riders' corners carry one number, a grey from 0 to 1. From 2 on it says a dye and how
// much light there is on it instead.
inline float tone(int which, double light) { return float(2 * (which + 1) + (light < 0 ? 0 : light > 1 ? 1 : light)); }
inline bool dyed(float tone) { return tone >= 2; }
inline float lit(float tone, double by) { const float base = 2 * std::floor(tone / 2); return base + (tone - base) * float(by); }
inline constexpr float lamp = -1;  // the tone of a lamp that shines, whose colour ink.hlsl knows and does not let the night dim
inline void color(float tone, float (&rgb)[3]) {
    if (tone == lamp) { rgb[0] = 1; rgb[1] = 0.93f; rgb[2] = 0.5f; return; }
    if (!dyed(tone)) { rgb[0] = rgb[1] = rgb[2] = tone < 0 ? 0 : tone > 1 ? 1 : tone; return; }
    const int which = int(tone / 2) - 1;
    for (int i = 0; i < 3; ++i) rgb[i] = of(which).worn[i] * (tone - 2 * float(which + 1));
}

}  // namespace scarf
