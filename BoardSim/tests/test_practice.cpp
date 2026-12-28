// Practicing one spot: placing a start on every hill, and the whole way through the menus with a host that does what they say.
#include "GameUi.h"
#include "Pilot.h"
#include "SavedSpot.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
using namespace board;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}
static constexpr double dt = 1.0 / 120;
static bool same(const State& a, const State& b) { return length(a.pos - b.pos) == 0 && length(a.vel - b.vel) == 0 && length(a.heading - b.heading) == 0 && a.lean == b.lean && a.edge == b.edge && a.fall == b.fall; }

struct Host {
    std::unique_ptr<Course> course;
    BoardSim sim;
    Snow snow;
    Lessons lessons;
    rider::Animator animator;
    std::unique_ptr<SavedSpots> spots = std::make_unique<SavedSpots>();
    ui::GameUi menu;
    ui::MenuInput in;
    double time = 0;
    int tops = 0, goes = 0;
    bool falls = false;  // leans over with no edge

    explicit Host(CourseId id) : course(std::make_unique<Course>(id)) {
        menu.load("met=1\ntold=1\n");
        in.hasPad = true;
        menu.startRide(int(id) + 1);
        top();
    }
    WholeRide ride() { return {sim.s, snow, lessons, animator, time}; }
    void put(const LessonStart& from) {
        const Ground g = course->sample(from.x, from.y);
        sim.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        snow.reset(g.point);
        animator.reset();
        spots->clear();
        time = 0;
    }
    void top() { LessonStart from; from.x = 0; from.y = course->startY; from.speed = 2; put(from); ++tops; }
    void frame(uint32_t press = 0) {
        in.pressed = press;
        ui::RideView v;
        v.state = &sim.s; v.tune = &sim.tune; v.course = course.get(); v.time = time; v.note = spots->line(); v.noteStrength = spots->strength(); v.spot = spots->any(); v.returns = 1;
        const ui::Commands c = menu.update(in, v, 2 * dt);
        if (c.restart) top();
        else if (c.back) { if (spots->goBack(ride())) ++goes; else top(); }
        else if (c.getUp) sim.s.rising = true;
        if (c.practice == ui::Commands::Pick) spots->hold(ride());
        if (c.practice == ui::Commands::Pick || c.practice == ui::Commands::Place) menu.practice().stand(sim, *course);
        if (c.practice == ui::Commands::Cancel || c.practice == ui::Commands::Drop) spots->release(ride());
        if (c.practice == ui::Commands::Drop) { put(menu.practice().start(*course)); spots->plant(ride()); }
        menu.draw(v, 16.0 / 9);
        if (menu.paused()) return;
        for (int i = 0; i < 2; ++i) {
            const Input hands = spots->ease({falls ? 0.9 : 0, 0, 0, 0}, dt);
            const Ground g = snow.under(course->beneath(sim.s.pos), sim.s, sim.tune, dt);
            sim.step(hands, g, *course, dt);
            snow.step(sim.s, sim.tune, g, *course, dt);
            spots->update(ride(), hands, g, *course, dt);
            time += dt;
        }
    }
    void frames(int n) { while (n-- > 0) frame(); }
    void tap(uint32_t button) { frame(button); frames(12); }
    // Opens the pause menu and takes the choice of that name.
    bool choose(const std::string& words) {
        tap(ui::Options);
        for (int i = 0; i < 14; ++i) { if (menu.choosing() == words) { tap(ui::Cross); return true; } tap(ui::Down); }
        return false;
    }
};

