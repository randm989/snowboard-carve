// Timing: a race course that starts like the real ones (900 to 1,300 m) and turns the whole way down. Every turn is a berm: the wall takes up four fifths
// of the run, and the run is narrower there. The turns run into each other, so what holds the speed down is the riding, not a straight. Where one of them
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
    const Turn turns[] = {{129, 46, 66}, {190, -34, 56}, {317, 48, 72}, {409, -54, 62}, {540, 42, 68}, {592, -32, 36, 0.1},
                          {628, 32, 36, 0.1}, {664, -32, 36, 0.1}, {700, 32, 36, 0.1}, {736, -32, 36, 0.1}, {779, 0, 50}, {892, 50, 56},
                          {980, -50, 68}, {1046, 48, 64}, {1170, -34, 56}, {1292, 50, 62}, {1354, -46, 62}, {1474, -16, 46}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend, t.tightens});
    const Road road(legs, 1531);
    const auto x = [&](double along) { return road.x(along); };
    // Everything up to `follow` is told by how far along the run it is.
    Layout l;
    l.length = road.length();
    l.wild = {8, 0, 0, 8.1, false};
    l.pitch = Curve{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {52, 8}, {54, 8}, {70, 34}, {88, 34},
                      {100, 8.4}, {156, 8.4}, {166, 8.4}, {212, 8.4}, {220, 11}, {234, 11}, {234.5, 10}, {249, 31}, {269, 31},
                      {285, 7}, {343, 7}, {346, 4.8}, {352, 4.8}, {353.5, 18}, {364, 30}, {380, 30}, {389, 9}, {393, 7},
                      {434, 7}, {442, 8}, {458, 8}, {460, 8}, {471, 32}, {498, 32}, {510, 8.4}, {568, 8.4}, {578, 8.4},
                      {604, 8.4}, {614, 8.4}, {640, 8.4}, {650, 8.4}, {676, 8.4}, {686, 8.4}, {712, 8.4}, {722, 8.4}, {748, 8.4},
                      {758, 7}, {798, 7}, {808, 9.8}, {860, 9.8}, {868, 8.4}, {914, 8.4}, {925, 28}, {941, 28}, {950, 7},
                      {1008, 7}, {1018, 8.4}, {1072, 8.4}, {1080, 8}, {1096, 8}, {1099, 8}, {1107, 26}, {1134, 26}, {1146, 8.4},
                      {1192, 8.4}, {1200, 11}, {1214, 11}, {1214.5, 10}, {1229, 31}, {1249, 31}, {1265, 8.4}, {1317, 8.4}, {1327, 8.4},
                      {1379, 8.4}, {1387, 8}, {1404, 8}, {1407, 8}, {1419, 34}, {1443, 34}, {1455, 8.4}, {1491, 8.4}, {1503, 9},
                      {1531, 6}};
    l.half = Curve{{0, 13}, {40, 9}, {1531 - 40, 9}, {1531, 13}};
    l.flat = 5;
    l.bankLeft = l.bankRight = 0.22;
    l.shoulder = 3;
    l.woods = {{0, 0}, {60, 0}, {110, 0.7}};
    l.rollers.push_back({808, 4, 13, 0.5});
    const double lips[] = {51, 457, 1095, 1403};
    // Table tops and steps up. Behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise rises[] = {rise(11, 1.75, 11, 6, 1.8), rise(11, 1.65, 9, 5, 1.5),
                           rise(11, 1.75, 9, 6, 1.6), rise(12, 1.7, 9, 5, 1.6)};
    for (int i = 0; i < 4; ++i) l.jumps.push_back({lips[i], 0, 10, rises[i], 8, 0});
    // Hard drops: the snow runs out nearly level, then there is an edge, and the hill behind it steepens the way a rider falls.
    const double edges[] = {233, 1213};
    for (double s : edges) { Rise r{12, 1.6, 20, std::tan(78 / 57.29578), 0.2}; l.jumps.push_back({s, 0, 10, r, 8, 0}); }
    l.follow(road, 0.9, std::tan(34 / 57.29578), 0.8, 0.82);
    // From here on it lies on the hill.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto across = [&](double s, double thick) { const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 9, road.heads(s), thick); };
    for (int i = 0; i < 4; ++i) across(lips[i] - 0.3, 0.3), across(lips[i] + rises[i].gap + 0.2, 0.45);  // the lip, and where the landing begins
    for (double s : edges) across(s - 0.7, 0.6);
    for (int i = 0; i < 4; ++i) { const double s = 808 + 13 * (i + 0.5) - 1.5; const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 2.5, road.heads(s), 0.3); }  // where to tap jump on the rollers: short, so that they stay apart when seen from behind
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
    for (int i = 0; i < 4; ++i) for (double s : {lips[i], lips[i] + rises[i].gap}) for (int side : {-1, 1}) put(Sight::Feather, s, side * 12.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    for (double s : edges) for (int side : {-1, 1}) put(Sight::Feather, s, side * 12.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    put(Sight::Judges, lips[3] + 30, 21, -1.5708);
    for (double s = lips[3] + 18; s < lips[3] + 38; s += 8.8) put(Sight::Crowd, s, -20, 1.5708);
    l.sections = {{0, "Out of the gate", "Jump at the lip. The slope behind it is steep."},
                  {x(92), "The edge", "Two walls, then the ground is gone. Just ride off."},
                  {x(432), "Up and over", "Straight off the wall, straight off the lip."},
                  {x(502), "Six in a row", "One wall ends where the next one begins. Ride them on edge.", "One wall ends where the next one begins. Low out is high in."},
                  {x(798), "Pump it", "Tap jump at each line."},
                  {x(914), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(1070), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(1138), "One more edge", "One wall, and off it."},
                  {x(1377), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
