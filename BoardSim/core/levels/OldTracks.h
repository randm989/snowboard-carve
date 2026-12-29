// The campaign's fifth mission rides this one, early, after a night of snow: steep, never groomed and tight. The only thing to go by
// is a track, and later several, left by whoever came down first (Layout::traces). They wind through the trees where other gaps look
// just as good, climb the side of a gully, go straight off a lip and end all at once at an old tree.
// Each stretch asks for more than the one before: steep and tight, then trees that fold with less room beside them, then ground that
// leans, one gap that can be ridden round, land that rolls right over, and the steepest and tightest woods last.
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
    // Steps, as on a real ridge: a steep pitch goes nearly straight down, and the bends are on the benches between.
    l.pitch = {{0, 6}, {24, 9}, {70, 14}, {260, 14}, {296, 22}, {356, 23}, {392, 13}, {520, 13}, {560, 24}, {630, 25}, {668, 13},
               {740, 14}, {960, 15}, {1000, 12}, {1035, 12}, {1072, 20}, {1086, 25}, {1108, 25}, {1150, 16}, {1200, 13}, {1540, 13}, {1600, 14}, {1640, 27}, {1700, 28}, {1740, 28},
               {1784, 14}, {1870, 9}, {1920, 6}, {1960, 3}};
    l.line = {{0, 0}, {40, 0}, {96, 3}, {152, -3}, {208, 3}, {264, -2}, {320, 2}, {376, -2}, {432, 3}, {488, -3}, {544, 2}, {600, -2}, {656, 2}, {706, 0},
              {760, 0}, {1540, 0}, {1590, 2}, {1644, -2}, {1698, 2}, {1752, -2}, {1830, 0}, {1960, 0}};
    l.half = {{0, 16}, {40, 9}, {90, 5.4}, {280, 5}, {690, 5}, {750, 7}, {960, 7}, {1010, 6}, {1070, 5.5}, {1130, 6}, {1200, 8}, {1530, 8}, {1590, 5}, {1650, 5}, {1770, 5}, {1840, 7}, {1890, 16}, {1960, 18}};
    l.flat = {{0, 10}, {60, 3}, {700, 3}, {750, 2}, {960, 2}, {1010, 3}, {1540, 3}, {1880, 10}};
    // A gully, whose sides are too steep to ride up until the land leans (below).
    l.bankLeft = l.bankRight = {{0, 0}, {80, 0.1}, {700, 0.1}, {760, 0.55}, {950, 0.55}, {1010, 0.08}, {1200, 0.14}, {1530, 0.14}, {1590, 0.08}, {1880, 0}};
    l.shoulder = 6;
    l.woods = {{0, 0.5}, {50, 0.95}, {980, 0.95}, {1060, 0.7}, {1180, 0.6}, {1500, 0.7}, {1580, 1}, {1840, 1}, {1880, 0.7}, {1960, 0.8}};
    // Nobody has touched it, and beside the way down it lies deep.
    l.snow = surfaces::medium;
    l.besides = 1;
    l.beside = surfaces::deep;
    l.chop = {{0, 0}, {80, 0.05}, {700, 0.05}, {740, 0}, {1580, 0}, {1620, 0.06}, {1820, 0.06}, {1860, 0}};
    for (auto [x, y, size] : {std::array{166.0, -3.6, 0.9}, {330, -4.6, 1.0}, {424, 6.0, 1.1}, {574, 4.6, 1.0}, {1612, -4.4, 0.9}, {1708, 4.6, 1.1}, {1756, -4.6, 1.0}}) l.boulder(x, l.line(x) + (y > 0 ? 1 : -1) * (l.half(x) - 0.4), size);

    // Trees that fold across: the way past is at the tip.
    const auto tree = [&](double x, int from, double shake, double folds) { l.snaps.push_back({x, l.line(x) + from * (l.half(x) + 3.4), double(-from), shake, folds}); };
    tree(330, 1, 0.8, 0.28);
    tree(590, -1, 0.75, 0.26);
    tree(640, 1, 0.7, 0.25);
    tree(1664, 1, 0.7, 0.25);
    tree(1724, -1, 0.65, 0.25);

    l.leans(752, 852, -10);
    l.leans(860, 962, 10);

    // The gap. Whoever stops before it finds a way round its right end.
    l.flowJump(1088, 0, 8, {10.5, 1.45, 0.5, 0.5, 3});
    l.notches = {{1088, 2.6, 12, 7}};
    l.corkscrew(1215, 1515);
    l.hem(46, 1836);

    l.sections = {{0, "First chair", "Fresh snow, and one track in it."},
                  {290, "Steeper", "Short turns. Stay in the track."},
                  {735, "The gully", "They went up the wall. Follow them."},
                  {1000, "Off the edge", "Straight off, or stop and go around to the right."},
                  {1560, "Tight", "Look past the trees, not at them."}};
    l.wander({{0, 0}, {60, 0}, {165, -20}, {280, 14}, {370, 14}, {450, -16}, {550, 10}, {650, 10}, {790, -20}, {960, -34}, {1540, -34}, {1625, -10}, {1770, -10}, {1870, -34}, {1960, -34}}, 1, 0);

    l.crossing("the-long-way-round", "The slow way", "Around the end of it.", 1030, 1170, {{1050, l.line(1050) + 10}, {1072, l.line(1072) + 19}, {1096, l.line(1096) + 20}, {1120, l.line(1120) + 16}, {1145, l.line(1145) + 7}}, 3.4);
    l.ways.back().snow = surfaces::medium;
    l.ways.back().sign = false;
    return l;
}

}  // namespace board::levels_
