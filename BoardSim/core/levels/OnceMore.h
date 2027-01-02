// The campaign's fifth mission rides this one: a plain groomed run that nobody has built anything on. On the way down kickers and
// what to land on come up out of the snow in front of the rider (Layout::carries), and later there are holes right across the run that
// nobody gets round, which they carry whoever keeps riding over. The holes are there from the start, in plain view; the rest isn't.
// The jumps are the easy half. They all point straight down the hill, and between every two of them the run swings further across it than it is wide, with
// old woods on both sides. So whoever lets the board run ends in the trees: each landing is the start of the next bend, and its end is where to have
// speed again and stand straight. (Josh, 2027-01-02: it could be ridden without one turn.) One new thing at a time: a rise with nothing to miss, a bend and another,
// a small hole on its own, then wider ones, then two at once with an island between them, and the widest last.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout onceMore() {
    Layout l;
    l.length = 2080;
    l.side = 56;
    l.wild = {5, 0, 0, 2.7, false};
    // Kickers: where the lip is, how high, how long the way up, how far to the landing, whether there is a hole, how high the landing begins and how long it is.
    struct Jump { double lip, high, run, gap; bool hole; double lands, back; };
    const Jump jumps[] = {
        {300, 2.4, 13, 9.0, false, 0.9, 34}, {470, 2.6, 13, 9.5, false, 0.9, 34},
        {640, 3.0, 14, 6.0, true, 1.4, 38}, {830, 3.4, 15, 7.6, true, 1.4, 38}, {1010, 3.5, 16, 8.0, true, 1.4, 38},
        {1190, 3.3, 15, 7.0, true, 1.4, 34}, {1300, 3.3, 15, 7.0, true, 1.4, 38},
        {1480, 3.5, 15, 7.8, true, 1.5, 38}, {1650, 3.7, 16, 8.7, true, 1.5, 38}, {1830, 4.2, 17, 10.4, true, 1.6, 44},
    };
    // Where the middle of the run is at each jump, and how far it swings out on the way to the next before it comes there (0: it just goes over).
    const double at[] = {0, 42, 2, 2, -50, -50, -42, 12, -40, 12}, out[] = {0, 0, 27, 0, -27, 0, 0, 0, 0, 0};
    std::vector<Curve::Key> way{{0, 0}, {50, 0}, {115, 15}, {192, -13}, {262, 0}}, pitch{{0, 9.5}, {8, 12}, {60, 11.7}, {230, 12}}, half{{0, 15}, {60, 11}, {250, 9.5}};
    for (size_t i = 0; i < std::size(jumps); ++i) {
        const Jump& j = jumps[i];
        const double in = j.lip - 26, past = j.lip + (i == 5 ? 46 : 50), next = i + 1 < std::size(jumps) ? jumps[i + 1].lip - 26 : 0;
        way.push_back({in, at[i]}); way.push_back({past, at[i]});
        if (next && out[i] != 0) way.push_back({(past + next) / 2, at[i] + out[i]});
        // A pitch to pick up speed on above each, which goes on under the landing, and a gentler bend after it.
        const double steep = j.hole ? 17 : 15;
        if (i != 6) pitch.push_back({j.lip - 58, 12.5}), pitch.push_back({j.lip - 40, steep});
        pitch.push_back({j.lip + 44, steep});
        if (i != 5) pitch.push_back({j.lip + 64, 12.5});
        half.push_back({in, 9.5}); half.push_back({past, 9.5});
        if (next && i != 5) { half.push_back({past + 24, 7.8}); half.push_back({next - 20, 7.8}); l.hem(past + 4, next - 4, 4.2); }
    }
    way.insert(way.end(), {{1990, -8}, {2080, -8}});
    pitch.insert(pitch.end(), {{1950, 8}, {2010, 5}, {2080, 5}});
    half.insert(half.end(), {{1960, 12.5}, {2080, 15}});
    l.pitch = pitch;
    l.half = half;
    l.flat = {{0, 14}, {60, 9}, {260, 6}, {1890, 6}, {2080, 14}};
    l.bankLeft = l.bankRight = {{0, 0}, {60, 0.06}, {340, 0.2}, {1870, 0.2}, {1980, 0}};
    l.shoulder = 5;
    l.woods = {{0, 0.2}, {120, 0.6}, {330, 0.9}, {1890, 0.9}, {1980, 0.4}, {2080, 0.3}};
    l.besides = 1;
    l.seaFrom = 185; l.seaTo = 1920; l.seaWash = 0.4;  // what comes up gets a wash on its near side, or it would be white on white
    for (const Jump& j : jumps) l.carries(j.lip, j.high, j.run, j.gap, j.hole, j.lands, j.back, 9);
    l.sections = {{0, "The top", "Nobody's built a thing up here."},
                  {240, "Something's coming up", "Ride straight at it, then turn with the run."},
                  {555, "The first hole", "Come out of the bend with speed, and hit it straight."},
                  {690, "Which way around", "The bend is slower. The gap in the trees is tight, with a roll in it."},
                  {1060, "Again, the other way", "Around, or through. Get straight before the lip."},
                  {1160, "Two at once", "Land, step right, and go again."},
                  {1350, "Long bends", "Turn hard enough to make it, not so hard you lose your speed."},
                  {1700, "The widest one", "Last bend. Save your speed for it."},
                  {1900, "The bottom", "Let it run out."}};
    l.wander(Curve(way), 0.7, 1, 2);
    // Twice the run swings out and comes back, and a narrow way goes straight on instead. It keeps more speed for the hole below, over a roll that throws whoever doesn't
    // soak it up.
    l.crossing("quick-side", "The Quick Side", "Narrow and quick. There's a roll in it.", 694, 800, {{722, 3}, {748, 2}, {772, 3}}, 3.4);
    l.mouth();
    l.mounds.push_back({752, 2, 13, 6, 0.5});
    l.crossing("other-side", "The Other Side", "Narrow and quick. There's a roll in it.", 1064, 1160, {{1090, -51}, {1113, -50}, {1136, -51}}, 3.4);
    l.mouth();
    l.mounds.push_back({1116, -50, 13, 6, 0.5});
    return l;
}

}  // namespace board::levels_
