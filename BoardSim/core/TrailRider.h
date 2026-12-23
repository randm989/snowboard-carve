// A scripted rider who follows a trail using only what a player has: stick, triggers and twist.
#pragma once
#include "Mountain.h"

namespace board {

class TrailRider {
public:
    const Trail* trail = nullptr;
    double offset = 0;      // m to the right of the trail's middle: no two riders take quite the same line
    double boldness = 1;    // how much speed they carry into a turn
    double at = 0;          // how far along, in points
    double away = 0;        // distance from the line now, m

    void start(const Trail& t, double from = 0) { trail = &t; at = from; feet_ = lean_ = 0; }
    bool finished() const { return trail && at >= double(trail->points.size()) - 12; }

    Input ride(const State& s, const Tuning& tune, double dt) {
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
        // Look ahead and turn on the circle that passes through that spot.
        const double ahead = std::max(4.0, speed * 0.75);
        const int look = std::min(last, best + int(ahead));
        const auto& a = p[size_t(std::max(0, look - 1))];
        const auto& b = p[size_t(std::min(last, look + 1))];
        const double l = std::max(1e-6, std::hypot(b.x - a.x, b.y - a.y));
        const double tx = p[size_t(look)].x - (b.y - a.y) / l * offset - s.pos.x, ty = p[size_t(look)].y + (b.x - a.x) / l * offset - s.pos.y;
        const double side = vx * ty - vy * tx, reach = tx * tx + ty * ty;
        double turn = reach > 0.5 ? 2 * side / reach : 0;  // 1/m, positive right

        // Speed the next stretch allows.
        double sharp = 0.02;
        for (int i = best; i < std::min(last, best + 28); i += 2) sharp = std::max(sharp, std::fabs(Mountain::bend(*trail, i, 5)));
        const double allowed = boldness * std::sqrt(5.0 / sharp);
        const double over = std::max(0.0, std::min(1.0, (speed - allowed) / 2.5));

        // Leaning comes first and the edge follows it, as in a real turn: the lean to hold a turn
        // is known from its speed, and the edge never asks for more than the body is ready for.
        const Vec3 right = cross(s.up, s.vel * (1 / std::max(0.1, speed)));
        const double pull = -tune.gravity * right.z;  // the hill's own pull to the right
        const double down = std::max(3.0, s.load), need = std::max(-0.95, std::min(0.95, std::atan((speed * speed * turn - pull) / down)));
        const double body = s.lean * s.travel;
        const double ready = (down * std::tan(std::max(-1.1, std::min(1.1, body))) + pull) / std::max(1.0, speed * speed);
        const double slack = 1.2 / std::max(1.0, speed * speed);
        turn = std::max(ready - slack, std::min(ready + slack, turn));
        const double edge = std::max(-0.85, std::min(0.85, std::atan(tune.sidecut * turn) * 1.03));
        double want = std::pow(std::fabs(edge) / tune.maxEdge, 1 / tune.triggerCurve) * (edge < 0 ? -1 : 1);
        // Too fast: twist the tail out in the turn and scrub.
        const double way = turn >= 0 ? 1 : -1;
        double twist = 0;
        if (over > 0 && std::fabs(turn) > 0.02) { twist = way * over; want += way * 0.10 * over; }
        feet_ += std::max(-6 * dt, std::min(6 * dt, want - feet_));
        // Mostly the lean the turn will need, corrected by what the ground is doing now.
        const double lean = (0.5 * need + 0.5 * s.balancedLean * s.travel) / tune.maxLean;
        lean_ += (lean - lean_) * (1 - std::exp(-dt / 0.05));
        const double left = s.travel > 0 ? -feet_ : feet_;
        return {std::max(-1.0, std::min(1.0, lean_)), std::max(0.0, left), std::max(0.0, -left), twist};
    }

private:
    double feet_ = 0, lean_ = 0;
};

}  // namespace board
