// The campaign's fifth mission rides this one: a wide, plain, groomed run that nobody has built anything on. On the way down kickers and
// what to land on come up out of the snow in front of the rider (Layout::carries), and later there are holes right across the run that
// nobody gets round, which they carry whoever keeps riding over. The holes are there from the start, in plain view; the rest isn't.
// One new thing at a time: a rise with nothing to miss, two in a row, a small hole on its own, then wider ones, then two at once with an island
// between them, and the widest last. Each stands at the foot of a steeper pitch, for speed, and after each is room to get hold of it again.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout onceMore() {
    Layout l;
    l.length = 1960;
    l.side = 56;
    l.wild = {5, 0, 0, 2.7, false};
    // Kickers: where the lip is, how high, how long the way up, how far to the landing, whether there is a hole, how high the landing begins and how long it is.
    struct Jump { double lip, high, run, gap; bool hole; double lands, back, wide = 9; };
    const Jump jumps[] = {
        {330, 2.4, 13, 9.0, false, 0.9, 34},
        {470, 2.6, 13, 9.5, false, 0.9, 34}, {550, 2.6, 13, 9.5, false, 0.9, 34},
        {715, 3.0, 14, 6.0, true, 1.4, 40},
        {885, 3.4, 15, 7.6, true, 1.4, 42},
        {1060, 3.5, 16, 8.0, true, 1.4, 44},
        {1240, 3.3, 15, 7.0, true, 1.4, 38}, {1330, 3.3, 15, 7.0, true, 1.4, 38, 10.5},
        {1510, 3.5, 15, 7.8, true, 1.5, 38}, {1602, 3.7, 16, 8.7, true, 1.5, 38, 10.5}, {1702, 4.2, 17, 10.4, true, 1.6, 48, 10.5},
    };
    // Plain at first. Then a pitch to pick up speed on before each, which goes on under the landing.
    std::vector<Curve::Key> pitch{{0, 9.5}, {8, 12}, {60, 11.7}, {250, 12}};
    const auto down = [&](double from, double to, double steep, double rest) { pitch.push_back({from, rest}); pitch.push_back({from + 18, steep}); pitch.push_back({to, steep}); pitch.push_back({to + 22, rest}); };
    down(262, 372, 15, 12); down(404, 592, 15, 12); down(640, 766, 16, 12); down(808, 938, 17, 12); down(982, 1116, 17, 12);
    down(1164, 1384, 17, 12); down(1436, 1766, 17, 12);
    pitch.insert(pitch.end(), {{1840, 8}, {1890, 5}, {1960, 5}});
    l.pitch = pitch;
    // In two of the gaps between the jumps a stand of trees splits the run. The wide way bends round it. The narrow one is nearly straight and keeps
    // more speed for the next jump, over a roll that throws whoever doesn't soak it up. It is on the left first and then on the right.
    std::vector<Curve::Key> way{{0, 0}, {60, 0}, {120, 4}, {190, -4}, {255, 0}, {380, 0}, {600, 0}, {770, 0}}, half{{0, 15}, {60, 12}, {560, 12}, {770, 13}};
    const auto split = [&](double from, double to, double out, const char* key, const char* name) {
        const double at = (from + to) / 2, side = out > 0 ? 1 : -1;
        way.insert(way.end(), {{from - 14, 0}, {at - 8, out}, {at + 8, out}, {to, 0}});
        half.insert(half.end(), {{from - 8, 13}, {at - 10, 6.3}, {at + 10, 6.3}, {to, 13}});
        // Old firs close together, the tallest things on the run, in a stretch with hardly any other trees (see woods). So they stand out from far off.
        for (int i = 0; i < 6; ++i) { l.tree(at - 5 + 3.4 * i, side * (i % 2 ? 0.2 : -0.8)); l.features.back().grown = true; }
        l.ways.push_back({key, name, "Narrow and quick. There's a roll in it.", from, to, Curve{{from, 0}, {at - 4, -7.5 * side}, {at + 4, -7.5 * side}, {to, 0}}, Curve{6.5}, surfaces::groomed});
        l.mounds.push_back({at + 2, -7.5 * side, 14, 8, 0.5});
    };
    split(936, 1038, 9.5, "quick-side", "The Quick Side");
    split(1113, 1217, -9.5, "other-side", "The Other Side");
    // Before those two, trees on their own, with nothing else to think about: two stands and three lanes, the middle one the widest, and the outer ones lead
    // to the edges of the next kicker.
    for (int side : {-1, 1}) for (int i = 0; i < 4; ++i) { l.tree(803 + 3.4 * i + 6 * (side > 0), side * (i % 2 ? 7.6 : 8.4)); l.features.back().grown = true; }
    way.insert(way.end(), {{1790, 0}, {1960, 0}}); half.insert(half.end(), {{1420, 12}, {1760, 12}, {1840, 12.5}, {1960, 15}});
    l.line = way;
    l.half = half;
    l.flat = {{0, 14}, {60, 10}, {1770, 7}, {1960, 14}};
    l.bankLeft = l.bankRight = {{0, 0}, {60, 0.06}, {1770, 0.06}, {1860, 0}};
    l.shoulder = 5;
    l.woods = {{0, 0.2}, {120, 0.6}, {600, 0.8}, {765, 0.8}, {785, 0.08}, {1245, 0.08}, {1290, 0.8}, {1770, 0.9}, {1860, 0.4}, {1960, 0.3}};
    l.besides = 1;
    l.seaFrom = 215; l.seaTo = 1800; l.seaWash = 0.4;  // what comes up gets a wash on its near side, or it would be white on white
    for (const Jump& j : jumps) l.carries(j.lip, j.high, j.run, j.gap, j.hole, j.lands, j.back, j.wide);
    l.sections = {{0, "The top", "Nobody's built a thing up here."},
                  {270, "Something's coming up", "Ride straight at it."},
                  {620, "The first hole", "Keep your speed, and go straight."},
                  {775, "Three lanes", "Two stands of firs. Left, right or between them."},
                  {940, "Trees in the middle", "Wide on one side, quick on the other. Pick early."},
                  {1140, "Two at once", "Land, look up, and go again."},
                  {1410, "Three", "Don't brake now."},
                  {1800, "The bottom", "Let it run out."}};
    // The way it heads changes only where nothing comes up, too: at the top, between the parts, and at the bottom.
    l.wander({{0, 0}, {40, 0}, {215, 36}, {600, 36}, {665, 32}, {775, 32}, {820, 26}, {955, 26}, {990, 32}, {1125, 32}, {1175, 24}, {1390, 24}, {1440, 32}, {1770, 32}, {1930, -4}, {1960, -4}});
    return l;
}

}  // namespace board::levels_
