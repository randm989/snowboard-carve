// Looking ahead: a packed track, one rider wide, that dodges from tree to tree. It is slow and it is tight. Only its
// bends are banked, small jumps wait on its straights, and it ends in a dip and a kicker back onto the open run.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout treeRun() {
    Layout l;
    l.length = 400;
    l.wild = {7, 0, 0, 9.9};
    l.pitch = {{0, 7.5}, {34, 6.8}, {60, 4.4}, {300, 4.4}, {322, 7.5}, {375, 7}};  // gentle: this is ridden slowly
    l.snow = surfaces::untouched;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}};
    // The bends come closer together and get tighter on the way down.
    l.line = l.treeRun(0.0, 44, 318, {{{60, 17}, {170, 14}, {280, 13}}, {{60, 0.075}, {170, 0.105}, {280, 0.112}}, 46, 2.3, 9}, l.hops);
    l.carved = {{26, 0}, {42, 1}};
    l.kicker = 340;
    l.half = {{28, 34}, {48, 2.6}, {318, 2.6}, {338, 5}, {352, 26}};
    l.woods = {{34, 0.2}, {52, 0.85}, {338, 0.85}, {356, 0.1}};
    l.patches = {{-60, 14, -60, 60, surfaces::groomed}, {336, 460, -45, 45, surfaces::groomed}};
    l.sections = {{0, "Into the trees", "Find the packed track. It's one board wide."},
                  {60, "Let the banks turn you", "Look where the track goes next. Your feet will follow."},
                  {200, "Speeding up", "The corners come up faster now. Look two ahead."},
                  {305, "Back onto the run", "Stay straight and loose. A dip, then a little kicker."}};
    return l;
}

}  // namespace board::levels_
