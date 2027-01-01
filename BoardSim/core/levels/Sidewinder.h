// The campaign's second mission rides this one: a long, easy run of ordinary width that is never straight. It starts out
// along two cliffs, coils from side to side through the middle, and opens at the bottom onto one steep, wide face, combed on
// the right and left as the storm made it on the left.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout sidewinder() {
    Layout l;
    l.length = 2860;
    l.wild = {14, 0.8, 0.7, 4.3, false, 0.45};
    l.islands = {{235, -1, 80, 15, 10}, {545, -1, 95, 17, 11}, {1195, 1, 70, 13, 10}};
    l.side = 62;
    l.pitch = {{0, 9}, {10, 12.5}, {40, 11}, {80, 8}, {180, 7.5}, {330, 7}, {470, 8}, {630, 7.5}, {760, 7}, {900, 8}, {1080, 7}, {1165, 11.82}, {1225, 11.82}, {1255, 8}, {1310, 6.5}, {1360, 5.5}, {1410, 7.5}, {1630, 8.5}, {1880, 8}, {2050, 7.5}, {2110, 6.6}, {2170, 6.6}, {2220, 9},
               {2275, 14}, {2640, 14.5}, {2740, 9.5}, {2860, 5}};
    // Long bends along the edges, then the sidewinder's quick ones, then nothing but the face.
    std::vector<Curve::Key> bends{{0, 0}, {60, -6}};
    int turn = 0;
    for (double x = 145; x < 1300; x += 88 + 8 * std::sin(turn * 1.7), ++turn) bends.push_back({x, (turn % 2 ? -1 : 1) * (13 + 3 * std::sin(turn * 2.3)) * (x < 260 ? 0.7 : 1)});
    bends.push_back({1350, 0});
    turn = 0;
    for (double x = 1420; x < 2050; x += 73, ++turn) bends.push_back({x, (turn % 2 ? -1 : 1) * 20.0});
    bends.insert(bends.end(), {{2122, -14}, {2182, 14}, {2240, -8}, {2292, 0}, {2860, 0}});
    l.line = bends;
    // Narrowest along the cliffs, so that the drop is right there.
    l.half = {{0, 13}, {70, 9}, {130, 6}, {1300, 6}, {1350, 7.5}, {1410, 7}, {2050, 7}, {2110, 8}, {2230, 8}, {2290, 29}, {2730, 29}, {2860, 17}};
    l.flat = {{0, 5}, {130, 4}, {1350, 4.5}, {1410, 2.5}, {2050, 2.5}, {2120, 5}, {2280, 19}, {2860, 10}};
    l.bankLeft = l.bankRight = {{0, 0.05}, {70, 0.04}, {1350, 0.04}, {1470, 0.42}, {2030, 0.42}, {2110, 0.1}, {2860, 0.08}};
    l.shoulder = 4;  // the coils' banks are walls with a flat top, so the woods beside them ride level
    // The land falls away on the right first and then on the left. Whoever goes over is put back on the run.
    l.brinks = {{120, 190, 430, 600, 1, 4.5, 40, 8, true}, {690, 760, 930, 1130, -1, 4.5, 40, 8, true}};
    l.woods = {{0, 0.3}, {110, 0.6}, {990, 0.65}, {1400, 0.8}, {2050, 0.85}, {2200, 0.8}, {2290, 0.5}, {2710, 0.4}, {2860, 0.2}};
    l.besides = 1;

    l.ways = {
        {"marmot", "Marmot Alley", "One board wide. Look two corners ahead.", 1362, 2125,
         {{1362, -6}, {1428, -41}, {1476, -46}, {1519, -42}, {1561, -46.5}, {1603, -42}, {1645, -46.5}, {1688, -42.5}, {1730, -46}, {1772, -42}, {1815, -46}, {1857, -42}, {1905, -45}, {1953, -42}, {2014, -34}, {2056, -14}, {2092, 8}, {2125, 9}}, 3.8, surfaces::groomed, true, 1996},
        {"attic", "The Attic", "Nobody's been in here. Sit back a little and float.", 1375, 2130,
         {{1375, 8}, {1446, 44}, {1500, 52}, {1562, 41}, {1628, 54}, {1694, 42}, {1762, 53}, {1830, 41}, {1896, 52}, {1960, 42}, {2020, 28}, {2070, 2}, {2110, -9}, {2130, -8}}, 8, mix(surfaces::medium, surfaces::deep, 0.1)},
        {"gate", "Wind Gate", "Over the roll and into the soft stuff.", 2100, 2290, {{2100, 8}, {2150, 34}, {2210, 38}, {2290, 24}}, 7, surfaces::medium, false, 0, false},
    };

    // Low rollers where the coils let go, to pump over.
    l.rollers = {{2116, 3, 22, 0.35}};
    // The face: the storm's snow on the left, with what lies under it showing.
    l.patches = {{2278, 2755, -62, -4, mix(surfaces::medium, surfaces::deep, 0.1), 1, 5},
                 // Nobody has combed the top of it yet, so everybody comes through some.
                 {2284, 2372, -62, 62, mix(surfaces::medium, surfaces::deep, 0.1), 1, 6}};
    for (auto [px, py, wide, high] : {std::array{2315.0, -16.0, 9.0, 1.1}, {2332, -31, 8, 1.3}, {2358, -12, 7, 0.9}, {2378, -26, 10, 1.6}, {2403, -38, 8, 1.2}, {2420, -15, 8, 1.2}, {2445, -29, 9, 1.4}, {2472, -11, 7, 0.8},
                                      {2490, -36, 10, 1.6}, {2514, -21, 9, 1.3}, {2540, -9, 6, 0.8}, {2556, -32, 9, 1.4}, {2586, -17, 9, 1.2}, {2614, -37, 9, 1.3}, {2632, -24, 8, 1.0}, {2664, -13, 8, 0.9}})
        l.mounds.push_back({px, 0.77 * py, 1.5 * wide, wide, high});
    // Whalebacks: the wind has built long backs of snow on it, and never one below another. Over the top or round one side, and then the next one is there.
    for (auto [px, py] : {std::pair{2330.0, 9.0}, {2372, 19}, {2376, 1}, {2418, 23}, {2424, 2}, {2482, 17}, {2492, -4}, {2545, 14}, {2566, 25}, {2570, 3}, {2640, 4}, {2660, 25}, {2684, 13}, {2686, -12}}) l.mounds.push_back({px, py, 24, 9, 2.2});
    l.flowJump(2396, -18.5, 7, {9, 2.0, 1.5, 0.55, 2}, false);
    l.flowJump(2528, -26, 7, {9, 1.8, 1.5, 0.55, 2}, false);
    l.flowJump(2606, -10, 6, {9, 1.8, 1.5, 0.55, 2}, false);
    for (auto [tx, ty] : {std::pair{2340.0, -22.0}, {2346, -24.5}, {2367, -36}, {2413, -30}, {2456, -20}, {2460, -22}, {2482, -28}, {2505, -13}, {2523, -28}, {2549, -23}, {2573, -26}, {2600, -29}, {2625, -9}, {2650, -33}}) l.tree(tx, 0.77 * ty);
    l.rockBed(2466, 2469, -13, -10);
    l.rockBed(2560, 2563, -15.5, -11.5);
    // And on the combed side three kickers in a row, each a little bigger, beside the open middle of it.
    l.flowJump(2446, 13, 6, {9, 1.1, 2, 0.5, 2});
    l.flowJump(2520, 5, 6, {9, 1.25, 2, 0.5, 2});
    l.flowJump(2610, 16, 7, {10, 1.6, 3, 0.5, 2});
    // Where the two halves meet.
    l.paintAlong(2295, 2736, [](double) { return -2.5; });

    l.sections = {{0, "The top", "Easy turns. Stay off the edge."},
                  {150, "The ledges", "Look at the snow, not at the drop."},
                  {845, "The second cliff", "Along the edge with the group, or straight on through the woods."},
                  {1340, "The junction", "Trees left, pow right, or stay in the coils."},
                  {1410, "The sidewinder", "Quick turns. Let each bank send you to the next one."},
                  {2100, "The rollers", "Loosen up. The face is next."},
                  {2270, "The face", "Deep up top, then groomed on the right."},
                  {2740, "Runout", "Let it run."}};
    // Out over the drop, on both sides of the hill in turn.
    l.sights = {{Sight::Glider, 335, 60, 0.7, 1, 52}, {Sight::Glider, 425, 48, -0.5, 1.5, 51}, {Sight::Glider, 890, -72, -0.4, 1.3, 56}};
    l.wander({{0, 0}, {60, 0}, {210, 45}, {380, -25}, {560, 45}, {740, -30}, {900, 35}, {1060, -45}, {1210, 40}, {1350, 0}, {2680, 0}, {2860, 55}});
    // The first choice of ways: out along the second cliff with the run, or straight on through the woods over a few rolls, and out ahead of it.
    l.crossing("deer-cut", "Deer Cut", "Straight through the woods while the run goes out to the cliff. Three rolls to pump or hop.", 896, 1172, {{935, 38}, {980, 35}, {1025, 23}, {1078, 32}, {1125, 25}, {1142, 28}}, 5).snow = mix(surfaces::groomed, surfaces::medium, 0.4);
    l.mouth();
    for (auto [ex, out] : {std::pair{948.0, 13.0}, {957, 16}, {1128, -12}}) l.sights.push_back({Sight::Elk, ex, l.ways.back().line(ex) + out - l.line(ex), 0.4 * out, 1});  // whose cut it is
    for (double at : {1012.0, 1050.0, 1088.0}) l.mounds.push_back({at, l.ways.back().line(at), 13, 9, 0.7});
    l.tunnel(1215, 9);
    l.arch(Sight::Bent, 560, 0, 1.1);
    l.arch(Sight::Arch, 1645, 0, 1.1);
    for (double at : {420.0, 1080.0, 1880.0, 2480.0}) l.pitchOver(at);
    for (auto [from, to] : {std::pair{510.0, 655.0}, {950, 1085}, {1125, 1330}}) l.drifts(from, to, 30, 5, 0.7);
    l.insides(60, 2060, 0);
    l.breakUp(50, 2262, 66, 7, {});  // none in the deep snow at the top of the face: leaning back is taught there
    // In the coils a bump up against a bank, or a kicker with a hollow before it, makes a pocket that slow riders stop in and can't get out of. So
    // everything there comes in to the middle, and the kickers there are rolls, and there are no rocks or logs to ride along. Pillows are too much for the narrow way along a cliff.
    for (Bit& b : l.bits) if (const double out = b.y - l.line(b.x); b.x > 1410 && b.x < 2060 && std::fabs(out) > 3) b.y = l.line(b.x) + (out > 0 ? 2.2 : -2.2);
    for (Bit& b : l.bits) if (b.kind == Bit::Lip && b.x > 1410 && b.x < 2060) { b.kind = Bit::Rolls; b.high = 0.3; b.half = 1.8; b.form = 0; }
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return ((b.kind == Bit::Rock || b.kind == Bit::Beam) && b.x > 1410 && b.x < 2060) || (b.kind == Bit::Pillows && b.x < 1410); }), l.bits.end());
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return b.x > 455 && b.x < 505; }), l.bits.end());  // somebody is learning to crouch there
    for (Bit& b : l.bits) if (b.kind == Bit::Log && std::fabs(b.x - 1437) < 3) b.y = l.line(b.x) - 2.2;  // on the other side it closed off the foot of the first bank, and whoever stopped there stayed
    l.mounds.push_back({1994, l.line(1994), 11, 6, 0.35});  // low enough that nobody stops at it
    l.breakUp(2460, l.length - 45, 66, 7, {});
    return l;
}

}  // namespace board::levels_
