// Rides The Spines the way it is meant to be ridden: over one crest and back again, side to side, all the way down.
//   test_spines            for a few sizes of turn
//   test_spines where      and where each of them fell
//   test_spines trace      what one of those rides does, five times a second
#include "Lost.h"
#include "Pilot.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <thread>
using namespace board;

static const double DT = 1.0 / 120;
static const char* falls[] = {"stuck", "washed out", "over-edged", "caught an edge", "crumpled", "hit something", "went over the nose"};

// The way down from crest to crest: along one ridge until it sinks into the slope, and then over to the nearest of those that
// still stand. `up` is how tall the one ridden is, and 0 between two.
struct Crest {
    std::vector<double> at, up;
    Crest(const Course& c, double from) {
        double y = from;  // from the route
        const Rib* on = nullptr;
        for (double x = 0; x <= c.length + 60; ++x) {
            if (on && on->tall(x + 10) < 0.6) on = nullptr;
            if (!on) {
                double least = 24;
                for (const Rib& r : c.ribs()) if (r.x1 - r.x0 > 60 && r.tall(x + 25) > 0.8) if (const double far = std::fabs(r.crest(x + 25) - y); far < least && std::fabs(r.crest(x + 25)) < 24) { least = far; on = &r; }
            }
            if (on) y += std::max(-0.3, std::min(0.3, on->crest(x) - y));
            at.push_back(c.route(x) + y);
            at.back() = c.trackCentre(x) + c.pastCracks(x, at.back() - c.trackCentre(x), -18, 22);  // a crack in the way is seen, and the turns shift over to the end of it
            up.push_back(on && std::fabs(on->crest(x) - y) < 1 ? on->tall(x) : 0);
        }
    }
    double operator()(double x) const { return at[index(x)]; }
    double tall(double x) const { return up[index(x)]; }
    size_t index(double x) const { return size_t(std::max(0.0, std::min(double(at.size() - 1), x))); }
};

struct Run { State s; double t = 0, top = 0, air = 0, least = 99, most = 0; int crossed = 0; bool done = false, lost = false; };

// Links turns as a person does on a steep face: over the crest with a flat board, then across on the edge that is uphill,
// further across when it is too fast, until it is time to go back.
struct Turner {
    const Course& c;
    const Crest& crest;
    double pace, wide, noise;   // m/s, m to each side of the crest, and how unsteady the hands are
    size_t delay;               // steps between something happening and the rider answering it
    unsigned n;
    std::deque<State> seen = {};
    Input in = {};
    double wobble[3] = {}, side = 1;  // the edge of this turn: 1 is the right one, which takes the rider to the right and then back up

