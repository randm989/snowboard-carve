#include "../core/BoardSim.h"
#include <cstdio>
#include <functional>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static const double DEG = 57.29578;
static Ground slope(double deg) {
    double a = deg / DEG;
    return {{std::sin(a), 0, std::cos(a)}, {0, 0, 0}};
}
static const char* name(Fall f) {
    const char* names[] = {"none", "washed out", "over-edged", "caught edge"};
    return names[int(f)];
}
using Pilot = std::function<Input(const State&, double)>;
static BoardSim run(double deg, Vec3 heading, double speed, double secs, Pilot p, bool goofy = false, double dt = 1.0 / 120) {
    BoardSim b; b.goofy = goofy;
    Ground g = slope(deg);
    b.reset({}, onPlane(heading, g.normal), speed);
    for (double t = 0; t < secs && b.s.fall == Fall::None; t += dt) b.step(p(b.s, t), g, dt);
    return b;
}
// Edge toward `side` (as seen in the direction of travel) with the lean a good rider would add.
static Input carve(const State& s, double side, double trig) {
    double ideal = s.balancedLean * s.travel / 0.90;
    bool toe = side * s.travel > 0;
    return {ideal, toe ? 0 : trig, toe ? trig : 0};
}

int main() {
    auto flat = [](const State&, double) { return Input{}; };
    { auto b = run(12, {1, 0, 0}, 0, 6, flat);
      CHECK(b.s.fall == Fall::None && b.s.vel.x > 6, "straight run stays up, %.1f m/s after 6 s", length(b.s.vel)); }

    { // Lean leads each turn and the edge follows, the way a rider would do it.
      auto link = [](double lean, double trig, int& turns) {
          double last = 0;
          return run(12, {1, 0, 0}, 5, 20, [&, last](const State& s, double t) mutable {
              double dir = s.yawRate > 0.2 ? 1 : s.yawRate < -0.2 ? -1 : last;
              if (dir != last) { ++turns; last = dir; }
              double side = std::fmod(t, 4) < 2 ? 1 : -1;
              double ramp = std::min(1.0, std::max(0.0, (std::fmod(t, 2) - 0.15) / 0.5)) * trig;
              return Input{side * lean, side > 0 ? 0 : ramp, side > 0 ? ramp : 0}; }); };
      int good = 0, bad = 0;
      auto a = link(0.3, 0.35, good), b = link(0.3, 0.65, bad);
      CHECK(a.s.fall == Fall::None && good >= 9, "matched inputs link %d turns in 20 s (%s)", good, name(a.s.fall));
      CHECK(b.s.fall != Fall::None, "same lean with nearly twice the edge: %s after %d turns", name(b.s.fall), bad); }

    { auto b = run(12, {1, 0, 0}, 7, 4, [](const State&, double) { return Input{1, 0, 0.1}; });
      CHECK(b.s.fall == Fall::WashedOut, "hard lean, little edge: %s", name(b.s.fall)); }
    { auto b = run(12, {1, 0, 0}, 7, 4, [](const State&, double) { return Input{0.05, 0, 1}; });
      CHECK(b.s.fall == Fall::OverEdged && b.s.lean < 0, "deep edge, little lean: %s, thrown to the outside", name(b.s.fall)); }
    { auto b = run(12, {1, 0, 0}, 3, 1.5, [](const State&, double) { return Input{0.15, 0, 0.5}; });
      CHECK(b.s.fall == Fall::None, "small mismatch at walking pace is survivable: %s", name(b.s.fall)); }

    // Board across the hill, toes downhill, sideslipping; then the downhill edge drops.
    auto slip = [](double v, double trig) {
        BoardSim b; Ground g = slope(12);
        b.reset({}, {0, -1, 0});
        b.s.vel = onPlane({v, 0, 0}, g.normal);
        for (int i = 0; i < 240 && b.s.fall == Fall::None; ++i) b.step({0, 0, trig}, g, 1.0 / 120);
        return b; };
    { auto b = slip(3.0, 0.25); CHECK(b.s.fall == Fall::CaughtEdge && b.s.lean * dot(cross({0,0,1}, b.s.heading), {1,0,0}) > 0, "fast sideslip onto downhill edge: %s, falls downhill", name(b.s.fall)); }
    { auto b = slip(0.5, 0.25); CHECK(b.s.fall == Fall::None, "slow sideslip onto downhill edge: %s", name(b.s.fall)); }

    { BoardSim b; Ground g = slope(12); b.reset({}, {0, -1, 0}); double maxv = 0;
      for (int i = 0; i < 1200 && b.s.fall == Fall::None; ++i) { b.step({b.s.balancedLean * b.s.travel / 0.9, 0.6, 0}, g, 1.0 / 120); maxv = std::max(maxv, length(b.s.vel)); }
      CHECK(b.s.fall == Fall::None && maxv < 0.6, "standing on the heel edge holds the hill: %s, max %.2f m/s", name(b.s.fall), maxv); }

    { // Same stick, tail first: the trigger that matches it swaps.
      auto ride = [](double v, double h, double t) { return run(12, {v, 0, 0}, v > 0 ? 7 : -7, 1.5, [=](const State&, double) { return Input{0.45, h, t}; }); };
      auto reg = ride(1, 0, 0.6), sw = ride(-1, 0.6, 0), bad = ride(-1, 0, 0.6);
      CHECK(reg.s.fall == Fall::None && reg.s.pos.y > 0.5, "regular: stick right + toes turns right (%.1f m, %s)", reg.s.pos.y, name(reg.s.fall));
      CHECK(sw.s.fall == Fall::None && std::fabs(sw.s.pos.y - reg.s.pos.y) < 1e-6, "switch: stick right + heels makes the same turn (%.1f m)", sw.s.pos.y);
      CHECK(bad.s.fall != Fall::None, "switch with regular habits: %s", name(bad.s.fall)); }
    { auto p = [](const State&, double) { return Input{0.45, 0, 0.6}; };
      auto q = [](const State&, double) { return Input{-0.45, 0, 0.6}; };
      auto a = run(12, {1, 0, 0}, 7, 1.5, p), b = run(12, {1, 0, 0}, 7, 1.5, q, true);
      CHECK(std::fabs(a.s.pos.y + b.s.pos.y) < 1e-6, "goofy mirrors regular"); }

    { auto p = [](const State& s, double t) { return carve(s, std::fmod(t, 3) < 1.5 ? 1 : -1, 0.4); };
      auto a = run(12, {1, 0, 0}, 5, 6, p, false, 1.0 / 120), b = run(12, {1, 0, 0}, 5, 6, p, false, 1.0 / 240);
      CHECK(length(a.s.pos - b.s.pos) < 0.02 * length(a.s.pos), "120 and 240 Hz agree within 2%% (%.2f of %.0f m)", length(a.s.pos - b.s.pos), length(a.s.pos)); }
    { auto b = run(0, {1, 0, 0}, 8, 5, [](const State& s, double) { return carve(s, 1, 0.5); });
      CHECK(length(b.s.vel) < 8, "no free energy on flat ground (8.0 to %.1f m/s)", length(b.s.vel)); }

    std::printf("\nHow much lean a given trigger survives, held 2 s (stick range, 0..1):\nspeed ");
    for (double tr : {0.3, 0.5, 0.7, 0.9}) std::printf("  trigger %.1f ", tr);
    for (double v : {4., 7., 10.}) { std::printf("\n%2.0f m/s", v);
      for (double tr : {0.3, 0.5, 0.7, 0.9}) { double lo = 9, hi = -1;
        for (double l = 0; l <= 1.001; l += 0.05) if (run(12, {1,0,0}, v, 2, [=](const State&, double t) { double k = std::min(1.0, t / 0.4); return Input{l * k, 0, tr * k}; }).s.fall == Fall::None) { lo = std::min(lo, l); hi = std::max(hi, l); }
        if (hi < 0) std::printf("     none     "); else std::printf("  %.2f - %.2f ", lo, hi); } }
    std::printf("\n\n%d failed\n", failed);
    return failed != 0;
}
