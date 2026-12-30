// Rides the run with the avalanche behind, scenes and all: riders of every skill get away on the controls they would have,
// somebody who does nothing is caught, the snow comes at one pace whoever falls and however often they have tried, nobody of the group is lost but one, and at the bottom the light comes on.
// Run from the repository root.
//   test_slide          all of it
//   test_slide talk     and how far behind it is, every 5 s
#include "../core/Missions.h"
#include <atomic>
#include <cstdio>
#include <map>
#include <string>
#include <memory>
#include <thread>
#include <vector>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Try { const char* name; Skill skill; Helper::Level level; double speed; double fallAt; bool scene, idle; };
struct Told {
    bool caught = false, down = false, passed = false, rolled = false, threw = false, landed = false, loose = false, stood = true, dark = true, along = true, gone = true, lit = false, still = false;
    double time = 0, least = 1e9, most = 0, near = 0, alone = 0, behind = 0, glow = 0, top = 0, left = 0, creeps = 0, at = 0, off = 0, gapThen = 0;
    bool fell = false;
    int stars = 0, falls = 0, together = 0;
    Setback why = Setback::None;
};

static Told ride(const Try& way, int at, unsigned seed, bool talk) {
    Told told;
    Missions m;
    m.choose(at);
    m.school.level = way.level;
    const Course c(m.mission().course);
    Riders riders(c);
    BoardSim me;
    Snow snow;
    std::unique_ptr<Pilot> pilot;
    const auto put = [&] {
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, !m.crowd());
        snow.reset(me.s.pos);
        m.begin(riders, c, me.s);
        PilotOptions o;
        o.speed = way.speed;
        o.handsOff = way.idle;
        pilot = std::make_unique<Pilot>(c, way.skill, seed, o);
    };
    put();
    const double from = me.s.pos.x;
    bool last = false, tripped = false;
    Vec3 stop;
    double lying = 0, after = 0, say = 0, ends = 0;
    for (double t = 0; t < 420 && after < 11 && ends < 4; t += DT) {
        if (m.moves()) { put(); last = true; told.time = m.view().time; m.act = "on"; }
        if (!last) m.act = !way.scene || t > 16 ? "" : t < 2 ? "on" : t < 4 ? "hold" : t < 7 ? "throw" : t < 14 ? "break" : "run";
        else if (m.view().cue >= 3) { after += DT; if (after > 2) m.act = after > 8 ? "show" : after > 6 ? "take" : "glow"; }
        m.prepare(me.tune, me.s);
        const double own = DT * m.slow();
        const Input in = m.plays() ? m.play(me.s, c, DT) : m.slow() < 0.1 ? Input{} : (*pilot)(me.s, DT);
        if (!last && way.fallAt > 0 && !tripped && me.s.pos.x > way.fallAt) { tripped = true; me.s.fall = Fall::OverNose; }
        Ground g = c.beneath(me.s.pos);
        me.step(in, g, c, own);
        riders.step(me.s, me.tune, g, snow, DT);
        if (me.s.fall != Fall::None) lying += DT; else lying = 0;
        if (!m.view().failed && lying > 3.2 && length(me.s.vel) < 0.5) {  // about as long as it takes to get up
            g = c.sample(me.s.pos.x, me.s.pos.y);
            me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
            ++told.falls;
        }
        m.update(me.s, riders, c, DT);
        const MissionView& v = m.view();
        const bool top = m.slow() < 0.1;
        if (top) {
            told.top = t;
            told.threw = told.threw || c.gem.shown;
            told.landed = told.landed || v.cue >= 1;
            told.loose = told.loose || (c.slide.on && c.slide.front > 60);
            told.stood = told.stood && me.s.pos.x - from < 0.5 && c.slide.front < from - 40;
            told.dark = told.dark && c.gem.glow == 0;
        } else if (!last && !v.failed) {
            const double gap = me.s.pos.x - c.slide.front;
            told.least = std::min(told.least, gap); told.most = std::max(told.most, gap);
            if (gap < 45) told.near += DT;
            double nearest = 1e9, back = 0;
            for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) { const double d = p->sim.s.pos.x - me.s.pos.x; nearest = std::min(nearest, std::fabs(d)); back = std::max(back, -d); }
            if (nearest > 40) told.alone += DT;
            told.behind = std::max(told.behind, back);
            const Mission::Avalanche& a = m.mission().avalanche;
            const double since = me.s.pos.x - m.mission().from.at - a.loses;
            if (a.lost >= 0 && since < -60 && !m.view().failed) told.along = told.along && riders.person(m.idOf(a.lost));
            if (a.lost >= 0 && since > 0 && c.length - me.s.pos.x < 120) told.gone = told.gone && !riders.person(m.idOf(a.lost));
            told.dark = told.dark && c.gem.glow == 0 && !c.gem.shown;
            told.left = v.time;
        }
        if (talk && !last && say <= DT && !v.failed && me.s.pos.x > 1400) if (const auto* p = riders.person(m.idOf(m.mission().avalanche.lost))) std::printf("      the lost one: %.0f m ahead, %.1f m/s, %s\n", p->sim.s.pos.x - me.s.pos.x, length(p->sim.s.vel), p->sim.s.fall == Fall::None ? "up" : "down"); else std::printf("      the lost one is gone\n");
        if (v.failed) { if (!told.caught) { told.at = me.s.pos.x; told.off = me.s.pos.y - c.trackCentre(me.s.pos.x); told.gapThen = me.s.pos.x - c.slide.front; told.fell = me.s.fall != Fall::None; } told.caught = true; told.why = v.setback; ends += DT; told.rolled = told.rolled || c.slide.front > me.s.pos.x + 4; }
        if (last) {
            told.down = true; told.passed = v.passed; told.stars = v.stars; told.glow = c.gem.glow; told.lit = told.lit || v.cue >= 4;
            told.still = length(me.s.vel) < 0.3 && me.s.fall == Fall::None && c.slide.speed < 1 && c.slide.front < me.s.pos.x - 15;
            if (after < 0.5) stop = me.s.pos; else if (after < 2) told.creeps = std::max(told.creeps, length(me.s.pos - stop));
            told.together = 0;
            for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) told.together += p->sim.s.fall == Fall::None && length(p->sim.s.vel) < 0.3 && std::fabs(p->sim.s.pos.x - me.s.pos.x) < 20;
        }
        if (talk && (say -= DT) <= 0) { say = 2; std::printf("      %-10s %5.1f s  at %6.1f  %4.1f m/s  gap %5.1f  arms %4.1f  cue %d  %s | %s\n", way.name, t, me.s.pos.x, length(me.s.vel), me.s.pos.x - c.slide.front, c.slide.arms, v.cue, v.status.c_str(), v.warning.c_str()); }
    }
    return told;
}

