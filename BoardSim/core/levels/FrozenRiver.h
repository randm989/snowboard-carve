// Flat on ice, straight off lips: a frozen river lies sunk into the hill and snakes across the run, over and over. Above each
// crossing the hill is steep and at the ice it is not, so that a rider looks down on the river and can pick a way over it.
// First a ramp worn down to the ice, for everybody. Then a kicker with a ramp beside it. Then the choice is the river itself: down
// in its bed between the banks, or along the bank above it. It ends with one more kicker, and a ramp beside it.
// It always crosses aslant, so that its bed goes down toward the ramp: nobody who ends up on the ice is stuck there.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout frozenRiver() {
    Layout l;
    l.length = 1080;
    l.wild = {11, 0.5, 0.4, 2.2};
    l.side = 56;
    // Steep where a crossing comes into view, gentler over the ice, and steep again where the jumps land.
    l.pitch = {{0, 24}, {25, 24}, {48, 14.5}, {80, 16}, {100, 7.5}, {150, 9.6}, {180, 7.5}, {205, 8}, {225, 15}, {250, 15}, {255, 20}, {260, 28}, {268, 28}, {300, 7.5}, {335, 7}, {352, 14}, {370, 14}, {400, 8}, {440, 8}, {550, 7.5}, {575, 9.5}, {600, 8}, {630, 8}, {650, 15}, {682, 15}, {687, 20}, {692, 28}, {700, 28}, {732, 7.5},
               {772, 7}, {788, 14}, {806, 14}, {824, 8.5}, {850, 9}, {880, 8}, {897, 15}, {925, 15}, {930, 20}, {935, 28}, {940, 28}, {960, 17}, {990, 9}, {1080, 7}};
    // Straight at every crossing, and square to the river where it goes over the ice. The turns lie between.
    l.line = {{0, 0}, {34, 0}, {68, -7}, {104, 1}, {156, 1}, {192, 11}, {240, -7}, {286, -7}, {325, -7}, {410, -17}, {440, -19}, {474, -33}, {508, -21}, {543, -33}, {585, -17}, {622, -14}, {676, 8}, {720, 8}, {776, 12}, {880, -11}, {918, 8}, {980, 8}, {1035, -6}, {1080, 4}};
    l.half = {{0, 14}, {60, 9}, {200, 9}, {240, 13}, {280, 16}, {325, 16}, {365, 10}, {400, 9}, {440, 7}, {560, 7}, {610, 9}, {675, 13}, {715, 16}, {757, 16}, {800, 9.5}, {870, 9.5}, {912, 17}, {965, 17}, {1000, 15}, {1035, 12}, {1080, 14}};
    l.flat = 6;
    l.bankLeft = l.bankRight = {{0, 0.08}, {90, 0.12}, {380, 0.12}, {425, 0}, {570, 0}, {610, 0.12}, {1080, 0.08}};
    l.woods = {{0, 0.35}, {80, 0.55}, {420, 0.7}, {570, 0.7}, {640, 0.5}, {1000, 0.55}, {1080, 0.3}};

    // half, bank, deep. A bank of 2.4 is a wall, one of 11 or more a ramp. Where a kicker flies over it the river is a narrow cut.
    l.rivers = {{
        {60, 84, 4, 3.6, 2.4}, {84, 56, 4.2, 3.6, 2.4}, {112, 32, 4.5, 5, 1.5}, {122, 16, 4, 15, 1.0}, {128, 1, 4, 15, 1.0}, {135, -14, 4, 12, 1.0}, {154, -30, 4.5, 3.6, 2.4},
        {184, -44, 4.5, 3.6, 2.4}, {222, -42, 4, 3.6, 2.4}, {247, -24, 2.6, 2.2, 1.0}, {255.5, -12, 1.8, 1.6, 0.65}, {258, -2, 1.9, 1.8, 0.9}, {264, 8, 3.4, 14, 1.3}, {277, 24, 4, 3, 1.6},
        {304, 40, 4.5, 3.6, 2.4}, {342, 43, 4.5, 3.6, 2.4}, {370, 31, 4.5, 3, 1.6}, {388, 17, 4.5, 16, 1.0}, {408, 5, 5.5, 11, 1.1},
        // the way down its bed
        {432, 0, 6, 7, 1.5}, {452, 4, 6, 4, 2.4}, {478, 6, 6, 4, 2.5}, {508, -1, 6, 4, 2.6}, {546, 5, 6, 8, 1.4}, {568, 13, 5.5, 14, 1.1}, {586, 28, 4.5, 6, 1.5},
        {612, 42, 4.5, 3.6, 2.4}, {646, 43, 4.5, 3.6, 2.4}, {679, 26, 2.8, 2.2, 1.0}, {687.5, 13, 1.8, 1.6, 0.65}, {690, 3, 1.9, 1.8, 0.9}, {696, -7, 3.4, 14, 1.3}, {709, -23, 4, 3, 1.6},
        {736, -42, 4.5, 3.6, 2.4}, {778, -44, 4.5, 3.6, 2.4}, {808, -27, 4.5, 4, 1.5}, {822, -12, 4, 15, 1.0}, {828, 2, 4, 15, 1.0}, {836, 17, 4, 12, 1.0}, {854, 34, 4.5, 3.6, 2.4},
        {880, 44, 4.5, 3.6, 2.4}, {904, 39, 3.6, 2.4, 1.3}, {922, 26, 2.8, 2.2, 1.0}, {930.5, 13, 1.8, 1.6, 0.65}, {933, 3, 1.9, 1.8, 0.9}, {939, -7, 3.4, 14, 1.3}, {952, -24, 4, 3, 1.6}, {972, -48, 4, 3.6, 2.4}, {984, -84, 4, 3.6, 2.4}}};
    l.ways.push_back({"river-road", "The River Road", "Down on the ice, between the banks. Shorter, and nowhere to turn.", 330, 640, {{330, -7}, {372, 5}, {410, 4}, {432, 2}, {455, 4}, {478, 6}, {508, -1}, {546, 5}, {572, 3}, {616, -9}, {640, -9}}, {{330, 9}, {372, 7}, {432, 7}, {452, 6}, {546, 6}, {580, 7}, {640, 8}}});
    // Two more, that swing round the crossings and over the run from one side to the other. They go over the river on its ramps.
    l.weave("bait-trail", "Bait Trail", "Wide to the right, down the ramp, and over the run to the other side.", {{160, 0}, {205, 25}, {262, 13}, {303, 0}, {348, -25}, {402, 0}}, 6);
    l.mouth();
    l.weave("net-trail", "Net Trail", "Around the bend on the right. Then over the ice and across the run.", {{716, 0}, {766, 25}, {812, 5}, {828, 0}, {872, -25}, {915, -17}, {940, -14}, {978, 0}}, 6);
    l.mouth();
    // Snow has blown across that ice: somewhere to turn.
    for (auto [x, y, s] : {std::array{446.0, 1.0, 4.5}, {463, 4, 4.5}, {486, -2, 4.5}, {505, -6, 4.5}, {526, -2, 4.5}, {548, 3, 4.5}}) l.patches.push_back({x - s, x + s, y - s, y + s, surfaces::groomed, 0.8, 4});

    // Trees and rocks stand along its banks, away from the run, and show from far off where it goes.
    const RiverBed bed(l.rivers[0]);
    const auto free = [&](double x, double y) { return x > 20 && x < l.length - 10 && std::fabs(y) < l.side - 4 && std::fabs(y - l.line(x)) > l.half(x) + 8 && bed.at(x, y).out > 8; };
    for (size_t i = 0; i + 1 < bed.way().size(); i += 5) for (int hand : {-1, 1}) {
        const RiverNode &a = bed.way()[i], &b = bed.way()[i + 1];
        const double u = std::sin(7.3 * double(i) + 2.1 * hand), off = hand * (a.half + a.bank + 2.2 + 1.3 * u) / std::hypot(b.x - a.x, b.y - a.y), x = a.x - (b.y - a.y) * off, y = a.y + (b.x - a.x) * off;
        if (!free(x, y)) continue;
        if (u > 0.72) l.boulder(x, y, 0.7 + 0.5 * std::fabs(std::sin(3.1 * double(i)))); else if (u > -0.55) l.tree(x, y);
    }

    const Rise over{12, 1.35, 0.5, 0.16, 6};
    l.flowJump(253, -7, 8, over);
    l.flowJump(685, 8, 8, over);
    l.flowJump(928, 8, 8, over);
    for (auto [x, a, b] : {std::array{113.0, -13.0, 12.0}, {252, 3, 15}, {378, -8, 12}, {684, -14, -3}, {810, -4, 17}, {927, -15, -4}}) for (double y : {a, b}) l.poles.push_back({x, y});

    l.sections = {{0, "Down to the fishing huts", "That dark band is ice. The poles mark the ramps."},
                  {80, "First crossing", "Finish your turn on snow. Then flat base across the ice.", "Finish your turn on snow. Then point it straight across."},
                  {185, "Kicker or ramp", "Kicker on the left goes over the river. Ramp on the right."},
                  {335, "Ice or bank", "Right is down on the river, flat and fast. Left stays on the snow."},
                  {600, "Kicker or ramp again", "Kicker's on the right this time. Straight off the lip."},
                  {755, "Back across", "Flat and quiet. You know this one."},
                  {865, "Last kicker", "Hold it straight off the lip. The far side drops away."}};
    l.sights = {{Sight::Wheel, 340, 25, -2.4, 1.15}};  // on the near bank, where the river comes past the run
    // Where the wind has swept it the ice is black, and shows from far up the hill.
    for (size_t i = 60; i + 60 < bed.way().size(); i += 6) {
        const RiverNode &a = bed.way()[i], &b = bed.way()[i + 1];
        const double u = std::sin(2.7 * double(i)), way = std::atan2(b.y - a.y, b.x - a.x), y = a.y + 0.25 * a.half * std::sin(1.3 * double(i));
        if (u < -0.5 || a.half < 3) continue;
        l.sights.push_back({Sight::BlackIce, a.x, y - l.line(a.x), 0, 1.3 + 0.35 * u, 0.05, -l.pitch(a.x) / 57.29578 * (1 - RiverBed::level * std::sin(way) * std::sin(way))});
    }
    l.arch(Sight::Bent, 192, 0, 1.75);
    // People fish through the ice where the river bends away from the run: small huts out on it, a lamp at each group, a sled that brought the catch.
    // They stand where a crossing comes into view, so the ice shows from above as a place, and not only as a dark band.
    for (const auto& [x, y, turn, big] : {std::array{98.0, 42.0, 0.5, 0.6}, {109, 33, -0.5, 0.55}, {113, 25, 0.8, 0.5}, {150, -27, -0.4, 0.55}, {372, 30, 0.4, 0.55}, {802, -31, 0.4, 0.55}, {792, -38, -0.6, 0.6}, {843, 24, 0.3, 0.55}, {852, 33, -0.7, 0.6}, {860, 40, 0.6, 0.5}, {946, -18, 0.5, 0.5}})
        l.sights.push_back({Sight::Cottage, x, y - l.line(x), turn, big});
    for (const auto& [x, y] : {std::pair{104.0, 30.0}, {142, -25}, {806, -26}, {847, 29}}) l.sights.push_back({Sight::Lamp, x, y - l.line(x)});
    for (const auto& [x, y] : {std::pair{105.0, 37.0}, {798, -34}, {849, 27}}) l.sights.push_back({Sight::Sled, x, y - l.line(x), 1.1, 1.4});
    l.breakUp(95, l.length - 40, 52, 22, {1, 0.8, 1.2, 0, 1.2, 0.7, 0.6, 0});
    l.strew(95, l.length - 40, 26, 5, {1, 0.8, 1.2, 0, 1.2, 0.7, 0.6, 0});
    l.strew(l.ways[1], 34, 5);
    l.strew(l.ways[2], 34, 5);
    return l;
}

}  // namespace board::levels_
