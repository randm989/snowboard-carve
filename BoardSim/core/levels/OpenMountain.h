// The whole mountain, open to explore. Its ground comes from Mountain.h; this only says where a
// ride down it starts and ends.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout openMountain() {
    Layout l;
    l.length = 5990;
    l.half = 40.0;
    l.sections = {{0, "Explore", "Leave the groomed snow anywhere. Look for worn snow leading into the trees."}};
    return l;
}

}  // namespace board::levels_
