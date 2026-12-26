// How every jump of a run lands: scripted riders ride the whole of it, and each time they are off the snow for longer than
// 0.12 s it is written down where, how far they flew and how hard they came down.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/landings.cpp -o landings && ./landings [level|all] [rides]
// Run it from the top of the repository, as the open mountain is read from BoardSim/data.
// `drop` is how far somebody would have to drop onto level snow to come down as hard: a landing that falls away with the
// rider has little, a flat one has all of the height. `slope` is that of the snow they come down on, `hill` that of the
// run around it, both in degrees and along their way. A landing is a downhill one where slope is the larger.
#include "../core/Courses.h"
#include "../core/Pilot.h"
#include "../core/TrailRider.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
using namespace board;

constexpr double dt = 1.0 / 120;
struct Landing { double at, speed, air, far, drop, slope, hill; bool fell; };

struct Watch {
    std::vector<Landing> all;
    bool up = false;
    Vec3 from;
    double speed = 0, air = 0, soon = 0;
    Vec3 falling;
    // After each step: the ride, the ground at a spot, and where along the run it is.
    template <class Height> void step(const State& s, const Height& high, double at) {
        if (soon > 0 && (soon -= dt) <= 0) soon = 0;
        if (soon > 0 && s.fall != Fall::None) { all.back().fell = true; soon = 0; }
        if (s.airborne) {
            if (!up) { up = true; from = s.pos; speed = length(s.vel); start = at; air = 0; }
            air += dt;
            falling = s.vel;
            return;
        }
        if (!up) return;
        up = false;
        if (air < 0.12) return;
        const double flat = std::max(0.1, std::hypot(falling.x, falling.y)), fx = falling.x / flat, fy = falling.y / flat;
        const auto slope = [&](double a, double b) { return (high(s.pos.x + fx * a, s.pos.y + fy * a) - high(s.pos.x + fx * b, s.pos.y + fy * b)) / (b - a); };
        const double here = slope(-0.6, 0.6), hill = slope(-16, 16), k = 1 / std::sqrt(1 + here * here);
        const double into = -(falling.z + here * flat) * k;  // m/s against the snow
        all.push_back({start, speed, air, std::hypot(s.pos.x - from.x, s.pos.y - from.y), into * into / (2 * 9.81 * ridePace * ridePace), std::atan(here) * 57.3, std::atan(hill) * 57.3, s.fall != Fall::None});
        soon = 1;
    }
    double start = 0;
};

static double middle(std::vector<double> v, double part = 0.5) { std::sort(v.begin(), v.end()); return v.empty() ? 0 : v[size_t(part * double(v.size() - 1))]; }

static int hard = 0, kinds = 0;
static void tell(const char* name, std::vector<Landing> all, int rides) {
    std::sort(all.begin(), all.end(), [](const Landing& a, const Landing& b) { return a.at < b.at; });
    std::printf("%s\n", name);
    for (size_t i = 0; i < all.size();) {
        size_t j = i + 1;
        while (j < all.size() && all[j].at - all[j - 1].at < 2.5) ++j;
        if (int(j - i) * 5 >= rides) {  // what one rider in five does
            const auto of = [&](double Landing::*m) { std::vector<double> v; for (size_t k = i; k < j; ++k) v.push_back(all[k].*m); return v; };
            int fell = 0;
            for (size_t k = i; k < j; ++k) fell += all[k].fell;
            const double drop = middle(of(&Landing::drop)), worst = middle(of(&Landing::drop), 0.9), slope = middle(of(&Landing::slope)), hill = middle(of(&Landing::hill));
            const bool bad = slope < hill + 2 && drop > 0.2;
            hard += bad; ++kinds;
            std::printf("  %5.0f m  %3d of %d  %4.1f m/s  %.2f s  %4.1f m  drop %.2f (%.2f)  slope %5.1f  hill %5.1f  fell %d%s\n", middle(of(&Landing::at)), int(j - i), rides, middle(of(&Landing::speed)), middle(of(&Landing::air)), middle(of(&Landing::far)), drop, worst, slope, hill, fell, bad ? "  FLAT" : "");
        }
        i = j;
    }
}

template <class Do> static void crew(int n, const Do& run) {
    std::atomic<int> next{0};
    std::vector<std::thread> all;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t) all.emplace_back([&] { for (int i; (i = next++) < n;) run(i); });
    for (std::thread& t : all) t.join();
}

