// To change this run, change Levels/high-wire.json. That is what is ridden. What is here is only left for when that file is missing or can't be read.
// A blue run along the top of a ridge. The riding is easy; what is on either side of it is not. On the left the ridge breaks
// off in a cliff that nobody comes back from, on the right it falls away as an open face, which can be ridden and leads back to
// the end of the ridge. Two gaps cut right through it and have to be jumped.
// Shaped after See Forever at Telluride and Ridge Run at Heavenly, both blue: their lines, and the ground under them measured
// from the air. Every 100 to 200 m the crest turns by 40 to 70 degrees. Short pitches of 16 to 20 degrees part long stretches of 3
// to 6, with 8 on average, and 80 m out to either side the ground lies 20 to 55 m lower.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout highWire() {
    Layout l;
    l.length = 1640;
    l.side = 84;
    l.wild = {9, 0.35, 0.4, 1.6, false};
    l.pitch = {{0, 7}, {45, 12}, {110, 13}, {175, 8}, {250, 6}, {330, 7}, {395, 12}, {450, 9}, {515, 7.5}, {560, 10}, {598, 14}, {607, 24}, {625, 22}, {660, 9}, {720, 5.5}, {790, 6}, {865, 13}, {920, 9},
               {960, 9}, {1000, 14}, {1016, 15}, {1026, 25}, {1039, 26}, {1051, 14}, {1080, 8}, {1140, 9}, {1220, 9.5}, {1290, 13}, {1390, 11}, {1470, 9}, {1570, 9}, {1640, 9.5}};
    l.half = {{0, 16}, {70, 12}, {150, 8}, {250, 7}, {420, 7.5}, {520, 7.5}, {600, 7}, {660, 8}, {780, 6.8}, {940, 7.5}, {1015, 7}, {1080, 8}, {1200, 7}, {1330, 9}, {1430, 14}, {1640, 16}};
    l.flat = {{0, 6}, {150, 4.5}, {1330, 4.5}, {1430, 7}, {1640, 8}};
    // Wind has built a low lip of snow along the cliff. The other side just rolls over.
    l.bankLeft = {{0, 0.06}, {130, 0.17}, {1290, 0.17}, {1420, 0.08}, {1640, 0.08}};
    l.bankRight = {{0, 0.06}, {130, 0.09}, {1290, 0.09}, {1640, 0.08}};
    l.shoulder = 2.5;
    l.brinks = {{95, 165, 1290, 1430, -1, 2.5, 85, 13, true}, {150, 270, 960, 1490, 1, 2, 19, 46}};
    l.besides = 0.8;
    l.beside = surfaces::medium;
    l.woods = {{0, 0.6}, {120, 0.45}, {400, 0.3}, {1200, 0.35}, {1420, 0.6}, {1640, 0.35}};

    // The gaps: each at the end of a straight, down a pitch that is steep enough to be over it at an ordinary speed.
    const Rise over{10.5, 1.45, 0.5, 0.5, 3};
    l.flowJump(605, 0, 13, over);
    l.flowJump(1023, 0, 13, over);
    l.notches = {{605, 2.4}, {1023, 3.0}};

    l.sections = {{0, "The summit", "Easy turns from here. Mind the left side."},
                  {150, "The ridge", "Look along the ridge, not down. It's wider than it feels."},
                  {500, "First gap", "Gap ahead. Straighten out early and go straight off the lip."},
                  {680, "The crest", "Cliff on the left. On the right you can drop in any time."},
                  {925, "Second gap", "Another gap, a bit wider. Let it run, then straight off the lip."},
                  {1100, "The long view", "Breathe out. Big, easy turns."},
                  {1400, "Back in the trees", "That's the ridge. Let it run."}};
    l.wander({{0, 0}, {55, 0}, {190, 40}, {325, -22}, {440, 30}, {555, -14}, {655, -14}, {770, 40}, {880, -20}, {965, 8}, {1070, 8}, {1190, -38}, {1310, 30}, {1430, -12}, {1640, 62}}, 1);

    // The face beside it, for whoever turns off to the right, or slips.
    l.crossing("lee-side", "The Lee Side", "Down off the ridge and into soft snow. It meets the run again at the bottom.", 270, 1500,
               {{325, 42}, {430, 90}, {550, 88}, {660, 88}, {775, 100}, {900, 92}, {1040, 86}, {1180, 80}, {1310, 80}, {1410, 46}}, 13);
    l.ways.back().snow = surfaces::medium;
    // Rock stands out of the crest here and there.
    for (auto [x, out, size] : {std::array{236.0, 4.5, 1.5}, {240.5, 6.5, 0.9}, {384, 4.8, 1.8}, {389, 6.6, 1.1}, {729, 5.0, 1.6}, {827, 4.6, 1.3}, {832, 5.6, 2.0}, {1126, 5.0, 1.7}, {1131, 6.8, 1.0}, {1248, 4.8, 1.9}})
        l.boulder(x, l.line(x) + l.half(x) + out, size);
    // And along the cliff, on the outside of its bends: the last thing before the drop.
    for (auto [x, out, size] : {std::array{182.0, 2.1, 1.0}, {318, 1.9, 1.2}, {324, 2.1, 0.8}, {883, 2.0, 1.4}, {889, 1.8, 0.8}, {1190, 2.0, 1.3}})
        l.boulder(x, l.line(x) - l.half(x) - out, size);
    l.breakUp(60, l.length - 40, 82, 15, {0, 0, 1, 0, 0.4, 1, 0.6, 0, 0.7});  // small ones: it is narrow, and there is a cliff
    return l;
}

}  // namespace board::levels_
