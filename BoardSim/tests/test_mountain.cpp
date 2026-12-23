// Run from the repository root: it reads BoardSim/data/mountain.bin.
#include "../core/Courses.h"
#include "../core/TrailRider.h"
#include <chrono>
#include <cstdio>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Down { int falls = 0; double seconds = 0, off = 0, top = 0; };

// Top to bottom, getting up after a fall.
static Down ride(const Mountain& m, const Trail& t, double offset) {
    Down d;
    double from = 0;
    while (from < double(t.points.size()) - 25 && d.falls < 25) {
        BoardSim sim;
        TrailRider rider;
        rider.start(t, from);
        rider.offset = offset;
        const auto &a = t.points[size_t(from)], &b = t.points[size_t(from) + 6];
        const Ground g = m.sample(a.x, a.y);
        sim.reset(g.point, onPlane({b.x - a.x, b.y - a.y, 0}, g.normal), 5);
        for (int i = 0; i < 120 * 400 && !rider.finished() && sim.s.fall == Fall::None; ++i) {
            sim.step(rider.ride(sim.s, sim.tune, 1.0 / 120), m.sample(sim.s.pos.x, sim.s.pos.y), 1.0 / 120);
            d.off += rider.away / 120;
            d.seconds += 1.0 / 120;
            d.top = std::max(d.top, length(sim.s.vel));
            if (i > 600 && length(sim.s.vel) < 0.3) break;
        }
        if (rider.finished()) break;
        ++d.falls;
        from = rider.at + 8;
    }
    d.off /= d.seconds;
    return d;
}

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    Mountain& m = theMountain();
    const auto begun = std::chrono::steady_clock::now();
    const bool loaded = m.load(data.data(), data.size());
    CHECK(loaded, "the saved mountain loads (%.2f s)", std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count());
    if (!loaded) return 1;
    CHECK(m.save() == data, "saving it again gives the same file");
    CHECK(!Mountain().load(data.data(), data.size() / 2), "half a file is refused");

    const Course c(CourseId::Mountain);
    CHECK(std::fabs(c.start().point.z) < 0.5 && c.sample(100, 5).point.z == m.sample(100, 5).point.z, "the course hands over to the mountain");
    {
        double kink = 0;
        for (double x = 5; x < 2990; x += 3.7) for (double y = -900; y < 900; y += 41.3) kink = std::max(kink, std::fabs(m.hill(x - 1, y) + m.hill(x + 1, y) - 2 * m.hill(x, y)));
        CHECK(kink < 0.5, "the ground is smooth: sharpest bend %.2f per m", kink);
    }

    int lines = 0;
    double least = 1e9, banked = 0, turns = 0;
    std::vector<Down> worn(m.trails.size()), fresh(m.trails.size()), left(m.trails.size()), right(m.trails.size());
    Mountain untouched = m;
    untouched.wear = Wear{};
    std::vector<std::thread> crew;
    for (size_t w = 0; w < 4; ++w)
        crew.emplace_back([&, w] {
            for (size_t i = w; i < m.trails.size(); i += 4) {
                worn[i] = ride(m, m.trails[i], 0);
                left[i] = ride(m, m.trails[i], -0.5);
                right[i] = ride(m, m.trails[i], 0.5);
                fresh[i] = ride(untouched, m.trails[i], 0);
            }
        });
    for (auto& t : crew) t.join();
    double wornOff = 0, freshOff = 0, wornTime = 0, freshTime = 0;
    for (size_t i = 0; i < m.trails.size(); ++i) {
        const Trail& t = m.trails[i];
        double climb = 0;
        for (size_t p = 10; p < t.points.size(); ++p) climb = std::max(climb, m.bare(t.points[p].x, t.points[p].y) - m.bare(t.points[p - 10].x, t.points[p - 10].y));
        const int falls = worn[i].falls + left[i].falls + right[i].falls;
        CHECK(climb < 0.5 && falls <= 2, "%-13s  %4.0f m, %3.0f s, top %4.1f m/s, %d falls in 3 rides, steepest climb %.1f m; untouched: %3.0f s, %d falls", t.name.c_str(), double(t.points.size()), worn[i].seconds, worn[i].top, falls, climb, fresh[i].seconds, fresh[i].falls);
        if (t.groomed) continue;
        ++lines;
        wornOff += worn[i].off; freshOff += fresh[i].off; wornTime += worn[i].seconds; freshTime += fresh[i].seconds;
        for (int p = 60; p + 60 < int(t.points.size()); ++p) {
            const auto &a = t.points[size_t(p - 1)], &b = t.points[size_t(p + 1)], &q = t.points[size_t(p)];
            const double l = std::hypot(b.x - a.x, b.y - a.y), rx = -(b.y - a.y) / l, ry = (b.x - a.x) / l, k = Mountain::bend(t, p, 6);
            for (int tx = Mountain::treeSquare(q.x - 4); tx <= Mountain::treeSquare(q.x + 4); ++tx)
                for (int ty = Mountain::treeSquare(q.y - 4); ty <= Mountain::treeSquare(q.y + 4); ++ty)
                    for (const Tree& tree : m.treesIn(tx, ty)) least = std::min(least, std::hypot(double(tree.x) - q.x, double(tree.y) - q.y));
            if (std::fabs(k) < 0.03) continue;
            const double out = k > 0 ? -1 : 1;
            double high = 0, low = 0;
            for (double o = 0; o <= 3; o += 0.25) { high = std::max(high, m.wear.at(q.x + rx * out * o, q.y + ry * out * o).height); low = std::max(low, m.wear.at(q.x - rx * out * o, q.y - ry * out * o).height); }
            ++turns;
            banked += high > low;
        }
    }
    CHECK(lines == 8 && least > 2.8, "%d lines through the trees, no trunk closer than %.1f m", lines, least);
    CHECK(banked / turns > 0.8, "riders banked the outside of %.0f%% of the turns, which nothing told them to", 100 * banked / turns);
    CHECK(wornTime < freshTime, "worn lines run faster than the same lines untouched (%.0f s against %.0f), and riders stray %.2f m from them against %.2f", wornTime, freshTime, wornOff / lines, freshOff / lines);
    {
        const auto start = std::chrono::steady_clock::now();
        const auto& t = m.trails[2];
        double sum = 0;
        for (int i = 0; i < 200000; ++i) sum += m.sample(t.points[size_t(i % 800)].x, t.points[size_t(i % 800)].y).point.z;
        const double each = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 200000 * 1e6;
        CHECK(each < 10 && sum < 0, "reading the ground on a worn line takes %.2f microseconds", each);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
