// Rides the run with the old tracks: whoever keeps to them hears that, is never told off and comes to the tree where they end;
// whoever doesn't is called back, and has lost them if they still don't come. Everybody else stays behind, so that the only
// tracks ahead are the old ones, and the light comes well before all that changes. Run from the repository root.
//   test_somebody         all of it
//   test_somebody talk    and what happens when
#include "../core/Blasts.h"
#include "../core/GameUi.h"
#include "../core/Missions.h"
#include "../core/Pilot.h"
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

// `follows`: rides in the first track, and otherwise down the middle. From `leaves` to `back` `aside` m from it, or by way `by` if that is above -1.
struct Plan { const char* name; double speed; bool follows; double leaves, back, aside; int by; unsigned seed; };
struct Told {
    bool ended = false, lost = false, called = false, returned = false;
    double time = 0, hears = 0, rides = 0, ahead = -1e9, dark = 1e9, lostAt = 0, calledAt = 0, alone = 0, most = 0;
    int falls = 0, seen = 0;
    std::string log;
};

static Told ride(const Plan& way, int at) {
    Told told;
    Missions m;
    m.choose(at);
    Course c(m.mission().course);
    Riders riders(c);
    BoardSim me;
    Snow snow;
    Blasts blasts;
    std::unique_ptr<Pilot> pilot;
    const auto say = [&](const char* what, double v, double t) { char w[160]; std::snprintf(w, sizeof w, "      %-14s %6.1f s  at %6.1f  %4.1f m/s   %s %.1f\n", way.name, t, me.s.pos.x, length(me.s.vel), what, v); told.log += w; };
    const auto lane = [&](double x) {
        double y = c.trackCentre(x) + (way.follows ? c.traces()[0].off(x) : 0);
        if (way.by >= 0 && x > c.ways()[size_t(way.by)].x0 && x < c.ways()[size_t(way.by)].x1) y = c.ways()[size_t(way.by)].line(x);
        if (x > way.leaves && x < way.back) y += way.aside * std::min(1.0, (x - way.leaves) / 30);
        return y;
    };
    const auto put = [&] {
        blasts.reset(c, false);
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, !m.crowd());
        snow.reset(me.s.pos);
        m.begin(riders, c, me.s);
        PilotOptions o;
        o.speed = way.speed;
        o.lane = lane;
        if (way.by >= 0 || way.back > 0) o.middle = lane;
        pilot = std::make_unique<Pilot>(c, skills::expert, way.seed, o);
    };
    put();
    double lit = -1, after = 0, still = 0;
    size_t down = 0;
    bool last = false;
    for (double t = 0; t < 420 && after < 3; t += DT) {
        if (m.moves()) { put(); last = true; told.time = t; }
        const Input in = m.plays() ? m.play(me.s, c, DT) : (*pilot)(me.s, DT);
        m.prepare(me.tune, me.s);
        blasts.step(c, me.s, snow, DT);
        me.step(in, c.beneath(me.s.pos), c, DT);
        if (way.aside > 0 && me.s.pos.x > way.leaves) {  // through the woods as if there were no trees
            const Ground g = c.sample(me.s.pos.x + way.speed * DT, lane(me.s.pos.x));
            me.s.pos = g.point; me.s.vel = {way.speed, 0, 0}; me.s.fall = Fall::None; me.s.airborne = false;
        }
        riders.step(me.s, me.tune, c.sample(me.s.pos.x, me.s.pos.y), snow, DT);
        still = !last && length(me.s.vel) < 0.4 ? still + DT : 0;  // against a tree, say, where a player pushes off
        if (!last && ((me.s.fall != Fall::None && length(me.s.vel) < 0.3) || still > 4)) {
            still = 0;
            const double x = me.s.pos.x > c.notches()[0].x - 1 && me.s.pos.x < c.notches()[0].x + 8 ? c.notches()[0].x + 16 : me.s.pos.x;  // out of the gap, as Lost.h does it
            const Ground there = c.under({x, way.by >= 0 ? lane(me.s.pos.x) : c.trackCentre(me.s.pos.x), me.s.pos.z});
            say("fell", double(int(me.s.fall)), t);
            me.reset(there.point, onPlane({1, 0, 0}, there.normal), 2);
            ++told.falls;
        }
        m.update(me.s, riders, c, DT);
        const MissionView& v = m.view();
        if (v.failed) { told.lost = v.setback == Setback::OffTrack; told.lostAt = me.s.pos.x; say("lost", t, t); break; }
        if (last) { if (v.cue == 1) { told.ended = v.passed; after += DT; told.hears = std::max(told.hears, 0.0); } continue; }
        if (me.s.pos.x > 40) { told.rides += DT; told.hears += DT * c.gem.hum; told.most = std::max(told.most, c.gem.hum); }
        if (!told.called && v.warning == "Get back to the tracks.") { told.called = true; told.calledAt = me.s.pos.x; say("called", c.gem.hum, t); }
        told.returned = told.returned || v.odd.back() >= 0;
        const bool on = c.gem.glow > 0.5;
        if (on && lit < 0) { lit = t; say("light", 0, t); }
        if (!on && lit >= 0) { say("dark after", t - lit, t); lit = -1; }
        const auto changes = [&](const char* what) { const double lead = lit < 0 ? -1 : t - lit; say(what, lead, t); told.dark = std::min(told.dark, lead); ++told.seen; };
        size_t folded = 0;
        for (size_t i = 0; i < c.snaps().size(); ++i) folded += c.down(i);
        if (folded > down) changes("tree, lit for");
        down = folded;
        for (const Heave& h : c.heaves()) if (me.s.pos.x > h.from && me.s.pos.x < h.from + 0.5 && me.s.pos.x - me.s.vel.x * DT <= h.from) changes("ground, lit for");
        for (const Fold& f : c.folds()) if (me.s.pos.x > f.from && me.s.pos.x - me.s.vel.x * DT <= f.from) changes("roll, lit for");
        double near_ = 1e9;
        for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) {
            if (const double gap = p->sim.s.pos.x - me.s.pos.x; me.s.pos.x > 45 && me.s.fall == Fall::None && gap > told.ahead) { if (gap > 6 && int(gap / 6) > int(told.ahead / 6)) say(m.mission().cast[i].name, gap, t); told.ahead = gap; }
            near_ = std::min(near_, std::fabs(p->sim.s.pos.x - me.s.pos.x));
        }
        if (near_ > 60) told.alone += DT;
    }
    return told;
}

