// Trees on a steep face in deep snow: a steep opening pitch over buried rocks, a glade that nobody has thinned out, a cliff band
// with a way around on either side, and a stack of pillows, which are boulders with more than a metre of snow on each. Nothing on it is packed.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout deepWoods() {
    Layout l;
    l.length = 760;
    l.wild = {7, 0.7, 0.5, 6.3};
    l.pitch = {{0, 10}, {38, 18}, {78, 29}, {215, 30}, {250, 24}, {292, 24}, {325, 31}, {470, 32}, {505, 24}, {548, 25}, {578, 31}, {668, 30}, {712, 15}, {760, 9}};
    l.line = {{0, 0}, {60, 0}, {110, 5}, {165, -4}, {220, 3}, {270, 0}, {320, -3}, {372, 3}, {424, -2}, {476, 2}, {525, 0}, {575, -3}, {625, 3}, {680, 0}, {760, 0}};
    l.half = {{0, 14}, {60, 15}, {215, 14}, {270, 9}, {330, 8}, {470, 8}, {515, 11}, {575, 14}, {660, 14}, {720, 15}, {760, 15}};
    l.woods = {{0, 0.4}, {60, 0.7}, {250, 0.95}, {690, 0.95}, {735, 0.4}};
    l.snow = surfaces::medium;
    l.besides = 1;
    l.beside = surfaces::medium;
    l.patches = {{-40, 40, -80, 80, surfaces::groomed, 0.7, 14}, {80, 690, -80, 80, surfaces::deep, 0.6, 40}, {705, 900, -80, 80, surfaces::groomed, 0.8, 20}};
    // Rocks on the opening pitch, some with snow on them.
    for (auto [x, y, size] : {std::array{96.0, -7.0, 1.1}, {118, 13, 1.2}, {140, -9.5, 1.0}, {158, 5.5, 1.1}, {186, -11, 1.3}, {204, 9.5, 1.0}, {262, -7.5, 1.1}}) l.boulder(x, y, size);
    // The glade: a tree every seven metres or so. Each has its well, so the line keeps to a gap of eleven.
    for (int row = 0; row < 24; ++row) for (int i = -3; i <= 3; ++i) {
        const double x = 312 + 7.2 * row, y = 7.0 * i + (row % 2 ? 3.5 : 0) + 1.3 * std::sin(row * 2.7 + i * 1.9);
        if (x < 480 && std::fabs(y - l.line(x)) > 5.8 && std::fabs(y - l.line(x + 8)) > 5.6 && std::fabs(y - l.line(x - 5)) > 5.4) l.tree(x + 1.6 * std::sin(row * 1.3 + i * 4.1), y);
    }
    l.cliff(548, -17, -7, 2.2, 14); l.cliff(554, 5, 13, 1.8, 14);
    // Pillows: boulders stacked down the steepest part, each under more than a metre of powder. They lie on the right, below the small cliff, those lower down in
    // the gaps of the ones above, big beside small and some grown together, and one can be ridden off onto the next. The middle stays
    // open the whole way for whoever goes round them, with two more on its left.
    struct Stone { double x, off, high, length, half; };
    double luck = 0;
    for (const Stone& p : {Stone{583, 9.5, 1.6, 5.2, 2.6}, {585.5, 4.4, 1.9, 5.6, 1.7}, {591, 12, 1.7, 5.2, 1.8}, {593.5, 7.2, 2.5, 7.0, 2.8}, {598.5, 4, 1.5, 4.6, 1.3},
                           {601.5, 10.8, 2.2, 6.6, 2.7}, {605, 5.8, 1.8, 5.4, 2.0}, {612.5, 8.8, 2.7, 8.0, 3.8}, {613, 3.8, 1.4, 4.4, 1.2}, {620, 12, 1.5, 4.8, 1.8},
                           {622, 6.2, 2.0, 6.4, 2.6}, {629, 10, 2.0, 5.8, 2.5}, {631, 4.4, 1.6, 5.0, 1.5}, {638, 7.8, 2.7, 7.6, 3.4}, {645.5, 11.4, 1.5, 4.8, 2.0},
                           {647, 5.4, 1.9, 6.0, 2.1}, {655.5, 8.4, 2.2, 6.6, 3.0}, {617, -12, 1.8, 5.6, 2.0}, {640, -11.5, 1.6, 5.2, 2.2}})
        l.pillows.push_back({p.x, l.line(p.x) + p.off, p.high, p.length, p.half, 1.3, luck += 1.7});
    l.hem(60, 700, 3.4);
    l.sections = {{0, "Deep and steep", "Nobody grooms this. Sit back and keep turning."},
                  {60, "Over the edge", "Steep now. Rocks both sides, soft snow in between."},
                  {225, "Breather", "Trees next. Pick your first gap from here."},
                  {300, "The glade", "Look at the gaps, not the trees. Sit back."},
                  {490, "Cliff band", "Drops left and right. The middle goes through."},
                  {570, "Pillows", "Rocks under a metre of powder. Sit right back over each one, or take the open snow on the left."},
                  {690, "Runout", "Packed again. Stand back up."}};
    l.wander({{0, 0}, {80, 0}, {230, -16}, {290, -18}, {460, 10}, {560, 16}, {690, -6}, {760, -10}}, 0.9, 0);
    return l;
}

}  // namespace board::levels_
