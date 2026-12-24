// Land that changes its shape. A strip of mountain hangs in the air, plain and straight. Then the way ahead stands up on
// end, comes over the top and rights itself in a long twist, and at last rolls up into a tube. Each move is slow and for
// good, and each time it is what gets ridden next.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout folding() {
    Layout l;
    l.length = 2180;
    l.pitch = {{0, 9}, {40, 11}, {2080, 11}, {2180, 7}};
    l.line = {{0, 0}, {80, 0}, {180, 8}, {290, -7}, {400, 0}, {620, 0}, {720, 8}, {830, -8}, {940, 0}, {1160, 0}, {1270, -8}, {1390, 8}, {1510, -6}, {1620, 0}, {2180, 0}};
    l.half = {{0, 17}, {120, 15}, {2080, 15}, {2180, 20}};
    l.flat = 8;
    l.bankLeft = l.bankRight = {{0, 0.3}, {1610, 0.3}, {1680, 0.05}, {2010, 0.05}, {2070, 0.3}};
    l.woods = {{0, 0.7}, {60, 0.9}, {1610, 0.8}, {1680, 0.45}, {2010, 0.45}, {2070, 0.8}, {2180, 0.5}};

    // The rest of the mountain stands up on end.
    Fold wall{80, 420};
    wall.rise = Curve::through({{420, 0}, {460, 9}, {500, 27}, {580, 72}, {620, 91}, {670, 100}});
    // It comes over the top, all the way back above where the ride began, and twists until its trees point up again.
    Fold over{620, 960};
    over.rise = Curve::through({{960, 0}, {1000, 8}, {1040, 25}, {1110, 58}, {1150, 73}, {1200, 80}});
    over.bank = Curve::through({{1180, 0}, {1240, 14}, {1320, 52}, {1440, 128}, {1520, 166}, {1580, 180}});
    // The sides come up until they meet overhead.
    Fold tube{1270, 1610};
    tube.curl = {{1620, 0}, {1760, 350}, {1950, 350}, {2080, 0}};
    l.folds = {wall, over, tube};

    for (double x : {80.0, 420.0, 620.0, 960.0, 1270.0, 1620.0}) l.gate(x);
    l.sections = {{0, "A quiet mountain", "Nice and mellow up here. Listen for it."},
                  {80, "It moves", "Keep riding. It'll be done moving by the time you get there."},
                  {420, "On end", "It rides like any other slope. Just don't look down."},
                  {960, "Over the top", "You're about to be upside down. Ride it like normal."},
                  {1180, "The twist", "Watch the snow, not the sky."},
                  {1620, "The tube", "Carve up the walls if you want, but don't get greedy."},
                  {2080, "Out again", "Easy now, you're through."}};
    return l;
}

}  // namespace board::levels_
