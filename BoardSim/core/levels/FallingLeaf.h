// Sideslipping: short steps where the open snow moves across the hill, with shelves between them.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout fallingLeaf() {
    Layout l;
    l.length = 262;
    l.startY = 11;
    l.pitch = {{0, 5}, {24, 5}, {36, 10}, {42, 10}, {54, 4}, {70, 4}, {84, 13}, {96, 13}, {112, 4}, {127, 4}, {141, 14}, {198, 14}, {214, 4}, {262, 5}};
    // Drift left, then right, then both on the last and longest step.
    l.line = {{0, 11}, {30, 11}, {68, -10}, {76, -10}, {125, 2}, {133, 2}, {167, -11}, {227, -3}};
    l.half = {{0, 13}, {34, 16}, {48, 11}, {70, 11}, {80, 14}, {106, 11}, {127, 11}, {137, 12}, {262, 11}};
    l.woods = 0.8;
    // A thicket below each opening, where the hill would take a rider who only points down it.
    const auto thicket = [&](double x, double side) {
        for (int i = 0; i < 21; ++i) l.tree(x + 3 * (i % 3), l.line(x) + side * (l.half(x) + 3 + 0.7 * i));
    };
    thicket(66, 1); thicket(123, -1); thicket(165, 1); thicket(225, -1);
    for (double x : {30.0, 77.0, 134.0}) l.gate(x);
    l.sections = {{0, "Get across", "Turn the board across the hill before it steepens."},
                  {24, "Sideslip", "Stand on the uphill edge. Ease it to slide, press it to slow."},
                  {72, "Drift right", "Stay on the uphill edge. Look right and drift that way."},
                  {128, "Falling leaf", "Drift left, then right. Keep the downhill edge up."}};
    return l;
}

}  // namespace board::levels_
