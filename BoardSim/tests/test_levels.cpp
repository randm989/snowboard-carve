// Sends scripted riders down every level and reports who gets down, how fast, and where they fall.
//   test_levels             a table row for each level and rider
//   test_levels <key>       one level, with speed and pitch every 25 m and each fall
// Fails only if nobody can finish some level.
#include "Pilot.h"
#include "some_levels.h"
#include "../playtest/Pro.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <thread>
using namespace board;

static const double DT = 1.0 / 120;
static const char* falls[] = {"none", "wash", "over", "catch", "crump", "hit", "nose"};

struct Rider { const char* name; Skill skill; bool handsOff = false; std::function<double(double)> lane = {}; bool counts = true; };
struct Run {
    Fall fall = Fall::None;
    bool done = false;
    double t = 0, x = 0, y = 0, top = 0, fallSpeed = 0, fallPitch = 0;
    double skid = 0, carve = 0, flat = 0, off = 0, ice = 0, air = 0, metal = 0;  // seconds, except off: metre seconds, and metal: metres
    std::vector<double> speed;  // on first reaching each 25 m
};

static Run ride(const Course& c, const Rider& r, unsigned seed) {
    // Starts spread a little, as players' do.
    auto vary = [&, n = seed * 2654435761u + 5u]() mutable { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; };
    vary();
    BoardSim b;
    const Ground at = c.sample(0, c.startY + vary() * std::min(3.0, c.trackHalf(0) * 0.4));
    const double aim = 0.1 * vary(), push = vary();  // one at a time: compilers differ in which argument they work out first
    b.reset(at.point, onPlane({1, aim, 0}, at.normal), 2 + push);
    PilotOptions o;
    o.handsOff = r.handsOff;
    o.lane = r.lane;
    Pilot pilot(c, r.skill, seed, o);
    Run out;
    const State& s = b.s;
    double before = 0;
    const double finish = c.id == CourseId::LostLine ? c.cabin.at.x - 20 : c.length;  // there everybody stops, on flat snow. test_found rides on from it
    for (; out.t < std::max(240.0, c.length / 6) && s.pos.x < finish && s.fall == Fall::None; out.t += DT) {
        while (s.pos.x >= 25.0 * double(out.speed.size())) out.speed.push_back(length(s.vel));
        before = length(s.vel);
        b.step(pilot(s, DT), c.sample(s.pos.x, s.pos.y), c, DT);
        out.top = std::max(out.top, length(s.vel));
        out.off += std::fabs(s.pos.y - (r.lane ? r.lane(s.pos.x) : c.trackCentre(s.pos.x))) * DT;
        if (const int f = c.featureAt(s.pos.x, s.pos.y); f >= 0 && c.features[size_t(f)].kind == Feature::Box) out.metal += length(s.vel) * DT;
        if (s.airborne) out.air += DT;
        else (s.skid > 0.5 ? out.skid : std::fabs(s.edge) > 0.12 ? out.carve : out.flat) += DT;
        if (c.iceAt(s.pos.x, s.pos.y) > 0.3) out.ice += DT;
    }
    out.fall = s.fall;
    out.done = s.fall == Fall::None && s.pos.x >= finish;
    out.x = s.pos.x;
    out.y = s.pos.y;
    out.fallSpeed = before;
    out.fallPitch = c.pitchAt(s.pos.x);
    return out;
}

static double median(std::vector<double> v) {
    if (v.empty()) return 0;
    std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
    return v[v.size() / 2];
}

