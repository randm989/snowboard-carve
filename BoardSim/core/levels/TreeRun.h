// Looking ahead: soft snow and a clearing that winds through trees and closes in.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout treeRun() {
    Layout l;
    l.length = 400;
    // Slow enough to read, in long soft steps.
    l.pitch = {{56, 12}, {80, 6}, {115, 8}, {150, 6}, {190, 8}, {225, 6}, {265, 8.5}, {300, 6}, {340, 8}, {375, 6.2}};
    l.snow = surfaces::powder;
    l.chop = {{10, 0}, {30, 0.18}, {56, 0.18}, {80, 0.07}};
    l.line = {{56, 0}, {95, 7}, {145, -7}, {195, 8}, {240, -6}, {280, 8}, {318, -5}, {355, 6}, {390, 0}};
    l.half = {{56, 42}, {105, 11}, {190, 10}, {260, 7}, {350, 7}, {385, 14}};
    l.glades = {{28, 0.25}, {56, 0.295}, {80, 0.12}, {190, 0.12}, {260, 0.18}, {350, 0.18}, {380, 0.05}};
    l.woods = {{60, 0.3}, {120, 0.4}, {200, 0.5}, {260, 0.75}, {350, 0.75}, {390, 0.3}};
    l.rocks = {{56, 0.05}, {80, 0.03}};
    // Pillows, one to a bend.
    l.mounds = {{120, 1, 10, 5, 0.4}, {170, 1, 10, 5, 0.4}, {218, 1, 10, 5, 0.35}, {261, 1, 10, 5, 0.45}, {338, 1, 10, 5, 0.4}};
    l.tree(318, 8.2);  // stands across the last straight way down
    l.sections = {{0, "Look at the gaps", "Not at the trees."},
                  {80, "Follow the clearing", "Look where it bends next. Your feet will follow."},
                  {225, "Tighter", "Decide two trees ahead."},
                  {360, "Out of the trees", "Stay loose until the trees stop."}};
    return l;
}

}  // namespace board::levels_
