// Narrow, and never the same way for long: every bend has a wall of snow that throws you across to the next, with something in
// the way each time. Shaped after Switchback at Stowe, a blue: 13 degrees along the run and 9 to 16 from place to place, ours 11.5 and up
// to 14, and every 60 to 180 m it turns from 25 to 45 degrees off one way to as much the other.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout ricochet() {
    const Road road({{0, 0}, {45, 35.2, 64}, {130, -32, 64}, {235, 24, 62}, {300, -36.8, 64}, {430, 35.2, 64}, {520, 0, 70}, {690, -40, 70}, {805, 43.2, 72}, {945, -27.2, 70}, {1015, 32, 64}, {1105, -43.2, 70}, {1265, 0, 76},
                     {1385, 38.4, 70}, {1485, -32, 64}, {1565, 40, 68}, {1685, -36, 70}, {1805, 27.2, 70}, {1885, 0, 74}}, 1975);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {7, 0.2, 0.3, 4.7, false};
    l.side = 40;
    const auto x = [&](double along) { return road.x(along); };
    // Steep between the bends, and eased off into each.
    const double bends[] = {45, 130, 235, 300, 430, 690, 805, 945, 1015, 1105, 1385, 1485, 1565, 1685, 1805};
    std::vector<Curve::Key> pitch;
    for (double s = 0; s <= road.length(); s += 6) {
        if (!pitch.empty() && x(s) < pitch.back().x + 0.5) continue;
        double calm = 0;
        for (const double at : bends) { const double t = std::max(0.0, 1 - std::fabs(s - at + 15) / 45); calm = std::max(calm, t * t * (3 - 2 * t)); }
        const double ends = std::min(1.0, std::min(s / 70, (road.length() - s) / 90));
        pitch.push_back({x(s), 8 + ends * (5 - 4 * calm)});
    }
    l.pitch = pitch;
    // A wall outside each bend: on the right where the run turns from right to left.
    std::vector<Curve::Key> half, left, right;
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.035);
        const auto near = [&](double at) { const double t = std::max(0.0, 1 - std::fabs(s - at) / 60); return t * t * (3 - 2 * t); };
        half.push_back({x(s), 7.8 + 3 * bend + 6 * std::max(0.0, 1 - s / 60) + 6 * std::max(0.0, 1 - (road.length() - s) / 90) + 9 * near(600) + 5 * near(1330)});
        left.push_back({x(s), 0.12 + (turns > 0 ? 0.55 * bend : 0)});
        right.push_back({x(s), 0.12 + (turns < 0 ? 0.55 * bend : 0)});
    }
    l.half = half; l.bankLeft = left; l.bankRight = right;
    l.flat = 3;
    l.shoulder = 3;
    l.woods = {{0, 0.5}, {x(100), 0.9}, {x(1880), 0.9}, {l.length, 0.35}};
    l.besides = 1;
    l.beside = surfaces::medium;
    l.sections = {{0, "Ricochet", "Narrow and quick. Let each wall throw you to the next one."},
                  {x(200), "Off the walls", "Ride up the outside, turn high, and come off it early."},
                  {x(530), "Over or under", "Through the hill, or around it."},
                  {x(715), "Tighter", "Look past what's in front of you. The next bend is already coming."},
                  {x(1275), "The step", "Straight off the lip. The far side drops away."},
                  {x(1420), "Last bounces", "Quick feet. Don't let it straighten you out."},
                  {x(1880), "Out of the trees", "Let it run."}};
    l.flowJump(x(1330), -3, 7, {12, 1.7, 1.4, 0.5, 2});
    l.wander(road.line, 0.8, 1, 1);
    l.tunnel(x(575), 8.5);
    l.breakUp(25, l.length - 30, 25, 8, {1, 1.2, 2.4, 0, 1, 0.7, 0.6, 0.4, 0.8, 0.9, 0.7, 0.4, 0.5, 0.4});
    return l;
}

}  // namespace board::levels_
