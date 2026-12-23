// A light touch: hard morning snow with icy stretches.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout frost() {
    Layout l;
    l.length = 440;
    l.pitch = {{0, 7}, {60, 9}, {440, 9}};
    l.line = {{0, 0}, {90, 8}, {190, -8}, {290, 8}, {390, -8}, {440, 0}};
    l.half = 18.0;
    l.bankLeft = l.bankRight = 0.15;
    l.woods = 0.5;
    l.patches = {{70, 105, -10, 25, surfaces::ice(), 0.4}, {160, 215, -30, 5, surfaces::ice(), 0.6}, {270, 340, -40, 40, surfaces::ice(), 0.8}};
    l.sections = {{0, "Hard snow", "Look for the blue. Do your turning before it."},
                  {260, "Ice", "Flat board, small edge, small lean. Wait it out."}};
    return l;
}

}  // namespace board::levels_
