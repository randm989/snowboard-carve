// Something small that doesn't look like the rest of the game. A mission says where it is and how brightly
// it shines, and both hosts draw it by Look/real.hlsl. Standard C++17, no engine dependency.
#pragma once
#include "BoardSim.h"
#include <cmath>

namespace board {

struct Gem {
    Vec3 at;             // its middle
    bool shown = false;  // or it is there and out of sight, in a pocket
    double glow = 0;     // how strongly it shines, 0 to 1, shown or not. The stone itself is never ink
    double hum = 0;      // how clearly whoever carries it hears it, 0 to 1 (Ambience.h)
    double turned = 0;   // about the vertical
    double held = 0;     // how far it has come into the player's hand, 0 to 1. `at` is where it was. See carried() in Cabin.h

    static constexpr double wide = 0.055;  // m from its middle to its rim, as in real.hlsl
};

// Where it was found. A course has a place for one, and only a mission opens it.
struct Cabin {
    bool there = false;
    Vec3 at;             // the middle of its floor
    double yaw = 0;      // the way its door looks, about the vertical from downhill toward the right
    // The mission changes these.
    bool inside = false; // the picture is in the room, so the walls are drawn from within and the outside is not
    bool boards = false; // everybody's boards stand in the snow beside the door
    double real = 0;     // how far round the top of the stand the picture is no longer ink, m

    static constexpr double deep = 5.4, wide = 5.0, high = 2.2, ridge = 3.3, stand = 1.0;  // m: the room, and how tall the stand is
    static constexpr double standAt = -1.0;  // along the way the door looks
    // From the room's own axes, x out of the door and y to its right as one leaves, to the hill's.
    Vec3 out(const Vec3& p) const { return {at.x + p.x * std::cos(yaw) - p.y * std::sin(yaw), at.y + p.x * std::sin(yaw) + p.y * std::cos(yaw), at.z + p.z}; }
    Vec3 top() const { return out({standAt, 0, stand}); }
    Vec3 rests() const { return out({standAt, 0, stand - 0.006}); }  // the gem, its tip down in the bowl
};

}  // namespace board
