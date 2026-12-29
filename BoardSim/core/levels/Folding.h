// Land that changes its shape. A mountain among other mountains, plain and quiet. Then the way ahead stands up on end with
// everything on it, comes over the top until it hangs low overhead with people riding on it, and at last its sides close.
// Each move is slow and for good, and each time it is what gets ridden next.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout folding() {
    Layout l;
    l.length = 2420;
    l.pitch = {{0, 9}, {40, 11}, {2320, 11}, {2420, 7}};
    // The turns get wider and quicker with every fold. They stop where the land bends over, or it would bend across them.
    l.line = {{0, 0}, {80, 0}, {170, 8}, {265, -8}, {360, 8}, {440, 0}, {600, 0}, {690, 11}, {780, -11}, {870, 12}, {960, -12}, {1050, 11}, {1130, 0}, {1430, 0},
              {1510, -12}, {1590, 12}, {1670, -12}, {1750, 12}, {1830, -10}, {1900, 0}, {2300, 0}, {2420, 0}};
    l.half = {{0, 17}, {110, 13}, {560, 13}, {660, 12}, {1100, 12}, {1160, 14}, {1420, 14}, {1500, 12}, {1840, 12}, {1890, 15}, {2320, 15}, {2420, 20}};
    l.flat = {{0, 8}, {560, 7}, {660, 5}, {1840, 5}, {1890, 8}};
    l.bankLeft = l.bankRight = {{0, 0.18}, {600, 0.18}, {680, 0.24}, {1870, 0.24}, {1930, 0.05}, {2210, 0.05}, {2290, 0.3}};
    l.woods = {{0, 0.7}, {60, 0.9}, {1870, 0.8}, {1940, 0.45}, {2210, 0.45}, {2290, 0.8}, {2420, 0.5}};

    // The rest of the mountain stands up on end.
    Fold wall{80, 420};
    wall.rise = Curve::through({{420, 0}, {460, 9}, {500, 27}, {580, 72}, {620, 91}, {670, 100}});
    // It folds back over the rider, a little further than flat, and levels out low above the way they came. From there on
    // each side of the fold is the other's ceiling.
    Fold ceiling{640, 1090};
    ceiling.rise = Curve::through({{1230, 0}, {1255, 12}, {1380, 180}, {1405, 201}, {1546, 201}, {1590, 180}});
    ceiling.view = {{760, 0}, {960, 16}, {1200, 16}, {1260, 4}, {1380, 4}, {1480, 16}, {1800, 16}, {1940, 0}};
    // The sides come up and close.
    Fold canyon{1540, 1860};
    canyon.curl = {{1880, 0}, {2010, 190}, {2180, 190}, {2310, 0}};
    canyon.rights = true;
    l.folds = {wall, ceiling, canyon};

    for (double x : {80.0, 420.0, 640.0, 1230.0, 1540.0, 1880.0}) l.gate(x);
    l.sections = {{0, "A quiet mountain", "Nice and mellow up here. Listen for it."},
                  {80, "It moves", "Keep riding. It'll be done moving by the time you get there."},
                  {420, "On end", "It rides like any other slope. Just don't look down."},
                  {900, "Company", "Look up. Those people are riding too."},
                  {1230, "Over the top", "Your turn. Ride it like normal and you'll stick."},
                  {1590, "The other side", "That's where you just were, up there."},
                  {1880, "It closes", "Carve up the walls if you want, but don't get greedy."},
                  {2310, "Out again", "Easy now, you're through."}};
    return l;
}

}  // namespace board::levels_
