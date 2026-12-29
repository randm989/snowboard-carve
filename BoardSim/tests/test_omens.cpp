// Rides the run on which the hill does odd things, at several paces: the snow comes up under each of the others where the player
// can see it and lies flat before the player is there, a light in the jacket comes ahead of everything that follows, and the
// whole party gets down through the hill and out again. Run from the repository root.
//   test_omens         all of it
//   test_omens talk    and what happens when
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

struct Pace { const char* name; double speed, stopAt, stopFor; unsigned seed; };
struct Told {
    bool ended = false, lit = false, onRoof = false, shut = false;
    double time = 0, underSwell = 0, alone = 0, nearest = 1e9, dark = 1e9, stuck = 0;
    double floated = 0, held = 0, air = 0;
    int into = 0, backs = 0;
    int falls = 0, trips = 0, struck = 0, inside = 0, out = 0;
    std::vector<double> odd;
    std::string log;
};

static Told ride(const Pace& way, int at) {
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
        pilot = std::make_unique<Pilot>(c, skills::intermediate, way.seed, o);
    };
    m.stand(Scene::Before);  // past the lift
    put();
    double stood = 0, after = 0, lastLit = -1, still = 0;
    bool last = false, up = false, in_gap = false;
    std::vector<char> under(m.mission().cast.size(), 0), through(under.size(), 0);
    size_t blown = 0, down = 0;
    for (double t = 0; t < 700 && after < 6; t += DT) {
        if (m.moves()) { put(); last = true; told.time = t; told.odd = std::vector<double>(told.odd); }
        pilot->halt = way.stopFor > 0 && me.s.pos.x > way.stopAt && stood < way.stopFor;
        if (pilot->halt) stood += DT;
        if (last && m.view().cue >= 1) m.act = "glow";
        Input in = m.plays() ? m.play(me.s, c, DT) : (*pilot)(me.s, DT);
        if (m.view().air) { told.floated += DT; in.handLeft = told.floated > 1.5; told.air = std::max(told.air, me.s.airTime); if (m.view().air == 2) told.held += DT; }
        m.prepare(me.tune, me.s);
        const double mine = DT * m.slow();
        blasts.step(c, me.s, snow, DT);
        const Ground g = c.beneath(me.s.pos);
        me.step(in, g, c, mine);
        if (!last && c.inNotch(me.s.pos.x, me.s.pos.y) && !me.s.airborne && !in_gap) { in_gap = true; ++told.into; say("into the gap", 0, t); }
        riders.step(me.s, me.tune, g, snow, DT);
        told.struck += riders.struck;
        riders.struck = false;
        if (!last && me.s.fall != Fall::None && length(me.s.vel) < 0.3) {
            const Ground there = c.under(me.s.pos);
            say("fell", double(int(me.s.fall)), t);
            me.reset(there.point, onPlane({1, 0, 0}, there.normal), 2);
            ++told.falls;
        }
        m.update(me.s, riders, c, DT);
        const MissionView& v = m.view();
        if (!last) {
            told.odd = v.odd;
            told.onRoof |= c.onRoof(me.s.pos);
            if (c.swell.high > 0.05) {
                if (!up) { ++told.trips; say("swell ahead by", c.swell.x - me.s.pos.x, t); }
                told.nearest = std::min(told.nearest, c.swell.x - me.s.pos.x);
            }
            up = c.swell.high > 0.05;
            const bool lit = c.gem.glow > 0.5;
            if (lit && lastLit < 0) { lastLit = t; say("light", 0, t); }
            if (!lit && lastLit >= 0) { say("dark after", t - lastLit, t); lastLit = -1; }
            // Whatever happens, happens under the light.
            size_t folded = 0;
            for (size_t i = 0; i < c.snaps().size(); ++i) folded += c.down(i);
            if (folded > down) { say("tree, lit for", lastLit < 0 ? -1 : t - lastLit, t); told.dark = std::min(told.dark, lastLit < 0 ? -1 : t - lastLit); }
            down = folded;
            if (size_t(c.blows()) > blown) { say("falls in, lit for", lastLit < 0 ? -1 : t - lastLit, t); told.dark = std::min(told.dark, lastLit < 0 ? -1 : t - lastLit); blown = size_t(c.blows()); }
            for (const Heave& h : c.heaves()) if (me.s.pos.x > h.from && me.s.pos.x < h.from + 0.2) told.dark = std::min(told.dark, lastLit < 0 ? -1 : t - lastLit);
            double near_ = 1e9;
            for (size_t i = 0; i < under.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) {
                near_ = std::min(near_, std::fabs(p->sim.s.pos.x - me.s.pos.x));
                if (c.inside(p->sim.s.pos) > 0.9) under[i] = 1;
                if (under[i] && p->sim.s.pos.x > c.cavern().x2) through[i] = 1;
                if (!c.blown(0) && p->sim.s.pos.x > c.cavern().x0 - 25) told.shut = true;
            }
            if (near_ > 60) told.alone += DT;
            if (!pilot->halt && length(me.s.vel) < 0.5) still += DT; else still = 0;
            if (still > 3) {  // down right behind a tree that lies there: back to a spot above it, as anybody would
                say("goes back", 0, t);
                ++told.backs;
                const double x = me.s.pos.x - 22, y = c.trackCentre(x);
                me.reset(c.sample(x, y).point, onPlane({1, c.trackCentre(x + 1) - y, 0}, c.sample(x, y).normal), 3);
                still = 0;
            }
            told.stuck = std::max(told.stuck, still);
        } else if (v.cue == 2) { told.ended = v.passed; told.lit = c.gem.glow > 0.5; after += DT; }
    }
    for (size_t i = 0; i < under.size(); ++i) { told.inside += under[i]; told.out += through[i]; }
    return told;
}

