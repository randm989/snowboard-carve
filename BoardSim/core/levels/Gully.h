// Pressure: a natural half pipe that carries you from wall to wall.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout gully() {
    Layout l;
    l.length = 460;
    l.pitch = {{0, 7}, {40, 9}, {300, 10}, {460, 8}};
    l.line = {{0, 0}, {80, 10}, {170, -12}, {260, 12}, {350, -12}, {460, 0}};
    l.half = 11.0;
    l.bankLeft = l.bankRight = {{0, 0.2}, {60, 0.6}, {400, 0.75}, {460, 0.3}};
    l.woods = 0.7;
    l.sections = {{0, "Drop in", "Ride up the wall, turn at the top, let it bring you back."}};
    return l;
}

}  // namespace board::levels_
