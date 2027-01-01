// The same questions as straight.cpp, for the groomed runs of The Mountain, which have no Layout: how long a board rides on untouched, and whether the
// shortest way between the edges of a run is quicker than following its bends. Pilot doesn't see what stands on the mountain, so this is about snow and bends.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/straight_mountain.cpp -o straight_mountain && ./straight_mountain "East Ridge"
// Without arguments: every groomed run. WHERE=1 lists the long stretches, SEEDS=n rides.
#include "Boards.h"
#include "Pilot.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>
using namespace board;

namespace {
void fit(BoardSim& b, PilotOptions& o) { Boards::fit(b.tune, 2); o.sidecut = b.tune.sidecut; o.steady = b.tune.steady; }
struct Run {
    double x0 = 0, x1 = 0;
    std::vector<double> y, half, bend, taut;  // for each metre down the hill from x0
    size_t at(double x) const { return size_t(std::max(0.0, std::min(double(y.size()) - 1, x - x0 + 0.5))); }
    explicit Run(const Trail& t) {
        x0 = std::ceil(t.points.front().x); x1 = std::floor(t.points.back().x);
        size_t p = 0;
        for (double x = x0; x <= x1; ++x) {
            while (p + 2 < t.points.size() && t.points[p + 1].x < x) ++p;
            const auto &a = t.points[p], &b = t.points[p + 1];
            y.push_back(a.y + (b.y - a.y) * std::max(0.0, std::min(1.0, (x - a.x) / std::max(0.01, b.x - a.x))));
        }
        const auto up = [&](size_t i, int d) { return y[size_t(std::max(0, std::min(int(y.size()) - 1, int(i) + d)))]; };
        for (size_t i = 0; i < y.size(); ++i) {
            const double lean = (up(i, 3) - up(i, -3)) / 6;
            half.push_back(Mountain::groomedHalf(x0 + double(i)) * std::min(1.6, std::sqrt(1 + lean * lean)));
            double k = 0; for (int d = -6; d <= 6; d += 2) k += (up(i, d + 9) + up(i, d - 9) - 2 * up(i, d)) / 81 / 7;
            bend.push_back(std::tanh(k / 0.006));
        }
        taut = y;
        for (size_t step : {32, 8, 2, 1}) for (int k = 0; k < 1200; ++k) for (size_t i = step; i + step < y.size(); ++i) taut[i] = std::max(y[i] - half[i] + 1.5, std::min(y[i] + half[i] - 1.5, (taut[i - step] + taut[i + step]) / 2));
    }
};
struct Result { int down = 0; double time = 0; std::vector<double> at; };
Result race(const Course& c, const Run& r, const std::function<double(double)>& lane, int seeds, std::vector<double>* speeds) {
    const Skill diver{"middle", 0.10, 0.006, 6, 0.95, 1.15, 99, 1.1, 2.0, 0, false};
    Result out; std::mutex m; std::atomic<int> next{0}; std::vector<std::thread> all; std::vector<double> times; std::vector<std::vector<double>> v(r.y.size() / 20 + 2), past(v.size());
    for (int w = 0; w < 4; ++w) all.emplace_back([&] { for (int seed; (seed = next++) < seeds;) {
        PilotOptions o; o.lane = lane; BoardSim b; fit(b, o); Pilot p(c, diver, unsigned(seed + 1), o);
        const Ground g = c.sample(r.x0 + 2, lane(r.x0 + 2));
        b.reset(g.point, onPlane({1, lane(r.x0 + 4) - lane(r.x0 + 2), 0}, g.normal), 5);
        double t = 0; std::vector<double> fast, when;
        for (; t < 700 && b.s.fall == Fall::None && b.s.pos.x < r.x1 - 3; t += 1 / 120.0) { b.step(p(b.s, 1 / 120.0), c.beneath(b.s.pos), c, 1 / 120.0); while (r.x0 + double(fast.size()) * 20 <= b.s.pos.x) fast.push_back(length(b.s.vel)), when.push_back(t); }
        std::lock_guard<std::mutex> lock(m);
        for (size_t i = 0; i < fast.size() && i < v.size(); ++i) v[i].push_back(fast[i]), past[i].push_back(when[i]);
        if (b.s.pos.x >= r.x1 - 3) ++out.down, times.push_back(t);
        else if (getenv("FALLS")) std::printf("      fell at x %.0f, %.1f m off the middle\n", b.s.pos.x, b.s.pos.y - r.y[r.at(b.s.pos.x)]);
    } });
    for (auto& t : all) t.join();
    std::sort(times.begin(), times.end()); if (!times.empty()) out.time = times[times.size() / 2];
    for (auto& x : past) { std::sort(x.begin(), x.end()); out.at.push_back(x.empty() ? 0 : x[x.size() / 2]); }
    if (speeds) { speeds->clear(); for (auto& x : v) { std::sort(x.begin(), x.end()); speeds->push_back(x.empty() ? speeds->empty() ? 8 : speeds->back() : x[x.size() / 2]); } }
    return out;
}
struct Sail { double time = 0, to = 0; };
Sail sail(const Course& c, const Run& r, double x, double off, double turn, double v) {
    BoardSim b; PilotOptions o; fit(b, o);
    const size_t i = r.at(x); const double y = r.y[i] + off * r.half[i], way = std::atan((r.y[r.at(x + 4)] - r.y[r.at(x - 4)]) / 8) + turn;
    const Ground g = c.sample(x, y);
    b.reset(g.point, onPlane({std::cos(way), std::sin(way), 0}, g.normal), v);
    double t = 0;
    for (; t < 30 && b.s.fall == Fall::None && b.s.pos.x < r.x1 - 5; t += 1 / 120.0) {
        b.step({}, c.beneath(b.s.pos), c, 1 / 120.0);
        const size_t k = r.at(b.s.pos.x);
        if (std::fabs(b.s.pos.y - r.y[k]) > r.half[k] + 1.5 || length(b.s.vel) < 2) break;
    }
    return {t, b.s.pos.x};
}
}  // namespace

