// Extreme pieces from 3D models, against the same thing built by the game itself. Not run with the other tests; it prints what it finds.
//   stress_meshes rails | surfaces | roofs | landings | rubbish | cost | riders
#include "../core/Courses.h"
#include "../core/Pilot.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
using namespace board;
static const double dt = 1 / 120.0;
static Vec3 unit3(const Vec3& v) { return v * (1 / length(v)); }

// An .obj file being written, in metres from its zero point, x ahead, y to the right and z up as in the game.
struct Obj {
    std::string text;
    int spots = 0;
    int put(const Vec3& v) { char t[120]; std::snprintf(t, sizeof t, "v %.5f %.5f %.5f\n", v.y, v.z, -v.x); text += t; return ++spots; }
    void of(const char* matter) { text += std::string("usemtl ") + matter + "\n"; }
    // Turned so that `out` is its outside.
    void tri(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& out) {
        const bool right = dot(cross(c - a, b - a), out) > 0;
        const int i = put(a), j = put(right ? b : c), k = put(right ? c : b);
        text += "f " + std::to_string(i) + " " + std::to_string(j) + " " + std::to_string(k) + "\n";
    }
    void quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& out) { tri(a, b, c, out); tri(a, c, d, out); }
    // A bar from x0 to x1 that follows `z`.
    void bar(double x0, double x1, double y0, double y1, double low, double high, const std::function<double(double)>& z, double each = 1) {
        const int n = std::max(1, int((x1 - x0) / each));
        for (int i = 0; i < n; ++i) {
            const double a = x0 + (x1 - x0) * i / n, b = x0 + (x1 - x0) * (i + 1) / n;
            const auto p = [&](double x, double y, double h) { return Vec3{x, y, z(x) + h}; };
            quad(p(a, y0, high), p(b, y0, high), p(b, y1, high), p(a, y1, high), {0, 0, 1});
            quad(p(a, y0, low), p(b, y0, low), p(b, y1, low), p(a, y1, low), {0, 0, -1});
            quad(p(a, y0, low), p(b, y0, low), p(b, y0, high), p(a, y0, high), {0, -1, 0});
            quad(p(a, y1, low), p(b, y1, low), p(b, y1, high), p(a, y1, high), {0, 1, 0});
            if (i == 0) quad(p(a, y0, low), p(a, y1, low), p(a, y1, high), p(a, y0, high), {-1, 0, 0});
            if (i == n - 1) quad(p(b, y0, low), p(b, y1, low), p(b, y1, high), p(b, y0, high), {1, 0, 0});
        }
    }
};
static Layout plain(double pitch, double length = 300, double half = 20) { Layout l; l.length = length; l.pitch = pitch; l.half = half; l.woods = 0; l.remote = true; return l; }
static Course with(Layout l, const Obj& o, double x, double up = 0) {
    PlacedModel p;
    p.shape = ModelFile::read(o.text);
    for (const std::string& w : p.shape->wrong) std::printf("    wrong: %s\n", w.c_str());
    p.x = x; p.up = up;
    l.models.push_back(p);
    return Course(CourseId::BunnyHill, l, 1);
}
static bool mad(const State& s) { const double n = dot(s.pos, s.pos) + dot(s.vel, s.vel) + dot(s.up, s.up); return !(n < 1e8) || length(s.vel) > 150; }

static void rails() {
    std::printf("Rails and boxes: metres kept on it out of 10, the game's own / a model, set down so far off its middle\n");
    for (double wide : {0.1, 0.4, 1.0}) for (bool across : {false, true}) {
        const Layout l = plain(10, 200);
        Layout r = l;
        r.rail(60, 0, 10, 0.35, wide);
        const Course bare(CourseId::BunnyHill, l, 1), rail(CourseId::BunnyHill, r, 1);
        Obj o;
        o.of("metal");
        o.bar(0, 10, -wide / 2, wide / 2, -0.2, 0.35, [&](double x) { return bare.bare(60 + x, 0) - bare.bare(60, 0); });
        const Course model = with(l, o, 60);
        std::printf("  %.1f m wide, board %s:", wide, across ? "across" : "along ");
        for (double off : {0.0, 0.1, 0.2, 0.35, 0.5}) {
            double kept[2] = {};
            for (int w = 0; w < 2; ++w) {
                const Course& c = w ? model : rail;
                BoardSim b;
                const Vec3 down = unit3({std::cos(.1745), 0, -std::sin(.1745)});
                b.reset({60.4, off, bare.bare(60.4, 0) + 0.35}, across ? Vec3{0, 1, 0} : down, 0);
                b.s.vel = down * 7; b.s.up = {std::sin(.1745), 0, std::cos(.1745)}; b.s.load = 9.5;
                for (int k = 0; k < 400 && b.s.fall == Fall::None && b.s.pos.x < 70 && b.s.pos.z > bare.bare(b.s.pos.x, b.s.pos.y) + 0.2; ++k) b.step({}, c.beneath(b.s), c, dt);
                kept[w] = std::max(0.0, std::min(10.0, b.s.pos.x - 60));
            }
            std::printf("  %.2f: %.1f / %.1f", off, kept[0], kept[1]);
        }
        std::printf("\n");
    }
}

