// The long cruise: a wide, mellow run that swings from one side of a broad valley to the other, for as long as it takes
// to find a rhythm. Nothing on it has to be hit or jumped. What is harder lies beside it and always comes back: carved
// tree runs, deep snow, a small park, a road to jump, a creek bed, old trees with no track through them. Two of the
// ways have no sign. The elk spend the winter in this valley: one looks up near the top, then more, and at the bottom the run goes through
// the middle of the herd. Where they cross every day they have trodden dips into it.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout longWay() {
    Layout l;
    l.length = 3400;
    l.wild = {14, 0.8, 0.7, 15.8, true, 0.9};
    l.side = 65;
    // Never one slope for long: it leans in, lets go, and leans in again. It is steep above each place where a way parts and not at it, so that a rider looks down on both. The steepest parts are where jumps land.
    l.pitch = {{0, 24}, {26, 24}, {66, 11}, {95, 8.5}, {170, 6.5}, {290, 7.5}, {380, 7.5}, {460, 10}, {545, 13}, {590, 13}, {690, 11}, {790, 14}, {900, 9}, {950, 12}, {978, 12}, {1005, 7}, {1110, 8.5}, {1160, 10.5}, {1176, 10.5}, {1183, 17}, {1190, 17}, {1210, 7},
               {1268, 7}, {1278, 10.5}, {1291, 10.5}, {1298, 17}, {1305, 17}, {1324, 7}, {1370, 8}, {1392, 14}, {1420, 14}, {1448, 7}, {1540, 7.5}, {1602, 12.9}, {1626.8, 12.9}, {1627.6, 4.5}, {1630.2, 4.5}, {1633, 25}, {1645, 25}, {1690, 8}, {1702, 11}, {1722, 11}, {1748, 6}, {1800, 6.5}, {1900, 7.5}, {2000, 6.5}, {2110, 7.5},
               {2220, 6.5}, {2295, 7}, {2325, 15}, {2352, 15}, {2382, 7.5}, {2440, 11}, {2540, 11.5}, {2650, 9.5}, {2760, 9}, {2790, 15}, {2820, 15}, {2850, 7.5}, {2870, 7.5}, {2985, 10.5}, {3001, 10.5}, {3008, 20}, {3030, 20}, {3054, 7}, {3180, 9.5}, {3290, 8}, {3400, 5}};
    // Where the run lies in the valley, and the turns on top of that. Each is a little longer or shorter than the last.
    const Curve valley{{0, 0}, {200, 2}, {430, 32}, {900, 32}, {1060, -26}, {1430, -26}, {1580, 12}, {1700, 12}, {1830, -4}, {2280, -4}, {2440, 26}, {2820, 26}, {2960, 16}, {3090, 14}, {3230, 0}, {3400, 0}};
    std::vector<Curve::Key> turns{{0, 0}};
    double x = 45;
    for (int i = 0; x < l.length - 60; ++i) {
        const double swing = 7.5 + 1.5 * std::sin(i * 1.3);
        turns.push_back({x, valley(x) + (i % 2 ? swing : -swing)});
        x += 66 + 9 * std::sin(i * 0.9);
    }
    turns.push_back({l.length, 0});
    l.line = turns;
    l.half = {{0, 18}, {80, 15}, {460, 13}, {900, 13}, {1000, 16}, {1100, 13}, {1450, 13}, {1560, 16}, {1720, 16}, {1820, 13}, {2280, 13}, {2380, 15}, {2480, 12}, {2820, 12}, {2920, 15}, {3080, 15}, {3180, 24}, {3340, 24}, {3400, 14}};
    l.flat = 4;
    // No bank on the side where a way with jumps runs, or they would lean, nor where one has to be climbed to leave.
    l.bankLeft = {{0, 0.05}, {60, 0.14}, {290, 0.14}, {350, 0}, {530, 0}, {600, 0.14}, {1450, 0.14}, {1530, 0}, {1720, 0}, {1780, 0.14}, {2100, 0.14}, {2170, 0}, {2280, 0}, {2350, 0.14}, {2840, 0.14}, {2920, 0}, {3110, 0}, {3200, 0.08}, {3400, 0.08}};
    l.bankRight = {{0, 0.05}, {60, 0.14}, {980, 0.14}, {1060, 0}, {1430, 0}, {1500, 0.14}, {3100, 0.14}, {3200, 0.08}, {3400, 0.08}};
    l.woods = {{0, 0.35}, {110, 0.82}, {3100, 0.82}, {3250, 0.4}, {3400, 0.25}};
    l.besides = 1;
    l.beside = surfaces::untouched;

    // ---------- the ways beside it ----------
    l.ways = {
        {"glass", "Black Glass", "Ice. Flat base, stay loose, let it run.", 195, 415,
         {{195, 8}, {262, 37}, {335, 40}, {380, 35}, {415, 28}}, 6, surfaces::groomed, false, 0, false},
        {"smoke", "Cold Smoke", "Deep snow. Sit back a little and float.", 300, 990,
         {{300, 8}, {390, 1}, {535, -28}, {640, -31}, {720, -27}, {820, -31}, {910, -28}, {990, -14}}, 15, mix(surfaces::medium, surfaces::deep, 0.15)},
        {"yard", "The Side Yard", "Box or rail, then two jumps. Line it up early.", 1000, 1480,
         {{1000, 0}, {1070, 24}, {1190, 24}, {1262, 36}, {1312, 36}, {1370, 20}, {1412, 20}, {1480, -4}}, 12},
        {"gap", "Road Gap", "Carry speed and clear the road. Slow? Roll over it.", 1440, 1760,
         {{1440, -26}, {1550, -21}, {1690, -21}, {1760, 2}}, {{1690, 7}, {1735, 12}}},
        {"creek", "The Creek Bed", "Up one side, turn, up the other.", 1810, 2330,
         {{1810, 10}, {1880, 38}, {1960, 40}, {2250, 40}, {2330, 18}}, 9},
        {"old", "The Old Growth", "No track in here. Pick your own gaps.", 2380, 2880,
         {{2380, 12}, {2460, -20}, {2560, -26}, {2700, -26}, {2800, -20}, {2880, 6}}, 21, surfaces::powder},
        {"rail", "The Lost Handrail", "Flat base, dead straight.", 2550, 2690, {{2550, -28}, {2602, -38}, {2645, -38}, {2690, -30}}, 3, surfaces::powder, false, 0, false},
        {"step", "The Step Off", "Big air. Clear the second line, land on the slope.", 2845, 3130,
         {{2845, 16}, {2895, -14}, {2942, -37}, {2985, -30}, {3025, -30}, {3075, -39}, {3130, -14}}, 9},
    };

    l.tread = 1.0;  // both tree runs have big turns with high banks, like Tree Run
    l.treeWay("rabbit", "Rabbit Run", "One board wide. Look two corners ahead.", 120, 442, {{120, -5}, {190, -26}, {390, -26}, {442, -22}}, 190, 404, 433,
              {{40, 26}, {-44, 32}, {-44, 3}, {42, 36}, {-40, 34}, {0, 14}, {0, 36, {Piece::Kick, 10, 0.7}}, {44, 30}, {-42, 32}, {0, 18}}, 2.2, 11);
    l.cutBack(l.ways.back().line, l.line, l.half, 250);
    l.cutBack(l.ways.back().line, l.line, l.half, 330);
    l.treeWay("zipper", "The Zipper", "Tight and quick. Let the banks turn you.", 1750, 2290, {{1750, -4}, {1830, -38}, {2070, -38}, {2160, -31}, {2205, -30}, {2290, -8}}, 1832, 2166, 2190,
              {{32,26},{-36,34},{-36,3},{36,38},{-32,36},{0,20},{0,40,{Piece::Kick,14,0.7}},{-34,30},{34,34},{34,3},{-34,34},{32,32},{0,18}}, 2.2, 8);
    for (double at : {1890.0, 1985.0, 2080.0}) l.cutBack(l.ways.back().line, l.line, l.half, at);

    // Wooded ridges keep the ways out of each other's sight.
    l.mounds = {{280, -13, 90, 8, 2.5}, {620, -4, 100, 9, 3}, {840, 1, 90, 13, 4.5}, {1190, 1, 110, 9, 3}, {1350, 1, 90, 9, 3}, {1980, -23, 130, 9, 3}, {2060, 17, 160, 10, 3.5}, {2610, 5, 150, 11, 3.5}};
    // Cold Smoke: drops into the deep snow, with a way past each, and pillows below them.
    l.flowJump(560, -30, 8, {7, 1.5, 1.5, 0.34, 5}, false);
    l.flowJump(652, -36, 8, {7, 1.8, 1.1, 0.28, 3}, false);
    l.flowJump(782, -26, 9, {7, 1.8, 1.1, 0.28, 3});
    for (auto [px, py] : {std::pair{602.0, -24.0}, {622, -36}, {700, -22}, {716, -35}, {742, -28}, {838, -38}, {852, -24}, {880, -33}}) l.mounds.push_back({px, py, 13, 8, 0.8});
    for (auto [px, py] : {std::pair{568.0, -30.0}, {660, -36}, {791, -26}}) l.mounds.push_back({px, py, 20, 12, -1.4});  // scooped out below each, for a longer drop
    // The side yard.
    l.box(1096, 19, 9, 3, 0.2);
    l.rail(1096, 28, 10, 0.35, 0.6);
    l.flowJump(1175, 24, 9, {10.5, 1.35, 1.5, 0.25, 2});
    l.flowJump(1290, 36, 10, {10.5, 1.4, 1.5, 0.3, 2});
    l.rail(1384, 15.5, 12, 0.4, 0.6);
    l.box(1384, 24.5, 12, 2.4, 0.3);
    // The road crosses the whole hill. A long rise ends at its near edge, and what falls away on its far side is the landing.
    l.flowJump(1627, -21, 7, {22, 0.95, 2.5, 0.8, 0.8});
    l.pipes.push_back({1870, 2275, 40, 3, 4.5, 84 / 57.29577951308232, 40, 45, 3});
    // Old trees with room between them, and what is left of a stair.
    for (int i = 0; i < 72; ++i) {
        const double tx = 2466 + 4.9 * i, ty = -25 + 17 * std::sin(i * 2.4) + 2 * std::sin(i * 5.1);
        if (!(tx > 2585 && tx < 2672 && ty < -33) && !(tx > 2688 && tx < 2702 && std::fabs(ty + 29) < 6)) l.tree(tx, ty);  // and none in the way out of the narrow one
    }
    l.rail(2618, -38, 14, 0.4, 0.6);
    l.flowJump(3000, -30, 11, {10.5, 1.4, 1.5, 0.25, 2});
    l.patches = {{282, 352, 26, 50, surfaces::ice(), 0.8, 5}, {3340, 3520, -70, 70, surfaces::groomed}};  // combed at the end, where riders turn off to the lift
    // Rollers on the run itself, to pump over.
    l.rollers = {{2480, 5, 24, 0.2}, {1030, 2, 14, 0.22}, {1836, 3, 13, 0.24}, {3166, 3, 15, 0.26}};  // the first between the big trees, the others where the elk cross

    l.sections = {{0, "First turns", "Long run, no rush. Find a rhythm and stay in it."},
                  {460, "The bench", "Let each turn finish before you start the next."},
                  {1000, "Across the valley", "Elk have crossed here. Soak up the dips. Park's on your right."},
                  {1540, "The old road", "Road ahead. Stay low and soak it up."},
                  {1760, "Three ways down", "Trees left, creek right, or keep cruising."},
                  {2380, "Big trees", "Stay loose over the rollers. The woods on the left are open."},
                  {2890, "The step", "It drops off here. Set an edge and ride it out.", "It drops off here. Turn across it to keep your speed down."},
                  {3130, "Through the herd", "They're standing on the run. Go around or between them, big easy turns."}};
    // The land falls away to the left between the side trails, and further down a railway crosses overhead.
    l.brinks = {{1000, 1050, 1320, 1425, -1, 5, 40, 8, true}};
    l.sights = {{Sight::Glider, 1200, -66, -0.5, 1.3, 58}, {Sight::Trestle, 2358, 0, 0}};
    // The herd: alone, by threes, and then all of them, on both sides of the run. Most graze across the hill, and one in four looks up.
    const auto herd = [&](double x0, double x1, int many, int sides, double deep) {
        for (int i = 0; i < many; ++i) {
            const double at = x0 + (x1 - x0) * (i + 0.5 * std::sin(i * 5.3)) / std::max(1, many - 1);
            const int side = sides ? sides : i % 2 ? 1 : -1;
            const double back = side > 0 && at > 3165 && at < 3210 ? 14 : 0;  // the run comes straight at these before it bends away
            l.sights.push_back({Sight::Elk, at, side * (l.half(at) + 6 + back + deep * (0.5 + 0.5 * std::sin(i * 2.4 + 1))), i % 4 ? 1.57 * side + 1.1 * std::sin(i * 3.1) : 3.14, 0.82 + 0.18 * std::fabs(std::sin(i * 1.7))});
        }
    };
    // Cars on the old road, where it goes on past the run, and something at the mouth of the ways that would not be noticed.
    for (auto [y, turn] : {std::pair{36.0, 1.5}, {47, 1.62}, {-44, -1.55}}) l.sights.push_back({Sight::Cab, 1629.5, y - l.line(1629.5), turn});
    l.sights.push_back({Sight::Bent, 1872, l.ways[4].line(1872) - l.line(1872), 0.3, 1.9});
    for (double s : {-1.0, 1.0}) l.sights.push_back({Sight::Lamp, 1058, l.ways[2].line(1058) + s * 10 - l.line(1058), s > 0 ? 0 : 3.14});
    herd(236, 236, 1, -1, 0);
    herd(1022, 1052, 3, -1, 5);
    herd(1822, 1880, 5, -1, 7);
    herd(600, 660, 4, 1, 2);
    herd(2690, 2770, 6, 1, 3);
    herd(3150, 3270, 22, 0, 5);
    // The rest of them stand on the run itself, in three bunches, now on one side and now on the other. Go between them, or around.
    for (auto [at, off] : {std::pair{3178.0, -10.0}, {3226.0, 11.0}, {3274.0, -10.0}}) for (int i = 0; i < 4; ++i)
        l.sights.push_back({Sight::Elk, at + 5.5 * std::sin(2.2 * i + at), off + 3.4 * std::cos(2.2 * i + at), 1.57 * (i % 2 ? 1 : -1) + 0.6 * std::sin(i + at), 0.9 + 0.1 * std::sin(i * 1.7)});
    l.sights.push_back({Sight::OldTree, 2800, l.half(2800) + 7, 0.6, 1.3});
    // One more goes round and over the run on the bench, the way the elk do.
    const auto elk = Layout::strand(478, 152, {26, -25});
    l.wander(Layout::parted({{0, 0}, {60, 0}, {190, 30}, {400, 30}, {470, -5}, {545, 40}, {800, 40}, {940, 0}, {1080, 50}, {1405, 50}, {1570, -30}, {1715, -30}, {1865, 30}, {2285, 30}, {2410, -35}, {2545, 20}, {2695, 20}, {2830, -40}, {2975, 10}, {3075, 10}, {3230, -40}, {3400, 42}}, {elk}, 0.3));
    l.weave("elk-path", "Elk Path", "Where the elk go. Out to the right, over the run, and around the other side.", elk, 8);
    for (const Way& w : std::vector<Way>(l.ways)) if (w.sign && !w.carved && w.x0 != 300) l.mouth(w);  // big firs where each one parts. The deep snow leaves too slowly for that
    l.tunnel(2722, 8);
    l.tunnel(3222, -8);
    l.arch(Sight::Bent, 900, 0, 2.2);
    l.arch(Sight::Arch, 1960, 0, 1.15);
    l.arch(Sight::Bent, 2105, 0, 2.1);
    for (double at : {480.0, 1240.0, 2300.0, 2980.0}) l.pitchOver(at);
    l.breakUp(92, l.length - 75, 66, 21, {});
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return std::fabs(b.x - 1900) < 2 || std::fabs(b.x - 928) < 2; }), l.bits.end());  // one held whoever had nearly stopped, the other lay just where the run bends
    l.strew(100, 3095, 40, 1, {0.3, 0.4, 1.2, 0, 1, 1.5, 1.3, 0.5, 1, 0.5, 0.9, 0.7, 0.4, 0.2});
    for (Bit& b : l.bits) if (b.kind == Bit::Beam && std::fabs(b.x - 1882) < 1) b.y -= 1.5;  // whoever stopped just above it slid straight into its end
    l.strew(l.ways.back(), 34, 8);
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return b.kind == Bit::Beam && (std::fabs(b.x - 824) < 2 || std::fabs(b.x - 1328) < 2 || std::fabs(b.x - 1907) < 2); }), l.bits.end());  // they lay where the hill leans
    l.features.erase(std::remove_if(l.features.begin(), l.features.end(), [](const Feature& f) { return f.kind == Feature::Trunk && f.x0 > 535 && f.x1 < 553 && f.y0 > 68 && f.y1 < 84; }), l.features.end());  // riders on Elk Path were thrown into these three
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return std::fabs(b.x - 828) < 1.5; }), l.bits.end());  // the next one is the same
    return l;
}

}  // namespace board::levels_
