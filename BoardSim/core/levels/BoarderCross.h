// To change this run, change Levels/boarder-cross.json. That is what is ridden. What is here is only left for when that file is missing or can't be read.
// Timing: a race course that starts like the real ones (900 to 1,300 m) and turns the whole way down. Every turn is a berm: the wall takes up four fifths
// of the run, and the run is narrower there, so narrow that the shortest way down has to turn almost as much as the middle does.
// What lies inside a wall changes from one to the next, clean snow or slow snow, so that no one line is right for all of them. The turns run into each other, so what holds the speed down is the riding, not a straight. Where one of them
// goes over into the next there is sometimes a shelf: level snow, and then the hill drops away for 27 m, steep enough to land on at any speed a rider comes with.
// One straight has rollers to pump. Each landing is shaped for a rider who lets go of jump early as well as for one who times it (ride logs, 2026-12-31).
// The numbers come from a script that rides it and moves them. DEVLOG.md says how.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    // Where each turn has its middle, which way the run goes after it, and how long it is, m along the run. The five with 0.1 tighten at once, so that one
    // wall ends where the next begins, with no straight between them.
    struct Turn { double at, heading, bend, tightens = 0.24; };
    const Turn turns[] = {{135.5, 58, 79}, {208.5, -42, 67}, {348, 60, 86}, {453, -64, 74}, {597, 52, 82}, {659.5, -40, 43, 0.1},
                          {702.5, 40, 43, 0.1}, {745.5, -40, 43, 0.1}, {788.5, 40, 43, 0.1}, {831.5, -40, 43, 0.1}, {883, 0, 60}, {1006.5, 62, 67},
                          {1107, -62, 82}, {1186.5, 60, 77}, {1322.5, -42, 67}, {1456, 62, 74}, {1530, -58, 74}, {1660.5, -20, 55}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend, t.tightens});
    const Road road(legs, 1722);
    const auto x = [&](double along) { return road.x(along); };
    // Everything up to `follow` is told by how far along the run it is.
    Layout l;
    l.length = road.length();
    l.wild = {8, 0, 0, 8.1, false};
    l.pitch = Curve{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {52, 8}, {54, 8}, {70, 34}, {88, 34},
                      {100, 9.4}, {169, 9.4}, {179, 9.4}, {236, 9.4}, {244, 11}, {258, 11}, {258.5, 10}, {273, 31}, {293, 31},
                      {309, 8}, {381, 8}, {384, 4.8}, {390, 4.8}, {391.5, 18}, {402, 30}, {418, 30}, {427, 9}, {431, 8},
                      {484, 8}, {492, 8}, {508, 8}, {510, 8}, {521, 32}, {548, 32}, {560, 9.4}, {632, 9.4}, {642, 9.4},
                      {675, 9.4}, {685, 9.4}, {718, 9.4}, {728, 9.4}, {761, 9.4}, {771, 9.4}, {804, 9.4}, {814, 9.4}, {847, 9.4},
                      {857, 8}, {907, 8}, {917, 9.8}, {969, 9.8}, {977, 9.4}, {1034, 9.4}, {1045, 28}, {1061, 28}, {1070, 8},
                      {1142, 8}, {1152, 9.4}, {1219, 9.4}, {1227, 8}, {1243, 8}, {1246, 8}, {1254, 26}, {1281, 26}, {1293, 9.4},
                      {1350, 9.4}, {1358, 11}, {1372, 11}, {1372.5, 10}, {1387, 31}, {1407, 31}, {1423, 9.4}, {1487, 9.4}, {1497, 9.4},
                      {1561, 9.4}, {1569, 8}, {1586, 8}, {1589, 8}, {1601, 34}, {1625, 34}, {1637, 9.4}, {1682, 9.4}, {1694, 9},
                      {1722, 6}};
    l.half = Curve{{0, 13}, {40, 7}, {1722 - 40, 7}, {1722, 13}};
    l.flat = 5;
    l.bankLeft = l.bankRight = 0.22;
    l.shoulder = 3;
    l.woods = {{0, 0}, {60, 0}, {110, 0.7}};
    l.rollers.push_back({917, 4, 13, 0.5});
    for (const Patch& p : {Patch{103.9, 167.1, 1, 10, surfaces::chopped, 1, 2}, Patch{317.9, 378.1, -1, 10, surfaces::chopped, 1, 2}, Patch{564.2, 629.8, 0, 10, surfaces::medium, 1, 2},
                          Patch{642.3, 676.7, -10, -1, surfaces::chopped, 1, 2}, Patch{730.5, 760.5, -10, 1, surfaces::chopped, 1, 2}, Patch{814.3, 848.7, -10, 0, surfaces::medium, 1, 2},
                          Patch{859, 907, 1, 10, surfaces::chopped, 1, 2}, Patch{1078.3, 1135.7, -10, 1, surfaces::chopped, 1, 2}, Patch{1295.7, 1349.3, -10, 0, surfaces::medium, 1, 2},
                          Patch{1426.4, 1485.6, 1, 10, surfaces::chopped, 1, 2}, Patch{1641.2, 1679.8, -1, 10, surfaces::chopped, 1, 2}}) l.patches.push_back(p);
    const double lips[] = {51, 507, 1242, 1585};
    // Table tops and steps up. Behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise rises[] = {rise(11, 1.75, 11, 6, 1.8), rise(11, 1.65, 9, 5, 1.5),
                           rise(11, 1.75, 9, 6, 1.6), rise(12, 1.7, 9, 5, 1.6)};
    for (int i = 0; i < 4; ++i) l.jumps.push_back({lips[i], 0, 10, rises[i], 8, 0});
    // Hard drops: the snow runs out nearly level, then there is an edge, and the hill behind it steepens the way a rider falls.
    const double edges[] = {257, 1371};
    for (double s : edges) { Rise r{12, 1.6, 20, std::tan(78 / 57.29578), 0.2}; l.jumps.push_back({s, 0, 10, r, 8, 0}); }
    l.follow(road, 0.9, std::tan(34 / 57.29578), 0.8, 0.78);
    // From here on it lies on the hill.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto across = [&](double s, double thick) { const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 7, road.heads(s), thick); };
    for (int i = 0; i < 4; ++i) across(lips[i] - 0.3, 0.3), across(lips[i] + rises[i].gap + 0.2, 0.45);  // the lip, and where the landing begins
    for (double s : edges) across(s - 0.7, 0.6);
    for (int i = 0; i < 4; ++i) { const double s = 917 + 13 * (i + 0.5) - 1.5; const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 2.5, road.heads(s), 0.3); }  // where to tap jump on the rollers: short, so that they stay apart when seen from behind
    // Black paint where a race crew sprays its dye: both edges of the run.
    for (int side : {-1, 1}) {
        std::vector<Vec3> edge;
        for (double s = 14; s <= road.length() - 1; s += 2) edge.push_back(spot(s, side * (l.half(x(s)) - 0.4)));
        l.paint(edge, 0.3, 13);
    }
    // Race day: an arch over the start, a flag on the inside of every turn, and people along the top of the walls, where the view is.
    const auto put = [&](Sight::Kind kind, double s, double off, double yaw = 0, double scale = 1) { const Vec3 p = spot(s, off); l.sights.push_back({kind, p.x, p.y - l.line(p.x), road.heads(s) + yaw, scale}); };
    l.startLine = 4.5;  // at the edge of the drop
    put(Sight::StartArch, l.startLine, 0, 0, 1.6);
    for (int side : {-1, 1}) l.sights.push_back({Sight::Feather, l.length, side * 13.5, 0.5 * road.heads(road.length()) + (side < 0 ? 3.14159265358979 : 0), 1.6});  // at both ends of the finish line, facing whoever comes. An arch would stand in the way of whoever comes in wide
    for (const Turn& t : turns) {
        const double by = road.heads(t.at + 9) - road.heads(t.at - 9);
        if (std::fabs(by) < 0.1) continue;
        const int in = by > 0 ? 1 : -1;
        for (double s : {t.at - 16, t.at + 16}) put(Sight::Feather, s, in * (l.half(x(s)) + 1.5), in < 0 ? 3.14159265358979 : 0, 1.25);
        for (double s = t.at - 17; s < t.at + 18; s += 8.8) put(Sight::Crowd, s, -in * (l.half(x(s)) + 6.5), in > 0 ? 1.5708 : -1.5708);
    }
    // Beside each lip, and beside where its landing begins: from the run-up the lip hides that, and the flags stand out over it.
    for (int i = 0; i < 4; ++i) for (double s : {lips[i], lips[i] + rises[i].gap}) for (int side : {-1, 1}) put(Sight::Feather, s, side * 10.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    for (double s : edges) for (int side : {-1, 1}) put(Sight::Feather, s, side * 10.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    put(Sight::Judges, lips[3] + 30, 21, -1.5708);
    for (double s = lips[3] + 18; s < lips[3] + 38; s += 8.8) put(Sight::Crowd, s, -20, 1.5708);
    l.sections = {{0, "Out of the gate", "Jump at the lip. The slope behind it is steep."},
                  {x(92), "The edge", "Two walls, then the ground is gone. Just ride off."},
                  {x(482), "Up and over", "Straight off the wall, straight off the lip."},
                  {x(552), "Six in a row", "Ride them on edge. Rough snow inside a wall is slow, but it is short.", "Rough snow inside a wall is slow, but it is short. Your call, every time."},
                  {x(907), "Pump it", "Tap jump at each line."},
                  {x(1034), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(1217), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(1285), "One more edge", "One wall, and off it."},
                  {x(1559), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
