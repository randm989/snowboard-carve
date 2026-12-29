// Narrow, and never the same way for long: every bend has a wall of snow that throws you across to the next, with something in
// the way each time. Shaped after Switchback at Stowe, a blue: 13 degrees along the run and 9 to 16 from place to place, ours 10, and every
// 60 to 180 m it turns from 30 to 55 degrees off one way to as much the other.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout ricochet() {
    const Road road({{0, 0}, {45, 44, 50}, {130, -40, 50}, {235, 30, 48}, {300, -46, 50}, {430, 44, 50}, {520, 0, 56}, {690, -50, 56}, {805, 54, 58}, {945, -34, 56}, {1015, 40, 50}, {1105, -54, 56}, {1265, 0, 62},
                     {1385, 48, 56}, {1485, -40, 50}, {1565, 50, 54}, {1685, -45, 56}, {1805, 34, 56}, {1885, 0, 60}}, 1975);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {7, 0.2, 0.3, 4.7, false};
    l.side = 40;
    const auto x = [&](double along) { return road.x(along); };
    l.pitch = {{0, 8}, {x(60), 9.5}, {x(230), 9}, {x(290), 8.5}, {x(370), 11}, {x(440), 8.5}, {x(520), 9}, {x(600), 10}, {x(690), 8}, {x(745), 11}, {x(800), 8.5}, {x(945), 9}, {x(1065), 11}, {x(1125), 8.5}, {x(1255), 9}, {x(1385), 9.5}, {x(1525), 12}, {x(1665), 9}, {x(1765), 10.5}, {l.length, 7}};
    // A wall outside each bend: on the right where the run turns from right to left.
    std::vector<Curve::Key> half, left, right;
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.035);
        const auto near = [&](double at) { const double t = std::max(0.0, 1 - std::fabs(s - at) / 60); return t * t * (3 - 2 * t); };
        half.push_back({x(s), 6.8 + 2.5 * bend + 6 * std::max(0.0, 1 - s / 60) + 6 * std::max(0.0, 1 - (road.length() - s) / 90) + 9 * near(600) + 5 * near(1330)});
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
    l.arch(Sight::Arch, x(890), 0, 0.8);
    l.arch(Sight::Bent, x(300), 0, 1);
    l.breakUp(25, l.length - 30, 25, 10, {1, 1.2, 2.4, 0, 1, 0.7, 0.6, 0.4, 0.8, 0.9, 0.7, 0.4, 0.5, 0.4});
    return l;
}

}  // namespace board::levels_
