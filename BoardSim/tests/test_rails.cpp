// On a box or a rail the lean moves the board aside, and nothing holds it there: a slip can be caught, and too much lean slides off
// the other way. And every board turns at its own speed.
//   BoardSim/check.sh rails
#include "../core/Courses.h"
#include "../core/Helper.h"
#include "../core/StickLean.h"
#include "../core/Trials.h"
#include <cstdio>
#include <deque>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;
static double clamp(double v) { return std::max(-1.0, std::min(1.0, v)); }

enum Hands { Off, Lean, Full, Catch };
struct Slid { double share = 0, side = 0; Fall fall = Fall::None; };
// Along a piece of metal at `speed`, slipping to the right at `drift`, m/s, with the sticks as a player has them. `turn` is the right
// stick, and the board lies across from the start when it is pushed. `way` is the side that they lean to.
static Slid slide(const Course& c, const Feature& f, int level, double turn, double drift, Hands hands, double way = -1, bool steers = true, bool backwards = false, double edge = 0) {
    BoardSim b;
    Trials trials;
    trials.on[Trials::Rails] = steers;
    StickLean stick;
    Helper helper;
    helper.level = level;
    trials.ride(b.tune);
    b.tune.assist = Helper::assistOf(level);
    const double from = f.x0 + 0.5, middle = f.middle(from);
    const Ground at = c.sample(from, middle);
    const Vec3 down = onPlane({1, 0, 0}, at.normal) * (1 / length(onPlane({1, 0, 0}, at.normal))), right = cross(at.normal, down);
    b.reset(at.point, turn != 0 ? right * turn : down * (backwards ? -1.0 : 1.0));
    b.s.vel = down * 13 + right * drift;
    if (backwards) b.s.travel = -1;
    b.s.up = b.s.used = at.normal;
    b.s.braced = 1;
    stick.reset(down);
    std::deque<double> sees;  // what they do comes a fifth of a second after what they see
    Slid out;
    for (double t = 0; t < 4 && b.s.fall == Fall::None && b.s.pos.x < f.x1 - 0.3; t += DT) {
        sees.push_back(clamp(-1.2 * (b.s.pos.y - middle) - 1.6 * b.s.vel.y));
        Input raw;
        raw.twist = turn;
        raw.right = edge;
        if (t > 0.2) raw.lean = hands == Lean ? 0.5 * way : hands == Full ? way : hands == Catch ? sees[sees.size() - 25] : 0;
        const Ground g = c.beneath(b.s);
        if (!b.s.airborne && g.surface.hold > 0) break;
        b.step(helper.help(raw, stick.aim(raw, b.s, 0.185, DT), b.s, g, b.tune, DT), g, c, DT);
    }
    out.share = (b.s.pos.x - f.x0) / (f.x1 - f.x0 - 0.3);
    out.side = b.s.pos.y - middle;
    out.fall = b.s.fall;
    return out;
}

// Seconds until the board has turned this far, the right stick all the way over, in degrees. `where` is metal or the air.
static double turns(int board, int level, bool air, double far, bool swing = true, bool rails = true) {
    BoardSim b;
    Trials trials;
    trials.on[Trials::Swing] = swing;
    trials.on[Trials::Rails] = rails;
    trials.ride(b.tune);
    Boards::fit(b.tune, board);
    StickLean stick;
    Helper helper;
    helper.level = level;
    b.reset({0, 0, air ? 50.0 : 0.0}, {1, 0, 0}, 12);
    b.s.airborne = air;
    b.s.braced = 1;
    stick.reset({1, 0, 0});
    for (double t = 0; t < 4; t += DT) {
        Ground g;
        g.point = {b.s.pos.x, b.s.pos.y, 0};
        if (!air) { g.surface = surfaces::metal; g.over = {0, 1, 0}; }
        Input raw;
        raw.twist = 1;
        b.step(helper.help(raw, stick.aim(raw, b.s, 0.185, DT), b.s, g, b.tune, DT), g, DT);
        if (std::atan2(b.s.heading.y, b.s.heading.x) * 57.2958 > far) return t;
    }
    return 9;
}

