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
    const Turn turns[] = {{127, 48, 60}, {189, -50, 64}, {259, 50, 64}, {322, -48, 62}, {453, 50, 62}, {516, -50, 64},
                          {585, 0, 62}, {704, 50, 56}, {792, -50, 68}, {858, 48, 64}, {986, -50, 62}, {1049, 50, 64},
                          {1119, -46, 64}, {1238, -16, 46}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend, 0.24});
    const Road road(legs, 1295);
    const auto x = [&](double along) { return road.x(along); };
    // Everything up to `follow` is told by how far along the run it is.
    Layout l;
    l.length = road.length();
    l.wild = {8, 0, 0, 8.1, false};
    l.pitch = Curve{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {52, 8}, {58, 8}, {72, 36}, {89, 36},
                      {101, 8}, {151, 8}, {161, 8}, {211, 8}, {214, 4.3}, {220, 4.3}, {222, 30}, {230, 30}, {234, 9},
                      {238, 8}, {285, 8}, {295, 8}, {347, 8}, {355, 8}, {371, 8}, {375, 8}, {387, 34}, {414, 34},
                      {426, 8}, {478, 8}, {488, 8}, {538, 8}, {541, 4.3}, {547, 4.3}, {549, 30}, {557, 30}, {561, 9},
                      {565, 7}, {610, 7}, {620, 9.8}, {672, 9.8}, {680, 8}, {726, 8}, {737, 28}, {753, 28}, {762, 7},
                      {820, 7}, {830, 8}, {884, 8}, {892, 8}, {908, 8}, {913, 8}, {923, 26}, {947, 26}, {959, 8},
                      {1011, 8}, {1021, 8}, {1071, 8}, {1074, 4.3}, {1080, 4.3}, {1082, 30}, {1090, 30}, {1094, 9}, {1098, 8},
                      {1145, 8}, {1153, 8}, {1170, 8}, {1175, 8}, {1185, 30}, {1207, 30}, {1219, 8}, {1255, 8}, {1267, 9},
                      {1295, 6}};
    l.half = Curve{{0, 13}, {40, 9}, {1295 - 40, 9}, {1295, 13}};
    l.flat = 5;
    l.bankLeft = l.bankRight = 0.12;
    l.shoulder = 3;
    l.woods = {{0, 0}, {60, 0}, {110, 0.7}};
    l.rollers.push_back({620, 4, 13, 0.5});
    const double lips[] = {51, 370, 907, 1169};
    // Table tops and steps up. Behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise rises[] = {rise(11, 2, 9, 6.6, 2.6), rise(11, 2, 9, 5.6, 2.5),
                           rise(11, 2.0, 13, 8.5, 2.1), rise(12, 2.15, 9, 7.5, 2.6)};
    for (int i = 0; i < 4; ++i) l.jumps.push_back({lips[i], 0, 10, rises[i], 8, 0});
    l.follow(road, 0.9, std::tan(33 / 57.29578), 0.8, 0.82);
    // From here on it lies on the hill.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto across = [&](double s, double thick) { const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 9, road.heads(s), thick); };
    for (int i = 0; i < 4; ++i) across(lips[i] - 0.3, 0.3), across(lips[i] + rises[i].gap + 0.2, 0.45);  // the lip, and where the landing begins
    across(620, 0.3); across(672, 0.3);  // the rollers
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
                  {x(93), "Four walls", "The whole turn is a wall. Ride it on edge, and watch for the shelf.", "The whole turn is a wall. Ride it high, and watch for the shelf."},
                  {x(345), "Up and over", "Straight off the wall, straight off the lip."},
                  {x(418), "Two more and a shelf", "It drops away between them. Stay low."},
                  {x(610), "Pump it", "Tap jump at the top of each roller."},
                  {x(726), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(882), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(951), "Three more", "High in, low out. One last shelf."},
                  {x(1143), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
