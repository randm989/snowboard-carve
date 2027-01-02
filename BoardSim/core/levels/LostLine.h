// The campaign's third mission rides this one: a long, narrow tree run that lets go of its riders in a clearing with a
// cabin, and a shorter one from there down to where a groomed trail ends.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout lostLine() {
    Layout l;
    l.length = 1130;
    l.wild = {8, 0, 0, 17.3};
    l.side = 40;
    l.remote = true;
    // Below the cabin it is steep enough that swinging from side to side keeps its speed in deep snow. At 6.5 degrees it stopped people there, and the group left them behind.
    l.pitch = {{0, 10}, {16, 10}, {40, 7}, {60, 5.7}, {640, 5.7}, {676, 5.7}, {700, 3.5}, {725, 1.2}, {736, 0}, {758, 0}, {768, 4}, {786, 6.5}, {815, 7}, {845, 10}, {1035, 10}, {1072, 7}, {1110, 6}, {1130, 4}};
    l.snow = surfaces::untouched;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}, {796, 0}, {806, 0.05}, {816, 0}};
    // It swings wide from one side of the wood to the other, and winds from tree to tree on the way.
    const Curve down = l.treeRun(Curve::through({{-20, 0}, {44, 0}, {190, 9}, {340, -8}, {480, 10}, {600, 2}, {720, 0}}), 44, 655, {{{60, 20.4}, {220, 18}, {430, 16.2}, {640, 15.6}}, {{60, 0.06}, {220, 0.08}, {430, 0.091}, {640, 0.093}}, 58, 2.5, 21}, l.pieces);
    // Out again it is another wood: no track, old trees far apart, and room between them to pick a gap. But it swings further than it is wide between
    // thick trees, or there is one line straight down through all of it.
    const Curve out{{700, 0}, {800, 0}, {850, 13}, {905, -13}, {960, 13}, {1015, -11}, {1060, 0}, {1130, 0}}, was{{700, 0}, {800, 0}, {850, 6}, {905, -7}, {960, 6}, {1015, -4}, {1060, 0}, {1130, 0}};
    const auto aside = [&](double x) { return out(x) - was(x); };
    std::vector<Curve::Key> all;
    for (double x = -16; x <= 1190; x += 1) all.push_back({x, x < 740 ? down(x) : out(x)});
    l.line = Curve::through(all);
    l.carved = {{26, 0}, {42, 1}, {654, 1}, {670, 0}};
    l.half = {{0, 24}, {28, 20}, {46, 3.4}, {652, 3.4}, {674, 7}, {694, 19}, {768, 19}, {790, 9}, {822, 9.5}, {1040, 9.5}, {1068, 14}, {1086, 26}};
    l.woods = {{0, 0.5}, {34, 0.5}, {52, 0.85}, {1064, 0.85}, {1092, 0.4}, {1130, 0.2}};
    l.patches = {{-60, 14, -60, 60, surfaces::groomed}, {664, 800, -7, 7, mix(surfaces::groomed, surfaces::medium, 0.35), 1, 6}, {1064, 1300, -60, 60, surfaces::groomed}};
    for (auto [x, y] : {std::pair{822.0, -6.0}, {838, 0}, {846, -8}, {862, 10}, {872, 0}, {886, -1}, {893, 7}, {912, 1}, {926, -11}, {930, 3}, {944, -4}, {958, 0}, {972, 11}, {985, -1}, {998, 5}, {1012, -10}, {1022, 3}, {1040, -5}}) if (std::fabs(y - was(x)) < 8.5) l.tree(x, y + aside(x));
    l.hem(812, 1056, 3.8);
    // It has its own lie of the land: a natural lip to drop off on the left, rolls through the middle, and another lip further down on the right.
    l.ledges.push_back({868, -15 + aside(868), -6 + aside(868), 0.7, 8});
    l.ledges.push_back({950, 4 + aside(950), 14 + aside(950), 0.8, 8});
    for (auto [x, y, high] : {std::array{835.0, 5.0, 0.35}, {900, -3, 0.4}, {978, 5, 0.35}, {1005, -5, 0.4}}) l.mounds.push_back({x, y + aside(x), 18, 9, high});
    l.cabin = {745, 11.5, 3.1416};
    l.sections = {{0, "Into the trees", "Find the packed track. It's narrow."},
                  {220, "Deeper in", "Look two trees ahead, not at your board."},
                  {806, "Out the other side", "No track in here. Pick a gap, then look for the next one."}};
    return l;
}

}  // namespace board::levels_
