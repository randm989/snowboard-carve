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
    // Steps, as on a real ridge: a steep pitch goes nearly straight down with room to lose speed in, and the tight bends are on the
    // benches between. Room is what a rider needs most at the end of a pitch, so it closes in only well after it.
    l.pitch = {{0, 6}, {24, 9}, {70, 11}, {270, 11}, {300, 20}, {346, 21}, {384, 11}, {540, 11}, {570, 21}, {622, 22}, {664, 11},
               {740, 12}, {960, 13}, {1000, 11}, {1035, 11}, {1076, 16}, {1088, 18}, {1104, 18}, {1132, 12}, {1200, 12}, {1540, 12}, {1610, 11}, {1645, 23}, {1686, 25}, {1700, 25},
               {1756, 11}, {1870, 9}, {1920, 6}, {1960, 3}};
    l.line = {{0, 0}, {40, 0}, {96, 2}, {152, -2}, {208, 2}, {264, -1}, {320, 1}, {376, -1}, {432, 2}, {488, -2}, {544, 1}, {600, -1}, {656, 1}, {706, 0},
              {760, 0}, {1540, 0}, {1590, 1}, {1644, -1}, {1698, 1}, {1752, -1}, {1830, 0}, {1960, 0}};
    l.half = {{0, 16}, {40, 9}, {90, 6}, {275, 6}, {300, 10}, {410, 10}, {450, 6}, {545, 6}, {570, 10}, {690, 10}, {740, 7}, {960, 7}, {1010, 7.5}, {1070, 7}, {1088, 7.5}, {1150, 8.5}, {1200, 8}, {1530, 8}, {1590, 6}, {1620, 6},
              {1645, 11}, {1800, 11}, {1840, 7}, {1890, 16}, {1960, 18}};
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
    for (auto [x, y, size] : {std::array{166.0, -1.0, 0.9}, {252, 1.0, 1.0}, {438, 1.0, 1.1}, {574, 1.0, 1.0}, {1580, -1.0, 0.9}, {1700, 1.0, 1.1}, {1790, -1.0, 1.0}}) l.boulder(x, l.line(x) + y * (l.half(x) - 0.4), size);

    // Trees that fold across: the way past is at the tip.
    const auto tree = [&](double x, int from, double shake, double folds) { l.snaps.push_back({x, l.line(x) + from * (l.half(x) + 3.4), double(-from), shake, folds}); };
    tree(470, 1, 0.8, 0.28);
    tree(528, -1, 0.75, 0.26);
    tree(1606, 1, 0.7, 0.25);
    tree(1828, -1, 0.65, 0.25);

    l.leans(752, 852, -10);
    l.leans(860, 962, 10);

    // The gap. Whoever stops before it finds a way round its right end.
    l.flowJump(1088, 0, 8, {10.5, 1.45, 0.5, 0.5, 3});
    l.notches = {{1088, 2.6, 12, 7}};
    l.corkscrew(1236, 1536);
    l.hem(46, 1836);

    l.sections = {{0, "First chair", "Fresh snow, and one track in it."},
                  {290, "Steeper", "Short turns. Stay in the track."},
                  {735, "The gully", "They went up the wall. Follow them."},
                  {1000, "Off the edge", "Straight off, or stop and go around to the right."},
                  {1560, "Tight", "Look past the trees, not at them."}};
    l.wander({{0, 0}, {60, 0}, {165, -20}, {280, 14}, {370, 14}, {450, -16}, {550, 10}, {650, 10}, {790, -20}, {960, -34}, {1540, -34}, {1625, -10}, {1770, -10}, {1870, -34}, {1960, -34}}, 1, 0);

    l.crossing("the-long-way-round", "The slow way", "Around the end of it.", 1015, 1218, {{1040, l.line(1040) + 9}, {1062, l.line(1062) + 17}, {1085, l.line(1085) + 20}, {1125, l.line(1125) + 20}, {1150, l.line(1150) + 17}, {1185, l.line(1185) + 9}}, 6);
    l.ways.back().snow = surfaces::medium;
    l.ways.back().sign = false;
    return l;
}

}  // namespace board::levels_
