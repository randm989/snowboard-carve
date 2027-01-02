// Kenny's Run: everything on it can be flown and ridden away from, the big one with a backflip too, and nobody has to.
//   test_kenny          all of it
//   test_kenny falls    and where those fall who ride the whole run
//   test_kenny seen     only whether the camera sees the riders all the way down the cliffs
// The riders of test_levels do nothing in the air, and come down here with the board as level as it left, on a hill that isn't. These lean forward until it
// lies along the snow under them, as the game's hints say, and hold a flip back or hurry it along to be round in time.
#include "Boards.h"
#include "Courses.h"
#include "Pilot.h"
#include "RideCamera.h"
#include "Scenery.h"
#include "StickLean.h"
#include "Trials.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <thread>
using namespace board;

static constexpr double DT = 1 / 120.0;
static int failed = 0;
#define CHECK(ok, ...) do { const bool is = ok; failed += !is; std::printf(is ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static double one(double v) { return std::max(-1.0, std::min(1.0, v)); }
enum Off { Glide, Hop, Flip };
static const char* ways[] = {"gliding off it", "with a hop", "with a backflip"};
static const char* falls[] = {"none", "wash", "over", "catch", "crump", "hit", "nose"};

static double before = -1;  // how far before the edge a flip is let go, m, or below 0 for what suits the speed

// What the stick does in the air.
static double inAir(const Course& c, const State& s, bool flips) {
    if (!flips) return one(3 * std::asin(one(dot(s.heading, c.sample(s.pos.x + 0.6 * s.vel.x, s.pos.y + 0.6 * s.vel.y).normal))));
    Vec3 at = s.pos, goes = s.vel;
    double left = 0;
    for (; left < 4 && at.z > c.height(at.x, at.y) + 0.3; left += 1 / 60.0) { at = at + goes * (1 / 60.0); goes.z -= 15.33 / 60; }
    return -one(((2 * 3.14159265 - (std::hypot(s.vel.x, s.vel.y) < 9 ? 0.3 : 0.5) - s.flipped) / std::max(0.05, left) - 5) / 2.5);
}

struct Flight { double air = 0, flew = 0, load = 0, flipped = 0, x = 0, y = 0; bool away = false; Fall fall = Fall::None; double left = -1, landed = -1; };  // the last two: when, s
static Flight fly(const Course& c, const Ledge& e, double y, double speed, Off how, unsigned seed, int deck = -1, double hold = 0.61, bool levels = true, std::vector<State>* film = nullptr, double slant = 0, double after = 0) {  // `slant`: how far to the side they go, per metre down. `after`: s to go on after a fall
    const double from = e.x - 42;
    const Ground at = c.sample(from, y - 42 * slant);
    BoardSim b;
    if (deck >= 0) { Trials().ride(b.tune); Boards::fit(b.tune, deck); }
    b.reset(at.point, onPlane({1, slant, 0}, at.normal), speed);
    StickLean stick;
    stick.reset(b.s.heading);
    PilotOptions o;
    o.speed = 24;
    o.lane = [&](double x) { return y + slant * std::min(x - e.x, 12.0) + (c.trackCentre(x) - y) * std::max(0.0, std::min(1.0, (x - e.x - 50) / 60)); };
    Pilot pilot(c, seed % 2 ? skills::expert : skills::intermediate, seed + 1, o);
    Flight f;
    const State& s = b.s;
    bool up = false, down = false;
    double lip = 0, landed = 0;
    for (double t = 0, lies = 0; t < 30 && (s.fall == Fall::None || (lies += DT) < after) && s.pos.x < e.x + 105; t += DT) {
        Input in = pilot(s, DT);
        const double v = length(s.vel);
        if (!up && !s.airborne && s.pos.x < e.x) in.lean = one(s.balancedLean * s.travel / 0.9), in.left = in.right = in.twist = 0;
        Input hand;
        // At a crawl a flip has to wait for the edge: let go two metres sooner, and the head comes round onto it.
        const double last = how == Flip ? e.lip(s.pos.y) - (before < 0 ? 0.08 * v : before) : e.x - 0.14 * v - 0.4;
        hand.jump = how != Glide && !down && !s.airborne && s.pos.x < last && s.pos.x > last - hold * v;
        if (hand.jump && how == Flip) hand.fore = 1;
        if (levels && up && !down && s.airborne && (how != Flip || s.airTime > 0.2)) hand.fore = inAir(c, s, how == Flip);
        if (!levels && up && !down && s.airborne) hand.fore = 0.7;
        if (hand.jump || (up && !down && s.airborne)) in = stick.aim(hand, s, 0.185, DT);
        if (down && how == Flip && t < landed + 1.5) { in = Input(); in.lean = one(s.balancedLean * s.travel / 0.9); in.fore = -0.4; }  // sits back until the snow under the nose is through with them
        const bool was = s.airborne;
        const double turned = s.flipped;
        b.step(in, c.sample(s.pos.x, s.pos.y), c, DT);
        if (film) film->push_back(s);
        f.load = std::max(f.load, s.load / 9.81);
        if (!up && s.airborne && s.pos.x > e.x - 1.5) up = true, lip = s.pos.x, f.left = t;
        if (up && !down && was) {
            f.air = std::max(f.air, s.airTime);
            if (!s.airborne && s.pos.x > e.x + 2) down = true, landed = f.landed = t, f.flew = s.pos.x - lip, f.flipped = turned * 57.2958;
        }
    }
    f.away = s.fall == Fall::None && s.pos.x >= e.x + 105; f.fall = s.fall; f.x = s.pos.x; f.y = s.pos.y;
    return f;
}