int main(int argc, char** argv) {
    const char* only = argc > 1 && std::strcmp(argv[1], "all") ? argv[1] : nullptr;
    const int asked = argc > 2 ? std::atoi(argv[2]) : 24;
    std::mutex lock;
    for (const Level& level : levels) {
        if (only ? std::strcmp(only, level.key) != 0 : level.id == CourseId::Impossible) continue;  // nobody gets down that one, and it takes them long
        const int rides = level.id == CourseId::Mountain ? std::max(4, asked / 5) : asked;  // its lines are long
        if (level.id == CourseId::Mountain) {
            std::vector<uint8_t> data(1 << 25);
            FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
            data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
            if (f) std::fclose(f);
            Mountain& m = theMountain();
            if (!m.load(data.data(), data.size())) { std::printf("no mountain\n"); return 1; }
            std::vector<std::vector<Landing>> found(m.trails.size());
            crew(int(m.trails.size()) * rides, [&](int job) {
                const Trail& t = m.trails[size_t(job / rides)];
                Watch w;
                for (double from = 0; from < double(t.points.size()) - 25;) {
                    BoardSim b;
                    TrailRider rider;
                    rider.start(t, from);
                    rider.offset = 0.8 * ((job % rides + 0.5) / rides - 0.5);
                    const auto &p = t.points[size_t(from)], &q = t.points[size_t(from) + 6];
                    const Ground g = m.sample(p.x, p.y);
                    b.reset(g.point, onPlane({q.x - p.x, q.y - p.y, 0}, g.normal), 5);
                    w.up = false;
                    for (int i = 0; i < 120 * 400 && !rider.finished() && b.s.fall == Fall::None; ++i) {
                        b.step(rider.ride(b.s, b.tune, dt), m.sample(b.s.pos.x, b.s.pos.y), m, dt);
                        w.step(b.s, [&](double x, double y) { return m.sample(x, y).point.z; }, rider.at);
                        if (i > 600 && length(b.s.vel) < 0.3) break;
                    }
                    if (rider.finished()) break;
                    from = rider.at + 8;
                }
                std::lock_guard<std::mutex> hold(lock);
                auto& to = found[size_t(job / rides)];
                to.insert(to.end(), w.all.begin(), w.all.end());
            });
            for (size_t i = 0; i < found.size(); ++i) {
                const auto ends = m.endsOf(m.trails[i].points);
                tell((m.trails[i].name + " (kicker at " + std::to_string(ends.lip) + ")").c_str(), found[i], rides);
            }
            continue;
        }
        const Course c(level.id);
        for (int which = -1; which < int(c.ways().size()); ++which) {
            const Way* w = which < 0 ? nullptr : &c.ways()[size_t(which)];
            const auto on = [&](double x) { return w && x > w->x0 && x < w->x1; };
            const auto lane = [&](double x) { return on(x) ? w->line(x) : c.trackCentre(x); };
            std::vector<Landing> found;
            crew(rides, [&](int seed) {
                PilotOptions o;
                if (w) { o.lane = o.middle = lane; o.wide = [&](double x) { return on(x) ? w->half(x) : c.trackHalf(x); }; }
                const double end = w ? w->x1 + 30 : c.length;
                Watch watch;
                for (double from = w ? std::max(0.0, w->x0 - 40) : 0; from < end;) {
                    BoardSim b;
                    const double y = from > 0 ? lane(from) : c.startY;
                    const Ground at = c.sample(from, y);
                    b.reset(at.point, onPlane({1, (lane(from + 3) - lane(from)) / 3, 0}, at.normal), w ? 6 : 3);
                    Pilot pilot(c, seed % 2 ? skills::intermediate : skills::expert, unsigned(seed + 1), o);
                    watch.up = false;
                    double still = 0, t = 0;
                    for (; t < 900 && b.s.fall == Fall::None && b.s.pos.x < end && still < 3; t += dt) {
                        b.step(pilot(b.s, dt), c.sample(b.s.pos.x, b.s.pos.y), c, dt);
                        watch.step(b.s, [&](double x, double yy) { return c.sample(x, yy).point.z; }, b.s.pos.x);
                        still = length(b.s.vel) < 0.3 ? still + dt : 0;
                    }
                    if (b.s.pos.x >= end || t >= 900) break;
                    from = b.s.pos.x + 6;
                }
                std::lock_guard<std::mutex> hold(lock);
                found.insert(found.end(), watch.all.begin(), watch.all.end());
            });
            tell(w ? (std::string(level.name) + ": " + w->name).c_str() : level.name, found, rides);
        }
    }
    std::printf("\n%d of %d jumps land on the flat, harder than a drop of 0.2 m\n", hard, kinds);
}
