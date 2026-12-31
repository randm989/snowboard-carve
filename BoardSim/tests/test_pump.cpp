// The tap of the jump button (Trials::Pump): speed from bumps by its timing alone, no hop, and a landing it helps with.
//   BoardSim/check.sh pump
#include "../core/Courses.h"
#include "../core/Trials.h"
#include <cstdio>
#include <vector>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120, tau = 6.28318530718;

static BoardSim rider(bool on, double speed, double slope) {
    BoardSim b;
    Trials t; t.on[Trials::Pump] = on; t.ride(b.tune);
    b.reset({}, {std::cos(slope), 0, -std::sin(slope)}, speed);
    return b;
}
struct Ride { double kmh = 0, air = 0; Fall fall = Fall::None; };
// Three rollers on a run of 7 degrees, with a tap `before` m ahead of each crest, or none.
static Ride rollers(bool on, double speed, double high, double each, double before, bool taps = true) {
    BoardSim b = rider(on, speed, 0.12);
    const auto up = [&](double x) { const double u = x - 20; return -0.1206 * x + (u > 0 && u < 3 * each ? high * (1 - std::cos(u * tau / each)) / 2 : 0); };
    Ride r;
    int next = 0;
    double held = 0;
    while (b.s.pos.x < 23 + 3 * each && b.s.fall == Fall::None) {
        const double x = b.s.pos.x, tilt = std::atan((up(x + 0.05) - up(x - 0.05)) / 0.1);
        if (taps && next < 3 && x > 20 + (next + 0.5) * each - before) { held = 0.08; ++next; }
        Input in; in.jump = held > 0; held -= DT;
        Ground g; g.point = {x, b.s.pos.y, up(x)}; g.normal = {-std::sin(tilt), 0, std::cos(tilt)};
        b.step(in, g, DT);
        r.air += b.s.airborne * DT;
    }
    r.kmh = length(b.s.vel) * 3.6 * ridePace; r.fall = b.s.fall;
    return r;
}
// The three first rollers of a real course, straight over them.
static double cross(const Course& c, const std::vector<double>& taps) {
    BoardSim b = rider(true, 11, 0.12);
    Ground g = c.sample(40, c.trackCentre(40));
    const double way = std::atan2(c.trackCentre(90) - c.trackCentre(40), 50.0);
    b.reset(g.point, onPlane({std::cos(way), std::sin(way), 0}, g.normal), 11);
    size_t next = 0; double held = 0;
    while (b.s.pos.x < 90 && b.s.fall == Fall::None) {
        if (next < taps.size() && b.s.pos.x > taps[next]) { held = 0.08; ++next; }
        Input in; in.jump = held > 0; held -= DT; in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / b.tune.maxLean));
        b.step(in, c.sample(b.s.pos.x, b.s.pos.y), DT);
    }
    return b.s.fall == Fall::None ? length(b.s.vel) * 3.6 * ridePace : 0;
}
// Off a ledge of this height onto level snow, with a press `early` s (by the clock) ahead of the touchdown. 9 is none.
struct Landing { bool up = false; double stomp = 0; };
static Landing land(bool on, double drop, double early, double lean = 0, double lasts = 0.35, double hold = 0.08) {
    double touch = 0;
    Landing l;
    for (int round = 0; round < 2; ++round) {
        BoardSim b = rider(on, 12, 0);
        for (int i = 0; i < 120 * 4 && b.s.fall == Fall::None; ++i) {
            const double t = i * DT;
            Input in; in.jump = round && t >= touch - early && t < touch - early + hold;
            in.lean = round && t > touch - 0.4 && t < touch + lasts ? lean : 0;
            Ground g; g.point = {b.s.pos.x, b.s.pos.y, b.s.pos.x > 3 ? -drop : 0};
            const bool flew = b.s.airborne;
            b.step(in, g, DT);
            if (flew && !b.s.airborne) { if (!round) { touch = t; break; } l.stomp = b.s.stomp; }
            if (round && t > touch) l.stomp = std::max(l.stomp, b.s.stomp);
            if (!round && b.s.fall != Fall::None) { touch = t; break; }
        }
        l.up = b.s.fall == Fall::None;
    }
    return l;
}
static double most(double early) { double d = 0.5; while (d < 12 && land(true, d, early).up) d += 0.05; return d; }

