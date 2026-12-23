// Looking ahead: soft snow and trees that close in.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout treeRun() {
    Layout l;
    l.length = 400;
    l.pitch = 12.0;
    l.half = 42.0;
    l.snow = surfaces::powder;
    l.chop = {{10, 0}, {30, 0.18}};
    l.glades = {{28, 0.25}, {160, 0.66}};
    l.rocks = 0.05;
    l.sections = {{0, "Look at the gaps", "Not at the trees."}, {160, "Tighter", "Decide two trees ahead."}};
    return l;
}

}  // namespace board::levels_
