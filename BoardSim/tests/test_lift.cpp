// Rides the chairlifts: into every one from a glide, round, up, straight to the top or all the way, and off again.
// Run from the repository root: it reads BoardSim/data/mountain.bin.
#include "../core/Company.h"
#include "../core/LiftRide.h"
#include "../core/Pilot.h"
#include "../core/Scenery.h"
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double dt = 1.0 / 120;

struct Guest {
    const Course& course;
    LiftRide lift;
    BoardSim sim;
    bool goofy = false;
    Guest(const Course& c, const Lift& l, double up, double aside, double speed, double clock) : course(c) {
        const Ground g = c.sample(l.xAt(up, aside), l.yAt(up, aside));
        const Vec3 down = onPlane({-l.ux, -l.uy, 0}, g.normal);
        sim.reset(g.point, down * (1 / length(down)), speed);
        lift.clock = clock;
    }
    bool step(const Input& in = {}) {
        if (lift.step(sim.s, in, goofy, sim.tune, course, dt)) return true;
        sim.step(in, course.beneath(sim.s.pos), course, dt);
        return false;
    }
    bool glideIn() {
        for (int i = 0; i < 120 * 20 && sim.s.fall == Fall::None; ++i) if (step()) return true;
        return false;
    }
};

// The whole way: no jolt, never in the snow, in the chair where the picture has it, and off at the top on their feet.
static void whole(const Course& c, const Lift& l, const char* name, bool goofy, bool skips) {
    Guest g(c, l, 26, 2.6, 6, skips ? 71 : 40);
    g.goofy = goofy;
    if (!g.glideIn()) { CHECK(false, "%s: taken in", name); return; }
    double low = 9, jolt = 0, off = 0, seconds = 0;
    Vec3 was = g.sim.s.pos, went{};
    bool first = true, skipped = false, landed = false, top = false, fell = false, beside = true;
    const Scenery* scenery = nullptr;
    std::unique_ptr<Scenery> made;
    if (!c.mountain) { made = std::make_unique<Scenery>(c); scenery = made.get(); }
    for (; seconds < 1100 && !top; seconds += dt) {
        g.step();
        const State& s = g.sim.s;
        const Vec3 going = (s.pos - was) * (1 / dt);
        const bool jumped = g.lift.jumped();
        landed = landed || jumped;
        if (!first && !jumped) jolt = std::max(jolt, length(going - went));
        first = jumped;
        was = s.pos; went = going;
        if (g.lift.stage() == LiftRide::Up) {
            low = std::min(low, s.pos.z - c.height(s.pos.x, s.pos.y));
            if (scenery) { const Placement p = scenery->chairAt(g.lift.chair(), g.lift.clock); off = std::max(off, std::fabs(std::hypot(s.pos.x - p.x, s.pos.y - p.y) - 0.74)); }
            if (skips && !skipped && g.lift.canSkip()) { g.lift.skip(); skipped = true; }
        }
        if (g.lift.companion() && g.lift.stage() == LiftRide::Up && (landed || seconds > 14)) {  // they may get on a little further down than the player
            Input hands; int seed;
            const State o = g.lift.companionState(c, hands, seed);
            const double apart = length(o.pos - s.pos);
            beside = beside && apart > 0.8 && apart < 1.0;
        }
        top = g.lift.arrived();
    }
    const State there = g.sim.s;
    for (int i = 0; i < 120 * 4; ++i) { g.step(); fell = fell || g.sim.s.fall != Fall::None; }
    const double up = l.upOf(there.pos.x, there.pos.y), down = -((g.sim.s.pos.x - there.pos.x) * l.ux + (g.sim.s.pos.y - there.pos.y) * l.uy);
    CHECK(top && std::fabs(up - l.length) < 9 && !fell && down > 6 && low > 0.08 && jolt < 1.2 && off < 0.2 && beside && (!skips || seconds < 25),
          "%s%s%s: %.0f s, board %.2f m clear of the snow, jolt %.2f m/s, %.2f m off the seat, then %.0f m down the hill%s%s", name, goofy ? ", goofy" : "", skips ? ", straight to the top" : "", seconds, low, jolt, off, down, fell ? ", FELL" : "", beside ? "" : ", companion elsewhere");
}

// From how fast and from where they get in, whenever they come.
static void ways(const Course& c, const Lift& l, const char* name) {
    int taken = 0, all = 0, shared = 0;
    double longest = 0;
    std::string lost;
    for (double speed : {1.5, 5.0, 9.0, 13.0}) for (double aside : {0.6, 2.2, 4.0}) for (int when = 0; when < 6; ++when) {
        Guest g(c, l, 26, aside, speed, 100 + when * 0.77);
        ++all;
        if (!g.glideIn()) { lost += " " + std::to_string(int(speed)) + "/" + std::to_string(int(aside)); continue; }
        ++taken;
        shared += g.lift.companion();
        double slide = 0;
        while (g.lift.stage() == LiftRide::Glide) { g.step(); slide += dt; }
        longest = std::max(longest, slide);
    }
    CHECK(taken >= all * 0.95 && longest < 6.7, "%s: %d of %d who glide in get a chair, %d beside somebody, after at most %.1f s%s%s", name, taken, all, shared, longest, lost.empty() ? "" : ", missed", lost.c_str());
}

