// Timing: a race course laid out like the real ones. The ski federation asks for 900 to 1,200 m at 9 to 13 degrees, a straight start of
// at least 60 m with a feature or two on it, turns of about 100 degrees, and long straights between them; Canada Snowboard's manual for
// builders has every turn go the other way from the one before, and be a whole arc, not a slight bend, or riders bunch up in it.
// So: five turns, each one wall from its way in to its way out, and rollers and jumps only where the run goes straight, across the hill
// and back. The last straight heads for the lift, or nobody could roll into it. Every landing goes on far enough for whoever comes fast, and leaves room to set up for what is next.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout boarderCross() {
    // Where each turn has its middle, which way the run goes after it, and how long it is, m along the run.
    struct Turn { double at, heading, bend; };
    const Turn turns[] = {{188, 54, 66}, {366, -54, 86}, {506, 48, 82}, {757, -58, 106}, {890, 30, 86}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend});
    const Road road(legs, 1104);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {9, 0, 0, 8.1};
    const auto x = [&](double along) { return road.x(along); };
    // Degrees along the run: a few metres to stand on behind the start line, then a drop, eased off into each turn, where the pull is, and steeper again out of it.
    const Curve steep{{0, 8}, {3.5, 8}, {7, 25}, {25, 25}, {48, 12}, {76, 11.5}, {92, 12}, {107, 12}, {113, 17}, {134, 18}, {150, 12}, {178, 9}, {206, 10}, {228, 12.5}, {269, 12}, {275, 17}, {294, 17.5}, {310, 9.5}, {324, 7.5}, {342, 8}, {388, 9}, {412, 12.5}, {460, 12.5}, {482, 9}, {522, 9.5}, {546, 13}, {643, 12}, {649, 18}, {677, 18.5}, {694, 11}, {710, 8.5}, {786, 8.5}, {808, 12.5}, {846, 12.5}, {870, 9.5}, {910, 9.5}, {930, 13.5}, {1001, 13}, {1007, 19}, {1028, 17}, {1054, 10}, {1074, 8}};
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
    // Level where the lift lets people off, then the first rollers lean across the hill, off a low rise on the left, and tip over whoever only
    // stands there. A tilt would do that too, but it tips the whole hill, and this one reaches far to the side.
    l.mounds = {{48, -17, 38, 32, 3.2}};
    l.shoulder = 3;
    l.woods = {{60, 0}, {110, 0.8}};
    l.wander(road.line, 1, 1, 1);
    // From here on everything is told by how far along the run it is, and turned to lie square across it.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto rollers = [&](double s, int count, double spacing, double height) {
        l.rollers.push_back({x(s), count, spacing, height, road.heads(s), road.y(s), 11});
    };
    const auto jump = [&](double s, const Rise& shape) { l.jumps.push_back({x(s), road.y(s), 10, shape, 8, road.heads(s)});
        const Vec3 lip = spot(s - 0.3, 0), top = spot(s + shape.gap + 0.2, 0);
        l.paintAcross(lip.x, lip.y, 10, road.heads(s));
        l.paintAcross(top.x, top.y, 10.5, road.heads(s), 0.45);  // the landing begins here
    };
    // Heights and spacings vary, as on real courses, so there is no one rhythm to settle into.
    // Three jumps out of Canada Snowboard's guide for builders, and the last one bigger. Each lip points a little uphill, about as steep against the
    // run as its landing, and the landing is long, wider than the lip and has no hollow at its foot.
    Rise table{12, 2.8, 0.40, 0.26, 14, 6}, over{10, 2.41, 0.40, 0.26, 14, 6}, down{12, 2.1, 0.40, 0.25, 14, 5}, last{13, 3.3, 0.40, 0.27, 14, 6};
    table.second = 2.8; over.second = 2.7; over.notch = 0.4; down.second = 2.0; last.second = 3.6; last.notch = 0.4;
    rollers(44, 1, 12, 0.4); rollers(57, 3, 9, 0.32);
    jump(106, table);
    rollers(228, 1, 13, 0.55);
    jump(268, over);
    rollers(412, 1, 13, 0.55); rollers(427, 3, 8, 0.4);
    rollers(552, 2, 9, 0.45); rollers(573, 1, 13, 0.6);
    jump(642, down);
    rollers(812, 3, 8, 0.36);
    rollers(937, 1, 11, 0.45);
    jump(1000, last);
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
    for (double s : {106.0, 268.0, 642.0, 1000.0, 106.0 + table.gap, 268.0 + over.gap, 642.0 + down.gap, 1000.0 + last.gap}) for (int side : {-1, 1}) put(Sight::Feather, s, side * 12.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    put(Sight::Judges, 1036, 20, -1.5708);
    for (double s = 1044; s < 1086; s += 8.8) put(Sight::Crowd, s, -20, 1.5708);
    l.sections = {{0, "Out of the gate", "Absorb the rollers. They come in different sizes."},
                  {x(145), "The first bank", "Ride up the wall on edge and stay on it all the way around.", "Ride up the wall and stay on it all the way around."},
                  {x(222), "Across the hill", "Stay quiet over the lip. The far side catches you."},
                  {x(320), "The big left", "Start high and early. Let the wall turn you.", "Start high and early. Let the wall turn you."},
                  {x(408), "Pump it", "Four rollers, then straight into the next wall."},
                  {x(546), "The long straight", "Stay low and build speed. The big one is at the end."},
                  {x(698), "The horseshoe", "The longest wall. Carry your speed around it."},
                  {x(806), "Last rollers", "Soak them up, then one more bank."},
                  {x(930), "Last jump", "Land it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
