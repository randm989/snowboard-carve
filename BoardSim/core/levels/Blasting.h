// Ground that changes under a ride: dynamite goes off ahead of the rider and leaves craters, and the last charge blows a
// hole in a wall of snow. Behind it a tunnel goes down under the hill and comes out of a cliff, up into the open air.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout blasting() {
    constexpr double wall = 345, cliff = 421.5;
    Layout l;
    l.length = 605;
    l.pitch = {{0, 9}, {30, 11}, {170, 11}, {230, 8}, {315, 7}, {415, 8}, {429, 23}, {495, 23}, {535, 9}, {605, 8}};
    l.half = {{0, 16}, {50, 12}, {300, 12}, {wall - 12, 19}};
    l.bankLeft = l.bankRight = {{0, 0.05}, {60, 0.16}, {290, 0.16}, {320, 0}};
    l.flat = 6;
    l.woods = 0.5;
    l.heaped = {{wall, 0}, {wall + 9, 9}, {cliff - 2, 9}, {cliff, -4.6}};
    // The first is off to one side, to be looked at. Then they come nearer and get deeper, up to a gate between two and one in
    // the middle. A metre deep in the same width throws everybody, so wide and shallow it is.
    l.charges = {{66, 10, 5.5, 0.5}, {104, -9, 5.5, 0.55}, {144, 6, 5.5, 0.6}, {184, -4, 6, 0.65}, {226, 10.5, 5.5, 0.65}, {226, -10.5, 5.5, 0.65}, {264, 0, 6.5, 0.75},
                 {wall + 1, 0, 6.5, 0, wall + 5.9}};

    Path tunnel;
    tunnel.from = {wall + 5, 0, 0.02};
    // It dives, so that its end can climb as steeply as a kicker and still come out low enough over the slope to be landed.
    tunnel.length = 77.5;
    tunnel.pitch = {{0, 8}, {6, 8}, {24, 22.5}, {50, 22.5}, {73, -20}, {77.5, -20}};
    tunnel.turn = {{0, 0}, {10, 0}, {28, 11}, {52, -9}, {70, 0}};
    tunnel.flat = {{0, 4.2}, {14, 2}, {24, 1.6}, {60, 1.6}, {77.5, 2.4}};
    tunnel.radius = 3;
    tunnel.left = tunnel.right = {{0, 180}, {75, 180}, {77, 60}, {77.5, 40}};
    l.paths = {tunnel};

    l.sections = {{0, "Fire in the hole", "Patrol's blasting today. Crossed poles mean it's about to blow."},
                  {150, "Fresh craters", "Go around them, or stay low and soak them up."},
                  {290, "Dead end", "Yep, that's a wall. Keep your speed, it won't be there long."},
                  {cliff, "Daylight", "Flat base, eyes on the landing."}};
    l.wander({{0, -30}, {30, -30}, {118, 30}, {208, -28}, {300, 0}, {500, 0}, {605, -40}});
    return l;
}

}  // namespace board::levels_
