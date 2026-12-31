// Quick turns on the front foot: the stick rolled over the top from side to side, with the edges changed about in time.
#include "Helper.h"
#include "StickLean.h"
#include <algorithm>
#include <cstdio>
using namespace board;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf(good_ ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double DT = 1.0 / 120, half = 1.5707963;

struct Hands { double roll = 0.2, hold = 0.35, late = 0.05, edge = 0.5, lean = 0.5; };  // s, s, s after the stick is over the top, trigger, share of the lean that is needed
struct End { bool up = true; int turns = 0; double most = 0, fastest = 0, speed = 0; };

static End ride(int level, bool whips, double slope, double speed, const Hands& hands) {
    const Vec3 up{std::sin(slope), 0, std::cos(slope)};
    BoardSim b;
    b.tune.assist = Helper::assistOf(level);
    b.reset({0, 0, 0}, onPlane({1, 0, 0}, up), speed);
    Helper h;
    h.level = level;
    h.whips = whips;
    StickLean stick;
    stick.reset({1, 0, 0});
    End end;
    double lean = 0, edge = 0;
    int side = 0;
    const double beat = hands.roll + hands.hold;
    for (double t = 0; t < 0.5 + 6 * beat && b.s.fall == Fall::None; t += DT) {
        const double u = t - 0.5;
        const int k = u < 0 ? -1 : int(u / beat);
        const double to = k % 2 ? -half : half, from = k > 0 ? -to : 0, points = k < 0 ? 0 : from + (to - from) * std::min(1.0, (u - k * beat) / hands.roll);
        const StickLean::Feet feet = StickLean::feet(t < 0.4 ? 0 : std::sin(points), t < 0.4 ? 0 : std::cos(points));
        const double v = u - hands.late - hands.roll / 2, press = v < 0 ? 0 : (int(v / beat) % 2 ? -1 : 1) * hands.edge;
        edge += std::max(-10 * DT, std::min(10 * DT, press - edge));
        Input raw;
        raw.twist = feet.twist; raw.feet = feet.press; raw.fore = t > 0.2;
        raw.right = std::max(0.0, edge); raw.left = std::max(0.0, -edge);
        Input in = stick.aim(raw, b.s, 0.185, DT);
        lean += std::max(-6 * DT, std::min(6 * DT, hands.lean * b.s.balancedLean * b.s.travel / b.tune.maxLean - lean));
        in.lean = std::max(-1.0, std::min(1.0, in.lean * (1 - hands.lean) + lean));
        Ground g;
        g.normal = up; g.point = b.s.pos;
        b.step(h.help(raw, in, b.s, g, b.tune, DT), g, DT);
        const double off = SideHold::angle(b.s, b.s.vel, 1);
        end.most = std::max(end.most, std::fabs(off));
        end.fastest = std::max(end.fastest, std::fabs(b.s.yawRate) / b.tune.pace);
        if (std::fabs(off) > 0.6 && (off > 0 ? 1 : -1) != side) { side = off > 0 ? 1 : -1; ++end.turns; }
    }
    end.up = b.s.fall == Fall::None;
    end.speed = length(b.s.vel);
    return end;
}

// A scrub held to one side, then the stick rolled over the top in `took` s to the other side and held there (Josh, 2026-12-31). How the board turns.
struct Roll { bool up = true; double jolt = 0, dip = 1, ends = 0; };  // rad/s2, the slowest between two surges as a share of the fastest, how far across on the other side, rad
static Roll scrubs(int level, double slope, double speed, double took, int side) {
    const Vec3 up{std::sin(slope), 0, std::cos(slope)};
    BoardSim b;
    b.tune.assist = Helper::assistOf(level);
    b.reset({0, 0, 0}, onPlane({1, 0, 0}, up), speed);
    Helper h;
    h.level = level; h.holds = h.whips = true;
    Roll roll;
    double lean = 0, edge = 0, was = 0, most = 0, least = 0, dip = 1;
    for (double t = 0; t < 3.6 + took && b.s.fall == Fall::None; t += DT) {
        const double points = half * (1 - 2 * std::max(0.0, std::min(1.0, (t - 1.8) / took))), off = side * SideHold::angle(b.s, b.s.vel, 1);
        const StickLean::Feet feet = StickLean::feet(t < 0.3 ? 0 : side * std::sin(points), t < 0.3 ? 0 : std::cos(points));
        Input raw;
        raw.twist = feet.twist; raw.feet = feet.press;
        lean += std::max(-6 * DT, std::min(6 * DT, b.s.balancedLean * b.s.travel / b.tune.maxLean - lean));
        raw.lean = lean;
        const double want = t < 0.3 ? 0 : points < 0 ? std::min(0.0, off) : std::max(0.0, off);
        edge += (side * std::max(-0.55, std::min(0.55, 1.2 * want)) - edge) * DT / 0.1;
        if (level == Helper::Expert) { raw.right = std::max(0.0, edge); raw.left = std::max(0.0, -edge); }
        Ground g;
        g.normal = up; g.point = b.s.pos;
        b.step(h.help(raw, raw, b.s, g, b.tune, DT), g, DT);
        const double turns = std::fabs(b.s.yawRate);
        if (t > 1.8) {
            if (length(b.s.vel) > 1) roll.ends = std::min(roll.ends, off);
            roll.jolt = std::max(roll.jolt, std::fabs(turns - was) / DT);
            if (turns > most) { most = turns; least = turns; }
            least = std::min(least, turns);
            if (turns > 2 * least && turns > 1) dip = std::min(dip, least / turns);  // it slowed down and sped up again
        }
        was = turns;
    }
    roll.up = b.s.fall == Fall::None; roll.dip = dip;
    return roll;
}

int main() {
    for (const int level : {Helper::Medium, Helper::Expert}) for (const double took : {0.5, 1.0, 2.0}) {
        int up = 0, smooth = 0, over = 0, all = 0;
        double jolt = 0;
        for (const double slope : {0.15, 0.25, 0.35}) for (const double speed : {8.0, 12.0, 16.0}) for (const int side : {1, -1}) {
            const Roll r = scrubs(level, slope, speed, took, side);
            ++all; up += r.up; smooth += r.dip > 0.5; over += r.ends < -1; jolt = std::max(jolt, r.jolt);
        }
        CHECK(up >= all - 2 && over == all && smooth >= all - 2, "%s, a scrub rolled over into the other one in %.1f s: %d of %d stay up, %d end across, %d turn in one go, jolt %.0f", Helper::nameOf(level), took, up, all, over, smooth, jolt);
    }
    for (const int level : {Helper::Medium, Helper::Expert}) {
        int all = 0, up = 0, turned = 0, before = 0, slower = 0;
        double most = 0, fastest = 0;
        for (const double slope : {0.12, 0.25, 0.4}) for (const double speed : {8.0, 13.0, 20.0}) for (const double roll : {0.12, 0.2, 0.3}) for (const double late : {0.0, 0.1, 0.18}) {
            Hands hands;
            hands.roll = roll; hands.late = late;
            const End now = ride(level, true, slope, speed, hands), old = ride(level, false, slope, speed, hands);
            BoardSim flat;  // straight down for as long
            const Vec3 n{std::sin(slope), 0, std::cos(slope)};
            flat.reset({0, 0, 0}, onPlane({1, 0, 0}, n), speed);
            for (double t = 0; t < 0.5 + 6 * (roll + hands.hold); t += DT) { Ground g; g.normal = n; g.point = flat.s.pos; flat.step({}, g, DT); }
            ++all; up += now.up; turned += now.turns == 6; slower += now.speed < 0.9 * length(flat.s.vel); before += old.up && old.turns == 6;
            most = std::max(most, now.most); fastest = std::max(fastest, now.fastest);
        }
        CHECK(up >= all - 3 && turned >= all - 3, "%s: %d of %d stay up and %d make all six turns; before, %d", Helper::nameOf(level), up, all, turned, before);
        CHECK(slower >= all * 0.8, "    %d of %d end up at least a tenth slower than straight down", slower, all);
        CHECK(most < 1.35 && fastest < 6.5, "    and however fast the flick, never past %.0f degrees or %.1f rad/s", most * 57.3, fastest);
    }
    {
        int thrown = 0, all = 0;
        for (const double speed : {8.0, 13.0, 20.0}) for (const double late : {-0.35, 0.8}) { Hands hands; hands.hold = 0.8; hands.late = late; hands.edge = 0.6; ++all; thrown += !ride(Helper::Expert, true, 0.25, speed, hands).up; }
        CHECK(thrown >= all - 1, "The wrong edge once the foot is down still throws them: %d of %d", thrown, all);
    }
    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
