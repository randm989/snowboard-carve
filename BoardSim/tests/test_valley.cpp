// Rides the mission that ends where it began: a hole that isn't cleared or a fall off the wall starts it over, a plain fall doesn't,
// two of the others ride on the land overhead, and at the end everybody stands at the top above tracks that stop.
//   test_valley        all of it
//   test_valley talk   and what happens when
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

struct Told { bool ended = false, high = true, empty = true; int runs = 1, falls = 0, shorts = 0, drops = 0, lit = 0, others = 0; double time = 0, over = 1e9, dark = 1e9, tracks = 0, stands = 0; std::string log; };

static Told ride(double speed, unsigned seed, int at, bool brakes) {
    Told told;
    Missions m;
    m.choose(at);
    Course c(m.mission().course);
    Riders riders(c);
    BoardSim me;
    Snow snow;
    Blasts blasts;
    std::unique_ptr<Pilot> pilot;
    const auto put = [&] {
        blasts.reset(c, false);
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, !m.crowd());
        snow.reset(me.s.pos);
        m.begin(riders, c, me.s);
        PilotOptions o;
        o.speed = speed;
        pilot = std::make_unique<Pilot>(c, skills::intermediate, seed + 100u * unsigned(told.runs), o);
    };
    put();
    double after = 0, lost = 0, lastLit = -1;
    bool last = false;
    for (double t = 0; t < 1500 && after < 1; t += DT) {
        if (m.moves()) { put(); last = true; told.time = t; }
        if (m.view().failed && (lost += DT) > 2.8) { lost = 0; ++told.runs; lastLit = -1; if (told.runs > 14) break; put(); }
        const MissionView& v = m.view();
        pilot->halt = brakes && me.s.pos.x > c.charges()[0].x - 28 && length(me.s.vel) > 3;
        const Input in = m.plays() ? m.play(me.s, c, DT) : (*pilot)(me.s, DT);
        m.prepare(me.tune, me.s);
        blasts.step(c, me.s, snow, DT);
        const Ground g = c.beneath(me.s.pos);
        me.step(in, g, c, DT);
        riders.step(me.s, me.tune, g, snow, DT);
        const bool was = v.failed;
        m.update(me.s, riders, c, DT);
        if (v.failed && !was) {
            (v.setback == Setback::Short ? told.shorts : told.drops)++;
            char w[120]; std::snprintf(w, sizeof w, "      run %d: %s at %.0f, %.0f m/s\n", told.runs, v.result.c_str(), me.s.pos.x, length(me.s.vel)); told.log += w;
        }
        if (!last && !v.failed && me.s.fall != Fall::None && length(me.s.vel) < 0.3) {
            const double x = me.s.pos.x, y = c.trackCentre(x);
            const Ground there = c.under({x, y, me.s.pos.z + 3});
            me.reset(there.point, onPlane({1, 0, 0}, there.normal), 2);
            ++told.falls;
        }
        if (!last && !v.failed) {
            const bool lit = c.gem.glow > 0.5;
            if (lit && lastLit < 0) { lastLit = t; ++told.lit; }
            if (!lit) lastLit = -1;
            for (const Charge& h : c.charges()) if (me.s.pos.x > h.x - h.radius - 6 && me.s.pos.x < h.x - h.radius - 5.8) told.dark = std::min(told.dark, lastLit < 0 ? -1 : t - lastLit);
            if (int(t * 120) % 12 == 0 && me.s.pos.x > 1780 && me.s.pos.x < 1980) {
                c.fold.rows(me.s.pos.x, me.s.pos.y);
                const Vec3 eye = c.fold.seen(me.s.pos);
                for (int i : m.mission().over) if (const auto* p = riders.person(m.idOf(i))) {
                    const Vec3 d = c.fold.seen(p->sim.s.pos) - eye;
                    if (d.z > 1.2 * std::hypot(d.x, d.y)) told.over = std::min(told.over, length(d));
                }
            }
        } else if (last && v.cue == 1) {
            told.ended = v.passed; after += DT;
            told.stands = std::max(told.stands, me.s.pos.x);
            told.high = told.high && me.s.pos.x < 40 && length(me.s.vel) < 0.5;
            told.others = 0;
            for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) { told.others += p->sim.s.pos.x < 40 && length(p->sim.s.vel) < 0.5; told.empty = told.empty && p->sim.s.pos.x < 40; }
            told.tracks = m.view().spot.x;
        }
    }
    return told;
}

int main(int argc, char**) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].loops > 0) at = i;
    CHECK(at >= 0, "there is a mission that ends where it began");
    if (at < 0) return 1;
    std::vector<Told> all(4);
    std::vector<std::thread> riding;
    const double speeds[] = {9, 12, 15, 9};
    for (size_t i = 0; i < 4; ++i) riding.emplace_back([&, i] { all[i] = ride(speeds[i], unsigned(5 + i), at, i == 3); });
    for (auto& one : riding) one.join();
    int shorts = 0, ended = 0;
    for (size_t i = 0; i < 3; ++i) {
        const Told& t = all[i];
        if (argc > 1) std::printf("%s", t.log.c_str());
        std::printf("--- %.0f m/s: %d runs, %.0f s in all, %d plain falls, %d holes missed, %d off the wall\n", speeds[i], t.runs, t.time, t.falls, t.shorts, t.drops);
        shorts += t.shorts; ended += t.ended;
        CHECK(t.ended, "%.0f m/s: comes to the last scene", speeds[i]);
        if (!t.ended) continue;
        CHECK(t.lit >= 4 && t.dark > 1.5, "%.0f m/s: the light is on %d times, and for %.1f s before each hole", speeds[i], t.lit, t.dark);
        CHECK(t.over < 75, "%.0f m/s: somebody rides overhead, %.0f m up", speeds[i], t.over);
        CHECK(t.high && t.others == 5 && t.empty, "%.0f m/s: all six stand still at the top, the player %.0f m down (%d others)", speeds[i], t.stands, t.others);
        CHECK(t.tracks > 80, "%.0f m/s: the tracks stop %.0f m down", speeds[i], t.tracks);
    }
    CHECK(all[3].shorts > 0, "somebody who brakes before the first hole goes into it (%d missed)", all[3].shorts);
    if (argc > 1) std::printf("%s", all[3].log.c_str());
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
