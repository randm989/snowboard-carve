// A sandbox for the physics, with nothing to teach: paths of snow through the air, a tunnel under the hill, walls
// that stand on end and a loop. The hill runs below all of it, so that a fall ends somewhere.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout impossible() {
    Layout l;
    l.length = 850;
    l.pitch = {{0, 22}, {16, 22}, {40, 24}, {70, 24}, {126, 12}, {200, 12}, {250, 7}, {300, 8}, {316, 13}, {432, 13}, {446, 34}, {453, 41}, {500, 43}, {512, 30}, {521, 10}, {535, 5}, {558, 10}, {850, 10}};
    l.side = 62;
    l.half = {{0, 12}, {90, 13}, {270, 13}, {298, 34}, {345, 44}, {408, 44}, {436, 14}, {548, 14}, {580, 30}};
    l.woods = 0.45;

    // Nobody has to leave the ground: under the ribbon through the woods, and beside the loop.
    l.ways.push_back({"solid-ground", "Solid Ground", "Snow with a hill under it. Boring, but it won't let go of you.", 20, 312, {{20, -8}, {45, -14}, {100, -22}, {150, -16}, {200, -26}, {250, -17}, {312, -8}}, {{20, 5}, {45, 7}, {290, 6}, {312, 8}}});
    l.ways.push_back({"right-side-up", "Right Side Up", "Past the loop. Still steep, still walls, no ceiling.", 405, 850, {{405, -22}, {440, -26}, {470, -23}, {552, -23}, {575, -25.4}, {597, -34.7}, {609, -37.3}, {631, -31.7}, {653, -22.8}, {665, -22.9}, {687, -31.6}, {710, -35.4}, {741, -31.5}, {850, -31}}, {{405, 16}, {440, 13}, {475, 8}, {850, 7}}});  // wide where people come in from the open snow, or they meet the trees beside it
    for (double x : {452.0, 466.0, 480.0, 494.0, 508.0, 522.0}) for (double side : {-6.5, 6.5}) l.poles.push_back({x, -23 + side});  // or nobody sees the way past the loop
    for (double lip : {128.0, 224.0}) l.flowJump(lip, lip < 200 ? -18.6 : -21.5, 7, {5, 0.7, 0.35, 0.16, 3});

    // A ribbon and a spiral that passes under itself. It breaks off, and beyond the gap there are two to land on.
    Path air;
    air.from = {14, 0, 0.02};
    air.length = 372;
    air.pitch = {{0, 21}, {12, 21}, {34, 9}, {60, 9}, {120, 9}, {140, 5.4}, {320, 5.4}, {330, 13}, {348, 12}, {364, 7}, {371, 7}};
    air.turn = Curve::through({{0, 0}, {20, 0}, {50, 35}, {95, -35}, {125, 0}, {140, 7.5}, {155, 30}, {180, 80}, {230, 180}, {280, 280}, {305, 330}, {320, 352.5}, {335, 360}, {371, 360}});
    air.roll = {{0, 0}, {125, 0}, {155, 8}, {305, 8}, {335, 0}};
    air.flat = {{0, 4}, {30, 3}, {120, 3}, {140, 4}, {335, 4}, {360, 5.5}, {371, 5.5}};
    air.radius = {{0, 6}, {120, 6}, {371, 5}};
    air.left = {{0, 0}, {20, 0}, {40, 40}, {120, 40}, {140, 75}, {320, 75}, {338, 25}, {362, 8}, {371, 0}};
    air.right = {{0, 0}, {20, 0}, {40, 40}, {330, 40}, {360, 15}, {371, 0}};
    // Two bends round walls that stand on end. Whoever goes straight on comes down here.
    Path bends;
    bends.from = {198, 4.6, 4.4};
    bends.length = 144;
    bends.pitch = {{0, 10}, {10, 7.9}, {144, 7.7}};
    bends.turn = Curve::through({{0, 0}, {8, 0}, {48, 75}, {108, -70}, {140, 0}, {144, 0}});
    bends.flat = {{0, 3}, {10, 3}, {26, 2.5}, {120, 2.5}, {142, 5}};
    bends.radius = {{0, 5}, {122, 5}, {146, 4}};
    bends.left = {{0, 0}, {13, 0}, {27, 90}, {67, 90}, {87, 25}, {122, 25}, {144, 0}};
    bends.right = {{0, 0}, {8, 10}, {52, 25}, {67, 25}, {87, 90}, {117, 90}, {142, 0}};
    // Or a beam, straight there in half the time, with nothing at the sides.
    Path beam;
    beam.from = {198, -1.6, 4.4};
    beam.length = 92;
    beam.pitch = {{0, 10}, {12, 9}, {50, 10}, {70, 12}, {92, 12}};
    beam.turn = Curve::through({{0, 0}, {12, 0}, {32, -13}, {62, 11}, {82, 0}, {92, 0}});
    beam.flat = {{0, 3.1}, {8, 2.8}, {19, 1.2}, {78, 1.2}, {91, 3}};

    // Down through the hill in a tunnel, and up out of it into the air.
    Path tunnel;
    tunnel.from = {316, 10.5, 0.02};
    tunnel.length = 130;
    tunnel.pitch = {{0, 8}, {12, 8}, {32, 30}, {69, 30}, {94, -3}, {114, -12}, {130, -19}};
    tunnel.turn = {{0, 0}, {42, 0}, {77, -32.6}, {117, 0}};
    tunnel.roll = {{0, 0}, {47, 0}, {60, -14}, {77, 0}};
    tunnel.flat = {{0, 5}, {25, 2}};
    tunnel.radius = 4;
    tunnel.left = tunnel.right = {{0, 0}, {10, 30}, {30, 90}, {42, 180}, {104, 180}, {116, 85}, {130, 20}};

    // Or past the tunnel on the left, out over the hill and round two walls.
    Path wall;
    wall.from = {318, -6.7, 0.02};  // so that its right side stands clear of whoever goes straight on between it and the tunnel
    wall.length = 100;
    wall.pitch = {{0, 11}, {100, 11}};
    wall.turn = Curve::through({{0, 0}, {10, 0}, {36, -48}, {70, 28}, {92, 0}, {100, 0}});
    wall.flat = {{0, 4.5}, {15, 2.5}, {85, 2.5}, {100, 5}};
    wall.radius = 5;
    wall.right = {{0, 0}, {8, 0}, {20, 90}, {44, 90}, {60, 20}, {80, 20}, {95, 0}};
    wall.left = {{0, 0}, {8, 15}, {44, 20}, {58, 90}, {76, 90}, {95, 0}};

    // Past the loop, for whoever would rather stay right side up: as fast, from wall to wall.
    Path swing;
    swing.from = {540, -23, 0.02};
    swing.length = 212;
    swing.pitch = {{0, 6}, {15, 9}, {212, 9.6}};
    swing.turn = Curve::through({{0, 0}, {15, 0}, {50, -26}, {100, 28}, {150, -26}, {190, 12}, {212, 0}});
    swing.flat = {{0, 6}, {20, 4}, {190, 4}, {210, 6}};
    swing.radius = 5;
    swing.right = {{0, 0}, {12, 0}, {28, 85}, {58, 85}, {75, 20}, {125, 20}, {138, 85}, {165, 85}, {185, 20}, {205, 0}};
    swing.left = {{0, 0}, {12, 20}, {60, 20}, {76, 85}, {118, 85}, {135, 20}, {165, 20}, {180, 60}, {205, 0}};

    // A landing, a loop, a pipe with a roof, one without, and a road that sways.
    Path loop;
    loop.from = {446, -8.8, -0.05};
    loop.length = 434.9;
    // A long plunge for speed, then a loop worked out for someone at its foot at 135 km/h: it presses hard where they are
    // fast and about half as hard over the top, which leaves the snow there room for the length of a board. A circle would
    // drop them.
    loop.pitch = Curve::through({{0, 34}, {8, 41}, {22, 42}, {82, 42}, {84, 41.6}, {86, 40.8}, {88.1, 39.2}, {90.1, 36.8}, {92.2, 33.5}, {94.2, 29.3}, {96.2, 24.5}, {98.2, 19.3}, {100.2, 14}, {102.2, 8.7}, {104.2, 3.3}, {106.2, -2.3}, {108.2, -8}, {110.2, -14}, {112.2, -20.2}, {114.2, -26.6}, {116.2, -33.7}, {118.3, -41.1}, {120.3, -49.2}, {122.3, -58}, {124.4, -67.7}, {126.4, -78.5}, {128.5, -90.9}, {130.5, -105.3}, {132.6, -122.3}, {134.6, -142.5}, {136.7, -166.1}, {138.7, -192}, {140.8, -217.9}, {142.8, -241.8}, {144.9, -262.9}, {146.9, -281.6}, {149, -298.3}, {151, -311.7}, {153.1, -322}, {155.1, -330}, {157.2, -336.1}, {159.2, -340.6}, {161.3, -344}, {163.3, -346.4}, {165.4, -348.1}, {167.4, -349.1}, {169.9, -350}, {216.9, -350}, {246.9, -350.8}, {288, -350}, {300, -344.5}, {313, -355.5}, {326, -344.5}, {339, -355.5}, {352, -344.5}, {365, -355.5}, {378, -344.5}, {392, -352}, {404, -350}, {414.9, -350}, {434.9, -349}});
    loop.turn = Curve::through({{0, 0}, {179.9, 0}, {204.9, 30}, {244.9, -30}, {274.9, 0}, {289.9, 0}, {297.9, 0.6}, {305.9, 3.7}, {313.9, 9.7}, {321.9, 16.1}, {329.9, 19.7}, {337.9, 18.9}, {345.9, 14.1}, {353.9, 7.4}, {361.9, 2.5}, {369.9, 1.5}, {377.9, 5}, {385.9, 11.4}, {393.9, 17.4}, {401.9, 20.7}, {409.9, 21.3}, {409.9, 21.3}});
    loop.loopFrom = 100.4; loop.loopTo = 177.4;
    loop.gateIn = 120.4; loop.gateOut = 157.4;
    loop.roll = {{0, 0}, {289.9, 0}, {314.9, 8}, {349.9, -8}, {384.9, 8}, {409.9, 0}};
    loop.flat = {{0, 6}, {82, 4}, {161.9, 4}, {179.9, 1}, {229.9, 1}, {244.9, 3}, {289.9, 4}};
    loop.radius = {{0, 2.5}, {159.9, 2.5}, {174.9, 4}, {284.9, 4}};
    loop.left = loop.right = {{0, 0}, {25, 30}, {82, 30}, {98, 0}, {165.9, 0}, {181.9, 180}, {214.9, 180}, {229.9, 88}, {269.9, 88}, {289.9, 35}, {419.9, 35}, {434.9, 0}};
    l.paths = {air, bends, tunnel, loop, beam, wall, swing};  // the first four are one way down, which PathRider takes

    // Things that forgot to fall. All beside the ways, or far enough over them.
    l.sights = {{Sight::Cottage, 146, 30, 0.7, 1, 11, 0.12}, {Sight::Snowman, 64, -9, 0.4, 1, 9, 0.3}, {Sight::Sled, 98, -12, 1.9, 2, 12, 0.5}, {Sight::Snowman, 152, -14, -0.8, 1.2, 8, -0.4}, {Sight::Cab, 232, 24, 0.9, 1, 7, 0.35},
                {Sight::Snowman, 246, -17, -0.5, 1, 6, 0.5}, {Sight::Lamp, 262, -11, 0, 1, 5, -0.35}, {Sight::Cab, 346, 27, -0.6, 1, 6, -0.5}, {Sight::Cottage, 392, 30, 1.9, 1, 8, -0.25}, {Sight::Cab, 548, 7, 0.5, 1, 17, 2.7},
                {Sight::House, 628, 26, 1.7, 1, 12, 0.2}, {Sight::Snowman, 676, 11, 1.2, 1.2, 7, 2.9}, {Sight::Sled, 712, -16, 0.3, 2, 6, 0.6}, {Sight::Lamp, 742, 18, 0.5, 1, 6, 0.5}, {Sight::Cottage, 790, -24, -1.6, 1, 9, 0.3}};

    l.sections = {{0, "Into the air", "Take the ribbon and see what holds. Or stay on the hill, on the left."},
                  {150, "It ends", "It breaks off up ahead. Land right for the big walls, left for the beam."},
                  {300, "Under or around", "The tunnel on the right leads to the loop. The walls on the left go around it."},
                  {440, "Over yourself", "Point it straight, let it run, and stay off your edges. Or keep left, past the loop.", "Point it straight and let it run. Or keep left, past the loop."},
                  {602, "Up the walls", "Ride up the side. There's no top."},
                  {672, "Unrolled", "It's rolling now. Push off the back of each one."}};
    return l;
}

}  // namespace board::levels_