static void row(const Rider& r, const std::vector<Run>& runs) {
    std::vector<double> times, falling;
    std::map<int, int> where;
    Run sum;
    double metres = 0, top = 0;
    int kinds[7] = {}, stuck = 0;
    for (const Run& a : runs) {
        if (a.done) times.push_back(a.t);
        else if (a.fall == Fall::None) ++stuck;
        else { ++kinds[int(a.fall)]; ++where[int(std::floor(a.x / 25))]; falling.push_back(a.fallSpeed); }
        sum.t += a.t; sum.skid += a.skid; sum.carve += a.carve; sum.flat += a.flat; sum.off += a.off; sum.ice += a.ice; sum.air += a.air;
        metres += a.x;
        top = std::max(top, a.top);
    }
    const double n = 100 / std::max(1e-9, sum.t);
    std::printf("  %-13s %4.0f%% %5.0f %5.1f %5.1f  %3.0f %3.0f %3.0f  %5.1f  %3.0f %3.0f  ", r.name, 100.0 * double(times.size()) / double(runs.size()), median(times),
                metres / sum.t, top, sum.skid * n, sum.carve * n, sum.flat * n, sum.off / sum.t, sum.ice * n, sum.air * n);
    std::string text;
    for (int i = 1; i < 7; ++i) if (kinds[i]) text += std::string(falls[i]) + " " + std::to_string(kinds[i]) + " ";
    if (stuck) text += "stuck " + std::to_string(stuck);
    std::printf("%-22s", text.c_str());
    std::vector<std::pair<int, int>> spots;
    for (auto& [bin, count] : where) spots.push_back({-count, bin});
    std::sort(spots.begin(), spots.end());
    for (size_t i = 0; i < spots.size() && i < 3; ++i) std::printf(" %d-%d:%d", spots[i].second * 25, spots[i].second * 25 + 25, -spots[i].first);
    if (!falling.empty()) std::printf("  at %.0f m/s", median(falling));
    std::printf("\n");
}

static void detail(const Course& c, const std::vector<Rider>& riders, const std::vector<std::vector<Run>>& runs) {
    std::printf("\n    x  pitch  centre  half  ice ");
    for (const Rider& r : riders) std::printf(" %12.12s", r.name);
    std::printf("   (median m/s, riders still up)\n");
    for (size_t i = 0; 25.0 * double(i) < c.length; ++i) {
        const double x = 25.0 * double(i), y = c.trackCentre(x);
        std::printf("%5.0f %6.1f %7.1f %5.1f %4.1f ", x, c.pitchAt(x), y, c.trackHalf(x), c.iceAt(x, y));
        for (const auto& all : runs) {
            std::vector<double> v;
            for (const Run& a : all) if (a.speed.size() > i) v.push_back(a.speed[i]);
            if (v.empty()) std::printf("            -"); else std::printf("    %5.1f (%2d)", median(v), int(v.size()));
        }
        std::printf("\n");
    }
    std::printf("\nFalls: rider, seed, kind, x, metres off the middle, m/s, pitch\n");
    for (size_t r = 0; r < riders.size(); ++r) for (size_t i = 0; i < runs[r].size(); ++i) {
        const Run& a = runs[r][i];
        if (!a.done) std::printf("  %-13s %2d %-6s %6.1f %6.1f %5.1f %5.1f\n", riders[r].name, int(i), a.fall == Fall::None ? "stuck" : falls[int(a.fall)], a.x, a.y - c.trackCentre(a.x), a.fallSpeed, a.fallPitch);
    }
}