    double random() { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static void thumb(double& at, double want, double perSecond) { at += clamp(want - at, -perSecond * DT, perSecond * DT); }

    Input operator()(const State& now) {
        seen.push_back(now);
        if (seen.size() > delay) seen.pop_front();
        const State& s = seen.front();
        for (double& w : wobble) w += (-w / 0.4 + noise * random() * 18) * DT;
        const double x = s.pos.x, off = s.pos.y - crest(x), along = crest(x + 4) - crest(x), v = length(s.vel);
        const double drift = s.vel.y - s.vel.x * along / 4;
        if (side * (off + 0.55 * drift) > wide || side * off > wide + 1) side = -side;  // it takes a moment to come round
        // The board points a little further round than it goes, which brakes, and more so the faster it is.
        const double goes = std::atan2(s.vel.y, s.vel.x), round = std::atan2(s.heading.y * s.travel, s.heading.x * s.travel), fast = v - pace;
        const double ahead = side * std::remainder(round - goes, 6.2831853), slip = clamp(0.05 + 0.12 * fast, 0.03, 0.9);
        const double turn = clamp(side * 2.5 * (slip - ahead) - 0.12 * s.yawRate, -1, 1);
        // The edge only bites once the board has come round, or it would be the lower one.
        const double over = clamp((ahead + 0.06) / 0.10, 0, 1);
        const double still = clamp((-ahead - 0.15) / 0.2, 0, 1);  // and until it points down the hill, the old one has to hold
        const double press = still > 0 ? clamp(still * (0.30 + 0.02 * fast), 0, 0.9) : over * clamp(0.48 + 0.06 * fast, 0.25, 1.0) + 0.1 * wobble[1] * over;
        const double edge = (still > 0 ? -side : side) * s.travel;
        thumb(in.right, edge > 0 ? std::max(0.0, press) : 0, 5);
        thumb(in.left, edge < 0 ? std::max(0.0, press) : 0, 5);
        thumb(in.twist, turn, 6);
        thumb(in.lean, clamp(s.balancedLean * s.travel / 0.9 + 0.1 * wobble[2], -1, 1), 5);
        thumb(in.fore, foreFor(s, c.surfaceAt(x + s.vel.x * 0.3, s.pos.y + s.vel.y * 0.3)), 5);
        return in;
    }
};

static Run ride(const Course& c, const Crest& crest, double pace, double wide, double noise, unsigned seed, bool trace) {
    unsigned n = seed * 2654435761u + 5u;
    Turner rider{c, crest, pace, wide, noise, size_t(18 + seed % 6), n};
    const Ground g = c.sample(0, crest(0));
    BoardSim b;
    b.reset(g.point, onPlane({1, 0.1 * double(seed % 5) - 0.2, 0}, g.normal), 3);
    Run r;
    const State& s = b.s;
    double side = 0, load = 9.81;
    std::unique_ptr<Pilot> runner;  // over the cracks it goes straight
    Lost lost;
    int i = 0;
    for (; r.t < 200 && s.pos.x < c.length && s.fall == Fall::None; r.t += DT, ++i) {
        const bool leap = std::any_of(c.notches().begin(), c.notches().end(), [&](const Notch& q) { return s.pos.x > q.x - 45 && s.pos.x < q.x + 160; });
        if (leap && !runner) runner = std::make_unique<Pilot>(c, skills::expert, seed + 1);
        if (!leap && runner) { runner.reset(); rider.seen.clear(); }
        b.step(runner ? (*runner)(s, DT) : rider(s), c.sample(s.pos.x, s.pos.y), c, DT);
        lost.step(s, c, DT);
        if (lost.on()) { r.lost = true; break; }
        const double off = s.pos.y - crest(s.pos.x);
        const bool on = crest.tall(s.pos.x) > 0.6;
        if (on) {
            if (off * side < 0 && std::fabs(off) > 0.3) ++r.crossed;
            if (std::fabs(off) > 0.3) side = off;
            load += ((s.airborne ? 0 : s.load) - load) * DT / 0.05;
            r.least = std::min(r.least, load / 9.81);
            r.most = std::max(r.most, load / 9.81);
            r.air += s.airborne ? DT : 0;
        }
        r.top = std::max(r.top, length(s.vel));
        if (trace && i % 24 == 0) std::printf("%5.1f s  x %4.0f  off the crest %5.1f  %4.1f m/s  round %5.2f  load %.2f g%s  edge %5.2f lean %5.2f (%5.2f) sink %.2f twist %5.2f\n", r.t, s.pos.x, off, length(s.vel), std::atan2(s.heading.y * s.travel, s.heading.x * s.travel), s.load / 9.81, s.airborne ? " air" : "    ", s.edge, s.lean, s.balancedLean, s.sink, rider.in.twist);
    }
    r.s = s;
    r.done = s.fall == Fall::None && s.pos.x >= c.length;
    return r;
}

int main(int argc, char** argv) {
    const Course c(CourseId::Spines);
    const Crest crest(c, 6);
    if (argc > 1 && !std::strcmp(argv[1], "trace")) {
        const auto v = [&](int i, double d) { return argc > i ? std::atof(argv[i]) : d; };
        const Run r = ride(c, crest, v(2, 13), v(3, 4), v(4, 0.1), unsigned(v(5, 1)), true);
        std::printf("%s at %.0f m\n", r.done ? "down" : falls[int(r.s.fall)], r.s.pos.x);
        return 0;
    }
    constexpr int rides = 24;
    struct Way { double pace, wide, noise; };
    std::vector<Way> all;
    for (double pace : {9.0, 12.0, 15.0}) for (double wide : {2.5, 4.0, 6.0}) for (double noise : {0.1, 0.4}) all.push_back({pace, wide, noise});
    std::vector<Run> runs(all.size() * rides);
    std::atomic<size_t> next{0};
    std::vector<std::thread> crew;
    for (unsigned n = 0; n < std::max(1u, std::thread::hardware_concurrency()); ++n)
        crew.emplace_back([&] { for (size_t i; (i = next++) < runs.size();) { const Way& w = all[i / rides]; runs[i] = ride(c, crest, w.pace, w.wide, w.noise, unsigned(i % rides), false); } });
    for (std::thread& t : crew) t.join();
    int failed = 0, whole = 0;
    for (size_t w = 0; w < all.size(); ++w) {
        int done = 0, gone = 0, where[4] = {}, kinds[7] = {};
        double t = 0, top = 0, least = 0, most = 0, air = 0, crossed = 0;
        for (int i = 0; i < rides; ++i) {
            const Run& r = runs[w * rides + size_t(i)];
            done += r.done; top += r.top / rides; crossed += double(r.crossed) / rides; least += std::min(1.0, r.least) / rides;  // one that never got onto a ridge weighed what it always does
            most += r.most / rides; air += r.air / rides;
            if (r.done) t += r.t;
            else if (r.lost) ++gone;
            else { if (argc > 1) std::printf("fell %.0f\n", r.s.pos.x); ++kinds[int(r.s.fall)]; ++where[std::min(3, int(r.s.pos.x / 295))]; }
        }
        std::printf("at %2.0f m/s, %3.1f m to each side, hands %.1f: %2d of %d get down in %3.0f s, crests crossed %4.1f, top %4.1f m/s, %.1f to %.1f g, %.1f s of air | falls by quarter %d %d %d %d |", all[w].pace, all[w].wide, all[w].noise, done, rides, t / std::max(1, done), crossed, top, least, most, air, where[0], where[1], where[2], where[3]);
        for (int k = 0; k < 7; ++k) if (kinds[k]) std::printf(" %s %d", falls[k], kinds[k]);
        if (gone) std::printf(" into a crack %d", gone);
        // They go over the crests wherever one stands, and are light on top of them and heavy in between. Few get past all the cracks: this is a double black, and playtest/Pro.h is who gets down it.
        whole += done;
        const bool ok = crossed > 3.5 && least < 0.65 && most > 1.15;
        std::printf("%s\n", ok ? "" : " FAIL");
        failed += !ok;
    }
    const bool open = whole >= 0.05 * double(runs.size());  // or the cracks lie across the way from crest to crest
    std::printf("%s  from crest to crest %d of %d get down\n", open ? "pass" : "FAIL", whole, int(runs.size()));
    return failed || !open ? 1 : 0;
}
