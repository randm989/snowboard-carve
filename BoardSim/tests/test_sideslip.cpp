// Rides Falling Leaf the way it is taught: the board across the hill all the way down, on one
// uphill edge, easing and pressing that edge for speed and pointing one end of the board a
// little downhill to drift. Fails if fewer than 80% get down.
//   test_sideslip           a row for each start
//   test_sideslip trace N   what start N does, twice a second; a third number is another course
// The same rider, who lets the board run where it is mellow, also has to get down what is too steep and rough to carve: there
// is always a careful way.
//   test_sideslip <key> [starts]   that for one level
#include "Lost.h"
#include "Pilot.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <thread>
using namespace board;

static const double DT = 1.0 / 120, LIMIT = 420, MELLOW = 11.5, DEG = 57.29578;
static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }

struct Slipper {
    const Course& c;
    double side;             // 1 stands with the nose to the right and the right edge uphill, -1 the other way
    double pace, swing;      // m/s down the hill, and how far an end of the board may point downhill, rad
    double noise;
    size_t delay;            // steps between something happening and the rider answering it
    unsigned n;
    double mellow;           // degrees below which it lets one end of the board run
    std::deque<State> seen;
    Input in;
    double wobble[3] = {};

    double random() { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; }

    static void thumb(double& at, double want, double perSecond) { at += clamp(want - at, -perSecond * DT, perSecond * DT); }

    // How far the nose points downhill from straight across, rad.
    double nose(const State& s) const { return std::atan2(s.heading.x, side * s.heading.y); }

    Input operator()(const State& now) {
        seen.push_back(now);
        if (seen.size() > delay) seen.pop_front();
        const State& s = seen.front();
        for (double& w : wobble) w += (-w / 0.4 + noise * random() * 18) * DT;  // slow drift of hands and judgement

        // Where to be: the middle of the open snow a little further down.
        const double x = s.pos.x, down = s.vel.x, along = dot(s.vel, s.heading);
        const double off = c.trackCentre(x + 8) - s.pos.y;
        const double bends = (c.trackCentre(x + 9) - c.trackCentre(x + 1)) / 8;  // m to the side for each one down
        const bool shelf = c.pitchAt(x + 1) < mellow;

        // Aim for a sideways speed, and point an end of the board downhill as far as it takes. Always
        // slower than the slide itself: if the board runs off along its length it is no longer sideslipping.
        const double fall = std::tan(c.pitchAt(x) / DEG);
        double drift = side * clamp(0.5 * off + 0.6 * bends * down, -1.6, 1.6), reach = swing;
        if (shelf) {  // too flat to slide sideways: let one end run, further round, and never fast
            const double aim = off - 0.8 * (s.vel.y - bends * down);  // it takes a moment to turn round
            const int toOpen = side * aim > 0 ? 1 : -1;
            const int end = std::fabs(aim) > 2.5 ? toOpen : s.travel;
            drift = end == s.travel ? 2.0 * end : 1.35 * end;
            reach = 1.1;
        }
        const double lack = drift - (shelf ? along : side * s.vel.y);
        double point = std::asin(clamp((0.12 * lack + 0.045 * clamp(lack * 4, -1, 1)) / fall, -std::sin(reach), std::sin(reach)));
        point += 0.3 * wobble[0];

        // The feet: the edge that holds a steady slide on this slope, more when too fast, and slower
        // still while the open snow is far to the side.
        const double want = std::min(pace, 1.4 / std::max(0.1, std::fabs(bends))) * (1 - 0.4 * clamp((std::fabs(off) - 3) / 5, 0, 1));  // and where the run crosses the hill
        const double steady = std::pow(std::max(0.0, fall - 0.11) / 0.77 / 1.05, 1 / 1.3);
        double press = steady + 0.12 * (down - want);
        if (shelf) press = 0.12 + 0.10 * std::max(0.0, length(s.vel) - 3.5);
        press = clamp(press + 0.1 * wobble[1], 0.10, 1.0);  // all of it, on the steepest

        // Snow this soft stops a board that lies across the hill. So let an end run, off the edge, until it goes again.
        if (c.surfaceAt(x, s.pos.y).depth > 0.24) {
            press = clamp(press - 0.25 * clamp((want - down) / want, 0, 1), 0.04, 1.0);
            if (down < 0.6 * want) point = std::copysign(1.0 * clamp(1.2 - down / want, 0, 1), side * s.travel * off < 0 && std::fabs(off) > 1.5 ? -side * s.travel : side * s.travel) * 1.0;
        }
        const double turn = clamp(1.6 * (point - nose(s)) + 0.25 * side * s.yawRate, -1, 1);
        thumb(side > 0 ? in.right : in.left, press, 2.5);
        thumb(in.twist, -side * turn, 5);
        thumb(in.lean, clamp(s.balancedLean * s.travel / 0.9 + 0.1 * wobble[2], -1, 1), 4);
        return in;
    }
};