int main(int argc, char**) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].follow.any()) at = i;
    CHECK(at >= 0, "there is a mission with old tracks to follow");
    if (at < 0) return 1;
    {
        const Course c(missions()[size_t(at)].course);
        double tree = 0;
        for (const Sight& s : c.sights()) if (s.kind == Sight::OldTree) tree = s.x;
        double least = 1e9, most = 0, past = -1e9;
        for (const Trace& t : c.traces()) {
            least = std::min(least, tree - t.x1); most = std::max(most, tree - t.x1);
            for (double x = t.x0 + 45; x < t.x1; x += 2) past = std::max(past, std::fabs(t.off(x)) - c.trackHalf(x));
        }
        CHECK(least > 0.5 && most < 6, "all %zu tracks end at the tree, %.1f to %.1f m before it", c.traces().size(), least, most);
        CHECK(past < 2.5, "they stay on the run, but for %.1f m up its sides", past);
    }
    const std::vector<Plan> ways = {{"steady", 9, true, 0, 0, 0, -1, 5}, {"quick", 13, true, 0, 0, 0, -1, 6}, {"careful", 7, true, 0, 0, 0, -1, 9}, {"goes around", 8, true, 0, 0, 0, 0, 7},
                                   {"middle", 9, false, 0, 0, 0, -1, 11}, {"strays a bit", 8, true, 0, 0, 0, 1, 12}, {"rides off", 9, true, 240, 1900, 20, -1, 13}};
    std::vector<Told> all(ways.size());
    std::vector<std::thread> riding;
    for (size_t i = 0; i < ways.size(); ++i) riding.emplace_back([&, i] { all[i] = ride(ways[i], at); });
    for (auto& one : riding) one.join();
    for (size_t i = 0; i < ways.size(); ++i) {
        const Told& t = all[i];
        const Plan& w = ways[i];
        if (argc > 1) std::printf("%s", t.log.c_str());
        std::printf("--- %s: %.0f s, %d falls, hears it %.0f%%, %d changes\n", w.name, t.time, t.falls, 100 * t.hears / std::max(1.0, t.rides), t.seen);
        if (w.aside > 0) { CHECK(t.called && t.lost && t.lostAt > t.calledAt + 40 && t.lostAt < t.calledAt + 120, "%s: is called at %.0f m and has lost them at %.0f m", w.name, t.calledAt, t.lostAt); continue; }
        CHECK(t.ended && !t.lost, "%s: comes to the tree, and everybody is there", w.name);
        if (w.by == 1) CHECK(t.called && t.returned, "%s: is called at %.0f m, and is back in time", w.name, t.calledAt);
        if (w.follows && w.by != 1) CHECK(!t.called && t.hears > (w.by == 0 ? 0.45 : 0.55) * t.rides, "%s: hears the tracks and is never told off", w.name);
        CHECK(t.seen >= 7 && t.dark > 1.5, "%s: %d things change, the light on for %.1f s before each", w.name, t.seen, t.dark);
        CHECK(t.ahead < 10, "%s: the others stay behind (%.1f m ahead at most)", w.name, t.ahead);
        CHECK(t.alone < 0.12 * t.time, "%s: hardly ever alone (%.0f s)", w.name, t.alone);
    }
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
