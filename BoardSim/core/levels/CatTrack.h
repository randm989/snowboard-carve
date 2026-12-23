// Quiet feet: a narrow, almost flat road where a lazy edge catches.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout catTrack() {
    Layout l;
    l.length = 420;
    l.pitch = {{0, 7}, {30, 5}, {200, 4.5}, {300, 6}, {420, 5}};
    l.line = {{0, 0}, {70, 14}, {150, -12}, {230, 16}, {320, -10}, {420, 0}};
    l.half = 5.0;
    l.flat = 3.0;
    l.bankLeft = 0.5;
    l.bankRight = 0.3;
    l.woods = 0.9;
    l.sections = {{0, "Quiet feet", "Hardly any edge. Tiny corrections, early."},
                  {200, "Hold the edge", "The road leans. Stay on the uphill edge the whole way."}};
    return l;
}

}  // namespace board::levels_
