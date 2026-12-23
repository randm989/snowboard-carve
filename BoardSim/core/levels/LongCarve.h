// Linked carves on a wide run whose sides roll up to meet every turn.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout longCarve() {
    Layout l;
    l.length = 560;
    l.pitch = {{0, 8}, {40, 10}, {200, 10}, {260, 12}, {420, 12}, {500, 9}, {560, 7}};
    l.line = {{0, 0}, {60, 8}, {130, -10}, {200, 12}, {280, -14}, {360, 14}, {440, -12}, {510, 8}, {560, 0}};
    l.half = 20.0;
    l.bankLeft = l.bankRight = 0.22;
    l.woods = 0.5;
    l.sections = {{0, "Wide open", "One long turn at a time. Lean first, then let the edge follow."},
                  {200, "Faster", "The same edge pulls harder at speed, so lean further."}};
    return l;
}

}  // namespace board::levels_
