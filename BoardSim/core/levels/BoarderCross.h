// Timing: a race course that starts like the real ones (900 to 1,200 m, whole arcs of about 100 degrees, each the other way from the one before)
// and leaves out what doesn't work here. Real courses have long straights with rollers to pump, and nobody can pump in this game, so a straight
// was only a place to go fast, and every jump was overshot (Josh, 2026-12-31). Now walls run into each other and hold the speed down, and every
// straight is a jump or, once, a steep drop straight out of a wall. Laid out with cells, and each landing shaped for a rider who jumps off its lip
// at race pace. DEVLOG.md says how.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    // Where each turn has its middle, which way the run goes after it, and how long it is, m along the run.
    struct Turn { double at, heading, bend; };
    const Turn turns[] = {{135, 48, 76}, {213, -50, 80}, {293, 50, 80}, {434, -52, 76}, {542, 50, 80}, {622, -50, 80}, {762, 50, 76}, {841, -50, 82}, {922, 50, 80}, {1048, 20, 50}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend});
    const Road road(legs, 1107);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {9, 0, 0, 8.1};
    const auto x = [&](double along) { return road.x(along); };
    // Degrees along the run: a few metres to stand on behind the start line, then a drop. Easy in the walls, and steep from about 11 m past each lip, where
    // whoever jumps comes down. At 472 m the wall lets go into a steep face.
    const Curve steep{{0, 8}, {3.5, 8}, {7, 25}, {26, 25}, {36, 8}, {62, 8}, {73, 36}, {89, 36}, {101, 8}, {361, 8}, {370, 33}, {389, 33}, {400, 8}, {466, 8}, {477, 28}, {497, 28}, {506, 7}, {576, 7}, {586, 8}, {691, 8}, {702, 32},
                      {718, 32}, {728, 8}, {992, 8}, {997, 30}, {1015, 30}, {1027, 8}, {1067, 8}, {1079, 9}, {1107, 6}};
    std::vector<Curve::Key> pitch, half, flat, left, right, wall;
    for (double s = 0; s <= road.length(); s += 4) {
        if (!pitch.empty() && x(s) < pitch.back().x + 0.5) continue;
        // The wall comes up a little before its turn and goes a little after it.
        const double turning = (road.heads(s + 11) - road.heads(s - 11)) / 22, bend = std::min(1.0, std::fabs(turning) / 0.030);
        pitch.push_back({x(s), steep(s)});
        half.push_back({x(s), 9 + 3 * bend});
        flat.push_back({x(s), 3 - 2 * bend});
        left.push_back({x(s), 0.12 + (turning > 0 ? 0.68 * bend : 0)});
        right.push_back({x(s), 0.12 + (turning < 0 ? 0.68 * bend : 0)});
        wall.push_back({x(s), (turning > 0 ? 6 : -6) * bend});  // the way round is part of the way up it
    }
    l.pitch = pitch; l.half = half; l.flat = flat; l.bankLeft = left; l.bankRight = right; l.wall = wall;
    l.shoulder = 3;
    l.woods = {{60, 0}, {110, 0.8}};
    l.wander(road.line, 1, 1, 1);
    // From here on everything is told by how far along the run it is, and turned to lie square across it.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto jump = [&](double s, const Rise& shape) { l.jumps.push_back({x(s), road.y(s), 10, shape, 8, road.heads(s)});
        const Vec3 lip = spot(s - 0.3, 0), top = spot(s + shape.gap + 0.2, 0);
        l.paintAcross(lip.x, lip.y, 10, road.heads(s));
        l.paintAcross(top.x, top.y, 10.5, road.heads(s), 0.45);  // the landing begins here
    };
    // A table top, a step up, another table top and a bigger step up. Each lip points a little uphill, and behind the second top the hill itself falls away.
    const auto rise = [](double run, double high, double slope, double gap, double second) { Rise r{run, high, 0.40, std::tan(slope / 57.29578), 5, gap}; r.second = second; return r; };
    const Rise table = rise(11, 2.0, 9, 7, 2.0), over = rise(11, 2.0, 9, 7, 2.5), wide = rise(11, 2.0, 15, 12, 2.1), last = rise(12, 2.15, 15, 8, 2.7);
    jump(51, table);
    jump(350, over);
    jump(679, wide);
    jump(980, last);
    // Black paint where a race crew sprays its dye: both edges of the run, which climb to the top of the wall in a turn, and the foot of each wall.
    for (int side : {-1, 1}) {
        std::vector<Vec3> edge;
        for (double s = 14; s <= road.length() - 1; s += 2) {
            const double turning = (road.heads(s + 11) - road.heads(s - 11)) / 22, out = std::max(0.0, std::min(1.0, -side * turning / 0.030));
            edge.push_back(spot(s, side * (8.7 + (12.6 - 8.7) * out * out * (3 - 2 * out))));
        }
        l.paint(edge, 0.3, 13);
    }
    for (const Turn& t : turns) {
        const double side = road.heads(t.at + 9) > road.heads(t.at - 9) ? -1 : 1;
        std::vector<Vec3> foot;
        for (double s = t.at - 0.42 * t.bend; s <= t.at + 0.42 * t.bend; s += 2) foot.push_back(spot(s, side * 0.5));
        l.paint(foot, 0.25);
    }
    // Race day: an arch over the start, a flag on the inside of every turn, and people along the top of the walls, where the view is.
    const auto put = [&](Sight::Kind kind, double s, double off, double yaw = 0, double scale = 1) { const Vec3 p = spot(s, off); l.sights.push_back({kind, p.x, p.y - l.line(p.x), road.heads(s) + yaw, scale}); };
    l.startLine = 4.5;  // at the edge of the drop
    put(Sight::StartArch, l.startLine, 0, 0, 1.6);
    for (int side : {-1, 1}) l.sights.push_back({Sight::Feather, l.length, side * 12.0, 0.5 * road.heads(road.length()) + (side < 0 ? 3.14159265358979 : 0), 1.6});  // at both ends of the finish line, facing whoever comes. An arch would stand in the way of whoever comes in wide
    for (const Turn& t : turns) {
        const int in = road.heads(t.at + 9) > road.heads(t.at - 9) ? 1 : -1;
        for (double s : {t.at - 24, t.at, t.at + 24}) put(Sight::Feather, s, in * (l.half(x(s)) + 1.5), in < 0 ? 3.14159265358979 : 0, 1.25);
        for (double s = t.at - 26; s < t.at + 27; s += 8.8) put(Sight::Crowd, s, -in * (l.half(x(s)) + 6.5), in > 0 ? 1.5708 : -1.5708);
    }
    // Beside each lip, and beside where its landing begins: from the run-up the lip hides that, and the flags stand out over it.
    for (double s : {51.0, 350.0, 679.0, 980.0, 51.0 + table.gap, 350.0 + over.gap, 679.0 + wide.gap, 980.0 + last.gap}) for (int side : {-1, 1}) put(Sight::Feather, s, side * 12.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    put(Sight::Judges, 1010, 21, -1.5708);
    for (double s = 1000; s < 1020; s += 8.8) put(Sight::Crowd, s, -20, 1.5708);
    l.sections = {{0, "Out of the gate", "Jump at the lip. The slope behind it is steep."},
                  {x(92), "Three walls", "Ride up on edge and stay on it all the way around.", "Ride up the wall and stay on it all the way around."},
                  {x(326), "Across the hill", "Straight off the wall, straight off the lip."},
                  {x(392), "The way down", "High in. The wall lets you out into a steep drop."},
                  {x(500), "Two big ones", "Start high and early. Let the wall turn you."},
                  {x(655), "Over the table", "Jump at the lip, and you land where it's steep."},
                  {x(720), "Three more", "High in, low out."},
                  {x(955), "Last jump", "Jump it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
