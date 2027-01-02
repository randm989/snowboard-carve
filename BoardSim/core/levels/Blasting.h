// To change this run, change Levels/blasting.json. That is what is ridden. What is here is only left for when that file is missing or can't be read.
// Ground that changes under a ride: dynamite goes off ahead of the rider and leaves craters. First each on its own, then a field of them with
// three ways through it, then the road itself is blown out in front of the rider, twice, and there is a detour. The last charge blows a hole in a wall of snow. Behind it a tunnel goes down under the hill and comes out of a cliff, up into the open air.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout blasting() {
    constexpr double wall = 885, cliff = 961.5;
    Layout l;
    l.length = 1145;
    l.side = 72;
    l.seed = 14;  // puts no tree where people go around a crater
    // Steeper above each split than at it, so that all the ways are seen from there.
    l.pitch = {{0, 23}, {30, 24}, {58, 12}, {80, 11}, {170, 11}, {230, 9}, {280, 11}, {320, 15}, {365, 14}, {410, 10.5}, {600, 10.5}, {635, 16}, {670, 16}, {704, 13}, {715, 12}, {726, 20}, {743, 19}, {762, 11}, {790, 11}, {805, 12}, {816, 20}, {833, 18}, {849, 8},
               {860, 7}, {cliff - 6.5, 8}, {cliff + 7.5, 21}, {cliff + 28.5, 23}, {cliff + 73.5, 23}, {cliff + 113.5, 9}, {l.length, 8}};
    l.half = {{0, 16}, {60, 13}, {130, 12}, {170, 9}, {205, 11}, {245, 11}, {290, 9}, {350, 12}, {385, 7}, {560, 7}, {600, 10}, {660, 10}, {684, 7}, {824, 7}, {850, 9}, {862, 15}, {wall - 12, 19}};
    l.line = {{0, 0}, {285, 0}, {345, -6}, {420, 11}, {482, 0}, {546, -9}, {600, 4}, {652, -7}, {712, 0}, {722, 0}, {764, 8}, {806, 0}, {842, -8}, {882, 0}, {l.length, 0}};  // it swings with the ways that wind around it, and further than it is wide. Straight down is through the trees
    l.bankLeft = l.bankRight = {{0, 0.05}, {60, 0.16}, {290, 0.16}, {340, 0.05}, {390, 0.2}, {560, 0.2}, {610, 0.08}, {690, 0.2}, {815, 0.2}, {845, 0}};
    l.flat = {{0, 6}, {350, 7}, {385, 5}, {560, 5}, {610, 7}, {690, 5}, {815, 5}, {850, 6}};
    l.woods = {{0, 0.5}, {310, 0.5}, {360, 0.8}, {830, 0.8}, {860, 0.5}};
    l.heaped = {{wall, 0}, {wall + 9, 9}, {cliff - 2, 9}, {cliff, -4.35}};
    // The first is off to one side, to be looked at. Then they come nearer and get deeper, up to a gate between two and one in
    // the middle. A metre deep in the same width throws everybody, so wide and shallow it is.
    l.charges = {{66, 9, 5.5, 0.5}, {104, -8.5, 5.5, 0.55}, {144, 5, 5.5, 0.6}, {184, -4, 6, 0.65}, {226, 10.5, 5.5, 0.65}, {226, -10.5, 5.5, 0.65}, {264, 0, 6.5, 0.75},
                 // The crater field. In the middle two rows of them, close enough to pump from one to the next, and room between the rows for the ways that cross there.
                 {398, l.line(398), 5.5, 0.55}, {421, l.line(421), 5.5, 0.6}, {444, l.line(444), 5.5, 0.6}, {515, l.line(515), 5.5, 0.65}, {538, l.line(538), 5.5, 0.7}, {561, l.line(561), 5.5, 0.7},
                 // Beside the Fuse they go off on one side and then the other.
                 {392, -33, 3.6, 0.6}, {417, -13.5, 3.6, 0.6}, {442, -30.5, 3.6, 0.6}, {520, 27, 3.6, 0.6}, {545, 11.5, 3.6, 0.6}, {570, 29, 3.6, 0.6},
                 // The road, from edge to edge.
                 {716, 0, 4.1, 2.4}, {806, 0, 4.5, 2.4},
                 {wall + 1, 0, 6.5, 0, wall + 5.9},
                 // What patrol had left over, to the left and the right of whoever rides out.
                 {1066, 9.5, 4.5, 0.5}, {1084, -9.5, 4.5, 0.5}, {1102, 9.5, 4.5, 0.55}, {1120, -9.5, 4.5, 0.55}};

    for (Charge& c : l.charges) if (c.x == 716 || c.x == 806) { c.ramp = 1.3; c.across = 10.5 / c.radius; c.pit = 6; }

    // Two ways wind around the row in the middle and around each other, and all three meet once halfway. Then the detour winds around the road.
    l.ways.push_back({"fuse", "The Fuse", "Tight, with blasts on both sides. Keep weaving.", 335, 625, {{335, -5}, {375, -19}, {417, -23}, {445, -19}, {480, 0}, {518, 20}, {545, 23}, {580, 19}, {625, 5}}, {{335, 8}, {385, 7}, {445, 7}, {468, 11}, {496, 11}, {520, 7}, {580, 7}, {625, 8}}});
    l.ways.push_back({"patrol-road", "Patrol Road", "They don't blast their own road. It's the long way.", 335, 625, {{335, 5}, {375, 23}, {412, 30}, {440, 24}, {480, 0}, {522, -26}, {552, -34}, {588, -21}, {625, -5}}, {{335, 8}, {375, 10}, {440, 9}, {466, 12}, {498, 12}, {524, 10}, {588, 11}, {625, 8}}});
    l.ways.push_back({"detour", "Detour", "Road's out. Go around, then under the lights to the other side.", 615, 850, {{615, 3}, {650, 15}, {685, 23}, {714, 22}, {757, 0}, {803, -23.5}, {826, -20}, {850, -8}}, {{615, 8}, {685, 8}, {728, 7}, {748, 11}, {776, 11}, {796, 8}, {835, 11}, {850, 12}}});
    // Past each crossing a wall of firs stands between the lanes, so that from the open snow in the middle you see where each goes on.
    for (int k : {0, 1}) l.part(Way(l.ways[size_t(k)]), 528, 584, 0.8, 4);
    l.part(Way(l.ways[2]), 816, 842, 0.2, 3.5);

    // Patrol Road has a line of rollers on its left side, each bigger than the last, and the detour a lip where it comes back.
    const auto on = [&](const Way& w, Bit::Kind kind, double x, double off, double high, double half) { l.bits.push_back({kind, x, w.line(x) + off, high, half, std::atan((w.line(x + 2) - w.line(x - 2)) / 4)}); };
    for (int k = 0; k < 3; ++k) on(l.ways[1], Bit::Lip, k < 2 ? 385.0 + 26 * k : 548, k < 2 ? 4 : -4, 0.5 + 0.17 * k, 2.4);
    on(l.ways[2], Bit::Lip, 680, 2, 0.6, 2.2);

    // It's patrol's road: their hut and sleds at the top, lights over the road where it is about to go, and boards wherever it is closed.
    l.sights.push_back({Sight::Cottage, 50, 24, 1.1, 1, 1.8});
    for (auto [x, off, yaw] : {std::array{44.0, 20.2, 0.5}, {48.0, 22.0, 0.2}, {318.0, 17.5, 1.3}, {614.0, -27.0, -1.1}, {858.0, 22.0, 0.8}}) l.sights.push_back({Sight::Sled, x, off, yaw, 1.7, 0.2});
    for (double x : {702.0, 792.0}) l.sights.push_back({Sight::Signal, x, 0});
    for (double off : {9.6, 10.8}) l.sights.push_back({Sight::Boards, 703 + 5 * (off - 9.6), off, 1.45});
    for (int side : {-1, 1}) for (double x : {873.0, 879.0}) l.sights.push_back({Sight::Boards, x, side * (l.half(x) + 2.5), side * 0.5 + (side < 0 ? 3.14159265358979 : 0), 1.1});

    Path tunnel;
    tunnel.from = {wall + 5, 0, 0.02};
    // It dives, so that its end can climb as steeply as a kicker and still come out low enough over the slope to be landed.
    tunnel.length = 77.3;
    tunnel.pitch = {{0, 8}, {6, 8}, {24, 21.5}, {50, 21.5}, {72, -16}, {77.3, -16}};
    // Straight for the last 21 m: a bend throws people up the wall, and from there nobody leaves the lip upright.
    tunnel.turn = {{0, 0}, {10, 0}, {24, 9}, {42, -9}, {56, 0}};
    tunnel.flat = {{0, 4.2}, {14, 2}, {24, 1.6}, {60, 1.6}, {77.3, 2.4}};
    tunnel.radius = 3;
    tunnel.left = tunnel.right = {{0, 180}, {74.8, 180}, {76.8, 60}, {77.3, 40}};
    l.paths = {tunnel};

    l.sections = {{0, "Fire in the hole", "Patrol's blasting today. Crossed poles mean it's about to blow."},
                  {150, "Fresh craters", "Go around them, or stay low and soak them up."},
                  {290, "The crater field", "Pump the row in the middle, or wind around it. Everything meets halfway."},
                  {612, "Road work", "The road's about to go. Jump the holes, or take the detour. It starts on the right and crosses over."},
                  {838, "Dead end", "Yep, that's a wall. Keep your speed, it won't be there long."},
                  {cliff, "Daylight", "Flat base, eyes on the landing."},
                  {1045, "Leftovers", "They had a few left. Stay in the middle."}};
    l.wander({{0, -30}, {30, -30}, {118, 30}, {208, -28}, {300, 0}, {cliff + 78.5, 0}, {l.length, -40}});
    return l;
}

}  // namespace board::levels_