// A rail, held dead straight `off` its middle: how much of it is ridden, and whether the rider is still up after it.
struct OnRail { double share = 0; Fall fall = Fall::None; };
static OnRail rail(const Course& c, const Feature& f, double off, bool edge, bool sideways) {
    BoardSim b;
    const Ground at = c.sample(f.x0 - 9, (f.y0 + f.y1) / 2 + off);
    b.reset(at.point, onPlane({1, 0, 0}, at.normal), 7 * ridePace);
    OnRail out;
    for (double t = 0; t < 6 && b.s.fall == Fall::None && b.s.pos.x < f.x1 + 4; t += DT) {
        Input in;
        in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
        if (edge && b.s.pos.x > f.x0 + 1) { in.right = 0.6; in.lean = 0.4; }
        if (sideways && b.s.pos.x > f.x0 - 1.2 && b.s.pos.x < f.x1 - 1) in.twist = 1;
        b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, DT);
        const int on = c.featureAt(b.s.pos.x, b.s.pos.y);
        if (on >= 0 && c.features[size_t(on)].kind == Feature::Rail && !b.s.airborne) out.share += length(b.s.vel) * DT / (f.x1 - f.x0);
    }
    out.fall = b.s.fall;
    return out;
}
// Drifting off a rail or a box with the board turned across it. The metal has to carry it for as long as any of the board lies
// over it, and no part of the board may be under the top of it. How far off the middle bar's edge they get, and how deep it goes.
struct Across { double out = 0, under = 0; };
static Across across(const Course& c, const Feature& f, double turn) {
    Across most;
    for (double way : {-1.0, 1.0}) {
        const double middle = (f.y0 + f.y1) / 2;
        const Ground at = c.sample(f.x0 + 0.5, middle + way * (f.metalHalf() - 0.1));
        BoardSim b;
        b.tune.railTips = 0;  // how long it lies there, not how well they keep it there: see test_rails
        b.reset(at.point, onPlane({1, 0.1 * way, 0}, at.normal), 6 * ridePace);
        for (double t = 0; t < 3 && b.s.fall == Fall::None && b.s.pos.x < f.x1 - 1; t += DT) {
            Input in;
            in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
            in.twist = turn * way;
            b.step(in, c.beneath(b.s), c, DT);
            const double top = c.hill(b.s.pos.x, b.s.pos.y) + f.height;
            if (b.s.pos.z < top - 0.2) break;  // off it, down beside it
            if (!b.s.airborne && b.s.pos.z > top - 0.12) most.out = std::max(most.out, std::fabs(b.s.pos.y - middle) - f.metalHalf());
            for (double r = -Feature::baseReach; r < Feature::baseReach + 0.01; r += 0.1) {
                const Vec3 p = b.s.pos + b.s.heading * r;
                if (p.x > f.x0 && p.x < f.x1 && std::fabs(p.y - middle) < f.metalHalf()) most.under = std::max(most.under, c.hill(p.x, p.y) + f.height - p.z);
            }
        }
    }
    return most;
}
// Slipping off the side with the stick held, so that an end of the board comes back against the metal: how many crash into it.
static int slipsInto(const Course& c, const Feature& f, int& tries) {
    int crashes = 0;
    for (double off : {0.0, 0.2, 0.4}) for (double way : {-1.0, 1.0}) for (double turn : {-1.0, -0.5, 0.5, 1.0}) for (double speed : {5.0, 7.0, 9.0}) {
        const double x = f.x0 + 0.6, y = (f.y0 + f.y1) / 2 + way * off;
        BoardSim b;
        b.reset({x, y, c.hill(x, y) + f.height}, onPlane({1, 0, 0}, c.sample(x, y).normal), speed * ridePace);
        b.s.airborne = true;
        for (double t = 0; t < 2 && b.s.fall == Fall::None && b.s.pos.x < f.x1; t += DT) {
            Input in;
            in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
            in.twist = turn;
            b.step(in, c.beneath(b.s), c, DT);
        }
        crashes += b.s.fall == Fall::Collided;
        ++tries;
    }
    return crashes;
}
// Straight at the middle of something from beside it.
static Fall into(const Course& c, const Feature& f, double speed) {
    const double x = (f.x0 + f.x1) / 2, y = f.y0 - 2;
    BoardSim b;
    b.reset(c.sample(x, y).point, onPlane({0, 1, 0}, c.sample(x, y).normal), speed * ridePace);
    for (double t = 0; t < 1.5 && b.s.fall == Fall::None && b.s.pos.y < f.y1; t += DT) {
        Input in;
        in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
        b.step(in, c.beneath(b.s), c, DT);
    }
    return b.s.fall;
}
static int rails() {
    int bad = 0;
    for (CourseId id : {CourseId::Park, CourseId::BigPark}) {
        const Course c(id);
        int count = 0;
        for (const Feature& f : c.features) {
            if (f.kind != Feature::Rail) continue;
            ++count;
            const OnRail flat = rail(c, f, 0, false, false), side = rail(c, f, 0, false, true), edged = rail(c, f, 0, true, false), wide = rail(c, f, (f.y1 - f.y0) / 2 - 0.02, false, false);
            const bool ok = flat.share > 0.8 && flat.fall == Fall::None && side.share > 0.5 && side.fall == Fall::None && edged.fall != Fall::None && wide.share < 0.5;
            std::printf("%s  the rail at %.0f m: straight %.0f%%, sideways %.0f%%, on an edge a fall (%s), off centre %.0f%%\n", ok ? "pass" : "FAIL", f.x0, 100 * flat.share, 100 * side.share, falls[int(edged.fall)], 100 * wide.share);
            bad += !ok;
        }
        for (const Feature& f : c.features) if (f.kind == Feature::Box || f.kind == Feature::Rail) {
            const Across held = across(c, f, 1);
            const bool ok = held.out > 0.3 && held.under < 0.08;
            std::printf("%s  turned across the %s at %.0f m: carried until %.2f m past its edge, the board at most %.0f cm into it\n", ok ? "pass" : "FAIL", f.kind == Feature::Box ? "box" : "rail", f.x0, held.out, 100 * held.under);
            bad += !ok;
        }
        for (const Feature& f : c.features) if (f.kind == Feature::Rail && f.bar > 0.5) {
            int tries = 0;
            const int crashes = slipsInto(c, f, tries);
            const Fall straight = into(c, f, 7);
            const bool ok = crashes == 0 && straight == Fall::Collided;
            std::printf("%s  slipping off the rail at %.0f m, %d of %d crash into its side; straight into it is a fall (%s)\n", ok ? "pass" : "FAIL", f.x0, crashes, tries, falls[int(straight)]);
            bad += !ok;
        }
        for (const Feature& f : c.features) if (f.kind == Feature::Trunk) {
            const Fall straight = into(c, f, 7);
            if (straight != Fall::Collided) { ++bad; std::printf("FAIL  straight into the tree at %.0f, %.0f m: %s\n", f.x0, f.y0, falls[int(straight)]); }
            break;
        }
        if (count < 2) { ++bad; std::printf("FAIL  %d rails\n", count); }
    }
    return bad;
}

