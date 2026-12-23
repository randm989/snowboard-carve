// Tree wells, wind drifts and pillows. Run from the repository root: it reads BoardSim/data/mountain.bin.
#include "../core/Courses.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static double wellAt(double soft, double wind) {
    SnowShapes s;
    s.cover(-20, -20, 20, 20);
    s.tree(0, 0, 1.7, 0.3, soft, wind);
    return -s.at(0.5, 0);
}

int main() {
    CHECK(wellAt(0.10, 0) == 0 && wellAt(0.20, 0) == 0, "a light or middling snowfall leaves no well");
    CHECK(wellAt(0.28, 0) > 0.2 && wellAt(0.40, 0) > 1.0, "a heavy one does: %.2f m, then %.2f m", wellAt(0.28, 0), wellAt(0.40, 0));
    CHECK(wellAt(0.40, 1) < 0.5 * wellAt(0.40, 0), "wind fills it in again, to %.2f m", wellAt(0.40, 1));
    {
        SnowShapes s;
        s.cover(-20, -20, 20, 20);
        s.tree(0, 0, 1.7, 0.3, 0.3, 1);
        const double x = s.tune.windX, y = s.tune.windY;
        CHECK(s.at(-x, -y) < -0.1 && s.at(2.5 * x, 2.5 * y) > 0.1, "wind digs on its own side, %.2f m, and drops snow behind, %.2f m", s.at(-x, -y), s.at(2.5 * x, 2.5 * y));
        double most = 0;
        for (double u = -9.9; u < 9.9; u += 0.05) for (double v = -9.9; v < 9.9; v += 0.05) if (std::hypot(u, v) > 0.35) most = std::max(most, std::fabs(s.at(u + 0.05, v) - s.at(u, v)));
        CHECK(most < 0.08, "with no step outside the trunk, also between tiles: %.3f m in 5 cm", most);
    }

    std::ifstream f("BoardSim/data/mountain.bin", std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
    Mountain& m = theMountain();
    CHECK(m.load(bytes.data(), bytes.size()), "the mountain loads");
    const auto& n = m.shapes.count();
    CHECK(n.wells > 5000 && n.drifts > 1000 && n.pillows > 300, "%d wells, %d drifts, %d pillows", n.wells, n.drifts, n.pillows);
    double onLines = 0, steepest = 0;
    for (const Trail& t : m.trails) for (const auto& p : t.points) onLines = std::max(onLines, std::fabs(m.shapedAt(p.x, p.y, m.packed(p.x, p.y))));
    CHECK(onLines < 0.02, "groomed runs and worn lines stay as they were: %.3f m", onLines);

    // The far side of a well must never count as a wall, and a rider who has stopped in one stays there.
    struct Spot { double x, y; };
    std::vector<Spot> deep;
    for (int i = 10; i < 180; ++i) for (int j = -60; j < 60; ++j) for (const Tree& t : m.treesIn(i, j)) {
        const double x = double(t.x), y = double(t.y);
        if (t.kind < 3 && m.shapes.at(x, y) < -1 && m.treesNear(x, y, 6) < 1) deep.push_back({x, y});
    }
    for (const Spot& t : deep) for (double r = 0.6; r < 4; r += 0.1) for (int k = 0; k < 8; ++k) {
        const double c = std::cos(k * 0.785398), s = std::sin(k * 0.785398);
        steepest = std::max(steepest, std::fabs(m.hill(t.x + c * (r + 0.1), t.y + s * (r + 0.1)) - m.hill(t.x + c * r, t.y + s * r)) / 0.1);
    }
    CHECK(steepest < 1.95, "steepest side of %zu deep wells: %.2f", deep.size(), steepest);
    int held = 0, tried = 0, clean = 0;
    for (size_t i = 0; i < deep.size(); i += std::max<size_t>(1, deep.size() / 60)) {
        const Spot& t = deep[i];
        const double gx = m.bare(t.x - 3, t.y) - m.bare(t.x + 3, t.y), gy = m.bare(t.x, t.y - 3) - m.bare(t.x, t.y + 3), l = std::hypot(gx, gy);
        BoardSim sim;
        const Ground g = m.sample(t.x + gx / l * 1.0, t.y + gy / l * 1.0);
        sim.reset(g.point, onPlane({gx, gy, 0}, g.normal), 0.5);
        for (int k = 0; k < 120 * 6 && sim.s.fall == Fall::None; ++k) sim.step({}, m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
        ++tried;
        held += std::hypot(sim.s.pos.x - t.x, sim.s.pos.y - t.y) < 4;
        clean += sim.s.fall == Fall::None;
    }
    CHECK(held > tried * 0.8, "%d of %d riders who stop in a deep well are still in it 6 seconds later, %d of them upright", held, tried, clean);

    double sum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 200000; ++i) sum += m.hill(600 + (i % 400) * 0.5, -300 + double(i / 400) * 0.5);
    const double ns = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 200000 * 1e9;
    CHECK(ns < 1000 && sum != 0, "reading the height takes %.0f ns", ns);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
