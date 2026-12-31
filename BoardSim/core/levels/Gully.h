// Pressure: a ravine that a creek has cut, half frozen. The run swings from one bank up onto the other, and each time it changes sides it
// goes over the creek on a bridge of snow. Between the bridges the creek lies open in the floor, a slot of ice with water worn edges, so
// whoever cuts a turn short finds it. The bridges get shorter and the banks higher on the way down, and at the end the creek goes over a
// step of rock as a frozen fall, with the run beside it.
// The ravine winds by itself, without `wander`: that would leave the creek behind.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout gully() {
    Layout l;
    l.length = 920;
    l.side = 84;
    l.wild = {9, 0.3, 0.2, 7.7};
    l.pitch = {{0, 24}, {24, 24}, {66, 11}, {100, 11}, {122, 15.5}, {355, 15.5}, {400, 8.5}, {478, 9}, {515, 15.5}, {745, 16}, {785, 11}, {822, 12}, {862, 8}, {920, 6}};
    // Where the ravine goes, and on which bank the run is highest, one after the other: the bridges lie halfway between.
    const Curve floor = {{0, 0}, {50, 0}, {175, 30}, {275, 38}, {380, 10}, {450, -24}, {520, -36}, {620, -22}, {740, 14}, {825, 22}, {920, 10}};
    const double turns[] = {108, 157, 206, 254, 302, 349, 540, 587, 633, 678, 722, 765};
    std::vector<Curve::Key> wave{{0, 0}, {40, 0}, {70, 0}};
    int hand = 1;
    for (double x : turns) {
        if (x == 540) for (double u : {380.0, 425.0, 465.0, 508.0}) wave.push_back({u, u == 425 || u == 465 ? 5.5 : 0.0});
        wave.push_back({x, hand * (x < 400 ? 7.0 : 7.6)});
        hand = -hand;
    }
    for (double x : {792.0, 840.0, 920.0}) wave.push_back({x, 0});
    const Curve swing = Curve::through(wave);
    std::vector<Curve::Key> way, over;
    for (double x = 0; x <= l.length + 200; x += 4) {
        const double to = floor(std::min(x, l.length)), by = x < l.length ? swing(x) : 0;
        way.push_back({x, to + by});
        over.push_back({x, -by});
    }
    l.line = Curve::through(way);
    l.wall = Curve::through(over);
    l.half = {{0, 13}, {60, 13}, {110, 14}, {355, 14}, {415, 15}, {478, 15}, {535, 13.5}, {770, 13.5}, {820, 15}, {920, 13}};
    l.flat = {{0, 5}, {80, 3.5}, {355, 3.5}, {425, 6}, {478, 6}, {530, 3}, {770, 3}, {820, 6}, {920, 6}};
    l.bankLeft = l.bankRight = {{0, 0.2}, {90, 0.5}, {355, 0.55}, {410, 0.3}, {480, 0.3}, {530, 0.7}, {765, 1.0}, {786, 0.9}, {820, 0.3}, {920, 0.15}};
    l.shoulder = 9;
    l.woods = 1.0;
    // The creek, from bridge to bridge. Each stretch comes out from under the snow and goes back under it.
    std::vector<Sight> ice;
    const auto creek = [&](double x0, double x1, double half, double deep, double aside, bool rock) {
        std::vector<RiverNode> bed;
        const int n = std::max(4, int((x1 - x0) / 5));
        for (int i = 0; i <= n; ++i) {
            const double x = x0 + (x1 - x0) * i / n, out = std::min(i, n - i) == 0 ? 0 : std::min(i, n - i) == 1 ? 0.7 : 1;
            bed.push_back({x, floor(x) + aside + 0.7 * std::sin(x / 7.3), 0.35 + (half - 0.35) * out, 2.2, 0.1 + (deep - 0.1) * out});
        }
        l.rivers.push_back(bed);
        // In the shade of the ravine the ice is hardly darker than the snow. Swept clear it is black, and shows from far up the hill.
        for (int i = 1; i < n; i += half > 2 ? 2 : 1) {
            const double x = bed[size_t(i)].x, y = bed[size_t(i)].y, next = bed[size_t(i) + 1].y - bed[size_t(i) - 1].y;
            ice.push_back({Sight::BlackIce, x, y - l.line(x), std::atan(next / (2 * (x1 - x0) / n)), (half > 2 ? 2.2 : 1.15) * (0.9 + 0.12 * std::sin(x)), 0.04, -l.pitch(x) / 57.29577951308232});
        }
        // Where the run only goes past it, a boulder lies at its edge.
        const double middle = (x0 + x1) / 2;
        if (rock) l.boulder(middle, floor(middle) + aside + half + 0.7 * std::sin(middle / 7.3), 0.5 + 0.15 * std::fabs(std::sin(middle)));
    };
    const int count = int(std::size(turns));
    for (int i = 0; i < count; ++i) {
        const double before = i == 0 || i == 6 ? turns[i] - 21 : (turns[i - 1] + turns[i]) / 2, after = i == 5 || i == count - 1 ? turns[i] + 20 : (turns[i] + turns[i + 1]) / 2;
        const double bridge = i < 6 ? 10 : 9.5;  // half as long as it is
        creek(before + bridge, after - bridge, 1.5, 0.45, 0, false);
    }
    creek(404, 486, 3, 0.6, -3, true);
    // The step at the end. The creek freezes over it on the left, and a rider can go down past its right end.
    l.ledges.push_back({835, floor(835) - 13, floor(835) + 5, 1.2, 13});
    l.sections = {{0, "Down to the creek", "The creek's half frozen. Look for where the snow goes across it."},
                  {78, "From bank to bank", "Ride up the bank, turn, and cross on the snow bridge.", "Ride up the bank, let it turn you, and cross on the snow bridge."},
                  {370, "Where it opens out", "Take a breath. Easy turns beside the ice."},
                  {508, "High banks", "Higher banks, shorter bridges. Start each turn before the top.", "Higher banks, shorter bridges. Turn just before the top."},
                  {785, "The frozen fall", "Drop off the ledge beside the ice, or go around on the right."}};
    // The other strand of the rope. Each of these stays up on one rim until the ravine lets it over, crosses the run and the creek on a snow bridge,
    // and goes on along the other rim. The one lower down goes through an arch in the rock on its way.
    const auto rim = [&](const char* key, const char* name, const char* hint, std::vector<Curve::Key> off, double wide) {
        std::vector<Curve::Key> at;
        for (const auto& k : off) at.push_back({k.x, floor(k.x) + k.value});
        l.ways.push_back({key, name, hint, off.front().x, off.back().x, Curve::through(at), wide});
        l.lower(l.ways.back(), 12);
        l.mouth();
    };
    rim("gate", "Stone Gate", "Through the rock on the right, then over the creek and along the other side.", {{478, 4}, {535, 24}, {588, 24}, {655.5, 0}, {722, -25}, {795, 0}}, 8);
    rim("rim", "The Rim", "Up on the left, looking down on the creek. Then over the bridge and along the other side.", {{74, -3}, {125, -26}, {175, -27}, {230, 0}, {285, 27}, {337, 24}, {392, 0}}, 8);
    l.sights = {{Sight::Arch, 561, l.ways[0].line(561) - l.line(561), std::atan((l.ways[0].line(563) - l.ways[0].line(559)) / 4), 1.4}, {Sight::Icefall, 848, floor(848) - 21 - l.line(848), 0.95, 1.1}};
    l.sights.insert(l.sights.end(), ice.begin(), ice.end());
    l.arch(Sight::Bent, 18, 0, 1.9);
    l.sights.push_back({Sight::Bent, 168, l.ways[1].line(168) - l.line(168), 0, 1.75});
    for (double x : {132.0, 230.0, 325.0, 380.0, 508.0, 563.0, 655.0, 795.0}) l.gate(x);
    l.breakUp(378, 500, 34, 7, {1, 0.8, 1.2, 0, 1.2, 0.7, 0.6, 0});
    l.strew(105, l.length - 50, 26, 2, {1, 0.8, 1.2, 0, 0.9, 0.9, 0.8, 0}, 1.6);
    l.strew(l.ways[0], 34, 4);
    l.strew(l.ways[1], 34, 7);
    return l;
}

}  // namespace board::levels_
