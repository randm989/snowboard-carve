// A sandbox for the physics, with nothing to teach: paths of snow through the air, a tunnel under the hill, walls
// that stand on end and a loop. The hill runs below all of it, so that a fall ends somewhere.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout impossible() {
    Layout l;
    l.length = 850;
    l.pitch = {{0, 8}, {16, 8}, {40, 24}, {70, 24}, {110, 12}, {200, 12}, {250, 7}, {300, 8}, {316, 13}, {432, 13}, {446, 34}, {453, 41}, {500, 43}, {512, 30}, {521, 10}, {535, 5}, {558, 10}, {850, 10}};
    l.half = 30;
    l.woods = 0.35;

    // Ribbons, a spiral that passes under itself, then two bends round walls that stand on end.
    Path air;
    air.from = {14, 0, 0.02};
    air.length = 504;
    air.pitch = {{0, 8}, {60, 9}, {120, 9}, {140, 5.4}, {320, 5.4}, {340, 9}, {504, 9}};
    air.turn = Curve::through({{0, 0}, {20, 0}, {50, 35}, {95, -35}, {125, 0}, {140, 7.5}, {155, 30}, {180, 80}, {230, 180}, {280, 280}, {305, 330}, {320, 352.5}, {335, 360}, {355, 360}, {395, 435}, {455, 295}, {490, 360}});
    air.roll = {{0, 0}, {125, 0}, {155, 8}, {305, 8}, {335, 0}};
    air.flat = {{0, 4}, {30, 3}, {120, 3}, {140, 4}, {355, 4}, {375, 2.5}, {470, 2.5}, {495, 5}};
    air.radius = {{0, 6}, {120, 6}, {355, 5}, {375, 5}, {470, 5}, {495, 4}};
    air.left = {{0, 0}, {20, 0}, {40, 40}, {120, 40}, {140, 75}, {320, 75}, {350, 30}, {370, 90}, {415, 90}, {435, 25}, {470, 25}, {495, 0}};
    air.right = {{0, 0}, {20, 0}, {40, 40}, {350, 40}, {400, 25}, {415, 25}, {435, 90}, {465, 90}, {490, 0}};

    // Down through the hill in a tunnel, and up out of it into the air.
    Path tunnel;
    tunnel.from = {316, 8, 0.02};
    tunnel.length = 130;
    tunnel.pitch = {{0, 8}, {12, 8}, {32, 30}, {69, 30}, {94, -3}, {114, -12}, {130, -19}};
    tunnel.turn = {{0, 0}, {30, 0}, {65, -28}, {105, 0}};
    tunnel.roll = {{0, 0}, {35, 0}, {48, -14}, {65, 0}};
    tunnel.flat = {{0, 5}, {25, 2}};
    tunnel.radius = 4;
    tunnel.left = tunnel.right = {{0, 0}, {10, 30}, {30, 90}, {42, 180}, {104, 180}, {116, 85}, {130, 20}};

    // A landing, a loop, a pipe with a roof, one without, and a road that sways.
    Path loop;
    loop.from = {446, -8.8, -0.05};
    loop.length = 434.9;
    // A long plunge for speed, then a loop worked out for someone at its foot at 135 km/h: it presses hard where they are
    // fast and about half as hard over the top, which leaves the snow there room for the length of a board. A circle would
    // drop them.
    loop.pitch = Curve::through({{0, 34}, {8, 41}, {22, 42}, {82, 42}, {84, 41.6}, {86, 40.8}, {88.1, 39.2}, {90.1, 36.8}, {92.2, 33.5}, {94.2, 29.3}, {96.2, 24.5}, {98.2, 19.3}, {100.2, 14}, {102.2, 8.7}, {104.2, 3.3}, {106.2, -2.3}, {108.2, -8}, {110.2, -14}, {112.2, -20.2}, {114.2, -26.6}, {116.2, -33.7}, {118.3, -41.1}, {120.3, -49.2}, {122.3, -58}, {124.4, -67.7}, {126.4, -78.5}, {128.5, -90.9}, {130.5, -105.3}, {132.6, -122.3}, {134.6, -142.5}, {136.7, -166.1}, {138.7, -192}, {140.8, -217.9}, {142.8, -241.8}, {144.9, -262.9}, {146.9, -281.6}, {149, -298.3}, {151, -311.7}, {153.1, -322}, {155.1, -330}, {157.2, -336.1}, {159.2, -340.6}, {161.3, -344}, {163.3, -346.4}, {165.4, -348.1}, {167.4, -349.1}, {169.9, -350}, {216.9, -350}, {246.9, -350.8}, {414.9, -350}, {434.9, -349}});
    loop.turn = Curve::through({{0, 0}, {179.9, 0}, {204.9, 30}, {244.9, -30}, {274.9, 0}, {289.9, 0}, {297.9, 0.6}, {305.9, 3.7}, {313.9, 9.7}, {321.9, 16.1}, {329.9, 19.7}, {337.9, 18.9}, {345.9, 14.1}, {353.9, 7.4}, {361.9, 2.5}, {369.9, 1.5}, {377.9, 5}, {385.9, 11.4}, {393.9, 17.4}, {401.9, 20.7}, {409.9, 21.3}, {409.9, 21.3}});
    loop.loopFrom = 100.4; loop.loopTo = 177.4;
    loop.gateIn = 120.4; loop.gateOut = 157.4;
    loop.roll = {{0, 0}, {289.9, 0}, {314.9, 8}, {349.9, -8}, {384.9, 8}, {409.9, 0}};
    loop.flat = {{0, 6}, {82, 4}, {161.9, 4}, {179.9, 1}, {229.9, 1}, {244.9, 3}, {289.9, 4}};
    loop.radius = {{0, 2.5}, {159.9, 2.5}, {174.9, 4}, {284.9, 4}};
    loop.left = loop.right = {{0, 0}, {25, 30}, {82, 30}, {98, 0}, {165.9, 0}, {181.9, 180}, {214.9, 180}, {229.9, 88}, {269.9, 88}, {289.9, 35}, {419.9, 35}, {434.9, 0}};
    l.paths = {air, tunnel, loop};

    l.sections = {{0, "Into the air", "Nothing here makes sense. See what holds."},
                  {318, "Under the hill", "Stay low and let it carry you up and out."},
                  {446, "Over yourself", "Point it straight, let it run, and stay off your edges.", "Point it straight and let it run."},
                  {602, "The pipe", "Ride up the wall. There's no top."}};
    return l;
}

}  // namespace board::levels_
