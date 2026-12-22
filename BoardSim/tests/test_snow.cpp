#include "../core/Snow.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Run { BoardSim sim; std::unique_ptr<Snow> snow = std::make_unique<Snow>(); double deepest = 0; size_t most = 0; double ms = 0; };
template <class F> static Run ride(CourseId id, double y, double speed, double secs, F input, bool withSnow = true) {
    Course c(id); Run r; Ground g = c.sample(0, y);
    r.sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed); r.snow->reset(g.point);
    for (int i = 0; i < int(secs * 120); ++i) {
        g = c.sample(r.sim.s.pos.x, r.sim.s.pos.y);
        r.sim.step(input(r.sim.s, i / 120.0), g, 1.0 / 120);
        if (!withSnow) continue;
        const auto t = std::chrono::steady_clock::now();
        r.snow->step(r.sim.s, r.sim.tune, g, c, 1.0 / 120);
        r.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        r.deepest = std::max(r.deepest, r.snow->sink); r.most = std::max(r.most, r.snow->grains.size());
    }
    return r;
}
// Mean height either side of the board's line, `across` metres to its right.
static double beside(const Run& r, double back, double across) {
    const State& s = r.sim.s; const Vec3 right = cross(s.up, s.heading); double sum = 0; int n = 0;
    for (double b = back; b < back + 0.6; b += 0.04) for (double a = -0.02; a <= 0.02; a += 0.02) { const Vec3 p = s.pos - s.heading * b + right * (across + a); sum += r.snow->heightAt(p.x, p.y); ++n; }
    return sum / n;
}
int main() {
    auto flat = [](const State&, double) { return Input{}; };
    auto carve = [](double side, double trig) { return [=](const State& s, double) { return Input{s.balancedLean / 0.9, side < 0 ? trig : 0, side > 0 ? trig : 0}; }; };
    auto glide = ride(CourseId::BunnyHill, 0, 5, 1.5, flat);
    auto light = ride(CourseId::BunnyHill, 0, 6, 1.0, carve(1, 0.3)), deep = ride(CourseId::BunnyHill, 0, 6, 1.0, carve(1, 0.6)), fast = ride(CourseId::BunnyHill, 0, 11, 1.0, carve(1, 0.6)), left = ride(CourseId::BunnyHill, 0, 6, 1.0, carve(-1, 0.6));
    std::printf("depth: flat %.1f cm, light edge %.1f, firm edge %.1f, firm edge fast %.1f\n", glide.snow->sink * 100, light.snow->sink * 100, deep.snow->sink * 100, fast.snow->sink * 100);
    CHECK(glide.snow->sink < 0.02 && light.snow->sink > glide.snow->sink && deep.snow->sink > light.snow->sink && fast.snow->sink > deep.snow->sink, "more edge and more load both cut deeper");
    double bankL = 0, bankR = 0; for (double a = 0.0; a < 0.4; a += 0.02) { bankL = std::max(bankL, beside(deep, 0.9, -a)); bankR = std::max(bankR, beside(left, 0.9, a)); }
    CHECK(bankL > 0.005 && bankR > 0.005, "a carve leaves a bank on the outside of the turn: %.1f cm right turn, %.1f cm left turn", bankL * 100, bankR * 100);
    auto stop = ride(CourseId::BunnyHill, 0, 8, 2.5, [](const State& s, double t) { const double e = s.slipAngle > 1.0 ? 0.6 : 0.25; return Input{std::min(-0.2, s.balancedLean * s.travel / 0.9), e, 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; });
    CHECK(stop.most > fast.most && stop.sim.s.fall == Fall::None, "a skidding stop throws more than a carve: %zu grains against %zu", stop.most, fast.most);
    { Course c(CourseId::Park); BoardSim b; Snow s; Ground g = c.sample(48, -6); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6); s.reset(g.point);
      for (int i = 0; i < 60; ++i) { g = c.sample(b.s.pos.x, b.s.pos.y); b.step({0, 0, 0.3}, g, 1.0 / 120); s.step(b.s, b.tune, g, c, 1.0 / 120); }
      CHECK(s.heapedVolume() == 0 && s.grains.empty(), "a metal box is not marked"); }
    { Course c(CourseId::BunnyHill); double d[3]; int k = 0; for (Surface u : {surfaces::powder, surfaces::groomed, surfaces::ice()}) { BoardSim b; Snow s; Ground g = c.sample(0, 0); g.surface = u; b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6); s.reset(g.point);
        for (int i = 0; i < 30; ++i) { b.step({0.2, 0, 0.3}, g, 1.0 / 120); g.point = b.s.pos; s.step(b.s, b.tune, g, c, 1.0 / 120); } d[k++] = s.sink * 100; }
      CHECK(d[0] > 1.5 * d[1] && d[2] < 0.3 * d[1], "powder %.1f cm, groomed %.1f cm, ice %.1f cm", d[0], d[1], d[2]); }
    for (const Run* r : {&glide, &deep, &fast, &stop}) { const double off = r->snow->heapedVolume() + r->snow->flyingVolume() + r->snow->packedVolume + r->snow->lostVolume;
      CHECK(std::fabs(off) < 2e-3 * r->snow->packedVolume + 1e-6, "no snow made or lost: off by %.4f of %.1f litres", off * 1000, r->snow->packedVolume * 1000); }
    { auto a = ride(CourseId::BoarderCross, 0, 2, 12, carve(1, 0.2)), b = ride(CourseId::BoarderCross, 0, 2, 12, carve(1, 0.2), false);
      CHECK(a.sim.s.pos.x == b.sim.s.pos.x && a.sim.s.pos.y == b.sim.s.pos.y && a.sim.s.fall == b.sim.s.fall, "the ride is identical with and without it"); }
    CHECK(stop.ms / 2.5 < 60, "cost: %.1f ms per second of a hard stop, %.1f of a carve", stop.ms / 2.5, fast.ms);
    auto trees = ride(CourseId::TreeRun, 0, 8, 3, [](const State&, double t) { return Input{std::sin(t * 3) * 0.3, 0.3 * std::max(0.0, -std::sin(t * 3)), 0.3 * std::max(0.0, std::sin(t * 3))}; });
    CHECK(trees.ms / 3 < 60, "cost among the trees: %.1f ms per second", trees.ms / 3);
    std::printf("%d failed\n", failed); return failed != 0;
}
