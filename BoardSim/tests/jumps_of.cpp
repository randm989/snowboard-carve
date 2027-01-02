// Every jump of a run, ridden straight and without a hop at four speeds: how far its lip points above the horizon, seconds in the air, how far it went, and how
// hard it comes down, as the height of a drop onto level snow that would hurt as much ("equivalent fall height"). Real parks aim for a take-off of 10 to 30
// degrees above the horizon, a landing of up to 30 degrees and three times as wide as the lip, and at most 1.5 m (US Terrain Park Council).
// Build and call it like route.cpp. Not a test.
#include "LevelFile.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace board;

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        CourseId id = CourseId::BunnyHill;
        const std::string file = argv[i];
        if (file.size() > 5 && file.substr(file.size() - 5) == ".json") { std::ifstream in(file); std::stringstream text; text << in.rdbuf(); id = LevelFile::give(file, text.str()); }
        else for (const Level& l : levels) if (file == l.key) id = l.id;
        const Course c(id);
        const OwnLevel* own = fileLevel(id);
        std::printf("%s\n   at   lip deg  landing deg   (km/h: s in the air, m, drop m)\n", levelOf(id).name);
        const auto go = [&](double x, double y, double yaw, double run) {
            const double cs = std::cos(yaw), sn = std::sin(yaw);
            const auto high = [&](double past) { return c.bare(x + past * cs, y + past * sn); };
            double steepest = 0;
            for (double d = 2; d < 30; d += 1) steepest = std::max(steepest, high(d) - high(d + 1));
            std::printf("%5.0f  %6.0f  %6.0f      ", own ? own->told(x) : x, std::atan((high(-0.2) - high(-1.2))) * 57.3, std::atan(steepest) * 57.3);
            for (double v : {9.0, 12.0, 15.0, 18.0}) {
                BoardSim b;
                const double back = run + 1;
                const Ground at = c.sample(x - back * cs, y - back * sn);
                b.reset(at.point, onPlane({cs, sn, 0}, at.normal), v);
                double up = 0, longest = 0, far = 0, drop = 0;
                Vec3 off{}, last{};
                for (double t = 0; t < 6 && b.s.fall == Fall::None; t += 1 / 120.0) {
                    const bool was = b.s.airborne;
                    last = b.s.vel;
                    b.step({}, c.beneath(b.s.pos), c, 1 / 120.0);
                    if (b.s.airborne && !was) { off = b.s.pos; up = 0; }
                    up = b.s.airborne ? up + 1 / 120.0 : 0;
                    if (up > longest) { longest = up; far = std::hypot(b.s.pos.x - off.x, b.s.pos.y - off.y); }
                    if (was && !b.s.airborne && longest > 0.2 && drop == 0) { const double in = std::max(0.0, -dot(last, c.sample(b.s.pos.x, b.s.pos.y).normal)); drop = in * in / (2 * 9.81); }
                }
                std::printf("  %2.0f: %.2f %4.1f %.1f%s", v * 3.6, longest, far, drop, b.s.fall == Fall::Crumpled ? "!" : "");
            }
            std::printf("\n");
        };
        for (const FlowJump& j : c.jumps()) go(j.lip, j.y, j.yaw, j.shape.run);
        for (const Table& t : c.tables()) go(t.lip, t.y, 0, t.lip - t.x0);
    }
}
