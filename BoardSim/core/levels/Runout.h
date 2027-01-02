// The run down from the clearing where the campaign gets rid of something, with an avalanche behind (Missions.h, Slide.h).
// Late in the campaign and made to be hard: steep, tight and cut by four gaps that nobody can go around, for somebody who can't
// stop to look. Every steep pitch ends in a flatter one, where whoever is still up gets hold of their speed again. Above the
// clearing is the face that breaks loose.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout runout() {
    Layout l;
    l.length = 1800;
    l.wild = {6, 0, 0, 3.3, false};
    l.side = 58;
    l.pitch = {{0, 12}, {24, 27}, {130, 27}, {168, 4}, {184, 2}, {191, 3}, {197, 17}, {205, 28}, {250, 30}, {288, 30}, {312, 13}, {395, 12}, {414, 21}, {440, 21}, {460, 11}, {508, 12}, {520, 22}, {540, 22}, {564, 11},   // the bowl
               {640, 11}, {660, 27}, {688, 27}, {712, 11}, {800, 11}, {826, 13}, {846, 13}, {856, 23}, {878, 23}, {904, 10},                                                                           // the gully
               {960, 12}, {984, 21}, {1024, 21}, {1048, 10}, {1120, 11}, {1144, 13}, {1156, 23}, {1178, 23}, {1202, 10},                                                                            // the thick trees
               {1250, 12}, {1272, 28}, {1306, 28}, {1328, 11}, {1400, 12}, {1416, 13}, {1426, 24}, {1450, 24}, {1472, 13},                                                                          // the coils
               {1500, 14}, {1520, 31}, {1558, 32}, {1578, 15}, {1604, 15}, {1624, 31}, {1650, 30}, {1674, 14}, {1720, 7}, {1760, 4.2}, {1800, 4.2}};
    std::vector<Curve::Key> bends{{0, 0}, {215, 0}};
    const auto wind = [&](double from, double to, double every, double wide, double way) { for (double x = from; x < to; x += every, way = -way) bends.push_back({x, way * wide}); };
    wind(262, 420, 62, 8, 1);       // the bowl
    bends.insert(bends.end(), {{452, 0}, {560, 0}});
    wind(598, 800, 49, 7.5, -1);      // the gully
    bends.insert(bends.end(), {{822, 0}, {938, 0}});
    wind(978, 1100, 54, 5, 1);      // the thick trees
    bends.insert(bends.end(), {{1122, 0}, {1198, 0}});
    wind(1246, 1385, 48, 9, -1);    // the coils
    bends.insert(bends.end(), {{1394, 0}, {1470, 0}, {1545, 6}, {1605, -6}, {1665, 0}, {1720, 0}, {1800, 0}});
    l.line = bends;
    l.half = {{0, 40}, {150, 34}, {200, 24}, {240, 14}, {320, 13}, {460, 10}, {490, 9}, {540, 8.5}, {565, 7.5}, {610, 7.8}, {800, 7.5}, {830, 6}, {890, 6.5}, {920, 8.5}, {968, 8.6}, {996, 6.2}, {1110, 6}, {1140, 6}, {1190, 6}, {1230, 6.4}, {1390, 6.4}, {1420, 6}, {1460, 6}, {1510, 10}, {1640, 11}, {1700, 22}, {1800, 22}};
    l.flat = {{0, 20}, {215, 10}, {290, 5}, {470, 4}, {500, 4.5}, {565, 4.5}, {600, 2}, {800, 2}, {826, 4}, {892, 4}, {930, 3}, {1110, 3}, {1140, 4}, {1190, 4}, {1235, 2}, {1390, 2}, {1418, 4}, {1465, 4}, {1520, 8}, {1800, 14}};
    l.bankLeft = l.bankRight = {{0, 0}, {215, 0}, {270, 0.25}, {460, 0.25}, {490, 0.1}, {565, 0.1}, {605, 0.6}, {795, 0.6}, {822, 0.12}, {895, 0.12}, {932, 0.28}, {1110, 0.28}, {1135, 0.12}, {1195, 0.12}, {1238, 0.55}, {1385, 0.55}, {1415, 0.12}, {1465, 0.12}, {1530, 0.08}, {1800, 0.05}};
    l.shoulder = 4;
    l.woods = {{0, 0}, {150, 0.1}, {186, 0.9}, {240, 0.8}, {330, 0.6}, {480, 0.8}, {560, 0.95}, {900, 1}, {1420, 1}, {1500, 0.6}, {1700, 0.3}, {1800, 0.2}};
    l.besides = 1;

    // The gaps: each at the end of a straight and down a short steep pitch, a little wider every time. Whoever comes to one slowly falls in.
    const Rise over{10.5, 1.45, 0.5, 0.5, 3};
    for (auto [lip, gap] : {std::pair{526.0, 2.6}, {862, 3.6}, {1162, 4.2}, {1432, 4.3}}) {
        l.flowJump(lip, 0, 2 * l.half(lip) - 0.2, over);
        l.notches.push_back({lip, gap});
    }

    l.sections = {{0, "The clearing", "Go."}, {225, "The bowl", "It drops away right here. Turn early."}, {480, "First gap", "Gap! Straight off the lip, don't brake."},
                  {565, "The gully", "Off one wall and onto the next. Don't slow down."}, {815, "Second gap", "Another one. Straight at it."},
                  {900, "The thick trees", "Tight. Look past the trees, not at them."}, {1115, "Third gap", "Straighten out. Go!"},
                  {1200, "The coils", "Let each bank throw you at the next one."}, {1390, "Last gap", "Widest one. Let it run."},
                  {1470, "The last face", "Steepest part. Hold on."}, {1690, "The runout", "Keep it going."}};
    // Rocks by the inside of the bends, trees that somebody missed when the way was cut, and what has fallen across it.
    for (auto [x, y, size] : {std::array{292.0, -4.0, 1.1}, {352, 5.5, 1.0}, {410, -3.5, 1.2}, {1498, -6.5, 1.3}, {1566, -7.5, 1.2}, {1664, 9.0, 1.2}}) l.boulder(x, y, size);
    for (auto [x, out] : {std::pair{671.0, 8.3}, {769, 8.3}, {1006, 7.6}, {1270, -9}, {1318, 8.4}, {1032, 5.4}, {1062, -5.6}, {1090, 5.4}}) l.tree(x, l.line(x) + out);
    // Stands of trees on the inside of the gully's bends, or a good rider goes straight through them and leaves the snow far behind.
    // The first bend has none: people are still landing from the gap there.
    double side = -1;
    for (double x : {647.0, 696.0, 745.0, 794.0}) {
        for (auto [along, out] : {std::pair{0.0, 0.0}, {-3.5, 1.9}, {3.2, 2.3}, {-0.6, 4.2}, {6.5, 4.6}}) l.tree(x + along, l.line(x) + side * (3 + out));
        side = -side;
    }
    // The last face, too: a stand on the inside of each of its bends, or it is ridden straight.
    for (auto [x, hand] : {std::pair{1543.0, -1.0}, {1604, 1}}) for (auto [along, out] : {std::pair{0.0, 2.6}, {-4, 4.4}, {3.5, 4.8}, {-1, 6.6}, {5, 7.2}}) { l.tree(x + along, l.line(x) + hand * out); l.features.back().grown = true; }
    l.hem(905, 1112, 3.4);
    l.hem(580, 800, 5);
    l.wander({{0, 0}, {225, 0}, {340, 18}, {455, 10}, {570, 10}, {690, 25}, {815, 12}, {940, 12}, {1030, 18}, {1115, 14}, {1205, 14}, {1300, 22}, {1390, 6}, {1475, 6}, {1680, 6}, {1800, 18}});
    return l;
}

}  // namespace board::levels_
