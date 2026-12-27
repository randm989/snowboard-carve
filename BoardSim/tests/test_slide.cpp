// Rides the run with the avalanche behind, scenes and all: riders of every skill get away on the controls they would have,
// somebody who does nothing is caught, one fall is not the end, nobody of the group is lost, and at the bottom the light comes on.
// Run from the repository root.
//   test_slide          all of it
//   test_slide talk     and how far behind it is, every 5 s
#include "../core/Missions.h"
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Try { const char* name; Skill skill; Helper::Level level; double speed; double fallAt; bool scene, idle; };
struct Told {
    bool caught = false, down = false, passed = false, rolled = false, threw = false, landed = false, loose = false, stood = true, dark = true, lit = false, still = false;
    double time = 0, least = 1e9, most = 0, near = 0, alone = 0, behind = 0, glow = 0, top = 0, left = 0, creeps = 0;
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
            told.dark = told.dark && c.gem.glow == 0 && !c.gem.shown;
            told.left = v.time;
        }
        if (v.failed) { told.caught = true; told.why = v.setback; ends += DT; told.rolled = told.rolled || c.slide.front > me.s.pos.x + 4; }
        if (last) {
            told.down = true; told.passed = v.passed; told.stars = v.stars; told.glow = c.gem.glow; told.lit = told.lit || v.cue >= 4;
            told.still = length(me.s.vel) < 0.3 && me.s.fall == Fall::None && c.slide.speed < 1 && c.slide.front < me.s.pos.x - 25;
            if (after < 0.5) stop = me.s.pos; else told.creeps = std::max(told.creeps, length(me.s.pos - stop));
            told.together = 0;
            for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) told.together += p->sim.s.fall == Fall::None && length(p->sim.s.vel) < 0.3 && std::fabs(p->sim.s.pos.x - me.s.pos.x) < 20;
        }
        if (talk && (say -= DT) <= 0) { say = 5; std::printf("      %-10s %5.1f s  at %6.1f  %4.1f m/s  gap %5.1f  arms %4.1f  cue %d  %s | %s\n", way.name, t, me.s.pos.x, length(me.s.vel), me.s.pos.x - c.slide.front, c.slide.arms, v.cue, v.status.c_str(), v.warning.c_str()); }
    }
    return told;
}

int main(int argc, char**) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].avalanche.head > 0) at = i;
    CHECK(at >= 0, "there is a run with an avalanche");
    if (at < 0) return 1;
    const Skill bad = skills::beginner, mid = skills::intermediate, good = skills::expert;
    const std::vector<Try> ways = {
        {"beginner", bad, Helper::Beginner, 0, 0, true, false}, {"middling", mid, Helper::Medium, 0, 0, true, false}, {"good", good, Helper::Expert, 0, 0, true, false}, {"flat out", good, Helper::Expert, 15, 0, false, false},
        {"falls once", mid, Helper::Medium, 0, 700, false, false}, {"good, falls", good, Helper::Expert, 0, 1000, false, false}, {"idle", good, Helper::Beginner, 0, 0, false, true}, {"dawdles", good, Helper::Expert, 5, 0, false, false}};
    std::vector<Told> all(ways.size());
    std::vector<std::thread> riding;
    for (size_t i = 0; i < ways.size(); ++i) riding.emplace_back([&, i] { all[i] = ride(ways[i], at, 5 + unsigned(i), argc > 1); });
    for (auto& one : riding) one.join();
    for (size_t i = 0; i < ways.size(); ++i) {
        const Told& t = all[i];
        const char* n = ways[i].name;
        std::printf("--- %s: %.0f s, %d falls, avalanche %.0f to %.0f m behind, within 45 m for %.0f s\n", n, t.left, t.falls, t.least, t.most, t.near);
        CHECK(t.dark, "%s: no light before the end", n);
        if (ways[i].scene) CHECK(t.threw && t.landed && t.loose && t.stood, "%s: it is thrown, the snow comes loose, and the player stands and waits (%.0f s)", n, t.top);
        if (ways[i].idle || ways[i].speed == 5) {
            CHECK(t.caught && t.why == Setback::Caught && !t.down, "%s: is caught", n);
            CHECK(t.rolled, "%s: and it goes on over them", n);
            continue;
        }
        CHECK(!t.caught && t.down && t.passed && t.stars >= 1, "%s: gets away, %d stars", n, t.stars);
        CHECK(t.most < 95 && t.near > 0.4 * t.left, "%s: but it is never far off", n);
        CHECK(t.alone < 0.12 * t.left && t.behind < 60, "%s: the group is about (alone for %.0f s, %.0f m behind at most)", n, t.alone, t.behind);
        CHECK(t.still && t.together == int(missions()[size_t(at)].cast.size()), "%s: at the bottom everybody stands together (%d) and it lies still", n, t.together);
        CHECK(t.creeps < 0.02, "%s: and the player stays right there (%.1f cm)", n, t.creeps * 100);
        CHECK(t.lit && t.glow > 0.8, "%s: then the light comes on", n);
    }
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
