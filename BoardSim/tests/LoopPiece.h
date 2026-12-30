// Makes the piece that pieces from 3D models are tried with: a loop, then a tunnel under the hill and out of it into the air, as the
// .obj file that a modelling program would save, and the level it stands on.
#pragma once
#include "../core/Courses.h"
#include <cstdio>
#include <string>

namespace looped {
using namespace board;

inline const char* const level = R"({
  // For trying pieces that come from a 3D model. Not for players yet.
  "format": 1,
  "name": "Test piece",
  "about": "A loop into a tunnel",
  "rating": "double black",
  "length": 480,
  "pitch": [[0, 8], [20, 8], [48, 32], [60, 34], [67, 41], [114, 43], [126, 30], [135, 10], [149, 5], [172, 10], [480, 10]],
  "width": 44,
  "trees": [],
  "woods": 0.35,
  "people": 0,
  "models": [{"file": "loop-tunnel.obj", "x": 60}],
  "hints": [{"x": 20, "name": "The piece", "hint": "Come in straight and stay in the middle. The loop drifts to the right on its way over."}]
}
)";

inline Path path() {
    Path p = levels_::impossible().paths[3];  // its plunge and its loop
    p.from = {0, 0, -0.05};
    p.length = 276;
    p.loopFrom = p.loopTo = p.gateIn = p.gateOut = 0;
    p.drift = {{0, 0}, {90, 0}, {140, 10}, {168, 10}, {180, 0}};  // so that it comes down beside itself
    std::vector<Curve::Key> pitch;
    for (double s = 0; s <= 180; s += 0.5) pitch.push_back({s, p.pitch(s)});
    for (const Curve::Key& k : std::vector<Curve::Key>{{190, -350}, {204, -334}, {226, -334}, {244, -354}, {256, -372}, {266, -376}, {276, -370}}) pitch.push_back(k);
    p.pitch = Curve::through(pitch);
    p.turn = Curve::through({{0, 0}, {200, 0}, {225, 22}, {255, -8}, {270, 0}, {276, 0}});
    p.roll = 0.0;
    p.flat = {{0, 6}, {82, 3}, {165, 3}, {200, 2}, {276, 2.5}};
    p.radius = {{0, 2.5}, {159.9, 2.5}, {174.9, 3.4}, {206, 2.7}, {276, 2.7}};
    p.left = p.right = {{0, 0}, {25, 30}, {82, 30}, {98, 30}, {165.9, 30}, {185, 40}, {200, 88}, {214, 88}, {221, 180}, {257, 180}, {263, 88}, {276, 25}};
    return p;
}

