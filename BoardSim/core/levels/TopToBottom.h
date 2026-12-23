// Everything at once, from the summit to the lodge.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout topToBottom() {
    Layout l;
    l.length = 1100;
    l.pitch = {{0, 7}, {80, 10}, {260, 12}, {320, 18}, {400, 18}, {440, 6}, {600, 5}, {660, 10}, {860, 11}, {920, 8}, {1100, 7}};
    l.line = {{0, 0}, {90, 10}, {180, -12}, {270, 8}, {420, 0}, {500, 14}, {590, -12}, {690, 10}, {780, -12}, {870, 10}, {980, 0}};
    l.half = {{0, 20}, {400, 20}, {450, 5.5}, {600, 5.5}, {660, 11}, {860, 11}, {920, 30}};
    l.bankLeft = l.bankRight = {{0, 0.15}, {400, 0.1}, {450, 0.4}, {600, 0.4}, {660, 0.65}, {860, 0.65}, {920, 0}};
    l.woods = {{0, 0.3}, {400, 0.6}, {450, 0.9}, {900, 0.7}, {1000, 0.3}};
    l.sections = {{0, "Summit", "Long carves while it is wide."}, {290, "The wall", "Skid, finish, repeat."},
                  {430, "Cat track", "Quiet feet."}, {640, "Gully", "Wall to wall."}, {900, "Home", "Bring it down slowly."}};
    return l;
}

}  // namespace board::levels_