static void surfacesAll() {
    std::printf("Every surface: the same thumbs on the game's hill and on a model of it laid over it, how far apart they end after 3 s\n");
    struct Named { const char* name; Surface s; };
    for (const Named& q : {Named{"groomed", surfaces::groomed}, {"powder", surfaces::powder}, {"medium", surfaces::medium}, {"deep", surfaces::deep}, {"chopped", surfaces::chopped}, {"ice", surfaces::ice()}, {"metal", surfaces::metal}, {"wood", surfaces::wood}, {"rock", surfaces::rock}}) {
        Layout l = plain(12, 600, 60);
        const Course base(CourseId::BunnyHill, l, 1);
        Obj o;
        o.of(q.name);
        const auto z = [&](double x) { return base.bare(30 + x, 0) - base.bare(30, 0) + 0.5; };
        for (int i = -10; i < 170; ++i) for (int j = -15; j < 15; ++j) o.quad({double(i), j * 2., z(i)}, {i + 1., j * 2., z(i + 1)}, {i + 1., j * 2 + 2., z(i + 1)}, {double(i), j * 2 + 2., z(i)}, {0, 0, 1});
        const Course model = with(l, o, 30);
        l.snow = q.s;
        const Course hill(CourseId::BunnyHill, l, 1);
        std::printf("  %-8s", q.name);
        const char* move[] = {"glide", "carve", "scrub", "hop", "nose", "twist", "flip", "hand"};
        for (int t = 0; t < 8; ++t) {
            BoardSim b[2];
            for (int w = 0; w < 2; ++w) { const Ground g = hill.sample(30, 0); b[w].reset(g.point + Vec3{0, 0, w * 0.5}, onPlane({1, 0, 0}, g.normal), 9); }
            for (int k = 0; k < 360; ++k) {
                Input in;
                const double u = k * dt, s = 0.5 * std::sin(3 * u);
                if (t == 1) { in.lean = s; in.right = std::max(0., s); in.left = std::max(0., -s); }
                if (t == 2) { in.twist = u < .5 ? 1 : 0; in.lean = -.3; in.left = .3; }
                if (t == 3) in.jump = k % 120 < 40;
                if (t == 4) in.fore = .8;
                if (t == 5) in.twist = .6 * std::sin(5 * u);
                if (t == 6) { in.jump = k < 40; in.fore = k < 40 ? -1 : 1; }
                if (t == 7) { in.lean = .6; in.right = .6; in.handRight = 1; }
                for (int w = 0; w < 2; ++w) { const Course& c = w ? model : hill; b[w].step(in, c.beneath(b[w].s), c, dt); }
            }
            std::printf("  %s %.2f%s", move[t], length(b[0].s.pos + Vec3{0, 0, 0.5} - b[1].s.pos), b[0].s.fall == b[1].s.fall ? "" : (b[1].s.fall != Fall::None ? " MODEL FELL" : " HILL FELL"));
        }
        std::printf("\n");
    }
}

static void roofs() {
    std::printf("A slab over the snow, 15 m long: under it and on top of it\n");
    const Layout l = plain(12);
    const Course base(CourseId::BunnyHill, l, 1);
    for (double gap : {3.0, 2.0, 1.5, 1.0, 0.5}) {
        Obj o;
        o.of("snow");
        o.bar(0, 15, -6, 6, gap, gap + 0.4, [&](double x) { return base.bare(60 + x, 0) - base.bare(60, 0); });
        const Course c = with(l, o, 60);
        BoardSim b, t;
        const Ground g = c.sample(50, 0);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), 8);
        for (int k = 0; k < 500 && b.s.fall == Fall::None && b.s.pos.x < 85; ++k) b.step({}, c.beneath(b.s), c, dt);
        t.reset({62, 0, base.bare(62, 0) + gap + 0.4}, unit3({.978, 0, -.208}), 6);
        t.s.up = base.sample(62, 0).normal; t.s.load = 9.5;
        for (int k = 0; k < 400 && t.s.fall == Fall::None && t.s.pos.x < 74.5; ++k) t.step({}, c.beneath(t.s), c, dt);
        std::printf("  %.1f m up: under it %s at %.0f m; on top %s\n", gap, b.s.fall == Fall::None && b.s.pos.x >= 85 ? "through" : "stopped", b.s.pos.x - 60, t.s.fall == Fall::None && t.s.pos.z > base.bare(t.s.pos.x, 0) + gap ? "rides" : "DOESN'T RIDE");
    }
}

