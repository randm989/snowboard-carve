// Pressure: a natural half pipe that carries you from wall to wall.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout gully() {
    Layout l;
    l.length = 440;
    l.wild = {10, 0.5, 0.25, 7.7};
    l.pitch = {{0, 6}, {40, 7.5}, {220, 7.5}, {270, 8.5}, {396, 8.5}, {440, 6}};
    // Three broad bends between low walls, then five tight ones between high walls.
    l.line = {{0, 0}, {35, 0}, {95, 7}, {160, -8}, {220, 10}, {264, -12}, {308, 12}, {352, -12}, {396, 12}, {440, 0}};
    l.half = {{0, 8}, {110, 8}, {220, 9.5}, {308, 11}};
    l.flat = {{0, 0}, {110, 0}, {220, 5}};
    l.bankLeft = {{0, 0.35}, {220, 0.35}, {308, 0.6}, {396, 0.6}, {440, 0.3}};
    l.bankRight = {{0, 0.35}, {190, 0.35}, {212, 0}, {240, 0}, {275, 0.6}, {372, 0.6}, {396, 0}, {425, 0}, {440, 0.3}};  // open where the way through the arch leaves and comes back
    l.woods = 1.0;
    l.sections = {{0, "Low walls", "Ride up the wall. Turn at the top. Let it bring you back down."},
                  {130, "Wall to wall", "Switch edges in the middle, while the snow is flat.", "Start the next turn in the middle, while the snow is flat."},
                  {225, "High walls", "Quicker now. Bend your knees and lean in off each wall.", "Quicker now. Turn just before the top of each wall."}};
    l.wander({{0, 0}, {30, 0}, {120, 28}, {185, 36}, {325, -38}, {370, -24}, {440, 40}});
    // A way past the tight bends, through an arch in the rock. It goes on where the run swings away from it.
    l.ways.push_back({"gate", "Stone Gate", "Through the rock. Shorter, and straighter.", 214, 420, {{214, 34}, {262, 15}, {325, 7}, {372, 11}, {420, 30}}, {{214, 5}, {300, 4.5}, {350, 4.5}, {420, 6}}});
    l.sights = {{Sight::Arch, 325, 7 - l.line(325)}};
    l.arch(Sight::Bent, 152, 0, 1);
    l.pitchOver(200);
    l.breakUp(40, l.length - 30, 52, 7, {1, 0.8, 1.2, 0, 1.2, 0.7, 0.6, 0});
    return l;
}

}  // namespace board::levels_
