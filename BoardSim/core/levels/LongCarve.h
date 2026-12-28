// Linked turns down a wide run. Evenly timed bends, each with a bank of snow and trees on its
// outside, that get tighter and a little faster, then open out.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout longCarve() {
    Layout l;
    l.length = 560;
    l.wild = {13, 0.55, 0.5, 4.4, true, 0.6};
    l.islands = {{88, 1, 62, 15, 10}, {322, -1, 74, 14, 9}};
    l.pitch = {{0, 7.5}, {40, 6.5}, {180, 6.5}, {300, 8}, {430, 9}, {500, 8}, {560, 6}};
    // Each key is the outermost point of a bend.
    const std::vector<Curve::Key> bends = {{65, 7}, {130, -9}, {190, 11}, {248, -12.5}, {304, 13}, {358, -13}, {411, 13}, {470, -8}};
    std::vector<Curve::Key> line = {{0, 0}}, left = {{0, 0.1}}, right = {{0, 0.1}};
    for (const Curve::Key& b : bends) {
        const bool goesRight = b.value > 0;
        line.push_back(b);
        (goesRight ? right : left).push_back({b.x, 0.38});
        (goesRight ? left : right).push_back({b.x, 0});
    }
    line.push_back({560, 0});
    l.line = line;
    l.bankLeft = left;
    l.bankRight = right;
    l.half = {{0, 16}, {130, 13}, {190, 11}, {248, 8.5}, {411, 9}, {520, 18}};
    l.flat = 7.0;
    l.woods = {{0, 0.5}, {130, 0.9}, {430, 0.9}, {520, 0.5}};
    for (const Curve::Key& b : bends) for (double x : {b.x - 7, b.x, b.x + 7}) l.poles.push_back({x, l.line(x) + (b.value > 0 ? 1 : -1) * l.half(x)});
    // Trees at the inside of the tighter bends close the straight way down.
    for (const Curve::Key& b : bends) if (b.x > 150 && b.x < 450) for (double x : {b.x - 6, b.x, b.x + 6}) l.tree(x, l.line(x) - (b.value > 0 ? 1 : -1) * (l.half(x) + 1.5));
    l.sections = {{0, "First bend", "Lean first, then let the edge follow.", "Steer in early and let the bank help."},
                  {95, "And back", "Stand up through the flat, then lean the other way.", "Straighten out through the flat, then turn the other way."},
                  {220, "Find the rhythm", "Start each turn before the bank, not on it."},
                  {425, "Let it run", "Long, mellow turns to the bottom."}};
    // A herd in the clearing that the last tight bend points at.
    l.sights = {{Sight::Elk, 494, 22, 2.6}, {Sight::Elk, 501, 27, 3.4, 0.9}, {Sight::Elk, 507, 23, -2.4, 0.95}, {Sight::Elk, 512, 33, 1.7, 0.8}, {Sight::Elk, 491, 33, 2.9, 0.75}};
    l.wander({{0, 0}, {40, 0}, {150, 34}, {205, 40}, {355, -42}, {425, -30}, {505, 18}, {560, 40}});
    l.crossing("crossover", "The Crossover", "Cuts back across the run. Look uphill before you cross.", 75, 420, {{165, -22}, {262, 0}, {345, 22}});
    l.arch(Sight::Bent, 194, 0, 1.1);
    l.breakUp(48, l.length - 30, 58, 20, {});
    return l;
}

}  // namespace board::levels_
