// Carving over spines: a face above the tree line, too steep for snow to lie even, so that it stands in ribs down the hill.
// Riding them is a rhythm: light over the crest, heavy in the gully, and back. First come lower ones, then a ledge that leads
// over to the wall, where they are taller. At its foot the snow has torn away from what lies below: a crack right across, which
// has to be jumped. The shapes are from photos of real faces and an account of the Marushka Spines in Alaska, where a sharp
// ridge forks three times on its way down.
// Most go nearly straight down. Where they cross the hill nobody can stay on them. The seed is the best of 14 for riding:
// tests/test_spines.cpp and test_levels ride them, and a change here needs that search again.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout spines() {
    Layout l;
    l.length = 1278;
    l.side = 50;
    l.treeless = true;
    l.pitch = {{0, 14}, {8, 25}, {22, 25}, {44, 16}, {74, 33}, {310, 34}, {365, 17}, {430, 15}, {480, 35}, {880, 36}, {925, 24}, {955, 18}, {1002, 18}, {1010, 33}, {1017, 33}, {1050, 33}, {1088, 37},
               {1143, 22}, {1188, 15}, {1238, 11}, {1278, 8}};
    l.half = {{0, 12}, {70, 19}, {1278, 19}};
    // Wind has packed the ridge. Below the wall lies all that has slid off it.
    l.snow = surfaces::medium;
    l.patches = {{-40, 44, -80, 80, surfaces::groomed, 0.9, 20}, {990, 1158, -80, 80, surfaces::groomed, 0.6, 15}, {1183, 1253, -80, 80, surfaces::deep, 0.6, 30}, {1253, 1508, -90, 90, surfaces::groomed, 0.8, 30}};
    l.chop = {{0, 0}, {340, 0}, {380, 0.05}, {430, 0}, {1168, 0}, {1193, 0.07}, {1238, 0.07}, {1258, 0}};
    // As on a real face, no two are alike: they start and end at different heights, and stand closer here and further apart
    // there. Most lean aside a little and wind, one side is often steeper, and some split in two.
    uint32_t seed = 13;
    const auto any = [&seed](double from, double to) { seed = seed * 1664525u + 1013904223u; return from + (to - from) * double(seed >> 8) / 16777216.0; };
    const auto face = [&](double from, double to, double low, double high) {
        for (double y = -78; y < 78; y += any(15, 24))
            for (double x = from + any(0, 60); x < to - 60;) {
                const double length = any(80, 260), height = any(low, high), wide = 5 + 3 * height, steep = any(-0.35, 0.35);
                Rib r{x, std::min(x + length, to + any(-50, 60)), y + any(-2.5, 2.5), height, wide * (1 + steep), wide * (1 - steep), 0.0012 * y + any(-0.05, 0.05), any(1.5, 5), any(0, 6.28)};
                l.ribs.push_back(r);
                // It splits, and the new one may split again.
                for (int forks = 0; forks < 3 && any(0, 1) < 0.4 && r.x1 - r.x0 > 130; ++forks) {
                    const double at = r.x0 + any(0.3, 0.5) * (r.x1 - r.x0), aside = r.lean < 0 ? 1 : -1;
                    r = {at, std::min(at + any(110, 200), to + 60), r.crest(at), 0.85 * r.height, 0.9 * r.left, 0.9 * r.right, aside * any(0.07, 0.105), 1, any(0, 6.28)};
                    l.ribs.push_back(r);
                }
                x += length * any(0.75, 1) + any(0, 30);
            }
    };
    face(48, 335, 0.8, 2.3);
    face(455, 940, 1.0, 3.0);
    // Rock breaks through where the snow is thin, at the head of the ridges beside the run, and lower down it lies under lumps
    // of snow. None of it is in the middle, where even a few rocks ended half of all rides.
    const auto rock = [&](double x, double y, double size) {
        const double across = x < 400 ? 0 : -66;
        if (x > 120 && std::fabs(y) > 27 && std::fabs(y + across) < 110) l.boulder(x, y, size);  // past that the land ends
    };
    const size_t ridges = l.ribs.size();
    // Small ribs hang from the sides of the big ones, but not where most people ride.
    for (size_t i = 0; i < ridges; ++i) if (const Rib r = l.ribs[i]; std::fabs(r.crest(r.x0 + 40)) > 25)
        for (int side : {-1, 1}) for (double x = r.x0 + any(15, 60); x < r.x1 - 40; x += any(35, 80))
            l.ribs.push_back({x, x + any(30, 60), r.crest(x) + side * any(3, 5), any(0.4, 0.9), 2.6, 2.6, side * any(0.03, 0.10), 0.3, any(0, 6.28)});
    for (size_t i = 0; i < ridges; ++i) {
        const Rib r = l.ribs[i];
        rock(r.x0 + 6, r.crest(r.x0 + 6), any(0.9, 1.4));
        if (any(0, 1) < 0.5) rock(r.x0 + 1, r.crest(r.x0) + any(2.5, 4), any(0.6, 1));
    }
    for (const double from : {250.0, 760.0, 850.0, 905.0}) for (int side : {-1, 1}) {
        const double middle = side * any(36, 62);
        for (int i = 0; i < 6; ++i) {
            const double x = from + any(0, 60), y = middle + any(-11, 11), size = any(0.8, 1.7);
            l.ribs.push_back({x, x + 9 * size + 4, y, size, 2.6 * size, 2.6 * size, 0, 0, 0});
            if (i % 2) rock(x + 6 * size, y + 0.6, 0.8 * size);
        }
    }
    // Wind has built an edge along the left of the ridge. Off it, or round it on the right.
    l.ledges.push_back({60, -21, -7, 1.6, 12});
    // And another where the wall breaks away, on its left, for whoever is still slow from the ledge.
    l.ledges.push_back({468, -19, -4, 1.5, 10});
    l.boulder(466.5, -20.6, 1.3);  // from above nobody would see it, so a rock sticks out at its far end. Nothing up here is marked by people
    // The crack: the run gets less steep before it and steeper past it, so that whoever is over it lands on a slope like their flight.
    // It gets steeper for 80 m, as fast riders fly far, and further with a hop.
    l.flowJump(1008, 0, 26, {10.5, 1.5, 0.5, 0.5, 3}, false);
    // Snow still bridges it in one place, at the left edge of the run past the end of the jump. Whoever would rather not fly has to slow down and find it: two rocks stand at its outer side, one before the crack and one past it.
    l.notches = {{1008, 5, 14, 60, 0, -1, -16.5, 1.9}};
    l.boulder(1000, -21.6, 2.4); l.boulder(1019, -21.4, 1.8);
    // Straight on from the ledge, 20 m outside the run, a wall of rock stands out of the snow. Without it the safest way down was to go
    // straight and miss the ridges altogether. The rocks touch, as test riders went through any gap, and are tall enough to be seen from
    // the ledge in time to turn.
    // It has one break in it, and behind that a chute goes straight down between two more walls: no ridges and no room, and at its foot a way back over the last
    // of the ridges, for whoever sees it from the ledge and doesn't turn left with everybody else.
    for (int i = 0; i < 10; ++i) if (i != 3 && i != 4) l.boulder(463 + 0.8 * std::sin(i * 2.1), 43 + 5.6 * i, 4.0 + 0.6 * std::sin(i * 1.7));
    // What came down the wall has set below the crack in long heaps, and none lies below another: whoever lands has to choose at once, over it or round it, again and again to the end.
    for (auto [x, y] : {std::pair{1092.0, -13.0}, {1096, 12}, {1126, 0}, {1160, -12}, {1164, 13}, {1196, 1}, {1228, -12.5}, {1230, 12}}) l.mounds.push_back({x, y, 24, 9.5, 2.2});
    // The whole face creeps downhill, and where it does, it has cracked. Each row of cracks leaves another part of the run open, so no one line gets to the bottom. Turns from ridge to ridge lead
    // past them, for who sees the next row in time: after any change here run test_spines, which rides that way. None right above the big crack, which takes a run up.
    l.cracks = {{575, 1.5, 9, 6, 2}, {652, -9.5, 9.5, 6, -2}, {738, 18, 6.5, 6, 1.5}, {744, -11, 9.5, 6, 1}, {806, -10, 8.5, 6, -2}, {814, 3, 6.5, 6, 1}, {872, -2.5, 8, 6, 2},
                {688, 42, 10, 11, 1, 14, 0.25}, {690, 80, 16, 11, -2, 14, 0.25}, {794, 60, 31, 11, -3, 14, 0.25}, {850, 60, 35, 11, 3, 14, 0.25},  // and where The Slot opens out
                {1130, -14, 6, 5, 1}, {1133, 14, 6, 5, -1}, {1168, 0, 6.5, 6, 1}, {1203, -14, 6, 5, -1}, {1200, 14.5, 6, 5, 1}};
    // Whoever goes straight on from the ledge and misses The Slot too comes to where the mountain ends. That was a smooth way round the whole wall.
    l.brinks.push_back({466, 500, 915, 965, 1, 76, 30, 5, true});
    l.sections = {{0, "The ridge", "Nothing up here but snow. Sit back a little and drop in."},
                  {62, "First spines", "Off the edge on the left, or roll in on the right. Then up one side and down the other."},
                  {350, "The ledge", "Breathe. Left to the big ones, or straight on through the gap in the rocks."},
                  {465, "The wall", "Drop in off the edge on the left, or roll in. Then side to side over the ridges. There are cracks in the dips between them."},
                  {915, "The big crack", "Straight at it, let it run. Or slow down for the snow bridge on the left, by the big rock."},
                  {1148, "Runout", "Big open turns. Stay back and let it float."}};
    l.wander({{0, 0}, {315, 0}, {490, -66}, {1278, -66}}, 0, 0);
    // The chute, as it lies on the hill: one long bend between its walls, while the run has gone off to the left. Then it comes back over the
    // ridges, crosses the run and meets it from the far side.
    const Curve& route = l.route;
    const double chute = 3.5;
    const auto bent = [](double x) { return 3.5 + 4 * std::sin(std::min(1.0, std::max(0.0, (x - 462) / 104)) * 3.1416); };
    l.ribs.erase(std::remove_if(l.ribs.begin(), l.ribs.end(), [&](const Rib& r) { return r.x1 > 455 && r.x0 < 650 && std::fabs(r.crest(std::max(r.x0, 455.0)) + route(550) - chute) < 15; }), l.ribs.end());
    l.features.erase(std::remove_if(l.features.begin(), l.features.end(), [&](const Feature& f) { return f.x0 > 468 && f.x0 < 660 && std::fabs((f.y0 + f.y1) / 2 - bent(f.x0)) < 12; }), l.features.end());
    for (int i = 0; i < 11; ++i) for (int s : {-1, 1}) l.boulder(471 + 7.2 * i + 1.5 * std::sin(2.7 * i + s), bent(471 + 7.2 * i) + s * (12 + 0.7 * std::sin(1.3 * i + s)), 2.6 + 0.7 * std::sin(1.9 * i + 2 * s));
    l.ways.push_back({"couloir", "The Slot", "One long bend between the rocks. No room to change your mind.", 372, 985, Curve{{372, l.line(372)}, {385, -14}, {435, chute}, {462, chute}, {488, 6.3}, {514, 7.5}, {540, 6.3}, {566, chute}, {640, chute - 6}, {860, -55}, {915, -76}, {950, -78}, {985, -66}}, Curve{{550, 5}, {600, 12}}, surfaces::medium});
    return l;
}

}  // namespace board::levels_
