// Rides every level with the other people on it, and without them, to see whether they spoil a
// learner's run. Each skill rides twice in company: once steering around people it can see, and
// once never looking, which is the worst a player could do.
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
enum Company { Alone, Looking, Blind };

struct Run { bool done = false; double x = 0, seconds = 0, close = 0; Riders::Doing hit = Riders::Doing::Ride; bool struck = false; double struckAt = 0; int ranInto = 0; };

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
        if (company == Looking) for (auto& p : people.people()) {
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
        for (const Riders::Event& e : people.events) r.ranInto += e.what == Riders::Event::Bumped;
        people.events.clear();
        if (people.struck) { r.struck = true; r.struckAt = b.s.pos.x; break; }
    }
    r.x = b.s.pos.x;
    r.done = !r.struck && b.s.fall == Fall::None && b.s.pos.x >= c.length;
    if (r.struck) --r.ranInto;  // that one was the player's doing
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
    struct Row { const Level* level; double skill; std::vector<Run> runs[3]; };
    std::vector<Row> rows;
    for (const Level& l : levels) if (l.id != CourseId::Mountain && (only < 0 || only == number++)) for (double s : skills) { rows.push_back({&l, s, {}}); for (auto& r : rows.back().runs) r.resize(size_t(rides)); }
    std::atomic<size_t> next{0};
    std::vector<std::thread> crew;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); ++i) crew.emplace_back([&] {
        for (size_t n; (n = next++) < rows.size() * size_t(rides);) {
            Row& row = rows[n / size_t(rides)];
            const Course c(row.level->id);
            for (Company k : {Alone, Looking, Blind}) row.runs[k][n % size_t(rides)] = ride(c, row.skill, unsigned(n % size_t(rides)), k, tune);
        }
    });
    for (std::thread& t : crew) t.join();
    std::printf("                       finish            average m         rode into somebody, of %d   people who ran\nlevel          skill   alone look blind  alone look blind  look blind  (resting) at m   into the player\n", rides);
    for (const Row& row : rows) {
        double done[3] = {}, x[3] = {}, where = 0;
        int struck[3] = {}, resting = 0, into = 0;
        for (int k = 0; k < 3; ++k) for (const Run& r : row.runs[k]) {
            done[k] += 100.0 * r.done / rides; x[k] += r.x / rides; struck[k] += r.struck; into += r.ranInto;
            if (r.struck) { where += r.struckAt; resting += r.hit != Riders::Doing::Ride; }
        }
        std::printf("%-14s %4.1f   %4.0f%% %4.0f%% %4.0f%%   %4.0f %4.0f %4.0f    %3d  %3d     %3d    %5.0f       %3d\n", row.level->name, row.skill, done[0], done[1], done[2], x[0], x[1], x[2], struck[1], struck[2], resting,
                    struck[1] + struck[2] ? where / (struck[1] + struck[2]) : 0, into);
    }
}
