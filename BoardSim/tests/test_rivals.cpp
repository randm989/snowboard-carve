// The three who race the player on a course with a start line (Riders::race).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../core/Riders.h"
#include "../core/GameUi.h"
using namespace board;

static int failed = 0;
static void expect(bool ok, const char* what) { std::printf("%-6s %s\n", ok ? "ok" : "FAILED", what); failed += !ok; }

int main() {
    const Course c(CourseId::BoarderCross);
    const Ground g = c.sample(0, c.trackCentre(0));
    BoardSim me;
    me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5);
    Snow snow;
    snow.reset(g.point);
    Riders r(c);
    r.reset(me.s);
    expect(r.race().size() == 3 && r.people().size() == 3, "three line up, and nobody else is on the course");
    bool beside = true;
    for (const Rival& one : r.race()) { const State& s = r.person(one.id)->sim.s; beside &= std::fabs(s.pos.x - me.s.pos.x) < 1 && length(s.vel - me.s.vel) < 0.5; }
    expect(beside, "they start beside the player, no faster");

    // The player stands aside, and they ride it.
    me.s.pos = c.sample(20, c.trackCentre(20) + 300).point;
    double t = 0;
    const auto down = [&] { return std::all_of(r.race().begin(), r.race().end(), [](const Rival& one) { return one.out || one.time > 0; }); };
    for (int i = 0; i < 120 * 180 && !down(); ++i, t += 1 / 120.0) {
        me.s.pos.x = std::min(20 + t * 10, c.length - 5);  // near them, so that nobody is too far off for the real physics
        r.step(me.s, me.tune, g, snow, 1 / 120.0);
        r.events.clear();
    }
    const auto& all = r.race();
    expect(r.person(all[1].id)->sim.s.board == Boards::Race && r.person(all[1].id)->sim.tune.sidecut == Boards::at(Boards::Race).sidecut, "they ride the race board");
    std::printf("       %.1f s, %.1f s, %.1f s\n", all[0].time, all[1].time, all[2].time);
    expect(down() && all[2].time > 40 && all[2].time < all[1].time && all[1].time < all[0].time, "all of them get down, in the order of how good they are");
    expect(r.place(all[2].time - 1) == 1 && r.place(all[1].time - 1) == 2 && r.place(all[0].time - 1) == 3 && r.place(all[0].time + 1) == 4, "the player's place goes by the times");

    me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5);
    r.reset(me.s);
    expect(r.race().size() == 3 && r.people().size() == 3 && r.race()[0].time == 0, "they line up again after a restart");
    const Ground lower = c.sample(300, c.trackCentre(300));
    State fell = me.s;
    fell.pos = lower.point;
    r.restored(fell, true);
    expect(r.race().size() == 3, "put back above a gap, the race goes on");
    r.restored(me.s, true);
    expect(r.race().size() == 3 && r.people().size() == 3, "put back at the start, it starts again");
    r.restored(fell);
    expect(r.race().empty(), "back at a saved spot, it's over");
    r.rivals = false;
    r.reset(me.s);
    expect(r.race().empty(), "nobody races who wants to ride alone");

    ui::GameUi menu;
    menu.settings.rivals = false;
    ui::GameUi later;
    later.load(menu.save());
    expect(!later.settings.rivals && ui::GameUi().settings.rivals, "the choice is kept, and rivals are there at first");
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
