// How far a run can be ridden without deciding anything. A run where going straight is the quickest and the safest answer asks no questions.
// From the repository's root:
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/straight.cpp -o straight && ./straight boarder-cross Levels/cross-elbow-room.json
// Without arguments: every run in the game. WHERE=1 also lists each long stretch, in metres down the hill.
// FALLS=1 tells where the riders fell, PARTS=1 where the shortest way gains time, TIMES=1 leaves the sailing out, TRACE=x follows the board set off at x.
//   "sails"  From every 20 m of the run a board is set off at the speed riders have there, in 35 ways (five places across, seven headings), and nobody touches
//            anything. Told is the longest time until the best of them leaves the run, hits something or falls, and the share of the run's time that
//            lies in stretches of 4 s and more.
//   "times"  Three good riders who never brake or brake only for turns: "straight" takes the shortest way there is between the edges of the run, "middle" follows its bends.
//            Where straight is quicker and gets down as often, the bends are decoration.
#include "Boards.h"
#include "LevelFile.h"
#include "Pilot.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
using namespace board;

namespace {
void fit(BoardSim& b, PilotOptions& o) { Boards::fit(b.tune, 2); o.sidecut = b.tune.sidecut; o.steady = b.tune.steady; }

// The shortest way down between the edges of the run, `in` m inside them.
std::vector<double> taut(const Course& c, double in) {
    std::vector<double> y(size_t(c.length) + 60);
    const auto edge = [&](size_t i, int side) { const double half = std::max(0.5, c.trackHalf(double(i)) - in); return c.trackCentre(double(i)) + side * half; };
    for (size_t i = 0; i < y.size(); ++i) y[i] = c.trackCentre(double(i));
    for (size_t step : {32, 8, 2, 1}) for (int k = 0; k < 1500; ++k) for (size_t i = step; i + step < y.size(); ++i) y[i] = std::max(edge(i, -1), std::min(edge(i, 1), (y[i - step] + y[i + step]) / 2));
    return y;
}
struct Result { int down = 0; double time = 0; std::vector<double> at; };  // at: when they came past every 20 m, the middle one of them
Result race(const Course& c, const Skill& k, const std::function<double(double)>& lane, int seeds, std::vector<double>* speeds) {
    Result r; std::mutex m; std::atomic<int> next{0}; std::vector<std::thread> all; std::vector<double> times; std::vector<std::vector<double>> v(size_t(c.length / 20) + 2), past(v.size());
    for (int w = 0; w < 4; ++w) all.emplace_back([&] { for (int seed; (seed = next++) < seeds;) {
        PilotOptions o; o.lane = lane; BoardSim b; fit(b, o); Pilot p(c, k, unsigned(seed + 1), o);
        const double y0 = c.trackCentre(0); const Ground g = c.sample(0, y0);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
        double t = 0; size_t at = 0; std::vector<double> mine, when;
        for (; t < 600 && b.s.fall == Fall::None && b.s.pos.x < c.length; t += 1 / 120.0) { b.step(p(b.s, 1 / 120.0), c.beneath(b.s.pos), c, 1 / 120.0); while (double(at) * 20 <= b.s.pos.x) mine.push_back(length(b.s.vel)), when.push_back(t), ++at; }
        std::lock_guard<std::mutex> lock(m);
        for (size_t i = 0; i < mine.size() && i < v.size(); ++i) v[i].push_back(mine[i]), past[i].push_back(when[i]);
        if (b.s.pos.x >= c.length) ++r.down, times.push_back(t);
        else if (getenv("FALLS")) std::printf("      %s: fell at x %.0f, %.1f m off the middle, after %.0f s\n", k.name, b.s.pos.x, b.s.pos.y - c.trackCentre(b.s.pos.x), t);
    } });
    for (auto& t : all) t.join();
    std::sort(times.begin(), times.end()); if (!times.empty()) r.time = times[times.size() / 2];
    for (auto& x : past) { std::sort(x.begin(), x.end()); r.at.push_back(x.empty() ? 0 : x[x.size() / 2]); }
    if (speeds) { speeds->clear(); for (auto& x : v) { std::sort(x.begin(), x.end()); speeds->push_back(x.empty() ? speeds->empty() ? 8 : speeds->back() : x[x.size() / 2]); } }
    return r;
}
// Seconds until a board that nobody touches is off the run, in something or down, and how far it got.
struct Sail { double time = 0, to = 0; };
Sail sail(const Course& c, double x, double off, double turn, double v) {
    BoardSim b; PilotOptions o; fit(b, o);
    const double y = c.trackCentre(x) + off * c.trackHalf(x), way = std::atan((c.trackCentre(x + 4) - c.trackCentre(x - 4)) / 8) + turn;
    const Ground g = c.sample(x, y);
    b.reset(g.point, onPlane({std::cos(way), std::sin(way), 0}, g.normal), v);
    double t = 0;
    for (; t < 30 && b.s.fall == Fall::None && b.s.pos.x < c.length - 5; t += 1 / 120.0) {
        b.step({}, c.beneath(b.s.pos), c, 1 / 120.0);
        if (std::fabs(b.s.pos.y - c.trackCentre(b.s.pos.x)) > c.trackHalf(b.s.pos.x) + 1.5 || length(b.s.vel) < 2) break;
    }
    return {t, b.s.pos.x};
}
}  // namespace