// Whether anything that is drawn stands between the eye and a rider on the way down a cliff: the ground, the rock in its layers, and the roll of snow on its edge.
struct Rock {
    std::vector<std::array<Vec3, 3>> faces;
    Rock(const Scenery& all, const Ledge& e) {
        const Shape& s = all.cable;
        for (size_t i = 0; i + 2 < s.indices.size(); i += 3) {
            std::array<Vec3, 3> t;
            bool near_ = true;
            for (size_t k = 0; k < 3; ++k) { const auto& v = s.vertices[s.indices[i + k]]; t[k] = {v.x, v.y, v.z}; near_ = near_ && std::fabs(v.x - e.x) < 16 && v.y > e.y0 - 3 && v.y < e.y1 + 3; }
            if (near_) faces.push_back(t);
        }
    }
    bool between(const Course& c, const Vec3& a, const Vec3& b) const {
        const Vec3 d = b - a;
        const double n = std::ceil(length(d) / 0.08);
        for (int i = 1; i < n; ++i) { const Vec3 p = a + d * (i / n); if (c.hill(p.x, p.y) > p.z + 0.02) return true; }
        for (const auto& t : faces) {
            const Vec3 one = t[1] - t[0], two = t[2] - t[0], h = cross(d, two), w = a - t[0], x = cross(w, one);
            const double q = dot(one, h);
            if (std::fabs(q) < 1e-12) continue;
            const double u = dot(w, h) / q, v = dot(d, x) / q, k = dot(two, x) / q;
            if (u >= 0 && v >= 0 && u + v <= 1 && k > 0 && k < 1) return true;
        }
        return false;
    }
};
static void seen(const Course& c) {
    const Scenery all(c);
    for (const Ledge& e : c.ledges()) {
        if (!e.crag) continue;
        const Rock rock(all, e);
        struct Case { double off, speed; Off how; };
        std::vector<Case> cases;
        for (Off how : {Glide, Hop, Flip}) for (double off : {-0.2, 0.0, 0.2}) for (double speed : {3.0, 4.5, 6.3, 9.0, 13.0}) if (how != Flip || speed > 4) cases.push_back({off, speed, how});
        struct Seen { double longest = 0, turned = 0, moved = 0; int flights = 0; };
        std::vector<Seen> each(cases.size() * RideCamera::Steady);
        std::atomic<size_t> next{0};
        std::vector<std::thread> crew;
        for (int w = 0; w < 4; ++w) crew.emplace_back([&] {
            for (size_t n; (n = next++) < cases.size();) {
                const Case& way = cases[n];
                std::vector<State> film;
                const Flight f = fly(c, e, e.middle() + 2 * way.off * e.half(), way.speed, way.how, 1, -1, 0.61, true, &film);
                if (f.left < 0 || f.landed < 0) continue;  // the lower ones have firs on top
                for (int style = 0; style < RideCamera::Steady; ++style) {
                    Seen& out = each[n * RideCamera::Steady + size_t(style)];
                    RideCamera cam;
                    cam.style = style;
                    cam.restart(film[0], film[0].heading, c);
                    double run = 0;
                    Vec3 look, from;
                    out.flights = 1;
                    for (size_t i = 2; i < film.size(); i += 2) {
                        const State& s = film[i];
                        const double t = double(i) * DT;
                        cam.update(s, s.pos, {}, c, 2 * DT);
                        const Vec3 way_ = (cam.target - cam.eye) * (1 / length(cam.target - cam.eye)), rider = s.pos - s.swung, off = cam.eye - rider;
                        if (t > f.left - 1 && t < f.landed + 1.5) {
                            out.turned = std::max(out.turned, std::acos(one(dot(way_, look))) * 60 * 57.2958);
                            out.moved = std::max(out.moved, length(off - from) * 60);
                        }
                        look = way_;
                        from = off;
                        if (t < f.left || t > f.landed + 0.5) continue;
                        bool hidden = true;
                        for (double up : {0.9, 1.5}) hidden = hidden && rock.between(c, cam.eye, rider + Vec3{0, 0, up});  // chest and head, both
                        run = hidden ? run + 2 * DT : 0;
                        out.longest = std::max(out.longest, run);
                    }
                }
            }
        });
        for (std::thread& t : crew) t.join();
        for (int style = 0; style < RideCamera::Steady; ++style) {
            Seen most;
            for (size_t n = 0; n < cases.size(); ++n) {
                const Seen& q = each[n * RideCamera::Steady + size_t(style)];
                most.longest = std::max(most.longest, q.longest); most.turned = std::max(most.turned, q.turned); most.moved = std::max(most.moved, q.moved); most.flights += q.flights;
            }
            CHECK(most.flights > 0 && most.longest < 0.1, "%.1f m at %.0f m, %s: of %d flights the cliff hides the rider for %.2f s at most; the view turns by %.0f deg/s and the eye moves past the rider by %.1f m/s at most", e.height, e.x, RideCamera::nameOf(style), most.flights, most.longest, most.turned, most.moved);
        }
        // And on every line there is: at any place along it, on a slant, sliding round its low end, and for those who fall there.
        struct Line { double y, slant, speed; Off how; };
        std::vector<Line> lines;
        for (double y = e.y0 - 1; y <= e.y1 + 1; y += 1.5) for (double slant : {-0.5, -0.25, 0.0, 0.25, 0.5}) for (double speed : {3.0, 5.0, 8.0}) for (Off how : {Glide, Hop, Flip}) lines.push_back({y, slant, speed, how});
        std::vector<std::pair<double, double>> hid(lines.size()), down(lines.size());  // for how long, and up to what y. `down`: on the face itself, as if it were a slope
        next = 0;
        crew.clear();
        for (int w = 0; w < 4; ++w) crew.emplace_back([&] {
            for (size_t n; (n = next++) < lines.size();) {
                const Line& l = lines[n];
                std::vector<State> film;
                fly(c, e, l.y, l.speed, l.how, 1, l.how == Glide ? -1 : 0, l.how == Flip ? 1.3 : 0.1, true, &film, l.slant, 2);  // a tap of the jump, and a long press
                if (film.empty()) continue;
                RideCamera cam;
                cam.restart(film[0], film[0].heading, c);
                double run = 0;
                for (size_t i = 2; i < film.size(); i += 2) {
                    const State& s = film[i];
                    cam.update(s, s.pos, {}, c, 2 * DT);
                    const double past = s.pos.x - e.lip(s.pos.y);
                    if (past < -3 || past > (s.fall == Fall::None ? 30 : 8)) continue;  // whoever lies in the snow further down isn't hidden by the cliff
                    if (past > 0.1 && past < 0.8 * e.face() && e.tall(s.pos.y) > 3 && !s.airborne && s.fall == Fall::None) down[n].first += 2 * DT, down[n].second = s.pos.y;
                    const Vec3 rider = s.pos - s.swung;
                    bool hidden = true;
                    for (double up : {0.9, 1.5}) hidden = hidden && rock.between(c, cam.eye, rider + Vec3{0, 0, up});  // chest and head, both
                    run = hidden ? run + 2 * DT : 0;
                    if (run > hid[n].first) hid[n] = {run, s.pos.y};
                }
            }
        });
        for (std::thread& t : crew) t.join();
        const size_t worst = size_t(std::max_element(hid.begin(), hid.end()) - hid.begin());
        CHECK(hid[worst].first < 0.15, "%.1f m at %.0f m: on %d lines over it and round its ends it hides the rider for %.2f s at most, at %.0f m to the side", e.height, e.x, int(lines.size()), hid[worst].first, hid[worst].second);
        const size_t held = size_t(std::max_element(down.begin(), down.end()) - down.begin());
        CHECK(down[held].first < 0.1, "%.1f m at %.0f m: nobody rides down the rock as if it were a slope: %.2f s at most, at %.0f m to the side", e.height, e.x, down[held].first, down[held].second);
    }
}