// The ways beside a long run: an expert who takes one gets back to the line, and the level knows which way it was. One
// without a sign may lie inside another, and is then come to from there.
static int ways(const char* only) {
    int bad = 0;
    for (const Level& level : someLevels()) {
        if (level.id == CourseId::Mountain || (only && std::strcmp(only, level.key))) continue;
        if (level.id == CourseId::Impossible) continue;  // these riders only know the hill; see test_impossible_ways.cpp
        const Course c(level.id);
        for (size_t i = 0; i < c.ways().size(); ++i) {
            const Way& w = c.ways()[i];
            const Way *before = nullptr, *after = nullptr;
            for (const Way& o : c.ways()) if (&o != &w) {
                if (o.x0 + 40 < w.x0 && o.x1 > w.x0 && std::fabs(o.line(w.x0) - w.line(w.x0)) < o.half(w.x0) && std::fabs(o.line(w.x0) - c.trackCentre(w.x0)) > c.trackHalf(w.x0)) before = &o;
                if (o.x0 < w.x1 && o.x1 > w.x1 + 40 && std::fabs(o.line(w.x1) - w.line(w.x1)) < o.half(w.x1) + 8 && std::fabs(w.line(w.x1) - c.trackCentre(w.x1)) > c.trackHalf(w.x1) + 4) after = &o;
            }
            const auto on = [&](double x) { return x > w.x0 && x < w.x1 ? &w : x <= w.x0 ? before : after; };
            const auto lane = [&](double x) { const Way* o = on(x); return o ? o->line(x) : c.trackCentre(x); };
            // Hard runs without an easy way: whoever just keeps to the middle hardly ever gets through, and the best rider does, choosing lines freely or only when to brake.
            const bool hard = level.id == CourseId::Spines || level.id == CourseId::Knuckles;
            bool best = false;
            for (int only = 0; hard && !best && only < 2; ++only) {
                pro::Options o; o.line = lane; o.half = [&](double x) { const Way* q = on(x); return q ? q->half(x) : c.trackHalf(x); };
                o.from = w.x0; o.speed = 8; o.to = std::min(w.x1 + 30, c.length); o.keep = 24;
                if (only) o.may = [](double, double off) { return std::fabs(off) < 0.2; };
                best = pro::ride(c, o).down;
            }
            constexpr int rides = 48, notes = 12;  // of 12 it was luck how many get back: one way got 7 and then 10
            const bool tight = level.rating == Rating::Black || level.id == CourseId::TreeRun;
            const double goal = std::min(w.x1 + 30, c.length);  // one may lead all the way down
            std::atomic<int> back{0}, known{0};
            std::vector<std::thread> crew;
            for (int n = 0; n < 4; ++n) crew.emplace_back([&, n] {
                for (int seed = n; seed < rides; seed += 4) {
                    PilotOptions o;
                    o.lane = o.middle = lane;
                    o.wide = [&](double x) { const Way* q = on(x); return q ? q->half(x) : c.trackHalf(x); };
                    const double from = std::max(0.0, w.x0 - (tight ? 8 : 40));  // on a black this rider would not get as far as the way
                    const Ground at = c.sample(from, lane(from));
                    BoardSim b;
                    b.reset(at.point, onPlane({1, (lane(from + 3) - lane(from)) / 3, 0}, at.normal), tight ? 5 : 8);
                    Pilot pilot(c, skills::expert, unsigned(seed + 1), o);
                    bool seen = false;
                    for (double t = 0; t < 320 && b.s.fall == Fall::None && b.s.pos.x < goal; t += DT) {
                        b.step(pilot(b.s, DT), c.sample(b.s.pos.x, b.s.pos.y), c, DT);
                        seen |= c.wayAt(b.s.pos.x, b.s.pos.y) == int(i);
                    }
                    if (b.s.fall != Fall::None && level.rating == Rating::Black) std::printf("      %s: %s at %.0f, %.1f from its middle, %.0f m/s\n", w.name, falls[int(b.s.fall)], b.s.pos.x, b.s.pos.y - lane(b.s.pos.x), length(b.s.vel));
                    back += b.s.fall == Fall::None && b.s.pos.x >= goal;
                    known += seen && seed < notes;
                }
            });
            for (std::thread& t : crew) t.join();
            // The Mine Road's cuts drop straight down from a road that goes across the hill, and end on one that does. This rider comes at 12 m/s
            // and turns late: with the real top speed 28 of 40 got back and 34 were on it. The hint there says to slow down.
            const bool sharp = level.id == CourseId::MineRoad;
            // Ricochet's two: 70 to 82 of 100 get back when 400 ride, and the least change to the hill moves that by 5.
            const bool ok = back >= (level.rating == Rating::Black || sharp ? 0.5 : level.id == CourseId::Ricochet ? 0.6 : 0.7) * rides && known >= (sharp ? 0.65 : 1) * notes;
            if (hard) {
                const bool fair = best && back <= 0.25 * rides && known >= notes;
                std::printf("%s  %s: the best rider %s, an expert who only keeps to its middle %d of %d times, and it is noticed %d of %d\n", fair ? "pass" : "FAIL", w.name, best ? "gets back from it" : "falls", int(back), rides, int(known), notes);
                bad += !fair;
                continue;
            }
            std::printf("%s  %s: an expert gets back from it %d of %d times, and it is noticed %d of %d\n", ok ? "pass" : "FAIL", w.name, int(back), rides, int(known), notes);
            bad += !ok;
        }
    }
    return bad;
}

