// Three tries, of which the first starts switched on: balancing on the tail or nose, landing with the board levelled, and a hand that saves. See Trials.h.
#include "../core/Courses.h"
#include "../core/Glides.h"
#include "../core/Helper.h"
#include "../core/Pilot.h"
#include "../core/StickLean.h"
#include "../core/Trials.h"
#include <cstdio>
#include <initializer_list>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf(good_ ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double DT = 1.0 / 120;
static double within(double v) { return std::max(-1.0, std::min(1.0, v)); }

static BoardSim with(std::initializer_list<Trials::Which> tries, double slope, double speed) {
    BoardSim b;
    Trials t;
    t.on[Trials::Ends] = t.on[Trials::Level] = t.on[Trials::Saves] = false;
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
        const double high = b.s.reared * way / (way < 0 ? b.tune.rearNose : 1);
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

// Slowly down an easy hill with real sticks as the camera sees them: up on one end (`way` 1 is the tail), then the board turned
// by `turns` rad and held there until it's let down. `edge` is how well an expert sets the edge under a sideways board, -1 for the wrong one.
struct Slow { bool up = true; double held = 0, turned = 0; };
static Slow sideways(int level, double way, double turns, double edge = 1) {
    BoardSim b = with({Trials::Ends}, 0.1, 5);
    b.tune.assist = Helper::assistOf(level);
    Helper helper; helper.level = level; helper.holds = helper.whips = true;
    StickLean sticks; sticks.onScreen = true; sticks.reset(b.s.heading);
    const Ground flat = even(b, 0.1);
    Slow r;
    Vec3 was = b.s.heading;
    for (double t = 0; t < 5 && b.s.fall == Fall::None; t += DT) {
        Ground g = flat;
        g.point = {b.s.pos.x, b.s.pos.y, -b.s.pos.x * std::tan(0.1)};
        const bool up = t > 0.5 && t < 2.6;
        Input raw;
        if (up) { raw.fore = -way * within(0.65 + 0.8 * (0.5 - b.s.reared * way)); raw.feet = -way; }
        const double off = turns - r.turned;
        if (t > 1 && t < 2.8 && std::fabs(off) > 0.12) raw.twist = within(2.2 * off);
        if (level == Helper::Expert) {
            const double set = within(-0.25 * dot(b.s.vel, cross(b.s.up, b.s.heading))) * edge;
            raw.right = std::max(0.0, set); raw.left = std::max(0.0, -set);
        }
        const Input aimed = sticks.aim(raw, b.s, 0.1, DT);
        b.step(helper.help(raw, aimed, b.s, g, b.tune, DT), g, DT);
        r.turned += std::asin(within(dot(cross(was, b.s.heading), b.s.up)));
        was = b.s.heading;
        const Vec3 path = b.s.vel * (1 / std::max(0.1, length(b.s.vel)));
        if (b.s.reared * way > 0.12 && std::fabs(dot(path, b.s.heading)) < 0.7) r.held += DT;
    }
    r.up = b.s.fall == Fall::None;
    return r;
}

// Ordinary riding on three runs that have bumps, landings and trees, by a rider who also does what players do with their weight. How often they fall.
static int falls(std::initializer_list<Trials::Which> tries, const Course& c, int habit) {
    int down = 0;
    for (unsigned seed = 1; seed <= 6; ++seed) {
        BoardSim b = with(tries, 0, 0);
        const auto put = [&](double x) { const Ground g = c.sample(x, c.trackCentre(x)); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6); };
        const auto hires = [&](unsigned n) { return std::make_unique<Pilot>(c, skills::expert, n); };
        put(8);
        auto pilot = hires(seed);
        for (int i = 0; i < 120 * 60; ++i) {
            Input in = (*pilot)(b.s, DT);
            if (habit == 1) { in.fore -= 0.35; in.feet -= 0.6; }  // sits back
            if (habit == 2 && i % 360 < 42) { in.fore = 0.5; in.feet = 1; }  // swings the tail round
            b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, DT);
            const bool fell = b.s.fall != Fall::None;
            down += fell;
            if (fell || b.s.pos.x > c.length - 40) { put(fell && b.s.pos.x < c.length - 60 ? b.s.pos.x + 8 : 8); pilot = hires(seed + unsigned(i)); }
        }
    }
    return down;
}