// One player who falls over and over, and starts again as often as it takes: how fast the snow is, 4 to 9 s into each try.
struct Pace { double least, most, before; };
static std::vector<Pace> overAndOver(int at, int tries) {
    std::vector<Pace> all;
    Missions m;
    m.choose(at);
    m.school.level = Helper::Expert;
    const Course c(m.mission().course);
    Riders riders(c);
    BoardSim me;
    Snow snow;
    for (int k = 0; k < tries; ++k) {
        const LessonStart from = m.start();
        Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, true);
        m.begin(riders, c, me.s);
        Pilot pilot(c, skills::expert, 7u, {});
        Pace p{1e9, 0, 0};
        double lying = 0;
        for (double t = 0; t < 120 && !m.view().failed; t += DT) {
            m.act = "";
            m.prepare(me.tune, me.s);
            if (me.s.fall == Fall::None && t > 3 && std::fmod(t, 6.0) < DT) me.s.fall = Fall::OverNose;
            g = c.beneath(me.s.pos);
            me.step(pilot(me.s, DT), g, c, DT * m.slow());
            riders.step(me.s, me.tune, g, snow, DT);
            lying = me.s.fall != Fall::None ? lying + DT : 0;
            if (lying > 1.5) { g = c.sample(me.s.pos.x, me.s.pos.y); me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2); }
            m.update(me.s, riders, c, DT);
            if (t > 4 && t < 9 && !m.view().failed) p.least = std::min(p.least, c.slide.speed), p.most = std::max(p.most, c.slide.speed);
            p.before = t;
        }
        all.push_back(p);
    }
    return all;
}

