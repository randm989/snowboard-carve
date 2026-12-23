// The four areas of the lower mountain, from the rider's left to right as they stand at its top facing
// down: y from -3000 to 3000, 1500 m each, and x from 3000 to 6000. Included by Mountain.h.
//
// An area is a struct of functions that hold everything of its own: the shape of its ground, its
// forest, its lines, its places, and the things that stand there. To work on one while another does not
// compile, build with -DONLY_AREA=1 to 4; the others are then empty ground.
#pragma once

namespace board::areas {

constexpr double width = 1500;
constexpr int ownThings = 10;  // how many kinds of thing each area may add

struct Plain {  // nothing special, and what the areas are measured against
    const char *name = "", *wayIn = "";
    double shape(double x, double y) const { return 14 * grow::noise(x / 700, y / 240, 121) + 4 * grow::noise(x / 260, y / 130, 122) + 1.2 * grow::noise(x / 110, y / 80, 123) + 0.10 * grow::noise(x / 21, y / 21, 25); }
    double forest(double x, double y) const { return 0.62 + 0.75 * grow::noise(x / 170, y / 120, 41); }
    void tree(double, double, uint32_t, uint8_t&, float&) const {}
    double beside(double, double) const { return 0.75; }  // the least forest along a line, which is what makes it a way through
    template <class Finder> void lines(Finder&) const {}
    template <class Maker> void places(Maker&) const {}
    template <class Scene, class Shape> static void things(Shape*) {}
};

}  // namespace board::areas

#if !defined(ONLY_AREA) || ONLY_AREA == 1
#include "areas/Burn.h"
#else
namespace board::areas { struct Burn : Plain {}; }
#endif
#if !defined(ONLY_AREA) || ONLY_AREA == 2
#include "areas/Birches.h"
#else
namespace board::areas { struct Birches : Plain {}; }
#endif
#if !defined(ONLY_AREA) || ONLY_AREA == 3
#include "areas/Gorge.h"
#else
namespace board::areas { struct Gorge : Plain {}; }
#endif
#if !defined(ONLY_AREA) || ONLY_AREA == 4
#include "areas/Terraces.h"
#else
namespace board::areas { struct Terraces : Plain {}; }
#endif
