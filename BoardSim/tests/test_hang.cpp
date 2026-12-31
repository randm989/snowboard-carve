// Hang Time (Levels/hang-time.json): whether people who can ride get down every way past its holes, whether each can be seen in time, and
// whether the ways differ.
#include "LevelFile.h"
#include "Pilot.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
using namespace board;

static int failed = 0;
static void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "pass " : "FAIL ", what.c_str()); failed += !ok; }

enum Route { Over, Easy, Edge, Mixed };  // every hole; round all of them; the ledges and the shelf; the first holes and the shelf
static const char* names[] = {"over every hole", "around all of them", "along the ledges and the shelf", "over the first holes, then the shelf"};

static Curve laneOf(const Layout& l, Route route) {
    std::vector<Curve::Key> k{{0, 0}, {60, 0}};
    const auto at = [&](double x, double off) { k.push_back({x, l.line(x) + off}); };
    const auto along = [&](const Way& w) { for (double x = w.x0 + 10; x <= w.x1 - 20; x += 15) k.push_back({x, w.line(x)}); };
    at(150, 0); at(225, 0);
    std::vector<const Charge*> holes;
    for (const Charge& c : l.charges) if (c.pit > 0) holes.push_back(&c);
    if (route == Over || route == Mixed) for (int i = 0; i < 4; ++i) for (double by : {-14.0, 12.0}) at(holes[size_t(i)]->x + by, holes[size_t(i)]->y - l.line(holes[size_t(i)]->x));
    else {
        const double out = route == Easy ? -6.5 : 11;
        at(318, out); at(342, out); at(432, 5); at(500, -4); at(568, 5.3);
    }
    at(605, 0);
    if (route == Over) { at(690, 0); at(720, 0); at(1000, 0); }
    else along(l.ways[route == Easy ? 0 : 1]);
    const Charge& last = *holes.back();
    if (route == Over || route == Mixed) for (double by : {-80.0, -20.0, 20.0}) at(last.x + by, last.y - l.line(last.x));
    else { at(last.x - 47, -10); at(last.x, -10.5); at(last.x + 28, -9); }
    at(1280, 0); at(1324, 0);
    return Curve::through(k);
}

int main() {
    std::ifstream file("Levels/hang-time.json");
    std::stringstream text;
    text << file.rdbuf();
    const CourseId id = LevelFile::give("hang time", text.str());
    check(ownLevel(id) && ownLevel(id)->good(), "it is read" + (ownLevel(id) && !ownLevel(id)->good() ? ": " + ownLevel(id)->wrong[0] : std::string()));
    if (failed) return 1;
    const Layout l = ownLevel(id)->layout;
    constexpr int seeds = 48;  // 16 swing by a quarter
    double most[4] = {};
    for (int route = 0; route < 4; ++route) for (const Skill* skill : {&skills::intermediate, &skills::expert}) {
        const Curve lane = laneOf(l, Route(route));
        int down = 0;
        double air = 0;
        std::string fell;
        std::mutex one;
        std::vector<std::thread> riders;
        for (int seed = 1; seed <= seeds; ++seed) riders.emplace_back([&, seed] {
            Course c(id, l, 1);
            for (size_t i = 0; i < c.charges().size(); ++i) c.blow(i);
            const Way* way = route == Over ? nullptr : &l.ways[route == Easy ? 0 : 1];
            const auto on = [&](double x) { return way && x > way->x0 + 45 && x < way->x1 - 15; };
            PilotOptions o;
            o.lane = [&](double x) { return lane(x); };
            o.middle = [&](double x) { return on(x) ? way->line(x) : l.line(x); };
            o.wide = [&](double x) { return on(x) ? way->half(x) : l.half(x); };
            Pilot pilot(c, *skill, unsigned(seed), o);
            BoardSim sim;
            Ground g = c.start();
            sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5);
            double flown = 0;
            for (int i = 0; i < 120 * 200 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; ++i) {
                g = c.beneath(sim.s.pos);
                sim.step(pilot(sim.s, 1 / 120.0), g, c, 1 / 120.0);
                flown += sim.s.airborne / 120.0;
            }
            const std::lock_guard<std::mutex> lock(one);
            air += flown / seeds;
            if (sim.s.pos.x >= c.length && sim.s.fall == Fall::None) ++down; else fell += " " + std::to_string(int(sim.s.pos.x));
        });
        for (std::thread& t : riders) t.join();
        most[route] = std::max(most[route], air);
        check(down >= seeds * 0.45, std::string(names[route]) + ", " + skill->name + ": " + std::to_string(down) + " of " + std::to_string(seeds) + " get down" + (fell.empty() ? "" : ", the rest fall at" + fell));
    }
    std::printf("      in the air %.1f, %.1f, %.1f, %.1f s\n", most[0], most[1], most[2], most[3]);
    check(most[Over] > 3 * most[Easy], "whoever takes the holes flies far more than whoever goes around");
    bool marked = true;
    for (const Charge& c : l.charges) if (c.pit > 0 && c.radius * c.across < 13) for (double side : {-1.0, 1.0}) marked &= std::any_of(l.dyes.begin(), l.dyes.end(), [&](const Dye& d) { return std::any_of(d.through.begin(), d.through.end(), [&](const Vec3& p) { return std::fabs(p.x - c.x) < 8 && (p.y - c.y) * side > c.radius * c.across; }); });
    check(marked, "a line is painted on both sides of each hole that has a way past, before it is there");
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
