// Timing: banked turns with rollers between them, and one bank scraped to ice. The first bank is
// steep enough to turn a rider who only leans. Each one after it is lower, so more of the turn has
// to come from an edge, and a rider without one runs over the top into the trees.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    Layout l;
    l.length = 400;
    l.pitch = 7.0;
    l.line = {{0, 0}, {33.5, 10.5}, {82.5, -12}, {137.5, 12}, {192.5, -12}, {247.5, 12}, {302.5, -12}, {357.5, 12}, {400, 0}};
    l.half = 9.0;
    l.bankLeft = l.bankRight = {{60, 0.504}, {150, 0.3}, {250, 0.15}};
    l.woods = {{60, 0}, {75, 0.9}};
    l.marked = true;
    l.rollers = {{92, 3, 10, 0.2}, {202, 3, 10, 0.2}, {312, 3, 10, 0.2}};
    l.patches = {{236, 262, -45, 45, surfaces::ice(), 0.6}};
    l.sections = {{0, "Into the bank", "Let the bank turn you."}, {75, "Lower banks", "The banks turn you less now. Set an edge, and change it over the bumps."},
                  {200, "Icy bank", "Set your edge before the grey ice, then hold it still."},
                  {285, "Keep the beat", "Bank, bumps, bank. Start each turn a little early."}};
    return l;
}

}  // namespace board::levels_
