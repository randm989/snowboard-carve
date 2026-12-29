// A twist held to the side holds the board across, and a stick rolled on to down brings the other end round, at every difficulty.
#include "Courses.h"
#include "Helper.h"
#include <algorithm>
#include <cstdio>
using namespace board;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf(good_ ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double DT = 1.0 / 120, pi = 3.14159265;

// What the feet's stick does, by time: which way it points, right of up, and how far it is pushed.
struct Stick { double points = 0, push = 0; };
struct End { bool up = true; int travel = 1; double off = 0; };  // the nose or tail that led at first, from down the hill, rad

template <class HandT> static End ride(int level, bool holds, double slope, double speed, int side, int led, double lasts, HandT hand) {
    const Vec3 up{std::sin(slope), 0, std::cos(slope)}, down = onPlane({1, 0, 0}, up);
    BoardSim b;
    b.tune.assist = Helper::assistOf(level);
    b.reset({0, 0, 0}, down * double(led), speed);
    b.s.vel = down * (speed / length(down));
    b.s.travel = led;
    Helper h;
    h.level = level;
    h.holds = holds;
    double lean = 0;
    int first = led;  // the end that led when they last pushed the stick
    const auto off = [&] { return side * SideHold::angle(b.s, down, led); };
    for (double t = 0; t < lasts && b.s.fall == Fall::None; t += DT) {
        const Stick stick = hand(t, off());
        Input raw;
        raw.twist = side * stick.push * std::sin(stick.points); raw.feet = stick.push * std::cos(stick.points);
        if (std::fabs(raw.twist) < 0.02) raw.twist = 0;
        if (std::fabs(raw.feet) < 0.05) raw.feet = 0;
        if (stick.push <= 0) first = b.s.travel;
        // They keep their balance, and in Expert stand on the edge up the hill while they turn, until the board is round.
        lean += std::max(-4 * DT, std::min(4 * DT, b.s.balancedLean * b.s.travel / b.tune.maxLean - lean));
        if (level > Helper::Beginner) raw.lean = lean;
        const double lies = SideHold::beyond(side * SideHold::angle(b.s, down, first), 1);
        if (level == Helper::Expert && std::fabs(raw.twist) > 0.1 && lies > (stick.points > 1.5 ? -1 : 0.5) && (lies < 2.5 || stick.points < 2.8)) (side * first > 0 ? raw.right : raw.left) = 0.45;
        Ground g;
        g.normal = up; g.point = b.s.pos;
        b.step(h.help(raw, raw, b.s, g, b.tune, DT), g, DT);
    }
    return {b.s.fall == Fall::None, b.s.travel, off()};
}

template <class HandT, class GoodT> static int count(int level, bool holds, double lasts, HandT hand, GoodT good) {
    int n = 0;
    for (const double slope : {0.10, 0.21, 0.35, 0.49}) for (const double speed : {3.0, 8.0, 13.0}) for (const int side : {1, -1}) for (const int led : {1, -1}) n += good(ride(level, holds, slope, speed, side, led, lasts, hand), led);
    return n;
}

// Stops on a real run, where a bank turns the board uphill and lets them slide back. How many end up across the hill, the same end leading.
static int stops(int level) {
    const Course c(CourseId::LongCarve);
    int good = 0;
    for (const double x : {100.0, 150.0, 200.0, 260.0, 320.0}) for (const double y : {-6.0, -3.0, 0.0, 3.0, 6.0}) for (const double speed : {5.0, 9.0}) for (const int side : {1, -1}) {
        BoardSim b;
        b.tune.assist = Helper::assistOf(level);
        const Ground at = c.sample(x, c.trackCentre(x) + y);
        b.reset(at.point, onPlane({1, 0, 0}, at.normal), speed);
        Helper h;
        h.level = level;
        double lean = 0, off = 0;
        for (double t = 0; t < 12 && b.s.fall == Fall::None; t += DT) {
            Input raw;
            raw.twist = t > 0.3 ? side : 0;
            lean += std::max(-4 * DT, std::min(4 * DT, b.s.balancedLean * b.s.travel / b.tune.maxLean - lean));
            if (level > Helper::Beginner) raw.lean = lean;
            if (level == Helper::Expert && t > 0.4) (side > 0 ? raw.right : raw.left) = 0.45;
            const Ground g = c.sample(b.s.pos.x, b.s.pos.y);
            b.step(h.help(raw, raw, b.s, g, b.tune, DT), g, c, DT);
            off = side * SideHold::angle(b.s, onPlane(g.down, b.s.up), 1);
        }
        good += b.s.fall == Fall::None && b.s.travel == 1 && std::fabs(off - 1.4) < 1.05;
    }
    return good;
}

int main() {
    const auto pushed = [](double t) { return t < 0.3 ? 0.0 : 1.0; };
    const auto held = [&](double t, double) { return Stick{pi / 2, pushed(t)}; };
    const auto rolled = [&](double t, double) { return Stick{std::min(pi, pi / 2 + std::max(0.0, t - 3) * 3), t < 5.5 ? pushed(t) : 0}; };
    const auto across = [](const End& e, int led) { return e.up && e.travel == led && std::fabs(e.off - 1.4) < 0.45; };
    const auto round = [](const End& e, int led) { return e.up && e.travel == -led && std::fabs(e.off) > 2.6; };
    for (int level = 0; level < Helper::LevelCount; ++level) {
        const char* name = Helper::nameOf(level);
        const int stays = count(level, true, 8, held, across), turns = count(level, true, 8, rolled, round);
        CHECK(stays >= 44, "%s: held to the side, the board stays across, %d of 48", name, stays);
        CHECK(turns >= 47, "%s: rolled on to down and let go, they ride switch, %d of 48", name, turns);
        const int banked = stops(level);
        CHECK(banked >= 94, "%s: on Long Carve, banks and all, %d of 100 stop across the hill", name, banked);
        const int more = count(level, true, 14, [&](double t, double) {  // round, let go, and round again
            const double u = t < 7 ? t : t - 7;
            return Stick{std::min(pi, pi / 2 + std::max(0.0, u - 3) * 3), u < 5.5 ? pushed(u) : 0};
        }, [](const End& e, int led) { return e.up && e.travel == led && std::fabs(e.off) < 0.6; });
        CHECK(more >= 47, "%s: once more brings them back, %d of 48", name, more);
        const int back = count(level, true, 9, [&](double t, double) {  // without letting go, down and back up
            return Stick{t < 4.5 ? std::min(pi, pi / 2 + std::max(0.0, t - 3) * 3) : std::max(0.0, pi - (t - 4.5) * 2), t < 7 ? pushed(t) : 0};
        }, [](const End& e, int led) { return e.up && e.travel == led && std::fabs(e.off) < 0.6; });
        std::printf("      %s: rolled back up instead, %d of 48\n", name, back);
        const int not_ = count(level, true, 3, [&](double t, double) { return Stick{pi, pushed(t)}; }, [](const End& e, int led) { return e.travel == led && std::fabs(e.off) < 0.6; });
        CHECK(not_ == 48, "%s: pushed straight down, the board goes on as it was, %d of 48", name, not_);
        const int corner = count(level, true, 6, [&](double t, double) { return Stick{pi * 0.75, pushed(t)}; }, [](const End& e, int led) { return e.travel == led; });
        CHECK(corner >= 46, "%s: pushed straight into the corner, nobody comes round, %d of 48", name, corner);
    }
    const int spins = count(Helper::Expert, false, 8, held, across);
    CHECK(spins <= 10, "with the switch off an expert's board keeps turning, as before: %d of 48 stay across", spins);
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
