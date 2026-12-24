// A sandbox for the physics, with nothing to teach: paths of snow through the air, a tunnel under the hill, walls
// that stand on end and a loop. The hill runs below all of it, so that a fall ends somewhere.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout impossible() {
    Layout l;
    l.length = 790;
    l.pitch = {{0, 8}, {16, 8}, {40, 24}, {70, 24}, {110, 12}, {200, 12}, {250, 7}, {300, 8}, {316, 13}, {432, 13}, {446, 34}, {453, 41}, {466, 42}, {482, 26}, {515, 9}, {600, 10}, {790, 10}};
    l.half = 30;
    l.woods = 0.35;

    // Ribbons, a spiral that passes under itself, then two bends round walls that stand on end.
    Path air;
    air.from = {14, 0, 0.02};
    air.length = 434;
    air.pitch = {{0, 8}, {60, 9}, {434, 9}};
    air.turn = {{0, 0}, {20, 0}, {50, 35}, {95, -35}, {125, 0}, {265, 360}, {285, 360}, {325, 435}, {385, 295}, {420, 360}};
    air.roll = {{0, 0}, {125, 0}, {175, 35}, {215, 35}, {265, 0}};
    air.flat = {{0, 4}, {30, 3}, {120, 3}, {140, 4}, {285, 4}, {305, 2.5}, {400, 2.5}, {425, 5}};
    air.radius = {{0, 6}, {120, 6}, {285, 5}, {305, 5}, {400, 5}, {425, 4}};
    air.left = {{0, 0}, {20, 0}, {40, 40}, {120, 40}, {140, 75}, {250, 75}, {280, 30}, {300, 90}, {345, 90}, {365, 25}, {400, 25}, {425, 0}};
    air.right = {{0, 0}, {20, 0}, {40, 40}, {280, 40}, {330, 25}, {345, 25}, {365, 90}, {395, 90}, {420, 0}};

    // Down through the hill in a tunnel, and up out of it into the air.
    Path tunnel;
    tunnel.from = {316, 8, 0.02};
    tunnel.length = 130;
    tunnel.pitch = {{0, 8}, {12, 8}, {32, 30}, {69, 30}, {94, -5}, {114, -10}, {130, -7}};
    tunnel.turn = {{0, 0}, {30, 0}, {65, -28}, {105, 0}};
    tunnel.roll = {{0, 0}, {35, 0}, {48, -14}, {65, 0}};
    tunnel.flat = {{0, 5}, {25, 2}};
    tunnel.radius = 4;
    tunnel.left = tunnel.right = {{0, 0}, {10, 30}, {30, 90}, {42, 180}, {104, 180}, {116, 85}, {130, 20}};

    // A landing, a loop, a pipe with a roof, one without, and a road that leans further than it should.
    Path loop;
    loop.from = {446, -8.8, -0.05};
    loop.length = 350;
    // The loop is worked out to press the same all the way round for someone who comes in at 95 km/h: wide where they are
    // fast and tight at the top, where a circle would drop them.
    loop.pitch = Curve::through({{0, 34}, {8, 41}, {22, 42}, {32, 33}, {42, 25}, {50, 18}, {62, 10}, {66, 7.3}, {70, -1}, {74, -12.9}, {78, -26.5}, {82, -43.8}, {86, -69.6}, {90, -123.5}, {94, -218.1}, {98, -269.5}, {102, -291.2}, {106, -304}, {110, -313}, {117, -341}, {125, -350}, {172, -350}, {202, -350.8}, {330, -350}, {350, -349}});
    loop.turn = {{0, 0}, {135, 0}, {160, 30}, {200, -30}, {230, 0}};
    loop.loopFrom = 60; loop.loopTo = 122;
    loop.gateIn = 80; loop.gateOut = 103.5;
    loop.roll = {{0, 0}, {245, 0}, {265, 35}, {285, -35}, {305, 40}, {332, 0}};
    loop.flat = {{0, 6}, {50, 4}, {112, 4}, {135, 1}, {185, 1}, {200, 3}, {245, 4}};
    loop.radius = {{0, 2.5}, {115, 2.5}, {130, 4}, {240, 4}};
    loop.left = loop.right = {{0, 0}, {25, 30}, {50, 30}, {68, 0}, {121, 0}, {137, 180}, {170, 180}, {185, 88}, {225, 88}, {245, 35}, {335, 35}, {350, 0}};
    l.paths = {air, tunnel, loop};

    l.sections = {{0, "Into the air", "Nothing here is fair. See what holds."},
                  {318, "Under the hill", "Stay low and let it carry you up and out."},
                  {446, "Over yourself", "Point it straight, keep it flat and lean all the way back."},
                  {582, "The pipe", "Ride up the wall. There is no top."}};
    return l;
}

}  // namespace board::levels_
