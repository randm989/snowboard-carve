// Rides a run that is taken together, from the top to the last scene: the group keeps to the slower player and waits, and at
// the bottom the snow moves and both players go down. Run from the repository root.
//   test_outing          all of it
//   test_outing talk     and where everybody is, every 15 s
#include "../core/Missions.h"
#include "../core/Pilot.h"
#include "../core/StandIn.h"
#include <map>
#include <cstdio>
#include <memory>
#include <set>
#include <thread>
#include <vector>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

// `level`: somebody who does what the teacher says, with that much to do. -1 is somebody who rides past all of it.
struct Pace { const char* name; double speed, stopAt, stopFor; unsigned seed; int level = -1; bool goofy = false; };
struct Told {
    bool ended = false, passed = false, failed = false, rose = false, still = false, mateFell = false, iFell = false, glanced = false, early = false;
    double time = 0, ahead = 0, behind = 0, alone = 0, off = 0, apart = 0;
    int waited = 0, stood = 0, falls = 0, taughtFalls = 0;
    std::map<std::string, double> began;  // where each move came up, m down the run
    std::set<std::string> done;           // and what was learned
    double slow = 0, longest = 0;
};

static Told ride(const Pace& way, int at, bool talk) {
    Told told;
    Missions m;
    m.choose(at);
    const Course c(m.mission().course);
    Riders riders(c);
    BoardSim me;
    Snow snow;
    std::unique_ptr<Pilot> pilot;
    std::unique_ptr<StandIn> hand;
    StickLean stick;
    const int level = way.level < 0 ? int(Helper::Expert) : way.level;
    m.school.level = level; m.school.goofy = way.goofy; m.school.stick = &stick;
    const auto put = [&] {
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, !m.crowd());
        snow.reset(me.s.pos);
        m.begin(riders, c, me.s);
        PilotOptions o;
        o.speed = way.speed;
        pilot = std::make_unique<Pilot>(c, skills::intermediate, way.seed, o);
        StandIn::Way does;
        does.level = level; does.seed = way.seed; does.speed = way.speed; does.goofy = way.goofy;
        if (way.level >= 0) hand = std::make_unique<StandIn>(c, does);
    };
    put();
    for (int i = 0; i < 240; ++i) m.update(me.s, riders, c, DT);
    const double waited = m.view().time;
    put();  // a restart, soon after the start
    CHECK(waited > 1 && m.view().time == 0, "a restart after %.1f s starts the clock over, and with it what they tell", waited);
    bool last = false;
    double stood = 0, after = 0, say = 0, slowFor = 0;
    for (double t = 0; t < 900 && after < 6; t += DT) {
        if (m.moves()) { put(); last = true; told.time = t; }
        pilot->halt = way.stopFor > 0 && me.s.pos.x > way.stopAt && stood < way.stopFor;
        if (pilot->halt) stood += DT;
        const Ground g = c.beneath(me.s.pos);
        const std::string key = m.school.key();
        if (!key.empty() && !told.began.count(key)) told.began[key] = me.s.pos.x;
        if (*m.school.said() && key.empty()) told.done.insert(m.school.said());
        const double slow = m.slow();
        slowFor = slow < 0.5 ? slowFor + DT : 0;
        told.longest = std::max(told.longest, slowFor);
        told.slow += slow < 0.5 ? DT : 0;
        me.tune.assist = Helper::assistOf(level);
        const Input in = m.plays() ? m.play(me.s, c, DT) : hand ? hand->ride(me.s, g, me.tune, DT, &m) : (*pilot)(me.s, DT);
        m.prepare(me.tune, me.s);
        const bool stood_ = me.s.fall == Fall::None;
        me.step(in, g, c, slow * DT);
        if (stood_ && me.s.fall != Fall::None) { if (talk) std::printf("      %s falls (%d) at %.0f in '%s'\n", way.name, int(me.s.fall), me.s.pos.x, key.c_str()); told.taughtFalls += !key.empty(); }
        riders.step(me.s, me.tune, g, snow, DT);
        if (!last && me.s.fall != Fall::None && length(me.s.vel) < 0.3) {
            const Ground up = c.sample(me.s.pos.x, me.s.pos.y);
            me.reset(up.point, onPlane({1, 0, 0}, up.normal), 2);
            ++told.falls;
        }
        m.update(me.s, riders, c, DT);
        const MissionView& v = m.view();
        told.failed = told.failed || v.failed;
        double nearest = 1e9, front = -1e9, back = 1e9;
        const Riders::Person* mate = nullptr;
        for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) {
            const double gap = p->sim.s.pos.x - me.s.pos.x;
            nearest = std::min(nearest, std::fabs(gap));
            front = std::max(front, gap);
            back = std::min(back, gap);
            if (m.mission().cast[i].does == Cast::Learns) mate = p;
        }
        if (!last) {
            if (t > 20) { told.ahead = std::max(told.ahead, front); told.behind = std::max(told.behind, -back); if (nearest > 60) told.alone += DT; }
            told.waited = std::max(told.waited, v.waited);
        } else {
            if (v.cue == 0 && (me.s.fall != Fall::None || (mate && mate->sim.s.fall != Fall::None))) told.early = true;
            told.rose = told.rose || c.swell.high > 0.5;
            told.iFell = told.iFell || me.s.fall != Fall::None;
            told.mateFell = told.mateFell || (mate && mate->sim.s.fall != Fall::None);
            Vec3 look;
            told.glanced = told.glanced || (m.glances(look) && mate && mate->animator.glances);
            if (v.cue == 2) {
                after += DT;
                told.still = c.swell.high == 0;
                if (mate) told.apart = std::hypot(mate->sim.s.pos.x - me.s.pos.x, mate->sim.s.pos.y - me.s.pos.y);
                told.stood = 0;
                for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) told.stood += p != mate && p->sim.s.fall == Fall::None && length(p->sim.s.vel) < 0.3;
                told.ended = true;
                told.passed = v.passed;
            }
        }
        if (talk && (say -= DT) <= 0) { say = last ? 1 : 15; std::printf("      %s %5.1f s  at %6.1f  %4.1f m/s  front %+.0f  back %+.0f  waited %d  cue %d\n", way.name, t, me.s.pos.x, length(me.s.vel), front, back, v.waited, v.cue); }
    }
    return told;
}

