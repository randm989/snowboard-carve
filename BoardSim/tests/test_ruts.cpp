// Whether the board rides on the tracks that are already in the snow.
//   g++ -std=c++17 -O2 -IBoardSim/core BoardSim/tests/test_ruts.cpp -o test_ruts && ./test_ruts
#include "Pilot.h"
#include "../core/Snow.h"
#include "../core/Trails.h"
#include "../core/Daylight.h"
#include <cstdio>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Felt { double least = 9, most = 0, low = 0, high = 0, lean = 0, jolt = 0, speed = 0; State end; };
// Rides straight down from x, with whatever `lay` has put in the snow, for `metres`.
template <class Lay> static Felt cross(const Course& c, double x, double y, double speed, double metres, Lay lay, double fore = 0) {
    auto snow = std::make_unique<Snow>();
    BoardSim b;
    Ground g = c.sample(x, y);
    snow->reset(g.point);
    lay(*snow);
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * ridePace);
    Felt f;
    for (int i = 0; i < 1200 && b.s.pos.x < x + metres; ++i) {
        const Ground bare = c.sample(b.s.pos.x, b.s.pos.y);
        g = snow->under(bare, b.s, b.tune, DT);
        b.step({0.01, 0, 0, 0, fore != 0 ? foreFor(b.s, bare.surface) : 0}, g, c, DT);
        snow->step(b.s, b.tune, g, c, DT);
        if (b.s.pos.x < x + 2) continue;
        f.least = std::min(f.least, b.s.load / 9.81);
        f.most = std::max(f.most, b.s.load / 9.81);
        f.low = std::min(f.low, g.point.z - bare.point.z);
        f.high = std::max(f.high, g.point.z - bare.point.z);
        f.lean = std::max(f.lean, std::fabs(b.s.lean));
        f.jolt = std::max(f.jolt, snow->jolt);
    }
    f.speed = length(b.s.vel);
    f.end = b.s;
    return f;
}
// A straight track through (x, y), `turn` from straight down the hill.
static auto track(double x, double y, double turn, double wide, double deep) {
    return [=](Snow& s) { const Vec3 way{std::cos(turn), std::sin(turn), 0}; for (double a = -14; a < 14; a += 0.45) s.groove(Vec3{x, y, 0} + way * a, Vec3{x, y, 0} + way * (a + 0.45), wide, deep, 1); };
}

