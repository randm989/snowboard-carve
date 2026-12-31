// Three tries that start switched off: balancing on the tail or nose, landing with the board levelled, and a hand that saves. See Trials.h.
#include "../core/Trials.h"
#include <cstdio>
#include <initializer_list>
using namespace board;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf(good_ ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double DT = 1.0 / 120;
static double within(double v) { return std::max(-1.0, std::min(1.0, v)); }

static BoardSim with(std::initializer_list<Trials::Which> tries, double slope, double speed) {
    BoardSim b;
    Trials t;
    for (const Trials::Which w : tries) t.on[w] = true;
    t.ride(b.tune);
    b.reset({}, onPlane({1, 0, 0}, {std::sin(slope), 0, std::cos(slope)}), speed);
    return b;
}
static Ground even(const BoardSim& b, double slope, double depth = 0) { Ground g; g.normal = {std::sin(slope), 0, std::cos(slope)}; g.point = b.s.pos; g.surface.depth = depth; return g; }

struct Butter { bool up = true; double nose = 0, most = 0; };  // s with the nose up, and how far it got, rad
static Butter butter(bool on, double back, double depth = 0, double lasts = 6, double eases = 99) {
    BoardSim b = on ? with({Trials::Ends}, 0.15, 9) : with({}, 0.15, 9);
    b.s.sink = depth / 2;
    Butter r;
    for (double t = 0; t < lasts && b.s.fall == Fall::None; t += DT) {
        Input in;
        const bool holds = t > 0.5 && t < eases;
        in.fore = holds ? -back : 0; in.feet = holds ? -1 : 0; in.lean = 0.05;
        b.step(in, even(b, 0.15, depth), DT);
        if (b.s.reared > 0.1) r.nose += DT;
        r.most = std::max(r.most, b.s.reared);
    }
    r.up = b.s.fall == Fall::None;
    return r;
}

// Off a drop onto a slope, tipped over the tail (or the nose, `way` -1) in the air, and from then on trying to stay at `want` rad.
struct Tail { bool up = true; double landed = 0, held = 0; };
static Tail onEnd(bool on, double way, double slope, double lean, double want) {
    BoardSim b = on ? with({Trials::Ends}, 0, 12) : with({}, 0, 12);
    Tail r;
    double since = 0;
    for (double t = 0; t < 5 && b.s.fall == Fall::None; t += DT) {
        Ground g;
        g.point = {b.s.pos.x, 0, 0};
        if (b.s.pos.x > 3) { g.normal = {std::sin(slope), 0, std::cos(slope)}; g.point.z = -(b.s.pos.x - 3) * std::tan(slope) - 1.5; }
        const double high = b.s.reared * way;
        Input in;
        if (since == 0) in.fore = -way * lean;
        else if (want > 0) { in.fore = -way * within(0.6 - (high - want)); in.feet = -way * within(0.75 - 2.5 * (high - want)); }
        const bool flew = b.s.airborne;
        b.step(in, g, DT);
        if (since == 0 && flew && !b.s.airborne) { since = DT; r.landed = b.s.reared; }
        else if (since > 0) since += DT;
        if (since > 1 && b.s.reared * way > 0.2) r.held += DT;
    }
    r.up = b.s.fall == Fall::None;
    return r;
}

// Off a drop onto a slope, leaning back in the air.
static bool lands(std::initializer_list<Trials::Which> tries, double slope, double lean, double feet, bool hand) {
    BoardSim b = with(tries, 0, 12);
    bool down = false;
    for (double t = 0; t < 5 && b.s.fall == Fall::None; t += DT) {
        Ground g;
        g.point = {b.s.pos.x, 0, 0};
        if (b.s.pos.x > 3) { g.normal = {std::sin(slope), 0, std::cos(slope)}; g.point.z = -(b.s.pos.x - 3) * std::tan(slope) - 1.5; }
        Input in;
        if (!down) { in.fore = lean; in.feet = feet; }
        in.handLeft = hand;
        const bool flew = b.s.airborne;
        b.step(in, g, DT);
        down = down || (flew && !b.s.airborne);
    }
    return b.s.fall == Fall::None;
}

// Leaning far more than the edge holds for a while, or far too much edge.
struct Save { bool up = true; double speed = 0; };
static Save tips(bool on, bool hand, double lean, double edge, double lasts) {
    BoardSim b = on ? with({Trials::Saves}, 0.2, 11) : with({}, 0.2, 11);
    for (double t = 0; t < 6 && b.s.fall == Fall::None; t += DT) {
        const bool now = t > 0.3 && t < 0.3 + lasts;
        Input in;
        in.lean = now ? lean : 0.1; in.right = now ? edge : 0.1;
        in.handLeft = in.handRight = hand;
        b.step(in, even(b, 0.2), DT);
    }
    return {b.s.fall == Fall::None, length(b.s.vel)};
}

int main() {
    const Tuning plain;
    CHECK(plain.rears == 0 && plain.levels == 0 && plain.handSaves == 0 && !Trials().on[Trials::Ends] && !Trials().on[Trials::Level] && !Trials().on[Trials::Saves], "all three start switched off");

    const Butter none = butter(false, 0.7), little = butter(true, 0.3), good = butter(true, 0.7), much = butter(true, 1), saved = butter(true, 1, 0, 6, 1.6), deep = butter(true, 0.7, 0.4);
    CHECK(none.nose == 0 && none.up, "switched off the nose stays down");
    CHECK(little.up && little.nose < 0.3, "leaning back too little, the nose won't stay up: %.1f s", little.nose);
    CHECK(good.up && good.nose > 4.5, "over the back foot, it stays up for %.1f of 5.5 s", good.nose);
    CHECK(much.up && much.most > good.most + 0.25, "the farther back, the higher it stands: %.0f degrees, then %.0f", good.most * 57.3, much.most * 57.3);
    CHECK(saved.up && saved.nose < 2, "and it comes down when they let the front foot down");
    const Tail before = onEnd(false, 1, 0.35, 0.6, 0), rides = onEnd(true, 1, 0.35, 0.6, 0), holds = onEnd(true, 1, 0.35, 0.6, 0.6), nose = onEnd(true, -1, 0.1, 1, 0.6), over = onEnd(true, 1, 0.5, 1, 0);
    CHECK(!before.up && rides.up && rides.landed > 0.4, "landing %.0f degrees up on the tail was a fall, and is now ridden out", rides.landed * 57.3);
    CHECK(holds.up && holds.held > 1.5, "or held there: %.1f s", holds.held);
    CHECK(nose.up && nose.landed < -0.2 && nose.held > 1.5, "the same on the nose, from %.0f degrees: %.1f s", -nose.landed * 57.3, nose.held);
    CHECK(!over.up, "but landing far too far back is still a fall");
    CHECK(deep.up && deep.nose < 0.1, "in deep snow the tail sinks instead");

    const auto level = {Trials::Level}, both = {Trials::Level, Trials::Saves};
    CHECK(!lands({}, 0.5, -0.5, 1, false) && !lands(level, 0.5, -0.5, 0, false) && lands(level, 0.5, -0.5, 1, false), "leaning back onto 29 degrees, pushing the front foot down saves the landing, and only with the switch on");
    CHECK(lands(level, 0.35, 0, 0, false) && !lands(level, 0.35, 0, -1, false), "the wrong foot spoils one that was fine");
    CHECK(!lands(level, 0.65, -0.5, 1, false) && lands(both, 0.65, -0.5, 1, true), "steeper still, it takes a hand on the snow as well");

    const Save bare = tips(true, false, 0.95, 0.12, 1.5), old = tips(false, true, 0.95, 0.12, 1.5), now = tips(true, true, 0.95, 0.12, 1.5), brief = tips(true, true, 0.95, 0.12, 0.3), tired = tips(true, true, 0.95, 0.12, 6);
    CHECK(!bare.up && !old.up && now.up, "leaning too far for 1.5 s: down without a hand, down with one as it was, up with one that pushes");
    CHECK(now.speed < brief.speed - 0.5, "it costs speed: %.1f m/s against %.1f", now.speed, brief.speed);
    CHECK(!tired.up, "but not for ever, the arm gives way");
    CHECK(!tips(true, true, 0.15, 0.9, 0.8).up, "and it's no help against too much edge");
    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
