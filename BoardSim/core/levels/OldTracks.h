// The campaign's fifth mission rides this one, early, after a night of snow: steep, never groomed and tight. The only thing to go by
// is a track, and later several, left by whoever came down first (Layout::traces). They wind through the trees where other gaps look
// just as good, climb the side of a gully, go straight off a lip and end all at once at an old tree.
// Each stretch asks for more than the one before: steep and tight, then trees that fold with less room beside them, then a gully whose
// sides stand up, one gap that can be ridden round, land that rolls right over, and the steepest and tightest woods last.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout oldTracks() {
    Layout l;
    l.length = 1960;
    l.side = 52;
    l.remote = true;
    l.wild = {5, 0.3, 0.1, 6.4, false};
    // Steps, as on a real ridge: a steep pitch goes nearly straight down with room to lose speed in, and the tight bends are on the
    // benches between. Room is what a rider needs most at the end of a pitch, so it closes in only well after it.
    l.pitch = {{0, 6}, {24, 9}, {70, 11}, {270, 11}, {300, 21}, {346, 23}, {384, 11}, {540, 11}, {570, 24}, {622, 25.5}, {664, 11},
               {740, 12}, {960, 13}, {1000, 11}, {1035, 11}, {1076, 16}, {1088, 18}, {1104, 18}, {1132, 12}, {1200, 12}, {1540, 12}, {1610, 11}, {1645, 25}, {1682, 27}, {1696, 27},
               {1756, 11}, {1870, 9}, {1920, 6}, {1960, 5}};
    l.line = {{0, 0}, {40, 0}, {96, 2}, {152, -2}, {208, 2}, {264, -1}, {320, 1}, {376, -1}, {432, 2}, {488, -2}, {544, 1}, {600, -1}, {656, 1}, {706, 0},
              {760, 0}, {1540, 0}, {1590, 1}, {1644, -1}, {1698, 1}, {1752, -1}, {1830, 0}, {1960, 0}};
    l.half = {{0, 16}, {40, 9}, {90, 5.0}, {275, 5.0}, {300, 10}, {410, 10}, {450, 6}, {545, 6}, {570, 10}, {690, 10}, {735, 8.5}, {765, 10.5}, {945, 10.5}, {985, 8}, {1010, 7.5}, {1070, 7}, {1088, 7.5}, {1150, 8.5}, {1200, 8}, {1530, 8}, {1590, 5.0}, {1620, 5.0},
              {1645, 11}, {1800, 11}, {1840, 7}, {1890, 16}, {1960, 18}};
    l.flat = {{0, 10}, {60, 3}, {700, 3}, {750, 2}, {960, 2}, {1010, 3}, {1540, 3}, {1880, 10}};
    // A gully, and one side of it after the other curls up into a wall (below).
    l.bankLeft = l.bankRight = {{0, 0}, {80, 0.1}, {700, 0.1}, {760, 0.36}, {950, 0.36}, {1010, 0.08}, {1200, 0.14}, {1530, 0.14}, {1590, 0.08}, {1880, 0}};
    l.shoulder = 6;
    l.woods = {{0, 0.5}, {50, 0.95}, {980, 0.95}, {1060, 0.7}, {1180, 0.6}, {1500, 0.7}, {1580, 1}, {1840, 1}, {1880, 0.7}, {1960, 0.8}};
    // Nobody has touched it, and beside the way down it lies deep.
    l.snow = surfaces::medium;
    l.besides = 1;
    l.beside = surfaces::deep;
    l.chop = {{0, 0}, {80, 0.05}, {700, 0.05}, {740, 0}, {1580, 0}, {1620, 0.06}, {1820, 0.06}, {1860, 0}};
    for (auto [x, y, size] : {std::array{166.0, -1.0, 0.9}, {252, 1.0, 1.0}, {212, -1.0, 0.9}, {438, 1.0, 1.1}, {500, 1.0, 1.0}, {716, -1.0, 1.0}, {574, 1.0, 1.0}, {1580, -1.0, 0.9}, {1700, 1.0, 1.1}, {1790, -1.0, 1.0}}) l.boulder(x, l.line(x) + y * (l.half(x) - 0.4), size);

    // Trees that fold across: the way past is at the tip.
    const auto tree = [&](double x, int from, double shake, double folds) { l.snaps.push_back({x, l.line(x) + from * (l.half(x) + 3.4), double(-from), shake, folds}); };
    tree(470, 1, 0.8, 0.28);
    tree(528, -1, 0.75, 0.26);
    tree(1606, 1, 0.7, 0.25);
    tree(1828, -1, 0.65, 0.25);

    l.heaveHalf = 14;
    l.walls(752, 852, -1);
    l.walls(860, 962, 1);

    // The gap. Whoever stops before it finds a way round its right end.
    l.flowJump(1088, 0, 8, {10.5, 1.45, 0.5, 0.5, 3});
    l.notches = {{1088, 3.0, 12, 7}};
    // Wind has packed the snow round the edge. In soft snow the way up throws nobody: one speed in fifteen came down on the far edge.
    l.patches = {{1066, 1100, -6, 6, surfaces::groomed, 0.9, 5}};
    l.corkscrew(1236, 1536);
    l.hem(46, 1836);

    // What was left there in the night. Each comes in from the woods, and at a tree that folds they have gone past on the side that
    // stays open.
    const double end = l.length + 17;
    l.traces = {{{{0, -1}, {60, 0.6}, {110, -1.2}, {160, 1.4}, {215, -1.4}, {270, 0.8}, {330, -1.6}, {390, 1.2}, {438, -1.6}, {470, -2.6}, {500, 0}, {528, 2.6}, {560, 0.4}, {620, -1.4}, {680, 1}, {745, 0}, {790, -8.6}, {824, -9}, {862, 0}, {900, 8.6}, {934, 9},
                  {990, 0.6}, {1040, 0}, {1130, 0}, {1200, -1}, {1290, -5}, {1380, -2.5}, {1450, -5.2}, {1535, -0.6}, {1580, 1.6}, {1606, -2.6}, {1650, 0}, {1700, -2.2}, {1760, 1}, {1800, 0.6}, {1828, 2.6}, {1880, -1}, {end, 0.4}}, 4, end},
                {{{318, 14}, {350, 4}, {390, 2.4}, {438, -2.4}, {470, -3.4}, {500, -1}, {528, 3.4}, {570, -1.2}, {640, 1.8}, {700, -1.4}, {748, -1.6}, {792, -4.4}, {826, -4.8}, {862, 1}, {900, 4.4}, {930, 4.8}, {990, -1.2}, {1050, 0.9}, {1130, 1.1}, {1210, 1.6}, {1300, 5.2}, {1370, 2.6}, {1460, 5.4},
                  {1535, 1}, {1606, -1.8}, {1660, 1.6}, {1720, -1}, {1790, 1.6}, {1828, 3.6}, {1890, 2.4}, {end - 1, 1.6}}, 318, end - 1, true},
                {{{668, -17}, {704, -5}, {745, -2.4}, {786, -7}, {822, -7.6}, {860, -1}, {896, 7}, {932, 7.6}, {988, 2.2}, {1050, -1}, {1130, -1.2}, {1220, -2.6}, {1310, -3}, {1400, -5.4}, {1500, -2}, {1580, -0.6}, {1606, -3.4}, {1680, 2.2}, {1740, -2.6}, {1828, 1.8}, {1900, -3}, {end, -1.4}}, 668, end},
                {{{1140, 16}, {1172, 5}, {1230, 3}, {1330, 3.6}, {1420, 6}, {1530, 2.4}, {1606, -3}, {1670, -2.6}, {1740, 2.4}, {1828, 4.2}, {1900, 5}, {end - 2, 2.6}}, 1140, end - 2, true},
                {{{1560, -14}, {1590, -4}, {1640, -2}, {1700, 3}, {1770, -2.8}, {1828, 2.2}, {1890, 1}, {end - 1, -0.4}}, 1560, end - 1}};
    l.sights = {{Sight::OldTree, l.length + 19.5, 0.6}};

    l.sections = {{0, "First chair", "Fresh snow, and one track in it."},
                  {290, "Steeper", "Short turns. Stay in the track."},
                  {735, "The gully", "They went up the wall. Follow them."},
                  {1000, "Off the edge", "Straight off, or stop and go around to the right."},
                  {1560, "Tight", "Look past the trees, not at them."}};
    l.wander({{0, 0}, {60, 0}, {165, -20}, {280, 14}, {370, 14}, {450, -16}, {550, 10}, {650, 10}, {790, -20}, {960, -34}, {1540, -34}, {1625, -10}, {1770, -10}, {1870, -34}, {1960, -34}}, 1, 0);

    l.crossing("the-long-way-round", "The slow way", "Around the end of it.", 1015, 1218, {{1040, l.line(1040) + 9}, {1062, l.line(1062) + 17}, {1085, l.line(1085) + 20}, {1125, l.line(1125) + 20}, {1150, l.line(1150) + 17}, {1185, l.line(1185) + 9}}, 6);
    l.ways.back().snow = surfaces::medium;
    l.ways.back().sign = false;
    // An opening that looks as good as the right one, with no track in it.
    l.crossing("nobodys-way", "Nobody's way", "No tracks in here.", 112, 232, {{140, l.line(140) - 12}, {172, l.line(172) - 17}, {204, l.line(204) - 11}}, 4.5);
    l.ways.back().snow = surfaces::medium;
    l.ways.back().sign = false;
    return l;
}

}  // namespace board::levels_