int main() {
    for (const auto& [high, each] : {std::pair{0.4, 10.0}, {0.55, 13.0}}) for (double speed : {8.0, 11.0, 14.0}) {
        const double plain = rollers(true, speed, high, each, 0, false).kmh, good = rollers(true, speed, high, each, 1, true).kmh, bad = rollers(true, speed, high, each, each / 2, true).kmh;
        CHECK(good > plain + 2 && bad < plain - 1.5, "three rollers of %.2f m, %.0f m apart: %.1f km/h rolling over them, %.1f tapped near each top, %.1f tapped in each dip", high, each, plain, good, bad);
    }
    {
        BoardSim a = rider(true, 11, 0.12), b = a;
        double air = 0;
        for (int i = 0; i < 480; ++i) {
            for (BoardSim* s : {&a, &b}) { Input in; in.jump = s == &a && i % 100 >= 40 && i % 100 < 52; Ground g; g.point = {s->s.pos.x, s->s.pos.y, -std::tan(0.12) * s->s.pos.x}; g.normal = {std::sin(0.12), 0, std::cos(0.12)}; s->step(in, g, DT); }
            air += a.s.airborne;
        }
        CHECK(air == 0 && std::fabs(length(a.s.vel) - length(b.s.vel)) < 0.02, "on an even slope a tap does not leave the snow and is worth %.3f m/s", length(a.s.vel) - length(b.s.vel));
    }
    {
        double high[2];
        for (int on = 0; on < 2; ++on) {
            BoardSim b = rider(on, 11, 0); double top = 0;
            for (int i = 0; i < 300; ++i) { Input in; in.jump = i >= 30 && i < 90; Ground g; g.point = {b.s.pos.x, b.s.pos.y, 0}; b.step(in, g, DT); top = std::max(top, b.s.pos.z); }
            high[on] = top;
        }
        CHECK(high[0] > 0.3 && std::fabs(high[0] - high[1]) < 0.005, "held for half a second it is the same jump with the switch: %.2f m, %.2f without", high[1], high[0]);
    }
    {
        const Course c(CourseId::BoarderCross);
        std::vector<double> tops;  // where the way bends down most, seen from the run's own slope
        for (double x = 42; x < 88; x += 0.25) {
            const auto z = [&](double at) { return c.hill(at, c.trackCentre(at)) - (c.hill(at + 5, c.trackCentre(at + 5)) + c.hill(at - 5, c.trackCentre(at - 5))) / 2; };
            if (z(x) > 0.08 && z(x) >= z(x - 0.25) && z(x) > z(x + 0.25) && (tops.empty() || x - tops.back() > 5)) tops.push_back(x);
        }
        std::vector<double> good, bad;
        for (double x : tops) { good.push_back(x - 1); bad.push_back(x + 4.5); }
        const double plain = cross(c, {}), well = cross(c, good), badly = cross(c, bad);
        CHECK(tops.size() >= 2 && well > plain + 1 && badly < plain, "Boarder Cross, its first %d rollers: %.1f km/h without, %.1f tapped at the tops, %.1f in the dips", int(tops.size()), plain, well, badly);
    }
    {
        const double none = most(9), right = most(0.02), early = most(0.12), far = most(0.6);
        double off = 0.5; while (off < 12 && land(false, off, 9).up) off += 0.05;
        CHECK(std::fabs(none - off) < 0.01, "without a tap the biggest drop onto the flat is the same as before, %.2f m", none);
        CHECK(right > none * 1.25 && right < none * 1.9 && early > none && std::fabs(far - none) < 0.06, "tapped at the touchdown %.2f m, 0.12 s early %.2f m, 0.6 s early %.2f m", right, early, far);
        CHECK(land(true, 1, -0.05).stomp > 0.5 && land(true, 1, -0.4).stomp == 0, "a little late still steadies, much later does nothing");
        double longest[2] = {0, 0};  // how long the rider can hang over to one side after it and still come back
        for (int s = 0; s < 2; ++s) for (double d = 0.02; d < 3 && land(true, 1.5, s ? 0.02 : 9, 0.9, d).up; d += 0.02) longest[s] = d;
        CHECK(longest[1] > longest[0] + 0.05, "leaning too far as they land, a rider has %.2f s to come back stomped, %.2f without", longest[1], longest[0]);
    }
    std::printf("\n%s\n", failed ? (std::to_string(failed) + " FAILED").c_str() : "All good");
    return failed != 0;
}
