// The tap of the jump button (Trials::Pump): speed from bumps by its timing alone, no hop, and a landing it helps with.
//   BoardSim/check.sh pump
#include "../core/Courses.h"
#include "../core/RiderPose.h"
#include "../core/Rumble.h"
#include "../core/Snow.h"
#include "../core/SoundFeel.h"
#include "../core/Trials.h"
#include <memory>
#include <cstdio>
#include <vector>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120, tau = 6.28318530718;

static BoardSim riding(bool on, double speed, double slope) {
    BoardSim b;
    Trials t; t.on[Trials::Pump] = on; t.ride(b.tune);
    b.reset({}, {std::cos(slope), 0, -std::sin(slope)}, speed);
    return b;
}
struct Ride { double kmh = 0, air = 0; Fall fall = Fall::None; };
// Three rollers on a run of 7 degrees, with a tap `before` m ahead of each crest, or none.
static Ride rollers(bool on, double speed, double high, double each, double before, bool taps = true) {
    BoardSim b = riding(on, speed, 0.12);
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
// Off a ledge of this height onto level snow, with a press `early` s (by the clock) ahead of the touchdown. 9 is none.
struct Landing { bool up = false; double stomp = 0; };
static Landing land(bool on, double drop, double early, double lean = 0, double lasts = 0.35, double hold = 0.08) {
    double touch = 0;
    Landing l;
    for (int round = 0; round < 2; ++round) {
        BoardSim b = riding(on, 12, 0);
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
    // At race speed, on the rollers that suit it.
    for (const auto& [high, each] : {std::pair{0.5, 13.0}, {0.6, 16.0}, {0.7, 14.0}}) for (double speed : {16.0, 19.0, 22.0}) {
        const Ride plain = rollers(true, speed, high, each, 0, false), good = rollers(true, speed, high, each, 2), bad = rollers(true, speed, high, each, each / 2);
        CHECK(good.air == 0 && good.kmh > plain.kmh + 1.2 && bad.kmh < plain.kmh, "%.1f m by %.0f m at %.0f m/s: pumped %.1f km/h and never in the air, without %.1f and %.2f s, in the dips %.1f", high, each, speed, good.kmh, plain.kmh, plain.air, bad.kmh);
    }
    {
        BoardSim a = riding(true, 11, 0.12), b = a;
        double air = 0;
        for (int i = 0; i < 480; ++i) {
            for (BoardSim* s : {&a, &b}) { Input in; in.jump = s == &a && i % 100 >= 40 && i % 100 < 49; Ground g; g.point = {s->s.pos.x, s->s.pos.y, -std::tan(0.12) * s->s.pos.x}; g.normal = {std::sin(0.12), 0, std::cos(0.12)}; s->step(in, g, DT); }
            air += a.s.airborne;
        }
        CHECK(air == 0 && std::fabs(length(a.s.vel) - length(b.s.vel)) < 0.02, "on an even slope a tap does not leave the snow and is worth %.3f m/s", length(a.s.vel) - length(b.s.vel));
        double longest[2] = {0, 0};  // how long they can lean with no edge under it, and still come back
        for (int taps : {0, 1}) for (double t = 0.02; t < 2; t += 0.01) {
            BoardSim c = riding(true, 11, 0.12);
            for (int i = 0; i < 360; ++i) { Input in; in.jump = taps && i >= 10 && i < 19; const double since = i * DT - 0.45; in.lean = since > 0 && since < t ? 0.6 : 0; Ground g; g.point = {c.s.pos.x, c.s.pos.y, -std::tan(0.12) * c.s.pos.x}; g.normal = {std::sin(0.12), 0, std::cos(0.12)}; c.step(in, g, DT); }
            if (c.s.fall != Fall::None) break;
            longest[taps] = t;
        }
        CHECK(longest[1] > longest[0] && longest[1] < 1.3 * longest[0], "but it steadies them a little: %.2f s of leaning with no edge under it, %.2f without", longest[1], longest[0]);
    }
    {
        // Pressed where a flat turns up into a ramp: as a tap that costs speed, as the start of a jump nothing. Pressed over a crest it brings nothing either.
        for (const double bend : {0.08, -0.05}) {
            const auto after = [&](double held, bool on) {
                BoardSim b = riding(on, 14, 0);
                for (int i = 0; i < 96; ++i) {
                    const double x = b.s.pos.x, far = std::min(3.0, std::max(0.0, x - 3)), slope = bend * far;
                    Input in; in.jump = i >= 20 && i < 20 + int(std::lround(held / DT));
                    Ground g; g.point = {x, b.s.pos.y, bend * far * far / 2 + slope * std::max(0.0, x - 6)};
                    const double n = std::sqrt(1 + slope * slope); g.normal = {-slope / n, 0, 1 / n};
                    b.step(in, g, DT);
                }
                return length(b.s.vel);
            };
            const double plain = after(9, false), jump = after(9, true), tap = after(0.08, true) - after(0, true);
            CHECK(std::fabs(jump - plain) < 0.02 && (bend > 0 ? tap < -0.1 : tap > 0.05), "pressed as the snow turns %s, a tap is worth %.2f m/s and getting down for a jump %.3f", bend > 0 ? "up" : "down", tap, jump - plain);
        }
    }
    {
        // How well a tap was timed can be seen in the snow, heard and felt, and a tap on an even slope does none of it.
        struct Told { double timing = 0, snow = 0, crunch = 0, slap = 0, heavy = 0, light = 0; };
        const auto told = [](double lead, double high) {  // lead: m before the top
            static const Course hill(CourseId::BunnyHill);
            BoardSim b = riding(true, 15, 0.14); SoundFeel sound; Rumble rumble; auto snow = std::make_unique<Snow>(); Told a; int at = -1;
            snow->reset(b.s.pos);
            for (int i = 0; i < 400 && (at < 0 || i - at < 75); ++i) {
                const double x = b.s.pos.x, k = tau / 13, down = std::tan(0.14), slope = x < 13 ? 0 : -high / 2 * k * std::sin(k * (x - 19.5)), all = slope - down, n = std::sqrt(1 + all * all);
                if (at < 0 && x >= 32.5 - lead) at = i;
                Input in; in.jump = at >= 0 && i - at < 9;
                Ground g; g.point = {x, 0, (x < 13 ? 0 : high / 2 * (std::cos(k * (x - 19.5)) + 1)) - down * x}; g.normal = {-all / n, 0, 1 / n};
                b.step(in, g, DT);
                const size_t was = snow->grains.size();
                snow->taps(b.s, b.tune, g, hill, DT);
                a.snow += double(snow->grains.size() - was);
                sound.update(b.s, g.surface, DT); rumble.update(b.s, 0, 0, 0, DT);
                if (std::fabs(b.s.timing()) > std::fabs(a.timing)) a.timing = b.s.timing();
                a.crunch = std::max(a.crunch, sound.hit[SoundFeel::Landed]); a.slap = std::max(a.slap, sound.hit[SoundFeel::Clapped]);
                a.heavy = std::max(a.heavy, rumble.heavy); a.light = std::max(a.light, rumble.light);
            }
            return a;
        };
        const Told good = told(1, 0.5), bad = told(7.5, 0.5), even = told(1, 0);
        CHECK(good.timing > 0.8 && good.snow > 40 && good.crunch > 0.3 && good.slap == 0 && good.heavy > 0.4, "a tap at the top: timing %.2f, %.0f bits of snow, crunch %.2f, slap %.2f, knock %.2f", good.timing, good.snow, good.crunch, good.slap, good.heavy);
        CHECK(bad.timing < -0.8 && bad.snow == 0 && bad.crunch == 0 && bad.slap > 0.1 && bad.heavy < 0.05 && bad.light > 0.1, "in the dip: timing %.2f, %.0f bits of snow, crunch %.2f, slap %.2f, knock %.2f, flutter %.2f", bad.timing, bad.snow, bad.crunch, bad.slap, bad.heavy, bad.light);
        CHECK(std::fabs(even.timing) < 0.1 && even.snow == 0 && even.crunch == 0 && even.slap == 0, "on an even slope: timing %.2f, %.0f bits of snow, no sound", even.timing, even.snow);
    }
    {
        // How long it is held says which jump it is.
        const auto jump = [](double held, int board, bool on) {
            BoardSim b = riding(on, 11, 0); Boards::fit(b.tune, board); double top = 0;
            for (int i = 0; i < 480 && b.s.fall == Fall::None; ++i) { Input in; in.jump = i >= 30 && i < 30 + int(std::lround(held / DT)); Ground g; g.point = {b.s.pos.x, b.s.pos.y, 0}; b.step(in, g, DT); top = std::max(top, b.s.pos.z); }
            return b.s.fall == Fall::None ? top : -1;
        };
        const double tap = jump(0.08, 0, true), hop = jump(0.3, 0, true), late = jump(0.36, 0, true), full = jump(0.41, 0, true), most = jump(0.95, 0, true), ollie = jump(1.4, 0, true), before = jump(0.95, 0, false);
        CHECK(tap < 0.01 && hop > 0.15 && late < 0.75 * full && full > 0.93 * most, "tapped %.2f m, held 0.3 s %.2f, 0.36 s %.2f, 0.41 s %.2f, 0.95 s %.2f", tap, hop, late, full, most);
        CHECK(std::fabs(most - before) < 0.005, "the full one is as high as it always was, %.2f m, %.2f without the switch", most, before);
        CHECK(ollie > 1.25 * most && ollie < 1.7 * most, "off the bent tail %.2f m", ollie);
        double least = 9; for (double held = 1; held < 1.5; held += 0.02) for (int board : {0, 1, 2}) least = std::min(least, jump(held, board, true) - jump(0.95, board, true));
        CHECK(least > -0.005, "and while it is still bending never lower than the full one, %.3f m at the least", least);
        const double soft = jump(1.7, Boards::Soft, true), stiff = jump(1.7, Boards::Stiff, true);
        CHECK(soft > most && stiff > ollie && soft < ollie && jump(1.18, Boards::Stiff, true) < jump(1.18, Boards::Soft, true) + 0.03, "a soft tail gives %.2f m, a stiff one %.2f, but it takes longer to bend", soft, stiff);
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
    {   // A press that began in the air, let go at any step round the touchdown, is a stomp, and one that missed it says which way.
        const auto press = [](double early, double lasts) {
            struct Told { double stomp = 0, missed = 0, head = 0; bool hopped = false; } told;
            double touch = 0;
            for (int round = 0; round < 2; ++round) {
                BoardSim b = riding(true, 16, 0);
                rider::Animator a(false);
                for (int i = 0, since = 0; i < 360 && since < 72; ++i) {
                    const double t = i * DT, slope = b.s.pos.x > 3 ? 0.3 : 0, k = std::hypot(1, slope);
                    Input in; in.jump = round && t > touch - early - 1e-9 && t < touch - early + lasts - 1e-9;
                    Ground g; g.point = {b.s.pos.x, b.s.pos.y, slope > 0 ? -4 - slope * (b.s.pos.x - 3) : 0}; g.normal = {slope / k, 0, 1 / k};
                    const bool flew = b.s.airborne;
                    b.step(in, g, DT);
                    if (flew && !b.s.airborne && !round) { touch = t; break; }
                    if (round && t >= touch) { ++since; told.stomp = std::max(told.stomp, b.s.stomp); if (std::fabs(b.s.missed) > std::fabs(told.missed)) told.missed = b.s.missed; if (since > 1 && b.s.airborne) told.hopped = true; }
                    if (i % 2) a.update(b.s, in, b.tune, 2 * DT);
                    if (since == 48) told.head = a.pose[size_t(rider::Head)].pos.z;
                }
            }
            return told;
        };
        double least = 1; bool hops = false;
        for (double early : {0.05, 0.10, 0.15}) for (int steps = 4; steps <= 22; ++steps) { const auto p = press(early, steps * DT); least = std::min(least, p.stomp); hops = hops || p.hopped; }
        CHECK(least > 0.8 && !hops, "pressed 0.05 to 0.15 s before the touchdown for 0.03 to 0.18 s, the stomp is worth at least %.2f and never ends in a hop", least);
        const auto good = press(0.08, 0.08), plain = press(9, 0.08), early = press(0.4, 0.08), late = press(-0.2, 0.08);
        CHECK(good.missed == 0 && plain.missed == 0 && early.missed < -0.9 && late.missed > 0.9, "it is told too early %.1f and too late %.1f", early.missed, late.missed);
        CHECK(good.head > plain.head + 0.2 && late.head < plain.head - 0.1, "0.4 s on the head is %.2f m over the board after a stomp, %.2f after a plain landing, %.2f when too late", good.head, plain.head, late.head);
    }
    return failed != 0;
}
