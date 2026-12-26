// Carving over spines: a face above the tree line, too steep for snow to lie even, so that it stands in ribs down the hill.
// Riding them is a rhythm: light over the crest, heavy in the gully, and back. First come broad low ones, then a ledge that
// leads over to the wall, where they are taller and closer, and they run out into an open field of deep snow.
// They go straight down on purpose. Where they cross the hill nobody can stay on them. tests/test_spines.cpp rides them, and
// shows how height and spacing hang together: much taller or closer than this, and riders wash out off their sides.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout spines() {
    Layout l;
    l.length = 1180;
    l.side = 50;
    l.treeless = true;
    l.pitch = {{0, 8}, {25, 12}, {70, 25}, {310, 26}, {365, 15}, {430, 13}, {480, 27}, {880, 27}, {960, 20}, {1070, 16}, {1140, 11}, {1180, 8}};
    l.half = {{0, 12}, {70, 19}, {1180, 19}};
    // Wind has packed the ridge. Below the wall lies all that has slid off it.
    l.snow = surfaces::medium;
    l.patches = {{-40, 44, -80, 80, surfaces::groomed, 0.9, 20}, {900, 1130, -80, 80, surfaces::deep, 0.6, 60}, {1140, 1400, -90, 90, surfaces::groomed, 0.8, 30}};
    l.chop = {{0, 0}, {340, 0}, {380, 0.05}, {430, 0}, {980, 0}, {1030, 0.07}, {1120, 0.07}, {1150, 0}};
    l.spines = {{48, 365, 17, 1.6, 45, 65, surfaces::deep, surfaces::medium, 0.6}, {455, 1010, 15.2, 2.3, 50, 150, surfaces::deep, surfaces::medium, 2.1}};
    // Rock shows through where the slides have scoured the gullies, but only at the sides. In the middle even a few of them ended half of all rides.
    const auto rocks = [&](const Spines& r, double from, double to, double across) {
        for (int g = -8; g <= 7; ++g) {
            if (g >= -2 && g <= 1) continue;
            const double every = 95;
            for (double x = from + every * (0.5 + 0.5 * std::sin(2.4 * g + 1)); x < to; x += every * (1 + 0.15 * std::sin(x + g))) {
                const double y = r.hollowBy(x, (g + 0.5) * r.apart);
                if (std::fabs(y + across) < 110) l.boulder(x, y, 0.9 + 0.35 * std::sin(1.7 * x + g));  // past that the land ends
            }
        }
    };
    rocks(l.spines[0], 170, 325, 0);
    rocks(l.spines[1], 545, 890, -66);
    l.sections = {{0, "The ridge", "Nothing up here but snow. Sit back a little and drop in."},
                  {62, "First spines", "Up one side, turn on top, drop down the other."},
                  {350, "The ledge", "Breathe, and follow it left. The big ones are next."},
                  {465, "The wall", "Side to side. Go light over the top, sink in between."},
                  {960, "Runout", "Big open turns. Stay back and let it float."}};
    l.wander({{0, 0}, {315, 0}, {490, -66}, {1180, -66}}, 0, 0);
    return l;
}

}  // namespace board::levels_
