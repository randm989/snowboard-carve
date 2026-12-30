// Land that changes its shape. A mountain among other mountains, plain and quiet. Then the way ahead stands up on end with
// everything on it, comes over the top until it hangs low overhead with people riding on it, rolls right side up again, and at last its sides close.
// Each move is slow and for good, and each time it is what gets ridden next. What has folded is also where the choices are: the slope that stands
// up shows every way at once, the ceiling has a hole in it, and the sides of the canyon are the way past the gaps in its floor.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout folding() {
    Layout l;
    l.length = 2620;
    // Steeper just past each gap, so that what is flown over it lands downhill.
    l.pitch = {{0, 9}, {40, 11}, {440, 11}, {560, 12}, {752, 12}, {764, 22}, {782, 21}, {812, 9.5}, {870, 11.5}, {928, 12}, {940, 23}, {960, 21}, {992, 9}, {1050, 11}, {1435, 11}, {1460, 8}, {1486, 9.5},
               {1500, 20}, {1514, 18}, {1540, 7}, {1585, 7.5}, {1615, 11}, {2130, 11}, {2196, 12}, {2210, 16}, {2226, 15}, {2256, 10}, {2310, 12}, {2324, 16}, {2342, 15}, {2372, 10}, {2430, 11}, {2520, 11}, {2620, 7}};
    // The run itself goes straight at whatever stands in its way. The turns are beside it, and where the land bends or rolls over it lies
    // straight too, or it would bend across the turns.
    l.line = {{0, 0}, {80, 0}, {170, 8}, {265, -8}, {360, 8}, {440, 0}, {1830, 0}, {1900, -12}, {1980, 12}, {2050, -8}, {2110, 0}, {2620, 0}};
    l.half = {{0, 17}, {110, 13}, {500, 13}, {530, 14}, {565, 13}, {600, 6}, {1040, 6}, {1100, 15}, {1420, 14}, {1452, 13}, {1482, 6}, {1530, 6}, {1575, 13}, {1830, 13}, {1890, 11}, {2040, 11}, {2100, 14}, {2140, 13},
              {2170, 4.5}, {2370, 4.5}, {2430, 14}, {2520, 15}, {2620, 20}};
    l.flat = {{0, 8}, {545, 8}, {600, 4}, {1040, 4}, {1100, 8}, {1452, 8}, {1482, 4}, {1530, 4}, {1575, 8}, {1890, 5}, {2040, 5}, {2100, 8}, {2175, 4}, {2370, 4}, {2430, 8}};
    l.bankLeft = l.bankRight = {{0, 0.18}, {520, 0.18}, {560, 0.08}, {600, 0.2}, {1040, 0.2}, {1100, 0.1}, {1420, 0.15}, {1580, 0.15}, {1640, 0.1}, {1810, 0.1}, {1870, 0.24}, {2070, 0.24}, {2130, 0.05}, {2410, 0.05}, {2490, 0.3}};
    l.woods = {{0, 0.7}, {60, 0.9}, {2070, 0.8}, {2140, 0.45}, {2410, 0.45}, {2490, 0.8}, {2620, 0.5}};

    // On end: the slope stands up ahead like a map, and all three ways up it can be read from the foot of it. Straight over two gaps, a tight
    // weave on the left, or wide and easy on the right, with time to look up at what is folding over.
    l.ways.push_back({"weave", "The Weave", "Narrow, and all quick turns. No gaps.", 500, 1110, {{500, -5}, {545, -14}, {595, -26}, {690, -35}, {760, -26}, {830, -34}, {900, -25}, {970, -33}, {1035, -24}, {1075, -13}, {1110, -5}}, {{500, 7}, {600, 8}, {1040, 8}, {1110, 9}}});
    l.ways.push_back({"long-side", "The Long Side", "Wide and easy. Take a look around.", 500, 1110, {{500, 5}, {545, 15}, {595, 28}, {740, 46}, {860, 38}, {960, 48}, {1050, 25}, {1110, 6}}, {{500, 7}, {600, 11}, {1040, 11}, {1110, 9}}});
    // On the ceiling: a hole in it, with where they came from a long way below. Or around it.
    l.ways.push_back({"past-the-hole", "Past the Hole", "Tight, but there's snow all the way.", 1405, 1605, {{1405, 5}, {1455, 15}, {1500, 19}, {1545, 15}, {1605, 4}}, {{1405, 7}, {1460, 6}, {1500, 4.5}, {1540, 5}, {1605, 8}}});
    // In the canyon the floor has two gaps in it, and the sides are coming up: the way around is on the wall.
    l.ways.push_back({"the-wall", "The Wall", "Up the side and hold your edge. No gaps.", 2095, 2440, {{2095, -4}, {2145, -14}, {2190, -17}, {2330, -17}, {2385, -13}, {2440, -4}}, {{2095, 8}, {2150, 11.5}, {2370, 11.5}, {2440, 8}}});

    // What parts the three ways up has to show from far below, so at its foot stand a rock and a thick stand of firs on either side of the middle.
    for (int side : {-1, 1}) {
        l.boulder(583, side * 13.2, 1.7);
        for (int i = 0; i < 12; ++i) for (int j = 0; j < 3; ++j) l.tree(588 + 4.2 * i + 1.3 * (j % 2), side * (10.2 + 3 * j) + 0.5 * std::sin(2.1 * i + j));
    }

    // The gaps, each as wide as the run is there.
    const Rise leap{10.5, 1.45, 0.5, 0.45, 3};
    for (auto [x, gap] : {std::pair{756.0, 4.4}, {932.0, 6.2}, {1492.0, 4.8}, {2200.0, 4.8}, {2314.0, 5.6}}) {
        l.flowJump(x, 0, x > 2000 ? 9 : 12, leap);
        for (double back : {32.0, 24.0, 16.0, 8.0}) for (double side : {-1.0, 1.0}) l.poles.push_back({x - back, side * (6.4 + 0.06 * back)});  // a lip is one thin line from here, so poles lead up to it
        l.notches.push_back({x, gap, 14, x > 2000 ? 1.0 : 2.5});
    }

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
    canyon.curl = {{2080, 0}, {2210, 165}, {2380, 165}, {2510, 0}};
    l.folds = {wall, ceiling, over, canyon};

    // On the slope that stands on end each way has its own things: a line of lips between the gaps, each bigger than the last with room beside it,
    // and long humps to carve round on the easy side. After the canyon three jumps in a row on the left, to finish on.
    for (int k = 0; k < 3; ++k) {
        l.bits.push_back({Bit::Lip, 826.0 + 21 * k, 3.9, 0.45 + 0.12 * k, 1.5});
        l.bits.push_back({Bit::Lip, 1000.0 + 21 * k, -3.9, 0.5 + 0.12 * k, 1.5});
        l.flowJump(2468 + 38 * k, -6.5, 9, {6, 0.5 + 0.18 * k, 0.35, 0.3, 2});
    }
    const Curve& easy = l.ways[1].line;
    for (int k = 0; k < 4; ++k) { const double x = 655 + 74 * k; l.bits.push_back({Bit::Hump, x, easy(x) + (k % 2 ? 4.5 : -4.5), 0.6 + 0.1 * k, 3.2, std::atan((easy(x + 2) - easy(x - 2)) / 4)}); }

    // Balloon day. They stand straight off the snow wherever it goes, sideways on the slope and head down from the ceiling, so the eye knows at once
    // which way is up over there. Clear of every way, and lower where other land hangs close above.
    const struct { double x, off, up, size; } balloons[] = {{118, -31, 0.4, 0.62}, {232, 33, 5, 0.7}, {345, -36, 0.4, 0.8}, {612, -56, 2, 0.8}, {668, 74, 6, 0.9}, {742, -60, 9, 0.9}, {815, 72, 1, 0.7}, {905, -58, 3, 0.8}, {985, 78, 8, 0.9},
                                                            {1190, -34, 0.4, 0.5}, {1330, 36, 0.4, 0.5}, {1462, -30, 0.4, 0.5}, {1590, 34, 0.4, 0.5}, {1880, 37, 5, 0.7}, {1985, -36, 0.4, 0.8}, {2478, 34, 0.4, 0.7}, {2560, -33, 6, 0.8}};
    for (const auto& b : balloons) l.sights.push_back({Sight::Balloon, b.x, b.off - l.line(b.x), 0.7 * b.x, b.size, b.up});

    // Small things to play with where the land lies still: on the way to the first fold, and after the roll, before the canyon.
    l.breakUp(100, 420, 60, 4);
    l.breakUp(1840, 2070, 60, 9);
    for (double x : {80.0, 420.0, 640.0, 1230.0, 1600.0, 1810.0, 2080.0}) l.gate(x);
    l.sections = {{0, "Balloon day", "Nice and mellow up here. Listen for it."},
                  {80, "It moves", "Keep riding. It'll be done moving by the time you get there."},
                  {420, "On end", "Three ways up ahead. Straight over the gaps, weave on the left, easy on the right."},
                  {900, "Company", "Look up. Those people are riding too, and that's the right way up for them."},
                  {1230, "Over the top", "Your turn. Ride it like normal and you'll stick."},
                  {1420, "The other side", "There's a hole in the ceiling. Jump it, or keep right."},
                  {1600, "Right side up", "It rolls over. Go straight and let it carry you."},
                  {2080, "It closes", "Two gaps on the floor. Jump them, or carve up the left wall and around."},
                  {2440, "Out again", "You're through. Three more jumps on the left, if you want them."}};
    return l;
}

}  // namespace board::levels_
