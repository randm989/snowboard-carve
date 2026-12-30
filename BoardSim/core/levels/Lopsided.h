// The mountain stands up on one side and then on the other, further every time, until it goes right over. First two walls beside a straight
// run, to carve onto and back. Then full ones, with the run swinging so that each stands on the outside of a turn. Then the land rolls over
// once, and after a rest twice in a row, and the turns carry on through it. Down stays toward the snow all along, so what is ridden upside
// down is an ordinary run with banked turns.
// It once tipped as a whole, by up to 15 degrees. From the board that hardly showed, and with 18 most test riders fell.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout lopsided() {
    Layout l;
    l.length = 2420;
    l.pitch = {{0, 23}, {32, 24}, {66, 12}, {330, 11}, {500, 9.5}, {600, 13.5}, {960, 14}, {1010, 9}, {1100, 13}, {1420, 14}, {1470, 9}, {1540, 14.5}, {1730, 14}, {2300, 16}, {2370, 8}, {2420, 7}};
    l.half = {{0, 16}, {90, 13}, {580, 13}, {640, 11}, {960, 11}, {1010, 15}, {1110, 14}, {1420, 14}, {1470, 16}, {1540, 14}, {1780, 14}, {2310, 14}, {2420, 18}};
    l.flat = {{0, 7}, {600, 5}, {1010, 8}, {1110, 4.5}, {1420, 4.5}, {1470, 8}, {1760, 4.5}, {2310, 4.5}, {2420, 8}};
    l.bankLeft = l.bankRight = {{0, 0.12}, {600, 0.2}, {1010, 0.12}, {1120, 0.38}, {1410, 0.38}, {1470, 0.12}, {1770, 0.42}, {2300, 0.42}, {2380, 0.12}};
    l.woods = {{0, 0.7}, {60, 0.85}, {980, 0.85}, {1010, 0.35}, {1090, 0.35}, {1130, 0.85}, {1740, 0.85}, {1790, 0.5}, {2420, 0.5}};  // open at the rests, to see what is coming, and thinner through the double roll, where all of it is in view at once

    // Teach: straight, one side stands up and then the other, higher.
    l.walls(140, 305, -0.65);
    l.walls(330, 495, 0.85);
    // Build: all the way up, on the outside of every turn.
    std::vector<Curve::Key> line{{0, 0}, {590, 0}};
    const auto bend = [&](double x, double off) { line.push_back({x, off}); };
    constexpr double apart = 90;
    for (int i = 0; i < 4; ++i) {
        const double way = i % 2 ? 1 : -1, x = 600 + i * apart;
        bend(x + apart / 2, 9 * way);
        l.walls(x + 2, x + apart - 2, way, 130, 24);
    }
    bend(965, 0); bend(1100, 0);
    // Once over, on turns that were there before.
    for (int i = 0; i < 4; ++i) bend(1160 + i * 70, i % 2 ? 9 : -9);
    bend(1430, 0); bend(1530, 0);
    l.corkscrew(1110, 1420);
    // The last wall is the longest: one big turn, with the double roll coming up the valley in front of it.
    bend(1620, -14); bend(1730, 0);
    l.walls(1540, 1715, -1);
    // Twist: twice, on quicker turns.
    for (int i = 0; i < 9; ++i) bend(1785 + i * 60, i % 2 ? -10 : 10);
    bend(2330, 0); bend(2420, 0);
    l.corkscrew(1760, 2310, 2, 320);
    l.line = line;

    // The big shape: down along the hill, across it along the walls, and straight into each roll.
    l.wander({{0, 0}, {120, 0}, {320, 26}, {590, 0}, {970, -46}, {1100, -46}, {1450, -46}, {1540, -46}, {1730, -10}, {1780, -10}, {2420, -10}}, 0.8);

    l.sections = {{0, "Lopsided", "Looks like an easy one. Get some speed."},
                  {140, "A little off", "The left side's coming up. Carve onto it and back."},
                  {320, "Other way", "Same thing, other side, and higher."},
                  {500, "Level, for now", "Breathe out."},
                  {585, "All the way up", "There's a wall on the outside of every turn now. Use it."},
                  {975, "Take a look", "Easy turns. See what's coming up the valley?"},
                  {1105, "Too far", "The snow's still under you. Ride it like any other run."},
                  {1435, "Right way up", "Shake it off."},
                  {1540, "One long wall", "Hold that edge all the way around."},
                  {1750, "And again", "Twice this time. Keep your turns going."},
                  {2320, "Level", "Really this time."}};
    return l;
}

}  // namespace board::levels_
