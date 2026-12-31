// The long park. It crosses the mountain and comes back: straight, a long way over to the left, straight, all the way over to
// the right, and so on. What sends a rider far stands on the straight parts, in one line, on a run half as wide as the other parks.
// The crossings are narrow and turn, with walls on the outside and small jumps on the uphill side.
// The big jumps go over ravines that cut right through the run. A lane leads round them on the right.
// It is a street that somebody began and never finished: lamps along the straight parts, a few row houses with nobody in them, cars
// that have stood at the kerb all winter, and traffic lights over the way before every ravine, where a cross street would be.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout parkAvenue() {
    const auto slope = [](double degrees) { return std::tan(degrees / 57.29577951308232); };
    Layout l;
    l.length = 4420;
    l.side = 54;
    l.shoulder = 3;
    l.woods = 0.42;
    l.wild = {8, 0, 0, 4.1, false, 0};

    // The way down, seen from above.
    const Curve way = {{0, 105}, {400, 105}, {760, -105}, {1230, -105}, {1310, -86}, {1390, -84}, {1480, -22}, {1560, -18}, {1650, 46}, {1730, 50}, {1820, 100}, {2595, 100},
                       {2690, 40}, {2770, 34}, {2920, -65}, {3280, -65}, {3490, 45}, {4420, 45}};
    l.half = {{0, 14}, {380, 13}, {430, 8.5}, {740, 8.5}, {800, 17}, {920, 17}, {960, 14}, {1200, 14}, {1250, 8.5}, {1810, 8.5}, {1850, 11}, {1965, 11}, {1990, 20}, {2100, 20},
              {2150, 11}, {2215, 11}, {2240, 20}, {2350, 20}, {2400, 11}, {2465, 11}, {2490, 21}, {2590, 21}, {2650, 8.5}, {2910, 8.5}, {2960, 16}, {3260, 16},
              {3320, 8.5}, {3470, 8.5}, {3550, 23}, {3830, 23}, {3880, 11}, {4030, 11}, {4060, 20}, {4120, 30}, {4420, 24}};
    l.flat = {{0, 12}, {380, 11}, {430, 3}, {740, 3}, {800, 15}, {920, 15}, {960, 12}, {1200, 12}, {1250, 3}, {1810, 3}, {1850, 10}, {1965, 10}, {1990, 18}, {2100, 18},
              {2150, 10}, {2215, 10}, {2240, 18}, {2350, 18}, {2400, 10}, {2465, 10}, {2490, 19}, {2590, 19}, {2650, 3}, {2910, 3}, {2960, 14}, {3260, 14},
              {3320, 3}, {3470, 3}, {3550, 21}, {3830, 21}, {3880, 10}, {4030, 10}, {4060, 16}, {4130, 25}, {4420, 21}};
    // A wall on the outside of every turn, the steeper the tighter it is.
    std::vector<Curve::Key> left, right;
    for (double x = 0; x <= l.length; x += 12) {
        const double bend = (way(x + 14) + way(x - 14) - 2 * way(x)) / (14 * 14), wall = l.flat(x) > 6 ? 0 : 27 * std::min(1.0, std::fabs(bend) / 0.008);
        left.push_back({x, slope(5 + (bend > 0 ? wall : 0))});
        right.push_back({x, slope(5 + (bend < 0 ? wall : 0))});
    }
    l.bankLeft = left;
    l.bankRight = right;

    // Ravines, and the jumps over them. `s` is where the hill falls away.
    struct Over { double s, run, high, deck, landing, width, ahead, gap; };
    const Over overs[] = {{1950, 15, 3.1, 11, 32, 11, 9.1, 5}, {2200, 15, 3.4, 14, 34, 11, 6, 6}, {2450, 15, 4.2, 16, 42, 12, 5, 7}};
    std::vector<Curve::Key> pitch = {{0, 24}, {26, 24}, {60, 13}, {110, 11}, {230, 11}, {300, 8.5}, {770, 8.5}, {800, 6}, {850, 6.5}, {880, 9}, {890, 17}, {925, 17}, {942, 9}, {1210, 9}, {1240, 8.5}, {1810, 8.5}};
    for (const Over& o : overs) {
        const double s = o.s;
        for (const Curve::Key& k : {Curve::Key{s - 125, 7}, {s - 105, 14.5}, {s - 30, 14.5}, {s - 16, 11}, {s, 8.1}, {s + 16.4, 34.5}, {s + o.landing + 14, 35}, {s + o.landing + 36, 5}}) pitch.push_back(k);
        l.tabletop(s - o.ahead - o.run, s - o.ahead, o.deck, o.landing, 0, o.width, o.high);
        l.notches.push_back({s - o.ahead + 1.5, o.gap, 14, 4});
    }
    for (const Curve::Key& k : {Curve::Key{2570, 6}, {2640, 8.5}, {2930, 8.5}, {2990, 8}, {3270, 8}, {3330, 8.5}, {3500, 8}, {3570, 7}, {3600, 14}, {3780, 14}, {3815, 7},
                                {3880, 7}, {3900, 19}, {3966, 19}, {3984, 16}, {4002, 37.5}, {4050, 38}, {4076, 5}, {4160, 5}, {4420, 7}}) pitch.push_back(k);
    l.pitch = pitch;

    // First three jumps in a row, each landing at the foot of the next.
    for (double x : {105.0, 158.0, 211.0}) l.flowJump(x, 0, 10, {12, 1.7, 0.4, slope(12), 7});
    l.flowJump(330, 0, 9, {11, 1.6, 0.4, slope(15), 8});

    // On the left a tunnel that ends in a lip (below, after `wander`), on the right a kicker in the open. Then three walls to fly over, from
    // one side to the other, each wider on top than the last.
    l.flowJump(902, 4, 10, {11, 1.7, 0.4, slope(12), 5});
    for (auto [x, y, deck] : {std::array{968.0, -4.0, 0.6}, {1050.0, 4.0, 1.3}, {1132.0, -4.0, 2.0}}) l.quarters.push_back({x, x + 76, y, 0, 1.8, 38 / 57.29577951308232, deck, 9, 0, 14, 18});

    // Metal: a long rail on the left, boxes to hop between on the right, and then the other way round.
    l.rail(2990, -8.4, 26, 0.4, 0.6, 1.5);
    l.jumpToBox(2990, 8, 7.2, 0.4, 1.5, 10, 3, 0.3);
    l.jumpToBox(3013, 8, 7.6, 0.5, 2.5, 10, 2.6, 0.4);
    l.jumpToBox(3036, 8, 8, 0.6, 3.5, 12, 2.4, 0.5);
    l.flowJump(3100, 0, 14, {11, 1.6, 0.4, slope(15), 8});
    l.rail(3170, 8, 30, 0.4, 0.6, 1.5);
    l.jumpToBox(3170, -8, 7.6, 0.5, 2, 24, 2.4, 0.4);

    // Two pipes side by side, with one ridge between them to fly over.
    for (double y : {-10.5, 10.5}) l.pipes.push_back({3570, 3815, y, 2.2, 5, 66 / 57.29577951308232, 25, 30, 1.4});

    // The last one.
    l.tabletop(3956.7, 3984, 32, 42, 0, 13, 5.8);
    l.notches.push_back({3986, 16, 18, 4});

    for (Table& t : l.tables) {
        t.right = 6;
        for (double x : {t.lip, t.knuckle}) l.paintAcross(x, t.y, t.half);
    }
    l.ways.push_back({"round-the-ravines", "Round the Ravines", "No gaps this way.", 1835, 2670, {{1835, 0}, {1888, 22}, {1948, 31}, {2066, 0}, {2196, -31}, {2320, 0}, {2448, 29}, {2540, 27}, {2610, 14}, {2670, 0}}, {{1835, 7}, {1910, 9}, {1965, 10}, {2010, 14}, {2110, 14}, {2170, 10}, {2230, 10}, {2275, 14}, {2365, 14}, {2420, 10}, {2600, 10}, {2670, 8}}});
    l.ways.push_back({"last-way-round", "The Last Way Round", "No gap this way.", 3860, 4230, {{3860, 0}, {3912, 32}, {3950, 27}, {3990, 29}, {4030, 38}, {4085, 27}, {4150, 36}, {4230, 0}}, {{3860, 7}, {3930, 11}, {4030, 11}, {4070, 16}, {4170, 16}, {4230, 9}}});  // room to slow down below the steep part
    l.sections = {{0, "Three in a row", "Let it run. Each jump lands you at the next one."},
                  {395, "Crossing left", "Street left, alley straight on. Small jumps on the street's uphill side."},
                  {790, "The underpass", "Through the tunnel and off the kicker, or past it on the right."},
                  {930, "Transfers", "Ride up one side, clear the top, land on the other. They get wider."},
                  {1225, "Crossing right", "Block by block across the hill. Turn early into the alleys, or late with the street."},
                  {1815, "Three crossings", "Every light means a gap. Stay straight and don't slow down, or go round them."},
                  {2585, "Crossing left again", "Quick feet. It goes left, down, and left again."},
                  {2935, "Rails and boxes", "Long rail on the left, boxes to hop between on the right."},
                  {3265, "One more crossing", "Off to the right. Line up a pipe on the way out."},
                  {3560, "Twin pipes", "Two pipes, side by side. Go over the ridge to swap."},
                  {3845, "The last crossing", "The big gap. Point it straight, or go round on the right."}};
    // Painted lines along what white snow alone hides.
    for (const Quarter& q : l.quarters) l.paintAlong(q.x0 + 18, q.x1 - 10, [&](double) { return q.y; });
    // A line along the near edge of every ravine, to both sides of its jump. The hill falls away behind the last one and hides it, so
    // there two more lead in to the jump from further up.
    for (const Notch& n : l.notches) for (double side : {-1.0, 1.0}) {
        l.paint({{n.x - 0.8, side * 8.4, 0}, {n.x - 0.8, side * 12.5, 0}, {n.x - 0.8, side * 16.9, 0}}, 0.6);
        if (n.x > 3900) l.paintAlong(n.x - 39.3, n.x - 6.3, [&](double x) { return side * (7.6 + 1.25 * (n.x - 0.8 - x) / 5.5); });
    }
    // An arrow where the ridge between the pipes begins.
    l.paint({{3584, -2.8, 0}, {3572, 0, 0}, {3584, 2.8, 0}});
    for (double y : {-19.5, 0.0, 19.5}) l.paintAlong(3600, 3782, [&](double) { return y; });
    l.wander(way, 0.8, 1);
    // Where the street crosses the hill it takes a block at a time, and an alley cuts the corners: straight on where the street turns, and back over it at the next one.
    l.crossing("first-alley", "The Alley", "Straight on where the street turns. Over the street and down its other side.", 418, 750, {{462, 97}, {520, 68}, {585, 0}, {640, -62}, {690, -97}}, 6.5);
    l.mouth();
    l.crossing("back-alleys", "The Back Alleys", "Cuts every corner. Look uphill where it crosses the street.", 1275, 1835, {{1330, -58}, {1390, -32}, {1480, -22}, {1520, 14}, {1570, 38}, {1650, 46}, {1690, 78}, {1740, 98}}, 5);
    l.mouth();
    // Both leave where the snow is wide and white, so the first of each has its sides painted.
    for (const Way& w : l.ways) if (!w.sign || w.half(w.x0) < 6) for (double side : {-1.0, 1.0}) l.paintAlong(w.x0 + 4, w.x0 + 52, [&](double x) { return w.line(x) + side * w.half(x); });
    l.tunnel(885, -8);
    l.bits.back().half = 2.8;
    // Small jumps on the uphill side of the crossings, and whatever else fits between them.
    for (double x : {500.0, 590.0, 670.0, 1345.0, 1435.0, 1520.0, 1605.0, 1690.0, 1775.0, 2650.0, 2730.0, 2820.0, 3370.0, 3430.0}) {
        const double heads = std::atan((l.line(x + 2) - l.line(x - 2)) / 4), up = heads < 0 ? -1 : 1;
        l.bits.push_back({Bit::Lip, x, l.line(x) + up * 4.2 / std::cos(heads), 1.2, 2.2, heads, int(up), 0});
    }
    // The blocks between street and alley have a row of houses, too.
    for (auto [x, y] : {std::pair{505.0, 62.0}, {1362, -62}, {1572, 8}, {1742, 72}}) if (std::fabs(y - l.line(x)) > l.half(x) + 9) l.sights.push_back({Sight::House, x, y - l.line(x), std::atan((l.line(x + 2) - l.line(x - 2)) / 4) + (y < l.line(x) ? 3.14159265358979 : 0), 0.8});
    // Lamps down the alleys, first on one side and then on the other, and along the street while it crosses.
    for (const Way& w : l.ways) if (!w.sign || w.half(w.x0) < 6) {
        int hand = 1;
        for (double x = w.x0 + 30; x < w.x1 - 12; x += 21, hand = -hand) {
            const double lean = std::atan((w.line(x + 2) - w.line(x - 2)) / 4), y = w.line(x) + hand * (w.half(x) + 2.2) / std::cos(lean);
            if (std::fabs(y - l.line(x)) > l.half(x) + 3) l.sights.push_back({Sight::Lamp, x, y - l.line(x), lean + (hand < 0 ? 3.14159265358979 : 0)});
        }
    }
    for (auto [from, to] : {std::pair{420.0, 750.0}, {1270.0, 1810.0}, {2650.0, 2915.0}, {3325.0, 3480.0}}) {
        int hand = 1;
        for (double x = from; x < to; x += 34, hand = -hand) {
            const double y = l.line(x) + hand * (l.half(x) + 2.6);
            bool clear = true;
            for (const Way& w : l.ways) if (x > w.x0 - 5 && x < w.x1 + 5 && std::fabs(y - w.line(x)) < w.half(x) + 3) clear = false;
            if (clear) l.sights.push_back({Sight::Lamp, x, y - l.line(x), std::atan((l.line(x + 2) - l.line(x - 2)) / 4) + (hand < 0 ? 3.14159265358979 : 0)});
        }
    }
    // The street. Whatever stands beside it keeps clear of the lanes round the ravines.
    const auto heads = [&](double x) { return std::atan((l.line(x + 2) - l.line(x - 2)) / 4); };
    const double pi = 3.14159265358979;
    const auto kerb = [&](Sight::Kind kind, double x, int side, double out, double turn = 0) {
        bool lane = false;
        const double y = l.line(x) + side * (l.half(x) + out);
        for (const Way& w : l.ways) lane = lane || (x > w.x0 - 14 && x < w.x1 + 14 && std::fabs(y - w.line(x)) < w.half(x) + (kind == Sight::House ? 9 : 4));
        if (lane) return;
        l.sights.push_back({kind, x, side * (l.half(x) + out), heads(x) + (side < 0 ? pi : 0) + turn});
    };
    for (auto [from, to] : {std::pair{12.0, 390.0}, {792.0, 1215.0}, {1845.0, 2600.0}, {2950.0, 3290.0}, {3545.0, 3840.0}, {3875.0, 4400.0}})
        for (double x = from; x < to; x += 42) for (int side : {-1, 1}) kerb(Sight::Lamp, x + (side > 0 ? 21 : 0), side, 2.6);
    for (double x : {1902.0, 2158.0, 2408.0, 3926.0}) l.sights.push_back({Sight::Signal, x, 0, heads(x)});
    for (auto [x, side] : {std::pair{58.0, 1}, {276.0, -1}, {1000.0, 1}, {3066.0, -1}, {4236.0, 1},
              // Blocks on both sides wherever the street goes straight, so that each stretch of the park reads as a street from its top.
              {120.0, -1}, {180.0, 1}, {226.0, -1}, {806.0, -1}, {850.0, 1}, {936.0, -1}, {1050.0, -1}, {1100.0, 1}, {1150.0, -1}, {2000.0, -1}, {2060.0, -1}, {2250.0, -1}, {2310.0, -1}, {2500.0, -1}, {2550.0, -1}, {2966.0, 1}, {3010.0, -1}, {3120.0, 1}, {3190.0, -1}, {3240.0, 1},
              {3580.0, -1}, {3610.0, 1}, {3680.0, 1}, {3740.0, -1}, {3790.0, 1}, {4080.0, -1}, {4150.0, -1}}) for (int k = 0; k < 3; ++k) kerb(Sight::House, x + 8 * k, side, 7.5);
    for (auto [x, side] : {std::pair{86.0, 1}, {93.0, 1}, {262.0, -1}, {348.0, 1}, {826.0, 1}, {990.0, 1}, {1176.0, -1}, {1876.0, -1}, {2302.0, -1}, {3056.0, -1}, {3222.0, 1}, {3690.0, -1}, {4228.0, 1}, {4330.0, -1}})
        kerb(Sight::Cab, x, side, 3.4, 0.12 * std::sin(x));
    l.breakUp(440, 740, 42, 5);
    l.breakUp(1260, 1800, 42, 11);
    l.breakUp(2630, 2910, 42, 12);
    l.breakUp(3320, 3480, 42, 8);
    l.strew(424, 750, 32, 6, {}, 3.2);
    l.strew(1250, 1815, 32, 6, {}, 3.2);
    l.strew(2620, 2930, 32, 6, {}, 3.2);
    l.strew(3300, 3500, 32, 6, {}, 3.2);
    for (size_t i = 1; i < l.ways.size(); ++i) l.strew(l.ways[i], 34, 5);  // not round the ravines, where the hill is steepest
    return l;
}

}  // namespace board::levels_
