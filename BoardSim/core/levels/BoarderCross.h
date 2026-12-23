// Timing: banked turns with rollers between them, and one bank scraped to ice.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    Layout l;
    l.length = 400;
    l.pitch = 7.0;
    l.line = {{0, 0}, {33.5, 10.5}, {82.5, -12}, {137.5, 12}, {192.5, -12}, {247.5, 12}, {302.5, -12}, {357.5, 12}, {400, 0}};
    l.half = 9.0;
    l.bankLeft = l.bankRight = 0.504;
    l.marked = true;
    l.rollers = {{92, 3, 10, 0.2}, {202, 3, 10, 0.2}, {312, 3, 10, 0.2}};
    l.patches = {{236, 262, -45, 45, surfaces::ice(), 0.6}};
    l.sections = {{0, "Into the bank", "Let the bank turn you."}, {75, "Bumps", "Change edges over the bumps, before the next bank."},
                  {200, "Icy bank", "Set your edge before the grey ice, then hold it still."},
                  {285, "Keep the beat", "Bank, bumps, bank. Start each turn a little early."}};
    return l;
}

}  // namespace board::levels_
