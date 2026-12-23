// Which unfound place on the open mountain draws the eye just now, and how strongly. Look/ink.hlsl
// paints it as light standing behind the trees where it is. Shared by the browser page and Unreal.
// It reads the ride and never changes it.
#pragma once
#include "Places.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace board {

class Beckon {
public:
    struct Tuning {
        double from = 130, full = 55;   // m: it starts at the first distance and is strongest at the second
        double rise = 1.6, fall = 0.9;  // s to come and to go
    } tune;

    Vec3 at{};            // its middle
    double radius = 1;    // m
    double strength = 0;  // 0 to 1, for the painter

    void reset() { now_ = -1; level_ = strength = 0; }

    void update(const std::vector<Place>& places, const Vec3& rider, const Vec3& velocity, double dt) {
        const bool jumped = std::hypot(rider.x - was_.x, rider.y - was_.y) > 20;  // the ride began again somewhere else
        was_ = rider;
        if (jumped || now_ >= int(places.size())) reset();
        if (jumped) heading_ = {1, 0, 0};
        if (std::hypot(velocity.x, velocity.y) > 1) heading_ = velocity;  // a stopped rider still faces the same way
        int best = -1;
        double most = 0;
        for (int i = 0; i < int(places.size()); ++i) {
            const double p = calls(places[size_t(i)], rider) * (i == now_ ? 1.5 : 1);  // rather stay with one than flick between two
            if (p > most) { most = p; best = i; }
        }
        // One at a time: the old one goes before the next comes.
        if (best != now_ && level_ < 0.02) { now_ = best; level_ = 0; }
        const double want = now_ >= 0 && best == now_ ? calls(places[size_t(now_)], rider) : 0;
        level_ += (want - level_) * (1 - std::exp(-dt / (want > level_ ? tune.rise : tune.fall)));
        if (now_ >= 0) {
            const Place& p = places[size_t(now_)];
            at = {p.x, p.y, p.z};
            // Never so small on the screen that it reads as a lamp.
            radius = std::max(std::max(6.0, std::min(14.0, p.radius)), 0.11 * std::hypot(p.x - rider.x, p.y - rider.y));
        }
        strength = level_ < 0.02 ? 0 : level_;
    }

    int current() const { return now_; }  // which place, or -1

private:
    int now_ = -1;
    double level_ = 0;
    Vec3 was_{}, heading_{1, 0, 0};

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

    // Within reach and in view: nothing behind the rider calls.
    double calls(const Place& p, const Vec3& rider) const {
        const double dx = p.x - rider.x, dy = p.y - rider.y, away = std::hypot(dx, dy), level = std::hypot(heading_.x, heading_.y);
        if (p.found || away > tune.from) return 0;
        const double ahead = away < 1 ? 1 : (dx * heading_.x + dy * heading_.y) / (away * level);
        return (0.6 + 0.4 * p.pull) * ease((tune.from - away) / (tune.from - tune.full)) * ease((ahead - 0.1) / 0.6);
    }
};

}  // namespace board
