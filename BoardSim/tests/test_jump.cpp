// The jump button: how high and how long, how far a wind-up spins, what the surface takes away, and that a
// ride which never touches it is not changed by it.
//   BoardSim/check.sh jump
#include "../core/Courses.h"
#include "../core/GameUi.h"
#include "../core/RiderPose.h"
#include "rides.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120, degrees = 57.29578;

struct Jump { double high = 0, air = 0, turned = 0; int landings = 0; Fall fall = Fall::None; State end; double lowest = 9; bool sound = true; };
struct Try { double speed = 12, hold = 0.6, twist = 0; Surface on; double back = 1; double drop = 1e9; };  // drop: where the slope ends in a ledge, m

static Jump jump(const Try& t) {
    const double slope = 0.2;
    const Vec3 n{std::sin(slope), 0, std::cos(slope)};
    BoardSim b;
    b.tune.windBack = t.back;
    b.reset({}, {std::cos(slope), 0, -std::sin(slope)}, t.speed);
    rider::Animator body;
    Jump j;
    bool flew = false;
    for (int i = 0; i < 120 * 4 && b.s.fall == Fall::None; ++i) {
        Input in;
        in.jump = i >= 60 && i < 60 + int(t.hold * 120 + 0.5);
        in.twist = in.jump ? t.twist : 0;
        Ground g;
        g.point = {b.s.pos.x, b.s.pos.y, -std::tan(slope) * b.s.pos.x - (b.s.pos.x > t.drop ? 1 : 0)};
        g.normal = n;
        g.surface = t.on;
        const Vec3 was = b.s.heading;
        b.step(in, g, DT);
        j.turned += std::atan2(dot(cross(b.s.up, was), b.s.heading), dot(was, b.s.heading));
        if (b.s.airborne) j.air += DT, j.high = std::max(j.high, dot(b.s.pos - g.point, n));
        j.landings += flew && !b.s.airborne;
        flew = b.s.airborne;
        if (i % 2) {
            body.update(b.s, in, b.tune, 2 * DT);
            j.lowest = std::min(j.lowest, body.figure().hips.z);
            for (const auto& bone : body.pose) j.sound = j.sound && std::isfinite(length(bone.pos)) && length(bone.pos) < 3;
        }
    }
    j.fall = b.s.fall;
    j.end = b.s;
    j.turned *= degrees;
    return j;
}

// The halfpipe of the big park, from on its wall, already down for the jump, to a second after landing.
struct Air { bool flew = false; double side = 0, over = 0, across = 0, most = 0, after = 0; Fall fall = Fall::None; };
static Air pipe(double from, double climb, double along, double letGo, double wall, bool strong = true) {
    static const Course park(CourseId::BigPark);
    BoardSim b;
    Trials trials; trials.on[Trials::Legs] = strong; trials.ride(b.tune);
    Ground g = park.sample(430, from * wall);
    const Vec3 along1 = onPlane({1, 0, 0}, g.normal), ax = along1 * (1 / length(along1)), ay = cross(g.normal, ax) * wall;
    const Vec3 v = ax * along + ay * climb;
    b.reset(g.point, v, length(v) * ridePace);
    b.s.up = g.normal; b.s.heading = v * (1 / length(v)); b.s.load = b.tune.gravity; b.s.coil = 1;
    const double lip = park.hill(440, 9) - park.hill(440, 0);
    Air a;
    for (double t = 0; t < 4 && a.after < 1 && b.s.fall == Fall::None; t += DT) {
        g = park.sample(b.s.pos.x, b.s.pos.y);
        // Keeps the uphill edge in just enough not to be swept down, and nothing in the air.
        const Vec3 right = cross(b.s.up, b.s.heading);
        const double speed = std::max(5.0, length(b.s.vel) / ridePace);
        const double edge = b.s.airborne ? 0 : std::max(-0.35, std::min(0.35, b.tune.gravity * right.z * 9 / (speed * speed)));
        Input in;
        in.jump = t < letGo;
        (edge > 0 ? in.right : in.left) = std::pow(std::fabs(edge) / 1.05, 1 / 1.3);
        in.lean = b.s.airborne ? 0 : std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
        const bool was = b.s.airborne;
        b.step(in, g, park, DT);
        if (!a.flew && was && !b.s.airborne && b.s.airTime > 0.1) {
            a.flew = true;
            a.side = b.s.pos.y * wall;
            a.across = std::atan2(std::fabs(dot(b.s.vel, cross(b.s.up, b.s.heading))), std::fabs(dot(b.s.vel, b.s.heading))) * degrees;
        }
        a.over = std::max(a.over, b.s.pos.z - park.hill(b.s.pos.x, 0) - lip);
        if (a.flew) a.after += DT, a.most = std::max(a.most, b.s.load / b.tune.gravity);
    }
    a.fall = b.s.fall;
    return a;
}