int main() {
    const Course c(CourseId::Park);
    for (const Feature& f : c.features) {
        if ((f.kind != Feature::Box && f.kind != Feature::Rail) || f.bend || f.x1 - f.x0 < 7.5) continue;  // over the shortest ones at this speed before anybody has reacted
        const char* what = f.kind == Feature::Box ? "box" : "rail";
        for (int level : {int(Helper::Medium), int(Helper::Expert)}) {
            int goes = 0, tries = 0, dead = 0, caught = 0, slips = 0;
            double most = 0;
            for (double turn : {0.0, 1.0, -1.0}) for (bool back : {false, true}) {
                if (turn != 0 && back) continue;
                const double none = slide(c, f, level, turn, 0, Off, 1, true, back).side;
                for (double way : {-1.0, 1.0}) {
                    ++tries;
                    goes += (slide(c, f, level, turn, 0, Lean, way, true, back).side - none) * way > 0.1;
                    dead += std::fabs(slide(c, f, level, turn, 0, Lean, way, false, back).side - slide(c, f, level, turn, 0, Off, way, false, back).side) < 0.02;
                }
                for (double drift : {0.4, 0.7}) {
                    ++slips;
                    const Slid s = slide(c, f, level, turn, drift, Catch, 1, true, back);
                    caught += s.fall == Fall::None && s.share > 0.97 && std::fabs(s.side) < 0.35;
                    most = std::max(most, std::fabs(s.side));
                }
            }
            const bool lasts = f.x1 - f.x0 > 11;  // or it is over before a lean has carried them far
            CHECK((goes == tries || !lasts) && dead == tries, "the %s at %.0f m, %.0f m long, level %d: %d of %d leans move the board that way, and without the switch %d do nothing", what, f.x0, f.x1 - f.x0, level, goes, tries, dead);
            CHECK(caught == slips, "     %d of %d slips are caught by leaning against them, at most %.2f m off the middle at the end", caught, slips, most);
        }
        if (f.kind == Feature::Rail) {
            const Slid held = slide(c, f, Helper::Expert, 0, 0, Full), edged = slide(c, f, Helper::Expert, 0, 0, Lean, 1, true, false, 0.5);
            CHECK(f.x1 - f.x0 < 15 || held.share < 0.95, "     nobody is locked on: a lean held all the way slides or falls off after %.0f%%", 100 * held.share);
            CHECK(edged.fall != Fall::None, "     and carving on it is still a fall");
        }
    }

    // The boxes that swing from side to side are about keeping one's balance (Josh, 2027-01-02: "amazing"), and stay as they were.
    const Course avenue(CourseId::ParkAvenue);
    int waves = 0, same = 0;
    for (const Feature& f : avenue.features) if (f.hollow()) for (Hands hands : {Off, Lean, Full}) {
        const Slid now = slide(avenue, f, Helper::Medium, 0, 0.3, hands), before = slide(avenue, f, Helper::Medium, 0, 0.3, hands, -1, false);
        ++waves;
        same += now.share == before.share && now.side == before.side && now.fall == before.fall;
    }
    CHECK(waves >= 9 && same == waves, "on Park Avenue's wavy boxes %d of %d rides are the same to the last bit", same, waves);

    for (int level : {int(Helper::Medium), int(Helper::Expert)}) for (bool air : {false, true}) {
        const double far = air ? 50 : 80;
        double t[Boards::Count];
        for (int i = 0; i < Boards::Count; ++i) t[i] = turns(i, level, air, far);
        CHECK(t[Boards::Soft] < 0.92 * t[0] && t[Boards::Stiff] > 1.08 * t[0] && t[Boards::Wide] > 1.12 * t[0] && t[Boards::Race] > t[Boards::Wide] && t[Boards::Race] < 2 * t[0],
              "level %d, %.0f degrees %s: all-mountain %.2f s, soft %.2f, stiff %.2f, wide %.2f, race %.2f", level, far, air ? "in the air" : "on metal", t[0], t[1], t[2], t[3], t[4]);
    }
    const double now = turns(0, Helper::Expert, false, 80), before = turns(0, Helper::Expert, false, 80, true, false);
    CHECK(now < 0.6 * before, "a flat board on a rail comes across in %.2f s, where it took %.2f", now, before);
    CHECK(turns(0, Helper::Expert, true, 50) == turns(0, Helper::Expert, true, 50, false), "the first board turns in the air as it always has");
    std::printf("%s\n", failed ? "FAILED" : "all passed");
    return failed ? 1 : 0;
}
