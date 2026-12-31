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
    const Turn turns[] = {{130, 46, 68}, {199, -48, 70}, {272, 50, 64}, {335, -48, 62}, {463, 50, 62}, {526, -50, 64},
                          {595, 0, 62}, {714, 50, 56}, {802, -50, 68}, {868, 48, 64}, {995, -50, 62}, {1058, 50, 64},
                          {1128, -46, 64}, {1249, -16, 46}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend, 0.24});
    const Road road(legs, 1306);
    const auto x = [&](double along) { return road.x(along); };
    // Everything up to `follow` is told by how far along the run it is.
    Layout l;
    l.length = road.length();
    l.wild = {8, 0, 0, 8.1, false};
    l.pitch = Curve{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {52, 8}, {54, 8}, {70, 34}, {88, 34},
                      {100, 8.4}, {158, 8.4}, {168, 8.4}, {224, 8.4}, {227, 4.8}, {233, 4.8}, {235, 30}, {243, 30}, {247, 9},
                      {251, 8.4}, {298, 8.4}, {308, 8.4}, {360, 8.4}, {368, 8}, {384, 8}, {386, 8}, {397, 32}, {424, 32},
                      {436, 8.4}, {488, 8.4}, {498, 8.4}, {548, 8.4}, {551, 4.8}, {557, 4.8}, {559, 30}, {567, 30}, {571, 9},
                      {575, 7}, {620, 7}, {630, 9.8}, {682, 9.8}, {690, 8.4}, {736, 8.4}, {747, 28}, {763, 28}, {772, 7},
                      {830, 7}, {840, 8.4}, {894, 8.4}, {902, 8}, {918, 8}, {921, 8}, {929, 26}, {956, 26}, {968, 8.4},
                      {1020, 8.4}, {1030, 8.4}, {1080, 8.4}, {1083, 4.8}, {1089, 4.8}, {1091, 30}, {1099, 30}, {1103, 9}, {1107, 8.4},
                      {1154, 8.4}, {1162, 8}, {1179, 8}, {1182, 8}, {1194, 34}, {1218, 34}, {1230, 8.4}, {1266, 8.4}, {1278, 9},
                      {1306, 6}};
    l.half = Curve{{0, 13}, {40, 9}, {1306 - 40, 9}, {1306, 13}};
    l.flat = 5;
    l.bankLeft = l.bankRight = 0.22;
    l.shoulder = 3;
    l.woods = {{0, 0}, {60, 0}, {110, 0.7}};
    l.rollers.push_back({630, 4, 13, 0.5});
    const double lips[] = {51, 383, 917, 1178};
    // Table tops and steps up. Behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise rises[] = {rise(11, 1.75, 11, 6, 1.8), rise(11, 1.65, 9, 5, 1.5),
                           rise(11, 1.75, 9, 6, 1.6), rise(12, 1.7, 9, 5, 1.6)};
    for (int i = 0; i < 4; ++i) l.jumps.push_back({lips[i], 0, 10, rises[i], 8, 0});
    l.follow(road, 0.9, std::tan(34 / 57.29578), 0.8, 0.82);
    // From here on it lies on the hill.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto across = [&](double s, double thick) { const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 9, road.heads(s), thick); };
    for (int i = 0; i < 4; ++i) across(lips[i] - 0.3, 0.3), across(lips[i] + rises[i].gap + 0.2, 0.45);  // the lip, and where the landing begins
    for (int i = 0; i < 4; ++i) { const double s = 630 + 13 * (i + 0.5) - 1.5; const Vec3 p = spot(s, 0); l.paintAcross(p.x, p.y, 2.5, road.heads(s), 0.3); }  // where to tap jump on the rollers: short, so that they stay apart when seen from behind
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
                  {x(92), "Four walls", "The whole turn is a wall. Ride it on edge, and watch for the shelf.", "The whole turn is a wall. Ride it high, and watch for the shelf."},
                  {x(358), "Up and over", "Straight off the wall, straight off the lip."},
                  {x(428), "Two more and a shelf", "It drops away between them. Stay low."},
                  {x(620), "Pump it", "Tap jump at each line."},
                  {x(736), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(892), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(960), "Three more", "High in, low out. One last shelf."},
                  {x(1152), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
