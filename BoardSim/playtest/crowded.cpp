// Rides every level with the other people on it, and without them, to see whether they spoil a
// learner's run. Each skill rides three times in company: steering around people it can see, never
// looking, which is the worst a player could do, and steering around people it cannot touch, which
// shows how many of the falls come from the scripted rider's own dodging.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/crowded.cpp -o crowded && ./crowded [rides] [hard] [crowd] [level]
// hard and crowd are the ones in RidersTuning, to try others. Level is counted from 0; all without it.
#include "../core/Riders.h"
#include "Rider.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace playtest;

constexpr double dt = 1.0 / 120;
enum Company { Alone, Looking, Blind, Ghosts, Companies };

struct Run { bool done = false; double x = 0, seconds = 0, close = 0; Riders::Doing hit = Riders::Doing::Ride; bool struck = false; double struckAt = 0; int brushes = 0; double nearest = 1e9; Fall fall = Fall::None; };

static Run ride(const Course& c, double level, unsigned seed, Company company, const RidersTuning& tune) {
    BoardSim b;
    const Ground start = c.start();
    b.reset(start.point, onPlane({1, 0, 0}, start.normal), 2);
    Snow snow;
    snow.reset(start.point);
    Riders people(c);
    people.tune = tune;
    if (company != Alone) for (unsigned i = 0; i <= seed % 7; ++i) people.reset(b.s);
    Rider rider(Learner::at(level), c, seed);
    Run r;
    for (; r.seconds < 240 && b.s.fall == Fall::None && b.s.pos.x < c.length; r.seconds += dt) {
        rider.others().clear();
        if (company == Looking || company == Ghosts) for (auto& p : people.people()) {
            const State& o = p->sim.s;
            const Vec3 to = o.pos - b.s.pos;
            if (to.x > -1 && length(to) < 30) rider.others().push_back({o.pos.x, o.pos.y, o.fall == Fall::None ? o.vel.x : 0, o.fall == Fall::None ? o.vel.y : 0, 1.5});
        }
        const Ground under = c.sample(b.s.pos.x, b.s.pos.y);
        b.step(rider.ride(b.s, dt), under, dt);
        if (company == Alone) continue;
        std::vector<std::pair<const Riders::Person*, Riders::Doing>> doing;  // before anybody is knocked down
        for (auto& p : people.people()) doing.push_back({p.get(), p->doing});
        people.step(b.s, b.tune, under, snow, dt);
        double nearest = 1e9;
        for (auto& p : people.people()) {
            const double away = length(p->sim.s.pos - b.s.pos);
            if (away < 1.5) r.close += dt;
            if (away < nearest) { nearest = away; for (auto& d : doing) if (d.first == p.get()) r.hit = d.second; }
        }
        people.events.clear();
        if (company == Ghosts) people.struck = false, people.nudge = 0;
        if (people.nudge != 0) ++r.brushes;
        b.s.leanRate += people.nudge;
        people.nudge = 0;
        r.nearest = nearest;
        if (people.struck) { r.struck = true; r.struckAt = b.s.pos.x; break; }
    }
    r.x = b.s.pos.x;
    r.fall = b.s.fall;
    r.done = !r.struck && b.s.fall == Fall::None && b.s.pos.x >= c.length;
    return r;
}

int main(int argc, char** argv) {
    const int rides = argc > 1 ? std::atoi(argv[1]) : 24;
    RidersTuning tune;
    if (argc > 2) tune.hard = std::atof(argv[2]);
    if (argc > 3) tune.crowd = std::atof(argv[3]);
    const int only = argc > 4 ? std::atoi(argv[4]) : -1;
    int number = 0;
    const double skills[] = {0.3, 0.6, 1.0};
    struct Row { const Level* level; double skill; std::vector<Run> runs[Companies]; };
    std::vector<Row> rows;
    for (const Level& l : levels) if (l.id != CourseId::Mountain && (only < 0 || only == number++)) for (double s : skills) { rows.push_back({&l, s, {}}); for (auto& r : rows.back().runs) r.resize(size_t(rides)); }
    std::atomic<size_t> next{0};
    std::vector<std::thread> crew;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); ++i) crew.emplace_back([&] {
        for (size_t n; (n = next++) < rows.size() * size_t(rides);) {
            Row& row = rows[n / size_t(rides)];
            const Course c(row.level->id);
            for (Company k : {Alone, Looking, Blind, Ghosts}) row.runs[k][n % size_t(rides)] = ride(c, row.skill, unsigned(n % size_t(rides)), k, tune);
        }
    });
    for (std::thread& t : crew) t.join();
    static const char* const names[] = {"alone", "steering", "never looking", "untouchable"};
    static const char* const falls[] = {"", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
    std::printf("Of %d rides each. Near: somebody was within 6 m at the fall.\n", rides);
    for (const Row& row : rows) {
        std::printf("%s, skill %.1f\n", row.level->name, row.skill);
        for (int k = 0; k < Companies; ++k) {
            int done = 0, hit = 0, resting = 0, brushes = 0, near = 0, kinds[7] = {};
            double x = 0;
            for (const Run& r : row.runs[k]) {
                done += r.done; x += r.x / rides; brushes += r.brushes;
                if (r.struck) { ++hit; resting += r.hit != Riders::Doing::Ride; }
                else if (!r.done) { ++kinds[size_t(r.fall)]; near += r.nearest < 6; }
            }
            std::printf("  %-14s %3.0f%%  %4.0f m  |", names[k], 100.0 * done / rides, x);
            if (k != Alone) std::printf(" rode into %d (%d resting), %d brushes; other falls %d near;", hit, resting, brushes, near);
            for (int f = 1; f < 7; ++f) if (kinds[f]) std::printf(" %s %d", falls[f], kinds[f]);
            std::printf("\n");
        }
    }
}