// The whole run, over everything or round it, by the chute on the right as the run goes or by the one on the left.
// One of the three on the way. The other cliffs of the ridge have firs on top.
static bool jumped(const Ledge& e) { return e.spill <= 0 && e.height > 8; }
struct Ride { bool done = false; double t = 0, x = 0, off = 0, top = 0; Fall fall = Fall::None; };
enum Line { Round, Over, Left };
static const char* lines[] = {"round everything", "over everything", "down the left chute"};
static Ride down(const Course& c, Line way, unsigned seed) {
    const Ground at = c.sample(0, c.startY);
    BoardSim b;
    b.reset(at.point, onPlane({1, 0, 0}, at.normal), 2);
    StickLean stick;
    stick.reset(b.s.heading);
    PilotOptions o;
    if (way == Left) o.lane = [&](double x) {
        const double y = c.trackCentre(x), k = std::max(0.0, std::min(1.0, std::min((x + 2) / 34, (320 - x) / 180)));
        for (const Ledge& e : c.ledges()) if (e.spill > 0 && e.height < 0 && e.y1 < 0 && e.y1 > -20) return y + (e.middle() + 2 - y) * k * k * (3 - 2 * k);
        return y;
    };
    if (way == Over) o.lane = [&](double x) {
        double y = c.trackCentre(x);
        for (const Ledge& e : c.ledges()) if (jumped(e)) { const double k = std::max(0.0, std::min(1.0, x < e.x ? 1 : (e.x + 240 - x) / 180)); y += (e.middle() - y) * k * k * (3 - 2 * k); }
        return y;
    };
    Pilot pilot(c, skills::expert, seed + 1, o);
    Ride r;
    const State& s = b.s;
    for (; r.t < 240 && s.fall == Fall::None && s.pos.x < c.length; r.t += DT) {
        Input in = pilot(s, DT);
        if (s.airborne && s.airTime > 0.1) { Input hand; hand.fore = inAir(c, s, false); in = stick.aim(hand, s, 0.185, DT); }
        b.step(in, c.sample(s.pos.x, s.pos.y), c, DT);
        r.top = std::max(r.top, length(s.vel));
    }
    r.done = s.fall == Fall::None && s.pos.x >= c.length;
    r.x = s.pos.x; r.off = s.pos.y - (o.lane ? o.lane(s.pos.x) : c.trackCentre(s.pos.x)); r.fall = s.fall;
    return r;
}

