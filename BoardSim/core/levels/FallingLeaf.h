// Sideslipping: short steps where the open snow moves across the hill, with shelves between them.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout fallingLeaf() {
    Layout l;
    l.length = 226;
    l.wild = {7, 0.35, 0.3, 2};
    l.startY = 10;
    // Under about 8 degrees a sideways board stops; the shelves are just short of that.
    l.pitch = {{0, 7}, {8, 7}, {22, 12}, {50, 12}, {58, 7.5}, {64, 7.5}, {74, 12}, {98, 12}, {115, 7.5}, {123, 7.5}, {134, 14}, {202, 14}, {213, 7}, {226, 7}};
    // Drift left, then right, then left, right and left again on the last and longest step. A sideslide
    // can hold about 35 to 40 degrees off straight down; the line never asks for more than 30.
    l.line = {{0, 9}, {14, 9}, {60, -5}, {66, -5}, {112, 7}, {122, 7}, {160, -4}, {163, -4}, {190, 6}, {193, 6}, {214, -1}, {226, -1}};
    l.half = {{0, 12}, {30, 13}, {58, 10}, {68, 11}, {90, 13}, {117, 11}, {125, 11}, {145, 14}, {226, 14}};
    l.woods = 0.8;
    // A thicket below each opening, where the hill would take a rider who only points down it.
    const auto thicket = [&](double x, double side) {
        for (int i = 0; i < 26; ++i) {
            const double u = std::sin(7.1 * i + x), v = std::sin(3.3 * i + 2 * x), out = 2 + 0.62 * i;
            l.tree(x + 3 * (i % 3) + 1.4 * u + 0.35 * out * v, l.line(x) + side * (l.half(x) + out + 0.8 * v));
            l.features.back().young = i < 5 || u > 0.6;
        }
    };
    thicket(56, 1); thicket(108, -1); thicket(158, 1); thicket(187, -1); thicket(211, 1);
    for (double x : {14.0, 66.0, 122.0}) l.gate(x);
    l.sections = {{0, "Get across", "Get the board across the hill before it gets steep."},
                  {14, "Side-slip", "Stand on the uphill edge. Ease off to slide, press it to slow.", "Stay sideways. Ease off to slide, hold it to slow."},
                  {64, "Drift right", "Same edge. Point the right end of the board slightly downhill.", "Ease off a little and drift to the right."},
                  {120, "Falling leaf", "Same edge. Point one end slightly downhill, then the other.", "Drift one way, then the other."}};
    l.sights = {{Sight::Icefall, 88, -27, 0, 1}};  // looks across the hill at whoever drifts toward it
    l.breakUp(60, l.length - 30, 50, 21, {1, 0.8, 0, 0, 1.2, 0.7, 0.6, 0.5});  // no lips: the hollow before one stops a board that slides sideways
    return l;
}

}  // namespace board::levels_
