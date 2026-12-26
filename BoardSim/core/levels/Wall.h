// Controlled skids: steep pitches that end in bends too tight to take at straight-line speed.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout wall() {
    Layout l;
    l.length = 436;
    l.startY = 16;
    // Three pitches, each steeper, with a shelf of 50 m or more after each to come to rest on.
    l.pitch = {{0, 7}, {34, 7}, {48, 18}, {60, 18}, {76, 7}, {121, 7}, {135, 23}, {228, 23}, {244, 7}, {290, 7}, {304, 28}, {355, 28}, {371, 7}};
    l.line = {{0, 16}, {40, 16}, {92, -5}, {127, -5}, {204, 13}, {258, -12}, {296, -12}, {354, 1}, {404, -12}};
    l.half = {{0, 14}, {44, 11}, {63, 13.5}, {121, 13.5}, {135, 11}, {226, 11}, {246, 18}, {258, 18}, {276, 15}, {350, 14}, {378, 20}, {416, 17}};
    l.woods = 0.7;
    // Trees where the hill would take a rider who only points the board down it.
    const auto thicket = [&](double x, double y, int count) {
        for (int i = 0; i < count; ++i) l.tree(x + 3 * (i % 3), y + 0.7 * i);
    };
    thicket(98, 11, 17);
    thicket(264, 9, 15);
    for (double x : {40.0, 128.0, 297.0}) l.gate(x);
    l.sections = {{0, "The lip", "Scrub speed before it drops away to the left."},
                  {42, "Skid it", "Turn the board across the hill and scrub off some speed."},
                  {80, "Take a breather", "Room to stop. The next pitch is longer and steeper."},
                  {118, "Steeper", "Scrub speed early. Tight turns at the bottom."},
                  {240, "Take a breather", "Pull up here. The last pitch is the steepest."},
                  {284, "The Wall", "Edge set, board across. Don't point it for long.", "Board across. Don't point it for long."}};
    l.wander({{0, 0}, {45, 0}, {135, 32}, {238, -22}, {300, -22}, {436, 30}}, 0.7, 0.1);
    return l;
}

}  // namespace board::levels_