int main() {
    std::vector<std::unique_ptr<Course>> all;
    int rode = 0, tried = 0, ways4 = 0;
    for (int k = 0; k < levelCount; ++k) {
        if (levels[k].id == CourseId::Mountain) continue;
        all.push_back(std::make_unique<Course>(levels[k].id));
        const Course& c = *all.back();
        if (c.remote()) { CHECK(c.lifts().empty(), "%s: no lift this deep in the woods", levels[k].key); continue; }
        if (levels[k].story) continue;  // its missions never go near the lift
        const Lift& l = c.lifts().at(0);
        const char* name = levels[k].key;
        if (!l.open) {
            Guest g(c, l, 20, 2.2, 4, 10);
            CHECK(!g.glideIn(), "%s: the lift is closed", name);
            continue;
        }
        ways(c, l, name);
        whole(c, l, name, k % 2, false);
        whole(c, l, name, !(k % 2), true);
        // Somebody who rides the end of the level and turns off to the lift, a little sooner or later.
        int here = 0;
        for (const auto& line : {std::pair<double, double>{-45, 20}, {-25, 15}, {-15, 18}, {2, 30}}) {
            const double sooner = std::max(0.0, l.by - c.trackCentre(c.length) - 42);  // the further off it is, the earlier they make for it
            PilotOptions o;
            o.lane = [&](double x) {
                const double t = std::max(0.0, std::min(1.0, (x - c.length - line.first + sooner) / (line.second - line.first + sooner))), way = t * t * (3 - 2 * t);
                return c.trackCentre(x) * (1 - way) + l.yAt((x - l.bx) / l.ux, Lift::apart / 2) * way;
            };
            Pilot pilot(c, skills::expert, 9, o);
            const double x = c.length - 50, y = o.lane(x);
            const Ground from = c.sample(x, y);
            const Vec3 way = onPlane({1, o.lane(x + 1) - y, 0}, from.normal);
            BoardSim sim;
            sim.reset(from.point, way * (1 / length(way)), 7);
            LiftRide lift;
            bool on = false;
            for (int i = 0; i < 120 * 30 && !on && sim.s.fall == Fall::None; ++i) {
                const Input in = pilot(sim.s, dt);
                on = lift.step(sim.s, in, false, sim.tune, c, dt);
                if (!on) sim.step(in, c.beneath(sim.s.pos), c, dt);
            }
            here += on;
        }
        ++tried; rode += here > 0; ways4 += here;
        if (!here) std::printf("      %s: nobody got there\n", name);
    }
    CHECK(rode == tried && ways4 >= 3 * tried, "%d of %d levels: ridden into from the run without stopping, by %d of %d", rode, tried, ways4, 4 * tried);

    // Nobody is taken who only passes by.
    {
        const Course& c = *all[0];
        const Lift& l = c.lifts()[0];
        int taken = 0;
        for (double turn : {90.0, -90.0, 180.0}) {
            Guest g(c, l, 12, turn > 100 ? 2.2 : turn > 0 ? 6 : -1, 6, 33);
            const double a = turn / 57.29578, x = g.sim.s.heading.x, y = g.sim.s.heading.y;
            const Vec3 way = onPlane({x * std::cos(a) - y * std::sin(a), x * std::sin(a) + y * std::cos(a), 0}, g.sim.s.up);
            g.sim.reset(g.sim.s.pos, way, 6);
            for (int i = 0; i < 60; ++i) taken += g.step();
        }
        CHECK(taken == 0, "across the lane and up it, nobody is taken");
    }

    // Two friends who come in together share a chair, and each sees the other in it.
    {
        const Course& c = *all[2];
        const Lift& l = c.lifts()[0];
        int shared = 0, tries = 0;
        for (int when = 0; when < 16; ++when) {
            Guest a(c, l, 24, 2.0, 6, 200 + when * 0.45), b(c, l, 31, 3.0, 6, 200 + when * 0.45);
            Voice says;
            Friend seen;
            bool both = false;
            for (int i = 0; i < 120 * 14 && !both; ++i) {
                a.step();
                const auto packet = says.step(a.sim.s, {}, false, i * dt);
                if (!packet.empty()) seen.receive(packet.data(), packet.size(), i * dt + 0.05);
                seen.step(i * dt + 0.05, dt, &c);
                b.lift.friends.clear();
                if (seen.here() && seen.state().chair >= 0) b.lift.friends.push_back({seen.state().chair, seen.state().seatSide, seen.state().pos});
                b.step();
                both = a.lift.stage() == LiftRide::Up && b.lift.stage() == LiftRide::Up;
                if (both) { CHECK(a.lift.chair() != b.lift.chair() || length(a.sim.s.pos - b.sim.s.pos) > 0.8, "friends do not sit on each other"); CHECK(seen.state().seated, "a friend is seen sitting"); }
            }
            ++tries;
            shared += both && a.lift.chair() == b.lift.chair();
        }
        CHECK(shared >= tries / 3, "friends who come in together share a chair %d times of %d", shared, tries);
    }

    // The open mountain.
    std::ifstream in("BoardSim/data/mountain.bin", std::ios::binary);
    const std::vector<char> data((std::istreambuf_iterator<char>(in)), {});
    CHECK(theMountain().load(reinterpret_cast<const uint8_t*>(data.data()), data.size()), "the mountain loads");
    const Course hill{CourseId::Mountain};
    CHECK(hill.lifts().size() == 8, "%d lifts on the mountain", int(hill.lifts().size()));
    for (size_t i = 0; i < hill.lifts().size(); ++i) {
        const std::string name = "mountain lift " + std::to_string(i + 1);
        ways(hill, hill.lifts()[i], name.c_str());
        whole(hill, hill.lifts()[i], name.c_str(), i % 2, i % 3 > 0);
    }
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
