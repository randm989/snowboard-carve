// How a run goes down the mountain, seen from above, as numbers. Not a test: it prints a table, and Josh's bounds for groomed runs are being settled.
//   turns     degrees the way turns, for every 100 m of it. A small wiggle straight down the hill scores high here, so look at the next two as well
//   longer    how much longer the way is than a straight line from its start to its end
//   across    the widest it swings to the side of that line, m
//   straight  the longest part of it that stays within 3 m of a straight line, m, and where it begins
//   tightest  the smallest radius of a bend, m. Under about 15 is a corner
//   middling  seconds a middling rider needs, the middle one of twelve, falls left out
// Build: clang++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/route.cpp -o /tmp/route; run it with level keys, files such as Levels/crossroads.json, or none for all the game's own.
#include "LevelFile.h"
#include "Pilot.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <thread>
using namespace board;

int main(int argc, char** argv) {
    std::printf("%-24s %6s %6s %7s %7s %9s %6s %9s %9s\n", "run", "m", "turns", "longer", "across", "straight", "at", "tightest", "middling");
    std::vector<const Level*> asked;
    for (const Level& level : levels) for (int i = 1; i < std::max(2, argc); ++i) if ((argc < 2 || !std::strcmp(argv[i], level.key)) && level.id != CourseId::Mountain) asked.push_back(&level);
    for (int i = 1; i < argc; ++i) {
        const std::string file = argv[i];
        if (file.size() < 5 || file.substr(file.size() - 5) != ".json") continue;
        std::ifstream in(file);
        std::stringstream text;
        text << in.rdbuf();
        const CourseId id = LevelFile::give(file, text.str());
        for (const std::string& wrong : ownLevels()[size_t(int(id) - firstOwn)]->wrong) std::printf("%s: %s\n", file.c_str(), wrong.c_str());
        if (ownLevels()[size_t(int(id) - firstOwn)]->wrong.empty()) asked.push_back(&ownLevels()[size_t(int(id) - firstOwn)]->level);
    }
    for (const Level* one : asked) {
        const Level& level = *one;
        const Course c(level.id);
        struct P { double x, y; };
        std::vector<P> way;  // a point for every 4 m along it
        double gone = 0, px = 0, py = c.trackCentre(0);
        way.push_back({px, py});
        for (double x = 0.25; x <= c.length; x += 0.25) {
            const double y = c.trackCentre(x);
            gone += std::hypot(x - px, y - py);
            px = x; py = y;
            if (gone >= 4 * double(way.size())) way.push_back({x, y});
        }
        const size_t n = way.size();
        const P a = way.front(), b = way.back();
        const double direct = std::hypot(b.x - a.x, b.y - a.y);
        double turned = 0, tightest = 1e9, across = 0;
        for (size_t i = 2; i + 2 < n; ++i) {  // over 16 m, so that no single joint counts as a bend
            const double in = std::atan2(way[i].y - way[i - 2].y, way[i].x - way[i - 2].x), out = std::atan2(way[i + 2].y - way[i].y, way[i + 2].x - way[i].x), bend = std::fabs(out - in);
            turned += bend / 2;
            if (bend > 1e-6) tightest = std::min(tightest, 8 / bend);
        }
        for (const P& p : way) across = std::max(across, std::fabs((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)) / direct);
        size_t from = 0, most = 0;
        for (size_t i = 0; i < n; ++i) for (size_t j = i + most + 1; j < n; ++j) {
            const double dx = way[j].x - way[i].x, dy = way[j].y - way[i].y, l = std::hypot(dx, dy);
            bool in = true;
            for (size_t k = i + 1; k < j && in; ++k) in = std::fabs(dx * (way[k].y - way[i].y) - dy * (way[k].x - way[i].x)) / l < 3;
            if (!in) break;
            most = j - i; from = i;
        }
        std::vector<double> times;
        std::mutex mine;
        std::atomic<int> next{0};
        std::vector<std::thread> crew;
        for (int t = 0; t < 4; ++t) crew.emplace_back([&] {
            for (int seed; (seed = next++) < 12;) {
                const Ground at = c.sample(0, c.trackCentre(0));
                BoardSim s;
                s.reset(at.point, onPlane({1, 0, 0}, at.normal), 3);
                Pilot pilot(c, skills::intermediate, unsigned(seed + 1));
                double time = 0;
                for (; time < 700 && s.s.fall == Fall::None && s.s.pos.x < c.length; time += 1 / 120.0) s.step(pilot(s.s, 1 / 120.0), c.sample(s.s.pos.x, s.s.pos.y), c, 1 / 120.0);
                if (s.s.pos.x >= c.length) { std::lock_guard<std::mutex> lock(mine); times.push_back(time); }
            }
        });
        for (std::thread& t : crew) t.join();
        std::sort(times.begin(), times.end());
        std::printf("%-24s %6.0f %6.0f %6.0f%% %7.0f %9.0f %6.0f %9.0f ", level.name, gone, turned * 57.29578 / (gone / 100), 100 * (gone / direct - 1), across, 4.0 * double(most), way[from].x, tightest);
        if (times.empty()) std::printf("%9s\n", "none down"); else std::printf("%7.0f s\n", times[times.size() / 2]);
    }
}