// The whole of it as text. Its zero point is the start of the path, on the snow. -z is ahead, y up.
inline std::string model(double each = 1.5, int perWall = 8, int perFloor = 5) {
    const Path p = path();
    Paths on;
    on.add(p);
    std::string text = "# made by BoardSim/tests/LoopPiece.h\n";
    int spots = 0;
    const auto put = [&](const Vec3& v) { char t[80]; std::snprintf(t, sizeof t, "v %.3f %.3f %.3f\n", v.y, v.z, -v.x); text += t; return ++spots; };
    const auto quad = [&](int a, int b, int c, int d) { char t[80]; std::snprintf(t, sizeof t, "f %d %d %d %d\n", a, b, c, d); text += t; };
    const int rows = int(p.length / each), roof = 3, strips = 2 * perWall + perFloor, wide = strips + roof;
    const auto sAt = [&](int i) { return p.length * i / rows; };
    const auto shut = [&](int i) { return p.left(sAt(i)) > 179.9 && p.right(sAt(i)) > 179.9; };
    const auto spot = [&](int i, int j, Vec3& at, Vec3& out) {
        const double s = sAt(i), l = p.left(s) / 57.29578, r = p.right(s) / 57.29578;
        if (j > strips) {  // the roof between the ends of the two walls
            const double t = double(j - strips) / roof;
            at = on.pointAt(0, s, 1 + r) * (1 - t) + on.pointAt(0, s, -1 - l) * t;
            out = on.normalAt(0, s, 1 + r);
            return;
        }
        const double w = j < perWall ? -(1 + l * (perWall - j) / perWall) : j > perWall + perFloor ? 1 + r * (j - perWall - perFloor) / perWall : -1 + 2.0 * (j - perWall) / perFloor;
        at = on.pointAt(0, s, w);
        out = on.normalAt(0, s, w);
    };
    text += "o piece\n";
    std::vector<int> top, low;
    for (int i = 0; i <= rows; ++i) for (int j = 0; j < wide; ++j) {
        Vec3 at, out;
        spot(i, j, at, out);
        top.push_back(put(at));
        low.push_back(put(at - out * 0.4));
    }
    const auto id = [&](int i, int j) { return size_t(i * wide + j % wide); };
    const auto solid = [&](int i, int j) { return i >= 0 && i < rows && (j < strips || (shut(i) && shut(i + 1))); };
    std::string was;
    for (int i = 0; i < rows; ++i) for (int j = 0; j < wide; ++j) {
        if (!solid(i, j)) continue;
        const bool ice = sAt(i) > 221 && sAt(i) < 257 && (j < perWall - 2 || j > perWall + perFloor + 1);
        if (const std::string is = ice ? "usemtl ice\n" : "usemtl snow\n"; is != was) { text += is; was = is; }
        const size_t a = id(i, j), b = id(i, j + 1), c = id(i + 1, j), d = id(i + 1, j + 1);
        quad(top[a], top[b], top[d], top[c]);
        quad(low[a], low[c], low[d], low[b]);
        if (!solid(i, (j + wide - 1) % wide)) quad(top[a], top[c], low[c], low[a]);
        if (!solid(i, (j + 1) % wide)) quad(top[d], top[b], low[b], low[d]);
        if (!solid(i - 1, j)) quad(top[b], top[a], low[a], low[b]);
        if (!solid(i + 1, j)) quad(top[c], top[d], low[d], low[c]);
    }
    // What is taken out of the hill: the foot of the loop, a ditch down to the tunnel and up out of it, open to the sky, and the tunnel itself.
    const auto body = [&](const char* name, double from, double to, bool open) {
        text += std::string("o ") + name + "\n";
        const int n = int((to - from) / 1.5), round = 20;
        std::vector<int> ring;
        for (int i = 0; i <= n; ++i) {
            const double s = from + (to - from) * i / n;
            Vec3 at, along, right, up;
            on.frameAt(0, s, at, along, right, up);
            const double half = p.flat(s), r = p.radius(s) + 0.2, wall = std::min(p.left(s) / 57.29578, open ? 1.5707 : 3.14159);
            for (int j = 0; j < round; ++j) {
                double across, high;
                if (open && (j == 0 || j == round - 1)) { across = half + r * std::sin(wall); high = 9; if (j == 0) across = -across; }
                else {
                    const double t = open ? 2.0 * (j - 1) / (round - 3) - 1 : 2.0 * (j + 0.5) / round - 1, side = t < 0 ? -1 : 1, a = std::max(0.0, std::fabs(t) - 0.2) / 0.8 * wall;
                    across = side * (half * std::min(1.0, std::fabs(t) / 0.2) + r * std::sin(a));
                    high = r * (1 - std::cos(a)) - 0.2;
                }
                ring.push_back(put(at + right * across + up * high));
            }
        }
        const auto k = [&](int i, int j) { return ring[size_t(i * round + j % round)]; };
        for (int i = 0; i < n; ++i) for (int j = 0; j < round; ++j) quad(k(i, j), k(i + 1, j), k(i + 1, j + 1), k(i, j + 1));
        for (int end : {0, n}) { text += "f"; for (int j = 0; j < round; ++j) text += " " + std::to_string(k(end, end ? round - 1 - j : j)); text += "\n"; }
    };
    body("cut-foot", 74, 120, true);
    body("cut-in", 188, 224, true);
    body("cut-tunnel", 219, 260, false);
    body("cut-out", 257, 276, true);
    text += "o line\n";
    int first = spots + 1;
    for (double s = 0; s <= p.length; s += 2) put(on.pointAt(0, s, 0));
    text += "l";
    for (int i = first; i <= spots; ++i) text += " " + std::to_string(i);
    return text + "\n";
}
}  // namespace looped