// Along the long box of The Backyards with hands that don't push the sticks all the way: back or up on both (`way` 1 or -1), and a twist.
struct Boxed { bool up = true; double high = 0, times[5] = {}, crooked = 0; };
static Boxed boxed(const Course& c, int level, double way, double twist) {
    const Feature* box = nullptr;
    for (const Feature& f : c.features) if (f.kind == Feature::Box && (!box || f.x1 - f.x0 > box->x1 - box->x0)) box = &f;
    const double x = box->x0 + 0.3, y = box->middle(x);
    BoardSim b = with({Trials::Ends}, 0, 0);
    b.tune.assist = Helper::assistOf(level);
    const Ground g = c.sample(x, y);
    b.reset({x, y, g.point.z + box->height}, onPlane({1, 0, 0}, g.normal), 7);
    Helper helper; helper.level = level;
    StickLean sticks; sticks.reset(b.s.heading);
    Glide glide;
    Boxed r;
    for (double t = 0; t < 4 && b.s.pos.x < box->x1 - 0.3 && b.s.fall == Fall::None; t += DT) {
        const StickLean::Feet feet = StickLean::feet(t > 0.5 && t < 1 ? twist : 0, t > 0.15 ? -0.75 * way : 0);
        Input raw;
        raw.twist = feet.twist; raw.feet = feet.press; raw.fore = t > 0.15 ? -0.8 * way : 0;
        const Input aimed = sticks.aim(raw, b.s, 0.185, DT);
        b.step(helper.help(raw, aimed, b.s, c.beneath(b.s), b.tune, DT), c.sample(b.s.pos.x, b.s.pos.y), c, DT);
        glide.step(b.s, c.beneath(b.s).surface, DT);
        r.times[glide.kind()] += DT;
        if (glide.crooked() && glide.kind() >= Glide::TailButter) r.crooked += DT;
        r.high = std::max(r.high, std::fabs(b.s.reared));
    }
    r.up = b.s.fall == Fall::None;
    return r;
}

// Off the jumps of Boarder Cross and Big Park with both sticks held over from the lip on and let go 0.6 s after the landing, as people do who lean back to
// land. How many of them fall, not counting what they ride into afterwards, as nobody steers here.
struct Landed { int falls = 0, of = 0; };
static Landed landsWith(std::initializer_list<Trials::Which> tries, double sticks) {
    Landed r;
    for (const CourseId id : {CourseId::BoarderCross, CourseId::BigPark}) {
        const Course c(id);
        for (double x = 20; x < c.length - 120; x += 40) for (const double speed : {15.0, 20.0}) for (const int board : {int(Boards::AllMountain), int(Boards::Race)}) {
            BoardSim b = with(tries, 0, 0);
            Boards::fit(b.tune, board);
            b.tune.assist = Helper::assistOf(Helper::Medium);
            const Ground g = c.sample(x, c.trackCentre(x));
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
            b.s.board = board;
            Helper helper; helper.level = Helper::Medium;
            StickLean hands; hands.reset(b.s.heading);
            double air = 0, since = 0;
            for (double t = 0; t < 7 && since < 3 && b.s.fall == Fall::None; t += DT) {
                if (b.s.airborne) air += DT; else if (since == 0) air = 0;
                const double over = since > 0 ? since < 0.6 : air > 0.05;
                const StickLean::Feet feet = StickLean::feet(0, over * sticks);
                Input raw;
                raw.twist = feet.twist; raw.feet = feet.press; raw.fore = over * sticks;
                if (!b.s.airborne) raw.lean = within(-0.1 * (b.s.pos.y - c.trackCentre(b.s.pos.x)));
                const Input aimed = hands.aim(raw, b.s, 0.185, DT);
                b.step(helper.help(raw, aimed, b.s, c.beneath(b.s), b.tune, DT), c.sample(b.s.pos.x, b.s.pos.y), c, DT);
                if (since > 0 || (air > 0.25 && !b.s.airborne)) since += DT;
            }
            r.of += since > 0;
            r.falls += since > 0 && b.s.fall != Fall::None && b.s.fall != Fall::Collided;
        }
    }
    return r;
}

