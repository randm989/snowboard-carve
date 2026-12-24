// Land that folds. An easy, wide run through trees, so that there is time to look: far ahead the valley stands up,
// lies over the rider's head, twists and closes into a tube, and each time it is back on the ground before they get
// there. What is left of it to ride are waves and leans of a few degrees.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout folding() {
    Layout l;
    l.length = 1040;
    l.pitch = {{0, 9}, {40, 11}, {940, 11}, {1040, 7}};
    l.line = {{0, 0}, {80, 0}, {170, 9}, {270, -9}, {370, 9}, {470, -9}, {570, 7}, {670, -7}, {770, 8}, {870, -8}, {960, 0}, {1040, 0}};
    l.half = {{0, 17}, {120, 15}, {900, 15}, {1040, 20}};
    l.flat = 8;
    l.bankLeft = l.bankRight = 0.3;
    l.woods = {{0, 0.7}, {60, 0.9}, {940, 0.9}, {1040, 0.5}};

    // Far off. By 40 m before one the land has nearly settled.
    l.folds = {
        {190, 310, Curve{{0, 0}, {45, 0}, {165, 78}, {400, 78}}},                     // the end of the valley stands on end
        {350, 540, Curve{{0, 0}, {50, 0}, {105, 40}, {215, 172}, {290, 60}, {400, 0}}},  // and comes over the top, all the way back to behind the rider
        {600, 800, Curve{{0, 0}, {50, 0}, {240, 45}, {330, 0}}, Curve{{0, 0}, {50, 0}, {125, -70}, {235, 165}, {340, 0}}},  // a corkscrew that comes undone one way and then the other
        {830, 1010, Curve{{0, 0}, {60, 0}, {240, 60}, {340, 0}}, 0.0, 0.0, Curve{{0, 0}, {45, 0}, {150, 165}, {260, 165}, {340, 0}}},  // a tube
        {960, 1120, Curve{{0, 0}, {60, 0}, {140, 165}, {210, 120}, {300, 0}}},        // over the top once more, right before the finish
        {1125, 1230, Curve{{0, 80}, {90, 80}, {200, 0}}},                             // and past it a wall that stays up
    };
    // Underfoot: how far the land still tips from one spot to the next, back to level at the end of each group.
    const auto wave = [&](double x, double long_, double steep) {
        l.folds.push_back({x, x + long_ / 2, steep});
        l.folds.push_back({x + long_ / 2, x + long_, -steep});
    };
    const auto lean = [&](double x, double over, double degrees) { l.folds.push_back({x, x + over, 0.0, degrees}); };
    wave(200, 50, 7);
    wave(255, 50, 8);
    lean(330, 45, 9);
    lean(400, 60, -18);
    lean(485, 45, 9);
    wave(560, 46, 9);
    lean(615, 40, -10);
    lean(680, 60, 20);
    lean(760, 45, -10);
    wave(815, 44, 9);
    wave(865, 44, -9);
    l.swells = {{120, 700, 95, 13, 0.8}, {760, 1300, 80, 15, 1.0}};

    for (double x : {30.0, 190.0, 350.0, 600.0, 830.0}) l.gate(x);
    l.sections = {{0, "The far end stands up", "Look up. It rides like normal snow, so trust your feet."},
                  {190, "Over your head", "Small rollers now. Soak them up with your knees."},
                  {330, "It leans", "The hill tips to one side, then the other. Hold a light uphill edge."},
                  {600, "Corkscrew", "It leans again, a bit more this time. Wait for it."},
                  {815, "The tube", "Two big rollers on the way in."},
                  {960, "Flat again", "Mostly."}};
    return l;
}

}  // namespace board::levels_
