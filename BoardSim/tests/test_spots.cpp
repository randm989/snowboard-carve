// Saving a spot, going back to it, and what the ride saves by itself.
#include "RiderSnow.h"
#include "SavedSpot.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <random>
using namespace board;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}
static constexpr double dt = 1.0 / 120;

struct Host {
    Course course;
    BoardSim sim;
    Snow snow;
    Lessons lessons;
    rider::Animator animator;
    SavedSpots spots;
    double time = 0;
    bool plain = false;  // leaves out the snow and the pose, which never change the ride
    explicit Host(CourseId id) : course(id) { top(); }
    WholeRide ride() { return {sim.s, snow, lessons, animator, time}; }
    void put(double x, double y, const Vec3& heading, double speed) {
        const Ground g = course.sample(x, y);
        sim.reset(g.point, onPlane(heading, g.normal), speed);
        snow.reset(g.point);
        animator.reset();
        time = 0;
        spots.clear();
    }
    void top() { put(0, course.startY, {1, 0, 0}, 2); }
    void step(Input in, bool eased = true) {
        if (eased) in = spots.ease(in, dt);
        const Ground g = course.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(in, g, dt);
        lessons.update(sim.s, dt);
        if (!plain) {
            snow.step(sim.s, sim.tune, g, course, dt);
            animator.update(sim.s, in, sim.tune, dt);
            rider::tumble(animator, sim.s, course, snow, dt);
        }
        time += dt;
        spots.update(ride(), in, g, course, dt);
    }
    bool down() const { return sim.s.fall != Fall::None; }
};

