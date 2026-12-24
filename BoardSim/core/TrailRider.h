// A scripted rider who follows a trail using only what a player has: stick, triggers and twist.
#pragma once
#include "Mountain.h"

namespace board {

class TrailRider {
public:
    // Habits, found by letting many riders try.
    struct Habits {
        double preview = 0.699, quick = 1.08, damping = 2.572, sharpest = 0.082, slack = 4.2, plan = 0.871, bodyTime = 0.016, scrub = 0.841, press = 0, corner = 2.5, trim = 1.3;
    } habits;
    const Trail* trail = nullptr;
    double offset = 0;      // m to the right of the trail's middle: no two riders take quite the same line
    double boldness = 1;    // how much speed they carry into a turn
    double at = 0;          // how far along, in points
    double away = 0;        // distance from the line now, m

    void start(const Trail& t, double from = 0) { trail = &t; at = from; feet_ = lean_ = 0; }
    bool finished() const { return trail && at >= double(trail->points.size()) - 12; }

    Input ride(const State& now, const Tuning& tune, double dt) {
        const State s = unhurried(now, tune.pace);
        const auto& p = trail->points;
        const int last = int(p.size()) - 1;
        // Where the rider is along the trail.
        int best = int(at);
        double d = 1e18;
        for (int i = std::max(0, int(at) - 3); i <= std::min(last, int(at) + 12); ++i) {
            const double q = std::hypot(p[size_t(i)].x - s.pos.x, p[size_t(i)].y - s.pos.y);
            if (q < d) { d = q; best = i; }
        }
        at = best;
        away = d;
        const double speed = length(s.vel);
        const double vx = speed > 0.5 ? s.vel.x / speed : s.heading.x, vy = speed > 0.5 ? s.vel.y / speed : s.heading.y;
        // Turn as the trail is about to, and steer off any distance and angle from it. The body
        // takes about a third of a second to get into a turn, so look that far ahead.
        const auto spot = [&](int i) { return p[size_t(std::max(0, std::min(last, i)))]; };
        const int soon = best + int(speed * habits.preview * tune.pace);
        const auto a = spot(best - 2), b = spot(best + 2);
        const double l = std::max(1e-6, std::hypot(b.x - a.x, b.y - a.y));
        const double fx = (b.x - a.x) / l, fy = (b.y - a.y) / l;
        const double off = (s.pos.y - spot(best).y) * fx - (s.pos.x - spot(best).x) * fy - offset;  // to the right of it
        const double angle = std::asin(std::max(-1.0, std::min(1.0, fx * vy - fy * vx)));          // heading right of it
        const double pace = std::max(3.0, speed), quick = habits.quick;
        double turn = Mountain::bend(*trail, std::min(last, soon), 5) - quick * quick * off / (pace * pace) - habits.damping * quick * angle / pace;
        turn = std::max(-habits.sharpest, std::min(habits.sharpest, turn));

        // Speed the next stretch allows.
        double sharp = 0.02;
        for (int i = best; i < std::min(last, best + 28); i += 2) sharp = std::max(sharp, std::fabs(Mountain::bend(*trail, i, 5)));
        const double allowed = boldness * std::sqrt(habits.corner / sharp);
        const double over = std::max(0.0, std::min(1.0, (speed - allowed) / 2.5));

        // Leaning comes first and the edge follows it, as in a real turn: the lean to hold a turn
        // is known from its speed, and the edge never asks for more than the body is ready for.
        const Vec3 right = cross(s.up, s.vel * (1 / std::max(0.1, speed)));
        const double pull = -tune.gravity * right.z;  // the hill's own pull to the right
        const double down = std::max(3.0, s.load), need = std::max(-0.95, std::min(0.95, std::atan((speed * speed * turn - pull) / down)));
        const double body = s.lean * s.travel;
        const double ready = (down * std::tan(std::max(-1.1, std::min(1.1, body))) + pull) / std::max(1.0, speed * speed);
        const double slack = habits.slack / std::max(1.0, speed * speed);
        turn = std::max(ready - slack, std::min(ready + slack, turn));
        const double edge = std::max(-0.85, std::min(0.85, std::atan(tune.sidecut * turn) * habits.trim));
        double want = std::pow(std::fabs(edge) / tune.maxEdge, 1 / tune.triggerCurve) * (edge < 0 ? -1 : 1);
        // Too fast: swing the tail out a little way and scrub, then let the board come back in line.
        const double way = turn >= 0 ? 1 : -1;
        const double nx = s.heading.x * s.travel, ny = s.heading.y * s.travel;
        const double swung = std::atan2(vx * ny - vy * nx, vx * nx + vy * ny);  // board turned right of its path
        want += way * habits.press * over;
        double twist = 0;
        const double wanted = over > 0 && std::fabs(turn) > 0.015 && std::fabs(s.lean) > 0.12 && s.lean * s.travel * way > 0 ? way * habits.scrub * over : 0;
        if (wanted != 0 || std::fabs(swung) > 0.25) twist = std::max(-1.0, std::min(1.0, 4 * (wanted - swung)));
        feet_ += std::max(-6 * dt, std::min(6 * dt, want - feet_));
        // Mostly the lean the turn will need, corrected by what the ground is doing now.
        const double lean = (habits.plan * need + (1 - habits.plan) * s.balancedLean * s.travel) / tune.maxLean;
        lean_ += (lean - lean_) * (1 - std::exp(-dt / habits.bodyTime));
        const double left = s.travel > 0 ? -feet_ : feet_;
        Surface under;  // as deep as it feels
        under.depth = 2 * s.sink;
        return {std::max(-1.0, std::min(1.0, lean_)), std::max(0.0, left), std::max(0.0, -left), twist, foreFor(s, under)};
    }

private:
    double feet_ = 0, lean_ = 0;
};

}  // namespace board
