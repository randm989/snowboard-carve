// Changing a level under a rider (core/Live.h): they stay where they were, whatever became of the hill, and can ride on from there,
// and whoever changes it is told where they are in the numbers of the file.
#include "LevelFile.h"
#include "Live.h"
#include "Pilot.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf("%s  ", good_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static Course hill(const std::string& more, double length = 500) {
    const auto own = LevelFile::read("live", "{\"format\": 1, \"name\": \"Live\", \"length\": " + std::to_string(int(length)) + ", \"pitch\": 12, \"width\": 26" + (more.empty() ? "" : ", " + more) + "}");
    if (!own->good()) { std::printf("%s\n", own->wrong[0].c_str()); std::exit(1); }
    return Course(CourseId(firstOwn), own->layout, 1);
}
static double dt = 1.0 / 120;

// An ordinary rider, down to x.
static void ride(const Course& c, BoardSim& b, LiveRide& t, double to, unsigned seed = 3) {
    Pilot pilot(c, skills::expert, seed, {});
    for (double time = 0; time < 120 && b.s.pos.x < to && b.s.fall == Fall::None; time += dt) { b.step(pilot(b.s, dt), c.beneath(b.s), c, dt); t.note(b.s, c, dt); }
}
static BoardSim start(const Course& c) {
    BoardSim b;
    const Ground g = c.sample(0, c.startY);
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
    return b;
}

int main() {
    const Course was = hill("");
    BoardSim b = start(was);
    LiveRide t;
    ride(was, b, t, 200);
    CHECK(b.s.pos.x >= 200, "a rider gets to %.0f m, at %.1f m/s", b.s.pos.x, length(b.s.vel));

    const State same = t.leave(b.s, was).on(was);
    CHECK(length(same.pos - b.s.pos) < 0.05 && std::fabs(length(same.vel) - length(b.s.vel)) < 0.01 && same.lean == b.s.lean, "a hill that hasn't changed leaves them as they are");

    struct { const char* what; const char* more; } changes[] = {
        {"a steeper hill", "\"pitch\": 24"}, {"a run that winds", "\"winding\": {\"path\": [[0, 0], [100, 25], [200, -20], [300, 20], [400, 0]]}"},
        {"a jump just ahead", "\"jumps\": [{\"x\": 225, \"height\": 1.4, \"runUp\": 9, \"width\": 20}]"}, {"a mound under them", "\"mounds\": [{\"x\": 200, \"height\": 4, \"length\": 40, \"width\": 40}]"},
        {"a shorter hill", ""},
    };
    for (const auto& change : changes) {
        const std::string more = change.more;
        const Course now = more.empty() ? hill("", 180) : more.find("pitch") != std::string::npos ? Course(CourseId(firstOwn), [] { Layout l = LevelFile::read("live", "{\"format\": 1, \"name\": \"L\", \"length\": 500, \"pitch\": 24}")->layout; return l; }(), 1) : hill(more);
        BoardSim n;
        n.tune = b.tune;
        n.s = t.leave(b.s, was).on(now);
        const Ground g = now.sample(n.s.pos.x, n.s.pos.y);
        CHECK(std::fabs(n.s.pos.z - g.point.z) < 0.01 && std::fabs(dot(n.s.vel, g.normal)) < 0.01 && std::fabs((n.s.pos.y - now.trackCentre(n.s.pos.x)) - (b.s.pos.y - was.trackCentre(b.s.pos.x))) < 0.01, "%s: they stand on it, as far from its middle as before, x %.0f", change.what, n.s.pos.x);
        if (n.s.pos.x > now.length - 20) continue;
        const double from = n.s.pos.x;
        double up = 0;
        while (up < 1 && n.s.fall == Fall::None) { n.step({}, now.beneath(n.s), now, dt); up += dt; }
        CHECK(n.s.fall == Fall::None && n.s.pos.x > from + 3, "%s: and still ride a second later", change.what);
    }

    // Something now stands right where they were.
    const double off = b.s.pos.y - was.trackCentre(b.s.pos.x);
    const Course tree = hill("\"trees\": [[" + std::to_string(b.s.pos.x) + ", " + std::to_string(off) + "]]");
    const State aside = t.leave(b.s, was).on(tree);
    CHECK(tree.clear(aside.pos.x, aside.pos.y, 0.9) && length(aside.pos - b.s.pos) < 6, "a tree on their spot moves them %.1f m", length(aside.pos - b.s.pos));

    // In the air they stay as high over the snow.
    State air = b.s;
    air.airborne = true; air.pos.z += 2;
    const Course lower = hill("\"mounds\": [{\"x\": 200, \"height\": -3, \"length\": 60, \"width\": 60}]");
    const State flies = t.leave(air, was).on(lower);
    CHECK(std::fabs(flies.pos.z - lower.sample(flies.pos.x, flies.pos.y).point.z - 2) < 0.15 && flies.airborne, "in the air they stay as high above it");

    // After a fall they get another go.
    State down = b.s;
    down.fall = Fall::CaughtEdge;
    const State again = t.leave(down, was).on(was);
    CHECK(again.fall == Fall::None && again.pos.x < down.pos.x - 15 && again.pos.x > down.pos.x - 90 && length(again.vel) > 3, "after a fall they are put %.0f m back up, at %.1f m/s", down.pos.x - again.pos.x, length(again.vel));
    CHECK(LiveRide().leave(down, was).on(was).fall == Fall::None, "also when nothing is known of the ride");

    // What is told.
    const auto own = LevelFile::read("live", "{\"format\": 1, \"name\": \"L\", \"length\": 500, \"pitch\": 12, \"winding\": {\"path\": [[0, 0], [150, 20], [350, 20], [500, 0]]}, \"jumps\": [{\"x\": 240, \"off\": -4, \"height\": 1.2, \"runUp\": 9}], \"boxes\": [{\"x\": 262, \"off\": 5}], \"features\": [{\"kind\": \"log\", \"x\": 170, \"off\": 3}]}");
    const Course full(CourseId(firstOwn), own->layout, 1);
    BoardSim r = start(full);
    LiveRide f;
    ride(full, r, f, 200);
    const std::string said = f.tell(r.s, full, own->layout, "Levels/live.json");
    std::printf("\n%s\n", said.c_str());
    const auto has = [&](const char* w) { return said.find(w) != std::string::npos; };
    CHECK(has("Levels/live.json") && has("Rider: x 200") && has("a jump (jumps), off -4.0, 1.2 m high") && has("a box (boxes), off 5.0") && has("log, fallen"), "the words name what is there by its place in the file");
    CHECK(has("40 m ahead") && has("m back up the hill"), "and how far it is from the rider");
    std::printf(failed ? "%d FAILED\n" : "All good\n", failed);
    return failed != 0;
}
