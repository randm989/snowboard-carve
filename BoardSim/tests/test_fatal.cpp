// A run without a mission whose gaps end it (Layout::fatal): black ink ahead of each gap, the first fall ever is free, the next one goes back to the start,
// and the race clock with it. Not while practicing, and a run without `fatal` stays as it was.
// Build: clang++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_fatal.cpp -o /tmp/test_fatal; run from the repository's top folder.
#include "LevelFile.h"
#include "Missions.h"
#include "Lost.h"
#include "RideClock.h"
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
using namespace board;

static int failed = 0;
static void check(bool ok, const char* what) { std::printf("%s %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; }
static constexpr double DT = 1 / 120.0;

struct Ride { double ink = 0, inkedAt = -1, down = 0, landsAt = -1, speed = 0; bool gone = false, spared = false, told = false; };
// Over the edge of the second gap far too slowly for it, and on until they have been put somewhere.
static Ride fall(const Course& c, bool taught, bool practicing) {
    auto missions = std::make_unique<Missions>();
    missions->taught[Gone::Pit] = taught;
    Lost lost;
    BoardSim b;
    const Notch& n = c.notches()[1];
    const Ground at = c.sample(n.x - 60, c.trackCentre(n.x - 60));
    b.reset(at.point, onPlane({1, 0, 0}, at.normal), 13);
    Ride r;
    for (double t = 0; t < 20; t += DT) {
        if (b.s.pos.x > n.x - 1 && b.s.pos.x < n.x) b.s.vel = b.s.vel * (4 / std::max(4.0, length(b.s.vel)));
        missions->prepare(b.tune, b.s);
        b.step({}, c.beneath(b.s.pos), c, DT);
        missions->watch(b.s, c, DT, practicing);
        const MissionView& v = missions->view();
        if (v.deadly > 0.3 && r.inkedAt < 0) r.inkedAt = n.x - b.s.pos.x;
        r.ink = std::max(r.ink, v.black); r.gone |= v.gone; r.spared |= v.spared;
        const bool goneNow = missions->gone.on();
        if (goneNow ? missions->gone.due() : lost.step(b.s, c, DT)) {
            const LessonStart to = goneNow ? missions->gone.back(c) : lost.back(c);
            if (goneNow) { missions->putBack(); lost.clear(); r.told = missions->view().since < 6; }
            r.landsAt = to.x; r.speed = to.speed; r.down = t;
            break;
        }
    }
    return r;
}

int main() {
    std::ifstream in("Levels/cross-mind-the-gap.json");
    std::stringstream text;
    text << in.rdbuf();
    const CourseId id = LevelFile::give("cross-mind-the-gap", text.str());
    check(ownLevel(id) && ownLevel(id)->good(), "the level can be read");
    const Course c(id);
    check(c.fatal() && c.notches().size() == 5, "it has five gaps, and they end the run");
    const Notch& n = c.notches()[1];
    const Ride first = fall(c, false, false), later = fall(c, true, false), practice = fall(c, true, true);
    std::printf("     ink %.0f m ahead; put at %.0f, then %.0f, practicing %.0f (gap at %.0f)\n", first.inkedAt, first.landsAt, later.landsAt, practice.landsAt, n.x);
    check(first.inkedAt > 15, "the ink is there well before the gap");
    check(first.gone && first.spared && first.ink > 0.99, "the first fall is free, and the ink closes over it");
    check(first.landsAt > n.x - 120 && first.landsAt < n.x - 30, "and puts them back above the gap");
    check(first.told && !later.told, "only the free one is called free");
    check(later.gone && !later.spared && later.ink > 0.99 && later.landsAt >= 0 && later.landsAt < std::max(1.0, c.startLine()), "after that it is the start of the run, above the line");
    check(!practice.gone && practice.inkedAt < 0 && practice.landsAt > n.x - 120, "practicing, nothing is lost but the try");
    return failed;
}
