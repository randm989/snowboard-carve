// Sideslipping: short steep steps with flat shelves between them.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout fallingLeaf() {
    Layout l;
    l.length = 260;
    l.pitch = {{0, 6}, {20, 6}, {40, 15}, {80, 15}, {95, 4}, {115, 4}, {135, 17}, {175, 17}, {190, 4}, {210, 4}, {260, 7}};
    l.half = 18.0;
    l.woods = 0.6;
    l.sections = {{0, "Get across", "Turn the board across the hill before it steepens."},
                  {30, "Sideslip", "Stand on the uphill edge. Ease it to slide, press it to slow."},
                  {120, "Falling leaf", "Look left, then right, and drift that way without letting the downhill edge touch."}};
    return l;
}

}  // namespace board::levels_
