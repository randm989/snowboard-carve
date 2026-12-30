// Commitment: a steep open face with bands of rock across it, one gap in the wall below, and a chute behind that gap
// with a drop at its end that has no way around. Then a field of fallen blocks, more cliffs for whoever wants them, trees, and
// a crack across the last steep face that has to be jumped.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout keyhole() {
    Layout l;
    l.length = 930;
    l.wild = {8, 0.6, 0.4, 3.4};
    l.pitch = {{0, 11}, {34, 18}, {60, 36}, {150, 38}, {178, 27}, {200, 34}, {272, 40}, {292, 40}, {330, 29}, {372, 17}, {410, 20}, {440, 34}, {545, 35}, {580, 21}, {620, 22}, {650, 29}, {700, 24}, {742, 20}, {750, 36}, {757, 37}, {810, 37}, {858, 25}, {900, 13}, {930, 9}};
    l.line = {{0, 0}, {45, 0}, {95, -5.5}, {134, 2}, {155, 3}, {190, 2}, {215, 0}, {285, 0}, {330, 2.5}, {380, 3}, {430, 2}, {480, -8}, {530, 5}, {575, -5}, {612, 7}, {648, -6}, {684, 5}, {712, 0}, {870, 0}};
    l.half = {{0, 14}, {50, 22}, {150, 22}, {184, 7}, {212, 3.4}, {282, 3.2}, {306, 12}, {370, 17}, {420, 13}, {540, 13}, {590, 7}, {686, 6.5}, {712, 11}, {800, 13}, {870, 15}};
    // The walls of the chute.
    l.flat = {{0, 20}, {150, 20}, {172, 6}, {200, 1.6}, {285, 1.6}, {310, 12}, {870, 12}};
    l.bankLeft = l.bankRight = {{0, 0}, {165, 0}, {205, 1.1}, {282, 1.1}, {302, 0}, {870, 0}};
    l.shoulder = 7;
    l.woods = {{0, 0.15}, {60, 0.2}, {170, 0.5}, {300, 0.4}, {420, 0.8}, {560, 0.95}, {695, 0.95}, {725, 0.4}, {870, 0.3}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.6);
    l.besides = 1;
    l.beside = surfaces::medium;
    l.patches = {{206, 280, -6, 6, surfaces::groomed, 0.9, 8}, {300, 560, -40, 40, surfaces::medium, 0.8, 14}};
    l.chop = {{0, 0}, {60, 0.07}, {170, 0.07}, {210, 0}, {300, 0}, {330, 0.08}, {690, 0.08}, {712, 0}};

    // Bands across the face, open on one side each.
    l.cliff(92, 2, 25, 1.8, 12); l.cliff(132, -26, -5, 2.2); l.cliff(462, -2, 16, 2.6, 14); l.cliff(520, -18, -1, 3.2, 15);
    l.ledges.push_back({288, -8, 8, 1.3, 9});
    // The wall with the gap in it, and what has fallen out of it.
    for (auto [x, y, s] : {std::array{186.0, -10.5, 1.8}, {188, -14.5, 2.2}, {184, -19, 1.7}, {188, 11, 1.9}, {186, 15.2, 2.1}, {185, 19.6, 1.6}, {200, -7.2, 1.3}, {202, 7.4, 1.4},
                           {326, -7, 1.2}, {338, 9, 1.5}, {350, -1.5, 0.9}, {362, 10, 1.1}, {366, -13, 1.7}, {396, -5, 1.1}, {404, -12, 1.3}, {436, -3.5, 1.2}, {446, 15.5, 1.3},
                           {486, 4, 1.1}, {494, -16, 1.4}, {548, 13, 1.4}, {552, -8.5, 1.0}, {74, -16, 1.3}, {110, 9, 1.0}}) l.boulder(x, y, s);
    for (auto [x, y] : {std::pair{598.0, -3.5}, {616, 0.5}, {632, 7}, {650, 1.5}, {668, -6}, {684, -1.5}, {692, 7.5}}) l.tree(x, y);
    // Rock comes through the walls of the chute on both sides.
    for (int i = 0; i < 9; ++i) for (int side : {-1, 1}) l.boulder(206 + 9.2 * i + 3 * side, side * (5.0 + 1.1 * std::sin(i * 2.3 + side)), 1.25 + 0.45 * std::sin(i * 1.7 + 2 * side));
    l.hem(575, 702, 4);
    // The split: a crack from wall to wall. Only somebody who lets the board run gets over it.
    // Past it the hill stays steep for 60 m, as fast riders fly far: on the shorter landing it had, legs gave way from 23 m/s at the lip.
    l.flowJump(748, 0, 20, {10.5, 1.3, 0.5, 0.5, 3});
    l.notches = {{748, 4.5, 14, 60}};
    // Its lip hides it from above. So it breaks out of the snow as rock on both sides, and poles lead to the open middle.
    for (int side : {-1, 1}) {
        for (int i = 0; i < 4; ++i) l.boulder(745.5 + 0.8 * std::sin(i * 2.3 + side), side * (13.5 + 4.2 * i), 2.6 + 0.6 * std::sin(i * 1.9 + side));
        for (int i = 0; i < 3; ++i) l.poles.push_back({712.0 + 11 * i, side * 10.7});
    }
    l.mounds = {{380, 6, 12, 7, 0.8}, {418, -4, 12, 7, 0.9}};
    l.sections = {{0, "Top of the face", "Look before you drop. The way down is through that gap."},
                  {52, "Rock bands", "Cliff right, then cliff left. Cut between them."},
                  {158, "The keyhole", "Aim for the gap. Slow down now, there's no room inside."},
                  {214, "Inside", "Side-slip it. Small drop at the bottom, no way around.", "Stay across the hill. Small drop at the bottom, no way around."},
                  {300, "Blocks", "Breathe. Big rocks, plenty of room between them."},
                  {436, "Your call", "Cliffs right, then left. Drop them or go around."},
                  {575, "Tight trees", "Slow down. The gaps are small."},
                  {700, "The split", "Big crack, no way around. Point it and jump."},
                  {835, "Runout", "You made it. Let it run."}};
    l.wander({{0, 0}, {300, 0}, {560, 26}, {700, 6}, {870, 6}}, 0.9, 0);
    return l;
}

}  // namespace board::levels_
