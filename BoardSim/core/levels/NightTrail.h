// The campaign's last hard run, at night. One track glows in the snow and leads down through the trees. On the way the land comes apart into
// pieces that drift down into place one after another, folds, and rolls right over, and then all of that at once, down to a steep chute whose
// sides are closing. It lets go of its riders in the clearing with the cabin. Only ridden in the campaign.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout nightTrail() {
    Layout l;
    l.length = 2420;
    l.side = 46;
    l.remote = true;
    l.wild = {6, 0.2, 0, 11.4, false};
    l.pitch = {{0, 7}, {40, 10}, {90, 11.5}, {250, 11.5}, {275, 20}, {305, 20}, {335, 12}, {425, 13}, {470, 17}, {765, 17}, {800, 12}, {842, 11}, {866, 14}, {892, 27}, {950, 28}, {992, 13}, {1035, 12}, {1350, 13}, {1400, 18}, {1692, 18}, {1725, 12}, {1772, 10}, {1805, 13},
               {1835, 30}, {1870, 36}, {2100, 36}, {2150, 20}, {2200, 9}, {2240, 3}, {2262, 0}, {2290, 0}, {2320, 4}, {2420, 6}};
    l.half = {{0, 16}, {40, 10}, {80, 5}, {225, 5}, {235, 6}, {262, 12}, {318, 12}, {350, 7}, {385, 6}, {420, 6}, {460, 8}, {780, 8}, {840, 9}, {870, 8}, {960, 7.5}, {995, 9}, {1035, 8}, {1090, 6.5}, {1340, 6.5}, {1410, 7.5}, {1700, 7.5}, {1735, 9}, {1775, 8}, {1830, 5.5}, {2110, 5}, {2160, 8}, {2215, 19}, {2310, 19}, {2420, 16}};
    l.flat = {{0, 9}, {60, 3}, {420, 3}, {470, 6}, {780, 6}, {830, 3}, {1380, 3}, {1420, 6}, {1690, 6}, {1760, 3}, {1840, 2}, {2110, 2}, {2210, 12}, {2420, 12}};
    l.bankLeft = l.bankRight = {{0, 0}, {80, 0.14}, {420, 0.14}, {470, 0.03}, {780, 0.03}, {840, 0.14}, {1000, 0.14}, {1040, 0.14}, {1360, 0.14}, {1410, 0.03}, {1700, 0.03}, {1780, 0.3}, {1840, 0.75}, {2100, 0.75}, {2160, 0.15}, {2210, 0}};
    l.shoulder = 5;
    l.woods = {{0, 0.5}, {50, 0.95}, {430, 0.95}, {480, 0.5}, {770, 0.5}, {815, 0.5}, {865, 0.95}, {1380, 0.95}, {1420, 0.5}, {1690, 0.5}, {1750, 0.95}, {1830, 0.55}, {2110, 0.55}, {2160, 0.95}, {2420, 0.8}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.35);
    l.besides = 1;
    l.beside = surfaces::deep;
    l.heaveHalf = 12;

    // Bends between the trees, and straight on wherever the land is in pieces, on end or closing.
    std::vector<Curve::Key> way{{0, 0}, {50, 0}};
    int turn = 0;
    for (double x : {98.0, 150.0, 204.0, 262.0, 322.0, 380.0}) way.push_back({x, (turn++ % 2 ? -1 : 1) * (x < 220 ? 3.6 : 2.4)});
    way.insert(way.end(), {{440, 0}, {800, 0}, {860, 0.6}, {915, -0.4}, {970, 0}, {1050, 0}, {1400, 0}, {1720, 0}, {1762, 1}, {1800, 0}, {2160, 0}, {2420, 0}});
    l.line = way;

    // The pieces: what lies between two gaps hangs in the air, high up and tilted, until the rider comes, and then drifts down into its place. Once all of
    // them are down it is the plain hill again, so each move has another, long done, that takes it back out of what is ridden.
    const auto apart = [&](const std::vector<double>& lips, const std::vector<double>& gaps, const std::vector<double>& less, double from, double to, double high, double tilt) {
        for (int side : {-1, 1}) l.brinks.push_back({from, from + 26, to - 26, to + 8, side, 1.5, 100, 5, true});
        for (size_t i = 0; i < lips.size(); ++i) {
            const double lip = lips[i], gap = gaps[i], side = i % 2 ? -1 : 1;
            l.flowJump(lip, 0, 18, {10.5, 1.3 + 0.08 * gap, 0.5, 0.5, 3}, false);
            l.notches.push_back({lip, gap, 14, 14, std::fabs(less[i]), less[i] < 0 ? -1 : 1});
            l.notches.back().mid = l.line(lip);
            const double a = lip + 0.35, b = a + gap, c = i + 1 < lips.size() ? lips[i + 1] + 0.35 : to + 30, d = i + 1 < lips.size() ? c + gaps[i + 1] : to + 90;
            const double up = high * (1 + 0.35 * std::sin(2.1 * double(i) + 0.6));
            // The one that moves is the other upside down, key by key, so that the two leave nothing behind.
            const auto lifts = [&](double by) { return Curve({{a, 0}, {b, by * up}, {c, by * up}, {d, 0}}); };
            const auto leans = [&](double by) { return Curve({{a, 0}, {b, by * side * tilt}, {c, by * side * tilt}, {d, 0}}); };
            l.heaves.push_back({lip - 130, lip - 34, lifts(-1), leans(-1)});
            l.heaves.push_back({-2000, -1999, lifts(1), leans(1)});
        }
    };
    // Alone at first: the first gap is small and in plain view. From then on each is shorter at one side, right beside the open edge.
    apart({548, 636, 716}, {2.6, 4.8, 5.8}, {0, -3.4, 4.0}, 486, 772, 56, 16);

    // The land folds: a wall comes up beside the bends, and trees lean across them.
    l.walls(868, 945, 1, 60, 24);
    const auto tree = [&](double x, int from, double shake, double folds) { l.snaps.push_back({x, l.line(x) + from * (l.half(x) + 5.5), double(-from), shake, folds}); };
    tree(350, 1, 0.8, 0.28);
    tree(914, -1, 0.7, 0.24);   // over the low way, so that the wall is the other one
    l.corkscrew(1056, 1346);

    // The same three once more, closer together and on pieces that tilt.
    apart({1452, 1522, 1592, 1656}, {5.2, 7.0, 8.0, 8.4}, {3.4, -5.0, 5.8, -6.2}, 1396, 1702, 70, 26);
    tree(1770, 1, 0.7, 0.25);

    // And then the sides close (Fold::zips).
    Fold chute{1640, 1800};
    chute.curl = Curve::through({{1826, 0}, {1880, 330}, {2096, 330}, {2140, 0}});
    chute.zips = true;
    l.folds.push_back(chute);

    l.hem(56, 440); l.hem(860, 1392); l.hem(1770, 1822);

    // What there is to follow. It takes the inside of the bends and the open side of every tree that folds.
    const double end = 2272;
    l.traces = {{Curve::through({{0, 0}, {226, 0}, {245, -3}, {270, -6.8}, {305, -6.8}, {350, -3.4}, {400, 0}, {440, 0}, {520, 0}, {800, 0}, {885, 0}, {915, 1.6}, {955, 0}, {1050, 0}, {1340, 0}, {1420, 0}, {1700, 0},
                                 {1725, 0}, {1770, -2.6}, {1810, 0}, {1930, 0.8}, {2030, -0.8}, {2110, 0}, {2200, 0}, {end, 6}}), 4, end}};
    // Four times it splits, and both ways are right ones.
    const auto other = [&](double x0, double x1, const Curve& off) { l.traces.push_back({off, x0, x1}); };
    for (const auto& [x, y] : std::initializer_list<std::pair<double, double>>{{266, 0.2}, {271, -1.3}, {277, 1.2}, {284, -0.6}, {291, 1.0}, {299, -1.0}, {307, 0.3}}) l.snaps.push_back({x, l.line(x) + y, 1, 0, 0});
    other(226, 372, Curve::through({{226, 0}, {245, 3}, {270, 6.8}, {305, 6.8}, {330, 3}, {372, -2.2}}));                // right of the trees and straight at the one that folds, or round them on the left
    other(566, 762, Curve::through({{566, 0}, {604, -3}, {622, -3.3}, {644, -3.3}, {696, 3}, {710, 3.3}, {726, 3.3}, {762, 0}}));   // over the short side of each gap, beside the drop, or straight on over the long part
    other(858, 966, Curve::through({{858, 0}, {880, 7.5}, {898, 10}, {918, 10}, {938, 7}, {966, 0}}));               // up on the wall, or low under the tree
    other(1400, 1704, Curve::through({{1400, 0}, {1440, 2}, {1460, 2.1}, {1512, -2}, {1530, -2.1}, {1582, 2}, {1600, 2.1}, {1646, -2}, {1664, -2.1}, {1704, 0}}));  // the same as before, with less room to cross
    for (Trace& t : l.traces) t.glows = true;

    l.patches = {{2205, 2420, -9, 9, mix(surfaces::groomed, surfaces::medium, 0.35), 1, 6}};
    l.cabin = {2276, 11.5, 3.14159265358979};
    l.sections = {{0, "The track", "Stay in it."},
                  {470, "In pieces", "Straight off each edge. The next piece will be there."},
                  {840, "Folding", "Ride up the wall, then look for the open side of the tree."},
                  {1040, "Over", "It rolls. The track goes with it."},
                  {1400, "In pieces again", "Land flat, look up, and go again."},
                  {1800, "The chute", "Straight down."}};
    l.wander({{0, 0}, {60, 0}, {165, 16}, {240, 16}, {335, 16}, {440, 2}, {800, 2}, {870, -5}, {960, -5}, {1040, -14}, {1400, -14}, {1700, -14}, {1800, -20}, {2420, -20}}, 1, 0);
    return l;
}

}  // namespace board::levels_
