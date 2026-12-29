// A scripted rider who follows a path in space (Paths.h) using only what a player has: stick, triggers and twist.
// Like TrailRider, but it thinks in the surface it stands on, so a wall or a loop is steered like any other snow.
#pragma once
#include "Courses.h"

namespace board {

class PathRider {
public:
    struct Habits {
        double preview = 0.042, quick = 0.346, damping = 3.907, sharpest = 0.161, slack = 13.09, plan = 0.136, bodyTime = 0.009, trim = 1.78, chase = 0.963;
        double folds = 4.3;      // how hard they lean back as the snow comes up at them
        double rolls = 0.393;    // how far they lean against snow that rolls under them
        double climbs = 1.1;  // how much of the wall that a bend asks for they go up
        double boldness = 1;   // the speed they are happy with, against what a bend allows
        double aside = 0;      // m to the right of the line, as no two take quite the same
    } habits;
    int path = 0;       // the one they are on or bound for
    double along = 0;   // how far along it, m
    double wall = 0;    // how far up a wall they are now, degrees

    Input ride(const State& now, const Tuning& tune, const Course& course, double dt) { return ride(now, tune, course, course.paths, dt); }
    // Along other ways than the course's own paths: Guide.h has some.
    template <class All> Input ride(const State& now, const Tuning& tune, const Course& course, const All& all, double dt) {
        const State s = unhurried(now, tune.pace);
        const Paths::Spot on = all.nearest(s.pos);
        if (on.path >= 0 && on.path >= path && on.high < 6) { path = on.path; along = on.along; }
        const double speed = length(s.vel);
        double turn = 0;
        const Vec3 way = speed > 0.5 ? s.vel * (1 / speed) : s.heading * double(s.travel);
        const Vec3 right = cross(s.up, way);
        wall = 0;
        if (on.path == path && on.high < 6 && on.path >= 0) {
            const auto& p = all.at(size_t(path));
            Vec3 at, ahead, side, up;
            all.frameAt(size_t(path), along, at, ahead, side, up);
            // The way the path goes, laid on the surface where the rider is.
            const Vec3 fwd = unit(onPlane(ahead, s.up)), across = cross(s.up, fwd);
            const double angle = std::asin(clamp(dot(way, across), -1, 1));
            const double flat = p.flat(along), r = p.radius(along), a = std::max(0.0, std::fabs(on.around) - 1), sign = on.around < 0 ? -1 : 1;
            wall = a * 57.29578;
            const double lies = sign * (flat * std::min(1.0, std::fabs(on.around)) + r * a);  // across the snow, from the middle
            const double soon = clamp(along + speed * habits.preview, 1, p.length - 1), bend = bendAt(all, soon);
            // A wall on the outside of a bend is a bank: up it to where it carries the turn.
            const double lean = std::atan(speed * speed * std::fabs(bend) / tune.gravity) - std::fabs(rad(p.roll(soon)));
            const double tops = rad(bend > 0 ? p.left(soon) : p.right(soon)), climb = clamp(habits.climbs * lean, 0, std::max(0.0, tops - 0.3));
            const double lane = habits.aside + (climb > 0 ? (bend > 0 ? -1 : 1) * (p.flat(soon) + p.radius(soon) * climb) : 0);
            const double brisk = std::max(3.0, speed), quick = habits.quick * std::max(1.0, s.load / tune.gravity);  // the harder the snow presses, the harder a turn can be
            turn = bend - quick * quick * clamp(lies - lane, -4, 4) / (brisk * brisk) - habits.damping * quick * angle / brisk;
        } else if (size_t(path) < all.count()) {
            // On the hill: make for the start of the next one, or for the middle of it when there is none.
            const bool past = along > all.lengthOf(size_t(path)) - 12 || s.pos.x > all.pointAt(size_t(path), 0, 0).x + 2;
            const size_t next = size_t(path) + (past ? 1 : 0);
            const Vec3 to = next < all.count() ? all.pointAt(next, 1, 0) : Vec3{s.pos.x + 30, course.trackCentre(s.pos.x), 0};
            const double off = std::atan2(to.y - s.pos.y, std::max(8.0, to.x - s.pos.x)) - std::atan2(way.y, way.x);
            turn = 2 * std::sin(clamp(off, -1, 1)) / std::max(8.0, 0.9 * speed);
        }
        const double sharpest = habits.sharpest * std::max(1.0, s.load / tune.gravity);
        turn = clamp(turn, -sharpest, sharpest);
        const double pull = -tune.gravity * right.z;
        // The lean for the turn they want. Ground that rolls under them leaves the body behind, so they lean on as far as
        // they are short of it, and the edge waits for the body.
        const double down = std::max(3.0, s.load), body = s.lean * s.travel;
        const double need = clamp(std::atan((speed * speed * turn - pull) / down), -0.8, 0.8);
        const double ready = (down * std::tan(clamp(body, -1.1, 1.1)) + pull) / std::max(1.0, speed * speed);
        const double slack = habits.slack * std::max(1.0, s.load / tune.gravity) / std::max(1.0, speed * speed);
        turn = clamp(turn, ready - slack, ready + slack);
        const double edge = s.airborne ? 0 : clamp(std::atan(tune.sidecut * turn) * habits.trim, -0.85, 0.85);
        const double want = std::pow(std::fabs(edge) / tune.maxEdge, 1 / tune.triggerCurve) * (edge < 0 ? -1 : 1);
        const Vec3 nose = s.heading * double(s.travel);
        const double swung = std::atan2(dot(nose, right), dot(nose, way));
        const double twist = std::fabs(swung) > 0.25 ? clamp(-4 * swung, -1, 1) : 0;
        double rolling = 0;  // rad/s, to the right, a moment ahead
        if (on.path == path && on.high < 6) {
            const double e = 0.5, soon = clamp(along + speed * habits.preview / 2, e, all.lengthOf(size_t(path)) - e);
            Vec3 at, ahead, side, before, after, none;
            all.frameAt(size_t(path), soon, at, ahead, side, none);
            all.frameAt(size_t(path), soon - e, at, ahead, none, before);
            all.frameAt(size_t(path), soon + e, at, ahead, none, after);
            rolling = dot(after - before, side) / (2 * e) * speed;
        }
        feet_ += clamp(want - feet_, -6 * dt, 6 * dt);
        const double lean = s.airborne ? 0 : habits.rolls * rolling + (habits.plan * need + (1 - habits.plan) * s.balancedLean * s.travel + habits.chase * (need - body)) / tune.maxLean;
        lean_ += (lean - lean_) * (1 - std::exp(-dt / habits.bodyTime));
        const double left = s.travel > 0 ? -feet_ : feet_;
        return {clamp(lean_, -1, 1), std::max(0.0, left), std::max(0.0, -left), twist, clamp(-habits.folds * s.pitch * s.travel, -1, 1)};
    }

private:
    double feet_ = 0, lean_ = 0;
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double rad(double degrees) { return degrees / 57.29578; }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    // How sharply the path turns to the right across its own floor, 1/m.
    template <class All> double bendAt(const All& all, double s) const {
        Vec3 at, a, b, side, up, none;
        const double e = std::min(1.0, std::min(s, all.lengthOf(size_t(path)) - s));
        if (e < 0.05) return 0;
        all.frameAt(size_t(path), s - e, at, a, none, up);
        all.frameAt(size_t(path), s + e, at, b, none, up);
        all.frameAt(size_t(path), s, at, none, side, up);
        return dot(b - a, side) / (2 * e);
    }
};

}  // namespace board