// Real runs are rarely straight shots. No straight line that stays on the run may take a rider down most of it. The first
// hills, the parks and the few whose point is something else are left as they are.
static int straights(const char* only) {
    int bad = 0;
    for (const Level& level : someLevels()) {
        if (level.id == CourseId::Mountain || (only && std::strcmp(only, level.key))) continue;
        if (level.id == CourseId::BunnyHill || level.id == CourseId::FallingLeaf || level.id == CourseId::Park || level.id == CourseId::BigPark || level.id == CourseId::Impossible || level.id == CourseId::Folding || level.id == CourseId::Restless) continue;
        const Course c(level.id);
        double best = 0, at = 0;
        for (double x0 = 0; x0 < c.length; x0 += 10) for (double side : {-0.9, -0.45, 0.0, 0.45, 0.9}) {
            const double y = c.trackCentre(x0) + side * c.trackHalf(x0);
            double least = -9, most = 9, x = x0 + 2;  // the slopes of the lines from here that are still on the run
            for (; x < c.length; x += 2) {
                least = std::max(least, (c.trackCentre(x) - c.trackHalf(x) - y) / (x - x0));
                most = std::min(most, (c.trackCentre(x) + c.trackHalf(x) - y) / (x - x0));
                if (least > most) break;
            }
            if (x - x0 > best) { best = x - x0; at = x0; }
        }
        const bool ok = best < 0.85 * c.length;
        std::printf("%s  %s: the longest straight line on it is %.0f of %.0f m, from %.0f m\n", ok ? "pass" : "FAIL", level.name, best, c.length, at);
        bad += !ok;
    }
    return bad;
}