static void landings() {
    std::printf("Thrown at a ball of 10 m from every side: does anybody get in?\n");
    Obj o;
    o.of("snow");
    const int n = 24;
    const auto p = [&](int i, int j) { const double a = 3.14159265 * i / n, b = 3.14159265 * (j % (2 * n)) / n; return Vec3{i % n ? std::sin(a) * std::cos(b) : 0, i % n ? std::sin(a) * std::sin(b) : 0, std::cos(a)} * 10; };
    for (int i = 0; i < n; ++i) for (int j = 0; j < 2 * n; ++j) {
        if (i) o.tri(p(i, j), p(i + 1, j), p(i, j + 1), p(i, j));
        if (i < n - 1) o.tri(p(i + 1, j), p(i + 1, j + 1), p(i, j + 1), p(i + 1, j));
    }
    const Course c = with(plain(0.0001, 400), o, 200, 30);
    const Vec3 middle{200, 0, c.bare(200, 0) + 30};
    std::printf("  closed %d\n", c.models.closed());
    std::mt19937 r(1);
    std::normal_distribution<double> g;
    for (double v : {5., 20., 40., 60.}) {
        int in = 0, wild = 0;
        for (int i = 0; i < 250; ++i) {
            const Vec3 from = middle + unit3({g(r), g(r), g(r)}) * 14, to = middle + unit3({g(r), g(r), g(r)}) * 6;
            BoardSim b;
            b.reset(from, {1, 0, 0}, 0);
            b.s.vel = unit3(to - from) * v;
            b.s.airborne = true;
            bool inside = false;
            for (int k = 0; k < 240; ++k) { b.step({}, c.beneath(b.s), c, dt); if (mad(b.s)) { ++wild; break; } inside |= length(b.s.pos - middle) < 8.5; }
            in += inside;
        }
        std::printf("  at %2.0f m/s: %d of 250 more than 1.5 m in, %d went mad\n", v, in, wild);
    }
}

static void rubbish() {
    std::printf("Broken files, and rides over random rubbish\n");
    std::mt19937 r(5);
    std::uniform_real_distribution<double> u(-1, 1);
    const std::string good = "v 0 0 0\nv 1 0 0\nv 0 0 -1\nusemtl snow\nf 1 2 3\nl 1 2\n";
    int read = 0, refused = 0;
    for (int i = 0; i < 20000; ++i) {
        std::string t = good + good;
        for (int k = 0; k < 1 + i % 6; ++k) { const size_t at = r() % t.size(); if (r() % 3) t[at] = char(r()); else if (r() % 2) t.erase(at, 1 + r() % 5); else t.insert(at, i % 2 ? "99999999999" : "-/"); if (t.empty()) t = "f"; }
        const auto m = ModelFile::read(t);
        (m->wrong.empty() ? read : refused)++;
    }
    std::printf("  20000 broken files: %d still read, %d refused, none crashed\n", read, refused);
    int rides = 0, wild = 0, sunk = 0, up = 0;
    double slow = 0;
    for (int trial = 0; trial < 200; ++trial) {
        Obj o;
        o.of(trial % 3 == 0 ? "metal" : trial % 3 == 1 ? "deep" : "snow");
        const int kind = trial % 6;
        for (int i = 0; i < 300; ++i) {
            const Vec3 at{25 * u(r), 8 * u(r), 3 * u(r)};
            const double s = kind == 1 ? 1e-4 : kind == 2 ? 60 : kind == 3 ? .02 : 2;
            Vec3 v[3];
            for (Vec3& q : v) q = at + Vec3{u(r), u(r), u(r)} * s;
            if (kind == 4) v[2] = v[1];
            if (kind == 5) v[2] = v[1] + (v[1] - v[0]) * 1e-3;
            o.tri(v[0], v[1], v[2], {u(r), u(r), u(r)});
        }
        PlacedModel p;
        p.shape = ModelFile::read(o.text);
        p.x = 80;
        Layout l = plain(12);
        if (p.shape->wrong.empty()) l.models.push_back(p);
        const Course c(CourseId::BunnyHill, l, 1);
        for (int q = 0; q < 3; ++q) {
            ++rides;
            BoardSim b;
            const Ground g = c.sample(40, 2 * q - 2);
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), 10);
            const auto from = std::chrono::steady_clock::now();
            for (int k = 0; k < 960; ++k) { Input in; in.lean = .4 * u(r); in.jump = u(r) > .8; b.step(in, c.beneath(b.s), c, dt); if (mad(b.s)) { ++wild; break; } }
            slow = std::max(slow, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() / 960 * 1e6);
            sunk += !mad(b.s) && b.s.pos.z < c.bare(b.s.pos.x, b.s.pos.y) - 1;
            up += b.s.fall == Fall::None;
        }
    }
    std::printf("  %d rides: %d went mad, %d ended under the hill, %d still up, slowest step %.0f us\n", rides, wild, sunk, up, slow);
}

