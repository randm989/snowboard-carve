// An ordinary blue through the woods that comes out of the trees above a sea. The snow ahead begins to roll: first swells to soak up, then
// waves that throw a fast rider, then, after a calm, a sea that runs from both sides at once, whose crests are the banks to turn on. One last
// wave stands before the shore. The sea is the only strange thing here, and all of it is ridden as snow.
// The waves come up the hill toward the rider and lie still by the time anybody is on them: Layout::Heave, `comes`.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout groundswell() {
    Layout l;
    l.length = 1720;
    l.side = 72;
    l.wild = {8, 0.25, 0.3, 4.2, false};
    // Steeper wherever waves lie, or somebody who stops in a trough stays there.
    l.pitch = {{0, 23}, {32, 24}, {64, 13}, {170, 14}, {300, 12}, {370, 13}, {560, 13.5}, {620, 15.5}, {755, 18.7}, {890, 18.7}, {950, 12.5}, {1080, 12}, {1130, 15.5}, {1470, 15.5}, {1515, 20.5}, {1585, 20.5}, {1665, 9}, {1720, 7}};
    // Out of the woods it opens onto a bay. What is ridden there is a channel, and it swings further than it is wide, with a reef on the inside of every bend.
    l.half = {{0, 14}, {60, 9.5}, {280, 9.5}, {370, 10.5}, {620, 10}, {1080, 10}, {1470, 10.5}, {1525, 14}, {1600, 14}, {1720, 18}};
    l.flat = {{0, 6}, {280, 5}, {1470, 6}, {1525, 9}, {1720, 9}};
    l.bankLeft = l.bankRight = {{0, 0.10}, {60, 0.22}, {290, 0.2}, {380, 0.04}, {1600, 0.04}, {1720, 0.12}};
    l.shoulder = 8;
    l.woods = {{0, 0.7}, {60, 0.95}, {300, 0.95}, {380, 0}, {1590, 0}, {1660, 0.6}, {1720, 0.5}};
    l.besides = 0.6;
    l.beside = surfaces::medium;
    l.heaveHalf = 30;  // past that they grow lower: the way round for whoever wants less of it
    l.seaFrom = 365, l.seaTo = 1610;

    // Teach: low and long. Then taller, and then short and tall enough to leave the snow from.
    l.swell(385, 4, 44, 1.0, 1.5);
    l.swell(625, 3, 42, 1.9, -1.2);
    l.swell(770, 3, 37, 2.5, 0.8);
    // Twist: the crests stand on the left and the right in turn, and the run swings between them.
    std::vector<Curve::Key> line{{0, 0}, {1085, 0}};
    std::vector<Curve::Key> lean, up;
    constexpr double apart = 62, angle = 6;
    for (int i = 0; i < 6; ++i) line.push_back({1100 + (i + 0.5) * apart, i % 2 ? 8.0 : -8.0});  // where the run is furthest left the snow falls away to the right
    line.push_back({1100 + 6 * apart, 0});
    for (int i = 0; i <= 6 * 16; ++i) {
        const double s = i % 16 ? std::sin(i * 3.14159265 / 16) : 0, at = angle * s * std::fabs(s);  // squared, so that it goes over from one side to the other without a crease
        lean.push_back({1100 + i * apart / 16, at});
        up.push_back({1100 + i * apart / 16, -0.6 * std::fabs(std::tan(at / 57.29578)) * l.heaveHalf});  // or its middle would go up and down as much as its sides
    }
    l.spine = line;
    l.line = {{0, 0}, {370, 0}, {451, -13}, {539, 14}, {614, -12}, {690, 13}, {786, -12}, {865, 13}, {955, -14}, {1045, 13}, {1131, -13}, {1193, 12}, {1255, -12}, {1317, 12}, {1379, -12}, {1441, 12}, {1520, -5}, {1605, 9}, {1720, 0}};
    // Black rocks where the straight way through would be. Each reef ends where the channel begins and runs out to sea on its other side. In the waves they stand on the crests, to be seen over the one before.
    for (double x : {451.0, 539.0, 614.0, 690.0, 786.0, 865.0, 955.0, 1045.0, 1131.0, 1193.0, 1255.0, 1317.0, 1379.0, 1441.0}) {
        const double at = l.line(x), way = at > 0 ? 1 : -1, edge = std::fabs(at) - l.half(x) - 2;
        const auto reef = [&](double from, double to) { l.island(x - 3, std::min(way * (edge - from), way * (edge - to)) - at, std::max(way * (edge - from), way * (edge - to)) - at, 1, true); };
        if (int(x) % 2) { reef(0, 6); reef(13, 30); } else reef(0, 30);  // some have a gap, for whoever would rather thread them than go round
    }
    l.swells(1100, up, lean);
    // The one that everybody remembers.
    l.swell(1528, 1, 52, 4.2);

    const auto buoy = [&](double x, double off, double tilt) { l.sights.push_back({Sight::Buoy, x, off, 0.4 * tilt, 1, 0, 0.22 * tilt}); };
    // On the channel's edge beside the tip of each reef.
    for (double x : {451.0, 539.0, 614.0, 690.0, 786.0, 865.0, 955.0, 1045.0, 1193.0, 1317.0, 1441.0}) { const double way = l.line(x) > 0 ? 1 : -1; buoy(x - 7, -way * (l.half(x) + 0.7), way * (0.6 + 0.4 * std::sin(x))); }
    l.sights.push_back({Sight::Lighthouse, 1622, 33, 0, 1.3});

    l.sections = {{0, "Groundswell", "Quick turns through the trees. It opens up below."},
                  {330, "Out of the trees", "Is the ground moving? Stay loose, and go around the buoys. There are rocks behind them."},
                  {590, "It's getting bigger", "Take it slow and roll over them, or let it run and get some air. "},
                  {915, "The calm", "Breathe out. Long, easy turns between the buoys."},
                  {1070, "Cross sea", "Now they come from both sides. Turn up on each one like a bank."},
                  {1478, "The big one", "Straight at it, flat base, but not flat out. Or go around the side."},
                  {1615, "Ashore", "Solid ground. Let it run."}};
    // The big shape: across to the left through the woods, straight down into the waves, and right across the hill in the calm.
    l.wander({{0, 0}, {60, 4}, {130, -26}, {205, -8}, {290, -44}, {375, -56}, {600, -56}, {900, -50}, {1090, 14}, {1480, 14}, {1640, 14}, {1720, 26}}, 0.8);
    l.breakUp(45, 320, 38, 6, {0.6, 0.8, 1, 0, 0.6, 0.8, 0.6, 0, 0.6});
    return l;
}

}  // namespace board::levels_