// Below an open edge: whoever ends up there, at speed or standing about, gets back to the run by letting the hill take them.
static int brinks() {
    int bad = 0;
    for (const Level& level : someLevels()) {
        if (level.id == CourseId::Mountain) continue;
        const Course c(level.id);
        for (const Brink& b : c.brinks()) if (!b.lost) for (double part : {0.1, 0.5, 0.9}) {  // from under some of them nobody has to: see test_lost
            const double x = b.full + (b.last - b.full) * part;
            const auto shelf = [&](double at) { return !b.cliff() ? c.ways()[0].line(at) : at < b.x1 - 40 ? b.side * std::min(c.halfWidth - 9, std::fabs(c.trackCentre(at) + b.side * (c.trackHalf(at) + b.off + 16))) : c.trackCentre(at); };  // under a slope runs the way that goes with it
            int back = 0;
            for (int seed = 1; seed <= 6; ++seed) {
                PilotOptions o;
                o.lane = o.middle = shelf;
                o.wide = [&](double at) { return at < b.x1 - 40 ? 7.0 : c.trackHalf(at); };
                const Ground at = c.sample(x, shelf(x));
                BoardSim s;
                s.reset(at.point, onPlane({1, 0, 0}, at.normal), 1);
                Pilot pilot(c, skills::intermediate, unsigned(seed), o);
                for (double t = 0; t < 180 && s.s.fall == Fall::None && s.s.pos.x < b.x1 + 40; t += DT) s.step(pilot(s.s, DT), c.sample(s.s.pos.x, s.s.pos.y), c, DT);
                back += s.s.pos.x >= b.x1 + 40 && std::fabs(s.s.pos.y - c.trackCentre(s.s.pos.x)) < c.trackHalf(s.s.pos.x) + 2;
            }
            const bool ok = back >= 4;
            std::printf("%s  %s: from under the edge at %.0f m, %d of 6 are back on the run at %.0f m\n", ok ? "pass" : "FAIL", level.name, x, back, b.x1 + 40);
            bad += !ok;
        }
        // Slow, further out, and steering for the run from the first moment instead of along below it.
        for (const Brink& b : c.brinks()) if (!b.lost && b.cliff()) {
            int rides = 0, held = 0;
            for (double x = b.full; x < b.x1 - 20; x += 25) for (double out : {3.0, 12.0, 22.0}) {
                const Ground at = c.sample(x, c.trackCentre(x) + b.side * (c.trackHalf(x) + b.off + b.face + out));
                BoardSim s;
                s.reset(at.point, onPlane({1, 0, 0}, at.normal), 5);
                Pilot pilot(c, skills::intermediate, 2);
                double still = 0;
                for (double t = 0; t < 120 && still < 10 && s.s.fall == Fall::None && s.s.pos.x < b.x1 + 40; t += DT) { s.step(pilot(s.s, DT), c.sample(s.s.pos.x, s.s.pos.y), c, DT); still = length(s.s.vel) < 0.5 ? still + DT : 0; }
                ++rides;
                held += still >= 10 || s.s.fall != Fall::None;
            }
            const bool ok = held <= rides / 20;
            std::printf("%s  %s: %d of %d who steer for the run from below the edge at %.0f m are held up there\n", ok ? "pass" : "FAIL", level.name, held, rides, b.full);
            bad += !ok;
        }
    }
    return bad;
}

