// Ground that won't lie still, one kind of move after another, each to be placed in any other level: a side of the run that curls up into a wall,
// waves that come up ahead, snow that bursts and hangs in the air, and at last the whole land rolling right over.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout restless() {
    Layout l;
    l.length = 1560;
    l.pitch = {{0, 9}, {40, 11}, {140, 13}, {420, 13}, {475, 15.5}, {594, 15.5}, {650, 11}, {1460, 11}, {1560, 7}};  // steeper under the waves, or somebody who stops in a trough stays there
    l.line = {{0, 0}, {60, 0}, {150, 7}, {260, -7}, {370, 7}, {470, 0}, {620, 0}, {730, -6}, {830, 5}, {930, 0}, {1380, 0}, {1470, 6}, {1560, 0}};
    l.half = {{0, 17}, {120, 15}, {1460, 15}, {1560, 20}};
    l.flat = 8;
    l.bankLeft = l.bankRight = 0.2;
    l.woods = {{0, 0.7}, {60, 0.85}, {1460, 0.8}, {1560, 0.5}};

    l.walls(170, 280, -1);
    l.walls(290, 410, 1);
    l.waves(480, 3, 38, 2.7);

    // The first beside the run, to be looked at. Then through the middle, the last two with a wave to fly off.
    const auto burst = [&](double x, double off, double wide, double deep, double ramp = 0) {
        Charge c{x, l.line(x) + off, wide, deep};
        c.hangs = true;
        c.ramp = ramp;
        l.charges.push_back(c);
    };
    burst(655, 9, 5.5, 0.55);
    burst(712, -7, 5.5, 0.6);
    burst(765, 2, 6, 0.6);
    burst(825, 0, 5.5, 0.6, 0.8);
    burst(885, 0, 5.5, 0.6, 0.9);

    // Trees that fold across the way: one alone with a long warning, then from both sides, quicker.
    const auto tree = [&](double x, double off, double shake, double folds) { l.snaps.push_back({x, l.line(x) + off, off > 0 ? -1.0 : 1.0, shake, folds}); };
    tree(452, 8.5, 1.3, 0.4);
    tree(1408, -9.5, 0.9, 0.30);
    tree(1440, 9.5, 0.8, 0.28);
    tree(1472, -9.5, 0.7, 0.25);

    l.corkscrew(1030, 1330);

    for (double x : {170.0, 290.0, 480.0, 1030.0, 1330.0}) l.gate(x);
    l.sections = {{0, "Restless ground", "Something's off up here. Keep your eyes ahead."},
                  {150, "A wall", "One side's coming up. Carve up it and back."},
                  {285, "And another", "Other side now."},
                  {425, "Watch that tree", "It shakes first. Then keep clear of the side it falls to."},
                  {470, "Waves", "Soak them up, or let one throw you."},
                  {600, "It bursts", "Ride straight through the snow. It isn't going anywhere."},
                  {790, "Off the crest", "Flat base, up the wave and over the hole."},
                  {960, "Right over", "The snow's got you. Ride it like any other slope."},
                  {1375, "The trees too", "A shake is your only warning."},
                  {1485, "Quiet again", "Let it run."}};
    return l;
}

}  // namespace board::levels_
