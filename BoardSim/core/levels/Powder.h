// Soft landings, then sitting back: open snow that gets deeper, and then steeper, on the way down.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout powder() {
    Layout l;
    l.length = 610;
    l.pitch = {{0, 9}, {50, 13}, {220, 15}, {380, 17}, {490, 18}, {560, 13}, {610, 9}};
    l.half = 26.0;
    l.chop = {{30, 0}, {90, 0.07}, {550, 0.07}, {590, 0}};
    l.woods = {{0, 0.2}, {150, 0.35}, {610, 0.4}};
    // Packed at the start and the finish. Each patch lies over the last and lets a share of it through.
    const double wide = 80;
    l.patches = {{25, 590, -wide, wide, surfaces::medium, 1.0, 14}, {215, 580, -wide, wide, surfaces::deep, 0.45, 40}, {360, 570, -wide, wide, surfaces::deep, 0.70, 50}};
    // Lips to drop off, each a little higher, with a way past them on either side.
    // They are as soft as the snow round them, or a sunk board would jump up onto them.
    l.jump(80, 0, 6, 0.3, 7, surfaces::medium);
    l.jump(120, 6, 6, 0.45, 7, surfaces::medium);
    l.jump(165, -6, 7, 0.8, 7, surfaces::medium);
    l.mounds = {{290, -9, 14, 9, 0.7}, {325, 8, 14, 9, 0.7}, {435, -4, 16, 10, 0.9}, {495, 9, 16, 10, 0.8}};
    l.sections = {{0, "Soft landings", "Drop off the lips. The snow gives, then lifts you back up."},
                  {195, "Knee deep", "Sit back as it gets deep. Pull the left stick toward you, or hold S."},
                  {380, "Bottomless", "Feel for the nose going under. Too far back is a brake."}};
    return l;
}

}  // namespace board::levels_