// Off the last jump of the big park, doing something from the lip on. How far the board is off the landing's own tilt as it
// comes down, nose up positive, and how the ride goes on for a second.
struct Kick { double air = 0, off = 0, turned = 0, back = 0, strain = 0; Fall fall = Fall::None; };
template <class F> static Kick kick(double speed, bool moves, F what) {
    static const Course park(CourseId::BigPark);
    constexpr double lip = 256;
    BoardSim b;
    Trials trials; trials.on[Trials::Air] = moves; trials.ride(b.tune);
    const Ground g = park.sample(lip - 6, 8);
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
    Kick k;
    int down = 0;
    for (int i = 0; i < 1200 && b.s.fall == Fall::None && down < 120; ++i) {
        Input in;
        const bool flies = b.s.airborne && b.s.airTime > 0.05;
        if (!down && b.s.pos.x > lip) in = what(b.s);
        const Vec3 was = b.s.heading;
        b.step(in, park.beneath(b.s.pos), park, DT);
        if (flies && b.s.airborne) k.turned = std::max(k.turned, std::fabs(std::atan2(b.s.heading.y, b.s.heading.x)) * degrees), k.back = std::fabs(std::atan2(b.s.heading.y, b.s.heading.x)) * degrees;
        if (flies && !b.s.airborne) k.air = b.s.airTime, k.off = std::asin(dot(park.beneath(b.s.pos).normal, was)) * degrees;
        if (k.air > 0) ++down, k.strain = std::max(k.strain, b.s.foreStrain);
    }
    k.fall = b.s.fall;
    return k;
}