int main() {
    const Tuning plain;
    CHECK(plain.rears == 0 && plain.levels == 0 && plain.handSaves == 0 && Trials().on[Trials::Ends] && !Trials().on[Trials::Level] && !Trials().on[Trials::Saves], "the balance starts on, and the other two switched off");

    const Butter none = butter(false, 0.7), little = butter(true, 0.3), good = butter(true, 0.7), much = butter(true, 1), saved = butter(true, 1, 0, 6, 1.6), deep = butter(true, 0.7, 0.4);
    CHECK(none.nose == 0 && none.up, "switched off the nose stays down");
    CHECK(little.up && little.nose < 0.3, "leaning back too little, the nose won't stay up: %.1f s", little.nose);
    CHECK(good.up && good.nose > 4.5, "over the back foot, it stays up for %.1f of 5.5 s", good.nose);
    CHECK(much.up && much.most > good.most + 0.25, "the farther back, the higher it stands: %.0f degrees, then %.0f", good.most * 57.3, much.most * 57.3);
    CHECK(saved.up && saved.nose < 2, "and it comes down when they let the front foot down");
    const Tail before = onEnd(false, 1, 0.35, 0.6, 0), rides = onEnd(true, 1, 0.35, 0.6, 0), holds = onEnd(true, 1, 0.35, 0.6, 0.6), nose = onEnd(true, -1, 0.1, 1, 0.6), over = onEnd(true, 1, 0.5, 1, 0);
    CHECK(!before.up && rides.up && rides.landed > 0.4, "landing %.0f degrees up on the tail was a fall, and is now ridden out", rides.landed * 57.3);
    CHECK(holds.up && holds.held > 1.5, "or held there: %.1f s", holds.held);
    CHECK(nose.up && nose.landed < -0.2 * plain.rearNose && nose.held > 1.5, "the same on the nose, from %.0f degrees: %.1f s", -nose.landed * 57.3, nose.held);
    CHECK(!over.up, "but landing far too far back is still a fall");
    for (const double sticks : {-1.0, -0.7, 1.0}) {
        const Landed off = landsWith({}, sticks), ends = landsWith({Trials::Ends}, sticks);
        CHECK(off.of > 40 && ends.falls <= off.falls + 2, "landing real jumps with both sticks %.0f%% %s is no worse for it: %d of %d fall, and %d of %d without", std::fabs(sticks) * 100, sticks < 0 ? "back" : "up", ends.falls, ends.of, off.falls, off.of);
    }
    const Course park(CourseId::Park);
    for (const int hands : {Helper::Medium, Helper::Expert}) {
        const Boxed flat = boxed(park, hands, 0, 0), tail = boxed(park, hands, 1, 0), front = boxed(park, hands, -1, 0), crooked = boxed(park, hands, 1, 0.7);
        const char* name = Helper::nameOf(hands);
        CHECK(flat.up && flat.high < 0.03 && flat.times[Glide::FiftyFifty] > 1 && flat.times[Glide::TailButter] + flat.times[Glide::NoseButter] == 0, "%s: straight along a box is a 50-50 and nothing else", name);
        CHECK(tail.up && tail.high > 0.35 && tail.times[Glide::TailButter] > 0.7 && tail.times[Glide::NoseButter] == 0, "%s: both sticks most of the way back is a tail butter on it, %.0f degrees up", name, tail.high * 57.3);
        CHECK(front.up && front.times[Glide::NoseButter] > 0.7 && front.times[Glide::TailButter] == 0, "%s: both up is a nose butter, %.0f degrees", name, front.high * 57.3);
        CHECK(crooked.up && crooked.crooked > 0.4 && crooked.times[Glide::NoseButter] == 0, "%s: and twisted it is a crooked one, for %.1f s", name, crooked.crooked);
    }
    CHECK(deep.up && deep.nose < 0.1, "in deep snow the tail sinks instead");

    for (const int hands : {Helper::Medium, Helper::Expert}) for (const double way : {1.0, -1.0}) {
        const char* name = Helper::nameOf(hands), *end = way > 0 ? "tail" : "nose";
        const Slow left = sideways(hands, way, 1.57), right = sideways(hands, way, -1.57), half = sideways(hands, way, 3.14);
        CHECK(left.up && right.up && std::min(left.held, right.held) > 0.8, "%s, slowly: on the %s with the board across, held %.1f and %.1f s", name, end, left.held, right.held);
        CHECK(half.up && std::fabs(half.turned - 3.14) < 0.7, "%s: half a turn on the %s and off backward, %.0f degrees", name, end, half.turned * 57.3);
    }
    const Slow tail = sideways(Helper::Expert, 1, 1.57, -1), front = sideways(Helper::Expert, -1, 1.57, -1);
    CHECK(!tail.up && tail.held + front.held < 0.8, "but the wrong edge won't hold it there: %.1f and %.1f s, and a fall on the tail", tail.held, front.held);

    const auto level = {Trials::Level}, both = {Trials::Level, Trials::Saves};
    CHECK(!lands({}, 0.5, -0.5, 1, false) && !lands(level, 0.5, -0.5, 0, false) && lands(level, 0.5, -0.5, 1, false), "leaning back onto 29 degrees, pushing the front foot down saves the landing, and only with the switch on");
    CHECK(lands(level, 0.35, 0, 0, false) && lands(level, 0.35, 0, -1, false), "the wrong foot spoils nothing that was fine");
    CHECK(!lands(level, 0.65, -0.5, 1, false) && lands(both, 0.65, -0.5, 1, true), "steeper still, it takes a hand on the snow as well");

    const Save bare = tips(true, false, 0.95, 0.12, 1.5), old = tips(false, true, 0.95, 0.12, 1.5), now = tips(true, true, 0.95, 0.12, 1.5), brief = tips(true, true, 0.95, 0.12, 0.3), tired = tips(true, true, 0.95, 0.12, 6);
    CHECK(!bare.up && !old.up && now.up, "leaning too far for 1.5 s: down without a hand, down with one as it was, up with one that pushes");
    CHECK(now.speed < brief.speed - 0.5, "it costs speed: %.1f m/s against %.1f", now.speed, brief.speed);
    CHECK(!tired.up, "but not for ever, the arm gives way");
    CHECK(!tips(true, true, 0.15, 0.9, 0.8).up, "and it's no help against too much edge");

    const Course runs[] = {Course(CourseId::BigPark), Course(CourseId::TreeRun), Course(CourseId::Powder), Course(CourseId::BoarderCross)};
    const char* habits[] = {"rides as ever", "sits back", "swings the tail"};
    for (int habit = 0; habit < 3; ++habit) {
        int off = 0, ends = 0, all = 0;
        for (const Course& c : runs) {
            off += falls({}, c, habit); ends += falls({Trials::Ends}, c, habit); all += falls({Trials::Ends, Trials::Level, Trials::Saves}, c, habit);
        }
        CHECK(std::max(ends, all) <= off + 4, "ordinary riding gets no harder, a rider who %s: %d falls without them, %d with balance, %d with all three", habits[habit], off, ends, all);
    }
    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
