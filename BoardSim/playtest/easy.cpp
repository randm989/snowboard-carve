// Whether a hard run has an easy way down. On a black run or harder there shouldn't be one (Josh, 2027-01-02): making it to the bottom is the achievement.
// From the repository's root:
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/easy.cpp -o easy && ./easy knuckles Levels/cross-elbow-room.json
// Careful riders go slowly, brake, and keep to one of five places across the run, or to the outside of its bends. Told is how many of each get down, and for the best place, what share of
// those who reached each part of the run fell or stopped there. A part that costs nobody anything is where the easy way is. PART=50 sets its length, m.
#include "Boards.h"
#include "LevelFile.h"
#include "Pilot.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <thread>
using namespace board;

int main(int n, char** a) {
    const double part = getenv("PART") ? atof(getenv("PART")) : 100;
    const int seeds = getenv("SEEDS") ? atoi(getenv("SEEDS")) : 16;
    const double places[] = {-0.75, -0.4, 0, 0.4, 0.75, 0.55};
    constexpr int lanes = 6;  // the last is no place but a habit: always out on the wall of a bend, as one who reads the run rides it
    for (int i = 1; i < n; ++i) {
        const std::string key = a[i];
        CourseId id = CourseId::BunnyHill; bool found = false;
        if (key.find(".json") != std::string::npos) { std::ifstream in(key); std::stringstream t; t << in.rdbuf(); id = LevelFile::give(key, t.str()); const OwnLevel* own = ownLevel(id); found = own && own->good(); }
        else for (const Level& l : levels) if (key == l.key) id = l.id, found = true;
        if (!found) { std::printf("%s: no such run\n", key.c_str()); continue; }
        Course c(id);
        for (size_t k = 0; k < c.charges().size(); ++k) if (c.charges()[k].lid > 0) c.blow(k);
        std::vector<double> bend(size_t(c.length) + 60);  // which way it turns, -1 to 1
        for (size_t q = 0; q < bend.size(); ++q) { double k = 0; for (int d = -8; d <= 8; ++d) { const double x = double(q) + d; k += c.trackCentre(x + 3) + c.trackCentre(x - 3) - 2 * c.trackCentre(x); } bend[q] = std::tanh(k / 17 / 9 / 0.006); }
        std::printf("%s, %.0f m\n", key.c_str(), c.length);
        for (const Skill& k : {skills::beginner, skills::intermediate, skills::expert}) {
            std::vector<std::vector<double>> to(lanes, std::vector<double>(size_t(seeds)));
            std::atomic<int> next{0}; std::vector<std::thread> all;
            for (int w = 0; w < 4; ++w) all.emplace_back([&] { for (int j; (j = next++) < lanes * seeds;) {
                const double at = places[j / seeds];
                PilotOptions o; o.lane = [&, at, out = j / seeds == lanes - 1](double x) { return c.trackCentre(x) + at * (out ? -bend[size_t(std::max(0.0, std::min(double(bend.size() - 1), x)))] : 1) * std::max(0.0, c.trackHalf(x) - 0.6); };
                BoardSim b; Boards::fit(b.tune, 2); o.sidecut = b.tune.sidecut; o.steady = b.tune.steady;
                Pilot p(c, k, unsigned(j + 1), o);
                const Ground g = c.sample(0, o.lane(0));
                b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
                double still = 0;
                for (double t = 0; t < 900 && b.s.fall == Fall::None && b.s.pos.x < c.length && still < 15; t += 1 / 120.0) {
                    b.step(p(b.s, 1 / 120.0), c.beneath(b.s.pos), c, 1 / 120.0);
                    still = length(b.s.vel) < 0.5 ? still + 1 / 120.0 : 0;
                    if (c.under(b.s.pos.x, b.s.pos.y, b.s.pos.z) > 3) break;
                }
                to[size_t(j / seeds)][size_t(j % seeds)] = b.s.pos.x;
            } });
            for (auto& t : all) t.join();
            size_t best = 0; int most = -1;
            std::printf("  %-13s", k.name);
            for (size_t q = 0; q < lanes; ++q) { int down = 0; for (double x : to[q]) down += x >= c.length; std::printf(" %3.0f%%", 100.0 * down / seeds); if (down > most) most = down, best = q; }
            std::printf("   ends per %.0f m, at %+.2f:", part, places[best]);
            for (double x = 0; x < c.length; x += part) { int here = 0, got = 0; for (double e : to[best]) got += e >= x, here += e >= x && e < std::min(x + part, c.length); if (got) std::printf(" %d/%d", here, got); }
            std::printf("\n"); std::fflush(stdout);
        }
    }
}