int main() {
    Try plain;
    const Jump full = jump(plain);
    CHECK(full.landings == 1 && full.fall == Fall::None && full.high > 0.35 && full.high < 0.5, "a full hop: %.2f m high, %.2f s in the air", full.high, full.air);
    CHECK(full.sound && full.lowest < 0.7, "and the body gets down for it, hips at %.2f m", full.lowest);
    CHECK(std::fabs(full.turned) < 0.01, "with no wind-up it does not turn");
    Try tap = plain; tap.hold = 0.1;
    const Jump quick = jump(tap);
    CHECK(quick.landings == 1 && quick.high > 0.1 && quick.high < 0.7 * full.high, "a tap is a small one: %.2f m", quick.high);
    for (double speed : {4.0, 12.0, 22.0}) for (double way : {1.0, -1.0}) {
        Try t = plain; t.speed = speed; t.twist = way;
        const Jump j = jump(t);
        CHECK(j.fall == Fall::None && std::fabs(j.turned + 180 * way) < 12 && j.end.spun * way < -2.4, "wound up %s at %2.0f m/s it comes undone the other way, %.0f degrees, and rides on", way > 0 ? "right" : "left", speed, j.turned);
    }
    { Try t = plain; t.twist = 1; t.back = -1; CHECK(jump(t).turned > 160, "switched, it spins the way it was twisted"); }
    { Try t = plain; t.twist = 1; t.on = surfaces::metal; const Jump j = jump(t); CHECK(std::fabs(j.end.spun) * degrees < 60, "metal gives the feet little to turn against: %.0f degrees in the air", -j.end.spun * degrees); }
    { Try t = plain; t.on = surfaces::medium; const Jump j = jump(t); CHECK(j.high > 0.1 && j.high < 0.8 * full.high, "soft snow swallows some of it: %.2f m", j.high); }
    { Try t = plain; t.on = surfaces::deep; CHECK(jump(t).high < 0.8 * full.high, "and deep snow more"); }

    {   // Let go in the air, there is nothing to push against, and none of it is left over for the landing.
        Try t = plain; t.speed = 15; t.drop = 10; t.hold = 0.25; t.twist = 1;
        const Jump j = jump(t);
        CHECK(j.landings == 1 && std::fabs(j.turned) < 5, "let go after the lip it does nothing: %.0f degrees, %d landing", j.turned, j.landings);
    }

    {   // Small and medium jumps out of the halfpipe come back down on the wall they left, pointing the way they go.
        int all = 0, wall = 0, straight = 0, up = 0, wasWall = 0, wasStraight = 0; double low = 99, high = 0, most = 0, over = 0;
        for (double from : {6.8, 7.6}) for (double climb : {4.0, 5.0, 6.0, 7.0}) for (double along : {2.0, 4.0, 6.0}) for (double letGo : {0.0, 0.1, 0.2}) for (double side : {-1.0, 1.0}) {
            const Air a = pipe(from, climb, along, letGo, side), old = pipe(from, climb, along, letGo, side, false);
            ++all; wall += a.flew && a.side > 7 && a.side < 9; straight += a.flew && a.across < 25; up += a.fall == Fall::None;
            wasWall += old.flew && old.side > 7 && old.side < 9; wasStraight += old.flew && old.across < 25;
            low = std::min(low, a.side); high = std::max(high, a.side); most = std::max(most, a.most); over = std::max(over, a.over);
        }
        CHECK(wall >= 0.97 * all, "halfpipe jumps up to %.1f m over the edge land back on the wall, %.1f to %.1f m out with the edge at 9: %d of %d, %d without the switch", over, low, high, wall, all, wasWall);
        CHECK(straight >= 0.8 * all && most < 5, "with the board along the way they go, %d of %d, %d without, and softly, %.1f g at most", straight, all, wasStraight, most);
        CHECK(up >= 0.8 * all, "and still standing a second later, %d of %d", up, all);
        const Air a = pipe(7.6, 5, 4, 0.1, 1), b = pipe(7.6, 5, 4, 0.1, -1);
        CHECK(std::fabs(a.side - b.side) < 0.05, "the same on both walls, %.2f and %.2f m", a.side, b.side);
    }

    int same = 0, count = 0;
    for (const Ride& r : rides) { const State s = play(r).s; same += !s.hopped && s.coil == 0; ++count; }
    CHECK(same == count, "a ride without the button never jumps, %d of %d", same, count);

    // The button.
    State state;
    const Course hill(CourseId::BunnyHill);
    ui::RideView view;
    view.state = &state; view.course = &hill;
    ui::GameUi menu;
    const auto step = [&](uint32_t pressed, uint32_t held, const char* key = nullptr, bool down = false) { ui::MenuInput in; in.hasPad = true; in.pressed = pressed; in.held = held; in.jumping = down; if (key) in.keys = {key}; return menu.update(in, view, 1.0 / 60); };
    menu.startRide(1);
    step(0, 0);
    step(ui::Cross, ui::Cross); CHECK(menu.jumping(), "Cross gets ready");
    step(0, ui::Cross); CHECK(menu.jumping(), "for as long as it is held");
    step(0, 0); CHECK(!menu.jumping(), "and lets go");
    step(0, 0, "SpaceBar", true); step(0, 0, nullptr, true); CHECK(menu.jumping(), "Space does the same");
    step(0, 0); CHECK(!menu.jumping(), "and lets go");
    step(ui::Options, 0); step(ui::Cross, ui::Cross); step(0, ui::Cross);
    CHECK(!menu.paused() && !menu.jumping(), "the press that leaves the menu is not a jump");
    step(0, 0);
    view.finish = 20;
    step(0, 0);
    CHECK(!step(ui::Cross, ui::Cross).restart && menu.jumping(), "a jump over the finish line does not start again");
    for (int i = 0; i < 90; ++i) step(0, 0);
    CHECK(step(ui::Cross, ui::Cross).restart && !menu.jumping(), "but a press after it does");

    std::printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    {   // Moving in the air.
        const auto leans = [](double fore) { return [fore](const State&) { Input in; in.fore = fore; return in; }; };
        const Kick old = kick(15, false, leans(0.4)), still = kick(15, true, leans(0)), slight = kick(15, true, leans(0.4)), back = kick(15, true, leans(-1));
        CHECK(slight.fall == Fall::None && std::fabs(slight.off) < 12 && std::fabs(slight.off) < 0.6 * old.off, "a slight lean forward off a kicker lands within %.0f degrees of the landing's tilt; %.0f with hands off, %.0f before", slight.off, still.off, old.off);
        CHECK(back.off > still.off + 10, "and leaning back lands on the tail, %.0f degrees off", back.off);
        const auto twists = [](double much, double until) { return [=](const State& s) { Input in; in.twist = s.airTime < until ? much : 0; return in; }; };
        const Kick full = kick(18, true, twists(1, 0.45)), half = kick(18, true, twists(0.5, 0.45)), none = kick(18, false, twists(1, 0.45));
        CHECK(full.turned > 55 && full.turned < 75 && half.turned > 0.4 * full.turned && half.turned < 0.6 * full.turned && none.turned < 2, "in the air a full twist turns the board %.0f degrees, half of one %.0f, and before it was %.0f", full.turned, half.turned, none.turned);
        CHECK(full.back < 3 && full.fall == Fall::None, "let go, it comes back to %.0f degrees, so nothing keeps turning", full.back);
    }
    {   // The board has a top speed there, and gets to it and out of it gradually, however the stick is thrown about.
        BoardSim b; b.reset({}, {1, 0, 0}, 8); b.s.airborne = true; b.s.pos.z = 40;
        double fastest = 0, jolt = 0, was = 0, going = 0, before = 0, late = 0;
        for (int i = 0; i < 240; ++i) {
            Input in; in.twist = i < 90 ? 1 : -1;
            b.step(in, Ground{}, DT);
            const double goes = (b.s.shifty - was) / DT;
            was = b.s.shifty;
            fastest = std::max(fastest, std::fabs(goes)); jolt = std::max(jolt, std::fabs(goes - going) / DT);
            going = goes;
            if (i == 89) before = b.s.shifty;
            if (late == 0 && i >= 90 && b.s.shifty < -0.9 * b.tune.airTwist) late = (i - 89) * DT;
        }
        CHECK(before > 0.98 * b.tune.airTwist && fastest < 1.01 * b.tune.airTwistSpeed && jolt < 1.1 * b.tune.airTwistSpeed / b.tune.getsGoing, "the board turns under them at %.0f degrees a second at most and takes a moment to turn round", fastest * degrees);
        CHECK(late > 0.4 && late < 1 && std::fabs(b.s.shifty + b.tune.airTwist) < 0.01, "from one side to the other in %.2f s, and it stops there", late);
    }
    {   // The twist that wound up a spin may be held on to without undoing it.
        const auto spin = [](bool held) { BoardSim b; b.reset({}, {1, 0, 0}, 8); for (int i = 0; i < 500 && !(i > 130 && !b.s.airborne); ++i) { Input in; in.jump = i < 72; in.twist = i < 72 || held ? 1 : 0; b.step(in, Ground{}, DT); } return b.s.spun * degrees; };
        const double let = spin(false), held = spin(true);
        CHECK(std::fabs(let) > 100 && std::fabs(held - let) < 5, "a wound-up spin turns %.0f degrees, and %.0f with the stick still held", let, held);
    }
    return failed != 0;
}
