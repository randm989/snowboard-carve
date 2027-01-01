// The three who race the player on a course with a start line (Riders::race).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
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

    // The player stands aside, and they ride it. Anybody can fall once, so the order goes by three races.
    std::vector<double> times[3];
    bool all_ = true, raceBoards = true, places = true;
    for (int n = 0; n < 3; ++n) {
        if (n) { me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2.5); r.reset(me.s); }
        me.s.pos = c.sample(20, c.trackCentre(20) + 300).point;
        double t = 0;
        const auto down = [&] { return std::all_of(r.race().begin(), r.race().end(), [](const Rival& one) { return one.out || one.time > 0; }); };
        for (int i = 0; i < 120 * 200 && !down(); ++i, t += 1 / 120.0) {
            me.s.pos.x = std::min(20 + t * 10, c.length - 5);  // near them, so that nobody is too far off for the real physics
            r.step(me.s, me.tune, g, snow, 1 / 120.0);
            r.events.clear();
        }
        const auto& all = r.race();
        std::printf("       %.1f s, %.1f s, %.1f s\n", all[0].time, all[1].time, all[2].time);
        all_ &= down();
        std::vector<double> sorted;
        for (int k = 0; k < 3; ++k) {
            times[k].push_back(all[size_t(k)].time);
            sorted.push_back(all[size_t(k)].time);
            const Riders::Person& p = *r.person(all[size_t(k)].id);
            raceBoards &= p.sim.s.board == Boards::Race && p.sim.tune.sidecut == Boards::at(Boards::Race).sidecut;
        }
        std::sort(sorted.begin(), sorted.end());
        for (int k = 0; k < 3; ++k) places &= r.place(sorted[size_t(k)] - 0.01) == k + 1;
        places &= r.place(sorted[2] + 1) == 4;
    }
    for (auto& one : times) std::sort(one.begin(), one.end());
    expect(raceBoards, "they ride the race board");
    expect(all_, "all of them get down");
    expect(times[2][1] > 40 && times[2][1] + 3 < times[1][1] && times[1][1] + 3 < times[0][1], "in the order of how good they are, and clearly apart");
    expect(places, "the player's place goes by the times");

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
