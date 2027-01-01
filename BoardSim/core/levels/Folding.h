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
    l.pitch = {{0, 23}, {32, 24}, {62, 12}, {90, 11}, {440, 11}, {560, 12}, {736, 12}, {748, 22}, {766, 21}, {796, 9.5}, {870, 11.5}, {928, 12}, {940, 23}, {960, 21}, {992, 9}, {1050, 11}, {1435, 11}, {1460, 8}, {1486, 9.5},
               {1500, 20}, {1514, 18}, {1540, 7}, {1585, 7.5}, {1615, 11}, {2130, 11}, {2196, 12}, {2208, 20}, {2224, 19}, {2254, 8.5}, {2310, 12}, {2322, 20}, {2338, 19}, {2372, 10}, {2430, 11}, {2520, 11}, {2620, 7}};
    // On the slope that stands on end it swings with the ways beside it. Where the land bends or rolls over it lies straight, or that would bend across the turns.
    // The land folds about this, which lies straight where it bends, rolls and closes. The run itself winds over it, further to each side than it is wide, so that nobody gets down without turning.
    l.spine = {{0, 0}, {80, 0}, {165, 12}, {255, -12}, {345, 11}, {425, 0}, {590, 0}, {665, -10}, {740, 10}, {845, 0}, {932, -7}, {1005, 0}, {1095, 0}, {1830, 0}, {1900, -13}, {1980, 13}, {2050, -8}, {2110, 0}, {2620, 0}};
    l.line = {{0, 0}, {45, 0}, {108, 14}, {196, -16}, {270, 11}, {340, -12}, {432, 14}, {510, -5}, {590, 0}, {665, -10}, {740, 10}, {845, 4}, {932, -7}, {1005, 2}, {1045, 4.5}, {1107, -5}, {1164, 4}, {1230, -12}, {1312, 15}, {1386, -11}, {1452, 8}, {1532, -8}, {1598, 9}, {1668, -11}, {1760, 16}, {1838, -11}, {1910, 11}, {2004, -14}, {2070, 3}, {2146, -6}, {2230, 2}, {2302, -2}, {2385, 7}, {2448, -7}, {2560, -6.5}, {2620, 0}};
    l.half = {{0, 17}, {70, 11}, {110, 8}, {440, 8}, {500, 13}, {530, 14}, {565, 13}, {600, 6}, {775, 6}, {800, 9}, {832, 9}, {856, 6}, {948, 6}, {975, 9}, {1008, 9}, {1032, 6.5}, {1140, 7}, {1180, 8}, {1440, 8}, {1482, 6}, {1530, 6}, {1575, 8}, {2060, 8}, {2110, 12}, {2140, 13},
              {2170, 4.5}, {2348, 4.5}, {2380, 8}, {2440, 8}, {2560, 9}, {2620, 20}};
    l.flat = {{0, 8}, {70, 6}, {110, 4}, {440, 4}, {500, 8}, {545, 8}, {600, 4}, {1180, 4}, {2060, 4}, {2110, 8}, {2175, 4}, {2560, 4}, {2620, 8}};
    l.bankLeft = l.bankRight = {{0, 0.18}, {520, 0.18}, {560, 0.08}, {600, 0.2}, {1040, 0.2}, {1100, 0.1}, {1420, 0.15}, {1580, 0.15}, {1640, 0.1}, {1810, 0.1}, {1870, 0.24}, {2070, 0.24}, {2130, 0.05}, {2410, 0.05}, {2490, 0.3}};
    l.woods = {{0, 0.7}, {60, 0.9}, {2070, 0.8}, {2140, 0.45}, {2410, 0.45}, {2490, 0.8}, {2620, 0.5}};

    // On end: the slope stands up ahead like a map, and all three ways up it can be read from the foot of it. Over two gaps in the middle,
    // or by one of two ways that wind around the middle and each other like the strands of a rope: left of it, across, and back. Where they cross
    // anybody can change their mind.
    l.ways.push_back({"weave", "The Weave", "Narrow, and all quick turns. No gaps.", 500, 1195, {{500, -5}, {545, -14}, {595, -24}, {660, -29}, {728, -27}, {790, 0}, {862, 23}, {905, 28}, {937, 22}, {985, 0}, {1062, -25}, {1100, -31}, {1132, -27}, {1195, -7}}, {{500, 7}, {600, 8}, {745, 8}, {772, 13}, {845, 15}, {880, 15}, {900, 11}, {940, 10}, {960, 13}, {1020, 14}, {1070, 14}, {1096, 9}, {1160, 8.5}, {1195, 11}}});  // wide where they cross, so that no trees stand in the narrow end between two ways
    l.ways.push_back({"long-side", "The Long Side", "Wide and easy. Take a look around.", 500, 1195, {{500, 5}, {545, 15}, {595, 28}, {665, 34}, {733, 34}, {788, 0}, {856, -27}, {900, -33}, {922, -30}, {986, -2}, {1062, 27}, {1100, 34}, {1132, 30}, {1195, 7}}, {{500, 7}, {600, 11}, {746, 10}, {764, 14}, {785, 16}, {845, 15}, {880, 15}, {904, 11}, {940, 12}, {958, 14.5}, {1022, 14}, {1070, 14}, {1096, 10}, {1160, 10}, {1195, 11}}});
    // On the ceiling: a hole in it, with where they came from a long way below. Or around it.
    l.ways.push_back({"past-the-hole", "Past the Hole", "Tight, but there's snow all the way.", 1385, 1612, {{1385, -10}, {1415, -7}, {1440, 4}, {1470, 16}, {1500, 19}, {1530, 17}, {1565, 13}, {1612, 7}}, {{1385, 8}, {1430, 8}, {1470, 6.5}, {1500, 5}, {1535, 6}, {1560, 7}, {1612, 8}}});
    // In the canyon the floor has two gaps in it, and the sides are coming up: past the first on the left wall, across, and past the second on the right one.
    l.ways.push_back({"the-wall", "The Wall", "Up the left side, across, up the right. No gaps.", 2095, 2440, {{2095, -4}, {2145, -15}, {2190, -20}, {2214, -19}, {2257, 0}, {2300, 19}, {2330, 20}, {2385, 14}, {2440, 4}}, {{2095, 8}, {2140, 12}, {2176, 13}, {2204, 9}, {2257, 11}, {2304, 11}, {2370, 11}, {2440, 8}}});

    // Twice the same bends the other way round, narrower, so that the two lanes cross in every other bend and nobody can say which is quicker.
    l.ways.push_back({"mirror", "Mirror Image", "The same bends, the other way round. Narrower.", 138, 400, {{138, 3}, {160, 9}, {196, 15}, {268, -14}, {340, 15}, {400, 7}}, {{138, 6}, {160, 5}, {380, 5}, {400, 6}}});
    l.ways.push_back({"mirror-again", "Mirror Image Again", "You know this one. Which way up are you?", 1700, 2050, {{1700, 1}, {1758, -15}, {1838, 14}, {1912, -14}, {2002, 15}, {2050, 4}}, {{1700, 6}, {1725, 5}, {2030, 5}, {2050, 6}}});

    // Tall firs fill what lies between the two lanes in every bend, or from behind a rider they'd be one open slope.
    for (const Way& w : std::vector<Way>{l.ways[4], l.ways[5]}) l.part(w, w.x0 + 20, w.x1 - 10, 0.3, w.x0 < 1000 ? 4.5 : 6.5);

    // What parts the three ways up has to show from far below, so at its foot stand a rock and a thick stand of firs on either side of the middle.
    for (int side : {-1, 1}) {
        l.boulder(583, side * 13.2, 1.7);
        for (int i = 0; i < 12; ++i) for (int j = 0; j < 3; ++j) l.tree(588 + 4.2 * i + 1.3 * (j % 2), side * (10.2 + 3 * j) + 0.5 * std::sin(2.1 * i + j));
    }

    // Where they cross it is all open snow, so what lies between them after that begins with a wall of tall old firs, and before it
    // the firs stand close along every lane. The ways cross early, because riders come out of a turn later than the lane does. From the lip above, a crossing shows as three lanes going in and three coming out.
    for (int k : {0, 1}) {
        const Way w = l.ways[size_t(k)];
        l.part(w, k ? 890 : 880, 924, 0.5, k ? 4.0 : 4.5);
        l.part(w, 1080, 1135, 0.5, 4.5);
        for (auto [from, to] : {std::pair{722.0, 772.0}, {945.0, 975.0}}) l.part(w, from, to, 0.5);
    }

    // The gaps, each as wide as the run is there.
    const Rise leap{10.5, 1.45, 0.5, 0.45, 3};
    for (auto [x, gap] : {std::pair{740.0, 4.4}, {932.0, 6.2}, {1492.0, 4.8}, {2200.0, 4.8}, {2314.0, 5.6}}) {
        l.flowJump(x, l.line(x), x > 2000 ? 9 : 12, leap);
        // A lip is one thin line from here, so paint leads up to it from both sides and lies along it.
        for (double side : {-1.0, 1.0}) l.paintAlong(x - 34, x - 1, [&](double at) { return l.line(at) + side * (6.4 + 0.06 * (x - at)); }, 0.35);
        l.paintAcross(x - 1, l.line(x - 1), 6.4);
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

    // On the slope that stands on end each way has its own things: a line of lips, each bigger than the last with room beside it,
    // and long humps to carve round on the easy side. After the canyon three jumps in a row on the left, to finish on.
    const auto on = [&](const Curve& w, Bit::Kind kind, double x, double off, double high, double half) { l.bits.push_back({kind, x, w(x) + off, high, half, std::atan((w(x + 2) - w(x - 2)) / 4)}); };
    const Curve weave = l.ways[0].line, easy = l.ways[1].line;
    for (int k = 0; k < 3; ++k) {
        on(weave, Bit::Lip, 640.0 + 26 * k, 4.5, 0.4 + 0.1 * k, 1.8);
        if (k < 2) on(weave, Bit::Lip, 902.0 + 24 * k, 4, 0.5 + 0.12 * k, 2);
        on(l.line, Bit::Lip, 1035.0 + 20 * k, 3.5, 0.45 + 0.12 * k, 1.8);
        l.flowJump(2464 + 42 * k, -6.5, 9, {6, 0.55 + 0.17 * k, 0.35, 0.16, 3, 0, 0, 1.5});
    }
    for (int k = 0; k < 5; ++k) { const double at[] = {640, 712, 880, 950, 1062}; on(easy, Bit::Hump, at[k], k % 2 ? 4.5 : -4.5, 0.6 + 0.1 * k, 3.2); }

    // Balloon day. They stand straight off the snow wherever it goes, sideways on the slope and head down from the ceiling, so the eye knows at once
    // which way is up over there. Clear of every way, and lower where other land hangs close above.
    const struct { double x, off, up, size; } balloons[] = {{118, -31, 0.4, 0.62}, {232, 33, 5, 0.7}, {345, -36, 0.4, 0.8}, {612, -56, 2, 0.8}, {668, 74, 6, 0.9}, {742, -60, 9, 0.9}, {815, 72, 1, 0.7}, {905, -58, 3, 0.8}, {985, 78, 8, 0.9},
                                                            {1190, -34, 0.4, 0.5}, {1330, 36, 0.4, 0.5}, {1462, -30, 0.4, 0.5}, {1590, 34, 0.4, 0.5}, {1880, 37, 5, 0.7}, {1985, -36, 0.4, 0.8}, {2478, 34, 0.4, 0.7}, {2560, -33, 6, 0.8}};
    for (const auto& b : balloons) l.sights.push_back({Sight::Balloon, b.x, b.off - l.line(b.x), 0.7 * b.x, b.size, b.up});

    // Small things to play with where the land lies still: on the way to the first fold, and after the roll, before the canyon.
    l.breakUp(100, 420, 60, 7);
    l.breakUp(1840, 2070, 60, 9);
    for (double x : {80.0, 420.0, 640.0, 1230.0, 1600.0, 1810.0, 2080.0}) l.gate(x);
    l.sections = {{0, "Balloon day", "Nice and mellow up here. Listen for it."},
                  {80, "It moves", "Keep riding. It'll be done moving by the time you get there."},
                  {420, "On end", "Three ways, and they cross. Over the gaps, or wind around them."},
                  {900, "Company", "Look up. Those people are riding too, and that's the right way up for them."},
                  {1230, "Over the top", "Your turn. Ride it like normal and you'll stick."},
                  {1420, "The other side", "There's a hole in the ceiling. Jump it, or keep right."},
                  {1600, "Right side up", "It rolls over. Keep turning and let it carry you."},
                  {2080, "It closes", "Two gaps on the floor. Jump them, or go up the left wall, across, and up the right."},
                  {2440, "Out again", "You're through. Three more jumps on the left, if you want them."}};
    return l;
}

}  // namespace board::levels_
