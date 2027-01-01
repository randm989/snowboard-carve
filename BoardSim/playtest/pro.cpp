// The best ride down a run, by the rider in Pro.h: whether it can be done at all, in what time, and how much of it is spent in the middle and at the sides.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/pro.cpp -o pro && ./pro goat-path spines
#include "Pro.h"
#include <cstdio>
#include <cstring>
using namespace board;

int main(int n, char** a) {
    for (int i = 1; i < n; ++i) for (const Level& l : levels) if (!std::strcmp(l.key, a[i])) {
        Course c(l.id);
        for (size_t k = 0; k < c.charges().size(); ++k) if (c.charges()[k].lid > 0) c.blow(k);  // the way into a cavern is open from the start
        pro::Options o; if (getenv("KEEP")) o.keep = atoi(getenv("KEEP"));
        const pro::Ride r = pro::ride(c, o);
        int turns = 0, brakes = 0, jumps = 0;
        for (size_t k = 0; k < r.way.size(); ++k) { turns += k && std::fabs(r.way[k].off - r.way[k - 1].off) > 0.1; brakes += r.way[k].brakes; jumps += r.way[k].jumps; }
        std::printf("%-20s %s, %.1f s, got to %.0f of %.0f m; changes lane %d times, brakes %.0f%% of the way, jumps %d times\n", l.name, r.down ? "down" : "falls", r.time, r.to, c.length, turns, r.way.empty() ? 0.0 : 100.0 * brakes / double(r.way.size()), jumps);
        std::fflush(stdout);
    }
}
