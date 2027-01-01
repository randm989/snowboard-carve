// The clock of a boarder cross: it waits for the start line, runs through falls, stops at the finish and starts over above the line.
#include "Riders.h"
#include "../core/GameUi.h"
#include "../core/Ghosts.h"
#include "Pilot.h"
#include <cstdio>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

int main() {
    for (const Level& l : levels) if (l.race) {
        const Course c(l.id);
        CHECK(c.startLine() > 1 && c.startLine() < 60, "%s: the clock starts at %.1f m", l.name, c.startLine());
        const auto under = [&](double x) { return std::atan(c.hill(x - 0.5, c.startY) - c.hill(x + 0.5, c.startY)) * 57.29578; };
        CHECK(under(c.startLine() + 5) > under(1) + 10 && under(c.startLine() + 5) > 18, "%s: right behind the line it drops, %.0f degrees after %.0f", l.name, under(c.startLine() + 5), under(1));
        Ground g = c.start();
        BoardSim b;
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), 2 * b.tune.pace);
        Pilot p(c, racers::medium, 3);
        RideClock clock;
        Ghosts ghosts;
        ghosts.begin(c);
        double at = 0, over = 0, done = 0, waited = 0;
        for (double t = 0; t < 200 && !done; t += 1 / 120.0) {
            const double was = b.s.pos.x;
            b.step(p(b.s, 1 / 120.0), c.sample(b.s.pos.x, b.s.pos.y), c, 1 / 120.0);
            clock.step(c, b.s, 1 / 120.0);
            ghosts.step(b.s, {}, false, 1 / 120.0);
            const double x = b.s.pos.x;
            if (x <= c.startLine()) waited = std::max(waited, clock.time);
            if (was <= c.startLine() && x > c.startLine()) at = t + (c.startLine() - was) / (x - was) / 120;
            if (was <= c.length && x > c.length) done = t + (c.length - was) / (x - was) / 120;
            if (b.s.fall != Fall::None) break;
            over = x;
        }
        CHECK(waited == 0 && at > 0.3, "%s: it waits at 0 for the %.1f s to the line", l.name, at);
        CHECK(done > 0 && std::fabs(clock.finish - (done - at)) < 0.002, "%s: from line to line in %s, %.3f s by hand, got to %.0f m", l.name, RideClock::told(clock.finish).c_str(), done - at, over);
        CHECK(ghosts.bests().size() == 1 && std::fabs(ghosts.bests().begin()->second.seconds() - clock.finish) < 0.3, "%s: the ghost of the ride is as long as its time", l.name);

        State s = b.s;
        s.pos.x = c.startLine() + 40; s.fall = Fall::None;
        clock.returned(c, s, 5);
        CHECK(clock.finish == 0 && clock.time == 5, "%s: back at a saved spot it is what it was", l.name);
        s.fall = Fall::CaughtEdge;
        for (int i = 0; i < 120; ++i) clock.step(c, s, 1 / 120.0);
        CHECK(std::fabs(clock.time - 6) < 1e-6, "%s: it doesn't stop for somebody who lies in the snow", l.name);
        s.pos.x = 0; s.fall = Fall::None;
        clock.step(c, s, 1 / 120.0);
        CHECK(clock.time == 0 && clock.finish == 0, "%s: above the line it starts over", l.name);
    }
    {
        const Course c(CourseId::BunnyHill);
        RideClock clock;
        State s; s.pos.x = 10;
        for (int i = 0; i < 60; ++i) clock.step(c, s, 1 / 60.0);
        s.fall = Fall::CaughtEdge;
        for (int i = 0; i < 60; ++i) clock.step(c, s, 1 / 60.0);
        s.fall = Fall::None; s.pos.x = c.length + 1;
        clock.step(c, s, 1 / 60.0);
        CHECK(std::fabs(clock.finish - 61 / 60.0) < 1e-6 && c.startLine() == 0, "any other run counts from the top and rests during a fall");
    }
    CHECK(RideClock::told(68.424) == "1:08.42" && RideClock::told(59.999) == "1:00.00" && RideClock::told(0) == "0:00.00", "times are told as in a race");
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
