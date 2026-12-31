// Timing: a race course that starts like the real ones (900 to 1,300 m) and turns the whole way down. Every turn is a berm: the wall takes up four fifths
// of the run, and the run is narrower there. The turns run into each other, so what holds the speed down is the riding, not a straight. Where one of them
// goes over into the next there is sometimes a shelf: level snow, and then the hill drops away, with a few metres to come down on before the next wall.
// One straight has rollers to pump. Each landing is shaped for a rider who lets go of jump early as well as for one who times it (ride logs, 2026-12-31).
// The numbers come from a script that rides it and moves them. DEVLOG.md says how.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    // Where each turn has its middle, which way the run goes after it, and how long it is, m along the run.
    struct Turn { double at, heading, bend; };
    const Turn turns[] = {{124, 48, 60}, {186, -50, 64}, {256, 50, 64}, {319, -48, 62}, {450, 50, 62}, {513, -50, 64},
                          {582, 0, 62}, {701, 50, 56}, {789, -50, 68}, {855, 48, 64}, {977, -50, 62}, {1040, 50, 64},
                          {1110, -46, 64}, {1232, -16, 46}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend, 0.24});
    const Road road(legs, 1289);
    const auto x = [&](double along) { return road.x(along); };
    // Everything up to `follow` is told by how far along the run it is.
    Layout l;
    l.length = road.length();
    l.wild = {8, 0, 0, 8.1, false};
    l.pitch = Curve{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {52, 8}, {56, 8}, {70, 36}, {86, 36},
                      {98, 8.4}, {148, 8.4}, {158, 8.4}, {208, 8.4}, {211, 4.8}, {217, 4.8}, {219, 30}, {227, 30}, {231, 9},
                      {235, 8.4}, {282, 8.4}, {292, 8.4}, {344, 8.4}, {352, 8}, {368, 8}, {370, 8}, {383, 34}, {411, 34},
                      {423, 8.4}, {475, 8.4}, {485, 8.4}, {535, 8.4}, {538, 4.8}, {544, 4.8}, {546, 30}, {554, 30}, {558, 9},
                      {562, 7}, {607, 7}, {617, 9.8}, {669, 9.8}, {677, 8.4}, {723, 8.4}, {734, 28}, {750, 28}, {759, 7},
                      {817, 7}, {827, 8.4}, {881, 8.4}, {889, 8}, {905, 8}, {910, 8}, {919, 26}, {938, 26}, {950, 8.4},
                      {1002, 8.4}, {1012, 8.4}, {1062, 8.4}, {1065, 4.8}, {1071, 4.8}, {1073, 30}, {1081, 30}, {1085, 9}, {1089, 8.4},
                      {1136, 8.4}, {1144, 8}, {1161, 8}, {1164, 8}, {1176, 32}, {1201, 32}, {1213, 8.4}, {1249, 8.4}, {1261, 9},
                      {1289, 6}};
    l.half = Curve{{0, 13}, {40, 9}, {1289 - 40, 9}, {1289, 13}};
    l.flat = 5;
    l.bankLeft = l.bankRight = 0.16;
    l.shoulder = 3;
    l.woods = {{0, 0}, {60, 0}, {110, 0.7}};
    l.rollers.push_back({617, 4, 13, 0.5});
    const double lips[] = {51, 367, 904, 1160};
    // Table tops and steps up. Behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise rises[] = {rise(11, 2, 11, 6, 1.6), rise(11, 2, 9, 5, 1.6),
                           rise(11, 2.0, 11, 5, 1.6), rise(12, 2.15, 9, 5, 2.1)};
    for (int i = 0; i < 4; ++i) l.jumps.push_back({lips[i], 0, 10, rises[i], 8, 0});
    l.follow(road, 0.9, std::tan(34 / 57.29578), 0.8, 0.82);
    // From here on it lies on the hill.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto across = [&](double s, double thick) { const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 9, road.heads(s), thick); };
    for (int i = 0; i < 4; ++i) across(lips[i] - 0.3, 0.3), across(lips[i] + rises[i].gap + 0.2, 0.45);  // the lip, and where the landing begins
    for (int i = 0; i < 4; ++i) across(617 + 13 * (i + 0.5) - 1.5, 0.3);  // where to tap jump on the rollers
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
    put(Sight::Judges, lips[3] + 30, 21, -1.5708);
    for (double s = lips[3] + 18; s < lips[3] + 38; s += 8.8) put(Sight::Crowd, s, -20, 1.5708);
    l.sections = {{0, "Out of the gate", "Jump at the lip. The slope behind it is steep."},
                  {x(90), "Four walls", "The whole turn is a wall. Ride it on edge, and watch for the shelf.", "The whole turn is a wall. Ride it high, and watch for the shelf."},
                  {x(342), "Up and over", "Straight off the wall, straight off the lip."},
                  {x(415), "Two more and a shelf", "It drops away between them. Stay low."},
                  {x(607), "Pump it", "Tap jump at each line."},
                  {x(723), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(879), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(942), "Three more", "High in, low out. One last shelf."},
                  {x(1134), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
