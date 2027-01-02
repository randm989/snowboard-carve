// The long park. It crosses the mountain and comes back: straight, a long way over to the left, straight, all the way over to
// the right, and so on. What sends a rider far stands on the straight parts, in one line, on a run half as wide as the other parks.
// The crossings are narrow and turn, with walls on the outside and small jumps on the uphill side.
// The big jumps go over ravines that cut right through the run. A lane leads round them on the right.
// Between the jumps the straight parts jog aside by about the width of the street, so that going straight gets nobody to the next one.
// It is a street that somebody began and never finished: lamps along the straight parts, a few row houses with nobody in them, cars
// that have stood at the kerb all winter, and traffic lights over the way before every ravine, where a cross street would be.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout parkAvenue() {
    const auto tangent = [](double degrees) { return std::tan(degrees / 57.29577951308232); };
    Layout l;
    l.length = 4420;
    l.side = 54;
    l.shoulder = 3;
    l.woods = 0.42;
    l.wild = {8, 0, 0, 4.1, false, 0};

    // The way down, seen from above.
    const Curve crosses = {{0, 105}, {400, 105}, {760, -105}, {1230, -105}, {1310, -86}, {1390, -84}, {1480, -22}, {1560, -18}, {1650, 46}, {1730, 50}, {1820, 100}, {2595, 100},
                       {2690, 40}, {2770, 34}, {2920, -65}, {3280, -65}, {3490, 45}, {4420, 45}};
    // Where it points straight down it still jogs, a block to one side and back, between whatever stands on it. A jog is about as wide as the
    // street there, so that nobody gets from one jump to the next without turning.
    const Curve jogs = {{0, 0}, {35, 0}, {88, 15}, {182, 15}, {236, -11}, {318, -11}, {400, 0}, {770, 0}, {845, 16}, {944, 16}, {990, -7}, {1044, -7}, {1086, 15}, {1136, 15}, {1178, -7}, {1226, -7}, {1275, 0},
                        {1840, 0}, {1895, -12}, {2034, -12}, {2125, 16}, {2284, 16}, {2375, -14}, {2534, -14}, {2600, 0}, {2905, 0}, {2966, 10}, {3132, 10}, {3184, -12}, {3222, -12}, {3290, 0},
                        {3496, 0}, {3560, 11}, {3676, 11}, {3718, -11}, {3812, -11}, {3864, 13}, {4074, 13}, {4164, -12}, {4268, -12}, {4312, 11}, {4420, 11}};
    std::vector<Curve::Key> bends;
    for (double x = 0; x <= l.length; x += 4) bends.push_back({x, crosses(x) + jogs(x)});
    const Curve way = Curve::through(bends);
    l.half = {{0, 14}, {40, 14}, {90, 14.5}, {340, 14.5}, {430, 8.5}, {740, 8.5}, {800, 17.5}, {940, 17.5}, {990, 12}, {1226, 12}, {1250, 8.5}, {1810, 8.5}, {1850, 11}, {1965, 11}, {1990, 16}, {2100, 15},
              {2150, 11}, {2215, 11}, {2240, 16}, {2350, 15}, {2400, 11}, {2465, 11}, {2490, 16}, {2590, 16}, {2660, 13}, {2710, 8.5}, {2910, 8.5}, {2960, 16}, {3260, 16},
              {3320, 8.5}, {3470, 8.5}, {3550, 23}, {3830, 23}, {3880, 11}, {4030, 11}, {4060, 20}, {4120, 18}, {4210, 17}, {4420, 17}};
    l.flat = {{0, 12}, {40, 12}, {90, 13}, {340, 13}, {430, 3}, {740, 3}, {800, 16}, {940, 16}, {990, 10.5}, {1226, 10.5}, {1250, 3}, {1810, 3}, {1850, 10}, {1965, 10}, {1990, 14}, {2100, 13},
              {2150, 10}, {2215, 10}, {2240, 14}, {2350, 13}, {2400, 10}, {2465, 10}, {2490, 14}, {2590, 14}, {2650, 3}, {2910, 3}, {2960, 14}, {3260, 14},
              {3320, 3}, {3470, 3}, {3550, 21}, {3830, 21}, {3880, 10}, {4030, 10}, {4060, 16}, {4130, 16}, {4210, 15}, {4420, 15}};
    // A wall on the outside of every turn, the steeper the tighter it is.
    std::vector<Curve::Key> left, right;
    for (double x = 0; x <= l.length; x += 12) {
        const double bend = (way(x + 14) + way(x - 14) - 2 * way(x)) / (14 * 14), wall = (l.flat(x) > 6 ? 16 : 27) * std::min(1.0, std::fabs(bend) / 0.008);
        left.push_back({x, tangent(5 + (bend > 0 ? wall : 0))});
        right.push_back({x, tangent(5 + (bend < 0 ? wall : 0))});
    }
    l.bankLeft = left;
    l.bankRight = right;

    // A row of jumps side by side, each another kind. What they share is where they end, `k`, and the landing after it: the hill falls away there, steeper and
    // steeper, so that somebody much too fast still comes down on it. The snow before it is nearly level, or everybody would be too fast.
    std::vector<Curve::Key> pitch = {{0, 24}, {26, 24}, {60, 9}};
    enum Kind { Small, Middling, Large, StepUp, StepDown, Gap };
    const auto row = [&](double k, double landing, double before, double after, std::initializer_list<std::pair<Kind, double>> jumps) {
        for (const Curve::Key& p : {Curve::Key{k - before, 9.2}, {k - 1, 9.2}, {k + 5, 24}, {k + landing / 2, 28}, {k + landing - 6, 29.5}, {k + landing, 28}, {k + landing + 22, after}}) pitch.push_back(p);
        for (const auto& [kind, y] : jumps) {
            if (kind <= Large) {
                struct Size { double run, high, deck, wide; };
                const Size z = std::array<Size, 3>{{{12, 1.5, 5, 7}, {15, 2.6, 8, 7.5}, {19, 3.9, 11, 8.5}}}[size_t(kind)];
                l.tabletop(k - z.deck - z.run, k - z.deck, z.deck, 0.85 * landing, y, z.wide, z.high);
            } else {
                Rise up = kind == StepUp ? Rise{14, 2.8, 0.5, tangent(7), 14, 14} : kind == StepDown ? Rise{15, 2.8, 0.5, tangent(7), 14, 11} : Rise{17, 3.3, 0.5, tangent(7), 14, 11};
                up.second = kind == StepUp ? 2.9 : kind == StepDown ? 1.4 : 3.0;
                up.notch = kind == StepUp ? 1.3 : kind == StepDown ? 0.5 : 1.0;
                if (kind == StepUp) up.steep = tangent(4);
                l.flowJump(k - up.gap - (kind == StepUp ? 18 : 0), y, 8, up);  // a step up has a level top after it, long enough for whoever is fast
                l.jumps.back().side = 2.5;
            }
        }
    };
    row(136, 42, 42, 7, {{Small, -9}, {StepUp, 0}, {Middling, 9}});
    row(268, 46, 44, 5, {{Large, -9}, {Small, 0.5}, {StepDown, 9.5}});
    for (const Curve::Key& k : {Curve::Key{395, 7}, {430, 8.5}, {770, 8.5}, {800, 6}}) pitch.push_back(k);

    // On the left a tunnel that ends in a lip (below, after `wander`), on the right two in the open. Then three walls to fly over, from
    // one side to the other, each wider on top than the last.
    row(902, 40, 46, 8, {{StepDown, 3.5}, {Middling, 12}});
    for (auto [x, y, deck] : {std::array{990.0, -3.0, 0.6}, {1084.0, 3.0, 1.3}, {1176.0, -3.0, 2.0}}) l.quarters.push_back({x, x + 56, y, 0, 1.8, 38 / 57.29577951308232, deck, 9, 0, 14, 18});
    for (const Curve::Key& k : {Curve::Key{1210, 9}, {1240, 8.5}, {1810, 8.5}}) pitch.push_back(k);

    // Three ravines, and three ways over them: a table top with a hole in it, a step up to the far side, and a step down that is the longest of them.
    // `s` is where the hill falls away.
    for (const double s : {1950.0, 2200.0, 2450.0}) {
        const double falls = s > 2400 ? 17 : s > 2100 ? 15 : 14;  // the longest needs the most speed
        for (const Curve::Key& k : {Curve::Key{s - 118, 7}, {s - 100, falls}, {s - 38, falls}, {s - 26, 10.5}, {s, 10.5}, {s + 7, 25}, {s + 30, 31}, {s + 54, 34}, {s + 60, 31}, {s + 84, 5}}) pitch.push_back(k);
    }
    l.tabletop(1950 - 9 - 16, 1950 - 9, 9, 50, 0, 11, 3.4);
    l.notches.push_back({1950 - 9 + 1.5, 5.5, 14, 4});
    Rise over{17, 3.7, 0.5, tangent(4), 14, 7};
    over.second = 3.6;
    l.flowJump(2200 - 25, 0, 11, over);
    l.notches.push_back({2200 - 25 + 1.0, 3.6, 14, 4});
    Rise off{17, 3.6, 0.5, tangent(7), 14, 11};
    off.second = 1.6;
    l.flowJump(2450 - 11, 0, 12, off);
    l.notches.push_back({2450 - 11 + 1.2, 4.8, 14, 4});

    // The yard of the ironworks: hardly steep, so that nobody comes to the metal too fast, but for one row down a steep bank. What stands on it follows `wander`.
    for (const Curve::Key& k : {Curve::Key{2570, 6}, {2640, 8.5}, {2920, 8}, {2950, 7}, {3098, 7}, {3106, 18}, {3136, 21}, {3150, 7}, {3270, 7}, {3330, 8.5}, {3500, 8}, {3570, 9}, {3600, 14}, {3780, 14}, {3815, 7},
                                {3880, 7}, {3900, 17}, {3950, 17}, {3984, 14}, {4002, 34}, {4050, 38}, {4066, 36}, {4094, 4}, {4170, 5}, {4420, 7}}) pitch.push_back(k);
    for (Curve::Key& k : pitch) k.value = std::max(k.value, 8.8);  // a jog across the hill takes some of it away, and nobody should come to a stop there
    l.pitch = pitch;

    // Two pipes side by side, with one ridge between them. Halfway they stop, and the next two begin a street's width further right.
    for (double y : {-10.5, 10.5}) for (auto [x0, x1] : {std::pair{3570.0, 3688.0}, {3706.0, 3815.0}}) l.pipes.push_back({x0, x1, y, 2.4, 5, 84 / 57.29577951308232, 20, 22, 1.4});

    // The last one.
    l.tabletop(3956.7, 3984, 32, 56, 0, 13, 5.8);
    l.notches.push_back({3986, 16, 18, 4});

    for (Table& t : l.tables) {
        t.side = t.right = t.half < 5 ? 2.5 : 6;
        for (double x : {t.lip, t.knuckle}) l.paintAcross(x, t.y, t.half - 0.4);
    }
    l.ways.push_back({"round-the-ravines", "Round the Ravines", "No gaps this way.", 1835, 2670, {{1835, 0}, {1888, 22}, {1948, 31}, {2104, 0}, {2196, -29}, {2342, 0}, {2448, 29}, {2540, 27}, {2610, 14}, {2670, 0}}, {{1835, 7}, {1910, 9}, {1965, 11}, {2010, 16}, {2110, 15}, {2170, 11}, {2230, 10}, {2275, 14}, {2365, 14}, {2420, 10}, {2600, 10}, {2670, 8}}});
    l.ways.push_back({"last-way-round", "The Last Way Round", "No gap this way. Round the back of the houses.", 3860, 4390, {{3860, 0}, {3912, 32}, {3950, 27}, {3990, 29}, {4030, 38}, {4085, 27}, {4200, 48}, {4290, 32}, {4345, 12}, {4390, 0}}, {{3860, 7}, {3930, 11}, {4030, 11}, {4070, 14}, {4110, 12}, {4160, 9}, {4390, 9}}});  // room to slow down below the steep part
    l.sections = {{0, "The first two blocks", "Three jumps side by side, then three more. The low ones are for speed."},
                  {395, "Crossing left", "Street left, alley straight on. Handrails and ledges on the street's uphill side."},
                  {790, "The underpass", "Through the tunnel, or over a step down or a table top on the right."},
                  {945, "Transfers", "On the right, a kicker to the roofs. On the left, ride up one side and land on the other."},
                  {1225, "Crossing right", "Block by block across the hill. Turn early into the alleys, or late with the street."},
                  {1815, "Three crossings", "Every light means a gap. A table top, a step up, a long step down. Or go round."},
                  {2585, "Crossing left again", "Quick feet. It goes left, down, and left again."},
                  {2935, "The ironworks", "Four rows of metal, and nothing in them twice. Go flat, and let the bends turn you."},
                  {3265, "One more crossing", "Off to the right. Line up a pipe on the way out."},
                  {3560, "Twin pipes", "Two pipes, side by side. Pick one and go up the wall. You'll drop back in."},
                  {3845, "The last crossing", "The big gap. Point it straight, or go round on the right."},
                  {4200, "The last yard", "One more piece of metal, or two. On the right, one more row of roofs."}};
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
    for (double y : {-19.5, 0.0, 19.5}) for (auto [from, to] : {std::pair{3600.0, 3674.0}, {3720.0, 3782.0}}) l.paintAlong(from, to, [&](double) { return y; });
    l.wander(way, 0.8, 1);
    // Where the street crosses the hill it takes a block at a time, and an alley cuts the corners: straight on where the street turns, and back over it at the next one.
    l.crossing("first-alley", "The Alley", "Straight on where the street turns. Over the street and down its other side.", 418, 750, {{462, 95}, {520, 59}, {585, 0}, {640, -62}, {690, -97}}, 8);
    l.mouth();
    l.crossing("back-alleys", "The Back Alleys", "Cuts every corner. Look uphill where it crosses the street.", 1275, 1835, {{1330, -58}, {1390, -32}, {1480, -22}, {1520, 14}, {1570, 38}, {1650, 46}, {1690, 78}, {1740, 98}}, 5);
    l.mouth();
    // Both leave where the snow is wide and white, so the first of each has its sides painted.
    for (const Way& w : l.ways) if (!w.sign || w.half(w.x0) < 6) for (double side : {-1.0, 1.0}) l.paintAlong(w.x0 + 4, w.x0 + 52, [&](double x) { return w.line(x) + side * w.half(x); });
    l.tunnel(885, -8);
    l.bits.back().half = 2.8;
    // Metal, `y` from the middle of the street. A piece goes the way the street goes there, and `swings` bends it aside from that.
    enum Metal { Box, Rail };
    const auto metal = [&](Metal kind, double x, double y, double len, double wide, std::vector<double> swings, std::vector<double> heights, double gap = 0, double speed = 18) {
        l.bent(x, l.line(x + std::max(gap, 0.0)) + y, len, wide, kind == Rail ? wide : 0, swings, heights, gap, speed);
    };
    // Handrails, kerbs and ledges along the uphill side of the crossings, to be ridden onto from the snow.
    int nth = 0;
    for (double x : {468.0, 692.0, 1330.0, 1425.0, 1510.0, 1595.0, 1680.0, 2640.0, 2722.0}) {
        const double heads = (l.line(x + 2) - l.line(x - 2)) / 4, up = (heads < 0) != (x == 692) ? -1 : 1, y = up * 5.4 * std::sqrt(1 + heads * heads);
        switch (nth++ % 4) {
        case 0: metal(Box, x, y, 16, 2, {}, {0.03, 0.17, 0.17, 0.17}, -1); break;                    // a kerb
        case 1: metal(Rail, x, y, 16, 0.8, {}, {0.03, 0.3, 0.45, 0.3, 0.15}, -1); break;               // a handrail that goes up and over
        case 2: metal(Box, x, y, 16, 2, {}, {0.03, 0.18, 0.5, 0.5, 0.15}, -1); break;                      // a ledge, up and down again
        case 3: metal(Rail, x, y, 18, 0.8, {}, {0.03, 0.3, 0.3, 0.55, 0.55, 0.2}, -1); break;            // one with two kinks
        }
    }
    // The ironworks: four rows across the yard, three pieces in each, and nothing twice. The middle stays open, for whoever would rather not.
    metal(Box, 2972, -11, 28, 2.6, {0, -1.3, 0}, {0.75});                                    // a bow to the left
    metal(Box, 2972, -5, 16, 3, {}, {1.5, 1.1, 0.6, 0.15}, 3.5);                          // over a gap onto one that slopes down
    metal(Box, 2972, 6, 20, 2.2, {}, {0.3, 1.1, 1.4, 1.1, 0.3});                            // a rainbow
    metal(Rail, 3034, -9, 26, 0.7, {}, {1.2, 1.2, 0.5, 0.5, 0.2}, 2);                       // a handrail down two flights
    metal(Box, 3030, 4.6, 40, 2.4, {0, 1.1, -1.1, 0}, {0.75});                               // a snake
    metal(Rail, 3034, 11, 30, 0.8, {0, 1.0, 0}, {0.4});                                     // a bow of rail to the right
    metal(Box, 3102, -11, 24, 3.4, {}, {1.7, 1.5, 0.9, 0.15}, 5.5);                        // down the bank: a real jump with a landing of metal
    metal(Rail, 3106, -5, 28, 0.6, {}, {0.4, 0.8, 0.8, 0.3});                             // the long handrail
    metal(Box, 3102, 6.2, 26, 3.4, {0, 1.8}, {1.7, 1.5, 0.9, 0.15}, 5);                     // the same landing with a turn in it
    metal(Rail, 3180, -6, 40, 1.0, {0, -0.8, 0.8, 0}, {0.65});                               // a snake of rail
    metal(Box, 3182, 6, 22, 2.6, {}, {0.3, 0.3, 1.3, 1.3, 0.3});                            // up a step and down again
    metal(Box, 3180, 12.5, 34, 2.4, {0, 1.1, -1.1, 0}, {0.75, 1.1, 0.75});                    // a snake over a hump
    // And one more yard before the finish, where the last gap has let everybody go.
    metal(Box, 4236, -13, 30, 2.8, {0, 1.8, 0}, {0.75});
    metal(Rail, 4240, -5, 28, 0.6, {}, {1.0, 1.0, 0.4, 0.4, 0.15}, 2);
    metal(Box, 4240, 7, 18, 3.4, {}, {1.5, 1.2, 0.6, 0.15}, 4.5);
    metal(Box, 4310, -9, 44, 2.6, {0, -1.2, 1.2, 0}, {0.75});
    metal(Box, 4312, 5, 26, 2.4, {}, {0.3, 1.2, 1.6, 1.2, 0.3});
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
    for (double x : {1902.0, 2158.0, 2420.0, 3926.0}) l.sights.push_back({Sight::Signal, x, 0, heads(x)});
    for (auto [x, side] : {std::pair{58.0, 1}, {276.0, -1}, {1000.0, 1}, {3066.0, -1}, {4236.0, 1},
              // Blocks on both sides wherever the street goes straight, so that each stretch of the park reads as a street from its top.
              {120.0, -1}, {180.0, 1}, {226.0, -1}, {806.0, -1}, {850.0, 1}, {936.0, -1}, {1050.0, -1}, {1100.0, 1}, {1150.0, -1}, {2000.0, -1}, {2110.0, -1}, {2250.0, -1}, {2360.0, 1}, {2500.0, -1}, {2550.0, -1}, {2966.0, 1}, {3010.0, -1}, {3120.0, 1}, {3190.0, -1}, {3240.0, 1},
              {3580.0, -1}, {3610.0, 1}, {3680.0, 1}, {3740.0, -1}, {3790.0, 1}, {4080.0, -1}, {4160.0, 1}}) for (int k = 0; k < 3; ++k) kerb(Sight::House, x + 8 * k, side, 7.5);
    for (auto [x, side] : {std::pair{86.0, 1}, {93.0, 1}, {262.0, -1}, {348.0, 1}, {826.0, 1}, {990.0, 1}, {1176.0, -1}, {1876.0, -1}, {2302.0, -1}, {3056.0, -1}, {3222.0, 1}, {3690.0, -1}, {4228.0, 1}, {4330.0, -1}})
        kerb(Sight::Cab, x, side, 3.4, 0.12 * std::sin(x));
    // Two blocks to ride over. The street jogs aside there and comes back, and a kicker points straight on, at the roofs.
    l.roofs.push_back({967, 1039, -82, 5.3, 5.2, 24, 15, 4.5, 5});
    l.roofs.push_back({4119.3, 4184, 57, 5.1, 6.2, 0, 15, 3.8, 5, -1, 5.8});
    l.roofs.back().bridge = 21;
    l.roofs.push_back({4194, 4237.2, 57, 2.6, 3.4, 26, 0, 0, 12, -1, 5.8});
    BitMix small;
    small.beam = 0;  // the metal is for that
    l.breakUp(440, 740, 42, 5, small);
    l.breakUp(1260, 1800, 42, 14, small);
    l.breakUp(2630, 2910, 42, 13, small);
    l.breakUp(3320, 3480, 42, 8, small);
    l.strew(424, 750, 32, 6, {}, 3.2);
    l.strew(1250, 1815, 32, 6, {}, 3.2);
    l.strew(2620, 2930, 32, 6, {}, 3.2);
    l.strew(3300, 3500, 32, 6, {}, 3.2);
    for (size_t i = 1; i < l.ways.size(); ++i) l.strew(l.ways[i], 34, 5);  // not round the ravines, where the hill is steepest
    return l;
}

}  // namespace board::levels_