int main(int n, char** a) {
    { std::ifstream in("BoardSim/data/mountain.bin", std::ios::binary); const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {}); if (!theMountain().load(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size())) { std::printf("no mountain\n"); return 1; } }
    const Course c(CourseId::Mountain);
    const int seeds = getenv("SEEDS") ? atoi(getenv("SEEDS")) : 6;
    for (const Trail& t : theMountain().trails) {
        if (!t.groomed) continue;
        bool wanted = n < 2; for (int i = 1; i < n; ++i) wanted |= t.name == a[i];
        if (!wanted) continue;
        const Run r(t); std::vector<double> speeds;
        const Result m = race(c, r, [&](double x) { return r.y[r.at(x)]; }, seeds, &speeds), s = race(c, r, [&](double x) { return r.taut[r.at(x)]; }, seeds, nullptr);
        std::printf("%-18s %5.0f m | middle %5.1f (%d) shortest %5.1f (%d)", t.name.c_str(), r.x1 - r.x0, m.time, m.down, s.time, s.down);
        for (double in : {-0.4, 0.4}) { const Result q = race(c, r, [&, in](double x) { const size_t i = r.at(x); return r.y[i] + in * r.bend[i] * r.half[i]; }, seeds, nullptr); std::printf(" %+.1f: %5.1f (%d)", in, q.time, q.down); }
        const int spots = std::max(1, int((r.x1 - r.x0) / 20) - 1); std::vector<Sail> best(static_cast<size_t>(spots)); std::atomic<int> next{0}; std::vector<std::thread> all;
        for (int k = 0; k < 4; ++k) all.emplace_back([&] { for (int i; (i = next++) < spots;) for (double off : {0.0, -0.3, 0.3, -0.65, 0.65}) for (int h = -3; h <= 3; ++h) { const Sail q = sail(c, r, r.x0 + 20 * i + 10, off, h * 0.11, speeds[std::min(speeds.size() - 1, size_t(i))]); if (q.time > best[size_t(i)].time) best[size_t(i)] = q; } });
        for (auto& w : all) w.join();
        double longest = 0, covered = 0, total = 0, end = -1;
        for (size_t x = 0; x < r.y.size(); ++x) { const double slow = 1 / std::max(2.0, speeds[std::min(speeds.size() - 1, x / 20)]); total += slow; for (const Sail& q : best) if (const double from = r.x0 + 20 * double(&q - best.data()) + 10; q.time >= 4 && r.x0 + double(x) >= from && r.x0 + double(x) < q.to) { covered += slow; break; } }
        for (const Sail& q : best) longest = std::max(longest, q.time);
        std::printf(" | untouched: %4.1f s, %3.0f%%\n", longest, 100 * covered / total);
        if (getenv("WHERE")) for (int i = 0; i < spots; ++i) if (best[size_t(i)].time >= 6 && best[size_t(i)].to > end + 15) { end = best[size_t(i)].to; std::printf("      from %.0f to %.0f: %.1f s\n", r.x0 + 20 * i + 10, end, best[size_t(i)].time); }
        std::fflush(stdout);
    }
}
