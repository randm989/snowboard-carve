// A whitebox: only the structure, to find out if it is fun. No theme, scenery or fine tuning yet.
// Ridges of rock run down a steep face and cut it into chutes. From each shelf one sees all of the next chutes, picks one and can't change
// until the next shelf. The way without a drop is always the one that takes a long traverse to get to, and where a chute lets out decides which one comes easy next.
//
//   First face, two chutes.   Left: bends, 11 m wide, no drop. Right: straight and 8 m wide, a drop of 1.5 m at its end, and more speed for the shelf.
//   Second face, three.       Right: wide, bends, no drop, but a traverse to it from the left. Middle: 6 m between the rocks, dead straight.
//                             Left: 10 m wide, a drop of 2.6 m halfway down, straight below the easy chute above.
//   Third face, two.          Left: a bend, no drop, a traverse from the right. Right: straight at a drop of 3.4 m, with one gap in the ridge
//                             just above it for whoever thinks better of it.
//   Last, a cliff right across. 1.2 m on the left, 2.2 m in the middle, 3.6 m on the right. Everybody jumps, and picks how far.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout noTakeBacks() {
    Layout l;
    l.length = 900;
    l.side = 60;
    l.treeless = true;
    l.pitch = {{0, 9}, {20, 10}, {52, 7}, {66, 9}, {86, 30}, {160, 30}, {190, 14}, {205, 8}, {262, 7}, {286, 32}, {365, 32}, {395, 14}, {410, 8}, {468, 7}, {492, 34}, {575, 34},
               {606, 16}, {620, 9}, {662, 9}, {684, 33}, {745, 31}, {785, 18}, {840, 10}, {900, 7}};
    // The way without a drop, down to the last one.
    l.line = {{0, 0}, {45, 0}, {80, -11}, {118, -16}, {165, -12}, {195, -6}, {230, 9}, {270, 24}, {315, 27}, {365, 24}, {400, 19}, {435, 3}, {478, -16}, {525, -20}, {575, -17}, {680, -18}, {740, -14}, {800, 0}, {900, 0}};
    l.half = {{0, 14}, {50, 12}, {80, 6}, {170, 6}, {200, 9}, {255, 9}, {280, 6.5}, {370, 6.5}, {400, 9}, {460, 9}, {490, 6.5}, {580, 6.5}, {610, 9}, {740, 10}, {800, 18}, {900, 18}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.45);
    // A ridge: snow heaped up to a crest, and rock along the top of it, so that nobody crosses. `bend` leads it aside.
    const auto ridge = [&](double x0, double x1, double y, double height, double lean = 0, double bow = 0, double luck = 0) {
        const Rib r{x0, x1 + 22, y, height, 5.5, 5.5, lean, bow, luck};
        l.ribs.push_back(r);
        int i = 0;
        for (double x = x0 + 5; x < x1; x += 3.4, ++i) l.boulder(x, r.crest(x) + 0.5 * std::sin(2.3 * i + luck), 1.7 + 0.5 * std::sin(1.7 * i + luck));
    };
    const auto shut = [&](double x, double y0, double y1) { for (int i = 0; y0 + 4.6 * i < y1; ++i) l.boulder(x + 1.3 * std::sin(2.1 * i), y0 + 4.6 * i, 2.6 + 0.3 * std::sin(1.7 * i)); };
    // The sides of the whole face.
    for (int side : {-1, 1}) ridge(46, 735, side * 42, 4, 0, 2, side);

    ridge(80, 165, -3, 3.2, 0, -2, 0.4);          // first face
    ridge(80, 165, 13, 3.2);
    shut(82, 18, 40); shut(84, -38, -26);
    l.cliff(92, -1.5, 11.5, 1.2, 9);

    ridge(280, 372, -7, 3.6);                     // second face
    ridge(280, 372, 10, 3.4);
    shut(284, -38, -25);
    l.cliff(296, -23.5, -9, 2.0, 11);

    ridge(486, 540, 0, 3.6);                      // third face, with the gap in the ridge
    ridge(562, 582, 0, 3.0);
    shut(490, 26, 40); shut(490, -38, -30);
    l.cliff(502, 2, 24, 2.4, 11);

    l.cliff(692, -38, -9, 1.0, 11); l.cliff(692, -8, 10, 1.9, 11); l.cliff(692, 11, 38, 3.0, 11);   // everybody jumps
    l.sections = {{0, "No take-backs", "Pick a chute from up here. Once you're in, you're in."},
                  {60, "First pick", "Left bends and has no drop. Right is straight, with a small drop at the end."},
                  {190, "Second pick", "Three ways. Far right has no drop. The middle is tight. The left has a big one."},
                  {398, "Third pick", "Left goes round. Right goes off the big one, with one way out."},
                  {610, "How big?", "Everybody jumps here. Small on the left, big on the right."},
                  {790, "Runout", "You're down. Let it run."}};
    return l;
}

}  // namespace board::levels_
