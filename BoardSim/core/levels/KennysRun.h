// Kenny's Run: high up where the last firs stand. Two smaller drops ask for what the third needs, one twice as tall as the other, and then comes
// a ridge across the whole hill, broken into cliffs with snow chutes between them. Kenny's Cliff is the tallest: broken rock at about 75 degrees with
// a roll of wind-blown snow on top, tall enough for a backflip with time to spare. A chute goes down on either side of it, so nobody has to jump.
// Under it the wind has heaped cold, light powder up to the waist, on a slope as steep as they come down, for further than the fastest of them fly.
// The snow at its edge is almost level, so that riders fly out from it, and the hill leads straight to it.
// The way the edges run across the hill, as y and x place it, matters to who lands off them: run test_kenny after moving one.
// The heights, the chutes and the slope below are like those of real cliffs of its kind, measured in public terrain data.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline constexpr double kennysCliff = 660;  // m down the run, its edge

inline Layout kennysRun() {
    Layout l;
    l.length = 1330;
    l.side = 75;
    l.treeless = true;  // but for the firs planted below
    l.laden = true;
    l.pitch = {{0, 25}, {12, 31}, {42, 27}, {90, 20}, {130, 17.5}, {146, 14}, {152, 29}, {182, 31}, {218, 22}, {255, 16}, {290, 19}, {316, 20}, {325, 13}, {328, 33}, {338, 38}, {380, 34}, {420, 21}, {470, 16}, {530, 18}, {592, 21}, {614, 16}, {636, 25}, {652, 18}, {659, 11},
               {661, 36}, {668, 45}, {690, 48}, {728, 47}, {768, 38}, {820, 25}, {860, 15}, {910, 13}, {960, 16}, {1010, 20}, {1070, 21}, {1120, 16}, {1180, 20}, {1250, 16}, {1330, 13}};
    // The way of whoever goes round: past the right end of the first two, and down the chute to the right of the last.
    l.line = {{0, 0}, {80, 0}, {150, 7}, {175, 7}, {225, 1}, {270, 2}, {312, 12}, {345, 12}, {410, 2}, {450, 0}, {500, 0}, {565, 9}, {628, 23}, {692, 24}, {780, 9}, {860, 0}, {1330, 0}};
    l.half = {{0, 11}, {60, 15}, {120, 14}, {160, 12}, {230, 16}, {300, 11}, {350, 11}, {410, 16}, {470, 13}, {540, 14}, {600, 13}, {640, 8}, {690, 8}, {740, 18}, {800, 22}, {900, 16}, {1050, 18}, {1200, 18}, {1330, 18}};
    l.snow = surfaces::medium;
    l.patches = {{-40, 60, -80, 80, surfaces::groomed, 0.7, 20}, {664, 840, -80, 80, surfaces::deep, 0.3, 25}, {663, 722, -80, 80, surfaces::bottomless, 1, 10, true}, {1200, 1500, -90, 90, surfaces::groomed, 0.8, 30}};
    l.wild = {8, 0.5, 0.4, 2.2};

    // The two steps before it.
    l.cliff(149, -14, 1, 1.4, 12);
    l.ledges.push_back({326, -12, 5, 2.8, 22, 4, true});
    // The ridge: its edge runs across the whole hill, cliff after cliff, lower down the hill the further left. Between the cliffs snow chutes cut through it.
    // Kenny's Cliff is the tallest, with a chute on either side.
    l.ledges.push_back({kennysCliff, -16, 14, 9.5, 50, 4, true, 5, 10});
    l.ledges.push_back({667, -55, -27.5, 8, 45, 4, true, 6, 6});
    l.ledges.push_back({680, -84, -63, 5.5, 40, 4, true});
    l.ledges.push_back({668, 34, 57, 6.5, 45, 4, true, 5, 5});
    l.ledges.push_back({656, 61, 84, 5.5, 40, 4, true});
    for (auto [x, y0, y1] : {std::array{663.0, -32.0, -12.0}, {662, 10, 38.5}, {672, -67, -51}, {662, 53, 65}}) { l.ledges.push_back({x, y0, y1, 5.5, 45, 5}); l.ledges.back().spill = 12; }
    // What has broken off them, clear of where anybody lands or slides by.
    for (auto [x, y, size] : {std::array{340.0, -26.0, 1.0}, {336, -30, 1.5}, {681, 52, 1.1}, {689, 55, 1.9}, {703, 60, 2.6}, {688, -52, 1.3}, {697, -56, 2.2}, {712, -50, 1.4}}) l.boulder(x, y, size);
    // Dark rock at both ends of the edge, which show from the way there where the drop itself doesn't.
    for (auto [x, y, size] : {std::array{655.5, -15.6, 1.5}, {652, -17.5, 1.1}, {648.5, 14.0, 1.4}, {645.5, 15.8, 0.9}, {657, -29.5, 1.3}, {661, 36.5, 1.8}}) l.boulder(x, y, size);
    // Beside where they land, so that one can tell from the edge how far down it is.
    for (auto [x, y, size] : {std::array{724.0, -40.0, 1.6}, {733, -43, 2.4}, {768, -44, 2.2}, {730, 46, 1.8}, {764, 51, 1.4}}) l.boulder(x, y, size);
    // Single rocks along the way, beside it.
    for (auto [x, y, size] : {std::array{74.0, 17.0, 1.3}, {79, 19.5, 0.9}, {212, 22, 1.6}, {218, 24.5, 1.0}, {262, 19, 1.2}, {512, -17.5, 1.4}, {1010, -40, 1.7}, {1016, -43, 1.1}}) l.boulder(x, y, size);
    // Firs. The last ones stand in small stands, on what the slides leave alone. Lower down there are more.
    const auto stand = [&](double x, double y, int n, double wide, int salt) {
        for (int i = 0; i < n; ++i) { const double a = 2.4 * i + salt, r = wide * std::sqrt((i + 0.4) / n); l.tree(x + 1.2 * r * std::sin(a), y + r * std::cos(a)); if (i % 3 != 2) l.features.back().grown = true; }
    };
    stand(24, -20, 4, 4, 1); stand(100, 26, 5, 4.5, 2); stand(250, -54, 6, 5, 3); stand(300, 24, 4, 3.5, 4); stand(396, -34, 5, 5, 5); stand(492, -30, 6, 5, 6); stand(596, -42, 5, 4.5, 7);
    // On the ridge, back from its edge, and on the shoulders beside the chutes.
    stand(653, -42, 9, 5.5, 8); stand(660, -34, 4, 2.2, 9); stand(664, -73, 7, 5, 10); stand(653, 45, 8, 5.5, 11); stand(640, 71, 7, 6, 12); stand(640, -62, 7, 6, 13);
 stand(636, -36, 4, 3, 15); stand(682, -58, 3, 2, 16);
    stand(712, -62, 6, 5, 17); stand(742, -52, 7, 5, 18); stand(705, 66, 6, 5, 19); stand(745, 58, 7, 5, 20); stand(790, -52, 7, 6, 21); stand(796, 58, 7, 6, 22);
    unsigned dice = 71;
    const auto any = [&](double from, double to) { dice = dice * 1664525u + 1013904223u; return from + (to - from) * double(dice >> 8) / 16777216.0; };
    for (double x = 940; x < l.length + 40; x += 5) for (int side : {-1, 1}) for (int row = 0; row < 7; ++row) {
        const double out = l.half(x) + 8 + 7.5 * row + any(-3, 3), thick = 0.75 * std::min(1.0, (x - 940) / 200);
        if (any(0, 1) < thick && out < 66) l.tree(x + any(-2, 2), side * out);
    }

    l.bits.push_back({Bit::Hump, 48, l.line(48) + 5, 0.6, 2.4}); l.bits.push_back({Bit::Hip, 96, l.line(96) - 11, 0.8, 2.4, 0, -1}); l.bits.push_back({Bit::Rock, 78, l.line(78) + 9, 0.6, 2.0});
    l.breakUp(238, 264, 40, 11, {1, 0, 0.6, 0, 0.8, 0.8, 0.5, 0, 0.8, 0.6, 0.8, 0.4, 0.6, 0});
    l.breakUp(492, 560, 42, 8, {1, 0, 0.8, 0, 0.8, 0.8, 0.5, 0, 0.8, 0.8, 0.8, 0.4, 0.6, 0});
    l.breakUp(945, 1225, 44, 6, {1, 0.4, 1, 0, 1, 0.8, 0.6, 0, 0.9, 0.9, 0.8, 0.6, 1, 0.2});

    l.sections = {{0, "Kenny's Run", "Drop in and find your legs."},
                  {92, "First step", "Straight off it. Lean forward in the air to match the hill."},
                  {262, "Second step", "Twice as tall. Same thing, or slip by on the right."},
                  {560, "Kenny's Cliff", "Straight off the edge, and send it. Easy way's the chute on either side."},
                  {kennysCliff + 6, "The apron", "Bottomless in here. Sit back and let it run."},
                  {865, "Back in the trees", "Turn around and look at that thing. Then big turns, all the way out."}};
    l.wander({{0, 0}, {15, 0}, {75, 9}, {135, 0}, {195, 0}, {280, 20}, {385, 20}, {515, -8}, {560, -8}, {840, -8}, {930, -6}, {1015, 6}, {1115, -5}, {1205, 8}, {1280, 0}, {1330, 4}}, 0.6, 0.5);
    return l;
}

}  // namespace board::levels_
