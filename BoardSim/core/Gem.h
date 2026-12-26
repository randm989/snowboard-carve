// Something small that doesn't look like the rest of the game. A mission says where it is and how brightly it shines, and
// both hosts draw it by Look/real.hlsl. Standard C++17, no engine dependency.
#pragma once
#include "BoardSim.h"

namespace board {

struct Gem {
    Vec3 at;             // its middle
    bool shown = false;  // or it is there and out of sight, in a pocket
    double glow = 0;     // how strongly it shines, 0 to 1, shown or not
    double real = 0;     // how far round it the picture is no longer ink, m
};

}  // namespace board
