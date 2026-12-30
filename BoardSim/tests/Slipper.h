// A careful rider: the board across the hill on its uphill edge, easing and pressing that edge for speed and pointing one end
// a little downhill to drift. `Hill` says where the middle of the run is, how steep it is there and what the snow is like, with x down the run.
#pragma once
#include "BoardSim.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace board {

template <class Hill> struct Slipper {
    const Hill& c;
    double side;             // 1 stands with the nose to the right and the right edge uphill, -1 the other way
    double pace, swing;      // m/s down the hill, and how far an end of the board may point downhill, rad
    double noise;
    size_t delay;            // steps between something happening and the rider answering it
    unsigned n;
    double mellow;           // degrees below which it lets one end of the board run
    std::deque<State> seen;
    Input in;
    double wobble[3] = {};
    static constexpr double step = 1.0 / 120, degree = 57.29578;
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }

    double middle(double x) const { if constexpr (requires { c.easiest(x); }) return c.easiest(x); else return c.trackCentre(x); }
    double random() { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; }

    static void thumb(double& at, double want, double perSecond) { at += clamp(want - at, -perSecond * step, perSecond * step); }

    // How far the nose points downhill from straight across, rad.
    double nose(const State& s) const { return std::atan2(s.heading.x, side * s.heading.y); }

    Input operator()(const State& now) {
        seen.push_back(now);
        if (seen.size() > delay) seen.pop_front();
        const State& s = seen.front();
        for (double& w : wobble) w += (-w / 0.4 + noise * random() * 18) * step;  // slow drift of hands and judgement

        // Where to be: the middle of the open snow a little further down.
        const double x = s.pos.x, down = s.vel.x, along = dot(s.vel, s.heading);
        const double off = middle(x + 8) - s.pos.y;
        const double bends = (middle(x + 9) - middle(x + 1)) / 8;  // m to the side for each one down
        const bool shelf = c.pitchAt(x + 1) < mellow;

        // Aim for a sideways speed, and point an end of the board downhill as far as it takes. Always
        // slower than the slide itself: if the board runs off along its length it is no longer sideslipping.
        const double fall = std::tan(c.pitchAt(x) / degree);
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

}  // namespace board
