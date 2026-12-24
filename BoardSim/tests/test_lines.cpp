// Run from the repository root: it reads BoardSim/data/mountain.bin.
//   g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_lines.cpp -o test_lines && ./test_lines
#include "../core/Courses.h"
#include "../core/Riders.h"
#include <chrono>
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// The scripted rider goes down a trail, as the player.
static void ride(const Course& c, Riders& riders, Snow& snow, const Trail& t, double seconds) {
    BoardSim sim;
    TrailRider guide;
    guide.start(t);
    const Ground g = c.sample(t.points[0].x, t.points[0].y);
    sim.reset(g.point, onPlane({t.points[6].x - t.points[0].x, t.points[6].y - t.points[0].y, 0}, g.normal), 5);
    snow.reset(sim.s.pos);
    riders.reset(sim.s, true);
    for (int i = 0; i < int(seconds * 120) && !guide.finished() && sim.s.fall == Fall::None; ++i) {
        const Ground under = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(guide.ride(sim.s, sim.tune, 1.0 / 120), under, 1.0 / 120);
        snow.step(sim.s, sim.tune, under, c, 1.0 / 120);
        riders.step(sim.s, sim.tune, under, snow, 1.0 / 120);
    }
}
static BoardSim standing(const Course& c, double x, double y) {
    BoardSim sim;
    const Ground g = c.sample(x, y);
    sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 0);
    return sim;
}

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    if (!theMountain().load(data.data(), data.size())) return 1;
    const Course c(CourseId::Mountain);
    Riders riders(c);
    Snow snow;
    const Trail* line = nullptr;
    for (const Trail& t : c.mountain->trails) if (!t.groomed && !line) line = &t;

    ride(c, riders, snow, *line, 40);
    CHECK(oldTracks().rides.empty(), "nothing is kept while the ride goes on");
    const size_t marks = riders.trails.marks(Riders::player);
    BoardSim back = standing(c, line->points[0].x, line->points[0].y);
    snow.reset(back.s.pos);
    riders.reset(back.s, true);
    CHECK(oldTracks().rides.size() == 1 && oldTracks().rides[0].size() > marks / 2, "after a restart its line is kept, %zu marks", oldTracks().rides.empty() ? size_t(0) : oldTracks().rides[0].size());
    if (oldTracks().rides.empty()) return 1;

    const TrackMark& there = oldTracks().rides[0][120];
    back = standing(c, there.pos.x, there.pos.y);
    snow.reset(back.s.pos);
    riders.reset(back.s, true);
    riders.draw(snow, back.s.pos + Vec3{-5, 0, 2}, {1, 0, 0}, 0.2);
    double deepest = 0;
    for (double dy = -0.3; dy <= 0.3; dy += 0.04) deepest = std::min(deepest, snow.heightAt(there.pos.x, there.pos.y + dy));
    CHECK(deepest < -0.005 && riders.trails.mesh.indices.size() > 100, "back beside it, it is cut %.0f mm into the fine snow, and %zu triangles show it further off", -1000 * deepest, riders.trails.mesh.indices.size() / 3);

    double worst = 0;
    for (int i = 0; i < 100; ++i) {
        const auto begun = std::chrono::steady_clock::now();
        riders.trails.update({there.pos.x + i * 2.0, there.pos.y, there.pos.z}, snow, daylights[0], nullptr, 0.2);
        worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() * 1000);
    }

    size_t onRun = 0;
    ride(c, riders, snow, c.mountain->trails[0], 20);
    riders.keepLine();
    for (const auto& r : oldTracks().rides) for (const TrackMark& m : r) onRun += c.mountain->groomed(m.pos.x, m.pos.y) >= 0.5;
    CHECK(onRun > 30, "a groomed run keeps them until the cats come, %zu marks", onRun);

    const auto bytes = oldTracks().save();
    const auto before = oldTracks().rides;
    CHECK(oldTracks().load(bytes.data(), bytes.size()) && oldTracks().rides.size() == before.size() && length(oldTracks().rides[0][50].pos - before[0][50].pos) < 0.001 && oldTracks().save() == bytes, "it saves and loads, in %zu kB", bytes.size() / 1000);
    CHECK(!oldTracks().load(bytes.data(), bytes.size() - 5) && oldTracks().rides.size() == before.size(), "a damaged file changes nothing");

    const auto one = before[0];
    for (int i = 0; i < 12; ++i) oldTracks().add(one, [](double, double) { return true; });
    CHECK(oldTracks().rides.size() == OldTracks::kept && oldTracks().left(OldTracks::kept - 1) > 0.85 && oldTracks().left(0) < 0.2, "the last %zu are kept, from %.2f for the newest to %.2f", OldTracks::kept, oldTracks().left(OldTracks::kept - 1), oldTracks().left(0));
    for (int i = 0; i < 100; ++i) {
        const auto begun = std::chrono::steady_clock::now();
        riders.trails.update({there.pos.x + i * 2.0, there.pos.y, there.pos.z}, snow, daylights[0], nullptr, 0.2);
        worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() * 1000);
    }
    CHECK(worst < 8, "drawing them all takes %.1f ms at worst", worst);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
