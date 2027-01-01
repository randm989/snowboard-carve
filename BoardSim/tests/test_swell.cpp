// The runs for after the story: the sea that rolls up the hill, and the mountain that tips. What moves lies still in time, nobody gets stuck, and both wait for the end of the story.
#include "../playtest/Pro.h"
#include "../core/GameUi.h"
#include "../core/Pilot.h"
#include <cstdio>
#include <future>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { if (!(ok)) { ++failed; std::printf("FAIL  " __VA_ARGS__); std::printf("\n"); } } while (0)

struct Ride { Fall fall = Fall::None; double x = 0, seconds = 0; };
static Ride ride(CourseId id, const Skill& skill, unsigned seed, double speed) {
    const Course c(id);
    BoardSim sim;
    const Ground start = c.start();
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 2.5);
    PilotOptions o;
    o.speed = speed;
    Pilot pilot(c, skill, seed, o);
    const double dt = 1 / 120.0;
    Ride r;
    for (; r.seconds < 300 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; r.seconds += dt) sim.step(pilot(sim.s, dt), c.beneath(sim.s.pos), c, dt);
    r.fall = sim.s.fall;
    r.x = sim.s.pos.x;
    return r;
}
static int down(CourseId id, const char* who, const Skill& skill, double speed, unsigned riders = 16) {
    const double far_ = Course(id).length;
    std::vector<std::future<Ride>> all;
    for (unsigned seed = 1; seed <= riders; ++seed) all.push_back(std::async(std::launch::async, ride, id, std::cref(skill), seed, speed));
    int through = 0;
    double seconds = 0;
    for (auto& one : all) { const Ride r = one.get(); if (r.fall == Fall::None && r.x >= far_) { ++through; seconds += r.seconds; } else std::printf("      %s: %s at %.0f m\n", who, r.fall == Fall::None ? "stuck" : "falls", r.x); }
    std::printf("%s: %d of %u down, %.0f s\n", who, through, riders, seconds / std::max(1, through));
    return through;
}

int main() {
    const Layout l = levels_::groundswell();
    const Course c(CourseId::Groundswell);
    // Wherever the rider is, the snow round them is seen where it is ridden, and no two waves lie at one place.
    double comes = 0;
    for (double x = 0; x < c.length; x += 6) {
        c.fold.rows(x, c.trackCentre(x));
        for (double u = x - 12; u < x + 16; u += 2) for (double off : {-12.0, 0.0, 12.0}) {
            const double y = c.trackCentre(u) + off;
            const Vec3 p{u, y, c.bare(u, y)};
            CHECK(std::fabs(c.fold.seen(p).z - p.z) < 0.35, "at %.0f m the snow at %.0f is seen %.2f m from where it is ridden", x, u, c.fold.seen(p).z - p.z);
        }
        for (double u = x + 60; u < x + 300; u += 6) { const Vec3 p{u, c.trackCentre(u), c.bare(u, c.trackCentre(u))}; comes = std::max(comes, c.fold.seen(p).z - p.z); }
        int lie = 0;
        for (const Heave& h : l.heaves) { lie += h.up(x) != 0 || h.lean(x) != 0; if (x <= h.to + 12) CHECK(h.up(x) == 0 && h.lean(x) == 0, "a wave that lies still from %.0f m on is under the rider at %.0f", h.to, x); }
        CHECK(lie < 2, "%d waves lie at %.0f m", lie, x);
    }
    CHECK(comes > 0.8, "a wave on its way stands at most %.1f m above the snow it will leave", comes);
    // Somebody who stops anywhere can set off again.
    double least = 90, where = 0;
    for (double x = 380; x < 1600; x += 1) {
        const double y = c.trackCentre(x), falls = std::atan(c.bare(x - 0.5, y) - c.bare(x + 0.5, y)) * 57.3;
        if (falls < least) least = falls, where = x;
    }
    std::printf("the flattest is %.1f degrees, at %.0f m\n", least, where);
    CHECK(least > 0.8, "the hill falls only %.1f degrees at %.0f m", least, where);
    // Josh, 2027-01-01: a run is tried by a rider two levels above it and is not eased for weaker ones. And nobody gets down by going straight.
    const auto fits = [](CourseId id) {
        const pro::Ride r = pro::ride(Course(id));
        std::printf("%s: a pro %s, %.0f s\n", levelOf(id).name, r.down ? "gets down" : "FAILS", r.time);
        CHECK(r.down, "%s: too hard even for a pro, who gets to %.0f m", levelOf(id).name, r.to);
    };
    fits(CourseId::Groundswell);
    down(CourseId::Groundswell, "expert", skills::expert, 0);
    CHECK(down(CourseId::Groundswell, "no edges", skills::noEdges, 0) == 0, "it can be ridden without an edge");

    // The mountain that tips: on its feet, over once and over twice, and each wall is still before anybody is on it.
    const Course tips(CourseId::Lopsided);
    double lowest = 1;
    for (double x = 0; x < tips.length; x += 6) {
        tips.fold.rows(x, tips.trackCentre(x));
        lowest = std::min(lowest, tips.fold.felt(x, tips.trackCentre(x)).lies({0, 0, 1}).z);
        const Vec3 p{x, tips.trackCentre(x), tips.bare(x, tips.trackCentre(x))};
        CHECK(length(tips.fold.seen(p) - p) < 0.35, "at %.0f m the snow is seen %.2f m from where it is ridden", x, length(tips.fold.seen(p) - p));
        for (const Heave& h : tips.heaves()) if (x <= h.to + 12) CHECK(h.up(x) == 0 && h.lean(x) == 0 && h.wall(x) == 0, "a wall that is still from %.0f m on is under the rider at %.0f", h.to, x);
    }
    CHECK(lowest < -0.95, "the land never lies upside down");
    fits(CourseId::Lopsided);
    down(CourseId::Lopsided, "expert", skills::expert, 0);
    CHECK(down(CourseId::Lopsided, "no edges", skills::noEdges, 0) == 0, "it can be ridden without an edge");

    // No menu names it before the story is over, unless Settings says so, and that is kept.
    ui::GameUi game;
    const Level& sea = levelOf(CourseId::Groundswell);
    CHECK(isZany(sea.id) && game.hidden(sea), "the run is there from the start");
    CHECK(game.hidden(levelOf(CourseId::Lopsided)), "the second one is there from the start");
    game.settings.zany = true;
    CHECK(!game.hidden(sea), "the switch does not open it");
    const std::string kept = game.save();
    ui::GameUi again;
    again.load(kept);
    CHECK(again.settings.zany, "the switch is forgotten");
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
