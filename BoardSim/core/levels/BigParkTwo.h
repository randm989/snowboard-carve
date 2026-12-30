// Big Park, Crossed: no jump lies straight below one in the stage above, so there is a turn between any two, and a ridge
// under the first landings sends you left or right to jumps of different sizes. Between its stages the run winds, with banked
// turns, quarter pipes, rails, spine jumps to cross from side to side, and a hip to land on sideways. An easy lane goes all the
// way down the left. It is the day of a contest: a start arch, flags at the lips, judges on their towers, and people along the fence below each landing. It began as a level file, and how the sizes were found is in DEVLOG.md.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout bigParkTwo() {
    const auto slope = [](double degrees) { return std::tan(degrees / 57.29577951308232); };
    Layout l;
    l.length = 2835;
    l.side = 78;
    l.pitch = {{0, 15}, {74, 15}, {87, 11.5}, {100, 11.5}, {111, 33}, {152, 33}, {174, 8}, {213, 4}, {239, 9.1}, {296, 9.1}, {312, 8.1}, {328.4, 34}, {360, 34}, {382, 8},
               {425, 4}, {451, 9.1}, {508, 9.1}, {524, 8.1}, {540.4, 35}, {596, 35}, {618, 8}, {660, 5.5}, {750, 8.5}, {1010, 8.5}, {1100, 9}, {1380, 9}, {1420, 7}, {1600, 7},
               {1680, 9}, {1930, 9}, {1981, 8}, {2007, 12}, {2064, 12}, {2080, 11}, {2096.4, 35}, {2152, 35}, {2174, 8}, {2192, 5}, {2260, 5.5}, {2290, 8.5}, {2560, 8.5}, {2630, 6},
               {2664, 14}, {2758, 14}, {2790, 7}};
    l.half = {{0, 28}, {80, 32}, {594, 32}, {690, 22}, {736, 11}, {1030, 11}, {1100, 20}, {1390, 20}, {1440, 17}, {1600, 17}, {1655, 11}, {1700, 11}, {1745, 20}, {1950, 20}, {1980, 32},
               {2150, 32}, {2270, 11}, {2560, 11}, {2632, 11}, {2835, 13}};
    l.flat = {{0, 30}, {584, 30}, {710, 3}, {1030, 3}, {1100, 15}, {1600, 15}, {1645, 4}, {1705, 4}, {1745, 15}, {1950, 15}, {1980, 30}, {2140, 30}, {2250, 3}, {2560, 3},
               {2630, 8}};
    const auto banks = [&](std::vector<Curve::Key> keys) { for (Curve::Key& k : keys) k.value = slope(k.value); return Curve(keys); };
    l.bankLeft = banks({{0, 6}, {604, 6}, {815, 6}, {869, 27}, {893, 27}, {918, 6}, {2225, 6}, {2279, 27}, {2303, 27}, {2328, 6}, {2475, 6}, {2529, 27}, {2553, 27}, {2578, 6}});
    l.bankRight = banks({{0, 6}, {604, 6}, {714, 6}, {739, 36}, {763, 36}, {788, 6}, {974, 6}, {999, 36}, {1023, 36}, {1048, 6}, {1639, 6}, {1665, 34}, {1685, 34}, {1711, 6},
               {2379, 6}, {2404, 36}, {2428, 36}, {2453, 6}});
    l.shoulder = 3;
    l.woods = 0.5;
    l.wild = {9, 0, 0, 2.2, true, 0};

    // Three stages, and a fourth near the end. First the medium jumps, then the big ones, then the hip with its long left side.
    struct Big { double lip, y, run, high, deck, landing, width, left; };
    for (const Big& b : {Big{90.9, -6, 12.8, 3.1, 11, 24, 9, 6}, {302.9, 6, 15, 3.1, 15, 32, 9, 6}, {514.9, -6, 15, 3.1, 15, 32, 9, 6},
          {100.3, 18, 14.3, 5, 14.2, 30, 11, 6}, {312.3, -18, 15, 5, 18.2, 42, 12, 6}, {524.3, 18, 15, 5, 18.2, 42, 12, 6},
          {2070.9, -8, 15, 3.1, 15, 32, 9, 13}, {2080.3, 16, 15, 5, 18.2, 42, 12, 6}}) {
        l.tabletop(b.lip - b.run, b.lip, b.deck, b.landing, b.y, b.width, b.high);
        l.tables.back().side = b.left;
        l.tables.back().right = 6;
        for (double x : {b.lip, b.lip + b.deck}) for (double s : {-1.0, 1.0}) l.poles.push_back({x, b.y + s * (b.width / 2 + 0.5)});
    }
    // The ridges to go left or right of.
    l.ribs.push_back({158, 250, -6, 1.5, 6, 6, 0, 0, 0});
    l.ribs.push_back({370, 462, 6, 1.5, 6, 6, 0, 0, 1});
    // Walls to ride up and turn on, and walls to fly over.
    for (auto [x, side] : {std::pair{1130.0, -1}, {1222.0, 1}, {1314.0, -1}}) l.quarters.push_back({x, x + 66, side * 13.0, -side, 3.4, 52 / 57.29577951308232, 2.5, 9, 0, 18, 20});
    for (auto [x, y] : {std::pair{1745.0, -5.0}, {1868.0, 5.0}}) l.quarters.push_back({x, x + 80, y, 0, 1.8, 38 / 57.29577951308232, 0.6, 9, 0, 16, 18});
    // Small jumps: the easy lane's, and two among the rails. Their landings are long enough for whoever comes fast, and stand where the
    // hill falls away under them. The one at 624 m has no such spot: the lane has just come down a steep pitch there, so its lip is lower.
    const auto easy = [&](std::initializer_list<double> at, const Rise& shape, double side) { for (double x : at) { l.flowJump(x, -42, 6, shape); l.jumps.back().side = side; } };
    easy({86, 298, 510, 1790, 1900}, {20, 3.6, 0.9, 0.24, 8}, 10);
    easy({235, 447}, {16, 2.6, 0.8, 0.24, 7}, 10);
    easy({624}, {16, 2.1, 0.8, 0.20, 6}, 8);
    easy({1450, 1530}, {18, 2.9, 0.8, 0.24, 8}, 10);
    easy({2066, 2680}, {26, 3.7, 0.8, 0.20, 10}, 10);
    easy({2742}, {22, 3.0, 0.8, 0.20, 9}, 10);
    for (auto [x, y] : {std::pair{1456.0, 10.0}, {1574.0, 0.0}}) l.flowJump(x, y, 7, {17, 2.6, 0.8, 0.24, 6});
    l.rail(308, 20, 12, 0.4, 0.6);
    l.rail(1450, -10, 14, 0.4, 0.6, 1.5);
    l.rail(1570, 10, 18, 0.4, 0.6, 1.5);
    l.jumpToBox(1452, 0, 7.2, 0.4, 1.5, 12, 3, 0.3);
    l.jumpToBox(1570, -10, 7.6, 0.5, 1.5, 14, 2.4, 0.4);
    l.pipes.push_back({2640, 2790, 0, 3.2, 6, 72 / 57.29577951308232, 25, 30, 5});
    // Poles stand in an arrow where each ridge begins, and along the top of what white snow alone hides.
    const auto arrow = [&](double x, double y, double wide) {
        l.poles.push_back({x, y});
        for (int d = 1; d < 6; ++d) if (d * wide < 6) for (double s : {-1.0, 1.0}) l.poles.push_back({x + 2 * d, y + s * d * wide});
    };
    for (const Rib& r : l.ribs) {
        arrow(r.x0 - 2, r.y0, 1);
        for (double x = r.x0 + 12; x < r.x1 - 3; x += 4) l.poles.push_back({x, r.y0});
    }
    for (auto [x, way] : {std::pair{750.0, 1.0}, {880.0, -1.0}, {1010.0, 1.0}, {1675.0, 1.0}, {2290.0, -1.0}, {2415.0, 1.0}, {2540.0, -1.0}}) {  // the banks
        for (double d = -14; d <= 14; d += 14) l.poles.push_back({x + d, -way * 4.5});
        for (double d = -24; d <= 24; d += 8) l.poles.push_back({x + d, way * 9.5});
    }
    for (const Quarter& q : l.quarters) {
        if (!q.faces) arrow(q.x0, q.y, 0.5);
        for (double x = q.x0 + (q.faces ? 10 : 20); x < q.x1 - 9; x += q.faces ? 5 : 10) l.poles.push_back({x, q.y - 0.3 * q.faces});
    }
    l.ways.push_back({"the-easy-lane", "The Easy Lane", "Small jumps, no crossing.", 30, 2825,
               {{30, -20}, {56, -42}, {80, -42}, {96, -42}, {112, -42}, {128, -42}, {144, -42}, {160, -42}, {176, -42}, {192, -42}, {208, -42}, {224, -42}, {240, -42}, {256, -42},
               {272, -42}, {288, -42}, {304, -42}, {320, -42}, {336, -42}, {352, -42}, {368, -42}, {384, -42}, {400, -42}, {416, -42}, {432, -42}, {448, -42}, {464, -42}, {480, -42},
               {496, -42}, {512, -42}, {528, -42}, {544, -42}, {560, -42}, {576, -42}, {592, -42}, {608, -42}, {624, -42.8}, {640, -44.4}, {656, -46.5}, {672, -49}, {688, -51.5}, {704, -53.9},
               {720, -55.9}, {736, -57.2}, {752, -57.6}, {768, -56}, {784, -52.3}, {800, -47.3}, {816, -41.6}, {832, -36}, {848, -31.1}, {864, -27.7}, {880, -26.4}, {896, -27.7}, {912, -31.1}, {928, -36},
               {944, -41.6}, {960, -47.3}, {976, -52.3}, {992, -56}, {1008, -57.6}, {1024, -56.8}, {1040, -54.2}, {1056, -50.7}, {1072, -47}, {1088, -43.9}, {1104, -42.2}, {1120, -41.5}, {1136, -39.4}, {1152, -37.2},
               {1168, -36.7}, {1184, -38}, {1200, -40.4}, {1216, -43.2}, {1232, -45.7}, {1248, -47.2}, {1264, -47.1}, {1280, -45.4}, {1296, -42.9}, {1312, -40.1}, {1328, -37.8}, {1344, -36.6}, {1360, -37.1}, {1376, -38.5},
               {1392, -40.2}, {1408, -41.6}, {1424, -42}, {1440, -42}, {1456, -42}, {1472, -42}, {1488, -42}, {1504, -42}, {1520, -42}, {1536, -42}, {1552, -42}, {1568, -42}, {1584, -42}, {1600, -42},
               {1616, -42.8}, {1632, -46}, {1648, -50}, {1664, -53.2}, {1680, -53.8}, {1696, -51.4}, {1712, -47.5}, {1728, -43.8}, {1744, -42}, {1760, -42}, {1776, -42}, {1792, -42}, {1808, -42}, {1824, -42},
               {1840, -42}, {1856, -42}, {1872, -42}, {1888, -42}, {1904, -42}, {1920, -42}, {1936, -42}, {1952, -42}, {1968, -42}, {1984, -42}, {2000, -42}, {2016, -42}, {2032, -42}, {2048, -42},
               {2064, -42}, {2080, -42}, {2096, -42}, {2112, -42}, {2128, -42}, {2144, -42}, {2160, -42}, {2176, -41.4}, {2192, -40}, {2208, -37.9}, {2224, -35.6}, {2240, -33.2}, {2256, -31}, {2272, -29.5},
               {2288, -28.8}, {2304, -29.7}, {2320, -32.6}, {2336, -36.9}, {2352, -41.8}, {2368, -46.8}, {2384, -51.1}, {2400, -54.2}, {2416, -55.2}, {2432, -53.9}, {2448, -50.7}, {2464, -46.2}, {2480, -41.2}, {2496, -36.3},
               {2512, -32.2}, {2528, -29.5}, {2544, -28.9}, {2560, -30.6}, {2576, -33.8}, {2592, -37.4}, {2608, -40.5}, {2624, -42}, {2640, -42}, {2656, -42}, {2672, -42}, {2688, -42}, {2704, -42}, {2720, -42},
               {2736, -42}, {2752, -42}, {2768, -42}, {2784, -42}, {2800, -42}, {2816, -42}, {2825, -42}}, {{0, 8}, {500, 8}, {570, 18}, {700, 18}, {760, 8}, {2130, 8}, {2180, 15}, {2250, 15}, {2290, 8}, {2780, 8}, {2825, 14}}});
    l.sections = {{0, "Pick a size", "Medium's just left of you, big's on the right. Easy lane's far left."},
                  {148, "Left or right", "Left of the ridge is the big one. Right is medium, or the rail."},
                  {374, "Left or right", "Medium's left now, big's right. Start your turn early."},
                  {590, "The banks", "Right, left, right. Hold your edge and let the wall turn you."},
                  {1090, "Quarter pipes", "Ride up the wall, turn at the top, cross to the next one."},
                  {1405, "Rails and boxes", "Flat base, look at the far end. Small jump on the open side."},
                  {1712, "Spine jumps", "Ride up one side, pop over the top, land on the other."},
                  {1965, "The hip", "Drift left off the medium and land on its side. Big's on the right."},
                  {2146, "More banks", "Left, right, left, then the pipe."},
                  {2610, "The pipe", "Cross the flat bottom, ride up, turn on the wall."}};
    l.wander({{0, 0}, {604, 0}, {750, 26}, {880, -26}, {1010, 26}, {1110, 0}, {1163, -9}, {1255, 9}, {1347, -9}, {1420, 0}, {1605, 0}, {1675, 20}, {1745, 0}, {2160, 0},
               {2290, -22}, {2415, 22}, {2540, -22}, {2626, 0}, {2835, 0}}, 0.7, 1);
    // A jump on the easy lane beside every bend, turned the way the lane goes, with a landing.
    for (auto [x, y] : {std::pair{750.0, -57.6}, {880.0, -26.4}, {1010.0, -57.6}, {1163.0, -36.6}, {1255.0, -47.4}, {1347.0, -36.6}, {1675.0, -54}, {2290.0, -28.8}, {2415.0, -55.2}, {2540.0, -28.8}}) {
        const double way = std::atan((l.line(x + 2) - l.line(x - 2)) / 4);
        l.jumps.push_back({x, l.line(x) + y / std::cos(way), 2.5, {18, 3.2, 0.8, 0.24, 7}, 10, way});
    }
    // Contest day. Everything stands outside the run and the lane, the crowd beside what there is to see.
    constexpr double pi = 3.14159265358979;
    const Way& lane = l.ways[0];
    const auto stand = [&](Sight::Kind kind, double x, int side, double out, double turn = 0) {
        const double heads = std::atan((l.line(x + 2) - l.line(x - 2)) / 4), run = side * (l.half(x) + out), by = side < 0 ? std::min(run, lane.line(x) - lane.half(x) - out - l.line(x)) : run;
        l.sights.push_back({kind, x, by, heads + (side < 0 ? pi : 0) + turn});
    };
    l.sights.push_back({Sight::StartArch, 14, 0, 0, 1.6});
    // One more at the start of each stage. From above, white snow hides what comes next; an arch across the run shows it from the stage before.
    for (auto [x, big] : {std::pair{1088.0, 2.9}, {1416.0, 2.9}, {1704.0, 1.9}, {2612.0, 1.9}}) l.sights.push_back({Sight::StartArch, x, 0, std::atan((l.line(x + 2) - l.line(x - 2)) / 4), big});
    for (auto [from, to] : {std::pair{116.0, 160.0}, {332.0, 376.0}, {546.0, 600.0}, {1130.0, 1190.0}, {1318.0, 1376.0}, {2100.0, 2160.0}, {2670.0, 2730.0}})
        for (double x = from; x < to; x += 8.6) stand(Sight::Crowd, x, 1, 4.2 + 0.4 * std::sin(x));
    for (double at : {750.0, 1010.0, 1675.0, 2415.0}) for (double x = at - 22; x < at + 24; x += 8.8) stand(Sight::Crowd, x, 1, 4.5);  // where a bank turns the riders
    for (const Table& t : l.tables) for (double x : {t.lip - 9, t.lip, t.knuckle + 10}) for (int side : {-1, 1}) l.sights.push_back({Sight::Feather, x, t.y - l.line(x) + side * (t.half + 3.4), side < 0 ? pi : 0, 1.25});  // cloth on a thin pole: nobody is hurt by one
    for (auto [from, to] : {std::pair{345.0, 372.0}, {1225.0, 1285.0}, {1750.0, 1800.0}, {2110.0, 2150.0}}) for (double x = from; x < to; x += 8.6) stand(Sight::Crowd, x, -1, 5 + 0.5 * std::sin(x));
    for (auto [x, side] : {std::pair{168.0, 1}, {384.0, -1}, {610.0, 1}, {1200.0, 1}, {1830.0, 1}, {2168.0, 1}, {2745.0, 1}}) stand(Sight::Judges, x, side, 7);
    for (double x : {60.0, 78.0, 96.0, 270.0, 288.0, 306.0, 484.0, 502.0, 520.0, 1100.0, 1410.0, 1430.0, 1730.0, 2036.0, 2054.0, 2072.0, 2620.0, 2640.0, 2800.0, 2822.0}) for (int side : {-1, 1}) stand(Sight::Feather, x, side, 2.8, side < 0 ? pi : 0);
    return l;
}

}  // namespace board::levels_
