// Timing: a race course built like the real ones. FIS cross courses are about 1,000 m long, fall 8 to 12 degrees,
// take about a minute, and string some twenty features together: a straight start over rollers, turns of
// about a right angle against walls of snow, and rollers and jumps wherever the line runs straight, the last one
// square to the finish. Each wall stands only on the outside of its turn and has a top: too fast or without an
// edge, a rider goes over it into the trees.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    Layout l;
    l.length = 960;
    l.wild = {9, 0, 0, 8.1};
    // Steep out of the gate and over the rollers, so that nobody gets stuck between two, never level on the way up to a lip, steeper where the jumps land.
    l.pitch = {{0, 13}, {30, 11}, {88, 11}, {110, 9}, {272, 9}, {290, 11}, {322, 11}, {345, 11}, {353, 18}, {359, 18}, {378, 9}, {540, 9}, {556, 11}, {588, 11}, {615, 11}, {623, 19}, {626, 19}, {644, 9}, {845, 9}, {860, 11.5}, {885, 11.5}, {912, 11}, {918, 20}, {923, 20}, {942, 8}};
    // Level where the lift lets people off, then the first rollers lean across the hill and tip over whoever only stands there.
    l.tilt = {{14, 0}, {32, 0.15}, {60, 0.15}, {90, 0}};
    // Level keys side by side are the straights; the keys between them are the middles of the turns.
    struct Turn { double x, y; };
    const Turn turns[] = {{148, -17}, {212, 17}, {276, -14}, {441, 17}, {504, -17}, {698, 17}, {762, -17}, {823, 14}};
    l.line = {{0, 0}, {106, 0}, {148, -17}, {212, 17}, {276, -14}, {375, -14}, {441, 17}, {504, -17}, {548, 0}, {650, 0}, {698, 17}, {762, -17}, {823, 14}, {858, 0}, {960, 0}};
    l.half = 9.0;
    l.flat = 1.0;
    l.shoulder = 3;
    std::vector<Curve::Key> left{{0, 0.12}}, right{{0, 0.12}}, wall{{0, 0}};
    for (const Turn& t : turns) {
        std::vector<Curve::Key>& outside = t.y < 0 ? left : right;
        for (const Curve::Key& k : {Curve::Key{t.x - 30, 0.12}, {t.x - 8, 0.75}, {t.x + 10, 0.75}, {t.x + 32, 0.12}}) outside.push_back(k);
        for (const Curve::Key& k : {Curve::Key{t.x - 28, 0}, {t.x - 6, t.y < 0 ? 5.0 : -5.0}, {t.x + 6, t.y < 0 ? 5.0 : -5.0}, {t.x + 28, 0}}) wall.push_back(k);
        for (double x : {t.x - 14, t.x, t.x + 14}) l.poles.push_back({x, l.line(x) - (t.y < 0 ? -1 : 1) * 4.5});  // on the inside
    }
    l.bankLeft = left;
    l.bankRight = right;
    l.wall = wall;  // the way round is part of the way up it
    l.woods = {{60, 0}, {110, 0.8}};
    l.marked = true;
    // Heights and spacings vary, as on real courses, so there is no one rhythm to settle into.
    l.rollers = {{22, 1, 14, 0.6}, {38, 1, 11, 0.4}, {52, 1, 16, 0.8}, {72, 2, 10, 0.4},
                 {290, 2, 11, 0.45}, {316, 1, 14, 0.6},
                 {556, 1, 12, 0.5}, {570, 2, 10, 0.4},
                 {862, 1, 15, 0.65}, {879, 1, 11, 0.4}};
    for (const Rollers& r : l.rollers) for (int i = 0; i < r.count; ++i) for (double s : {-1.0, 1.0})  // poles at each crest, which is hard to see from above
        l.poles.push_back({r.x0 + (i + 0.5) * r.spacing, l.line(r.x0) + s * 5});
    // Racers take these at speed, so all of them give half a second of air or more: two are one long bump, and at the one between
    // them the landing is the back of a second bump behind a gap.
    l.flowJump(344, -14, 12, {10.5, 1.6, 1.5, 0.25, 2});
    l.flowJump(614, 0, 12, {10.5, 1.35, 1.5, 0.25, 2, 3.2, 0.15});
    l.flowJump(911, 0, 12, {9, 1.3, 1.5, 0.25, 2});
    l.sections = {{0, "Out of the gate", "Absorb the rollers. They come in different sizes."},
                  {92, "The big banks", "Ride up the wall on edge. Change edges between the banks.", "Ride up the wall. Start turning back between the banks."},
                  {282, "Rollers and a jump", "Stay quiet over the lip. The far side catches you."},
                  {372, "Two more walls", "Start each turn early, before the bank does it for you."},
                  {545, "The middle straight", "More rollers, then a double. Land on the back of the second bump."},
                  {648, "Three in a row", "Left, right, left. Carry your speed."},
                  {850, "Last jump", "Land it straight. The finish line is right there."}};
    return l;
}

}  // namespace board::levels_
