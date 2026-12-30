// The Impossible's choices (core/levels/Impossible.h): whether scripted riders get down every way there is.
#include "PathRider.h"
#include "Pilot.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>
using namespace board;

// Of all the paths, only those that this rider means to take, in that order.
struct Only {
    const Paths& all;
    std::vector<int> by;
    size_t count() const { return by.size(); }
    size_t of(size_t i) const { return size_t(by[i]); }
    double lengthOf(size_t i) const { return all.lengthOf(of(i)); }
    const Path& at(size_t i) const { return all.at(of(i)); }
    Vec3 pointAt(size_t i, double s, double around) const { return all.pointAt(of(i), s, around); }
    void frameAt(size_t i, double s, Vec3& a, Vec3& b, Vec3& c, Vec3& d) const { all.frameAt(of(i), s, a, b, c, d); }
    Paths::Spot nearest(const Vec3& pos) const {
        Paths::Spot on = all.nearest(pos);
        for (size_t i = 0; i < by.size(); ++i) if (by[i] == on.path) { on.path = int(i); return on; }
        return {};
    }
};

int main(int argc, char**) {
    enum { Air, Bends, Tunnel, Loop, Beam, Wall, Swing };
    struct Route { const char* name; std::vector<int> by; };
    const Route routes[] = {{"bends, tunnel, loop", {Air, Bends, Tunnel, Loop}}, {"beam, tunnel, loop", {Air, Beam, Tunnel, Loop}}, {"bends, wall, swing", {Air, Bends, Wall, Swing}}, {"beam, wall, swing", {Air, Beam, Wall, Swing}}};
    int failed = 0;
    for (const Route& r : routes) {
        constexpr int riders = 24;
        std::atomic<int> down{0};
        std::vector<std::thread> threads;
        for (int part = 0; part < 4; ++part) threads.emplace_back([&, part] {
            const Course c(CourseId::Impossible);
            const Only mine{c.paths, r.by};
            for (int i = part; i < riders; i += 4) {
                BoardSim sim;
                Ground g = c.sample(0, 0);
                sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5 + 0.1 * i);
                PathRider rider;
                rider.habits.aside = 0.25 * (i % 5 - 2);
                rider.habits.bodyTime = 0.009 + 0.01 * (i % 4);  // some are slower than others
                std::mt19937 dice{unsigned(i)};
                std::normal_distribution<double> any;
                const double aside = rider.habits.aside;
                std::vector<bool> been(r.by.size());
                double t = 0, sway = 0;
                for (; t < 200 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; t += 1 / 120.0) { 
                    g = c.beneath(sim.s.pos);
                    const bool crossing = r.by[1] == Beam && rider.path == 0 && rider.along > 322;  // the spiral lets them out on the right, and the beam is on the left
                    rider.habits.aside = crossing ? -3 : aside;
                    rider.habits.quick = crossing ? 1.0 : PathRider::Habits{}.quick;
                    Input in = rider.ride(sim.s, sim.tune, c, mine, 1 / 120.0);
                    sway += -sway / 36 + 0.04 * any(dice);  // nobody holds still
                    in.lean = std::max(-1.0, std::min(1.0, in.lean + sway));
                    sim.step(in, g, c, 1 / 120.0);
                    if (const Paths::Spot on = mine.nearest(sim.s.pos); on.path >= 0 && on.high < 0.3 && on.along > 0.7 * mine.lengthOf(size_t(on.path))) been[size_t(on.path)] = true;
                }
                const bool ok = sim.s.fall == Fall::None && sim.s.pos.x >= c.length && std::count(been.begin(), been.end(), true) == long(been.size());  // and by that way
                down += ok;
                if (argc > 1 && !ok) std::printf("   %d: %s at x %.0f y %.0f, path %d at %.0f, %.1f m/s, %.0f s\n", i, r.name, sim.s.pos.x, sim.s.pos.y, r.by[size_t(rider.path)], rider.along, length(sim.s.vel), t);
                else if (argc > 1 && i == 0) std::printf("   %.0f s\n", t);
            }
        });
        for (std::thread& t : threads) t.join();
        const bool ok = down >= riders * 6 / 10;
        failed += !ok;
        std::printf("%s  %s: %d of %d get down\n", ok ? "pass" : "FAIL", r.name, int(down), riders);
    }
    // With the board on the ground, down to where the last way past the loop begins.
    constexpr double foot = 535;
    std::vector<int> known(2);  // how many are noticed on each way with a sign
    int down = 0;
    constexpr int riders = 24;
    const Course c(CourseId::Impossible);
    const Curve lane = Curve::through({{0, 0}, {8, -4}, {45, -14}, {100, -22}, {150, -16}, {200, -26}, {250, -17}, {300, -20}, {330, -30}, {355, -38}, {400, -36}, {440, -26}, {470, -23}, {560, -23}});
    for (int seed = 1; seed <= riders; ++seed) {
        PilotOptions o;
        o.lane = [&](double x) { return lane(x); };
        o.middle = o.lane;
        o.wide = [](double x) { return x < 312 ? 6.0 : 8.0; };
        Pilot pilot(c, skills::intermediate, unsigned(seed), o);
        BoardSim sim;
        Ground g = c.sample(0, 0);
        sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5);
        std::vector<bool> on(known.size());
        for (int i = 0; i < 120 * 300 && sim.s.fall == Fall::None && sim.s.pos.x < foot; ++i) { g = c.beneath(sim.s.pos); sim.step(pilot(sim.s, 1 / 120.0), g, c, 1 / 120.0); if (const int w = c.wayAt(sim.s.pos.x, sim.s.pos.y); w >= 0) on[size_t(w)] = true; }
        const bool ok = sim.s.fall == Fall::None && sim.s.pos.x >= foot;
        down += ok;
        for (size_t w = 0; w < on.size(); ++w) known[w] += on[w];
        if (argc > 1 && !ok) std::printf("   ground %d: x %.0f y %.0f, %.1f m/s\n", seed, sim.s.pos.x, sim.s.pos.y, length(sim.s.vel));
    }
    const bool ok = down >= riders / 2 && c.ways().size() == known.size() && known[0] == riders && known[1] >= down;
    failed += !ok;
    std::printf("%s  on the ground, past the ribbon and the tunnel: %d of %d get down, noticed on the ways %d and %d times\n", ok ? "pass" : "FAIL", down, riders, known[0], known[1]);
    // Whoever takes neither the wall nor the tunnel and goes straight on between them, with no hands on it, gets through as far as the loop.
    int through = 0, tried = 0;
    for (double y = -2; y < 2.6; y += 0.5) for (double speed : {8.0, 12.0, 16.0}) {
        BoardSim sim;
        Ground g = c.sample(296, y);
        sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
        for (int i = 0; i < 120 * 40 && sim.s.fall == Fall::None && sim.s.pos.x < 440; ++i) { g = c.beneath(sim.s.pos); sim.step(Input{}, g, c, 1 / 120.0); }
        const bool by = sim.s.fall == Fall::None && sim.s.pos.x >= 440;
        ++tried, through += by;
        if (!by) std::printf("   straight on from y %.1f at %.0f m/s: x %.0f y %.1f\n", y, speed, sim.s.pos.x, sim.s.pos.y);
    }
    failed += through != tried;
    std::printf("%s  straight on between the wall and the tunnel: %d of %d get through\n", through == tried ? "pass" : "FAIL", through, tried);
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