int main(int argc, char** argv) {
    const int seeds = argc > 2 ? std::atoi(argv[2]) : 20;  // more rides, steadier numbers
    struct Job { const Level* level; Course course; std::vector<Rider> riders; std::vector<std::vector<Run>> runs; };
    std::vector<Job> jobs;
    for (const Level& l : someLevels()) {
        if (l.id == CourseId::Mountain || l.id == CourseId::Impossible || l.id == CourseId::Blasting || (argc > 1 && std::strcmp(argv[1], l.key))) continue;  // the mountain has no one line, and its own test
        Job j{&l, Course(l.id), {{"beginner", skills::beginner}, {"intermediate", skills::intermediate}, {"expert", skills::expert}}, {}};
        if (l.id == CourseId::Park) {
            j.riders.push_back({"on the boxes", skills::expert, false, {}, false});
            j.riders.push_back({"on the jumps", skills::expert, false, [](double) { return 6.0; }, false});
            j.riders.push_back({"round it all", skills::intermediate, false, [](double) { return 15.0; }, false});
        }
        if (l.id == CourseId::BigPark) j.riders.push_back({"on the boxes", skills::expert, false, [](double x) {  // over to the left, along the boxes, and back above the pipe
            static const Course park(CourseId::BigPark);
            const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
            return 8 - 18 * ease((x - 8) / 60) + (park.trackCentre(x) + 10) * ease((x - 475) / 118); }, false});
        j.riders.push_back({"no brakes", skills::noBrakes, false, {}, false});
        j.riders.push_back({"no edges", skills::noEdges, false, {}, false});
        j.riders.push_back({"hands off", skills::expert, true, {}, false});
        j.runs.assign(j.riders.size(), std::vector<Run>(seeds));
        for (size_t i = 0; i < j.course.charges().size(); ++i) if (j.course.charges()[i].lid > 0) j.course.blow(i);  // the way into a cavern is open from the start
        jobs.push_back(std::move(j));
    }
    if (jobs.empty()) { std::printf("no level called %s\n", argv[1]); return 2; }
    struct Task { Job* job; size_t rider; int seed; };
    std::vector<Task> tasks;
    for (Job& j : jobs) for (size_t r = 0; r < j.riders.size(); ++r) for (int i = 0; i < seeds; ++i) tasks.push_back({&j, r, i});
    std::atomic<size_t> next{0};
    std::vector<std::thread> crew;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); ++i)
        crew.emplace_back([&] { for (size_t n; (n = next++) < tasks.size();) { const Task& t = tasks[n]; t.job->runs[t.rider][size_t(t.seed)] = ride(t.job->course, t.job->riders[t.rider], unsigned(t.seed)); } });
    for (std::thread& t : crew) t.join();

    std::printf("  %-13s  done  time  mean   top  skid carve flat  off  ice air  falls                  where, m:count, median speed\n", "rider");
    int failed = 0;
    for (const Job& j : jobs) {
        std::printf("%s (%s, %.0f m): %s\n", j.level->name, j.level->key, j.course.length, j.level->teaches);
        bool any = false;
        int expert = 0, idle = 0, leaned = 0, round = 0;
        for (size_t r = 0; r < j.riders.size(); ++r) {
            row(j.riders[r], j.runs[r]);
            for (const Run& a : j.runs[r]) {
                any |= a.done && j.riders[r].counts;
                expert += a.done && !std::strcmp(j.riders[r].name, "expert");
                idle += a.done && !std::strcmp(j.riders[r].name, "hands off");
                leaned += a.done && !std::strcmp(j.riders[r].name, "no edges");
                round += a.done && !std::strcmp(j.riders[r].name, "round it all");
            }
        }
        // This rider brakes by swinging wide, which a narrow run, moguls and chutes have no room for. test_sideslip rides those.
        const bool rough = j.level->id == CourseId::GoatPath || j.level->id == CourseId::Knuckles || j.level->id == CourseId::DeepWoods || j.level->id == CourseId::Spines || j.level->id == CourseId::Keyhole || j.level->id == CourseId::KennysRun;
        if (idle > 0 && rough) { ++failed; std::printf("FAIL  hands off finishes %s\n", j.level->name); }
        if (rough) continue;
        if (!any && j.level->id != CourseId::NightTrail) { ++failed; std::printf("FAIL  nobody finishes %s\n", j.level->name); }
        // The campaign's runs get harder on purpose. On First Chair 77 to 86 of 100 were down clean, 60 rides at a time.
        // The Valley Road and The Runout are the two hardest yet, and here one fall ends the ride. In their missions the player
        // gets up and rides on; test_valley and test_slide ride those. So here they only must not become impossible (7 and 6 of 20).
        // One More goes with them: 7 of 20 here, while in its mission 56 of 100 are down clean and all of them get there.
        const bool late = j.level->id == CourseId::OnceMore || j.level->id == CourseId::ValleyRoad || j.level->id == CourseId::Runout;
        // The Track is the hardest of all, and here nobody keeps to its track or gets up. In its mission 50 to 70 of 100 reach the end.
        // Boarder Cross and Ricochet are blues that are meant to ask for a better rider than this one; playtest/Pro.h rides them clean.
        // On Ricochet 58 to 61 of 100 get down when 240 to 400 ride, as code and as a file alike, and 20 riders can be 8 or 15 of them.
        // Park Avenue turns between all its jumps, and this rider turns too late for that. playtest/Pro.h rides it clean, over the gaps and round them.
        // These riders never choose a jump or look at metal, so in a park they run into the sides of both.
        // The two that open after the story are tried by a pro instead, in test_swell.
        if (expert < (j.level->id == CourseId::NightTrail || isZany(j.level->id) ? 0 : late ? 0.15 : j.level->id == CourseId::OldTracks || j.level->id == CourseId::BoarderCross ? 0.65 : j.level->id == CourseId::Ricochet ? 0.4 : j.level->id == CourseId::Park ? 0.45 : j.level->id == CourseId::ParkAvenue ? 0 : 0.8) * seeds) { ++failed; std::printf("FAIL  the expert finishes only %d of %d\n", expert, seeds); }
        if (idle > std::max(1, seeds / 20) && j.level->id != CourseId::BunnyHill) { ++failed; std::printf("FAIL  a rider who does nothing finishes %d of %d\n", idle, seeds); }
        const bool needsEdge = j.level->id == CourseId::Park || j.level->id == CourseId::BoarderCross;
        if (needsEdge && leaned > 0.65 * seeds) { ++failed; std::printf("FAIL  a rider who never uses an edge finishes %d of %d\n", leaned, seeds); }
        // Park, 200 rides at a time: the expert finishes 66% on the boxes, as this rider brakes by swinging wide before the last one and
        // meets the rocks. It was 76% before version 126. Going round it all works for 34%. The run itself is sized right: whoever rides
        // straight at the boxes, or takes the jumps, gets down 99 times of 100. So those two are what must hold, and the limit for the
        // one who swings wide is set by what was measured.
        if (round > 0.5 * seeds) { ++failed; std::printf("FAIL  going round the boxes and jumps finishes %d of %d\n", round, seeds); }
        if (j.level->id == CourseId::Park) {
            for (const char* name : {"on the jumps", "no brakes"}) {
                int down = 0;
                for (size_t r = 0; r < j.riders.size(); ++r) if (!std::strcmp(j.riders[r].name, name)) for (const Run& a : j.runs[r]) down += a.done;
                if (down < 0.9 * seeds) { ++failed; std::printf("FAIL  %s finishes only %d of %d\n", name, down, seeds); }
            }
            double boxes = 0, ridden = 0;
            for (const Feature& f : j.course.features) if (f.kind == Feature::Box) boxes += f.x1 - f.x0;
            for (const Run& a : j.runs[1]) ridden += a.metal / seeds;
            std::printf("  an intermediate rides %.0f of %.0f m of box\n", ridden, boxes);
            if (ridden < 0.6 * boxes) { ++failed; std::printf("FAIL  the boxes are easier to miss than to ride\n"); }
        }
        if (j.level->id == CourseId::BigPark) {
            double air = 0, boxes = 0, ridden = 0;
            for (const Feature& f : j.course.features) if (f.kind == Feature::Box) boxes += f.x1 - f.x0;
            for (const Run& a : j.runs[1]) air += a.air / seeds;
            for (const Run& a : j.runs[3]) ridden += a.metal / seeds;
            std::printf("  an intermediate is %.1f s in the air, or lands on and rides %.0f of %.0f m of box\n", air, ridden, boxes);
            if (air < 1.2) { ++failed; std::printf("FAIL  the jumps are easier to miss than to ride\n"); }
        }
        if (argc > 1) detail(j.course, j.riders, j.runs);
    }
    failed += rails();
    failed += ways(argc > 1 ? argv[1] : nullptr);
    failed += straights(argc > 1 ? argv[1] : nullptr);
    if (argc == 1 || !std::strcmp(argv[1], "sidewinder")) failed += brinks();
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