// Leaves the mission in the middle of its last scene and rides the same hill: nothing of the scene may come along.
static void after(int at) {
    for (const bool up : {true, false}) {  // while the snow is up, and once it's all over
        Missions m;
        m.choose(at);
        m.stand(Scene::After);
        const Course c(m.mission().course);
        Riders riders(c);
        BoardSim me;
        Snow snow;
        const auto step = [&](const Input& in) {
            m.prepare(me.tune, me.s);
            const Ground g = c.beneath(me.s.pos);
            me.step(in, g, c, DT);
            riders.step(me.s, me.tune, g, snow, DT);
            m.update(me.s, riders, c, DT);
        };
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, !m.crowd());
        m.begin(riders, c, me.s);
        double t = 0;
        for (; t < 15 && !(up ? c.swell.high > 0.5 : m.view().cue == 2); t += DT) step(m.play(me.s, c, DT));
        CHECK(t < 15, "the last scene gets to where the %s", up ? "snow is up" : "two sit in it");
        m.leave();
        const Ground top = c.sample(6, c.trackCentre(6));
        me.reset(top.point, onPlane({1, 0, 0}, top.normal), 2);
        riders.reset(me.s, true);
        Pilot pilot(c, skills::intermediate, 5);
        Vec3 look;
        bool fell = false;
        for (double ridden = 0; ridden < 10; ridden += DT) { step(m.plays() ? m.play(me.s, c, DT) : pilot(me.s, DT)); fell = fell || me.s.fall != Fall::None; }
        CHECK(!fell && me.s.pos.x > 40, "the ride after it goes like any other (%.0f m in 10 s)", me.s.pos.x);
        CHECK(c.swell.high == 0 && !m.plays() && !m.glances(look), "and the snow lies flat");
    }
}

int main(int argc, char**) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].outing && !missions()[size_t(i)].finds && !missions()[size_t(i)].omens.any()) at = i;
    CHECK(at >= 0, "there is a run that is taken together");
    if (at < 0) return 1;
    const std::vector<Pace> ways = {{"steady", 9, 0, 0, 5}, {"fast", 14, 0, 0, 6}, {"slow", 6, 0, 0, 7}, {"stops for 40 s", 9, 1420, 40, 8},
        {"beginner", 8, 0, 0, 9, Helper::Beginner}, {"medium", 8, 0, 0, 10, Helper::Medium}, {"expert", 8, 0, 0, 11, Helper::Expert},
        {"beginner goofy", 10, 0, 0, 12, Helper::Beginner, true}, {"medium goofy", 10, 0, 0, 13, Helper::Medium, true}, {"expert goofy", 10, 0, 0, 14, Helper::Expert, true}};
    std::vector<Told> all(ways.size());
    std::vector<std::thread> riding;
    for (size_t i = 0; i < ways.size(); ++i) riding.emplace_back([&, i] { all[i] = ride(ways[i], at, argc > 1); });
    for (auto& one : riding) one.join();
    for (size_t i = 0; i < ways.size(); ++i) {
        const Told& t = all[i];
        const char* n = ways[i].name;
        std::printf("--- %s: %.0f s, group %.0f m ahead and %.0f m behind at most, waited %d times, %d falls\n", n, t.time, t.ahead, t.behind, t.waited, t.falls);
        std::string where;
        for (const auto& [key, x] : t.began) where += " " + key + " " + std::to_string(int(x));
        std::printf("      taught:%s; learned:", where.c_str());
        for (const std::string& d : t.done) std::printf(" %s", d.c_str());
        std::printf("; %.0f s slowed, %.1f s at most, %d falls in it\n", t.slow, t.longest, t.taughtFalls);
        CHECK(t.longest < 11, "%s: nobody is slowed for long (%.1f s)", n, t.longest);
        if (ways[i].level >= 0) {
            CHECK(t.done.count("hopped") && !t.taughtFalls, "%s: learns to hop, and falls over nothing that is taught", n);
            const bool leans = ways[i].level >= Helper::Medium;
            CHECK(leans == (t.done.count("flicked") > 0) && leans == (t.done.count("floated") > 0), "%s: %s", n, leans ? "and the quick turn, and to sit back in deep snow" : "and is asked for no more than a beginner has");
        }
        CHECK(t.ended && !t.failed, "%s: comes to the last scene, and nothing can be lost", n);
        CHECK(t.alone < 0.12 * t.time, "%s: hardly ever alone (%.0f s with nobody within 60 m)", n, t.alone);
        CHECK(t.ahead < 200, "%s: nobody gets away (%.0f m)", n, t.ahead);
        CHECK(!t.early && t.rose && t.iFell && t.mateFell, "%s: the snow rises and both go down, not before", n);
        CHECK(t.still, "%s: then the snow lies as it did", n);
        CHECK(t.glanced && t.apart < 8, "%s: the two look at each other, %.1f m apart", n, t.apart);
        CHECK(t.stood == 5, "%s: the other five are on their feet (%d)", n, t.stood);
    }
    CHECK(all[3].waited > 0, "they wait for somebody who stops (%d)", all[3].waited);
    after(at);
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