static bool same(const Vec3& a, const Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
static bool same(const State& a, const State& b) {
    return same(a.pos, b.pos) && same(a.vel, b.vel) && same(a.heading, b.heading) && a.lean == b.lean && a.leanRate == b.leanRate && a.edge == b.edge
           && a.yawRate == b.yawRate && a.braced == b.braced && a.pile == b.pile && a.load == b.load && a.fall == b.fall;
}
static bool same(const Snow& a, const Snow& b) {
    return a.grains.size() == b.grains.size() && std::memcmp(a.cells.data(), b.cells.data(), a.cells.size() * sizeof(Snow::Cell)) == 0;
}

// Somebody learning: sees the balance late, matches it roughly, and turns from side to side.
struct Learner {
    std::mt19937 random;
    double skill, bias = 0, hold = 0;
    std::deque<double> seen;
    Learner(unsigned seed, double s) : random(seed), skill(s) {}
    Input hands(const State& s, double time) {
        std::normal_distribution<double> noise(0, 1);
        if ((hold -= dt) < 0) { hold = 0.4; bias = noise(random) * (1 - skill) * 0.35; }
        seen.push_back(s.balancedLean * s.travel / 0.9);
        const size_t late = size_t((0.12 + 0.25 * (1 - skill)) / dt);
        while (seen.size() > late) seen.pop_front();
        const double want = 0.42 * std::sin(time * 1.6);
        return {std::max(-1.0, std::min(1.0, seen.front() + bias)), std::max(0.0, -want), std::max(0.0, want), 0};
    }
    void startAgain() { seen.clear(); }
};

int main() {
    {
        Host h(CourseId::LongCarve);
        const auto turn = [](int i) { const double w = 0.3 * std::sin(i * dt * 1.5); return Input{w * 0.6, std::max(0.0, -w), std::max(0.0, w), 0}; };
        int i = 0;
        for (; i < 700 && !h.down(); ++i) h.step(turn(i));
        check(!h.down() && h.spots.save(h.ride(), turn(i)), "a balanced rider can save a spot in a turn");
        const State then = h.sim.s;
        const Snow snowThen = h.snow;
        const double timeThen = h.time;
        const int from = i;
        for (; i < from + 240; ++i) h.step(turn(i), false);
        const State later = h.sim.s;
        const Snow snowLater = h.snow;
        for (int k = 0; k < 400; ++k) h.step({1, 1, 0, 0});
        check(h.down(), "then falls");
        check(!h.spots.save(h.ride(), {}), "a fallen rider cannot save");
        const auto t0 = std::chrono::steady_clock::now();
        check(h.spots.goBack(h.ride()), "and goes back");
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("     going back took %.1f ms\n", ms);
        check(same(h.sim.s, then) && same(h.snow, snowThen) && h.time == timeThen, "to the same ride, snow and clock");
        for (i = from; i < from + 240; ++i) h.step(turn(i), false);
        check(same(h.sim.s, later) && same(h.snow, snowLater), "and the same riding from there ends exactly the same");
        for (int again = 0; again < 9; ++again) check(h.spots.goBack(h.ride()) && same(h.sim.s, then), "a saved spot never wears out");
    }
    {
        // Wrong hands after a return: let go, or still held where the fall was.
        for (const Input& wrong : {Input{}, Input{1, 1, 0, 0}, Input{-0.6, 0, 0, 0}, Input{0, 0, 0.8, 0}}) {
            int kept = 0, dropped = 0, tried = 0;
            for (int phase = 0; phase < 12; ++phase) {
                Host h(CourseId::LongCarve);
                h.plain = true;
                Learner good(3, 1);
                for (int i = 0; i < 600 + phase * 40 && !h.down(); ++i) h.step(good.hands(h.sim.s, h.time));
                if (h.down() || !h.spots.save(h.ride(), good.hands(h.sim.s, h.time))) continue;
                ++tried;
                for (bool eased : {true, false}) {
                    h.spots.goBack(h.ride());
                    Learner back(4, 1);
                    for (int i = 0; i < 360 && !h.down(); ++i) h.step(i < 42 ? wrong : back.hands(h.sim.s, h.time), eased);  // 0.35 s to notice
                    (eased ? kept : dropped) += !h.down();
                }
            }
            std::printf("     lean %.1f, feet %.1f and %.1f at first: %d of %d still up 3 s later, %d without the handover\n", wrong.lean, wrong.left, wrong.right, kept, tried, dropped);
            check(tried > 6 && kept >= tried * 3 / 4 && kept >= dropped, "a return gives the player time to take over");
        }
    }
    {
        Lessons live;
        live.device = Device::PlayStation;
        live.choose(Lessons::HoldHeel);
        auto then = std::make_unique<Lessons>(live);
        live.next();
        live.best[2] = 3;
        live.resume(*then);
        then.reset();  // the texts must not point into the copy
        check(live.current() == Lessons::HoldHeel && live.running() && live.best[2] == 3, "a lesson carries on, and keeps what was won since");
        check(std::string(live.view().say).find("L2") != std::string::npos, "and still has its words");
        Host h(CourseId::BunnyHill);
        h.lessons.choose(Lessons::Glide);
        const LessonStart at = h.lessons.start();
        h.put(at.x, at.y, at.heading, at.speed);
        for (int i = 0; i < 240; ++i) h.step({});
        const double done = h.lessons.view().progress;
        check(!h.spots.any(), "lessons keep no spots by themselves");
        check(h.spots.save(h.ride(), {}), "but the player can save one");
        for (int i = 0; i < 900 && !h.down(); ++i) h.step({1, 1, 0, 0});
        check(h.lessons.view().failed && h.spots.goBack(h.ride()) && h.lessons.running() && h.lessons.view().progress == done, "and a fall goes back into the middle of the lesson");
    }
    {
        // The bottom of the run-out, the one dip a level still has: nobody can ride out of it.
        Host h(CourseId::BoarderCross);
        const double end = h.course.length;
        double best = 1, x = end;
        for (double at = end + 10; at < end + 80; at += 0.05) { const double lean = std::hypot(h.course.sample(at, h.course.trackCentre(at)).normal.x, h.course.sample(at, h.course.trackCentre(at)).normal.y); if (lean < best) { best = lean; x = at; } }
        h.put(x, h.course.trackCentre(x), {1, 0, 0}, 0);
        for (int i = 0; i < 240; ++i) h.step({});
        check(!h.spots.stuck() && h.spots.line().empty(), "a short rest says nothing");
        for (int i = 0; i < 600; ++i) h.step({});
        std::printf("     resting at x %.1f, slope %.3f: \"%s\"\n", x, best, h.spots.line().c_str());
        check(h.spots.stuck() && !h.spots.line().empty() && h.spots.strength() == 1, "stuck in a dip offers a way back");
        Host b(CourseId::BunnyHill);
        b.put(30, 0, {0, -1, 0}, 0);
        for (int i = 0; i < 1200; ++i) b.step({0, 0, 0.5, 0});
        const bool restRight = length(b.sim.s.vel) < 0.3;
        if (!restRight) { b.put(30, 0, {0, -1, 0}, 0); for (int i = 0; i < 1200; ++i) b.step({0, 0.5, 0, 0}); }
        check(length(b.sim.s.vel) < 0.3 && !b.down() && !b.spots.stuck(), "standing on an edge on a slope is not stuck");
    }
    {
        // Learners on every course: is there a spot after a fall, how far back is it, and does it hold?
        int allFalls = 0, allSpots = 0, allHeld = 0, loops = 0;
        for (const Level& level : levels) {
            int falls = 0, spots = 0, held = 0, finished = 0;
            double lost = 0, fromTop = 0;
            for (unsigned seed = 0; seed < 6; ++seed) {
                Host h(level.id);
                h.plain = true;
                Learner who(seed + 1, 0.35 + 0.1 * seed);
                for (int back = 0; back < 8;) {
                    if (h.sim.s.pos.x > h.course.length) { ++finished; break; }
                    if (!h.down() && !h.spots.stuck()) { h.step(who.hands(h.sim.s, h.time)); if (h.time < 200) continue; }
                    if (h.time >= 200) { ++loops; break; }
                    ++falls; ++back;
                    const double x = h.sim.s.pos.x;
                    who.startAgain();
                    if (!h.spots.goBack(h.ride())) { h.top(); continue; }
                    ++spots;
                    lost += x - h.sim.s.pos.x; fromTop += x;
                    // A second with nothing pressed must not already be a fall.
                    SavedSpots hands = h.spots;
                    BoardSim quiet;
                    quiet.s = h.sim.s;
                    for (int i = 0; i < 120; ++i) quiet.step(hands.ease({}, dt), h.course.sample(quiet.s.pos.x, quiet.s.pos.y), dt);
                    held += quiet.s.fall == Fall::None;
                }
            }
            std::printf("     %-14s falls %3d, with a spot %3d, back %4.0f m instead of %4.0f m, safe hands off %3d, finished %d of 6\n", level.name, falls, spots,
                        spots ? lost / spots : 0, spots ? fromTop / spots : 0, held, finished);
            allFalls += falls; allSpots += spots; allHeld += held;
        }
        std::printf("     %d of %d falls had a spot, %d of those safe for a second with nothing pressed\n", allSpots, allFalls, allHeld);
        check(allSpots > allFalls / 2, "most falls have a spot to go back to");
        check(allHeld > allSpots * 9 / 10, "and it is a calm one");
        check(loops == 0, "nobody rides for ever");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
