// Dynamite (core/Blasts.h) and the level made of it: what a blast may change, when, and whether people can ride what it leaves.
#include "Pilot.h"
#include "../core/PathRider.h"
#include "../core/Blasts.h"
#include "../core/Boards.h"
#include "../core/RideCamera.h"
#include <cstdio>
#include <cstring>
#include <deque>
#include <set>
#include <string>
#include <utility>
using namespace board;

static int failed = 0;
static constexpr double cliff = 961.5;  // where the tunnel comes out
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}

// A run from the top: the hill's rider, somebody late and unsteady in the tunnel, and hands off in the air.
struct Ride { Fall fall = Fall::None; double x = 0, air = 0, nearest = 1e9; bool seen = true, clear = true; double far_ = 0, farIn = 0; Vec3 end; };
static Ride ride(const Skill& skill, unsigned seed, bool spent, const std::function<double(double)>& lane, bool filmed = false) {
    Ride r;
    Course c(CourseId::Blasting);
    Blasts blasts;
    blasts.reset(c, spent);
    Snow snow;
    BoardSim sim;
    const Ground start = c.start();
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 2.5);
    snow.reset(start.point);
    PilotOptions o;
    o.lane = lane;
    // Off on a way beside the run, that is the run.
    const auto beside = [&](double x) { return x > 335 && std::fabs(lane(x) - c.trackCentre(x)) > c.trackHalf(x); };
    o.middle = [&](double x) { return beside(x) ? lane(x) : c.trackCentre(x); };
    o.wide = [&](double x) { return beside(x) ? 6.5 : c.trackHalf(x); };
    Pilot hill(c, skill, seed, o);
    PathRider inside;
    inside.habits.aside = 0.4 * (int(seed) % 5 - 2);
    std::deque<Input> late;
    RideCamera camera;
    camera.restart(sim.s, {1, 0, 0}, c);
    const double dt = 1 / 120.0, in = c.paths.pointAt(0, 0, 0).x - 2, out = c.paths.pointAt(0, c.paths.lengthOf(0), 0).x;
    size_t gone = 0;
    for (int k = 0; k < 120 * 240 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; ++k) {
        blasts.step(c, sim.s, snow, dt);
        size_t now = 0;
        for (size_t i = 0; i < c.charges().size(); ++i) now += c.blown(i);
        if (now > gone && !spent) for (size_t i = 0; i < now; ++i) if (blasts.burning(i) == 1 && i >= gone) r.nearest = std::min(r.nearest, std::hypot(c.charges()[i].x - sim.s.pos.x, c.charges()[i].y - sim.s.pos.y) - 1.8 * (c.charges()[i].through > 0 ? 0 : c.charges()[i].radius));
        gone = now;
        const Input a = hill(sim.s, dt);
        late.push_back(inside.ride(sim.s, sim.tune, c, dt));
        if (late.size() > 10) late.pop_front();
        const bool under = sim.s.pos.x > in && sim.s.pos.x < out + 1, flying = sim.s.airborne && sim.s.pos.x > out;
        r.air += flying ? dt : 0;
        sim.step(under ? late.front() : flying ? Input{} : a, c.beneath(sim.s.pos), c, dt);
        if (!filmed || k % 2) continue;
        camera.update(sim.s, sim.s.pos, {}, c, 2 * dt);
        const Vec3 look = camera.target - camera.eye, to = sim.s.pos + sim.s.up - camera.eye;
        r.seen &= dot(look, to) / (length(look) * length(to)) > std::cos(camera.fov / 2 / 57.29578);
        // Later some end up among the trees, where it stands back.
        if (sim.s.pos.x > in + 25 && sim.s.pos.x < cliff + 98.5) { double& most = sim.s.pos.x < out ? r.farIn : r.far_; most = std::max(most, length(camera.eye - sim.s.pos)); }
        const Paths::Spot spot = c.paths.nearest(camera.eye);
        // Inside it is the tunnel that hides things, and the hill over it is no obstacle.
        // A trunk 6 m tall that it passes for a frame or two is no snow.
        const double top = c.beneath(camera.eye).point.z, snowed = c.hill(camera.eye.x, camera.eye.y);
        r.clear &= spot.path >= 0 && spot.high > 0 ? true : camera.eye.z > (top > snowed + 4 ? snowed : top);
    }
    r.fall = sim.s.fall;
    r.x = sim.s.pos.x;
    r.end = sim.s.pos;
    return r;
}

