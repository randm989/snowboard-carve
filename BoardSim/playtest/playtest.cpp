// Sends riders of rising skill down every course and reports where and why they fall.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/playtest.cpp -o playtest && ./playtest [rides] [route, counted from 0]
#include "../core/SoundFeel.h"
#include "Rider.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
using namespace playtest;

static const char* const falls[] = {"none", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
// Every level in play order, with the park ridden once along each of its lines. The open mountain
// is left out: it has no one line to follow, and tests/test_mountain.cpp rides its trails.
struct Route { const char* name; CourseId course; double line; };
static std::vector<Route> everyRoute() {
    std::vector<Route> all;
    for (const Level& l : levels) {
        if (l.id == CourseId::Mountain) continue;
        if (l.id != CourseId::Park) { all.push_back({l.name, l.id, 0}); continue; }
        all.push_back({"Park, the boxes", l.id, 0});
        all.push_back({"Park, the jumps", l.id, 6});
    }
    return all;
}
constexpr double dt = 1.0 / 120;

struct Result { bool finished; double x, seconds, air, spare; Fall fall; bool warned; };

// Could anyone still save this? Tries simple corrections from here, made at once: lean to match,
// with less, as much, more or the opposite edge, and with the board turned either way.
static bool savable(const BoardSim& from, const Course& course) {
    const double feet = std::pow(std::min(1.0, std::fabs(from.s.edge) / from.tune.maxEdge), 1 / from.tune.triggerCurve) * (from.s.edge < 0 ? -1 : 1);
    for (double twist : {0.0, -1.0, 1.0}) for (double foot : {0.0, 0.5 * feet, feet, 1.4 * feet, -0.4 * feet, -0.3, 0.3}) {
        BoardSim b = from;
        foot = std::max(-1.0, std::min(1.0, foot));
        for (int i = 0; i < 180 && b.s.fall == Fall::None; ++i)
            b.step({std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / b.tune.maxLean)), std::max(0.0, -foot), std::max(0.0, foot), i < 48 ? twist : 0}, course.sample(b.s.pos.x, b.s.pos.y), course, dt);
        if (b.s.fall == Fall::None) return true;
    }
    return false;
}

static Result ride(const Course& course, const Learner& learner, unsigned seed, bool lookBack, double line) {
    BoardSim b;
    const Ground start = course.sample(0, course.startY + line);
    b.reset(start.point, onPlane({1, 0, 0}, start.normal), 2);
    PilotOptions options;
    if (line != 0) options.lane = [line](double) { return line; };
    Rider rider(learner, course, seed, options);
    std::vector<BoardSim> past;
    std::vector<bool> warned;
    SoundFeel sound;
    Result r{};
    for (; r.seconds < 240 && b.s.fall == Fall::None && b.s.pos.x < course.length; r.seconds += dt) {
        const Input in = rider.ride(b.s, dt);
        if (lookBack) { past.push_back(b); warned.push_back(std::max(sound.level[SoundFeel::Slipping], sound.level[SoundFeel::Biting]) > 0.25); }
        const Ground under = course.sample(b.s.pos.x, b.s.pos.y);
        b.step(in, under, dt);
        sound.update(b.s, under.surface, dt);
        r.air = std::max(r.air, b.s.airborne ? b.s.airTime : 0.0);
    }
    r.x = b.s.pos.x; r.fall = b.s.fall; r.finished = b.s.fall == Fall::None && b.s.pos.x >= course.length;
    if (lookBack && r.fall != Fall::None && r.fall != Fall::Collided && r.fall != Fall::Crumpled) {
        // From the first warning sound of the wobble that ended the ride to the last moment it could be saved.
        int last = int(past.size()) - 1;
        while (last > 0 && int(past.size()) - last < 360 && !savable(past[size_t(last)], course)) --last;
        int first = int(past.size()) - 1;
        while (first > 0 && !warned[size_t(first)]) --first;
        for (int gap = 0, i = first; i > 0 && gap < 36; --i) { if (warned[size_t(i)]) { first = i; gap = 0; } else ++gap; }
        r.warned = true; r.spare = (last - first) * dt;
    }
    return r;
}

int main(int argc, char** argv) {
    const std::vector<Route> routes = everyRoute();
    const int rides = argc > 1 ? std::atoi(argv[1]) : 300;
    for (int id = argc > 2 ? std::atoi(argv[2]) : 0, end = argc > 2 ? id + 1 : int(routes.size()); id < end; ++id) {
        const Course course{routes[size_t(id)].course};
        const double line = routes[size_t(id)].line;
        std::printf("\n%s\nskill  finish  median m  s  | washed over caught crumpled collided nose stuck\n", routes[size_t(id)].name);
        std::map<int, std::array<int, 7>> where[2];  // beginners, then good riders
        std::vector<double> spare[2][7];
        for (int level = 0; level <= 10; ++level) {
            int done = 0, stuck = 0, by[7] = {};
            double time = 0;
            std::vector<double> reached;
            for (int i = 0; i < rides; ++i) {
                const Result r = ride(course, Learner::at(level / 10.0), unsigned(i), i < rides / 4, line);
                reached.push_back(r.x);
                if (r.finished) { ++done; time += r.seconds; }
                else if (r.fall == Fall::None) ++stuck;
                else { ++by[int(r.fall)]; if (level < 4 || level > 7) ++where[level > 7][int(r.x / 20)][size_t(r.fall)]; }
                if (r.warned) spare[level > 7][size_t(r.fall)].push_back(r.spare);
            }
            std::sort(reached.begin(), reached.end());
            const auto at = [](const std::vector<double>& v, double p) { return v.empty() ? NAN : v[size_t(p * double(v.size() - 1))]; };
            std::printf("%4.1f   %4.0f%%   %5.0f  %4.0f  | %5d %5d %5d %5d %5d %5d %5d\n", level / 10.0, 100.0 * done / rides, at(reached, 0.5), done ? time / done : 0,
                        by[1], by[2], by[3], by[4], by[5], by[6], stuck);
        }
        for (int good = 0; good < 2; ++good) for (int f = 1; f < 4; ++f) {
            const auto& v = spare[good][f];
            if (v.size() < 5) continue;
            const auto late = std::count_if(v.begin(), v.end(), [](double s) { return s < 0.25; });
            std::printf("%s, %s: %2.0f%% of %d falls sounded no warning a person could act on (under 0.25 s)\n", good ? "good riders" : "levels 0 to 0.7", falls[f], 100.0 * double(late) / double(v.size()), int(v.size()));
        }
        for (int good = 0; good < 2; ++good) {
            std::printf("%swhere %s fall:", good ? "\n" : "", good ? "good riders" : "beginners");
            for (auto& [bin, n] : where[good]) { int all = 0, most = 1; for (int f = 1; f < 7; ++f) { all += n[size_t(f)]; if (n[size_t(f)] > n[size_t(most)]) most = f; } std::printf("  %d m: %d (%s)", bin * 20, all, falls[most]); }
        }
        std::printf("\nlearning one thing, from a level 0.3 rider:");
        for (int t = -1; t < Learner::traits; ++t) {
            int done = 0; double x = 0;
            for (int i = 0; i < rides; ++i) { const Result r = ride(course, Learner::at(0.3, t, 1), unsigned(i), false, line); done += r.finished; x += std::min(r.x, course.length); }
            std::printf("\n  %-24s %3.0f%% finish, %3.0f m on average", t < 0 ? "nothing" : Learner::trait(t), 100.0 * done / rides, x / rides);
        }
        std::printf("\n");
    }
}
