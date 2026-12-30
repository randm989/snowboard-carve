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
    const Turn turns[] = {{188, 54, 66}, {366, -54, 86}, {506, 48, 82}, {735, -58, 106}, {868, 30, 86}};
    std::vector<Road::Leg> legs{{0, 0}};
    for (const Turn& t : turns) legs.push_back({t.at, t.heading, t.bend});
    const Road road(legs, 1068);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {9, 0, 0, 8.1};
    const auto x = [&](double along) { return road.x(along); };
    // Degrees along the run: steep out of the gate, eased off into each turn, where the pull is, and steeper again out of it.
    const Curve steep{{0, 13}, {30, 11.5}, {76, 11.5}, {100, 13}, {140, 13}, {178, 9}, {206, 10}, {228, 14}, {305, 14}, {335, 9}, {388, 9}, {412, 12.5}, {460, 12.5}, {482, 9}, {522, 9.5}, {546, 14}, {640, 14}, {688, 8.5}, {764, 8.5}, {786, 12.5}, {824, 12.5}, {848, 9.5}, {888, 9.5}, {908, 14.5}, {1002, 14.5}, {1028, 8.5}};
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
    l.marked = true;
    l.wander(road.line, 1, 1, 1);
    // From here on everything is told by how far along the run it is, and turned to lie square across it.
    const auto spot = [&](double s, double off) { return Vec3{x(s) - off * std::sin(road.heads(s)), road.y(s) + off * std::cos(road.heads(s)), 0}; };
    const auto pole = [&](double s, double off) { const Vec3 p = spot(s, off); l.poles.push_back({p.x, p.y}); };
    const auto rollers = [&](double s, int count, double spacing, double height) {
        l.rollers.push_back({x(s), count, spacing, height, road.heads(s), road.y(s), 11});
        for (int i = 0; i < count; ++i) for (double side : {-5.0, 5.0}) pole(s + (i + 0.5) * spacing, side);  // at each crest, which is hard to see from above
    };
    const auto jump = [&](double s, const Rise& shape) { l.jumps.push_back({x(s), road.y(s), 10, shape, 8, road.heads(s)}); for (double side : {-7.0, 7.0}) pole(s, side); };
    // Heights and spacings vary, as on real courses, so there is no one rhythm to settle into.
    // Each jump is a long run up and a landing at one slope, steeper than the run and longer than anybody flies. Test riders come to them
    // at 45 to 63 km/h and land as from 0.3 to 0.9 m onto level snow. The jumps before these gave them 1 to 1.8 m. Whoever is slow rolls over.
    const Rise small{26, 3.8, 0.35, 0.20, 7}, big{29, 4.6, 0.35, 0.20, 9};
    rollers(22, 1, 14, 0.6); rollers(38, 1, 11, 0.4); rollers(51, 2, 10, 0.4);
    jump(106, small);
    rollers(228, 1, 13, 0.55);
    jump(276, small);
    rollers(414, 1, 13, 0.55); rollers(430, 2, 10, 0.4);
    rollers(552, 1, 12, 0.5); rollers(566, 1, 10, 0.4);
    jump(618, big);
    rollers(790, 1, 12, 0.5); rollers(803, 1, 15, 0.7);
    rollers(910, 1, 11, 0.45);
    jump(964, big);
    for (const Turn& t : turns) for (double s : {t.at - 18, t.at, t.at + 18}) pole(s, (road.heads(t.at + 9) > road.heads(t.at - 9) ? 1 : -1) * 5.0);  // on the inside
    // Race day: an arch over the start, a flag on the inside of every turn, and people along the top of the walls, where the view is.
    const auto put = [&](Sight::Kind kind, double s, double off, double yaw = 0, double scale = 1) { const Vec3 p = spot(s, off); l.sights.push_back({kind, p.x, p.y - l.line(p.x), road.heads(s) + yaw, scale}); };
    put(Sight::StartArch, 12, 0, 0, 1.6);
    for (const Turn& t : turns) {
        const int in = road.heads(t.at + 9) > road.heads(t.at - 9) ? 1 : -1;
        for (double s : {t.at - 24, t.at, t.at + 24}) put(Sight::Feather, s, in * (l.half(x(s)) + 1.5), in < 0 ? 3.14159265358979 : 0, 1.25);
        for (double s = t.at - 26; s < t.at + 27; s += 8.8) put(Sight::Crowd, s, -in * (l.half(x(s)) + 6.5), in > 0 ? 1.5708 : -1.5708);
    }
    for (double s : {106.0, 276.0, 618.0, 964.0}) for (int side : {-1, 1}) put(Sight::Feather, s, side * 12.5, side < 0 ? 3.14159265358979 : 0, 1.25);
    put(Sight::Judges, 1000, 17, -1.5708);
    for (double s = 1008; s < 1050; s += 8.8) put(Sight::Crowd, s, -14, 1.5708);
    l.sections = {{0, "Out of the gate", "Absorb the rollers. They come in different sizes."},
                  {x(145), "The first bank", "Ride up the wall on edge and stay on it all the way around.", "Ride up the wall and stay on it all the way around."},
                  {x(222), "Across the hill", "Stay quiet over the lip. The far side catches you."},
                  {x(320), "The big left", "Start high and early. Let the wall turn you.", "Start high and early. Let the wall turn you."},
                  {x(408), "Pump it", "Three rollers, then straight into the next wall."},
                  {x(546), "The long straight", "Stay low and build speed. The big one is at the end."},
                  {x(676), "The horseshoe", "The longest wall. Carry your speed around it."},
                  {x(784), "Last rollers", "Soak them up, then one more bank."},
                  {x(900), "Last jump", "Land it straight. The finish is right there."}};
    return l;
}

}  // namespace board::levels_