// Down a chute from a little above it, turning all the way, and doing nothing about it in the air: the easy way has to be easy.
struct Slip { bool away = false; double air = 0, x = 0, off = 0; Fall fall = Fall::None; };
static Slip slip(const Course& c, const Ledge& e, double speed, unsigned seed, int deck) {
    const double y = e.middle();
    BoardSim b;
    Trials().ride(b.tune); Boards::fit(b.tune, deck);
    const Ground at = c.sample(e.x - 42, y);
    b.reset(at.point, onPlane({1, 0, 0}, at.normal), speed);
    PilotOptions o;
    o.lane = [&](double x) { return y + (c.trackCentre(x) - y) * std::max(0.0, std::min(1.0, (x - e.x - 50) / 60)); };
    Pilot pilot(c, seed % 2 ? skills::expert : skills::intermediate, seed + 1, o);
    Slip r;
    const State& s = b.s;
    for (double t = 0; t < 60 && s.fall == Fall::None && s.pos.x < e.x + 100; t += DT) { b.step(pilot(s, DT), c.sample(s.pos.x, s.pos.y), c, DT); if (s.airborne) r.air = std::max(r.air, s.airTime); }
    r.away = s.fall == Fall::None && s.pos.x >= e.x + 100; r.x = s.pos.x; r.off = s.pos.y - y; r.fall = s.fall;
    return r;
}

