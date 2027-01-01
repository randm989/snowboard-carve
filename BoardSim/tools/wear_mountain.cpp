// Finds the mountain's trails and wears them in with scripted riders, then saves both.
//   g++ -std=c++17 -O2 -IBoardSim/core BoardSim/tools/wear_mountain.cpp -o wear_mountain && ./wear_mountain BoardSim/data/mountain.bin
// With "lower" after the file's name it keeps the upper mountain and makes everything below the shelf again,
// or with "lower 2" only the runs there and the lines of the second area in Areas.h.
// To change only the country beyond the ridges, give it a file with just the valley's twelve trails, as
// 03cd51f had, and "beyond": the valley's snow then stays exactly as it is.
// Whatever it makes, only the lines named in kept::lines stay open. After a change to that list, "trim" closes the ones that
// left it. "smuggler" lays only that run again. "bends" bends the straight parts of two groomed runs, see bends::all; only once, on a file that has them straight. "peak" lays Spindrift and the end of East Ridge again. "turns" lays only the tree runs again and leaves every groomed run where it is. "glades" lays the tree runs beside the groomed runs again, which takes some seconds, as they are dug and not worn in. One that comes back has to be found again.
#include "../core/TrailRider.h"
#include <chrono>
#include <cstdio>
using namespace board;

struct Run { double seconds = 0, reached = 0, fastest = 0, worst = 0, air = 0; Fall fall = Fall::None; };

static Run ride(Mountain& m, const Trail& t, double offset, double boldness, bool press, double from = 0) {
    BoardSim sim;
    TrailRider rider;
    rider.start(t, from);
    rider.offset = offset;
    rider.boldness = boldness;
    const auto &a = t.points[size_t(from)], &b = t.points[size_t(from) + 6];
    const Ground g = m.sample(a.x, a.y);
    sim.reset(g.point, onPlane({b.x - a.x, b.y - a.y, 0}, g.normal), 5);
    Run r;
    double moved = 0;
    for (; r.seconds < 600 && !rider.finished() && sim.s.fall == Fall::None; r.seconds += 1.0 / 120) {
        const Vec3 was = sim.s.pos;
        sim.step(rider.ride(sim.s, sim.tune, 1.0 / 120), m.sample(sim.s.pos.x, sim.s.pos.y), 1.0 / 120);
        moved += length(sim.s.pos - was);
        if (press && moved > 0.2) { m.wear.press(sim.s, moved); moved = 0; }
        r.fastest = std::max(r.fastest, length(sim.s.vel));
        r.worst = std::max(r.worst, rider.away);
        if (sim.s.airborne) r.air += 1.0 / 120;
        if (length(sim.s.vel) < 0.3 && r.seconds > 5) break;
    }
    r.reached = rider.at / double(t.points.size());
    r.fall = sim.s.fall;
    return r;
}

static void lower(Mountain& m, int only) {
    m.planLower();
    int n = 0;
    Mountain::eachArea([&](const auto& area) { if (++n == only || !only) m.planArea(area); });
    m.planSides();
}