int main(int n, char** a) {
    std::vector<std::string> keys;
    for (int i = 1; i < n; ++i) keys.push_back(a[i]);
    if (keys.empty()) for (const Level& l : levels) keys.push_back(l.key);
    const bool where = getenv("WHERE");
    const Skill braver{"middle, brakes", 0.10, 0.006, 6, 0.95, 1.15, 99, 1.1, 2.0, 0}, diver{"middle", 0.10, 0.006, 6, 0.95, 1.15, 99, 1.1, 2.0, 0, false}, str{"straight", 0.10, 0.006, 6, 0.95, 1.15, 99, 1.1, 2.0, 0, false};
    std::printf("%-26s %6s | sails: longest, share | straight s (down) | middle s | middle, brakes s\n", "run", "m");
    for (const std::string& key : keys) {
        CourseId id = CourseId::BunnyHill; bool found = false;
        if (key.find(".json") != std::string::npos) { std::ifstream in(key); std::stringstream t; t << in.rdbuf(); id = LevelFile::give(key, t.str()); const OwnLevel* own = ownLevel(id); found = own && own->wrong.empty(); if (own) for (const auto& w : own->wrong) std::printf("  %s\n", w.c_str()); }
        else for (const Level& l : levels) if (key == l.key) id = l.id, found = true;
        if (!found) { std::printf("%s: no such run, or it's refused\n", key.c_str()); continue; }
        Course c(id);
        for (size_t i = 0; i < c.charges().size(); ++i) if (c.charges()[i].lid > 0) c.blow(i);  // the way into a cavern is open from the start
        const int seeds = getenv("SEEDS") ? atoi(getenv("SEEDS")) : 12;
        std::vector<double> speeds;
        const std::vector<double> line = taut(c, 1.5);
        const Result m = race(c, diver, [&](double x) { return c.trackCentre(x); }, seeds, &speeds), w = race(c, braver, [&](double x) { return c.trackCentre(x); }, seeds, nullptr),
                     s = race(c, str, [&](double x) { return line[size_t(std::max(0.0, std::min(double(line.size()) - 1, x)))]; }, seeds, nullptr);
        if (getenv("LINES")) {  // the same rider on five lines through the bends, from the outside (-) to the inside (+), and on the shortest way: time and how many got down
            std::vector<double> bend(size_t(c.length) + 60);
            for (size_t i = 0; i < bend.size(); ++i) { double k = 0; for (int d = -8; d <= 8; ++d) { const double x = double(i) + d; k += c.trackCentre(x + 3) + c.trackCentre(x - 3) - 2 * c.trackCentre(x); } bend[i] = std::tanh(k / 17 / 9 / 0.006); }
            std::printf("%-26s", levelOf(id).name);
            for (double in : {-0.7, -0.35, 0.0, 0.35, 0.7}) { const Result r = race(c, diver, [&, in](double x) { const size_t i = size_t(std::max(0.0, std::min(double(bend.size()) - 1, x))); return c.trackCentre(x) + in * bend[i] * (c.trackHalf(x) - 0.5); }, seeds, nullptr); std::printf(" %+.2f: %5.1f (%2d)", in, r.time, r.down); }
            const auto turns = [&](const std::function<double(double)>& y) { double sum = 0; for (double x = 6; x < c.length - 6; ++x) sum += std::fabs(std::atan(y(x + 1) - y(x)) - std::atan(y(x) - y(x - 1))); return sum * 57.3 / c.length * 100; };
            const Skill lazy{"lazy", 0.10, 0.006, 6, 0.45, 0.45, 99, 1.1, 2.0, 0, false};
            const Result z = race(c, lazy, [&](double x) { return line[size_t(std::max(0.0, std::min(double(line.size()) - 1, x)))]; }, seeds, nullptr);
            std::printf("  the same without leaning much: %5.1f (%2d)", z.time, z.down);
            std::printf("  shortest: %5.1f (%2d)  turning per 100 m: %.0f degrees, shortest %.0f\n", s.time, s.down, turns([&](double x) { return c.trackCentre(x); }), turns([&](double x) { return line[size_t(x)]; })); std::fflush(stdout);
            continue;
        }
        if (getenv("TIMES")) { std::printf("%-20s shortest %.1f (%d) middle %.1f (%d) brakes %.1f (%d)\n", levelOf(id).name, s.time, s.down, m.time, m.down, w.time, w.down); continue; }
        // From each spot the longest sail; then the stretches are laid one after another, longest first.
        const int spots = std::max(1, int(c.length / 20) - 1); std::vector<Sail> best(static_cast<size_t>(spots)); std::atomic<int> next{0}; std::vector<std::thread> all;
        for (int k = 0; k < 4; ++k) all.emplace_back([&] { for (int i; (i = next++) < spots;) for (double off : {0.0, -0.3, 0.3, -0.65, 0.65}) for (int h = -3; h <= 3; ++h) { const Sail q = sail(c, 20 * i + 10, off, h * 0.11, speeds[size_t(i)]); if (q.time > best[size_t(i)].time) best[size_t(i)] = q; } });
        for (auto& t : all) t.join();
        std::vector<char> in(size_t(c.length) + 2); double longest = 0, covered = 0, total = 0;
        for (int i = 0; i < spots; ++i) { longest = std::max(longest, best[size_t(i)].time); if (best[size_t(i)].time >= 4) for (double x = 20 * i + 10; x < best[size_t(i)].to && x < c.length; ++x) in[size_t(x)] = 1; }
        for (size_t x = 0; x < size_t(c.length); ++x) { const double slow = 1 / std::max(2.0, speeds[std::min(speeds.size() - 1, x / 20)]); total += slow; if (in[x]) covered += slow; }
        std::printf("%-26s %6.0f | %5.1f s  %3.0f%% | %5.0f (%2d) | %5.0f (%2d) | %5.0f (%2d) of %d\n", levelOf(id).name, c.length, longest, 100 * covered / total, s.time, s.down, m.time, m.down, w.time, w.down, seeds);
        if (getenv("PARTS")) { std::printf("      s gained by the shortest way, every 100 m:"); for (size_t i = 5; i < m.at.size(); i += 5) std::printf(" %d:%+.1f", int(i) * 20, (m.at[i] - m.at[i - 5]) - (s.at[i] - s.at[i - 5])); std::printf("\n"); }
        if (getenv("TRACE")) { const double x0 = atof(getenv("TRACE")); const int i = int((x0 - 10) / 20); double bt = 0, bo = 0, bh = 0;
            for (double off : {0.0, -0.3, 0.3, -0.65, 0.65}) for (int h = -3; h <= 3; ++h) { const Sail q = sail(c, 20 * i + 10, off, h * 0.11, speeds[size_t(i)]); if (q.time > bt) bt = q.time, bo = off, bh = h * 0.11; }
            BoardSim b; PilotOptions o; fit(b, o); const double x = 20 * i + 10, y = c.trackCentre(x) + bo * c.trackHalf(x), way = std::atan((c.trackCentre(x + 4) - c.trackCentre(x - 4)) / 8) + bh; const Ground g = c.sample(x, y); b.reset(g.point, onPlane({std::cos(way), std::sin(way), 0}, g.normal), speeds[size_t(i)]);
            for (int k = 0; k < int(bt * 120); ++k) { if (k % 60 == 0) std::printf("   t %4.1f x %6.1f off %5.1f of %4.1f line %6.1f v %4.1f heads %5.1f line heads %5.1f\n", k / 120.0, b.s.pos.x, b.s.pos.y - c.trackCentre(b.s.pos.x), c.trackHalf(b.s.pos.x), c.trackCentre(b.s.pos.x), length(b.s.vel), 57.3 * std::atan2(b.s.vel.y, b.s.vel.x), 57.3 * std::atan((c.trackCentre(b.s.pos.x + 2) - c.trackCentre(b.s.pos.x - 2)) / 4)); b.step({}, c.beneath(b.s.pos), c, 1 / 120.0); } }
        if (where) { double end = -1; for (int i = 0; i < spots; ++i) if (best[size_t(i)].time >= 4 && best[size_t(i)].to > end + 15) { end = best[size_t(i)].to; std::printf("      from %d to %.0f m: %.1f s\n", 20 * i + 10, end, best[size_t(i)].time); } }
        std::fflush(stdout);
    }
}