int main() {
    const auto none = [](Snow&) {};
    {   // Riding fresh snow must not change by a hair: Josh has approved it.
        for (CourseId id : {CourseId::BunnyHill, CourseId::LongCarve, CourseId::BoarderCross, CourseId::TreeRun}) {
            const Course c(id);
            State end[2];
            for (int felt = 0; felt < 2; ++felt) {
                auto snow = std::make_unique<Snow>();
                BoardSim b;
                Ground g = c.start();
                snow->reset(g.point);
                b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3 * ridePace);
                Pilot p(c, skills::expert, 4);
                for (int i = 0; i < 30 * 120 && b.s.fall == Fall::None; ++i) {
                    g = c.sample(b.s.pos.x, b.s.pos.y);
                    if (felt) g = snow->under(g, b.s, b.tune, DT);
                    b.step(p(b.s, DT), g, c, DT);
                    snow->step(b.s, b.tune, g, c, DT);
                }
                end[felt] = b.s;
            }
            CHECK(end[0].pos.x == end[1].pos.x && end[0].pos.y == end[1].pos.y && end[0].lean == end[1].lean, "%s: a board turning down fresh snow does not feel its own track (%.0f m)", levelOf(id).name, end[1].pos.x);
        }
    }
    const Course c(CourseId::BunnyHill);
    const Felt fresh = cross(c, 60, 0, 10, 12, none), square = cross(c, 60, 0, 10, 12, track(66, 0, 1.4, 0.13, 0.08)), slow = cross(c, 60, 0, 4, 12, track(66, 0, 1.4, 0.13, 0.08));
    const Felt shallow = cross(c, 60, 0, 10, 12, track(66, 0, 1.4, 0.13, 0.015)), slanted = cross(c, 60, 0, 10, 12, track(66, 0, 0.3, 0.13, 0.08));
    // A dent narrower than the board is long is felt only down to where the board would sink by itself.
    std::printf("load in g: fresh %.2f to %.2f, over a carve %.2f to %.2f, slowly %.2f to %.2f, a shallow one %.2f to %.2f, slanting %.2f to %.2f\n", fresh.least, fresh.most, square.least, square.most, slow.least, slow.most, shallow.least, shallow.most, slanted.least, slanted.most);
    CHECK(square.most - square.least > 0.15 && square.most - square.least < 0.4 && square.end.fall == Fall::None && slanted.end.fall == Fall::None, "crossing a carve is felt but mostly soaked up, and nobody falls from one");
    CHECK(slow.most - slow.least < 0.8 * (square.most - square.least) && shallow.most - shallow.least < 0.85 * (square.most - square.least), "less when slower, less when shallower");
    CHECK(slanted.lean > 1.3 * fresh.lean, "one side of the board on a bank tips the rider: %.3f against %.3f rad", slanted.lean, fresh.lean);
    CHECK(square.jolt > 0.1 && fresh.jolt == 0, "a controller can tell: %.2f against %.2f", square.jolt, fresh.jolt);
    const Felt along = cross(c, 60, 0, 8, 10, track(74, 0, 0, 0.30, 0.08));
    CHECK(along.low < -0.05, "a track as wide as the board lets it down inside: %.1f cm", along.low * 100);
    {   // Hands off, along what other riders left. The board once shook itself to a stop in a groove narrower than itself.
        const double alone = cross(c, 60, 0, 8, 16, none).speed;
        struct { double wide, deep, off, turn; } left[] = {{0.11, 0.075, 0, 0}, {0.11, 0.075, 0.05, 0}, {0.11, 0.075, 0.12, 0}, {0.11, 0.075, 0, 0.05}, {0.13, 0.04, 0, 0}, {0.20, 0.08, 0, 0}, {0.30, 0.08, 0, 0}};
        for (const auto& t : left) {
            const Felt f = cross(c, 60, 0, 8, 16, track(70, t.off, t.turn, t.wide, t.deep));
            CHECK(f.speed > 0.97 * alone && f.speed < 1.03 * alone && f.end.fall == Fall::None, "along a groove %2.0f cm wide and %.1f deep, %2.0f cm beside its middle, turned %.2f: %.2f against %.2f m/s", t.wide * 100, t.deep * 100, t.off * 100, t.turn, f.speed, alone);
        }
    }
    {   // The same rider again and again on their own line.
        const Course l(CourseId::LongCarve);
        Trails tracks;
        const Daylight day{};
        double first = 0, slowest = 99;
        for (int run = 0; run < 5; ++run) {
            auto snow = std::make_unique<Snow>();
            BoardSim b;
            Ground g = l.start();
            snow->reset(g.point);
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3 * ridePace);
            Pilot p(l, skills::expert, 4);
            Trails before = tracks;
            double t = 0;
            for (int i = 0; t < 60 && b.s.pos.x < 200 && b.s.fall == Fall::None; ++i, t += DT) {
                g = l.sample(b.s.pos.x, b.s.pos.y);
                if (i % 12 == 0) before.update(b.s.pos, *snow, day, nullptr, 0.1);
                g = snow->under(g, b.s, b.tune, DT);
                b.step(p(b.s, DT), g, l, DT);
                snow->step(b.s, b.tune, g, l, DT);
                tracks.note(run, b.s, b.tune, g, false);
            }
            const double mean = b.s.fall == Fall::None ? b.s.pos.x / t : 0;
            if (run == 0) first = mean; else slowest = std::min(slowest, mean);
        }
        CHECK(slowest > 0.95 * first, "the fifth run down a line is as quick as the first: at least %.2f against %.2f m/s", slowest, first);
    }
    {   // Straight across, the board spans a trail and the rider glides over it, in deep snow too. The back foot makes it lighter still.
        const struct { const char* name; Surface on; double wide, deep, tilts; } kinds[] = {{"groomed", surfaces::groomed, 0.11, 0.08, 1.5}, {"light", surfaces::powder, 0.11, 0.11, 1.8}, {"medium", surfaces::medium, 0.26, 0.17, 1.8}, {"deep", surfaces::deep, 0.26, 0.24, 2.5}};
        for (const auto& k : kinds) {
            double tilt[2] = {}, swing[2] = {};
            bool up = true;
            for (int back = 0; back < 2; ++back) {
                auto snow = std::make_unique<Snow>();
                BoardSim b;
                Ground g = c.sample(60, 0);
                snow->reset(g.point);
                track(67, 0, 1.57, k.wide, k.deep)(*snow);
                b.reset(g.point, onPlane({1, 0, 0}, g.normal), 9);
                double least = 99, most = 0;
                for (int i = 0; i < 1200 && b.s.pos.x < 70; ++i) {
                    Ground bare = c.sample(b.s.pos.x, b.s.pos.y);
                    bare.surface = k.on;
                    g = snow->under(bare, b.s, b.tune, DT);
                    b.step({0, 0, 0, 0, k.on.depth > 0 ? foreFor(b.s, k.on) : 0, false, back ? -1.0 : 0.0}, g, DT);
                    snow->step(b.s, b.tune, g, c, DT);
                    if (b.s.pos.x < 65) continue;
                    tilt[back] = std::max(tilt[back], std::acos(std::min(1.0, dot(g.normal, bare.normal))) * 57.3);
                    least = std::min(least, b.s.load / 9.81);
                    most = std::max(most, b.s.load / 9.81);
                }
                swing[back] = most - least;
                up = up && b.s.fall == Fall::None;
            }
            CHECK(up && tilt[0] < k.tilts && swing[0] < 0.35 && tilt[1] < 0.9 * tilt[0], "straight across a trail in %s snow the board tips %.1f degrees and the load moves by %.2f g, on the back foot %.1f and %.2f", k.name, tilt[0], swing[0], tilt[1], swing[1]);
        }
    }
    {   // Nothing stays on a halfpipe's walls, and the floor between them is too hard to mark. All of it is snow one step short of ice.
        const Course p(CourseId::BigPark);
        double wall = 0;
        while (wall < 9 && p.sample(672, wall).normal.z > 0.6) wall += 0.05;
        const Ground side = p.sample(672, wall), floor = p.sample(672, 0);
        CHECK(side.surface.loose == 0 && side.surface.hold > 0.7 && p.iceAt(672, wall) == 0 && !p.keepsTracks(side.point), "a pipe's wall is hard snow, no ice, and takes no tracks from %.1f m out", wall);
        CHECK(floor.surface.hold == side.surface.hold && floor.surface.loose < 0.3 && floor.surface.depth == 0, "its floor is the same, and a board hardly marks it");
    }
    {   // Deep snow that somebody has packed is quicker, with nothing in the code that says so.
        const Course p(CourseId::Powder);
        double at = 300; while (at < 500 && p.surfaceAt(at, p.trackCentre(at)).depth < 0.3) at += 5;
        const double y = p.trackCentre(at);
        const Felt soft = cross(p, at, y, 8, 12, none, -0.5), packed = cross(p, at, y, 8, 12, track(at + 13, y, 0, 0.5, 0.2), -0.5);
        CHECK(packed.speed > soft.speed + 0.1 && packed.end.fall == Fall::None, "in deep snow a trench is quicker to follow: %.2f against %.2f m/s after 12 m (falls %d %d)", packed.speed, soft.speed, int(packed.end.fall), int(soft.end.fall));
    }
    {   // Tracks beyond the fine snow are drawn from section(), so it must have the shape that groove() lays.
        for (const auto& [wide, deep] : {std::pair{0.11, 0.04}, {0.26, 0.03}, {0.5, 0.2}}) {
            Snow s; s.reset(c.sample(60, 0).point);
            track(66, 0, 0, wide, deep)(s);
            double worst = 0;
            for (double off = -0.8; off <= 0.8; off += Snow::cell) {
                const double y = (std::floor(off / Snow::cell) + 0.5) * Snow::cell;
                worst = std::max(worst, std::fabs(s.at(1650, Snow::index(y)).height - s.section(wide, deep, y, s.lumpAt(66.01, y))));
            }
            CHECK(worst < 0.004, "a groove %2.0f cm wide and %2.0f deep is drawn far off as it is laid close by, within %.1f mm", wide * 100, deep * 100, worst * 1000);
        }
    }
    {   // A track laid again after the fine snow moved on is a dent with banks, and laying it twice is the same as once.
        Snow s; s.reset(c.sample(60, 0).point);
        track(66, 0, 1.4, 0.13, 0.08)(s);
        const std::vector<Snow::Cell> once = s.cells;
        track(66, 0, 1.4, 0.13, 0.08)(s);
        double low = 0, high = 0, off = 0;
        for (size_t i = 0; i < once.size(); ++i) { low = std::min(low, double(once[i].height)); high = std::max(high, double(once[i].height)); off = std::max(off, double(std::fabs(once[i].height - s.cells[i].height))); }
        CHECK(low < -0.07 && high > 0.02 && off < 1e-6, "an older track is laid with its banks, once: %.1f cm deep, %.1f cm up", -low * 100, high * 100);
        CHECK(std::fabs(s.heapedVolume() + s.packedVolume) < 1e-4, "no snow made or lost by laying it");
    }
    std::printf("%d failed\n", failed);
    return failed != 0;
}
