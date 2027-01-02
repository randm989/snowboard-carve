#include "../core/BoardSim.h"
#include "../core/Courses.h"
#include "../core/Pilot.h"
#include "rides.h"
#include "some_levels.h"
#include <cstdio>
#include <random>
#include <array>
#include <utility>
#include <functional>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static const double DEG = 57.29578;
static Ground slope(double deg, Surface on = {}) {
    double a = deg / DEG;
    return {{std::sin(a), 0, std::cos(a)}, {0, 0, 0}, on};
}
static const char* name(Fall f) {
    const char* names[] = {"none", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
    return names[int(f)];
}
using Hands = std::function<Input(const State&, double)>;
static BoardSim run(double deg, Vec3 heading, double speed, double secs, Hands p, double dt = 1.0 / 120) {
    BoardSim b;
    Ground g = slope(deg);
    b.reset({}, onPlane(heading, g.normal), speed * ridePace);
    for (double t = 0; t < secs && b.s.fall == Fall::None; t += dt) b.step(p(b.s, t), g, dt);
    return b;
}
// Edge toward `side` (as seen in the direction of travel) with the lean a good rider would add.
static Input carve(const State& s, double side, double trig) {
    double ideal = s.balancedLean * s.travel / 0.90;
    bool right = side * s.travel > 0;
    return {ideal, right ? 0 : trig, right ? trig : 0};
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

    // Board across the hill, right edge downhill, sideslipping; then the downhill edge drops.
    auto slip = [](double v, double trig) {
        BoardSim b; Ground g = slope(12);
        b.reset({}, {0, -1, 0});
        b.s.vel = onPlane({v * ridePace, 0, 0}, g.normal);
        for (int i = 0; i < 240 && b.s.fall == Fall::None; ++i) b.step({0, 0, trig}, g, 1.0 / 120);
        return b; };
    { auto b = slip(3.0, 0.25); CHECK(b.s.fall == Fall::CaughtEdge && b.s.lean * dot(cross({0,0,1}, b.s.heading), {1,0,0}) > 0, "fast sideslip onto downhill edge: %s, falls downhill", name(b.s.fall)); }
    { auto b = slip(0.5, 0.25); CHECK(b.s.fall == Fall::None, "slow sideslip onto downhill edge: %s", name(b.s.fall)); }

    { BoardSim b; Ground g = slope(12); b.reset({}, {0, -1, 0}); double maxv = 0;
      for (int i = 0; i < 1200 && b.s.fall == Fall::None; ++i) { b.step({b.s.balancedLean * b.s.travel / 0.9, 0.6, 0}, g, 1.0 / 120); maxv = std::max(maxv, length(b.s.vel)); }
      CHECK(b.s.fall == Fall::None && maxv < 0.6, "standing on the uphill edge holds the hill: %s, max %.2f m/s", name(b.s.fall), maxv); }

    { // Same stick, tail first: the trigger that matches it swaps.
      auto ride = [](double v, double h, double t) { return run(12, {v, 0, 0}, v > 0 ? 7 : -7, 1.5, [=](const State&, double) { return Input{0.45, h, t}; }); };
      auto reg = ride(1, 0, 0.6), sw = ride(-1, 0.6, 0), bad = ride(-1, 0, 0.6);
      CHECK(reg.s.fall == Fall::None && reg.s.pos.y > 0.5, "nose first: lean right + right edge turns right (%.1f m, %s)", reg.s.pos.y, name(reg.s.fall));
      CHECK(sw.s.fall == Fall::None && std::fabs(sw.s.pos.y - reg.s.pos.y) < 1e-6, "switch: lean right + left edge makes the same turn (%.1f m)", sw.s.pos.y);
      CHECK(bad.s.fall != Fall::None, "switch with nose-first habits: %s", name(bad.s.fall)); }
    { auto a = run(12, {1, 0, 0}, 7, 1.5, [](const State&, double) { return Input{0.45, 0, 0.6}; });
      auto b = run(12, {1, 0, 0}, 7, 1.5, [](const State&, double) { return Input{-0.45, 0.6, 0}; });
      CHECK(std::fabs(a.s.pos.y + b.s.pos.y) < 1e-6, "left and right turns mirror each other, so either stance rides the same"); }

    { auto p = [](const State& s, double t) { return carve(s, std::fmod(t, 3) < 1.5 ? 1 : -1, 0.4); };
      auto a = run(12, {1, 0, 0}, 5, 6, p, 1.0 / 120), b = run(12, {1, 0, 0}, 5, 6, p, 1.0 / 240);
      CHECK(length(a.s.pos - b.s.pos) < 0.02 * length(a.s.pos), "120 and 240 Hz agree within 2%% (%.2f of %.0f m)", length(a.s.pos - b.s.pos), length(a.s.pos)); }
    { auto b = run(0, {1, 0, 0}, 8, 5, [](const State& s, double) { return carve(s, 1, 0.5); });
      CHECK(length(b.s.vel) < 8, "no free energy on flat ground (8.0 to %.1f m/s)", length(b.s.vel)); }

    std::printf("\nTwist and skidding\n");
    struct Stop { State s; double t, turned, drift; };
    // Light uphill edge and lean while twisting, then more edge once the board is across.
    auto stop = [](double side, double speed, double light, double full, double lean, Surface what = {}) {
        BoardSim b; Ground g = slope(8, what); b.reset({}, onPlane({1, 0, 0}, g.normal), speed * ridePace);
        double t = 0, edge = 0;
        for (; t < 15 && b.s.fall == Fall::None && length(b.s.vel) > 0.4; t += 1.0 / 120) {
            double angle = std::atan2(-side * b.s.heading.y, b.s.heading.x), k = std::min(1.0, t / 0.3);
            edge += std::max(-0.0125, std::min(0.0125, (angle > 1.05 ? full : light) * k - edge));
            b.step({-side * lean * k, side > 0 ? edge : 0, side > 0 ? 0 : edge, angle < 1.25 ? -side : 0}, g, 1.0 / 120);
        }
        Stop r{b.s, t, std::atan2(std::fabs(b.s.heading.y), b.s.heading.x) * DEG, std::fabs(b.s.pos.y)}; return r; };
    { auto h = stop(1, 8, 0.25, 0.45, 0.3), t = stop(-1, 8, 0.25, 0.45, 0.3);
      CHECK(h.s.fall == Fall::None && h.t < 6 && h.turned > 60, "stop on the left edge: %s, %.1f s and %.0f m from 8 m/s, board %.0f degrees across", name(h.s.fall), h.t, h.s.pos.x, h.turned);
      CHECK(std::fabs(h.t - t.t) < 0.02 && t.s.fall == Fall::None, "stop on the right edge is its mirror");
      CHECK(h.drift < 0.5 * h.s.pos.x, "it skids down the line it was on instead of carving away (%.1f m sideways)", h.drift); }
    { auto a = stop(1, 8, 0.25, 0.3, 0.3), b = stop(1, 8, 0.25, 0.6, 0.4); CHECK(a.s.fall == Fall::None && b.s.fall == Fall::None && b.t < a.t, "more edge stops sooner: %.1f s against %.1f s", b.t, a.t); }
    for (double v : {5.0, 11.0}) { auto r = stop(1, v, 0.25, 0.45, 0.35); CHECK(r.s.fall == Fall::None && r.t < 15, "the same stop from %.0f m/s: %s, %.1f s", v, name(r.s.fall), r.t); }
    { auto r = stop(1, 8, 0.25, 1.0, 0); CHECK(r.s.fall != Fall::None, "same stop without leaning back: %s", name(r.s.fall)); }
    { auto turned = [](double lean, double edge, Surface what) {
          BoardSim b; Ground g = slope(8, what); b.reset({}, onPlane({1, 0, 0}, g.normal), 6 * ridePace);
          for (int i = 0; i < 120 && b.s.fall == Fall::None; ++i) b.step({-lean, edge, 0, -1}, g, 1.0 / 120);
          return std::atan2(-b.s.heading.y, b.s.heading.x) * DEG; };
      double alone = turned(0, 0, {}), leaning = turned(0.3, 0, {}), both = turned(0.3, 0.3, {}), metal = turned(0, 0, surfaces::metal);
      CHECK(alone < 6, "one second of twist alone turns the board %.0f degrees", alone);
      CHECK(leaning > alone && both > 50 && both > leaning, "with lean %.0f, with lean and edge %.0f", leaning, both);
      CHECK(metal > alone, "on slippery metal, twist alone gives %.0f", metal); }
    // Already sideways and flat: no speed limit is written anywhere, so the balance decides.
    auto sideways = [](double speed, double degrees, double secs, Surface what = {}) {
        BoardSim b; Ground g = slope(degrees, what); b.reset({}, {0, -1, 0}); b.s.vel = onPlane({speed * ridePace, 0, 0}, g.normal);
        struct R { State s; double t; } r{};
        for (; r.t < secs && b.s.fall == Fall::None; r.t += 1.0 / 120)
            b.step({0, 0, 0, std::max(-1.0, std::min(1.0, (std::atan2(-b.s.heading.y, b.s.heading.x) - 1.57) * 4))}, g, 1.0 / 120);
        r.s = b.s; return r; };
    for (double v : {1.0, 2.0}) { auto r = sideways(v, 8, 60); CHECK(r.s.fall == Fall::None && length(r.s.vel) > 0.5, "slow and sideways from %.0f m/s: still sliding after a minute at %.1f m/s", v, length(r.s.vel)); }
    { double last = 9; for (double v : {4.0, 5.0, 6.0, 8.0, 12.0}) { auto r = sideways(v, 8, 10); CHECK(r.s.fall == Fall::CaughtEdge && r.t < last, "sideways at %.0f m/s: %s, down in %.2f s", v, name(r.s.fall), r.t); last = r.t; } }
    { auto r = sideways(2, 22, 20); CHECK(r.s.fall == Fall::CaughtEdge, "slow and sideways on a steep hill speeds up until it goes: %s after %.1f s", name(r.s.fall), r.t); }
    { auto r = sideways(5, 8, 10, surfaces::powder), q = sideways(5, 8, 10); CHECK(r.s.fall == Fall::CaughtEdge && r.t < q.t, "powder piles up faster: %s after %.2f s", name(r.s.fall), r.t); }
    { auto r = sideways(5, 8, 3, surfaces::ice()); CHECK(r.s.fall == Fall::None, "ice, flat and sideways: %s for %.0f s, pile %.2f", name(r.s.fall), r.t, r.s.pile); }
    { auto r = sideways(5, 8, 3, surfaces::metal); CHECK(r.s.fall == Fall::None && r.s.pile == 0, "metal, flat and sideways: %s, pile %.2f", name(r.s.fall), r.s.pile); }
    { BoardSim b; Ground g = slope(8); b.reset({}, onPlane({1, 0, 0}, g.normal), 10 * ridePace);
      for (int i = 0; i < 480 && b.s.fall == Fall::None; ++i) b.step({0, 0, 0.3, i < 80 ? -1.0 : 0}, g, 1.0 / 120);
      CHECK(b.s.fall != Fall::None, "twisting against the wrong edge: %s", name(b.s.fall)); }
    { BoardSim b; Ground g = slope(8); b.reset({}, onPlane({1, 0, 0}, g.normal), 7 * ridePace); double most = 0;
      for (int i = 0; i < 240; ++i) { b.step({0.35, 0, 0.45}, g, 1.0 / 120); if (i > 60) most = std::max(most, b.s.skid); }
      CHECK(b.s.fall == Fall::None && most < 0.05, "a balanced carve never breaks loose (skid %.2f)", most); }
    { auto r = stop(1, 5, 1, 0.45, 0.35, surfaces::metal); CHECK(r.s.fall != Fall::None, "that stop on metal: %s after %.1f s", name(r.s.fall), r.t); }

    std::printf("\nSurfaces: the same inputs through the same equations\n");
    auto on = [](Surface what, double lean, double right, double secs, double speed = 6) {
        BoardSim b; Ground g = slope(12, what); b.reset({}, onPlane({1, 0, 0}, g.normal), speed * ridePace);
        double t = 0;
        for (; t < secs && b.s.fall == Fall::None; t += 1.0 / 120) b.step({lean, 0, right}, g, 1.0 / 120);
        struct R { BoardSim b; double t; } r{b, t}; return r; };
    { auto r = on(surfaces::metal, 0, 0, 3); CHECK(r.b.s.fall == Fall::None, "metal, flat base: %s after %.1f s", name(r.b.s.fall), r.t); }
    { auto r = on(surfaces::metal, 0.3, 0.4, 3); CHECK(r.b.s.fall == Fall::WashedOut && r.t < 1.2, "metal, a carve that works on snow: %s after %.1f s", name(r.b.s.fall), r.t); }
    { auto r = on(surfaces::groomed, 0.3, 0.4, 3); CHECK(r.b.s.fall == Fall::None, "groomed snow, that same carve: %s after %.1f s", name(r.b.s.fall), r.t); }
    { auto r = on(surfaces::metal, 0, 0.4, 3); CHECK(r.b.s.fall != Fall::None && r.t < 1.5, "metal, edge with no lean: %s after %.1f s", name(r.b.s.fall), r.t); }
    { auto r = on(surfaces::powder, 0.3, 0.4, 3); CHECK(r.b.s.fall == Fall::None, "powder, that same carve: %s", name(r.b.s.fall)); }
    { auto snow = on(surfaces::groomed, 0.8, 0.7, 3, 7), ice = on(surfaces::ice(), 0.8, 0.7, 3, 7);
      CHECK(snow.b.s.fall == Fall::None && ice.b.s.fall != Fall::None, "a firm carve holds on snow (%s) and lets go on ice (%s after %.1f s)", name(snow.b.s.fall), name(ice.b.s.fall), ice.t); }
    { BoardSim b; Ground g = slope(12, surfaces::ice()); b.reset({}, onPlane({1, 0, 0}, g.normal), 6 * ridePace);
      for (int i = 0; i < 360 && b.s.fall == Fall::None; ++i) b.step({b.s.balancedLean / 0.9, 0, 0.2}, g, 1.0 / 120);
      CHECK(b.s.fall == Fall::None, "ice, a light edge with lean to match: %s", name(b.s.fall)); }

    std::printf("\nLow at speed\n");
    {   // Hands that wander off the right lean and edge, and see what the ground asks for 0.2 s late, on a flat piece of snow at a steady speed. Falls a minute.
        const auto falls = [](double speed, double soaks) {
            double seconds = 0; int down = 0;
            for (unsigned ride = 0; ride < 60; ++ride) {
                std::mt19937 dice(ride); std::normal_distribution<double> any;
                BoardSim b; b.tune.lowSoaks = soaks; b.reset({}, {1, 0, 0}, speed * ridePace);
                const double lean = 0.45, edge = std::atan(std::tan(lean) * 9.81 * BoardSim::radius(b.tune, speed) / (speed * speed)), press = std::pow(edge / b.tune.maxEdge, 1 / b.tune.triggerCurve);
                b.s.lean = b.s.leanTarget = lean; b.s.edge = edge; b.s.braced = 1; b.s.low = lowAt(speed); b.s.sideUsual = b.tune.gravity * std::tan(lean);
                double stick = 0, foot = 0;
                std::array<double, 24> seen; seen.fill(lean);
                for (int i = 0; i < 3600 && b.s.fall == Fall::None; ++i, seconds += 1.0 / 120) {
                    stick += -stick / 40 + 0.063 * any(dice); foot += -foot / 40 + 0.063 * any(dice);
                    b.s.vel = b.s.vel * (speed * ridePace / length(b.s.vel));
                    const double late = std::exchange(seen[size_t(i % 24)], b.s.balancedLean);
                    b.step({std::max(-1.0, std::min(1.0, late / b.tune.maxLean + stick)), 0, std::max(0.0, std::min(1.0, press + foot))}, Ground{}, 1.0 / 120);
                }
                down += b.s.fall != Fall::None;
            }
            return down / seconds * 60;
        };
        const double slow = falls(8, 1), fast = falls(16, 1), stiff = falls(16, 0);
        CHECK(fast < 1.6 * slow && stiff > 1.5 * fast, "a carve at 16 m/s is about as hard as at 8: %.1f falls a minute against %.1f, and %.1f without getting low", fast, slow, stiff);
    }

    std::printf("\nQuick feet\n");
    { // A held carve, then everything thrown to the other side at once.
      auto across = [](double speed) {
          BoardSim b; const Ground g = slope(8); b.reset({}, onPlane({1, 0, 0}, g.normal), speed * ridePace);
          struct { double lean = 9, edge = 9; Fall fall = Fall::None; } r;
          for (int i = 0; i < 120; ++i) b.step({0.3 * std::min(1.0, i / 20.0), 0, 0.4 * std::min(1.0, i / 20.0)}, g, 1.0 / 120);
          const double lean = b.s.lean, edge = b.s.edge;
          for (int i = 1; i <= 180; ++i) {
              const double hand = std::max(-1.0, 1 - i / 7.0);  // thumbs take about an eighth of a second
              b.step({0.3 * hand, std::max(0.0, -hand) * 0.4, std::max(0.0, hand) * 0.4}, g, 1.0 / 120);
              if (r.lean > 8 && b.s.lean < -0.85 * lean) r.lean = i / 120.0;
              if (r.edge > 8 && b.s.edge < -0.85 * edge) r.edge = i / 120.0;
          }
          r.fall = b.s.fall; return r; };
      for (double v : {6.0, 9.0}) { auto r = across(v); CHECK(r.fall == Fall::None && r.lean < 0.6 && r.edge < 0.25, "from one edge to the other at %.0f m/s: feet %.2f s, body %.2f s, %s", v, r.edge, r.lean, name(r.fall)); } }
    { // A flat board, a full twist for 0.3 s, with the weight in different places.
      auto flick = [](double feet) {
          BoardSim b; const Ground g = slope(8); b.reset({}, onPlane({1, 0, 0}, g.normal), 6 * ridePace);
          for (int i = 0; i < 60; ++i) b.step({0, 0, 0, 0, 0, false, feet}, g, 1.0 / 120);
          for (int i = 0; i < 36; ++i) b.step({0, 0, 0, 1, 0, false, feet}, g, 1.0 / 120);
          return std::fabs(std::atan2(b.s.heading.y, b.s.heading.x)) * DEG; };
      const double front = flick(1), half = flick(0.5), even = flick(0), back = flick(-1);
      CHECK(front > 30 && half > 5 && half < front && even < 5 && back <= even, "a twist swings the tail %.0f degrees over the front foot, %.0f half way there, %.0f evenly weighted, %.0f over the back foot", front, half, even, back); }
    { // On an edge, where a twist works anyway, weight at the back takes some of it away.
      auto turned = [](double feet) {
          BoardSim b; const Ground g = slope(8); b.reset({}, onPlane({1, 0, 0}, g.normal), 6 * ridePace);
          for (int i = 0; i < 60; ++i) b.step({0, 0, 0, 0, 0, false, feet}, g, 1.0 / 120);
          for (int i = 0; i < 48; ++i) b.step({0.25, 0, 0.35, 1, 0, false, feet}, g, 1.0 / 120);
          return std::fabs(std::atan2(b.s.heading.y, b.s.heading.x)) * DEG; };
      const double even = turned(0), back = turned(-1);
      CHECK(back < 0.8 * even, "on an edge a twist turns %.0f degrees, and %.0f with the weight back", even, back); }
    { // Ripples three metres long and four centimetres high.
      auto shake = [](double feet) {
          BoardSim b; double sum = 0, squares = 0; int n = 0;
          b.reset({}, {std::cos(8 / DEG), 0, -std::sin(8 / DEG)}, 7);
          for (int i = 0; i < 480 && b.s.fall == Fall::None; ++i) {
              const double x = b.s.pos.x, dz = -std::tan(8 / DEG) + 0.04 * std::cos(2.1 * x), k = 1 / std::sqrt(1 + dz * dz);
              b.step({0, 0, 0, 0, 0, false, feet}, {{-dz * k, 0, k}, {x, 0, -std::tan(8 / DEG) * x + 0.04 / 2.1 * std::sin(2.1 * x)}, surfaces::groomed}, 1.0 / 120);
              if (i > 90) sum += b.s.load, squares += b.s.load * b.s.load, ++n;
          }
          return std::sqrt(squares / n - sum / n * sum / n) / 9.81; };
      const double even = shake(0), back = shake(-1);
      CHECK(back < 0.7 * even, "bumps shake the rider %.2f g, and %.2f g with the weight back", even, back); }

    { // Dropping in, the body thrown forward: a deck, a rounded lip, a wall of 65 degrees and a curve back to nearly flat.
      auto drop = [](double feet) {
          std::vector<Ground> snow;
          double tilt = 0.05; Vec3 at{};
          auto bend = [&](double metres, double to) {
              const int n = int(metres / 0.02); const double from = tilt;
              for (int i = 1; i <= n; ++i) { tilt = from + (to - from) * i / n; at = at + Vec3{std::cos(tilt), 0, -std::sin(tilt)} * 0.02; snow.push_back({{std::sin(tilt), 0, std::cos(tilt)}, at, surfaces::groomed}); } };
          const double wall = 65 / DEG;
          bend(4, 0.05); bend(0.6 * wall, wall); bend(0.3, wall); bend(4 * wall, 0.1); bend(30, 0.1);
          BoardSim b; b.reset(snow[0].point, {std::cos(0.05), 0, -std::sin(0.05)}, 3);
          double worst = 0;
          for (int i = 0; i < 600 && b.s.fall == Fall::None; ++i) {
              const auto under = std::lower_bound(snow.begin(), snow.end() - 1, b.s.pos.x, [](const Ground& g, double x) { return g.point.x < x; });
              const double on = b.s.pos.x > 2.5 && b.s.pos.x < 8;
              b.step({0, 0, 0, 0, on, false, feet * on}, *under, 1.0 / 120);
              worst = std::max(worst, b.s.foreStrain);
          }
          return std::make_pair(b.s.fall, worst); };
      const auto even = drop(0), up = drop(-1);
      CHECK(up.first == Fall::None && up.second < even.second, "dropping in with the body forward and the front foot pulled up: %s, strain %.2f. With the feet even: %s, %.2f", name(up.first), up.second, name(even.first), even.second); }

    std::printf("\nForward and back, and deep snow\n");
    // A second on groomed snow, then soft snow that gets deep over ten metres, on a rolling slope.
    struct Dip { State s; double t, warned, sank; };
    auto deep = [](double degrees, double depth, double speed, auto fore, double secs = 20) {
        BoardSim b; const double a = degrees / DEG; b.reset({}, {std::cos(a), 0, -std::sin(a)}, speed * ridePace);
        Dip r{b.s, 0, -1, 0}; double from = -1;
        for (; r.t < secs && b.s.fall == Fall::None; r.t += 1.0 / 120) {
            if (r.t > 1 && from < 0) from = b.s.pos.x;
            const double x = b.s.pos.x, d = from < 0 ? 0 : std::min(1.0, (x - from) / 10) * depth;
            const double z = -std::tan(a) * x + 0.09 * std::sin(0.55 * x) + 0.054 * std::sin(0.72 * x + 1), dz = -std::tan(a) + 0.05 * std::cos(0.55 * x) + 0.039 * std::cos(0.72 * x + 1);
            const double k = 1 / std::sqrt(1 + dz * dz);
            const Surface snow = mix(surfaces::groomed, surfaces::deep, d / surfaces::deep.depth);
            b.step({0, 0, 0, 0, fore(b.s, snow)}, {{-dz * k, 0, k}, {x, 0, z}, snow}, 1.0 / 120);
            if (r.warned < 0 && b.s.buried * length(b.s.vel) > 0.25) r.warned = r.t;
            r.sank = std::max(r.sank, b.s.sink);
        }
        r.s = b.s; return r; };
    auto held = [](double fore) { return [=](const State&, const Surface&) { return fore; }; };
    { auto r = deep(15, 0.45, 7, held(0)); CHECK(r.s.fall == Fall::OverNose && r.warned > 0 && r.t - r.warned > 0.8, "standing centred into deep snow: %s, %.1f s after it was first felt", name(r.s.fall), r.t - r.warned); }
    { auto r = deep(15, 0.45, 7, held(0.4)), q = deep(15, 0.45, 7, held(0)); CHECK(r.s.fall == Fall::OverNose && r.t < q.t, "leaning forward goes under sooner: %s", name(r.s.fall)); }
    { int up = 0, all = 0; for (double a : {12., 15., 18., 22.}) for (double v : {4., 7., 10., 13.}) { const auto r = deep(a, 0.45, v, foreFor); up += r.s.fall == Fall::None; ++all; }
      CHECK(up == all, "sitting back floats on 12 to 22 degrees from 4 to 13 m/s: %d of %d", up, all); }
    { auto r = deep(15, 0.45, 12, held(-0.5)); CHECK(r.s.sink < 0.15 && r.sank > r.s.sink, "with speed the board planes: %.2f m deep at %.0f m/s", r.s.sink, length(r.s.vel)); }
    { auto r = deep(5, 0.45, 2.5, held(0)); CHECK(r.s.fall == Fall::None && length(r.s.vel) < 1 && r.s.buried > 0, "slow and centred it only wades to a stop: %s, nose %.2f m under", name(r.s.fall), r.s.buried); }
    { const auto firm = deep(6, 0, 5, held(0)), soft = deep(6, 0.2, 5, held(0)); CHECK(length(soft.s.vel) > 0.6 * length(firm.s.vel), "medium snow does not stall a rider on 6 degrees: %.1f against %.1f m/s", length(soft.s.vel), length(firm.s.vel)); }
    { auto a = deep(15, 0.3, 10, held(-0.3)), b = deep(15, 0.3, 10, held(-1)); CHECK(length(b.s.vel) < 0.9 * length(a.s.vel), "too far back is a brake: %.1f against %.1f m/s", length(b.s.vel), length(a.s.vel)); }
    { auto r = deep(15, 0.12, 7, held(0)); CHECK(r.s.fall == Fall::None, "a dusting does not need any of it: %s", name(r.s.fall)); }
    { BoardSim a, b; Ground g = slope(15, surfaces::deep); const Vec3 down = onPlane({1, 0, 0}, g.normal); a.reset({}, down, 7); b.reset({}, down * -1, -7);
      for (int i = 0; i < 100; ++i) { a.step({0, 0, 0, 0, -0.3}, g, 1.0 / 120); b.step({0, 0, 0, 0, -0.3}, g, 1.0 / 120); }
      CHECK(a.s.fall == Fall::None && b.s.travel < 0 && std::fabs(a.s.pos.x - b.s.pos.x) < 1e-6 && std::fabs(a.s.trim + b.s.trim) < 1e-9, "switch: the tail leads and does what the nose did"); }
    for (double fore : {-1.0, 1.0}) { bool up = true; double strain = 0; for (double v : {4., 9., 15.}) { auto r = deep(12, 0, v, held(fore)); up = up && r.s.fall == Fall::None; strain = std::max(strain, r.s.foreStrain); }
      CHECK(up, "all the way %s on groomed snow: stays up, strain %.2f", fore < 0 ? "back" : "forward", strain); }

    std::printf("\nLanding\n");
    // Dropped onto a 14 degree slope: how hard, how long until it is hardest, how deep, and how light after.
    struct Landing { State s; double peak, after, sank, light; };
    auto drop = [](double depth, double high, double speed) {
        BoardSim b; const double a = 14 / DEG; const Surface snow = mix(surfaces::groomed, surfaces::deep, depth / surfaces::deep.depth);
        b.reset({0, 0, high}, {std::cos(a), 0, -std::sin(a)}, speed * ridePace); b.s.airborne = true;
        Landing r{b.s, 0, 0, 0, 9}; double down = -1;
        for (double t = 0; t < 4 && b.s.fall == Fall::None; t += 1.0 / 120) {
            b.step({0, 0, 0, 0, foreFor(b.s, snow)}, {{std::sin(a), 0, std::cos(a)}, {b.s.pos.x, 0, -std::tan(a) * b.s.pos.x}, snow}, 1.0 / 120);
            if (b.s.airborne) continue;
            if (down < 0) down = t;
            const double load = b.s.load / b.tune.gravity;
            if (load > r.peak) { r.peak = load; r.after = t - down; r.light = 9; }
            r.light = std::min(r.light, load); r.sank = std::max(r.sank, b.s.sink);
        }
        r.s = b.s; return r; };
    { const auto hard = drop(0, 0.5, 6), some = drop(0.2, 0.5, 6), lots = drop(0.45, 0.5, 6);
      CHECK(hard.peak > some.peak && some.peak > lots.peak && some.after > hard.after + 0.05, "half a metre onto packed, medium and deep snow: %.1f, %.1f and %.1f g, hardest after %.2f, %.2f and %.2f s", hard.peak, some.peak, lots.peak, hard.after, some.after, lots.after);
      CHECK(hard.light > 0.95 && some.light < 0.85 && some.sank > 1.8 * some.s.sink, "medium snow lifts the rider back up: %.2f m deep, then %.2f g, then rides %.2f m deep", some.sank, some.light, some.s.sink); }
    { const auto a = drop(0.2, 0.15, 6); CHECK(a.sank > a.s.sink + 0.03 && a.light < 0.95, "even a 15 cm drop has some give: %.2f m deep, settling at %.2f", a.sank, a.s.sink); }
    { const auto hard = drop(0, 6, 6), dust = drop(0.05, 6, 6), lots = drop(0.45, 6, 6), low = drop(0, 2.5, 6); CHECK(hard.s.fall == Fall::Crumpled && dust.s.fall == Fall::Crumpled && lots.s.fall == Fall::None, "six metres down: packed %s, a dusting %s, deep %s at %.1f g", name(hard.s.fall), name(dust.s.fall), name(lots.s.fall), lots.peak);
      CHECK(low.s.fall == Fall::None, "and the legs hold two and a half onto packed, %.1f g", low.peak); }

    std::printf("\nCourses\n");
    struct Trip { State s; double t, air; int jumps; bool metal; };
    auto ride = [](CourseId id, double y, double speed, auto pilot, double untilX, double x0 = 0) {
        Course c(id); BoardSim b; Ground g = c.sample(x0, y);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * ridePace);
        Trip r{b.s, 0, 0, 0, false}; bool was = false;
        for (; r.t < 90 && b.s.pos.x < untilX && b.s.fall == Fall::None; r.t += 1.0 / 120) {
            g = c.sample(b.s.pos.x, b.s.pos.y);
            r.metal |= g.surface.hold == 0;
            b.step(pilot(b.s, c), g, 1.0 / 120);
            if (b.s.airborne) r.air = std::max(r.air, b.s.airTime);
            if (b.s.airborne && !was) ++r.jumps;
            was = b.s.airborne;
        }
        r.s = b.s; return r; };
    auto still = [](const State&, const Course&) { return Input{}; };
    { auto r = ride(CourseId::Park, -6, 5, still, 60, 30); CHECK(r.s.fall == Fall::None && r.metal, "straight over the first box and off the end: %s", name(r.s.fall)); }
    { auto r = ride(CourseId::Park, -6, 5, [](const State& s, const Course&) { return s.pos.x > 45.5 ? Input{0.3, 0, 0.4} : Input{}; }, 60, 30);
      CHECK(r.s.fall != Fall::None, "carving on the first box: %s at x = %.1f", name(r.s.fall), r.s.pos.x); }
    { auto r = ride(CourseId::Park, 6, 8, still, 75, 30); CHECK(r.s.fall == Fall::None && r.air > 0.25, "first jump: %.2f s of air, %s", r.air, name(r.s.fall)); }
    { auto r = ride(CourseId::Park, 6, 10, still, 310, 230); CHECK(r.s.fall == Fall::None && r.air > 0.5 / ridePace, "biggest jump: %.2f s of air, %s", r.air, name(r.s.fall)); }
    { auto r = ride(CourseId::Park, 6, 10, [](const State& s, const Course&) { return s.airborne ? Input{0, 0, 0.6} : Input{}; }, 300, 230); std::printf("info  landing the biggest jump on an edge: %s\n", name(r.s.fall)); }
    // How long a jump lasts, in seconds on the clock, for a rider who lets the board run from the top. By the designer's
    // measure, 0.5 to 1.5 is small, up to 2.25 medium, and up to 3.25 big.
    const auto airs = [](CourseId id, double y, double lip, double speed, bool hop) {
        const Course c(id); BoardSim b; const Ground g = c.sample(lip - 18, y);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * ridePace);
        struct { double air = 0, most = 0, off = 0; Fall fall = Fall::None; bool down = false; } r;
        for (double t = 0, after = 0; t < 8 && after < 0.7 && b.s.fall == Fall::None; t += 1.0 / 120) {
            Input in; in.jump = hop && b.s.pos.x > lip - 12 && b.s.pos.x < lip - 0.13 * length(b.s.vel);
            const bool was = b.s.airborne;
            if (!was && !r.down) r.off = length(b.s.vel);
            b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, 1.0 / 120);
            if (was && !b.s.airborne && b.s.pos.x > lip && b.s.airTime > 0.2) { r.down = true; r.air = std::max(r.air, b.s.airTime); }
            if (r.down) { after += 1.0 / 120; r.most = std::max(r.most, b.s.load / b.tune.gravity); }
        }
        r.fall = b.s.fall;
        return r;
    };
    struct Want { CourseId id; double y, lip, from, to; };
    for (const Want& w : {Want{CourseId::Park, 6, 50, 0.5, 1}, {CourseId::Park, 6, 115, 0.9, 1.3}, {CourseId::Park, 6, 184, 1.1, 1.5}, {CourseId::Park, 6, 270, 1.5, 2.25},
                          {CourseId::BigPark, 8, 67, 1.5, 2.25}, {CourseId::BigPark, 8, 187, 1.5, 2.25}, {CourseId::BigPark, 8, 357, 2.25, 3.25}}) {
        const Course c(w.id); BoardSim b; const Ground g = c.start(); b.reset(c.sample(0, w.y).point, onPlane({1, 0, 0}, g.normal), 2);
        PilotOptions o; o.lane = [&](double) { return w.y; };
        board::Pilot pilot(c, skills::noBrakes, 1, o);
        double run = 0;
        for (double t = 0; t < 60 && b.s.fall == Fall::None && b.s.pos.x < w.lip - 18; t += 1.0 / 120) { b.step(pilot(b.s, 1.0 / 120), c.sample(b.s.pos.x, b.s.pos.y), c, 1.0 / 120); run = length(b.s.vel) / ridePace; }
        // At one speed in twenty or so the board comes off the snow a moment before the lip and flies less far, so it is the middle one of three.
        auto near = {airs(w.id, w.y, w.lip, run - 0.1, false), airs(w.id, w.y, w.lip, run, false), airs(w.id, w.y, w.lip, run + 0.1, false)};
        std::vector<std::decay_t<decltype(*near.begin())>> three(near);
        std::sort(three.begin(), three.end(), [](const auto& l, const auto& r) { return l.air < r.air; });
        const auto a = three[1], h = airs(w.id, w.y, w.lip, run, true), slow = airs(w.id, w.y, w.lip, 0.75 * run, false);
        CHECK(a.air >= w.from && a.air <= w.to && a.fall == Fall::None && h.fall == Fall::None && slow.fall == Fall::None, "%s, the jump at %.0f m: %.2f s of air at %.0f km/h, landing at %.1f g; with a hop %.2f s and %.1f g; a quarter slower %.2f s and %.1f g",
              levelOf(w.id).name, w.lip, a.air, a.off * 3.6, a.most, h.air, h.most, slow.air, slow.most);
    }
    { const auto r = airs(CourseId::BigPark, 8, 187, 26, false); CHECK(r.fall != Fall::None, "far too fast over the second one, past its landing: %s", name(r.fall)); }
    for (double lip : {174.0, 316.0}) { bool all = true; for (double v = 9; v <= 14; v += 1) { const auto r = ride(CourseId::BigPark, -10, v, still, lip + 30, lip - 10); all = all && r.s.fall == Fall::None && r.metal && r.air > 0.2; }
        CHECK(all, "big park, the kicker at %.0f m from 9 to 14 m/s: onto the box and off its end", lip); }
    { Course c(CourseId::BigPark); double steep = 0; for (double y = 3; y < 9; y += 0.05) steep = std::max(steep, std::atan((c.hill(672, y + 0.01) - c.hill(672, y)) / 0.01) * 57.3);
      CHECK(steep > 80 && steep < 87 && c.hill(672, 10) - c.hill(672, 0) > 4.2, "the pipe's walls: %.1f m high, %.0f degrees at the top", c.hill(672, 10) - c.hill(672, 0), steep); }
    { Course c(CourseId::TreeRun); const Feature* tree = nullptr; for (auto& f : c.features) if (f.kind == Feature::Trunk && std::fabs(f.y0 - c.trackCentre(f.x0)) > 12) { tree = &f; break; }  // out in the woods, where no bank of the track turns the board away
      double tx = (tree->x0 + tree->x1) / 2, ty = (tree->y0 + tree->y1) / 2; BoardSim b; Ground g = c.sample(tx - 6, ty); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 7 * ridePace);
      for (int i = 0; i < 480; ++i) b.step({}, c.sample(b.s.pos.x, b.s.pos.y), 1.0 / 120);
      CHECK(b.s.fall == Fall::Collided && c.sample(b.s.pos.x, b.s.pos.y).point.z < c.hill(b.s.pos.x, b.s.pos.y) + 1, "riding into a tree: %s, and does not end up on top of it", name(b.s.fall)); }
    { Course c(CourseId::TreeRun); int slides = 0, through = 0; double nose = 0;
      for (const Feature& tree : c.features) {
          if (tree.kind != Feature::Trunk || tree.x0 < 15) continue;
          for (double off : {0.0, -0.45, 0.45}) {
              const Ground start = c.sample(tree.x0 - 5, (tree.y0 + tree.y1) / 2 + off);
              BoardSim up, down; up.reset(start.point, onPlane({1, 0, 0}, start.normal), 9); down.reset(start.point, onPlane({1, 0, 0}, start.normal), 9);
              if (off == 0) {
                  double most = 0;
                  for (int i = 0; i < 120 && up.s.fall == Fall::None; ++i) { up.step({}, c.sample(up.s.pos.x, up.s.pos.y), c, 1.0 / 120); most = std::max(most, up.s.pos.x); }
                  if (up.s.fall == Fall::Collided && std::fabs(up.s.pos.y - start.point.y) < 0.15) nose = std::max(nose, most + up.tune.noseReach - tree.x0);
              }
              down.s.fall = Fall::WashedOut; bool in = false;
              for (int i = 0; i < 480; ++i) {
                  down.step({}, c.sample(down.s.pos.x, down.s.pos.y), c, 1.0 / 120);
                  const double dx = std::max({tree.x0 - down.s.pos.x, 0.0, down.s.pos.x - tree.x1}), dy = std::max({tree.y0 - down.s.pos.y, 0.0, down.s.pos.y - tree.y1});
                  in |= std::hypot(dx, dy) < 0.2;
              }
              ++slides; through += in;
          } }
      CHECK(nose < 0.1, "the nose stops at the bark of a tree, not inside it: %.2f m in at most", nose);
      CHECK(through < slides / 50, "a fallen rider does not slide through trees: %d of %d", through, slides); }
    { Course c(CourseId::Powder); BoardSim b; const Ground start = c.sample(66, 0); b.reset(start.point, onPlane({1, 0, 0}, start.normal), 7); double most = 0;
      while (b.s.pos.x < 79 && b.s.fall == Fall::None) { const double was = b.s.sink; b.step({0, 0, 0, 0, -0.35}, c.sample(b.s.pos.x, b.s.pos.y), c, 1.0 / 120); most = std::max(most, std::fabs(b.s.sink - was)); }
      CHECK(b.s.pos.x >= 79 && most < 0.02, "a sunk board runs onto a soft lip without a jump: %.1f cm in a step at most", most * 100); }
    // Rides on key taps like the page: 0.1 a tap, easing back, with 0.15 s to react. Sees only
    // what a player sees: the line ahead, the trees and the balance marker. Never brakes.
    struct Key {
        double v = 0; int wait = 0;
        void step(double want) {
            if (wait > 0) --wait;
            const double e = want - v, toward = want < 0 ? -1 : 1;
            const int d = e * toward > 0.05 ? int(toward) : e * toward < -0.09 ? -int(toward) : 0;
            if (d && !wait) { v = std::max(-1.0, std::min(1.0, v + d * (std::fabs(e) > 0.35 ? 0.22 : 0.1))); wait = 17; }
            else v *= std::exp(-1.2 / 120);
        } };
    auto tapped = [](CourseId id, double cap, double gain, double look, double y0) {
        Course c(id); BoardSim b; Ground g = c.sample(0, y0); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 2 * ridePace);
        Key lean, feet; State seen[19]; for (auto& s : seen) s = b.s;
        double target = 0;
        for (int i = 0; i < 120 * 120 && b.s.pos.x < c.length && b.s.fall == Fall::None; ++i) {
            seen[i % 19] = b.s; const State& s = seen[(i + 1) % 19];
            const double x = s.pos.x, y = s.pos.y, drift = s.heading.y / std::max(0.2, s.heading.x);
            if (id == CourseId::BoarderCross) target = c.trackCentre(x + look);
            else if (id == CourseId::Park) target = 6;  // the jumps
            else if (id == CourseId::BunnyHill) target = int(x / 25) % 2 ? 3 : -3;
            const double w = std::max(-cap, std::min(cap, (target - y - look * drift) * gain)) * (c.iceAt(x, 0) > 0 ? 0.6 : 1);
            const double edge = std::pow(std::fabs(w), 1.3) * 1.05, v = length(s.vel);
            const double pull = std::min(v * v * std::tan(edge) / 9 / 9.81, 1.7 * std::sin(edge) + 0.1);
            lean.step((0.5 * std::copysign(std::atan(pull), w) + 0.5 * s.balancedLean) / 0.9);
            feet.step(w);
            b.step({lean.v, std::max(0.0, -feet.v), std::max(0.0, feet.v)}, c.sample(b.s.pos.x, b.s.pos.y), 1.0 / 120);
        }
        return b.s.pos.x >= c.length; };
    { const char* names[] = {"bunny hill", "park", "tree run", "boarder cross"};
      for (int id : {0, 1}) { int done = 0, tries = 0;  // the Tree Run is meant to need brakes: off its packed line is deep powder, and then trees. Boarder Cross is meant to need an edge that somebody tapping keys at it never sets: nobody is to sail through
          for (double cap : {0.3, 0.4, 0.5}) for (double gain : {0.06, 0.09, 0.12}) for (double look : {6.0, 8.0, 10.0}) for (double y0 : {-1.0, 1.0}) { done += tapped(CourseId(id), cap, gain, look, y0); ++tries; }
          CHECK(done > 0, "%s can be ridden on key taps: %d of %d riding styles finish without braking", names[id], done, tries); } }
    {
      // The first wall comes at 97 m and throws whoever does nothing.
      for (double y : {-6.0, 0.0, 6.0}) { auto idle = ride(CourseId::BoarderCross, y, 2, still, 400); CHECK(idle.s.fall != Fall::None && idle.s.pos.x < 150, "boarder cross with no inputs from y = %.0f: %s at x = %.0f", y, name(idle.s.fall), idle.s.pos.x); }
      auto q = ride(CourseId::BunnyHill, 0, 2, still, 400); CHECK(q.s.fall == Fall::None && q.jumps == 0, "bunny hill straight run: %s, %d hops", name(q.s.fall), q.jumps); }
    { int hits = 0, clear = 0; for (double y = -30; y <= 30; y += 5) { auto r = ride(CourseId::TreeRun, y, 2, still, 400); (r.s.fall == Fall::Collided ? hits : clear)++; } std::printf("info  tree run, straight down 13 lines: %d hit something, %d other\n", hits, clear); }

    std::printf("\nLevels\n");
    // The big park has sharp edges on purpose, along the top of its pipe, and run-ups that climb.
    // The wall to be blown open and the cliff behind it are walls on purpose too. The snow on the left of Sidewinder's face is
    // rough, and beside its top the ground drops off a cliff. The carved tracks have edges of a few millimetres.
    for (const Level& level : someLevels()) {
        Course c(level.id);
        for (size_t i = 0; i < c.charges().size(); ++i) if (c.charges()[i].lid > 0) c.blow(i);  // the way into a cavern is ridden once its lid has fallen in
        double kink = 0, step = 0; bool in = true;
        for (double x = 0; x < c.length + 100; x += 0.25) for (double y : {-20.0, -6.0, 0.0, 3.0, 15.0}) {
            if (c.kicker() > 0 && x > c.kicker() - 0.05 && x < c.kicker() + 0.8) continue;  // its lip is sharp on purpose, and the snow steps down behind it
            if (std::any_of(c.ways().begin(), c.ways().end(), [x](const Way& w) { return w.kicker > 0 && x > w.kicker - 0.05 && x < w.kicker + 0.8; })) continue;
            const auto near = [x](const Piece& p) { return x > p.at - 0.05 && x < p.at + 0.8; };
            if (std::any_of(c.pieces().begin(), c.pieces().end(), near) || std::any_of(c.ways().begin(), c.ways().end(), [&](const Way& w) { return std::any_of(w.pieces.begin(), w.pieces.end(), near); })) continue;
            if (std::any_of(c.features.begin(), c.features.end(), [&](const Feature& f) { return f.kind == Feature::Trunk && std::hypot((f.x0 + f.x1) / 2 - x, (f.y0 + f.y1) / 2 - y) < 3; })) continue;  // the well round a trunk is steep, with a point in the middle
            const auto small = [&](double px, double py) { return std::any_of(c.bits().begin(), c.bits().end(), [&](const Bit& b) { return b.covers(px, py, 0.2); }); };
            if (small(x, y)) continue;  // rocks and lips are sharp on purpose; test_bits rides over them
            const double e = 0.01, a = c.hill(x - e, y), b = c.hill(x, y), d = c.hill(x + e, y);
            if (c.inRiver(x, y, 1)) continue;  // cut into the hill on purpose; test_river looks at it
            if (c.cavern().any() && x > c.cavern().x0 && x < c.cavern().x2 && std::fabs(y - c.trackCentre(x)) > c.trackHalf(x) - 1) continue;  // the rock walls of a cavern
            const bool cliff = std::any_of(c.ledges().begin(), c.ledges().end(), [x](const Ledge& l) { return x > l.x - l.turns - 4.5 && x < l.x + 4.5; });
            if (std::any_of(c.notches().begin(), c.notches().end(), [x](const Notch& n) { return x > n.x - 1 && x < n.x + n.gap + 1; })) continue;  // cut out on purpose; test_lost looks at them
            if (std::any_of(c.cracks().begin(), c.cracks().end(), [&](const Crack& k) { return c.cracked(k, x - 0.7, y) + c.cracked(k, x, y) + c.cracked(k, x + 0.7, y) > 0; })) continue;  // the same
            if (std::any_of(c.pillows().begin(), c.pillows().end(), [&](const Pillow& p) { return p.at(x - 0.1, y) > 0 || p.at(x + 0.1, y) > 0; })) continue;  // they drop off on purpose; test_pillows rides them
            if (std::any_of(c.heaves().begin(), c.heaves().end(), [x](const Heave& h) { return h.sharp && x > h.up.first() - 1 && x < h.up.last() + 1; })) continue;  // a kicker and its landing, which have edges; test_once_more looks at them
            if (std::any_of(c.jumps().begin(), c.jumps().end(), [&](const FlowJump& j) { return j.shape.steep > 2 && j.past(x, y) > -0.1 && j.past(x, y) < j.shape.back() + 0.1; })) continue;  // the face of a hard drop: an edge on purpose, a metre long
            const auto falls = [&](const Brink& b) { const double out = b.side * (y - c.trackCentre(x)) - c.trackHalf(x) - b.off; return b.share(x) > 0 && out > -1 && (b.lost || out < b.face + 1); };
            if (cliff || std::any_of(c.brinks().begin(), c.brinks().end(), falls)) continue;  // where the run bends, its open edge crosses this line
            const auto lip = [&](const Heave& h) { const double w = h.wall(x), half = c.fold.half(), out = (y - c.trackCentre(x)) * (w < 0 ? -1 : 1); return w != 0 && out > half - Heave::wallFace - 0.3 && out < half + 0.3; };
            if (std::any_of(c.heaves().begin(), c.heaves().end(), lip)) continue;  // the straight face of a wall, and its lip
            const bool wall = level.id == CourseId::Blasting && (std::fabs(x - 890) < 6 || std::fabs(x - 962) < 3);  // the one to be blown open, and the cliff
            step = std::max(step, std::fabs(d - a) / (2 * e) / (wall ? 10 : 1)); kink = std::max(kink, std::fabs(a + d - 2 * b) / (e * e));
        }
        for (const Feature& f : c.features) in = in && f.x0 >= 0 && f.y0 > -c.halfWidth && f.y1 < c.halfWidth;
        bool named = !c.sections.empty() && c.sections[0].x == 0;
        for (size_t i = 1; i < c.sections.size(); ++i) named = named && c.sections[i].x > c.sections[i - 1].x && c.sections[i].x < c.length;
        const bool jumps = level.id == CourseId::Park || level.id == CourseId::BigPark || level.id == CourseId::BigParkTwo || level.id == CourseId::ParkAvenue || level.id == CourseId::BoarderCross || level.id == CourseId::FrozenRiver || level.id == CourseId::Blasting || level.id == CourseId::GoatPath || level.id == CourseId::Knuckles || level.id == CourseId::Keyhole || level.id == CourseId::HighWire;  // sharp lips on purpose, and a lip is uphill
        // Boarder Cross is that steep only 20 m and more beside its line, where the hill falls away under a landing that goes across it.
        CHECK(kink < (jumps || level.id == CourseId::LongWay || level.id == CourseId::TreeRun ? 60 : level.id == CourseId::Sidewinder ? 8 : 2.5) && step < (level.id == CourseId::Keyhole || level.id == CourseId::Sidewinder || level.id == CourseId::Powder || level.id == CourseId::LongWay ? 1.8 : level.id == CourseId::BoarderCross ? 3.0 : 1.2) && in && named && c.official() != c.dyes.empty() && c.surfaceAt(0, c.startY).hold > 0.5, "%s: smooth snow (sharpest bend %.2f per m, steepest %.2f), everything inside, sections in order", level.name, kink, step);
        if (c.mountain) continue;
        int behind = 0;
        for (const Feature& f : c.features) behind += f.x1 > c.length && std::fabs((f.y0 + f.y1) / 2 - c.trackCentre(c.length)) < 12;
        // First Chair ends at a tree, where its mission stops everybody. Where its ground leans over the other way it lies level for a moment.
        CHECK(behind == (level.id == CourseId::OldTracks ? 1 : 0), "%s: %d things to hit past the finish", level.name, behind);
        int stuck = 0;  // where a rider at rest on the line could never start again. In the hollows of a tree run they push along with the back foot
        for (double x = 1; x < c.length; x += 1) if ((c.kicker() <= 0 || x < c.kicker() - 12 || x > c.kicker()) && std::none_of(c.pieces().begin(), c.pieces().end(), [x](const Piece& p) { return x > p.at - 9 && x < p.at + 32; })) for (double across = -0.8; across < 0.9; across += 0.2) {
            if (c.kicker() > 0 && std::fabs(across) > 0.5) continue;  // on the banks a rider slides back into the track
            if (level.id == CourseId::LostLine && c.trackHalf(x) < 7 && std::fabs(across) > 0.5) continue;  // the same all the way down
            if ((level.id == CourseId::LostLine && x > 688 && x < 773) || (level.id == CourseId::Runout && ((x > 175 && x < 212) || x > 1784)) || (level.id == CourseId::NightTrail && x > 2225)) continue;  // where the mission stops: the clearing, and the end
            if (std::any_of(c.heaves().begin(), c.heaves().end(), [x](const Heave& h) { return h.sharp && x > h.up.first() - 2 && x < h.up.last(); })) continue;  // the same on a kicker that has come up: they push on over it
            const Ground g = c.sample(x, c.trackCentre(x) + across * std::min(20.0, c.trackHalf(x)));
            if (std::any_of(c.jumps().begin(), c.jumps().end(), [&](const FlowJump& j) { const double past = j.past(x, g.point.y); return past > -j.shape.run - 2 && past < 26 && std::fabs(j.off(x, g.point.y)) < j.half + 4; })) continue;  // on the way up a small jump they push
            if (std::any_of(c.bits().begin(), c.bits().end(), [&](const Bit& b) { return b.covers(g.point.x, g.point.y); })) continue;  // test_bits looks whether anybody is left standing there
            stuck += c.featureAt(g.point.x, g.point.y) < 0 && std::hypot(g.normal.x, g.normal.y) < 1.25 * g.surface.glide * g.normal.z;
        }
        CHECK(stuck <= (level.id == CourseId::Park || level.id == CourseId::BigParkTwo ? 30 : level.id == CourseId::ParkAvenue ? 50  /* beside its spines and pipes; test_push gets going from there */ : level.id == CourseId::BoarderCross ? 35 : jumps ? 20 : level.id == CourseId::TreeRun ? 20 : level.id == CourseId::LostLine ? 45 : level.id == CourseId::OldTracks ? 8 : 0), "%s: %d flat spots on the line", level.name, stuck);
        const double y = c.trackCentre(c.length), climb = c.hill(c.length + 95, y) - c.hill(c.length + 45, y);
        CHECK(climb > 2, "%s: levels off after the finish and climbs %.1f m", level.name, climb);
    }

    std::printf("\nKnown rides, also checked inside Unreal\n");
    for (const Ride& r : rides) { const auto b = play(r); const double off = std::hypot(b.s.pos.x - r.endX, b.s.pos.y - r.endY);
      CHECK(off < 0.05 && b.s.fall == r.fall, "%s: %s, %.4f m from where it should end", r.name, name(b.s.fall), off); }

    std::printf("\nHow much lean a given trigger survives, held 2 s (stick range, 0..1):\nspeed ");
    for (double tr : {0.3, 0.5, 0.7, 0.9}) std::printf("  trigger %.1f ", tr);
    for (double v : {4., 7., 10.}) { std::printf("\n%2.0f m/s", v);
      for (double tr : {0.3, 0.5, 0.7, 0.9}) { double lo = 9, hi = -1;
        for (double l = 0; l <= 1.001; l += 0.05) if (run(12, {1,0,0}, v, 2, [=](const State&, double t) { double k = std::min(1.0, t / 0.4); return Input{l * k, 0, tr * k}; }).s.fall == Fall::None) { lo = std::min(lo, l); hi = std::max(hi, l); }
        if (hi < 0) std::printf("     none     "); else std::printf("  %.2f - %.2f ", lo, hi); } }
    std::printf("\n\nThe body follows the stick\n");
    for (const double much : {1.0, 0.3}) {
        BoardSim b; b.reset({0, 0, 0}, {1, 0, 0}, 8);
        const double end = much * b.tune.maxLean;
        double fastest = 0, jolt = 0, over = 0, was = 0, going = 0, there = 0;
        for (int i = 0; i < 180; ++i) {
            Input in; in.lean = i < 60 ? -much : much;
            b.step(in, Ground{}, 1.0 / 120);
            b.s.lean = b.s.leanTarget; b.s.leanRate = 0;  // held up, this is about the moves
            const double goes = (b.s.leanTarget - was) * 120;
            was = b.s.leanTarget;
            fastest = std::max(fastest, std::fabs(goes)); jolt = std::max(jolt, std::fabs(goes - going) * 120); over = std::max(over, b.s.leanTarget - end);
            going = goes;
            if (there == 0 && i >= 60 && b.s.leanTarget > 0.8 * end) there = (i - 59) / 120.0;
        }
        CHECK(fastest < 1.01 * b.tune.leanSpeed && jolt < 1.1 * b.tune.leanSpeed / b.tune.getsGoing && over < 0.001 && std::fabs(b.s.leanTarget - end) < 0.001, "the lean stick thrown over by %.1f: no jolt, no running past", much);
        CHECK(there > 0.12 && there < 0.6, "and the body is across in %.2f s, quick enough for turns among trees", there);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
