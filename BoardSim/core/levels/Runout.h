// The run down from the clearing where the campaign gets rid of something, with an avalanche behind (Missions.h, Slide.h).
// Made to be ridden fast by somebody who can't stop to look: everything on it flows into the next thing and nothing has to
// be braked for. Above the clearing is the face that breaks loose. Each stretch begins where one can be started over.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout runout() {
    Layout l;
    l.length = 1800;
    l.side = 58;
    l.pitch = {{0, 27}, {130, 27}, {168, 4}, {186, 2}, {204, 2}, {228, 9}, {290, 15}, {420, 15}, {500, 10}, {560, 9.5}, {780, 10.5}, {850, 9}, {900, 8.5}, {1080, 9.5}, {1140, 8.5}, {1200, 10}, {1360, 10.5}, {1420, 8.5}, {1470, 15}, {1640, 16},
               {1715, 7}, {1760, 3.5}, {1800, 3}};
    std::vector<Curve::Key> bends{{0, 0}, {215, 0}};
    const auto wind = [&](double from, double to, double every, double wide, double way) { for (double x = from; x < to; x += every, way = -way) bends.push_back({x, way * wide}); };
    wind(275, 500, 74, 13, 1);      // the bowl
    wind(548, 830, 47, 10.5, -1);   // the gully
    bends.push_back({866, 0});
    wind(905, 1130, 56, 7, 1);      // the logging road
    wind(1190, 1400, 70, 17, -1);   // the coils
    bends.insert(bends.end(), {{1455, 0}, {1540, 7}, {1640, -5}, {1720, 0}, {1800, 0}});
    l.line = bends;
    l.half = {{0, 40}, {150, 34}, {200, 24}, {290, 25}, {470, 24}, {540, 10.5}, {830, 10.5}, {880, 8.5}, {1130, 8.5}, {1180, 12}, {1400, 12}, {1470, 28}, {1700, 28}, {1800, 22}};
    l.flat = {{0, 20}, {215, 10}, {290, 6}, {500, 5}, {548, 2.5}, {830, 2.5}, {880, 4}, {1140, 4}, {1190, 3}, {1400, 3}, {1480, 16}, {1800, 14}};
    l.bankLeft = l.bankRight = {{0, 0}, {215, 0}, {290, 0.2}, {480, 0.22}, {548, 0.55}, {830, 0.55}, {880, 0.18}, {1140, 0.18}, {1195, 0.45}, {1395, 0.45}, {1460, 0.08}, {1800, 0.05}};
    l.shoulder = 5;
    l.woods = {{0, 0}, {150, 0.1}, {186, 0.9}, {240, 0.75}, {330, 0.45}, {480, 0.6}, {560, 0.9}, {1130, 1}, {1420, 0.85}, {1500, 0.4}, {1700, 0.3}, {1800, 0.2}};
    l.besides = 1;
    // Something to float over where the road is straight enough, low enough to ride through.
    l.rollers = {{868, 1, 20, 0.35}, {1128, 2, 22, 0.35}};
    l.sections = {{0, "The clearing", "Go."}, {225, "The bowl", "Big turns. Let it run."}, {520, "The gully", "Off one wall and onto the next. Don't slow down."},
                  {860, "The logging road", "Stay in the middle. Small turns."}, {1150, "The coils", "Let each bank throw you at the next one."},
                  {1420, "The last face", "Point it."}, {1710, "The runout", "Keep it going."}};
    l.wander({{0, 0}, {225, 0}, {350, 32}, {520, -24}, {690, 30}, {860, -18}, {1010, 20}, {1180, -20}, {1330, 26}, {1440, 0}, {1660, 0}, {1800, 42}});
    return l;
}

}  // namespace board::levels_
