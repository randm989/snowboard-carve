// Plays the first look at every run and checks what a player would see: the rider in the picture all the way, nothing in between,
// a good part of the run, no jolt, and a rider who is handed over going down it. `test_first_look report` also prints a table.
#include "../core/FirstLook.h"
#include "../core/RideCamera.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
using namespace board;

static int failures = 0;
static void check(bool ok, const std::string& what) { if (!ok) { std::printf("FAIL %s\n", what.c_str()); ++failures; } }

int main(int argc, char** argv) {
    const bool report = argc > 1 && !std::strcmp(argv[1], "report");
    {
        std::ifstream f("BoardSim/data/mountain.bin", std::ios::binary);
        const std::vector<char> data((std::istreambuf_iterator<char>(f)), {});
        check(theMountain().load(reinterpret_cast<const uint8_t*>(data.data()), data.size()), "the mountain did not load; run this from the repository root");
    }
    if (report) std::printf("%-34s shows  starts: round  off  up  rider at x     y  plan ms  fastest deg/s  change  hidden  off line m  at m/s\n", "");
    const auto play = [&](const std::string& name, const Course& c, const Scenery& around, Vec3 at, Vec3 way, double speed, int trail, int point) {
        BoardSim b;
        const Ground g = c.sample(at.x, at.y);
        way = onPlane(way, g.normal);
        way = way * (1 / length(way));
        b.reset(g.point, way, speed);
        RideCamera cam;
        cam.restart(b.s, way, c);
        FirstLook o;
        const auto run = FirstLook::runFrom(c, b.s.pos, trail, point);
        const auto game = [&] { return FirstLook::View{cam.eye, cam.target, cam.overhead, cam.fov, cam.roll}; };
        const auto began = std::chrono::steady_clock::now();
        o.arm();
        FirstLook::View v = o.through(game(), b.s.pos, c, &around.trees, run);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        check(o.on(), name + ": found no way to show it");
        if (!o.on()) return;
        const Vec3 first = v.eye - b.s.pos;
        double most = 0, hardest = 0, was = 0, firstX = 0, firstY = 0;
        int out = 0, n = 0, low = 0;
        for (; o.away() && n < 2000; ++n) {
            const Vec3 f = (v.target - v.eye) * (1 / length(v.target - v.eye)), d = b.s.pos + Vec3{0, 0, 1} - v.eye;
            Vec3 r = cross({0, 0, 1}, f);
            r = r * (1 / length(r));
            const double k = std::tan(v.fov / 114.59156), z = dot(d, f), x = dot(d, r) / z / k / (16.0 / 9), y = dot(d, cross(f, r)) / z / k;
            if (n == 0) { firstX = x; firstY = y; }
            out += z < 0.3 || std::fabs(x) > 0.95 || std::fabs(y) > 0.95;
            if (c.paths.empty()) low += v.eye.z < c.hill(v.eye.x, v.eye.y) + 0.3;
            const Vec3 looked = f;
            const Vec3 stood = v.eye - b.s.pos;
            // Whole steps would shake the rider while time nearly stands still, which a host hides by drawing in between.
            for (int half = 0; half < 2; ++half) b.step({}, c.beneath(b.s), c, std::max(1e-5, o.pace() / 120));
            cam.update(b.s, b.s.pos, {}, c, 1.0 / 60);
            o.update(1.0 / 60);
            v = o.through(game(), b.s.pos, c, &around.trees, run);
            const Vec3 now = (v.target - v.eye) * (1 / length(v.target - v.eye));
            const double turned = std::acos(std::min(1.0, dot(looked, now))) * 57.29578 * 60;
            most = std::max(most, turned);
            // How fast the picture goes past, by turning and by going round the rider, and how suddenly that changes.
            const double speed = 60 * std::hypot(turned / 57.29578 / 60, length(v.eye - b.s.pos - stood) / length(v.eye - b.s.pos));
            if (o.pace() < 0.98) hardest = std::max(hardest, std::fabs(speed - was) * 60);  // after that it is the ride going over a bump, not the shot
            was = speed;
        }
        check(length(v.eye - cam.eye) < 1e-6, name + ": does not end where the ride is watched from");
        check(hardest < 3.5, name + ": speeds up or slows down too abruptly");
        check(out == 0, name + ": loses the rider");
        check(low == 0, name + ": goes into the snow");
        check(b.s.fall == Fall::None, name + ": the rider falls before they can do anything");
        check(ms < 60, name + ": takes too long to think");
        double off = 1e9;
        for (const Vec3& p : run) off = std::min(off, std::hypot(p.x - b.s.pos.x, p.y - b.s.pos.y));
        if (report) std::printf("%-34s %4.0f%% %12.0f %4.0f %3.0f %11.2f %5.2f %8.1f %14.0f %7.1f %7d %11.1f %7.1f\n", name.c_str(), 100 * o.seen(), (std::atan2(first.y, first.x) - std::atan2(cam.eye.y - b.s.pos.y, cam.eye.x - b.s.pos.x)) * 57.29578, std::hypot(first.x, first.y), first.z, firstX, firstY, ms, most, hardest, out, off, length(b.s.vel));
    };
    for (const auto& list : {std::vector<Level>(std::begin(levels), std::end(levels)), std::vector<Level>(std::begin(resting), std::end(resting))}) for (const Level& l : list) {
        const Course c(l.id);
        const Scenery around(c);
        if (!c.mountain) { play(l.key, c, around, {0, c.startY, 0}, {1, 0, 0}, 2 * ridePace, -1, 0); continue; }
        play(l.key, c, around, {0, c.startY, 0}, {1, 0, 0}, 2 * ridePace, -1, 0);
        for (const auto& d : theMountain().drops()) {
            if (d.trail < 0) continue;  // the top, which was just played
            Vec3 at, way;
            theMountain().dropAt(d.trail, d.point, at, way);
            play("mountain: " + d.name, c, around, at, way, Mountain::dropSpeed, d.trail, d.point);
        }
    }
    // A press leaves the wide view early, without a cut, and nothing is left of it after.
    {
        const Course c(CourseId::BunnyHill);
        BoardSim b;
        const Ground g = c.sample(0, c.startY);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
        RideCamera cam;
        cam.restart(b.s, {1, 0, 0}, c);
        const FirstLook::View game{cam.eye, cam.target, cam.overhead, cam.fov, cam.roll};
        const auto run = FirstLook::runFrom(c, b.s.pos, -1, 0);
        FirstLook o;
        o.arm();
        check(o.reins() == 0 && o.pace() < 0.1, "the ride does not wait");
        o.through(game, b.s.pos, c, nullptr, run);
        for (int i = 0; i < 40; ++i) o.update(1.0 / 60);
        const Vec3 before = o.through(game, b.s.pos, c, nullptr, run).eye;
        o.press();
        check(length(o.through(game, b.s.pos, c, nullptr, run).eye - before) < 0.05, "a press makes the picture jump");
        double t = 0;
        for (; o.on() && t < 9; t += 1.0 / 60) { o.update(1.0 / 60); o.press(); }
        check(t < 1.8, "a press does not hurry it");
        check(o.pace() == 1 && o.reins() == 1, "it keeps hold of the ride");
    }
    if (!failures) std::printf("first look: all good\n");
    return failures > 0;
}
