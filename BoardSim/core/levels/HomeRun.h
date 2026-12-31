// The run at the very end of the campaign: wide, easy and in the sun. Nothing on it moves, and it goes down to the lift and the cars.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout homeRun() {
    Layout l;
    l.length = 1720;
    l.wild = {12, 0.7, 0.6, 8.9, false, 0.4};
    l.side = 56;
    l.pitch = {{0, 5}, {40, 8}, {200, 9.5}, {420, 8}, {640, 10}, {860, 8}, {1100, 10}, {1330, 8.5}, {1560, 9}, {1660, 6}, {1720, 4}};
    std::vector<Curve::Key> bends{{0, 0}, {60, 0}};
    int turn = 0;
    for (double x = 150; x < 1600; x += 118 + 14 * std::sin(turn * 1.9), ++turn) bends.push_back({x, (turn % 2 ? -1 : 1) * (13 + 3 * std::sin(turn * 2.3))});
    bends.insert(bends.end(), {{1650, 0}, {1720, 0}});
    l.line = bends;
    l.half = {{0, 18}, {80, 15}, {600, 14}, {900, 17}, {1300, 14}, {1560, 17}, {1720, 24}};
    l.flat = {{0, 9}, {80, 6}, {1560, 6}, {1720, 15}};
    l.slim(0.72);
    l.bankLeft = l.bankRight = {{0, 0.04}, {80, 0.12}, {1560, 0.12}, {1720, 0.04}};
    l.shoulder = 6;
    l.islands = {{505, 1, 80, 14, 10}, {1010, -1, 90, 15, 11}};
    l.woods = {{0, 0.35}, {90, 0.6}, {1500, 0.6}, {1720, 0.2}};
    l.besides = 1;
    l.rollers = {{380, 2, 24, 0.35}, {1240, 3, 24, 0.35}};
    l.sights = {{Sight::Glider, 760, -60, 0.5, 1.3, 46}, {Sight::Lot, 1775, -40, 3.14159265358979}};
    l.sections = {{0, "The way down", "Take your time."}, {1560, "The bottom", "Let it run out."}};
    l.wander({{0, 0}, {60, 0}, {260, 40}, {520, -20}, {800, 45}, {1080, -10}, {1380, 40}, {1600, 6}, {1720, 6}});
    l.breakUp(60, l.length - 60, 70, 7, {});
    return l;
}

}  // namespace board::levels_
