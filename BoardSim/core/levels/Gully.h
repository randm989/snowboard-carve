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
    l.bankLeft = l.bankRight = {{0, 0.35}, {220, 0.35}, {308, 0.6}, {396, 0.6}, {440, 0.3}};
    l.woods = 1.0;
    l.sections = {{0, "Low walls", "Ride up the wall. Turn at the top. Let it bring you back down."},
                  {130, "Wall to wall", "Switch edges in the middle, while the snow is flat.", "Start the next turn in the middle, while the snow is flat."},
                  {225, "High walls", "Quicker now. Bend your knees and lean in off each wall.", "Quicker now. Turn just before the top of each wall."}};
    l.wander({{0, 0}, {30, 0}, {120, 28}, {185, 36}, {325, -38}, {370, -24}, {440, 40}});
    return l;
}

}  // namespace board::levels_