int main(int argc, char** argv) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].avalanche.head > 0) at = i;
    CHECK(at >= 0, "there is a run with an avalanche");
    if (at < 0) return 1;
    const Skill bad = skills::beginner, mid = skills::intermediate, good = skills::expert;
    const std::vector<Try> ways = {
        {"beginner", bad, Helper::Beginner, 0, 0, true, false}, {"middling", mid, Helper::Medium, 0, 0, true, false}, {"good", good, Helper::Expert, 0, 0, true, false}, {"flat out", good, Helper::Expert, 15, 0, false, false},
        {"good, falls", good, Helper::Expert, 0, 700, false, false}, {"idle", good, Helper::Beginner, 0, 0, false, true}, {"dawdles", good, Helper::Expert, 4, 0, false, false}};
    const std::vector<Pace> paces = overAndOver(at, 12);
    CHECK(std::all_of(paces.begin(), paces.end(), [&](const Pace& p) { return p.most - p.least < 0.2 && std::fabs(p.most - paces[0].most) < 0.05 && p.before > 5; }), "the snow comes at one pace, whoever is down, and the twelfth try is like the first (%.1f m/s, then %.1f)", paces.front().most, paces.back().most);
    {
        const Course c(missions()[size_t(at)].course);
        const double x = missions()[size_t(at)].from.at;
        CHECK((c.height(x, c.trackCentre(x)) - c.height(x + 40, c.trackCentre(x + 40))) / 40 > 0.36, "it drops away right where they start");
    }
    // It is late in the campaign and hard: whoever rides well gets away about every other time, whoever doesn't has to try again and again.
    const int tries = argc > 2 ? std::atoi(argv[2]) : 16;
    std::vector<std::vector<Told>> all(ways.size(), std::vector<Told>(size_t(tries)));
    std::vector<std::thread> riding;
    std::atomic<int> turn{0};
    for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); ++k) riding.emplace_back([&] {
        for (int i; (i = turn++) < int(ways.size()) * tries;) { const size_t w = size_t(i) % ways.size(); const int n = i / int(ways.size()); all[w][size_t(n)] = ride(ways[w], at, 5 + unsigned(w) + 11 * unsigned(n), argc > 1 && n == 0); }
    });
    for (auto& one : riding) one.join();
    std::map<std::string, double> share;
    for (size_t i = 0; i < ways.size(); ++i) {
        const char* n = ways[i].name;
        int away = 0, gaps = 0, caught = 0, falls = 0;
        std::string where;
        for (const Told& t : all[i]) {
            away += t.passed; falls += t.falls;
            gaps += t.caught && t.why == Setback::Gap; caught += t.caught && t.why == Setback::Caught;
            if (t.caught) where += " " + std::to_string(int(t.at)) + (argc > 1 ? "(" + std::to_string(int(t.off)) + "," + std::to_string(int(t.gapThen)) + (t.fell ? ",down)" : ")") : "");
        }
        share[n] = double(away) / tries;
        std::printf("--- %s: %d of %d get away, %d end in a gap, %d are caught, %.1f falls each. Ended at%s\n", n, away, tries, gaps, caught, double(falls) / tries, where.c_str());
        if (argc > 1) for (const Told& t : all[i]) if (t.passed) std::printf("      alone %.0f of %.0f s, %.0f m behind, %d falls, avalanche at most %.0f m off, near for %.0f s\n", t.alone, t.left, t.behind, t.falls, t.most, t.near);
        const auto each = [&](auto good_) { return std::all_of(all[i].begin(), all[i].end(), good_); };
        const auto those = [&](auto good_) { return each([&](const Told& t) { return !t.passed || good_(t); }); };
        CHECK(each([](const Told& t) { return t.dark; }), "%s: no light before the end", n);
        CHECK(each([](const Told& t) { return t.passed != t.caught; }), "%s: every ride ends one way or the other", n);
        if (ways[i].scene) CHECK(each([](const Told& t) { return t.threw && t.landed && t.loose && t.stood; }), "%s: it is thrown, the snow comes loose, and the player stands and waits", n);
        if (ways[i].idle || ways[i].speed == 4) {
            CHECK(away * 8 <= tries, "%s: hardly ever gets away", n);
            CHECK(each([](const Told& t) { return t.passed || t.why == Setback::Gap || t.rolled; }), "%s: and it goes on over them", n);
            continue;
        }
        CHECK(each([](const Told& t) { return t.along; }) && those([](const Told& t) { return t.gone; }), "%s: one of them is lost near the end, and not before", n);
        CHECK(those([](const Told& t) { return t.stars >= 1; }), "%s: and is told so", n);
        CHECK(those([](const Told& t) { return t.alone < 0.35 * t.left && t.behind < 80; }), "%s: the group is about", n);
        CHECK(those([&](const Told& t) { return t.still && t.together == int(missions()[size_t(at)].cast.size()) && t.creeps < 0.02; }), "%s: at the bottom everybody is together and it lies still", n);
        CHECK(those([](const Told& t) { return t.lit && t.glow > 0.8; }), "%s: then the light comes on", n);
    }
    CHECK(share["good"] >= 0.35 && share["flat out"] >= 0.2, "whoever rides well gets away often enough");
    CHECK(share["middling"] >= 0.1 && share["middling"] <= 0.85, "somebody middling has to work for it");
    CHECK(share["beginner"] > 0, "on Beginner it can be done");
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