struct Run { State s; double t = 0, top = 0, across = 0, slid = 0; bool done = false, lost = false; };

static Run ride(const Course& c, unsigned k, bool trace, double mellow = 8.5) {
    unsigned n = k * 2654435761u + 5u;
    auto vary = [&] { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; };
    vary();
    const double side = k % 2 ? -1 : 1;
    const Ground g = c.sample(0, c.startY + 3 * vary());
    Slipper rider{c, side, 3.1 + 0.6 * vary(), 0.55 + 0.1 * vary(), 0.4 + 0.2 * vary(), size_t(24 + 6 * vary()), n, mellow, {}, {}};
    BoardSim b;
    b.reset(g.point, onPlane({0.7 + 0.2 * vary(), side, 0}, g.normal), 1.2 + 0.5 * vary());
    std::unique_ptr<Pilot> runner;
    Lost lost;
    Run r;
    const State& s = b.s;
    for (int i = 0; r.t < LIMIT && s.pos.x < c.length && s.fall == Fall::None; r.t += DT, ++i) {
        // Nobody side-slips over a gap: there it lets the board run, and brakes again on the far side.
        const bool leap = std::any_of(c.notches().begin(), c.notches().end(), [&](const Notch& q) { return s.pos.x > q.x - 26 && s.pos.x < q.x + (runner && length(s.vel) > 6 ? 150 : 45); });
        if (leap && !runner) runner = std::make_unique<Pilot>(c, skills::expert, k + 1);
        if (!leap && runner) { runner.reset(); rider.seen.clear(); rider.side = s.heading.y > 0 ? 1 : -1; }
        b.step(runner ? (*runner)(s, DT) : rider(s), c.sample(s.pos.x, s.pos.y), c, DT);
        lost.step(s, c, DT);
        if (lost.on()) { r.lost = true; break; }
        r.top = std::max(r.top, length(s.vel));
        if (std::fabs(rider.nose(s)) < 0.8) r.across += DT;
        if (s.skid > 0.5) r.slid += DT;
        if (trace && i % 60 == 0)
            std::printf("%5.1f s x %5.1f off %5.1f pitch %4.1f | down %4.1f right %4.1f | nose %4.0f edge %5.2f lean %5.2f balance %5.2f | press %.2f twist %5.2f travel %d\n", r.t, s.pos.x,
                        s.pos.y - c.trackCentre(s.pos.x), c.pitchAt(s.pos.x), s.vel.x, s.vel.y, rider.nose(s) * DEG, s.edge, s.lean, s.balancedLean, std::max(rider.in.left, rider.in.right), rider.in.twist, s.travel);
    }
    r.s = s;
    r.done = s.fall == Fall::None && s.pos.x >= c.length;
    return r;
}

static const char* falls[] = {"stuck", "washed out", "over-edged", "caught an edge", "crumpled", "hit something", "went over the nose"};

