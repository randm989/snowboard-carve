// Everything at once, from the summit to the lodge.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout topToBottom() {
    Layout l;
    l.length = 1100;
    l.pitch = {{0, 7}, {80, 10}, {260, 12}, {310, 18}, {380, 18}, {420, 4}, {480, 3}, {520, 5}, {620, 5}, {680, 10}, {860, 11}, {920, 8}, {1100, 7}};
    l.line = {{0, 0}, {90, 10}, {180, -12}, {270, 8}, {440, 0}, {530, 10}, {610, -10}, {690, 10}, {780, -12}, {870, 10}, {980, 0}};
    l.half = {{0, 20}, {400, 20}, {520, 6}, {620, 6}, {690, 11}, {860, 11}, {920, 30}};
    l.bankLeft = l.bankRight = {{0, 0.15}, {420, 0.1}, {530, 0.35}, {620, 0.35}, {690, 0.6}, {860, 0.6}, {920, 0}};
    l.woods = {{0, 0.3}, {400, 0.6}, {450, 0.9}, {900, 0.7}, {1000, 0.3}};
    l.sections = {{0, "Summit", "Long carves while it is wide."}, {290, "The wall", "Skid, finish, repeat."},
                  {470, "Cat track", "Quiet feet."}, {640, "Gully", "Wall to wall."}, {900, "Home", "Bring it down slowly."}};
    return l;
}

}  // namespace board::levels_
