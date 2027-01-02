// The side ways of a run: does a careful rider get through by holding on to a lane, does the best rider, and how long does that take beside the run itself?
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/easy_ways.cpp -o easy_ways && ./easy_ways Levels/no-take-backs.json hang-time
#include "LevelFile.h"
#include "Pro.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace board;

int main(int n, char** a) {
    const int seeds = getenv("SEEDS") ? atoi(getenv("SEEDS")) : 8;
    for (int i = 1; i < n; ++i) {
        const std::string key = a[i]; CourseId id = CourseId::BunnyHill;
        if (key.find(".json") != std::string::npos) { std::ifstream in(key); std::stringstream t; t << in.rdbuf(); id = LevelFile::give(key, t.str()); }
        else for (const Level& l : levels) if (key == l.key) id = l.id;
        const Course c(id); std::printf("%s\n", levelOf(id).name);
        for (const Way& w : c.ways()) {
            const auto inside = [&](double x) { return x > w.x0 && x < w.x1; };
            const auto line = [&](double x) { return inside(x) ? w.line(x) : c.trackCentre(x); };
            const auto half = [&](double x) { return inside(x) ? w.half(x) : c.trackHalf(x); };
            const double from = std::max(0.0, w.x0 - 4), to = std::min(c.length - 1, w.x1 + 20);
            pro::Options o; o.from = from; o.to = to; o.speed = 9; const pro::Ride run = pro::ride(c, o); o.line = line; o.half = half; const pro::Ride best = pro::ride(c, o);
            std::printf("  %-20s %4.0f to %4.0f m, pro %s %.1f s, on the run %s %.1f s; careful:", w.name, w.x0, w.x1, best.down ? "down" : "FALLS", best.down ? best.time : best.to, run.down ? "down" : "FALLS", run.down ? run.time : run.to);
            for (const Skill& k : {skills::beginner, skills::intermediate, skills::expert}) for (double at : {-0.5, 0.0, 0.5}) {
                int down = 0;
                for (int seed = 1; seed <= seeds; ++seed) {
                    PilotOptions po; po.lane = [&](double x) { return line(x) + at * (half(x) - 0.6); };
                    Pilot p(c, k, unsigned(seed), po); BoardSim b; Boards::fit(b.tune, 2); const Ground g = c.sample(from, line(from)); b.reset(g.point, onPlane({1, line(from + 1) - line(from), 0}, g.normal), 6);
                    for (int s = 0; s < 200 * 120 && b.s.fall == Fall::None && b.s.pos.x < to; ++s) { b.step(p(b.s, 1 / 120.0), c.beneath(b.s.pos), c, 1 / 120.0); if (c.under(b.s.pos.x, b.s.pos.y, b.s.pos.z) > 3) break; }
                    down += b.s.pos.x >= to;
                }
                std::printf(" %3d%%%s", 100 * down / seeds, at > 0 ? " |" : "");
            }
            std::puts(""); std::fflush(stdout);
        }
    }
}