static void cost() {
    std::printf("What it costs\n");
    const Layout l = plain(10);
    const Course bare(CourseId::BunnyHill, l, 1);
    for (int n : {8, 32, 100, 310}) {
        Obj o;
        o.of("metal");
        const auto p = [&](int i, int j) { const double x = 80. * i / n, y = -10 + 20. * j / n; return Vec3{x, y, bare.bare(60 + x, y) - bare.bare(60, 0) + .4 + .05 * std::sin(x) * std::cos(y)}; };
        for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) o.quad(p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1), {0, 0, 1});
        const auto from = std::chrono::steady_clock::now();
        const Course c = with(l, o, 60);
        const double load = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
        double each[2];
        for (int w = 0; w < 2; ++w) {
            const Course& on = w ? c : bare;
            long steps = 0;
            const auto t = std::chrono::steady_clock::now();
            for (int i = 0; i < 30; ++i) {
                BoardSim s;
                const Ground g = on.under({62, 0.1 * i - 1.5, bare.bare(62, 0) + 0.8});
                s.reset(g.point, onPlane({1, 0, 0}, g.normal), 8);
                for (int k = 0; k < 400 && s.s.pos.x < 138; ++k, ++steps) s.step({}, on.beneath(s.s), on, dt);
            }
            each[w] = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / double(steps) * 1e6;
        }
        std::printf("  %6zu triangles, %.1f MB: %.2f s to load, a step %.1f us (the hill alone %.1f)\n", c.models.skin().size(), double(o.text.size()) / 1e6, load, each[1], each[0]);
    }
}

// Riders who know nothing of models, down a run with pieces in the way. Those have to go round, or over what is easy to ride.
static void riders() {
    std::printf("Other riders on a run with pieces in the way: how many of 24 get down\n");
    Layout l = plain(12, 260, 14);
    const Course base(CourseId::BunnyHill, l, 1);
    const auto z = [&](double x) { return base.bare(100 + x, 0) - base.bare(100, 0); };
    for (int kind = 0; kind < 7; ++kind) {
        const char* name[] = {"nothing", "a block of rock, 6 m wide", "a slab 1 m over the snow", "a slab 4 m over it", "a wedge to jump off", "a pit without a floor", "a boulder of the game, 6 m"};
        Obj o;
        o.of(kind == 1 ? "rock" : "snow");
        if (kind == 1) o.bar(0, 5, -3, 3, -1, 2, z);
        if (kind == 2 || kind == 3) o.bar(0, 8, -3, 3, kind == 2 ? 1 : 4, kind == 2 ? 1.4 : 4.4, z);
        if (kind == 4) o.bar(0, 8, -3, 3, -1, 0, [&](double x) { return z(x) + 0.012 * x * x; }, 0.5);
        if (kind == 5) { o.text += "o cut-pit\n"; o.bar(0, 5, -3, 3, -6, 2, z); o.text += "o edge\n"; o.bar(0, 5, 3, 3.3, -6, 0, z); }
        Course c = kind && kind < 6 ? with(l, o, 100) : Course(CourseId::BunnyHill, l, 1);
        if (kind == 6) c.features.push_back({Feature::Boulder, 100, 105, -3, 3, 1.5, surfaces::rock});
        int down = 0, n = 0;
        for (Skill k : {skills::beginner, skills::intermediate, skills::expert}) for (unsigned i = 0; i < 8; ++i, ++n) {
            BoardSim b;
            const Ground g = c.sample(0, 0);
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
            Pilot p(c, k, i + 1);
            for (int s = 0; s < 120 * 90 && b.s.fall == Fall::None && b.s.pos.x < 240; ++s) b.step(p(b.s, dt), c.beneath(b.s), c, dt);
            down += b.s.fall == Fall::None && b.s.pos.x >= 240;
        }
        std::printf("  %-28s %2d of %d (%zu walls)\n", name[kind], down, n, c.walls().size());
    }
}

int main(int count, char** words) {
    const std::string only = count > 1 ? words[1] : "";
    const std::pair<const char*, void (*)()> all[] = {{"rails", rails}, {"surfaces", surfacesAll}, {"roofs", roofs}, {"landings", landings}, {"rubbish", rubbish}, {"cost", cost}, {"riders", riders}};
    for (const auto& [name, run] : all) if (only.empty() || only == name) run();
}
