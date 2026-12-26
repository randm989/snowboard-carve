// Soft landings, then sitting back: snow that gets deeper, and then steeper, on the way down.
// Where it turns deep, trees stand across the straight way down and the line bends round them, so
// a rider who only points the board downhill ends up among them. Below is open snow to float in.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout powder() {
    Layout l;
    l.length = 610;
    l.pitch = {{0, 9}, {50, 13}, {220, 15}, {380, 17}, {490, 18}, {560, 13}, {610, 9}};
    l.line = {{0, 0}, {165, 0}, {246, 13}, {315, 0}};
    l.half = {{0, 15}, {165, 15}, {240, 10.5}, {300, 15}, {350, 26}};
    // A grove on the inside of the bend, spread out so that its tree wells do not run together. The
    // middle of the hill is clear again by 300 m, where the lesson on deep snow starts.
    for (int i = 0; i < 14; ++i) l.tree(242 + 7 * (i % 3), 1 - 1.6 * i);
    l.chop = {{30, 0}, {90, 0.07}, {550, 0.07}, {590, 0}};
    l.woods = {{0, 0.2}, {150, 0.35}, {610, 0.4}};
    // Packed at the start and the finish. Each patch lies over the last and lets a share of it through.
    const double wide = 80;
    l.patches = {{25, 590, -wide, wide, surfaces::medium, 1.0, 14}, {215, 580, -wide, wide, surfaces::deep, 0.45, 40}, {360, 570, -wide, wide, surfaces::deep, 0.70, 50}};
    // Lips to drop off, each a little higher, with a way past them on either side. The line runs over all three.
    // They are as soft as the snow round them, or a sunk board would jump up onto them.
    l.jump(80, 0, 6, 0.3, 7, surfaces::medium);
    l.jump(120, 3, 6, 0.45, 9, surfaces::medium);
    l.jump(165, 0, 7, 0.8, 9, surfaces::medium);
    l.mounds = {{290, -9, 14, 9, 0.7}, {325, 8, 14, 9, 0.7}, {435, -4, 16, 10, 0.9}, {495, 9, 16, 10, 0.8}};
    l.sections = {{0, "Soft landings", "Drop off the lips. The snow gives, then lifts you back up."},
                  {195, "Knee deep", "Go around the trees, then sit back. Pull the left stick toward you, or hold S.", "Go around the trees, stay back, and keep your speed up."},
                  {380, "Bottomless", "Feel for the nose dipping under. Too far back just scrubs speed."}};
    l.wander({{0, 0}, {180, 0}, {300, -56}, {450, -56}, {610, 50}});
    return l;
}

}  // namespace board::levels_
