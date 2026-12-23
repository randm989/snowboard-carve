// Controlled skids: pitches too steep to point the board down.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout wall() {
    Layout l;
    l.length = 420;
    l.pitch = {{0, 8}, {30, 10}, {60, 20}, {140, 20}, {165, 8}, {195, 8}, {225, 24}, {310, 24}, {345, 10}, {420, 8}};
    l.half = 24.0;
    l.woods = 0.6;
    l.sections = {{0, "The lip", "Slow down before it drops away."},
                  {50, "Skid it", "Finish every turn across the hill and scrub."},
                  {200, "Steeper", "Short turns. Never let the board point down for long."}};
    return l;
}

}  // namespace board::levels_
