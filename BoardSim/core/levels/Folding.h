// Land that changes its shape. A mountain among other mountains, plain and quiet. Then the way ahead stands up on end with
// everything on it, comes over the top until it hangs low overhead with people riding on it, rolls right side up again, and at last its sides close.
// Each move is slow and for good, and each time it is what gets ridden next.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout folding() {
    Layout l;
    l.length = 2620;
    l.pitch = {{0, 9}, {40, 11}, {2520, 11}, {2620, 7}};
    // The turns get wider and quicker with every fold. They stop where the land bends or rolls over, or it would bend across them.
    l.line = {{0, 0}, {80, 0}, {170, 8}, {265, -8}, {360, 8}, {440, 0}, {600, 0}, {690, 11}, {780, -11}, {870, 12}, {960, -12}, {1050, 11}, {1130, 0}, {1430, 0},
              {1500, -9}, {1570, 8}, {1630, 0}, {1830, 0}, {1900, -12}, {1980, 12}, {2050, -10}, {2110, 0}, {2500, 0}, {2620, 0}};
    l.half = {{0, 17}, {110, 13}, {560, 13}, {660, 12}, {1100, 12}, {1160, 14}, {1420, 14}, {1500, 12}, {2040, 12}, {2090, 15}, {2520, 15}, {2620, 20}};
    l.flat = {{0, 8}, {560, 7}, {660, 5}, {2040, 5}, {2090, 8}};
    l.bankLeft = l.bankRight = {{0, 0.18}, {600, 0.18}, {680, 0.24}, {1580, 0.24}, {1640, 0.1}, {1810, 0.1}, {1870, 0.24}, {2070, 0.24}, {2130, 0.05}, {2410, 0.05}, {2490, 0.3}};
    l.woods = {{0, 0.7}, {60, 0.9}, {2070, 0.8}, {2140, 0.45}, {2410, 0.45}, {2490, 0.8}, {2620, 0.5}};

    // The rest of the mountain stands up on end.
    Fold wall{80, 420};
    wall.rise = Curve::through({{420, 0}, {460, 9}, {500, 27}, {580, 72}, {620, 91}, {670, 100}});
    // It folds back over the rider, a little further than flat, and levels out low above the way they came. From there on
    // each side of the fold is the other's ceiling.
    Fold ceiling{640, 1090};
    ceiling.rise = Curve::through({{1230, 0}, {1255, 12}, {1380, 180}, {1405, 201}, {1546, 201}, {1590, 180}, {1610, 172}, {1640, 171}, {1770, 151}, {1800, 150}});
    ceiling.view = {{760, 0}, {960, 16}, {1200, 16}, {1260, 4}, {1380, 4}, {1480, 16}, {1620, 16}, {1720, 0}};
    // Further along, the ceiling rolls over on its way, and bends off as it does, or its own downhill would take it through what lies below. That puts the way they came under their own snow, where it can go.
    Fold over{1235, 1450};
    over.bank = Curve::through({{1610, 0}, {1640, 8}, {1770, 172}, {1800, 180}});
    over.rights = true;
    l.straight = {{1200, 700}, {1850, 1800}};
    // The sides come up and close.
    Fold canyon{1810, 2060};
    canyon.curl = {{2080, 0}, {2210, 190}, {2380, 190}, {2510, 0}};
    l.folds = {wall, ceiling, over, canyon};

    for (double x : {80.0, 420.0, 640.0, 1230.0, 1600.0, 1810.0, 2080.0}) l.gate(x);
    l.sections = {{0, "A quiet mountain", "Nice and mellow up here. Listen for it."},
                  {80, "It moves", "Keep riding. It'll be done moving by the time you get there."},
                  {420, "On end", "It rides like any other slope. Just don't look down."},
                  {900, "Company", "Look up. Those people are riding too."},
                  {1230, "Over the top", "Your turn. Ride it like normal and you'll stick."},
                  {1430, "The other side", "That's where you just were, up there."},
                  {1600, "Right side up", "It rolls over. Go straight and let it carry you."},
                  {2080, "It closes", "Carve up the walls if you want, but don't get greedy."},
                  {2510, "Out again", "Easy now, you're through."}};
    return l;
}

}  // namespace board::levels_
