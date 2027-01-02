// The jump button: how high and how long, how far a wind-up spins, what the surface takes away, and that a
// ride which never touches it is not changed by it.
//   BoardSim/check.sh jump
#include "../core/Courses.h"
#include "../core/GameUi.h"
#include "../core/RiderPose.h"
#include "../core/StickLean.h"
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

// The halfpipe of the big park, from on its wall, already down for the jump or, with letGo below 0, without one, to a second after landing.
struct Air { bool flew = false; double side = 0, over = 0, across = 0, most = 0, after = 0; Fall fall = Fall::None; };
static Air pipe(double from, double climb, double along, double letGo, double wall, bool strong = true) {
    static const Course park(CourseId::BigPark);
    BoardSim b;
    Trials trials; trials.on[Trials::Legs] = strong; trials.ride(b.tune);
    Ground g = park.sample(662, from * wall);
    const Vec3 along1 = onPlane({1, 0, 0}, g.normal), ax = along1 * (1 / length(along1)), ay = cross(g.normal, ax) * wall;
    const Vec3 v = ax * along + ay * climb;
    b.reset(g.point, v, length(v) * ridePace);
    b.s.up = g.normal; b.s.heading = v * (1 / length(v)); b.s.load = b.tune.gravity; b.s.coil = letGo < 0 ? 0 : 1; b.s.held = 0.6;
    const double lip = park.hill(672, 8.5) - park.hill(672, 0);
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
    constexpr double lip = 357;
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
            ++all; wall += a.flew && a.side > 6.5 && a.side < 8.5; straight += a.flew && a.across < 25; up += a.fall == Fall::None;
            wasWall += old.flew && old.side > 6.5 && old.side < 8.5; wasStraight += old.flew && old.across < 25;
            low = std::min(low, a.side); high = std::max(high, a.side); most = std::max(most, a.most); over = std::max(over, a.over);
        }
        CHECK(wall >= 0.97 * all, "halfpipe jumps up to %.1f m over the edge land back on the wall, %.1f to %.1f m out with the edge at 8.2: %d of %d, %d without the switch", over, low, high, wall, all, wasWall);
        CHECK(straight >= 0.8 * all && most < 5, "with the board along the way they go, %d of %d, %d without, and softly, %.1f g at most", straight, all, wasStraight, most);
        CHECK(up >= 0.8 * all, "and still standing a second later, %d of %d", up, all);
        int off = 0, in = 0;
        for (double from : {6.8, 7.6}) for (double climb : {6.0, 8.0, 10.0, 12.0}) for (double along : {3.0, 7.0, 11.0, 15.0}) for (double side : {-1.0, 1.0}) {
            const Air a = pipe(from, climb, along, -1, side);
            off += a.flew; in += a.flew && a.side < 8.5;
        }
        CHECK(off > 40 && in == off, "whoever only rides up and off the edge comes down inside too, %d of %d", in, off);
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
    CHECK(!step(ui::Cross, ui::Cross).restart && menu.jumping(), "a jump over the finish line picks nothing");
    for (int i = 0; i < 90; ++i) step(0, 0);
    step(ui::Cross, ui::Cross);
    CHECK(!menu.jumping(), "and a press after it is for the card, not a jump");

    std::printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    {   // Flips, off a lip onto a steeper landing, through the stick as a player holds it.
        struct Flip { double air = 0, flipped = 0, spun = 0, tilt = 0, jolt = 0; bool sound = true, landed = false; Fall fall = Fall::None; };
        const double before = 0.15, below = 0.6;
        const auto tilted = [](double a) { return Vec3{std::sin(a), 0, std::cos(a)}; };
        // `wind` is the stick while the button is held, right and up. In the air it is let go, unless `aims`: then it hurries
        // the flip along or holds it back to be round by the landing, which starts `drop` under the lip.
        double squeeze = 0, held = 0, side = 0;  // the triggers: more on the right, or the left below 0, once jump is held, and what was held before
        const auto flip = [&](double drop, double right, double up, bool aims, double back = 1, double before_lip = 0) {
            const Vec3 down{std::cos(before), 0, -std::sin(before)}, to = tilted(below);
            const double lip = 14.8, edge = -std::tan(before) * lip - drop;
            BoardSim b; b.tune.flipBack = back;
            b.reset({}, down, 14);
            StickLean stick; stick.reset(down); rider::Animator body; Flip f;
            Vec3 middle;
            int after = 0;
            for (int i = 0; i < 120 * 6 && b.s.fall == Fall::None && after < 120; ++i) {
                Input hand; hand.jump = before_lip > 0 ? i >= 24 && !b.s.airborne && b.s.pos.x < lip - before_lip : i >= 24 && i < 84;
                const double edge_ = i < 24 ? held : b.s.airborne ? 0 : hand.jump ? held + squeeze : held;
                hand.right = std::max(0.0, edge_), hand.left = std::max(0.0, -edge_);
                if (hand.jump) hand.lean = right, hand.fore = up;
                else if (aims && b.s.airborne && b.s.airTime > 0.2) {
                    const double height = dot(b.s.pos + b.s.up * b.tune.flipAbout - to * b.tune.flipAbout - Vec3{lip, 0, edge}, to), sinks = -dot(b.s.vel, to), pull = 9.81 * 1.5625 * std::cos(below);
                    const double left = (-sinks + std::sqrt(sinks * sinks + 2 * pull * std::max(0.0, height))) / pull;
                    const double way = up * back > 0 ? -1 : 1, whole = 6.2832 + way * (below - before);
                    hand.fore = way * std::max(-1.0, std::min(1.0, ((whole - b.s.flipped) / std::max(0.05, left) - 5) / 2.5));
                    if (squeeze != 0) hand.fore = 0, hand.lean = (squeeze * back > 0 ? -1 : 1) * std::max(-1.0, std::min(1.0, ((6.2832 - b.s.flipped) / std::max(0.05, left) - 5) / 2.5));
                }
                if (squeeze != 0 && f.landed) hand.lean = std::max(-1.0, std::min(1.0, -2 * b.s.lean));
                const Input in = stick.aim(hand, b.s, 0.185, DT);
                const bool past = b.s.pos.x > lip, was = b.s.airborne;
                Ground g; g.normal = past ? to : tilted(before);
                g.point = {b.s.pos.x, b.s.pos.y, past ? edge - std::tan(below) * (b.s.pos.x - lip) : -std::tan(before) * b.s.pos.x};
                const Vec3 stood = b.s.up;
                b.step(in, g, DT);
                if (i % 2) { body.update(b.s, in, b.tune, 2 * DT); for (const auto& bone : body.pose) f.sound = f.sound && std::isfinite(length(bone.pos)) && length(bone.pos) < 3; }
                if (b.s.flips()) {
                    const Vec3 now = b.s.pos + b.s.up * b.tune.flipAbout;
                    if (was && b.s.airTime > 0.05) f.jolt = std::max(f.jolt, length((now - middle) * (1 / DT) - b.s.vel));
                    middle = now;
                }
                if (b.s.airborne && b.s.flipped > 1 && b.s.flipped < 2) side = b.s.up.y;
                if (b.s.airborne && !f.landed) f.air = b.s.airTime, f.flipped = b.s.flipped * degrees, f.spun = b.s.spun * degrees;
                if (was && !b.s.airborne && b.s.airTime > 0.3) f.landed = true, f.tilt = std::acos(std::min(1.0, dot(stood, to))) * degrees;
                after += f.landed;
            }
            f.fall = b.s.fall;
            return f;
        };
        for (double up : {1.0, -1.0}) {
            const char* name = up > 0 ? "a backflip, wound up with the stick away," : "a front flip, wound up with the stick back,";
            int lands = 0, all = 0; double least = 9, most = 0, tilt = 0, jolt = 0; bool sound = true;
            for (double drop : {0.5, 1.0, 1.5, 2.0, 2.5, 3.0}) { const Flip f = flip(drop, 0, up, true); ++all; lands += f.landed && f.fall == Fall::None; least = std::min(least, f.air); most = std::max(most, f.air); tilt = std::max(tilt, f.tilt); jolt = std::max(jolt, f.jolt); sound = sound && f.sound && std::fabs(f.spun) < 2; }
            CHECK(lands == all && sound, "%s lands %d of %d with %.1f to %.1f s of air, steered by leaning, within %.0f degrees, and never turns to the side", name, lands, all, least, most, tilt);
            CHECK(jolt < 0.1, "      and the middle of the body flies as if nothing turned");
            const Flip free = flip(3, 0, up, false);
            CHECK(free.fall != Fall::None && free.flipped > 440, "      wound up all the way with nothing done about it, that is too much for %.1f s: %.0f degrees", free.air, free.flipped);
        }
        for (double up : {1.0, -1.0}) {  // let go late, down to a tenth of a second and less before the lip
            int lands = 0; double least = 1e9, most = 0;
            const double when[] = {0.2, 0.5, 1.0, 1.5, 2.0, 2.5};
            for (double d : when) { const Flip f = flip(1.5, 0, up, true, 1, d); lands += f.landed && f.fall == Fall::None; least = std::min(least, f.flipped); most = std::max(most, f.flipped); }
            CHECK(lands == 6 && most - least < 30, "      let go %.1f to %.1f m before the lip, %s lands %d of 6, %.0f to %.0f degrees", when[0], when[5], up > 0 ? "a backflip" : "a front flip", lands, least, most);
        }
        const Flip turned = flip(1, 0, 1, true, -1);
        CHECK(turned.landed && turned.fall == Fall::None && turned.flipped > 370, "switched, it goes the way the stick was pushed");
        for (const auto& [right, up] : {std::pair{1.0, 0.0}, {1.0, 0.4}, {0.9, 0.55}, {0.0, 0.6}}) { const Flip f = flip(1, right, up, false); CHECK(f.flipped == 0 && (std::fabs(f.spun) > 300) == (right > 0), "stick at %.2f to the side and %.2f up: no flip, %.0f degrees of spin", right, up, f.spun); }
        { const Flip f = flip(1, 0.4, 0.9, true); CHECK(f.fall == Fall::None && f.flipped > 300 && std::fabs(f.spun) < 2, "a flip with a stray 0.4 to the side doesn't spin"); }
        { const Flip f = flip(1, 0.8, 0.8, true); CHECK(f.flipped > 300 && std::fabs(f.spun) > 300, "into the corner it is both"); }
        // A trigger pressed on top of the edge they ride on winds up a roll.
        double sides[2]; int k = 0;
        for (double edge : {1.0, -1.0}) {
            squeeze = edge;
            int lands = 0; double spun = 0;
            for (double drop : {1.0, 1.5, 2.0, 2.5, 3.0}) { const Flip f = flip(drop, 0, 0, true); lands += f.landed && f.fall == Fall::None && f.flipped > 300; spun = std::max(spun, std::fabs(f.spun)); }
            sides[k++] = side;
            CHECK(lands == 5 && spun < 2, "a barrel roll over the %s lands %d of 5, steered by leaning", edge > 0 ? "right" : "left", lands);
        }
        CHECK(sides[0] * sides[1] < -0.2, "      and the two triggers roll opposite ways (%.2f and %.2f)", sides[0], sides[1]);
        double half[2]; k = 0;
        for (double much : {1.0, 0.6}) { squeeze = much; half[k++] = flip(3, 0, 0, false).flipped; }
        CHECK(half[1] > 60 && half[1] < 0.75 * half[0], "      squeezed 0.6 it rolls %.0f degrees, all the way %.0f", half[1], half[0]);
        squeeze = 0; held = 0.3;
        { const Flip f = flip(1, 0, 0, false); CHECK(f.flipped == 0, "      an edge that was already held gives no roll"); }
        held = 0;
    }
    {   // Leaning in the air is a way on the screen, however fast the rider spins.
        double fore[3], aside[3];
        for (int k = 0; k < 3; ++k) {
            BoardSim b; b.reset({}, {1, 0, 0}, 12); StickLean stick; stick.reset({1, 0, 0});
            while (b.s.pos.x < 40 && !(b.s.airborne && b.s.airTime > 1)) {
                Input hand; hand.jump = b.s.pos.x > 2 && b.s.pos.x < 8;
                if (hand.jump) hand.lean = 0.5 * k; else if (b.s.airborne) hand.fore = 1;
                Ground g; g.point = {b.s.pos.x, b.s.pos.y, b.s.pos.x > 8.5 ? -40.0 : 0.0};
                b.step(stick.aim(hand, b.s, 0.185, DT), g, DT);
            }
            fore[k] = std::atan2(b.s.up.x, b.s.up.z) * degrees; aside[k] = std::asin(b.s.up.y) * degrees;
        }
        CHECK(fore[0] > 20 && std::fabs(fore[1] - fore[0]) < 2 && std::fabs(fore[2] - fore[0]) < 2 && std::fabs(aside[2]) < 2, "leaning forward for a second tips them %.0f degrees forward, %.0f in a slow spin and %.0f in a fast one, and %.0f to the side", fore[0], fore[1], fore[2], aside[2]);
    }
    {   // Moving in the air.
        const auto leans = [](double fore) { return [fore](const State&) { Input in; in.fore = fore; return in; }; };
        const Kick old = kick(14, false, leans(0.4)), still = kick(14, true, leans(0)), slight = kick(14, true, leans(0.4)), back = kick(14, true, leans(-1));
        CHECK(slight.fall == Fall::None && std::fabs(slight.off) < 15 && std::fabs(slight.off) < 0.6 * old.off, "a slight lean forward off a kicker lands within %.0f degrees of the landing's tilt; %.0f with hands off, %.0f before", slight.off, still.off, old.off);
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
    {   // The body shows it: pulled in to turn faster, stretched out to turn slower, and the ride itself knows nothing of that.
        struct Shape { double hands, hips; };
        const auto shape = [](bool flips, double which) {
            BoardSim b; b.reset({}, {1, 0, 0}, 8); b.s.airborne = true; b.s.pos.z = 60;
            if (flips) b.s.flip = {0, -4, 0}; else b.s.yawRate = 5;
            rider::Animator a(false);
            for (int i = 0; i < 100; ++i) {
                Input in;
                if (flips) { const Vec3 over = cross(b.s.flip, Vec3{0, 0, 1}); in.toward = over * (which / length(over)); } else in.twist = which;
                b.step(in, Ground{}, DT);
                if (i % 2) a.update(b.s, in, b.tune, 2 * DT);
            }
            const auto at = [&](rider::Bone bone) { return a.pose[size_t(bone)].pos; };
            return Shape{length(at(rider::HandL) - at(rider::HandR)), length(at(rider::Pelvis) - at(rider::Board))};
        };
        for (bool flips : {false, true}) {
            const Shape fast = shape(flips, 1), usual = shape(flips, 0), slow = shape(flips, -1);
            CHECK(fast.hips < usual.hips && usual.hips < slow.hips - 0.05, "%s: hips %.2f m over the board to hurry it, %.2f left alone, %.2f to hold it back", flips ? "a flip" : "a spin", fast.hips, usual.hips, slow.hips);
            if (!flips) CHECK(fast.hands < 0.4 && slow.hands > 0.9, "      and the hands %.2f m apart, %.2f, %.2f", fast.hands, usual.hands, slow.hands);
        }
    }
    {   // A spin goes faster or slower for as long as the stick is held, and as before once it is let go.
        const auto turns = [](double which, double until) {
            BoardSim b; b.reset({}, {1, 0, 0}, 8); b.s.airborne = true; b.s.pos.z = 90; b.s.yawRate = 5;
            double at = 0;
            for (int i = 0; i < 240; ++i) { Input in; in.twist = i * DT < until ? which : 0; b.step(in, Ground{}, DT); if (i == 119) at = b.s.spun; }
            return (b.s.spun - at) * 57.29578;  // in the second second, when the board has long come round against the shoulders
        };
        const double fast = turns(1, 9), usual = turns(0, 9), slow = turns(-1, 9), after = turns(1, 0.4);
        CHECK(fast > 1.4 * usual && slow < 0.55 * usual && std::fabs(after - usual) < 5, "a spin of %.0f degrees a second: %.0f hurried, %.0f held back, %.0f after letting go", usual, fast, slow, after);
    }
    {   // Held past a second with the stick still, the board bends for an ollie. Winding up or leaning on the nose, it stays flat, also in the push.
        const auto bends = [](double lean, double before, double fore, double squeeze) {
            BoardSim b; Trials().ride(b.tune); b.reset({}, {1, 0, 0}, 12);
            StickLean stick; stick.reset({1, 0, 0}); rider::Animator body;
            double most = 0;
            for (int i = 0; i < 320 && b.s.fall == Fall::None && !b.s.airborne; ++i) {
                Input hand; hand.jump = i >= 60 && i < 260; hand.fore = hand.jump ? fore : before;
                if (hand.jump) hand.lean = lean, hand.right = squeeze;
                const Input in = stick.aim(hand, b.s, 0.185, DT);
                Ground g; g.point = {b.s.pos.x, b.s.pos.y, 0};
                b.step(in, g, DT);
                if (i % 2) body.update(b.s, in, b.tune, 2 * DT), most = std::max(most, body.boardFlex().stood + body.boardFlex().spread);
            }
            return most;
        };
        const double still = bends(0, 0, 0, 0), ahead = bends(0, 1, 1, 0), flip = bends(0, 0, 1, 0), spin = bends(1, 0, 0, 0), roll = bends(0, 0, 0, 1);
        CHECK(still > 0.6 && std::max({ahead, flip, spin, roll}) < 0.05, "jump held for 1.7 s bends the board %.2f with the stick still, %.2f leaning ahead, %.2f winding up a flip, %.2f a spin, %.2f a roll", still, ahead, flip, spin, roll);
    }
    return failed != 0;
}