int main(int argc, char**) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (!missions()[size_t(i)].omens.trips.empty()) at = i;
    CHECK(at >= 0, "there is a mission on which the hill does odd things");
    if (at < 0) return 1;
    const std::vector<Pace> ways = {{"steady", 9, 0, 0, 5}, {"fast", 14, 0, 0, 6}, {"slow", 6, 0, 0, 7}, {"stops for 30 s", 9, 1455, 30, 8}, {"steady too", 10, 0, 0, 11}, {"flat out", 18, 0, 0, 12}};
    std::vector<Told> all(ways.size());
    std::vector<std::thread> riding;
    for (size_t i = 0; i < ways.size(); ++i) riding.emplace_back([&, i] { all[i] = ride(ways[i], at); });
    for (auto& one : riding) one.join();
    for (size_t i = 0; i < ways.size(); ++i) {
        const Told& t = all[i];
        const char* n = ways[i].name;
        if (argc > 1) std::printf("%s", t.log.c_str());
        int happened = 0;
        for (double o : t.odd) happened += o >= 0;
        std::printf("--- %s: %.0f s, %d falls, %d trips, %d of %zu odd things\n", n, t.time, t.falls, t.trips, happened, t.odd.size());
        CHECK(t.ended && t.lit, "%s: comes to the last scene, and the light is on", n);
        CHECK(t.floated > 2 && t.floated < 6 && t.held > 0.8 && t.into == 0, "%s: over the gap time nearly stops until they have the board, %.1f s, %.1f of it holding on", n, t.floated, t.held);
        CHECK(t.trips >= (ways[i].speed > 12 ? 2 : 3) && t.nearest > 5, "%s: the snow comes up under %d of them, and is flat again with %.0f m to go", n, t.trips, t.nearest);
        CHECK(t.dark > 2, "%s: the light is on for %.1f s before anything else happens", n, t.dark);
        CHECK(t.struck == 0, "%s: none of the others throws the player, who can't help running into them there: %d", n, t.struck);
        CHECK(!t.shut && !t.onRoof, "%s: the way down is open before anybody is there", n);
        CHECK(t.inside >= 4 && t.out >= 4, "%s: %d of the five others go under and %d come out", n, t.inside, t.out);
        CHECK(t.alone < 0.1 * t.time, "%s: hardly ever alone (%.0f s)", n, t.alone);
        CHECK(t.backs <= 1, "%s: has to go back to a spot %d times", n, t.backs);
    }
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
