// Flat boards on metal, and quiet landings. Boxes down the left, jumps down the right.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout park() {
    Layout l;
    l.length = 330;
    l.pitch = 10.0;
    l.box(45, -6, 9, 1.6, 0.3);
    l.box(105, -6, 9, 1.2, 0.35);
    l.box(165, -6, 12, 0.9, 0.4);
    l.box(230, -6, 9, 0.6, 0.4);
    l.jump(50, 6, 6, 0.5);
    l.jump(115, 6, 7, 0.8);
    l.jump(185, 6, 8, 1.1);
    l.jump(255, 6, 8, 1.1);
    l.sections = {{0, "Boxes left, jumps right", "Ride metal flat. Any edge slides out."}};
    return l;
}

}  // namespace board::levels_
