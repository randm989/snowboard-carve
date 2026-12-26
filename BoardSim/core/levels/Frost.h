// A light touch: hard morning snow with icy stretches.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout frost() {
    Layout l;
    l.length = 480;
    l.pitch = {{0, 6}, {50, 7.4}, {430, 7.4}, {480, 6}};
    l.line = {{0, 0}, {60, 8}, {130, -10}, {200, 10}, {270, -11}, {340, 11}, {415, -10}, {480, 0}};
    l.half = 11.0;
    l.bankLeft = {{0, 0.1}, {215, 0.1}, {250, 0.3}, {290, 0.3}, {325, 0.1}};
    l.bankRight = 0.1;
    l.woods = 1.0;
    const Surface ice = surfaces::ice();
    // Each place is one main patch and smaller ones trailing from it, so that no edge is straight.
    l.patches = {
        // between two bends
        {84, 106, -14, 16, ice, 0.5, 6}, {78, 90, 2, 12, ice, 0.4, 6}, {100, 113, -20, -6, ice, 0.5, 6}, {92, 100, 14, 24, ice, 0.6, 5},
        // and again, a little harder
        {154, 178, -18, 14, ice, 0.6, 6}, {147, 160, -12, -2, ice, 0.4, 6}, {172, 186, 4, 18, ice, 0.5, 6}, {160, 169, -28, -16, ice, 0.6, 5},
        // round the outside of a bend, with a low bank to lean on
        {248, 288, -26, 0, ice, 0.55, 6}, {238, 256, -12, 4, ice, 0.4, 6}, {262, 280, -4, 8, ice, 0.4, 6}, {284, 299, -16, -4, ice, 0.4, 6},
        // a long sheet
        {358, 404, -22, 18, ice, 0.65, 6}, {347, 364, 0, 16, ice, 0.4, 6}, {368, 384, 14, 27, ice, 0.6, 5}, {400, 420, -24, -8, ice, 0.5, 6}, {380, 396, -34, -18, ice, 0.6, 5}};
    for (double x : {82, 152, 242, 352}) l.gate(x);  // the ice is faint from far off, so poles stand where it begins
    l.sections = {{0, "Firm snow", "Ice starts at the poles. Finish your turn before you hit it."},
                  {120, "Flat across", "Ease the board almost flat and just let it glide over.", "Point it straight and just let it glide over."},
                  {215, "Icy corner", "A touch of edge and a light lean. The bank does the rest.", "Steer gently. The bank does the rest."},
                  {320, "Long ice", "Get your turn done on the snow. Then just ride it out."}};
    l.wander({{0, 0}, {60, 0}, {200, 42}, {340, -40}, {480, 42}});
    l.crossing("pinch", "Coffee Run", "Crosses the run halfway down. Look uphill first.", 80, 430, {{175, -24}, {270, 0}, {350, 24}});
    return l;
}

}  // namespace board::levels_
