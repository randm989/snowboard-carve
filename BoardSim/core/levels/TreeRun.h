// Looking ahead: a track that riders have carved between the trees, one rider wide, with a bank round every bend.
// It ends in a dip and a small kicker back onto the open run.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout treeRun() {
    Layout l;
    l.length = 400;
    l.pitch = {{0, 7.5}, {40, 7}, {60, 5.5}, {300, 5.5}, {322, 8}, {375, 7}};  // gentle, for there is no room to brake
    l.snow = surfaces::powder;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}};
    // The bends come closer together on the way down, and the last stretch is straight at the kicker.
    l.line = {{36, 0}, {68, 2.2}, {99, -2.5}, {129, 2.6}, {158, -2.7}, {186, 2.7}, {213, -2.7}, {239, 2.6}, {264, -2.6}, {288, 2.5}, {311, -2.4}, {337, 0}};
    l.carved = {{26, 0}, {44, 1}};
    l.kicker = 340;
    l.half = {{30, 34}, {56, 3.4}, {300, 3.0}, {338, 5}, {352, 26}};
    l.woods = {{34, 0.2}, {60, 0.75}, {338, 0.8}, {356, 0.1}};
    l.patches = {{336, 460, -45, 45, surfaces::groomed}};
    // Trees the bends go round.
    for (int i = 1; i < 11; ++i) {
        const double at[] = {36, 68, 99, 129, 158, 186, 213, 239, 264, 288, 311};
        l.tree(at[i], l.line(at[i]) + (i % 2 ? -3.4 : 3.4));
    }
    l.sections = {{0, "Into the trees", "Find the packed track. It's one board wide."},
                  {60, "Let the banks turn you", "Look where the track goes next. Your feet will follow."},
                  {200, "Speeding up", "The corners come up faster now. Look two ahead."},
                  {305, "Back onto the run", "Stay straight and loose. A dip, then a little kicker."}};
    return l;
}

}  // namespace board::levels_