int main(int n, char** v) {
    const Course c(CourseId::KennysRun);
    const bool tell = n > 1 && !std::strcmp(v[1], "falls");
    seen(c);
    if (n > 1 && !std::strcmp(v[1], "seen")) return failed > 0;
    const Ledge* big = nullptr;
    for (const Ledge& e : c.ledges()) if (!big || e.height > big->height) big = &e;
    for (const Ledge& e : c.ledges()) {
        if (!jumped(e)) continue;
        for (Off how : {Glide, Hop, Flip}) {
            if (how == Flip && e.height < 2) continue;
            int all = 0, away = 0; double least = 9, most = 0, load = 0, far = 0;
            for (double off : {-0.2, 0.0, 0.2}) for (double speed : {3.0, 4.5, 6.0, 9.0, 13.0}) for (unsigned seed : {0u, 1u}) {
                if (how == Flip && speed < 4) continue;  // slower than anybody rolls up to it, and too little time to come round
                const Flight f = fly(c, e, e.middle() + 2 * off * e.half(), speed, how, seed);
                if (tell && !(f.away && (how != Flip || f.flipped > 290))) std::printf("        from %.0f m/s, %+.1f: %s at %.0f, %.0f, flipped %.0f\n", speed, off, falls[int(f.fall)], f.x, f.y, f.flipped);
                ++all; away += f.away && (how != Flip || f.flipped > 290);
                least = std::min(least, f.air); most = std::max(most, f.air); load = std::max(load, f.load); far = std::max(far, f.flew);
            }
            CHECK(away >= 0.9 * all, "%.1f m at %.0f m, %s: %d of %d ride away, %.1f to %.1f s in the air, up to %.0f m, at most %.1f g", e.height, e.x, ways[how], away, all, least, most, far, load);
        }
    }
    for (int deck = 0; deck < Boards::Count; ++deck) for (Off how : {Glide, Hop, Flip}) {  // off the big one on every board
        int all = 0, away = 0; double load = 0;
        for (double off : {-0.2, 0.0, 0.2}) for (double speed : {3.0, 4.5, 7.0, 11.0}) for (unsigned seed : {1u, 3u}) {
            if (how == Flip && speed < 4) continue;
            const Flight f = fly(c, *big, big->middle() + 2 * off * big->half(), speed, how, seed, deck);
            ++all; away += f.away; load = std::max(load, f.load);
            if (tell && !f.away) std::printf("        from %.0f m/s, %+.1f: %s at %.0f, %.0f, flipped %.0f\n", speed, off, falls[int(f.fall)], f.x, f.y, f.flipped);
        }
        CHECK(away >= (how == Flip ? 0.5 : 0.8) * all, "%s board, %s: %d of %d ride away, at most %.1f g", Boards::at(deck).name, ways[how], away, all, load);
    }
    // A flip at a crawl has to leave room for a thumb that isn't exact.
    for (int deck = 0; deck < Boards::Count; ++deck) {
        int all = 0, away = 0;
        for (before = 0; before < 1.6; before += 0.25) for (double y : {-2.0, 0.0, 2.0}) { ++all; away += fly(c, *big, y, 4.5, Flip, 1, deck).away; }
        before = -1;
        CHECK(away >= 0.6 * all, "%s board, a backflip at a crawl, let go anywhere in the last 1.5 m: %d of %d ride away", Boards::at(deck).name, away, all);
    }
    // As fast as anybody has come to it, with a full hop wound up for as long as they like, leveling out in the air, or only holding the stick about two thirds forward. All the way puts them over the nose, and not at all on an edge.
    for (bool levels : {true, false}) {
        int all = 0, away = 0, crumpled = 0; double load = 0, far = 0;
        for (double off : {-0.2, 0.0, 0.2}) for (double speed : {6.0, 9.0, 12.0, 15.0}) for (double hold : {0.56, 0.72, 1.2, 1.76}) for (unsigned seed : {1u, 3u}) {
            const Flight f = fly(c, *big, big->middle() + 2 * off * big->half(), speed, Hop, seed, 2, hold, levels);
            ++all; away += f.away; crumpled += f.fall == Fall::Crumpled; load = std::max(load, f.load); far = std::max(far, f.flew);
            if (tell && !f.away) std::printf("        from %.0f m/s, %+.1f, held %.2f s: %s at %.0f, %.0f, flew %.0f m, %.1f g\n", speed, off, hold, falls[int(f.fall)], f.x, f.y, f.flew, f.load);
        }
        CHECK(away >= 0.8 * all && crumpled == 0, "full hops on the %s board, %s: %d of %d ride away, %d crumple, up to %.0f m, at most %.1f g", Boards::at(2).name, levels ? "leveling out" : "holding the stick two thirds forward", away, all, crumpled, far, load);
    }
    for (const Ledge& e : c.ledges()) if (e.spill > 0 && e.height < 0 && std::fabs(e.middle()) < 35) for (double speed : {3.0, 5.0, 8.0}) {
        int all = 0, away = 0; double air = 0;
        for (int deck : {0, 2}) for (unsigned seed = 0; seed < 12; ++seed) {
            const Slip r = slip(c, e, speed, seed, deck);
            ++all; away += r.away; air = std::max(air, r.air);
            if (tell && !r.away) std::printf("        %s at %.0f, %.1f off\n", falls[int(r.fall)], r.x, r.off);
        }
        CHECK(away >= 0.8 * all, "the %s chute from %.0f m/s, turning: %d of %d get down, %.1f s in the air at most", e.middle() < 0 ? "left" : "right", speed, away, all, air);
    }
    for (Line way : {Round, Over, Left}) {
        constexpr int riders = 24;
        std::vector<Ride> all(riders);
        std::vector<std::thread> crew;
        for (int w = 0; w < 4; ++w) crew.emplace_back([&, w] { for (int k = w; k < riders; k += 4) all[size_t(k)] = down(c, way, unsigned(k)); });
        for (std::thread& t : crew) t.join();
        int done = 0; double time = 0, top = 0;
        for (const Ride& r : all) { done += r.done; if (r.done) time += r.t; top = std::max(top, r.top); if (tell && !r.done) std::printf("        %s at %.0f, %.1f off\n", falls[int(r.fall)], r.x, r.off); }
        CHECK(done >= riders / 2, "%s: %d of %d skilled riders get down, in %.0f s, at %.0f km/h at most", lines[way], done, riders, time / std::max(1, done), 3.6 * top);
    }
    std::printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    return failed > 0;
}
