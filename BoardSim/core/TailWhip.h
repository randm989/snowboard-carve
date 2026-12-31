// TailWhip: quick turns on the front foot. Standard C++17, no engine dependency.
//
// Josh, 2026-12-30: "leaning on the front foot, and then lifting the back foot and planting it from side to side for
// quickly switching from heel side to toe side while scrubbing speed."
//
// With the weight on the front foot, from either stick, the twist stick says where the tail is to come down: to the side
// it points, straight behind with the stick up. The rider picks the back foot up, carries the tail there no faster than
// a leg does, stops it and sets it down. A flick of the thumb is no harder a swing than a slow roll of it.
//
// It only moves what a rider has, the twist and the back foot (Input::lifts). What a lifted tail does is in BoardSim.h.
#pragma once
#include "SideHold.h"
#include "StickLean.h"

namespace board {

class TailWhip {
public:
    static constexpr double lands = 1.1;   // how far across the path the board comes down at most with the body forward, rad: enough to scrub, and still on the way
    static constexpr double swings = 5.0;  // as fast as the leg carries the tail, rad/s in the ride's own time

    void reset() { end_ = 0; }
    bool on() const { return end_ != 0; }
    double off() const { return off_; }  // how far the board still has to turn, rad, positive right

    // `twist` and `press` are the feet's stick, right and up, and `fore` the lean stick up.
    void follow(double twist, double press, double fore, const State& s, const Vec3& path, double pace) {
        const double front = std::max(press, fore);
        if (s.fall != Fall::None || s.airborne || s.walks() || s.coil > 0 || length(s.vel) / pace < 2 || press < -0.2) { reset(); return; }
        if (!end_) {
            if (front < 0.4 || std::fabs(twist) < 0.25) return;
            end_ = s.travel;
        }
        off_ = place(twist, press, fore) - SideHold::angle(s, path, end_);
        // Down, with nothing asked of the front foot any more, it is an ordinary slide or an ordinary carve again.
        if (front < 0.3 && (std::fabs(off_) < 0.2 || std::fabs(twist) < 0.1)) reset();
    }

    void move(Input& in, const State& s, const Tuning& tune) const {
        const double turns = s.yawRate / tune.pace, want = clamp(8 * (off_ - 0.05 * turns), swings);
        in.lifts = std::min(1.0, std::max(0.0, (std::fabs(off_) - 0.15) / 0.25));
        in.feet = std::max(in.feet, in.lifts);
        in.twist = clamp(want / (tune.twistRate * (1 + tune.tailFlick)) + 0.25 * (want - turns), 1);
    }

    // How far across the stick asks for, to the right, rad. It goes with where the stick points, all the way round from one side
    // over the top to the other, and at the side it is what SideHold keeps. So a scrub rolled over into the other one is one
    // smooth turn, with no part of the way where the board waits or has to catch up (Josh, 2026-12-31).
    static double place(double twist, double press, double fore) {
        const double side = StickLean::sideOf({twist, press}), up = std::max(press > 0 ? 0.185 + 0.815 * press : 0, std::sqrt(std::max(0.0, 1 - side * side))), leant = std::max(0.0, std::min(1.0, (fore - 0.2) / 0.3));
        return clamp(SideHold::most * side / std::hypot(side, up), SideHold::most - (SideHold::most - lands) * leant);
    }

private:
    int end_ = 0;  // the one that led when it began
    double off_ = 0;
    static double clamp(double v, double most) { return std::max(-most, std::min(most, v)); }
};

}  // namespace board