static bool careful(const Level& level, int starts, bool each) {
    const Course c(level.id);
    int done = 0;
    double time = 0;
    std::vector<Run> runs(size_t(starts), Run{});
    std::vector<std::thread> crew;
    for (int w = 0; w < 4; ++w) crew.emplace_back([&, w] { for (int k = w; k < starts; k += 4) runs[size_t(k)] = ride(c, unsigned(k), false, MELLOW); });
    for (std::thread& t : crew) t.join();
    for (int k = 0; k < starts; ++k) {
        const Run& r = runs[size_t(k)];
        done += r.done;
        if (r.done) time += r.t;
        else if (each) std::printf("  %3d %-14s x %4.0f, %5.1f off the middle, pitch %.0f\n", k, r.lost ? "into the gap" : falls[int(r.s.fall)], r.s.pos.x, r.s.pos.y - c.trackCentre(r.s.pos.x), c.pitchAt(r.s.pos.x));
    }
    const bool ok = done >= 0.7 * starts;
    std::printf("%s  %s: side-slipped by %d of %d, in %.0f s\n", ok ? "ok   " : "FAIL ", level.name, done, starts, time / std::max(1, done));
    return ok;
}

// Rides straight off the middle of each cliff, only keeping its balance: whether a drop can be landed at all.
static bool drops(const Level& level) {
    const Course c(level.id);
    bool all = true;
    for (const Ledge& e : c.ledges()) {
        const double y = (e.y0 + e.y1) / 2;
        std::printf("      %s, the %.1f m cliff at %.0f m:", level.name, e.height, e.x);
        int landed = 0;
        for (double v : {4.0, 6.0, 8.0, 10.0}) {
            BoardSim b;
            const Ground g = c.sample(e.x - 6, y);
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), v);
            double most = 0;
            while (b.s.fall == Fall::None && b.s.pos.x < e.x + 16) {
                Input in;
                in.lean = clamp(b.s.balancedLean * b.s.travel / 0.9, -1, 1);
                b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, DT);
                most = std::max(most, b.s.load / 9.81);
            }
            landed += b.s.fall == Fall::None;
            std::printf("  %.0f m/s %s (%.1f g)", v, b.s.fall == Fall::None ? "landed" : falls[int(b.s.fall)], most);
        }
        std::printf("%s\n", landed >= 3 ? "" : "  FAIL");
        all = all && landed >= 3;
    }
    return all;
}

int main(int argc, char** argv) {
    const Course c(CourseId::FallingLeaf);
    if (argc > 2 && !std::strcmp(argv[1], "trace")) { ride(argc > 3 ? Course(levelOf(CourseId(std::atoi(argv[3]))).id) : c, unsigned(std::atoi(argv[2])), true, argc > 3 ? MELLOW : 8.5); return 0; }
    for (const Level& l : levels) if (argc > 1 && !std::strcmp(argv[1], l.key)) return careful(l, argc > 2 ? std::atoi(argv[2]) : 24, true) ? 0 : 1;
    const int starts = argc > 1 ? std::atoi(argv[1]) : 24;
    int done = 0;
    double time = 0, slowest = 0;
    for (int k = 0; k < starts; ++k) {
        const Run r = ride(c, unsigned(k), false);
        done += r.done;
        if (r.done) { time += r.t; slowest = std::max(slowest, r.t); }
        if (starts <= 24 || !r.done)
            std::printf("  %3d %s edge uphill: %-14s x %4.0f, %5.1f off the middle, %4.0f s, arrives %.1f m/s, top %.1f, board across %.0f%%, sliding %.0f%%\n", k, k % 2 ? "left " : "right",
                        r.done ? "down" : falls[int(r.s.fall)], r.s.pos.x, r.s.pos.y - c.trackCentre(r.s.pos.x), r.t, length(r.s.vel), r.top, 100 * r.across / r.t, 100 * r.slid / r.t);
    }
    const bool ok = done >= 0.8 * starts;
    std::printf("%s  the sideslipper finishes %d of %d, %.0f s on average, %.0f s at most\n", ok ? "ok   " : "FAIL ", done, starts, time / std::max(1, done), slowest);
    bool all = ok;
    for (CourseId id : {CourseId::GoatPath, CourseId::Knuckles, CourseId::DeepWoods, CourseId::Keyhole}) { all = careful(levelOf(id), 24, false) && all; all = drops(levelOf(id)) && all; }
    return all ? 0 : 1;
}
