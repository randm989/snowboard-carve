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
    const Turn turns[] = {{129, 46, 66}, {190, -34, 56}, {313, 50, 64}, {401, -54, 62}, {532, 42, 68}, {584, -32, 36, 0.1},
                          {620, 32, 36, 0.1}, {656, -32, 36, 0.1}, {692, 32, 36, 0.1}, {728, -32, 36, 0.1}, {771, 0, 50}, {884, 50, 56},
                          {972, -50, 68}, {1038, 48, 64}, {1162, -34, 56}, {1284, 50, 62}, {1346, -46, 62}, {1466, -16, 46}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend, t.tightens});
    const Road road(legs, 1523);
    const auto x = [&](double along) { return road.x(along); };
    // Everything up to `follow` is told by how far along the run it is.
    Layout l;
    l.length = road.length();
    l.wild = {8, 0, 0, 8.1, false};
    l.pitch = Curve{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {52, 8}, {54, 8}, {70, 34}, {88, 34},
                      {100, 8.4}, {156, 8.4}, {166, 8.4}, {212, 8.4}, {220, 11}, {234, 11}, {234.5, 10}, {249, 31}, {269, 31},
                      {285, 8.4}, {335, 8.4}, {338, 4.8}, {344, 4.8}, {345.5, 18}, {356, 30}, {372, 30}, {381, 9}, {385, 7},
                      {426, 7}, {434, 8}, {450, 8}, {452, 8}, {463, 32}, {490, 32}, {502, 8.4}, {560, 8.4}, {570, 8.4},
                      {596, 8.4}, {606, 8.4}, {632, 8.4}, {642, 8.4}, {668, 8.4}, {678, 8.4}, {704, 8.4}, {714, 8.4}, {740, 8.4},
                      {750, 7}, {790, 7}, {800, 9.8}, {852, 9.8}, {860, 8.4}, {906, 8.4}, {917, 28}, {933, 28}, {942, 7},
                      {1000, 7}, {1010, 8.4}, {1064, 8.4}, {1072, 8}, {1088, 8}, {1091, 8}, {1099, 26}, {1126, 26}, {1138, 8.4},
                      {1184, 8.4}, {1192, 11}, {1206, 11}, {1206.5, 10}, {1221, 31}, {1241, 31}, {1257, 8.4}, {1309, 8.4}, {1319, 8.4},
                      {1371, 8.4}, {1379, 8}, {1396, 8}, {1399, 8}, {1411, 34}, {1435, 34}, {1447, 8.4}, {1483, 8.4}, {1495, 9},
                      {1523, 6}};
    l.half = Curve{{0, 13}, {40, 9}, {1523 - 40, 9}, {1523, 13}};
    l.flat = 5;
    l.bankLeft = l.bankRight = 0.22;
    l.shoulder = 3;
    l.woods = {{0, 0}, {60, 0}, {110, 0.7}};
    l.rollers.push_back({800, 4, 13, 0.5});
    const double lips[] = {51, 449, 1087, 1395};
    // Table tops and steps up. Behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise rises[] = {rise(11, 1.75, 11, 6, 1.8), rise(11, 1.65, 9, 5, 1.5),
                           rise(11, 1.75, 9, 6, 1.6), rise(12, 1.7, 9, 5, 1.6)};
    for (int i = 0; i < 4; ++i) l.jumps.push_back({lips[i], 0, 10, rises[i], 8, 0});
    // Hard drops: the snow runs out nearly level, then there is an edge, and the hill behind it steepens the way a rider falls.
    const double edges[] = {233, 1205};
    for (double s : edges) { Rise r{12, 1.6, 20, std::tan(78 / 57.29578), 0.2}; l.jumps.push_back({s, 0, 10, r, 8, 0}); }
    l.follow(road, 0.9, std::tan(34 / 57.29578), 0.8, 0.82);
    // From here on it lies on the hill.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto across = [&](double s, double thick) { const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 9, road.heads(s), thick); };
    for (int i = 0; i < 4; ++i) across(lips[i] - 0.3, 0.3), across(lips[i] + rises[i].gap + 0.2, 0.45);  // the lip, and where the landing begins
    for (double s : edges) across(s - 0.7, 0.6);
    for (int i = 0; i < 4; ++i) { const double s = 800 + 13 * (i + 0.5) - 1.5; const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 2.5, road.heads(s), 0.3); }  // where to tap jump on the rollers: short, so that they stay apart when seen from behind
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
                  {x(424), "Up and over", "Straight off the wall, straight off the lip."},
                  {x(494), "Six in a row", "One wall ends where the next one begins. Ride them on edge.", "One wall ends where the next one begins. Low out is high in."},
                  {x(790), "Pump it", "Tap jump at each line."},
                  {x(906), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(1062), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(1130), "One more edge", "One wall, and off it."},
                  {x(1369), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
