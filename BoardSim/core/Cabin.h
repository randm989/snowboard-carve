// The shapes of the stone in Gem.h, of what it stands on and of the cabin round it, made in code. Standard C++17, no engine
// dependency. A model from BoardSim/data/private stands in for the outside of the cabin and for the stand, if it is there.
#pragma once
#include "Riders.h"
#include "Scenery.h"
#include <vector>

namespace board {

// As it is cut. The numbers are those of GemFace in real.hlsl, whose light has to meet the same faces.
inline const Shape& gemMesh() {
    static const Shape made = [] {
        struct Face { Vec3 n; double d; };
        std::vector<Face> faces{{{0, 0, 1}, 0.46}};
        constexpr double tilt[] = {0.49, 0.80, 1.5708, 2.13, 2.48}, away[] = {0.560, 0.750, 0.950, 0.905, 0.800};
        for (int ring = 0; ring < 5; ++ring) for (int i = 0; i < 8; ++i) {
            const double turn = (i + (ring == 0 || ring == 3 ? 0.5 : 0)) * 0.785398;
            faces.push_back({{std::sin(tilt[ring]) * std::cos(turn), std::sin(tilt[ring]) * std::sin(turn), std::cos(tilt[ring])}, away[ring]});
        }
        Shape s;
        for (const Face& f : faces) {
            // A big square on this face, cut down by all the others.
            const Vec3 w = cross(std::fabs(f.n.z) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, f.n), u = w * (1 / length(w)), v = cross(f.n, u);
            std::vector<Vec3> edge{f.n * f.d + u * 3 + v * 3, f.n * f.d - u * 3 + v * 3, f.n * f.d - u * 3 - v * 3, f.n * f.d + u * 3 - v * 3};
            for (const Face& by : faces) {
                if (&by == &f) continue;
                std::vector<Vec3> left;
                for (size_t i = 0; i < edge.size(); ++i) {
                    const Vec3 a = edge[i], b = edge[(i + 1) % edge.size()];
                    const double out = dot(a, by.n) - by.d, next = dot(b, by.n) - by.d;
                    if (out <= 0) left.push_back(a);
                    if ((out < 0 && next > 0) || (out > 0 && next < 0)) left.push_back(a + (b - a) * (out / (out - next)));
                }
                edge = left;
            }
            if (edge.size() < 3) continue;
            const unsigned from = unsigned(s.vertices.size());
            for (const Vec3& p : edge) s.vertices.push_back({float(p.x * Gem::wide), float(p.y * Gem::wide), float(p.z * Gem::wide), float(f.n.x), float(f.n.y), float(f.n.z), 0.3f});
            for (unsigned i = 1; i + 1 < edge.size(); ++i) for (unsigned k : {0u, i, i + 1}) s.indices.push_back(from + k);
        }
        return s;
    }();
    return made;
}

// Something to ride on, on its end: kind 0 a ski and 1 a board. `in` is the way its top looks.
inline void ridden(Shape& s, Vec3 foot, const Vec3& in, const Vec3& across, double tall, double broad, double lean, double tone, int kind) {
    const auto at = [&](double u, double v, double off) { return foot + across * (u + lean * v) + in * (0.12 + off + 0.05 * (1 - v / tall)) + Vec3{0, 0, v}; };
    constexpr int n = 12;
    const auto half = [&](double t) { const double end = std::min(t, 1 - t) * tall; return broad / 2 * (kind == 0 ? (t > 0.94 ? 0.25 + 0.75 * (1 - t) / 0.06 : 1) : std::sqrt(std::min(1.0, 0.02 + end / (broad * 0.9))) * (1 - 0.12 * std::sin(3.14159 * t))); };
    for (int i = 0; i < n; ++i) {
        const double a = double(i) / n, b = double(i + 1) / n;
        const double curl = [&](double t) { return kind == 0 && t > 0.88 ? 0.9 * (t - 0.88) * (t - 0.88) * tall * 6 : 0.0; }(b), before = kind == 0 && a > 0.88 ? 0.9 * (a - 0.88) * (a - 0.88) * tall * 6 : 0.0;
        Scenery::quad(s, at(-half(a), a * tall, before), at(half(a), a * tall, before), at(half(b), b * tall, curl), at(-half(b), b * tall, curl), in, i == 5 && kind ? tone * 0.5 + 0.25 : tone);
        for (const double way : {-1.0, 1.0}) Scenery::quad(s, at(way * half(a), a * tall, before), at(way * half(b), b * tall, curl), at(way * half(b), b * tall, curl - 0.02), at(way * half(a), a * tall, before - 0.02), across * way, 0.05);
    }
}

// The room from inside, in its own axes: see Cabin. Old, bare, and full of what people left who slept here.
inline const Shape& cabinRoom() {
    static const Shape made = [] {
        Shape s;
        using S = Scenery;
        constexpr double x0 = -Cabin::deep / 2, x1 = Cabin::deep / 2, y0 = -Cabin::wide / 2, y1 = Cabin::wide / 2, high = Cabin::high, ridge = Cabin::ridge;
        constexpr double doorL = -0.55, doorR = 0.55, doorTop = 1.95, log = 0.22;  // the door is in the wall at x1
        constexpr double winL = 1.05, winR = 1.95, winLow = 1.0, winTop = 1.7;     // a window beside it, and one like it in the wall at y1
        const auto chance = [](int i, int salt) { return grow::chance(i, salt, 77); };
        // One log of a wall, its round side to the room.
        const auto logAt = [&](Vec3 a, Vec3 b, double z, const Vec3& in, int id) {
            a.z = b.z = z;
            const double tone = 0.30 + 0.16 * chance(id, 1);
            const Vec3 up{0, 0, log / 2};
            const Vec3 rim[] = {{0, 0, -log / 2}, in * 0.075 - up * 0.62, in * 0.105, in * 0.075 + up * 0.62, {0, 0, log / 2}};
            const double shade[] = {0.35, 0.8, 1.1, 0.75};
            for (int i = 0; i < 4; ++i) S::quad(s, a + rim[i], b + rim[i], b + rim[i + 1], a + rim[i + 1], in + Vec3{0, 0, i < 2 ? -0.6 : 0.6}, tone * shade[i]);
        };
        const auto wall = [&](const Vec3& a, const Vec3& b, const Vec3& in, double from, double to, int id) {
            for (int i = 0; from + (i + 0.5) * log < to + 0.01; ++i) logAt(a, b, from + (i + 0.5) * log, in, id * 100 + i);
        };
        wall({x0, y0}, {x0, y1}, {1, 0, 0}, 0, high, 1);
        wall({x0, y0}, {x1, y0}, {0, 1, 0}, 0, high, 2);
        for (const auto& [from, to, a, b] : std::vector<std::array<double, 4>>{{0, high, x0, -0.3}, {0, high, 0.6, x1}, {0, 0.88, -0.3, 0.6}, {1.76, high, -0.3, 0.6}}) wall({a, y1}, {b, y1}, {0, -1, 0}, from, to, 3);
        for (const auto& [from, to, a, b] : std::vector<std::array<double, 4>>{{0, high, y0, doorL}, {0, high, doorR, winL}, {0, high, winR, y1}, {1.98, high, doorL, doorR}, {0, 0.88, winL, winR}, {1.76, high, winL, winR}}) wall({x1, a}, {x1, b}, {-1, 0, 0}, from, to, 4);
        // Under the roof, at both ends.
        for (const double x : {x0, x1}) for (int i = 0; i < 5; ++i) {
            const double z = high + i * log, w = (y1) * (1 - (z + log / 2 - high) / (ridge - high));
            if (w > 0.1) logAt({x, -w}, {x, w}, z + log / 2, {x < 0 ? 1.0 : -1.0, 0, 0}, 500 + i + (x < 0 ? 0 : 50));
        }
        // Frames of the door and the windows.
        const auto plank = [&](Vec3 a, Vec3 b, double tone) { S::box(s, a, b, tone, tone * 1.2); };
        for (const double y : {doorL, doorR}) plank({x1 - 0.14, y - 0.06, 0}, {x1 + 0.06, y + 0.06, doorTop}, 0.16);
        plank({x1 - 0.14, doorL - 0.12, doorTop}, {x1 + 0.06, doorR + 0.12, doorTop + 0.13}, 0.16);
        const auto window = [&](bool front, double a, double b) {
            const auto bar = [&](double u0, double u1, double z0, double z1, double t) { if (front) plank({x1 - t, u0, z0}, {x1 + 0.02, u1, z1}, 0.14); else plank({u0, y1 - t, z0}, {u1, y1 + 0.02, z1}, 0.14); };
            for (const double u : {a, b}) bar(u - 0.05, u + 0.05, winLow - 0.14, winTop + 0.1, 0.13);
            for (const double z : {winLow - 0.09, winTop + 0.03}) bar(a - 0.08, b + 0.08, z - 0.05, z + 0.05, 0.15);
            bar((a + b) / 2 - 0.018, (a + b) / 2 + 0.018, winLow, winTop, 0.05);
            bar(a, b, (winLow + winTop) / 2 - 0.018, (winLow + winTop) / 2 + 0.018, 0.05);
        };
        window(true, winL, winR);
        window(false, -0.3, 0.6);
        // The door itself stands open to the inside.
        {
            const Vec3 hinge{x1 - 0.1, doorL + 0.04, 0.04}, along{-0.86, -0.36, 0}, side{0.36, -0.86, 0};
            for (int i = 0; i < 5; ++i) {
                const Vec3 a = hinge + along * (0.2 * i), b = hinge + along * (0.2 * i + 0.19), up{0, 0, 1.84};
                for (const double way : {-1.0, 1.0}) S::quad(s, a + side * (0.025 * way), b + side * (0.025 * way), b + side * (0.025 * way) + up, a + side * (0.025 * way) + up, side * way, 0.26 + 0.12 * chance(i, 9));
            }
            for (const double z : {0.35, 1.5}) for (const double way : {-1.0, 1.0}) S::quad(s, hinge + side * (0.045 * way) + Vec3{0, 0, z}, hinge + along * 0.98 + side * (0.045 * way) + Vec3{0, 0, z}, hinge + along * 0.98 + side * (0.045 * way) + Vec3{0, 0, z + 0.13}, hinge + side * (0.045 * way) + Vec3{0, 0, z + 0.13}, side * way, 0.12);
        }
        // Floor boards, with dark between them.
        S::quad(s, {x0, y0, 0.02}, {x1, y0, 0.02}, {x1, y1, 0.02}, {x0, y1, 0.02}, {0, 0, 1}, 0.03);
        for (int i = 0; i < 23; ++i) {
            const double y = y0 + i * 0.22, cut = x0 + Cabin::deep * (0.25 + 0.5 * chance(i, 3));
            for (int half = 0; half < 2; ++half) S::quad(s, {half ? cut + 0.008 : x0, y + 0.008, 0.045}, {half ? x1 + 0.1 : cut - 0.008, y + 0.008, 0.045}, {half ? x1 + 0.1 : cut - 0.008, std::min(y1, y + 0.212), 0.045}, {half ? cut + 0.008 : x0, std::min(y1, y + 0.212), 0.045}, {0, 0, 1}, 0.36 + 0.16 * chance(i * 2 + half, 4));
        }
        // The roof: boards on rafters.
        for (const double way : {-1.0, 1.0}) {
            const Vec3 in{0, -way * (ridge - high), -y1};
            for (int i = 0; i < 27; ++i) {
                const double a = x0 + i * 0.2, b = std::min(x1, a + 0.192);
                S::quad(s, {a, way * y1, high}, {b, way * y1, high}, {b, 0, ridge}, {a, 0, ridge}, in, 0.22 + 0.10 * chance(i, 6 + int(way)));
            }
            for (int i = 0; i < 5; ++i) S::bar(s, {x0 + 0.5 + i * 1.1, way * y1, high - 0.07}, {x0 + 0.5 + i * 1.1, 0, ridge - 0.07}, 0.075, 0.075, 0.17);
        }
        for (const double x : {-1.65, 1.65}) S::bar(s, {x, y0, high - 0.02}, {x, y1, high - 0.02}, 0.09, 0.09, 0.20, 6);  // from wall to wall
        S::bar(s, {x0, 0, ridge - 0.1}, {x1, 0, ridge - 0.1}, 0.09, 0.09, 0.16, 6);
        // A stove of field stones that has been cold for years.
        for (int row = 0; row < 11; ++row) for (int i = 0; i < 4; ++i) {
            const double w = row < 5 ? 0.34 : 0.22, z = 0.05 + row * 0.24, y = y0 + 0.16, mid = -1.25, x = mid + (i - 1.5) * w + (row % 2 ? 0.05 : -0.05);
            if (row < 3 && (i == 1 || i == 2)) continue;  // its mouth
            if (z > high + 0.45) continue;
            S::box(s, {x - w / 2 + 0.012, y - 0.2, z + 0.01}, {x + w / 2 - 0.012, y + (row < 5 ? 0.42 : 0.22) + 0.05 * chance(row * 4 + i, 8), z + 0.23}, 0.22 + 0.24 * chance(row * 4 + i, 7), 0.45);
        }
        S::quad(s, {-1.62, y0 + 0.2, 0.05}, {-0.9, y0 + 0.2, 0.05}, {-0.9, y0 + 0.2, 0.8}, {-1.62, y0 + 0.2, 0.8}, {0, 1, 0}, 0.01);
        // A bunk, and a table with a lantern and a book.
        S::box(s, {x0 + 0.1, y1 - 0.95, 0.32}, {x0 + 2.0, y1 - 0.12, 0.42}, 0.2, 0.34);
        S::box(s, {x0 + 0.14, y1 - 0.9, 0.42}, {x0 + 1.96, y1 - 0.14, 0.52}, 0.5, 0.62);
        for (const double x : {x0 + 0.14, x0 + 1.94}) for (const double y : {y1 - 0.92, y1 - 0.16}) S::bar(s, {x, y, 0.04}, {x, y, 0.55}, 0.035, 0.035, 0.14);
        S::box(s, {0.55, y0 + 0.15, 0.72}, {1.75, y0 + 0.8, 0.77}, 0.18, 0.42);
        for (const double x : {0.62, 1.68}) for (const double y : {y0 + 0.21, y0 + 0.73}) S::bar(s, {x, y, 0.04}, {x, y, 0.73}, 0.03, 0.03, 0.15);
        S::box(s, {1.3, y0 + 0.3, 0.77}, {1.44, y0 + 0.44, 0.79}, 0.08, 0.1);
        S::bar(s, {1.37, y0 + 0.37, 0.79}, {1.37, y0 + 0.37, 0.95}, 0.05, 0.04, 0.6, 8);
        S::bar(s, {1.37, y0 + 0.37, 0.95}, {1.37, y0 + 0.37, 1.0}, 0.06, 0.02, 0.08, 8);
        S::quad(s, {0.75, y0 + 0.32, 0.785}, {1.08, y0 + 0.30, 0.785}, {1.10, y0 + 0.56, 0.785}, {0.77, y0 + 0.58, 0.785}, {0, 0, 1}, 0.8);
        S::box(s, {0.9, y0 + 0.9, 0.42}, {1.3, y0 + 1.25, 0.46}, 0.16, 0.36);  // a stool
        for (const double x : {0.95, 1.25}) for (const double y : {y0 + 0.95, y0 + 1.2}) S::bar(s, {x, y, 0.04}, {x, y, 0.42}, 0.025, 0.025, 0.14);
        // What they rode, on the walls: every age of it.
        const Vec3 back{1, 0, 0}, left{0, 1, 0}, right{0, -1, 0};
        for (const double y : {-0.52, -0.41}) ridden(s, {x0, y - 1.35, 0.05}, back, {0, 1, 0}, 2.05, 0.085, 0.03, 0.30, 0);   // long wooden skis
        for (const double y : {0.0, 0.10}) ridden(s, {x0, y - 1.35, 0.05}, back, {0, 1, 0}, 1.9, 0.075, -0.04, 0.52, 0);
        ridden(s, {x0, -0.62, 0.05}, back, {0, 1, 0}, 1.15, 0.2, 0.05, 0.42, 1);       // a plank with a rope, from when nobody sold boards
        ridden(s, {x0, -0.05, 0.05}, back, {0, 1, 0}, 1.5, 0.27, -0.03, 0.12, 1);
        ridden(s, {x0, 0.42, 0.05}, back, {0, 1, 0}, 1.58, 0.28, 0.04, 0.60, 1);
        ridden(s, {x0, 0.85, 0.05}, back, {0, 1, 0}, 1.47, 0.26, -0.02, 0.24, 1);
        ridden(s, {0.15, y0, 0.05}, left, {1, 0, 0}, 1.55, 0.29, 0.05, 0.16, 1);
        ridden(s, {-0.25, y0, 0.05}, left, {1, 0, 0}, 1.4, 0.25, -0.03, 0.55, 1);
        for (const double x : {2.05, 2.16}) ridden(s, {x, y0, 0.05}, left, {1, 0, 0}, 1.75, 0.08, -0.02, 0.2, 0);
        for (const double x : {0.95, 1.05}) ridden(s, {x, y1, 0.05}, right, {1, 0, 0}, 1.95, 0.08, 0.02, 0.4, 0);
        ridden(s, {1.45, y1, 0.05}, right, {1, 0, 0}, 1.52, 0.27, 0.03, 0.7, 1);
        // Pictures of them, pinned up over the skis.
        for (int i = 0; i < 9; ++i) {
            const double y = -1.7 + i * 0.36 + 0.06 * chance(i, 21), z = 2.12 + 0.35 * chance(i, 22) - 0.22 * std::fabs(y) * 0.6, w = 0.10 + 0.05 * chance(i, 23), h = 0.08 + 0.05 * chance(i, 24);
            S::quad(s, {x0 + 0.125, y - w, z - h}, {x0 + 0.125, y + w, z - h}, {x0 + 0.125, y + w, z + h}, {x0 + 0.125, y - w, z + h}, back, 0.78);
            S::quad(s, {x0 + 0.13, y - w + 0.02, z - h + 0.02}, {x0 + 0.13, y + w - 0.02, z - h + 0.02}, {x0 + 0.13, y + w - 0.02, z + h - 0.02}, {x0 + 0.13, y - w + 0.02, z + h - 0.02}, back, 0.22 + 0.2 * chance(i, 25));
            S::quad(s, {x0 + 0.132, y - 0.02, z - h + 0.03}, {x0 + 0.132, y + 0.03, z - h + 0.03}, {x0 + 0.132, y + 0.02, z + h - 0.05}, {x0 + 0.132, y - 0.01, z + h - 0.05}, back, 0.05);
        }
        return s;
    }();
    return made;
}

// From outside, in the same axes. Plain, for when there is no model.
inline Shape& givenCabin() { static Shape given; return given; }
// Panes for the model's window, which is a hole.
inline bool glazed(bool there) {
    if (there) Scenery::quad(givenCabin(), {1.62, -1.46, 1.38}, {1.62, -0.58, 1.38}, {1.62, -0.58, 2.38}, {1.62, -1.46, 2.38}, {1, 0, 0}, 0.16);
    return there;
}
inline const Shape& cabinOutside() {
    if (!givenCabin().vertices.empty()) return givenCabin();
    static const Shape made = [] {
        Shape s;
        using S = Scenery;
        constexpr double x0 = -Cabin::deep / 2 - 0.2, x1 = Cabin::deep / 2 + 0.2, y1 = Cabin::wide / 2 + 0.2, high = Cabin::high + 0.1, ridge = Cabin::ridge + 0.2;
        for (int i = 0; i < 10; ++i) {
            const double z = 0.12 + i * 0.23;
            for (const double y : {-y1, y1}) S::bar(s, {x0 - 0.25, y, z}, {x1 + 0.25, y, z}, 0.13, 0.13, 0.25, 6);
            S::bar(s, {x0, -y1 - 0.25, z + 0.1}, {x0, y1 + 0.25, z + 0.1}, 0.13, 0.13, 0.22, 6);
            for (const double way : {-1.0, 1.0}) S::bar(s, {x1, way * (i < 9 ? 0.6 : 0.0), z + 0.1}, {x1, way * (y1 + 0.25), z + 0.1}, 0.13, 0.13, 0.25, 6);
        }
        for (const double x : {x0, x1}) S::face(s, {x, -y1, high}, {x, y1, high}, {x, 0, ridge}, {x < 0 ? -1.0 : 1.0, 0, 0}, 0.2);
        for (const double way : {-1.0, 1.0}) {
            const Vec3 a{x0 - 0.5, way * (y1 + 0.5), high - 0.15}, b{x1 + 1.3, way * (y1 + 0.5), high - 0.15}, c{x1 + 1.3, 0, ridge}, d{x0 - 0.5, 0, ridge}, up{0, way * 0.4, 1}, thick{0, 0, 0.35};
            S::quad(s, a + thick, b + thick, c + thick, d + thick, up, 0.8);
            S::quad(s, a, b, c, d, up * -1, 0.12);
            S::quad(s, a, b, b + thick, a + thick, {0, way, 0}, 0.7);
            S::quad(s, b, c, c + thick, b + thick, {1, 0, 0}, 0.66);
            S::quad(s, a, d, d + thick, a + thick, {-1, 0, 0}, 0.66);
            S::bar(s, {x1 + 1.15, way * 2.2, 0}, {x1 + 1.15, way * 2.2, high}, 0.09, 0.09, 0.15, 5);
        }
        return s;
    }();
    return made;
}

// Six boards stuck in the snow beside the door, on the same axes.
inline const Shape& boardsWaiting() {
    static const Shape made = [] {
        Shape s;
        for (int i = 0; i < 6; ++i) {
            const double k = 0.37 * i, tall[] = {1.56, 1.48, 1.60, 1.38, 1.52, 1.45}, tones[] = {0.10, 0.62, 0.24, 0.72, 0.34, 0.14}, way = 0.25 * std::sin(i * 2.4);
            ridden(s, {3.5 + 0.12 * std::sin(i * 1.7), -2.9 - k, -0.34}, {std::cos(way), std::sin(way), 0}, {-std::sin(way), std::cos(way), 0}, tall[i], 0.28, 0.05 * std::sin(i * 3.1), tones[i], 1);
        }
        return s;
    }();
    return made;
}

struct Vec4 { double x = 0, y = 0, z = 0, w = 0; };
// Whoever stands in its light, nearest first and six at the most: their feet, and how tall. The player is one of them.
inline std::vector<Vec4> shadowsBy(const Gem& gem, const Vec3& player, const Riders& riders) {
    std::vector<Vec4> all;
    if (gem.glow <= 0) return all;
    const auto add = [&](const Vec3& p) { if (std::hypot(p.x - gem.at.x, p.y - gem.at.y) < 9) all.push_back({p.x, p.y, p.z, 1.8}); };
    add(player);
    for (const auto& p : riders.people()) add(p->sim.s.pos);
    std::sort(all.begin(), all.end(), [&](const Vec4& a, const Vec4& b) { return std::hypot(a.x - gem.at.x, a.y - gem.at.y) < std::hypot(b.x - gem.at.x, b.y - gem.at.y); });
    if (all.size() > 6) all.resize(6);
    return all;
}

// Where the stone is drawn: at its place, or on the way into the player's right hand, once their pose for this picture is there.
inline Vec3 carried(const Gem& gem, const rider::Animator& body, const State& s, double sink = 0) {
    if (gem.held <= 0) return gem.at;
    const bool opens = body.offer.share > 0 || body.offer.takes > 0;
    const Vec3 p = opens ? body.palm() : body.fingers(1), right = cross(s.up, s.heading), palm = s.pos + s.heading * p.x + right * p.y + s.up * (p.z - sink + (opens ? 0 : 0.03));
    return gem.at + (palm - gem.at) * gem.held;
}
// And how it is turned: in a hand, it goes round with whoever holds it.
inline double turnedBy(const Gem& gem, const State& s) { return gem.turned + (gem.held > 0.5 ? std::atan2(s.heading.y, s.heading.x) : 0); }

}  // namespace board