int main() {
    // Down every hill, and across it.
    for (int i = 0; i < levelCount; ++i) {
        const Course course(levels[i].id);
        if (!Practice::possible(course) || course.mountain) continue;
        Practice p;
        BoardSim sim;
        State from;
        from.pos = {5, course.trackCentre(5), 0};
        p.note(from, dt);
        p.open(course, from);
        int stops = 0, room = 0, stay = 0;
        double jump = 0, last = p.start(course).y, x = 0;
        for (int step = 0; step < 4000; ++step) {
            p.move(course, 1, 0, 1.0 / 60);
            const LessonStart at = p.start(course);
            jump = std::max(jump, std::fabs(at.y - last) - 3 * (at.x - x) - 0.02);
            last = at.y;
            if (at.x == x) break;
            x = at.x;
            if (step % 24) continue;
            ++stops;
            if (!p.fits(course)) continue;
            ++room;
            p.stand(sim, course);
            // Riding on over a jump with nothing pressed is another matter, so only the first moment counts.
            for (int k = 0; k < 24; ++k) sim.step({}, course.beneath(sim.s.pos), course, dt);
            stay += sim.s.fall == Fall::None;
        }
        std::printf("     %-22s %3d places, room at %3d, up after 0.2 s at %3d\n", levels[i].name, stops, room, stay);
        check(x > course.length - 13 && jump <= 0 && room > stops * 0.8 && stay > room * 0.97, std::string(levels[i].name) + ": the start goes smoothly from the top to the end, and holds a rider nearly everywhere");
    }
    std::ifstream file("BoardSim/data/mountain.bin", std::ios::binary);
    const std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    check(theMountain().load(reinterpret_cast<const uint8_t*>(data.data()), data.size()), "the mountain can be read");
    {
        const Course course(CourseId::Mountain);
        Practice p;
        BoardSim sim;
        State from;
        from.pos = {60, course.startY, 0};
        p.note(from, dt);
        p.open(course, from);
        int stops = 0, room = 0;
        for (int step = 0; step < 6000 && p.start(course).x < 5900; ++step) { p.move(course, 1, 0, 1.0 / 60); if (step % 10 == 0) { ++stops; room += p.fits(course); } }
        std::printf("     The Mountain: ended %.0f m down, room at %d of %d\n", p.start(course).x, room, stops);
        check(p.start(course).x > 2000 && room > stops / 2, "on the open mountain it follows the runs");
    }

    {  // out of a tree, off the hill
        const Course course(CourseId::TreeRun);
        for (const Feature& f : course.features) if (f.kind == Feature::Trunk) { check(!Practice::fits(course, (f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2), "nobody starts in a tree"); break; }
        check(!Practice::fits(course, 100, course.halfWidth + 5) && !Practice::fits(course, course.length + 50, 0), "nor off the hill");
    }
    {  // where the first start is
        Host h(CourseId::BunnyHill);
        h.frames(300);
        const double before = h.sim.s.pos.x, fast = length(h.sim.s.vel);
        h.frames(180);
        h.falls = true;
        for (int i = 0; i < 600 && h.sim.s.fall == Fall::None; ++i) h.frame();
        const double fell = h.sim.s.pos.x;
        h.frames(90);
        const State lies = h.sim.s;
        const double at = h.time;
        h.tap(ui::Down);
        const LessonStart from = h.menu.practice().start(*h.course);
        std::printf("     fell at %.0f m; the start is at %.0f m, %.1f m/s (the ride was at %.0f m with %.1f)\n", fell, from.x, from.speed, before, fast);
        check(h.menu.placing() && from.x < fell - 8 && from.x > before - 15 && from.speed > 2, "after a fall one press puts the start a little up the hill, at the speed they had there");
        check(h.sim.s.fall == Fall::None && std::fabs(h.sim.s.pos.x - from.x) < 0.01, "and the rider is seen there");
        h.tap(ui::Up);
        check(std::fabs(std::fmod(h.menu.practice().speed() / Practice::notch + 0.001, 1)) < 0.01 && h.menu.practice().speed() > from.speed, "a press makes it faster, by a round number");
        h.frame(ui::Circle);
        check(!h.menu.paused() && !h.menu.practicing() && h.sim.s.fall == lies.fall && length(h.sim.s.pos - lies.pos) < 0.5 && h.time - at < 0.3, "backing out leaves them lying where they fell");
    }
    {  // the whole way
        Host h(CourseId::Park);
        h.frames(200);
        check(h.choose("Practice a spot") && h.menu.placing(), "the pause menu leads to it");
        h.in.stickY = -1;
        h.frames(100);
        h.in.stickY = 0;
        for (int i = 0; i < 40 && !h.menu.practice().fits(*h.course); ++i) { h.in.stickY = -0.6; h.frame(); h.in.stickY = 0; }
        h.tap(ui::Up);
        const LessonStart from = h.menu.practice().start(*h.course);
        const int tops = h.tops;
        h.frame(ui::Cross);
        const State first = h.sim.s;
        check(h.menu.practicing() && !h.menu.paused() && std::fabs(first.pos.x - from.x) < 0.5, "and they ride from there");
        h.falls = true;
        double longest = 0;
        for (int tries = 0; tries < 5; ++tries) {
            for (int i = 0; i < 600 && h.sim.s.fall == Fall::None; ++i) h.frame();
            check(h.sim.s.fall != Fall::None, "they fall");
            h.frame(ui::Circle);
            check(same(h.sim.s, first), "one press and they are back, exactly as the first time");
            longest = std::max(longest, h.time);
        }
        h.falls = false;
        h.frames(30);
        h.frame(ui::Circle);
        check(same(h.sim.s, first) && h.goes == 6 && h.tops == tops, "also while they are still up");
        check(longest < 0.05, "with no wait");
        // Another speed, thought better of, then taken.
        const auto spot = [&] { return h.menu.practice().start(*h.course); };
        check(h.choose("Change your spot"), "the start can be changed");
        check(spot().x == from.x && spot().speed == from.speed, "and is where it was left");
        h.tap(ui::Up); h.tap(ui::Up); h.tap(ui::Circle); h.tap(ui::Circle);
        check(spot().speed == from.speed && h.menu.practicing(), "backing out keeps the old one");
        h.frame(ui::Circle);
        check(same(h.sim.s, first), "to go back to as well");
        h.choose("Change your spot"); h.tap(ui::Down); h.frame(ui::Cross);
        check(length(h.sim.s.vel) < length(first.vel) - 1, "a slower one is slower");
        h.frame(ui::Up);
        check(!h.menu.practicing() && h.tops == tops + 1, "from the top again it is an ordinary ride");
        h.falls = true;
        for (int i = 0; i < 600 && h.sim.s.fall == Fall::None; ++i) h.frame();
        const int goes = h.goes;
        h.frame(ui::Circle);
        check(h.sim.s.rising && h.goes == goes, "where the button gets them up");
    }
    std::printf(failures ? "%d failed\n" : "all good\n", failures);
    return failures != 0;
}
