// Flat boards on metal, and quiet landings. Boxes wind down the left, jumps run down the right.
// Every feature stands on even snow. Between them the hill leans, so a rider must use an edge
// and then let go of it in time.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout park() {
    Layout l;
    l.length = 350;
    l.startY = -6;
    // Easy up to each lip, steeper where the bigger jumps land.
    l.pitch = {{100, 10}, {129, 6.2}, {165, 6.5}, {182, 6.5}, {192, 9.5}, {206, 6.2}, {236, 6.5}, {267, 6.5}, {281, 12}, {306, 7}};
    l.tilt = {{114, 0}, {136, 0.045}, {152, 0}, {197, 0}, {212, -0.045}, {229, 0}};
    // The line runs over the boxes.
    l.line = {{0, -6}, {58, -6}, {94, -12}, {119, -12}, {147, -6.5}, {188, -6.5}, {235, -10.5}, {262, -10.5}, {305, -6}};
    l.half = 8.0;
    l.box(45, -6, 9, 1.6, 0.3);
    l.box(109, -12, 9, 2.8, 0.18);
    l.box(175, -6.5, 10, 2.4, 0.18);
    l.box(248, -10.5, 11, 1.8, 0.35);
    l.jump(50, 6, 6, 0.5);
    l.jump(115, 6, 15, 0.65, 6);
    l.jump(184, 6, 21, 0.85, 6);
    l.jump(270, 6, 27, 1.1, 6);
    // Two poles at every lip and at the near end of every box.
    l.poles = {{50, 3}, {50, 9}, {115, 2.5}, {115, 9.5}, {184, 2.5}, {184, 9.5}, {270, 2.5}, {270, 9.5},
               {45, -7.8}, {45, -4.2}, {109, -14.4}, {109, -9.6}, {175, -8.7}, {175, -4.3}, {248, -12.3}, {248, -8.7}};
    // Trees along both sides show how the hill leans.
    for (auto [x, y] : {std::pair{104.0, -29.0}, {113, 25}, {117, -26}, {121, -32}, {134, 28}, {139, 23}, {149, -27}, {153, -34}, {166, 27}, {178, -30},
                        {186, 24}, {191, 30}, {197, -34}, {213, 26}, {217, -29}, {223, -36}, {239, 30}, {246, 24}, {261, -31}, {283, 27}, {290, -27}, {312, 24}})
        l.tree(x, y);
    l.sections = {{0, "Boxes left, jumps right", "Ride metal flat. Any edge slides out."},
                  {58, "Turn, then flatten", "Finish the turn early. Meet the metal with quiet feet."},
                  {118, "The hill leans", "Hold a light edge, then let it go before the box."},
                  {188, "The other way", "Same again, on the other edge. The last box is narrow."}};
    return l;
}

}  // namespace board::levels_