int main(int argc, char** argv) {
    const auto begun = std::chrono::steady_clock::now();
    const auto clock = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count(); };
    const char* falls[] = {"stood", "washed out", "over-edged", "caught edge", "crumpled", "collided"};
    Mountain m;
    size_t first = 0;
    if (argc > 2 && (std::string(argv[2]) == "smuggler" || std::string(argv[2]) == "trim" || std::string(argv[2]) == "glades" || std::string(argv[2]) == "turns" || std::string(argv[2]) == "peak" || std::string(argv[2]) == "bends")) {
        std::vector<uint8_t> data(1 << 26);
        FILE* f = std::fopen(argv[1], "rb");
        data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
        if (f) std::fclose(f);
        if (!m.load(data.data(), data.size())) { std::printf("no mountain in %s\n", argv[1]); return 1; }
        if (std::string(argv[2]) == "glades") m.planGlades();
        if (std::string(argv[2]) == "turns") m.turnGlades();
        if (std::string(argv[2]) == "smuggler") m.relaySmuggler();
        if (std::string(argv[2]) == "peak") m.planPeak();
        if (std::string(argv[2]) == "bends") m.bendRuns();
        m.trim();
        const std::vector<uint8_t> out = m.save();
        if (FILE* to = std::fopen(argv[1], "wb")) { std::fwrite(out.data(), 1, out.size(), to); std::fclose(to); }
        std::printf("%zu trails stay, %zu grown over, %.1f MB\n", m.trails.size(), m.former.size(), double(out.size()) / 1e6);
        return 0;
    } else if (argc > 2 && std::string(argv[2]) == "beyond") {
        std::vector<uint8_t> data(1 << 25);
        FILE* f = std::fopen(argv[1], "rb");
        data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
        if (f) std::fclose(f);
        if (!m.load(data.data(), data.size())) { std::printf("no mountain in %s\n", argv[1]); return 1; }
        first = m.trails.size();
        if (first != 12) { std::printf("it has more than the valley's trails already\n"); return 1; }
        m.planBeyond();
    } else if (argc > 2 && std::string(argv[2]) == "lower") {
        std::vector<uint8_t> data(1 << 26);
        FILE* f = std::fopen(argv[1], "rb");
        data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
        if (f) std::fclose(f);
        if (!m.load(data.data(), data.size())) { std::printf("no mountain in %s\n", argv[1]); return 1; }
        m.trails.insert(m.trails.end(), m.former.begin(), m.former.end());  // to be planned around, though the upper ones have lost their tracks
        m.former.clear();
        m.forgetLower();
        first = m.trails.size();
        lower(m, argc > 3 ? std::atoi(argv[3]) : 0);
    } else { m.plan(); lower(m, 0); }
    std::printf("planned in %.1f s: %zu trails, %zu trees\n", clock(), m.trails.size(), m.treeCount());
    const auto show = [&](const char* when, const Trail& t, const Run& r) {
        std::printf("  %s: %3.0f%% %-11s %5.1f s, average %4.1f, top %4.1f m/s, %4.1f m off at worst, %.1f s in the air\n", when, r.reached * 100, falls[int(r.fall)], r.seconds, r.reached * double(t.points.size()) / r.seconds, r.fastest, r.worst, r.air);
    };
    const std::vector<Trail> fresh(m.trails.begin() + long(first), m.trails.end());
    std::vector<int64_t> around;  // tiles these may have changed
    for (const Trail& t : fresh)
        for (const auto& p : t.points)
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) around.push_back(Wear::key(Wear::tileOf(p.x) + i, Wear::tileOf(p.y) + j));
    std::sort(around.begin(), around.end());
    around.erase(std::unique(around.begin(), around.end()), around.end());
    const auto slump = [&](int rounds) {
        std::vector<int64_t> where;
        for (int64_t key : m.wear.keys()) if (std::binary_search(around.begin(), around.end(), key)) where.push_back(key);
        m.wear.slump(rounds, where);
    };
    for (const Trail& t : fresh) {
        std::printf("%s: %.0f m long, drops %.0f m\n", t.name.c_str(), double(t.points.size()), m.bare(t.points.front().x, t.points.front().y) - m.bare(t.points.back().x, t.points.back().y));
        show("fresh", t, ride(m, t, 0, 1, false));
        for (int i = 0; i < t.riders; ++i) {
            const double offset = 0.95 * (grow::chance(i, 1, 81) + grow::chance(i, 2, 81) + grow::chance(i, 3, 81) - 1.5), bold = 0.85 + 0.25 * grow::chance(i, 4, 81);
            // Someone who falls gets up and carries on.
            double from = 0;
            for (int tries = 0; tries < 40; ++tries) {
                const Run r = ride(m, t, offset, bold, true, from);
                from = r.reached * double(t.points.size()) + 6;
                if (from > double(t.points.size()) - 20) break;
            }
            if (i % 8 == 7) slump(1);
        }
        if (t.riders) show("worn ", t, ride(m, t, 0, 1, false));
    }
    slump(3);
    m.planGlades();
    m.planPeak();
    m.clearCarved();
    for (const Trail& t : fresh) if (t.riders) { std::printf("%-14s", t.name.c_str()); show("final", t, ride(m, t, 0, 1, false)); }
    m.trim();
    const std::vector<uint8_t> out = m.save();
    if (argc > 1) if (FILE* f = std::fopen(argv[1], "wb")) { std::fwrite(out.data(), 1, out.size(), f); std::fclose(f); }
    std::printf("%zu worn tiles, %.1f MB, %.1f s in all\n", m.wear.tileCount(), double(out.size()) / 1e6, clock());
}
