// The campaign's third mission rides this one: a long tree run, one board wide, that lets go of its riders in a clearing with a
// cabin, and a shorter one from there down to where a groomed trail ends.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout lostLine() {
    Layout l;
    l.length = 1130;
    l.wild = {8, 0, 0, 17.3};
    l.side = 40;
    l.remote = true;
    l.pitch = {{0, 7}, {34, 6.8}, {60, 5.4}, {240, 5.4}, {330, 5.4}, {640, 5.4}, {676, 5.5}, {700, 3.5}, {725, 1.2}, {736, 0}, {758, 0}, {768, 4}, {786, 6.5}, {815, 5.4}, {1050, 5.4}, {1072, 7}, {1110, 6}, {1130, 4}};
    l.snow = surfaces::untouched;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}, {796, 0}, {806, 0.05}, {816, 0}};
    // It swings wide from one side of the wood to the other, and winds from tree to tree on the way.
    const Curve down = l.treeRun(Curve::through({{-20, 0}, {44, 0}, {190, 9}, {340, -8}, {480, 10}, {600, 2}, {720, 0}}), 44, 655, {{{60, 17}, {220, 15}, {430, 13.5}, {640, 13}}, {{60, 0.075}, {220, 0.095}, {430, 0.108}, {640, 0.112}}, 58, 2.3, 21}, l.pieces);
    const Curve out = l.treeRun(Curve::through({{700, 0}, {800, 0}, {920, -8}, {1050, 0}, {1130, 0}}), 806, 1052, {{{806, 15}, {1050, 14}}, {{806, 0.09}, {1050, 0.105}}, 62, 2.3, 34}, l.pieces);
    std::vector<Curve::Key> all;
    for (double x = -16; x <= 1190; x += 1) all.push_back({x, x < 740 ? down(x) : out(x)});
    l.line = Curve::through(all);
    l.carved = {{26, 0}, {42, 1}, {654, 1}, {670, 0}, {790, 0}, {806, 1}, {1050, 1}, {1064, 0}};
    l.half = {{0, 24}, {28, 20}, {46, 2.6}, {652, 2.6}, {674, 7}, {694, 19}, {768, 19}, {790, 7}, {804, 2.6}, {1052, 2.6}, {1068, 7}, {1086, 26}};
    l.woods = {{0, 0.5}, {34, 0.5}, {52, 0.85}, {1064, 0.85}, {1092, 0.4}, {1130, 0.2}};
    l.patches = {{-60, 14, -60, 60, surfaces::groomed}, {664, 800, -7, 7, mix(surfaces::groomed, surfaces::medium, 0.35), 1, 6}, {1064, 1300, -60, 60, surfaces::groomed}};
    l.cabin = {745, 11.5, 3.1416};
    l.sections = {{0, "Into the trees", "Find the packed track. It's one board wide."},
                  {220, "Deeper in", "Look two trees ahead, not at your board."},
                  {806, "Out the other side", "Same again. Let the banks turn you."}};
    return l;
}

}  // namespace board::levels_
