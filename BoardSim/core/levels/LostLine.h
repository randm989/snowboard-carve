// The campaign's third mission rides this one: a long, narrow tree run that lets go of its riders in a clearing with a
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
    l.pitch = {{0, 7}, {34, 6.8}, {60, 5.7}, {640, 5.7}, {676, 5.7}, {700, 3.5}, {725, 1.2}, {736, 0}, {758, 0}, {768, 4}, {786, 6.5}, {815, 5.7}, {1050, 5.7}, {1072, 7}, {1110, 6}, {1130, 4}};
    l.snow = surfaces::untouched;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}, {796, 0}, {806, 0.05}, {816, 0}};
    // It swings wide from one side of the wood to the other, and winds from tree to tree on the way.
    const Curve down = l.treeRun(Curve::through({{-20, 0}, {44, 0}, {190, 9}, {340, -8}, {480, 10}, {600, 2}, {720, 0}}), 44, 655, {{{60, 20.4}, {220, 18}, {430, 16.2}, {640, 15.6}}, {{60, 0.06}, {220, 0.076}, {430, 0.086}, {640, 0.09}}, 58, 2.5, 21}, l.pieces);
    const Curve out = l.treeRun(Curve::through({{700, 0}, {800, 0}, {920, -8}, {1050, 0}, {1130, 0}}), 806, 1052, {{{806, 18}, {1050, 16.8}}, {{806, 0.072}, {1050, 0.084}}, 62, 2.5, 34}, l.pieces);
    std::vector<Curve::Key> all;
    for (double x = -16; x <= 1190; x += 1) all.push_back({x, x < 740 ? down(x) : out(x)});
    l.line = Curve::through(all);
    l.carved = {{26, 0}, {42, 1}, {654, 1}, {670, 0}, {790, 0}, {806, 1}, {1050, 1}, {1064, 0}};
    l.half = {{0, 24}, {28, 20}, {46, 3.4}, {652, 3.4}, {674, 7}, {694, 19}, {768, 19}, {790, 7}, {804, 3.4}, {1052, 3.4}, {1068, 7}, {1086, 26}};
    l.woods = {{0, 0.5}, {34, 0.5}, {52, 0.85}, {1064, 0.85}, {1092, 0.4}, {1130, 0.2}};
    l.patches = {{-60, 14, -60, 60, surfaces::groomed}, {664, 800, -7, 7, mix(surfaces::groomed, surfaces::medium, 0.35), 1, 6}, {1064, 1300, -60, 60, surfaces::groomed}};
    l.cabin = {745, 11.5, 3.1416};
    l.sections = {{0, "Into the trees", "Find the packed track. It's narrow."},
                  {220, "Deeper in", "Look two trees ahead, not at your board."},
                  {806, "Out the other side", "Same again. Let the banks turn you."}};
    return l;
}

}  // namespace board::levels_
