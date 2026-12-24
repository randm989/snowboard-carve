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
    return failed != 0;
}