int main() {
    const Course c(CourseId::Blasting);
    const auto& all = c.charges();
    bool apart = true, same = true;
    for (size_t i = 0; i < all.size(); ++i) for (size_t j = 0; j < i; ++j)
        apart &= std::fabs(all[i].x - all[j].x) > all[i].reach() + all[j].reach() + 1 || std::fabs(all[i].y - all[j].y) > all[i].reach() + all[j].reach() + 1;
    check(apart, "no two charges change the same snow");
    Course gone(CourseId::Blasting);
    for (size_t i = 0; i < all.size(); ++i) gone.blow(i);
    for (double x = 1; x < c.length; x += 0.9) for (double y = -30; y < 30; y += 0.9) {
        bool near_ = false;
        for (const Charge& q : all) near_ |= q.covers(x, y);
        const Ground a = c.sample(x, y), b = gone.sample(x, y);
        if (!near_) same &= !std::memcmp(&a.point, &b.point, sizeof a.point);
    }
    check(same, "a blast changes nothing outside its own square");

    // The pieces to draw: each square of the hill is in the hill's pieces or in one charge's, in both hosts' sizes.
    for (const auto& [step, behind, side] : {std::array<double, 3>{0.8, 25, 62}, std::array<double, 3>{1.0, 25, 62}, std::array<double, 3>{0.8, 25, 72}}) {
        double hill = 0, before = 0, after = 0;
        const auto area = [](const Paths::Sheet& s) {
            double a = 0;
            for (size_t i = 0; i + 2 < s.indices.size(); i += 3) { const auto &p = s.corners[s.indices[i]], &q = s.corners[s.indices[i + 1]], &r = s.corners[s.indices[i + 2]]; a += std::fabs((double(q.x) - p.x) * (double(r.y) - p.y) - (double(r.x) - p.x) * (double(q.y) - p.y)) / 2; }
            return a;
        };
        bool drawn = true;
        for (double x = -behind; x < c.length; x += 40) hill += area(c.hillPiece(x, x + 40, -side, side, step));
        for (size_t i = 0; i < all.size(); ++i) {
            const double a = area(c.chargePiece(i, false, -behind, -side, step)), b = area(c.chargePiece(i, true, -behind, -side, step));
            before += a; after += b;
            drawn &= a > 50 && b > 50;
        }
        double whole = std::ceil((c.length + behind) / 40) * 40 * std::ceil(2 * side / step) * step, open = 0;  // less what was dug for the tunnel's far end
        for (double x = cliff - 61.5; x < c.length + 20; x += 0.1) for (double y = -20; y < 20; y += 0.1) open += c.dug(x, y) ? 0.01 : 0;
        std::printf("     step %.1f: hill %.0f + charges %.0f + dug %.0f of %.0f m2 (after %.0f)\n", step, hill, before, open, whole, after);
        check(drawn, "every charge has its two pieces");
        check(std::fabs(hill + before + open - whole) < 10, "and together they cover the hill once");
    }

    // Riding it. `through` goes for the middle of the craters, `round` keeps off them.
    // Both are measured from the middle of the run, which winds.
    const auto nigh = [](double x, const Charge& q) { const double k = std::max(0.0, 1 - std::fabs(x - q.x) / 20); return k * k * (3 - 2 * k); };
    const auto off = [&](const Charge& q) { return q.y - c.trackCentre(q.x); };
    const auto through = [&](double x) { double y = 0, most = 0; for (const Charge& q : all) if (q.through <= 0 && std::fabs(off(q)) < 12 && !(q.x == 226 && off(q) < 0)) if (const double k = nigh(x, q); k > most) { most = k; y = off(q) * k; } return c.trackCentre(x) + y; };
    const auto round = [&](double x) { double y = 0, most = 0; for (const Charge& q : all) if (q.through <= 0 && q.x < 330 && q.x != 226) if (const double k = nigh(x, q), m = 1.6 * q.radius; k > most) { most = k; y = (std::fabs(off(q)) > m ? 0 : off(q) > 0 ? off(q) - m : off(q) + m) * k; } for (const Way& w : c.ways()) if (std::string(w.key) != "fuse" && x > w.x0 + 25 && x < w.x1 - 15) return w.line(x); return c.trackCentre(x) + y; };
    constexpr int seeds = 12;
    double nearest = 1e9, least = 1e9, longest = 0;
    int good[3][2] = {};
    bool seen = true, clear = true;
    double far_ = 0, farIn = 0;
    // Josh, 2027-01-01: a run is tried by riders two levels above its sign, and is not eased for anybody else.
    const Skill best{"double black", 0.06, 0.003, 7, 1.0, 1.3, 99, 1.1, 2.2, 0};
    const Skill* skilled[] = {&skills::intermediate, &skills::expert, &best};
    for (int k = 0; k < 3; ++k) for (int way = 0; way < 2; ++way) for (int i = 0; i < seeds; ++i) {
        const Ride r = ride(*skilled[k], unsigned(i + 1), false, way ? std::function<double(double)>(round) : through, i < 2);
        nearest = std::min(nearest, r.nearest);
        seen &= r.seen; clear &= r.clear;
        if (r.fall == Fall::None) { far_ = std::max(far_, r.far_); farIn = std::max(farIn, r.farIn); }
        if (r.fall != Fall::None) { std::printf("     %s %s falls at %.0f (%d)\n", skilled[k]->name, way ? "round" : "through", r.x, int(r.fall)); continue; }
        if (r.x < c.length) { std::printf("     %s %s stands still at %.0f\n", skilled[k]->name, way ? "round" : "through", r.x); continue; }
        ++good[k][way];
        least = std::min(least, r.air); longest = std::max(longest, r.air);
    }
    for (int k = 0; k < 3; ++k) std::printf("     %s: %d of %d through the craters, %d round them\n", skilled[k]->name, good[k][0], seeds, good[k][1]);
    std::printf("     nearest edge of a blast %.1f m, in the air %.2f to %.2f s\n", nearest, least, longest);
    check(good[2][0] >= seeds - 3 && good[2][1] >= seeds - 3, "people who can ride get down, through the craters or round them");
    check(nearest > 4, "the snow never changes under anybody");
    check(least > 0.7 && longest < 1.8, "the tunnel throws them into the open for about a second");
    check(seen, "the camera keeps the rider in the picture");
    check(clear, "and stays out of the snow");
    std::printf("     %.2f m away at most in the tunnel, %.2f after it\n", farIn, far_);
    check(farIn < 4.7 && far_ < 5.6, "and close, in the tunnel and after it, where it rises to see over the lip");

    // The way out, for people who don't ride it well: let go anywhere in the tunnel, askew, slow and fast, on every
    // board, and only keeping their balance. Many used to run into the cliff over the way out or fold up on landing.
    for (int board = 0; board < 4; ++board) {
        int down = 0, hit = 0, all = 0;
        for (double from : {2., 20., 45., 60.}) for (double v : {4., 8., 12., 16., 20.}) for (double yaw : {-0.15, 0., 0.15}) for (double aside : {-0.5, 0., 0.5}) {
            BoardSim sim;
            Boards::fit(sim.tune, board);
            const Vec3 at = c.paths.pointAt(0, from, aside), on = c.paths.pointAt(0, from + 1, aside) - at;
            const Vec3 way = on + Vec3{-on.y, on.x, 0} * yaw;
            sim.reset(at, way * (1 / length(way)), v);
            double lean = 0;
            for (double t = 0; t < 25 && sim.s.fall == Fall::None && sim.s.pos.x < cliff + 48.5; t += 1 / 120.0) {
                lean += (sim.s.balancedLean * sim.s.travel / 0.9 - lean) / 18;
                sim.step(Input{lean}, c.beneath(sim.s.pos), c, 1 / 120.0);
            }
            ++all; down += sim.s.fall == Fall::None; hit += sim.s.fall == Fall::Collided;
        }
        std::printf("     board %d: %d of %d get out of the tunnel and down hands off, %d hit something\n", board, down, all, hit);
        check(down > all * 0.55 && hit <= all / 30, "the way out is kind to people who ride it badly");
    }
    bool roofed = true;
    for (double s = 1; s < 70; s += 1) {
        Vec3 at, along, right, up;
        c.paths.frameAt(0, s, at, along, right, up);
        const Vec3 roof = at + up * (2 * c.paths.at(0).radius(s));
        bool found = false;
        for (const auto& sheet : c.paths.snow) for (const auto& q : sheet.corners) found |= length(Vec3{q.x, q.y, q.z} - roof) < 0.8 && q.nx * up.x + q.ny * up.y + q.nz * up.z < -0.5;
        roofed &= found;
    }
    check(roofed, "the roof they ride under is drawn");

    const Ride a = ride(skills::expert, 3, false, through), b = ride(skills::expert, 3, false, through);
    check(!std::memcmp(&a.end, &b.end, sizeof a.end), "the same hands give the same ride");
    // Friends: everything has gone off before anybody starts, so the ground is the same for all, and it can be ridden.
    Course ours(CourseId::Blasting), theirs(CourseId::Blasting);
    Blasts one, two;
    one.reset(ours, true); two.reset(theirs, true);
    Snow snow;
    BoardSim sim;
    sim.reset(ours.sample(100, ours.trackCentre(100)).point, {1, 0, 0}, 10);
    snow.reset(sim.s.pos);
    for (int i = 0; i < 240; ++i) one.step(ours, sim.s, snow, 1 / 120.0);
    bool alike = one.blocks.empty() && one.bang == 0 && snow.grains.empty();
    for (double x = 1; x < c.length; x += 1.7) for (double y = -20; y < 20; y += 1.3) alike &= ours.bare(x, y) == theirs.bare(x, y) && ours.bare(x, y) == gone.bare(x, y);
    check(alike, "friends find the same ground, with nothing left to go off");
    check(ride(skills::expert, 4, true, round).fall == Fall::None, "and can ride it");
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
