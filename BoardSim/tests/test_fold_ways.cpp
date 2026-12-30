// The Fold's choices (core/levels/Folding.h): whether average riders get down over its gaps, and past them by every way beside them.
#include "Pilot.h"
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
using namespace board;

int main() {
    const Course hill(CourseId::Folding);
    const std::vector<Way>& ways = hill.ways();
    const auto named = [&](const char* key) -> const Way* { for (const Way& w : ways) if (std::string(w.key) == key) return &w; return nullptr; };
    struct Route { const char* name; std::vector<const Way*> by; };
    const Route routes[] = {{"over every gap", {}}, {"the weave, and around the rest", {named("weave"), named("past-the-hole"), named("the-wall")}}, {"the long side, and around the rest", {named("long-side"), named("past-the-hole"), named("the-wall")}}};
    int failed = 0;
    for (const Route& r : routes) {
        bool there = true;
        for (const Way* w : r.by) there &= w != nullptr;
        if (!there) { std::printf("FAIL  %s: a way is missing\n", r.name); ++failed; continue; }
        const auto on = [&](double x) -> const Way* { for (const Way* w : r.by) if (x > w->x0 + 25 && x < w->x1 - 15) return w; return nullptr; };
        std::vector<Curve::Key> keys{{0, 0}};
        for (double x = 20; x < hill.length; x += 15) { const Way* w = on(x); keys.push_back({x, w ? w->line(x) : hill.trackCentre(x)}); }
        const Curve lane = Curve::through(keys);
        constexpr int riders = 24;
        std::atomic<int> down{0};
        std::vector<std::thread> threads;
        for (int part = 0; part < 4; ++part) threads.emplace_back([&, part] {
            for (int seed = 1 + part; seed <= riders; seed += 4) {
                const Course c(CourseId::Folding);
                PilotOptions o;
                o.lane = [&](double x) { return lane(x); };
                o.middle = [&](double x) { const Way* w = on(x); return w ? w->line(x) : hill.trackCentre(x); };
                o.wide = [&](double x) { const Way* w = on(x); return w ? w->half(x) : hill.trackHalf(x); };
                Pilot pilot(c, skills::intermediate, unsigned(seed), o);
                BoardSim sim;
                Ground g = c.start();
                sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5);
                for (int i = 0; i < 120 * 400 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; ++i) { g = c.beneath(sim.s.pos); sim.step(pilot(sim.s, 1 / 120.0), g, c, 1 / 120.0); }
                if (sim.s.fall == Fall::None && sim.s.pos.x >= c.length) ++down;
            }
        });
        for (std::thread& t : threads) t.join();
        const bool ok = down >= riders * 6 / 10;
        failed += !ok;
        std::printf("%s  %s: %d of %d get down\n", ok ? "pass" : "FAIL", r.name, int(down), riders);
    }
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
