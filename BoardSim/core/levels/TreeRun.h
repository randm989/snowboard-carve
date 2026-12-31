// Looking ahead: a packed track, one rider wide, that dodges from tree to tree. It is slow and it is tight. Only its
// bends are banked. Drops, gaps, humps and boulders keep it busy, three ways lead out to the open run beside it, and it ends in
// a dip and a kicker back onto that.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout treeRun() {
    Layout l;
    l.length = 400;
    l.wild = {7, 0, 0, 9.9};
    // It begins steep, like the start of a boarder cross (Josh, 2026-12-30), and falls away again behind the last kicker.
    l.pitch = {{0, 18}, {5, 18}, {15, 6.5}, {30, 6.5}, {40, 6}, {60, 6.4}, {90, 6.8}, {300, 6.8}, {318, 6.5}, {334, 7}, {341, 11}, {350, 11}, {372, 7}};
    l.snow = surfaces::untouched;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}};
    // The bends come closer together and get tighter on the way down.
    l.line = l.treeRun(0.0, 44, 318, {{{60, 20.4}, {170, 18}, {280, 16.8}}, {{60, 0.037}, {170, 0.052}, {280, 0.056}}, 11, 2.3, 18, 0.95}, l.pieces);
    l.carved = {{26, 0}, {42, 1}};
    l.kicker = 340;
    // The open run beside it, and three ways to it for whoever has had enough.
    const Curve open = {{14, 4}, {38, 16}, {68, 28}, {110, 36}, {250, 36}, {320, 30}, {372, 10}};
    l.ways.push_back({"road", "The Easy Way", "Groomed all the way. The trees will still be there.", 16, 372, open, {{16, 5}, {70, 9}, {320, 9}, {372, 7}}, surfaces::groomed, false, 0, false});
    for (double x : {100.0, 170.0, 238.0}) l.cutBack(l.line, open, 9.0, x);
    l.half = {{28, 34}, {48, 2.6}, {318, 2.6}, {338, 5}, {352, 26}};
    l.woods = {{34, 0.2}, {52, 0.85}, {338, 0.85}, {356, 0.1}};
    l.patches = {{-60, 14, -60, 60, surfaces::groomed}, {336, 460, -45, 45, surfaces::groomed}};
    l.sections = {{0, "Into the trees", "Find the packed track. It's one board wide."},
                  {60, "Let the banks turn you", "Look where the track goes next. Your feet will follow."},
                  {200, "Speeding up", "The corners come up faster now. Look two ahead."},
                  {305, "Back onto the run", "Stay straight and loose. The trees open up ahead."}};
    return l;
}

}  // namespace board::levels_
