// Whether a mission can be won by pointing the board down the hill. Rides each story mission, every miss ending the ride:
//   "points it"  takes the shortest way there is between the edges of the run, never brakes and hardly tilts the board: somebody who divebombs it
//   "dives"      the same way and speed, but turns as hard as it has to and goes round what it sees
//   "rides"      follows the run and brakes for its bends
// Told for each: how many got to the end, how many of those without a fall, and where the others ended. Then how much the run and the shortest way turn.
//   From BoardSim: g++ -std=c++20 -O2 -pthread playtest/dive.cpp -o /tmp/dive && /tmp/dive 12 one-more,easy-money
#include "../core/Blasts.h"
#include "../core/GameUi.h"
#include "../core/Missions.h"
#include "../core/Pilot.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <thread>
using namespace board;
static const double DT = 1.0 / 120;
static std::vector<double> taut(const Course& c, double in) {
    std::vector<double> y(size_t(c.length) + 90);
    const auto edge = [&](size_t i, int side) { return c.trackCentre(double(i)) + side * std::max(0.5, c.trackHalf(double(i)) - in); };
    for (size_t i = 0; i < y.size(); ++i) y[i] = c.trackCentre(double(i));
    for (size_t step : {32, 8, 2, 1}) for (int k = 0; k < 1500; ++k) for (size_t i = step; i + step < y.size(); ++i) y[i] = std::max(edge(i, -1), std::min(edge(i, 1), (y[i - step] + y[i + step]) / 2));
    return y;
}
struct Told { bool down = false; int falls = 0; double at = 0, time = 0, top = 0; };
static Told ride(int at, const Skill& skill, const std::vector<double>* line, unsigned seed) {
    Told told; Missions m; m.choose(at); m.school.level = int(Helper::Expert); m.stand(Scene::Before); for (bool& b : m.taught) b = true;
    Course c(m.mission().course); Riders riders(c); BoardSim me; Snow snow; Blasts blasts;
    blasts.reset(c, false);
    const LessonStart from = m.start(); const Ground g0 = c.sample(from.x, from.y);
    me.reset(g0.point, onPlane(from.heading, g0.normal), from.speed);
    riders.reset(me.s, !m.crowd()); snow.reset(me.s.pos); m.begin(riders, c, me.s);
    PilotOptions o;
    if (line) o.lane = [line](double x) { return (*line)[size_t(std::max(0.0, std::min(double(line->size()) - 1, x)))]; };
    else if (m.mission().follow.any()) o.lane = [&](double x) { return c.trackCentre(x) + c.traces()[0].off(x); };
    Pilot pilot(c, skill, seed, o);
    double lying = 0, still = 0;
    for (double t = 0; t < 420; t += DT) {
        told.at = me.s.pos.x; told.time = t;
        if (m.moves()) { told.down = true; return told; }
        if (m.mission().avalanche.head > 0) m.act = t > 16 ? "" : t < 2 ? "on" : t < 4 ? "hold" : t < 7 ? "throw" : t < 14 ? "break" : "run";
        const double slow = m.slow();
        const Input in = m.plays() ? m.play(me.s, c, DT) : pilot(me.s, DT);
        m.prepare(me.tune, me.s); blasts.step(c, me.s, snow, DT);
        const Ground g = c.beneath(me.s.pos);
        const bool up = me.s.fall == Fall::None;
        me.step(in, g, c, DT * slow); riders.step(me.s, me.tune, g, snow, DT); m.update(me.s, riders, c, DT);
        told.top = std::max(told.top, length(me.s.vel));
        if (up && me.s.fall != Fall::None) { ++told.falls; if (getenv("FALLS")) std::printf("      %s fell at %.0f, %+.1f off, %.1f m/s, %d\n", skill.name, me.s.pos.x, me.s.pos.y - c.trackCentre(me.s.pos.x), length(me.s.vel), int(me.s.fall)); }
        if (m.view().failed || told.falls > 8) return told;
        lying = me.s.fall != Fall::None ? lying + DT : 0;
        still = length(me.s.vel) < 0.4 && lying == 0 && t > 15 && slow > 0.5 ? still + DT : 0;
        if ((lying > 3 && length(me.s.vel) < 0.5) || lying > 8 || still > 4) { const double x = me.s.pos.x - 4, y = pilot.wantSpeed > 0 && o.lane ? o.lane(x) : c.trackCentre(x); const Ground u = c.under({x, y, me.s.pos.z + 1.5}); me.reset(u.point, onPlane({1, 0, 0}, u.normal), 3); lying = still = 0; }
    }
    return told;
}
int main(int n, char** v) {
    const int rides = n > 1 ? atoi(v[1]) : 12;
    const Skill who[] = {{"points it", 0.10, 0.006, 6, 0.30, 0.30, 99, 1.1, 2.0, 0, false}, {"dives", 0.10, 0.006, 6, 0.95, 1.15, 99, 1.1, 2.0, 0, false}, {"rides", 0.10, 0.006, 6, 0.95, 0.9, 14, 1.1, 2.0, 0}};
    for (int i = 0; i < Missions::count(); ++i) {
        const Mission& x = missions()[size_t(i)];
        if (!x.story || (n > 2 && !strstr(v[2], x.key))) continue;
        const Course c(x.course); const std::vector<double> line = taut(c, 1.5);
        const auto turns = [&](const std::function<double(double)>& y) { double sum = 0; for (double a = 20; a < c.length - 20; ++a) sum += std::fabs(std::atan(y(a + 1) - y(a)) - std::atan(y(a) - y(a - 1))); return sum * 57.3 / (c.length - 40) * 100; };
        std::printf("%s, %.0f m, turns %.0f degrees in 100 m, the shortest way %.0f\n", x.title, c.length, turns([&](double a) { return c.trackCentre(a); }), turns([&](double a) { return line[size_t(a)]; }));
        for (const Skill& s : who) {
            std::vector<Told> all(static_cast<size_t>(rides)); std::atomic<int> next{0}; std::vector<std::thread> crew;
            for (int k = 0; k < 4; ++k) crew.emplace_back([&] { for (int j; (j = next++) < rides;) all[size_t(j)] = ride(i, s, &s == &who[2] ? nullptr : &line, unsigned(j + 1)); });
            for (auto& t : crew) t.join();
            int down = 0, clean = 0; double time = 0, falls = 0, top = 0; std::map<int, int> ends;
            for (const Told& t : all) { down += t.down; clean += t.down && !t.falls; time += t.down ? t.time : 0; falls += t.falls; top += t.top / rides; if (!t.down) ++ends[int(t.at / 20) * 20]; }
            std::printf("   %-10s end %3d%%  clean %3d%%  falls %.1f  %4.0f s  top %.0f m/s  ended at", s.name, 100 * down / rides, 100 * clean / rides, falls / rides, down ? time / down : 0, top);
            for (auto [a, k] : ends) std::printf(" %d:%d", a, k);
            std::printf("\n"); std::fflush(stdout);
        }
    }
}
