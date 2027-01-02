// What became of every jump out of a halfpipe in saved rides.
//   g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tools/pipe_log.cpp -o pipe_log && ./pipe_log Saved/Rides/*.ride
#include "Courses.h"
#include "RideLog.h"
#include <cstdio>
#include <vector>
using namespace board;
int main(int argc, char** argv) {
    for (int n = 1; n < argc; ++n) {
        std::vector<uint8_t> data;
        if (std::FILE* f = std::fopen(argv[n], "rb")) {
            uint8_t some[65536];
            for (size_t got; (got = std::fread(some, 1, sizeof some, f)) > 0;) data.insert(data.end(), some, some + got);
            std::fclose(f);
        }
        RideLog log;
        if (!log.load(data.data(), data.size())) { std::printf("%s: not a ride\n", argv[n]); continue; }
        const int id = int(log.start.course);
        if (CourseId(id) == CourseId::Mountain) continue;
        const Course c(CourseId(id), log.start.steepness);
        if (c.pipes().empty()) continue;
        std::printf("%s: course %d, %.0f s\n", argv[n], id, log.seconds());
        double pressed = -1, released = -1, held = 0;
        const double dt = 1.0 / RideLog::perSecond;
        for (size_t i = 1; i < log.size(); ++i) {
            const double t = i * dt;
            const auto was = log.at(t - dt), now = log.at(t);
            if (now.in.jump && !was.in.jump) pressed = t;
            if (!now.in.jump && was.in.jump) released = t, held = t - pressed;
            if (was.s.airborne || !now.s.airborne) continue;
            for (const Pipe& p : c.pipes()) {
                const double off = was.s.pos.y - p.y, side = off < 0 ? -1 : 1, lip = p.floor + p.radius * std::sin(p.steep);
                if (was.s.pos.x < p.x0 || was.s.pos.x > p.x1 || std::fabs(off) < p.floor || std::fabs(off) > lip + 1) continue;
                size_t j = i;
                while (j + 1 < log.size() && log.at(j * dt).s.airborne) ++j;
                const auto down = log.at(j * dt);
                if (j - i < 24) continue;  // only a skip
                double high = -99;
                for (size_t k = i; k < j; ++k) high = std::max(high, log.at(k * dt).s.pos.z - log.at(k * dt).ground);
                const double at = (down.s.pos.y - p.y) * side;
                std::printf("  %6.1f s x %5.0f side %+2.0f out %.2f of %.2f, wall %2.0f deg | before: along %5.1f up %5.1f out %5.1f | after: up %5.1f out %5.1f | %s, held %.2f s, let go %+.2f s from takeoff | air %.2f s, %.1f m up, down at %.2f %s, fall %d\n",
                            t, was.s.pos.x, side, off * side, lip, std::acos(std::max(-1.0, std::min(1.0, was.s.up.z))) * 57.3, was.s.vel.x, was.s.vel.z, was.s.vel.y * side, now.s.vel.z, now.s.vel.y * side,
                            now.s.hopped ? "hop" : "no hop", released >= 0 && t - released < 1 ? held : 0, released >= 0 && t - released < 1 ? released - t : 9.99, (j - i) * dt, high, at, at > lip + 0.3 ? "ON TOP" : at < p.floor ? "on the floor" : "on the wall", int(down.s.fall));
                break;
            }
        }
    }
}
