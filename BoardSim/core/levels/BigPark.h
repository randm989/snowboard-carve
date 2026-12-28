// The big end of the game: air, somewhere to land it, and a pipe. Three tabletops run down the right. A rider
// who lets the board run is in the air for about 1.6, 1.9 and 2.4 seconds, and 2.0, 2.3 and 2.9 with a hop at the lip: two medium
// ones and a big one (medium is 1.5 to 2.25 s, big 2.25 to 3.25). A ride falls half again as fast as in real life, so for that long in the
// air every one has to fall away past its deck at 33 to 38 degrees, near the angle a rider comes down at. Landing short, on the
// deck, is a thump; far too fast flies past the slope to the flat, and folds the legs. Below the last one it is
// nearly level for 130 m, to lose speed before the pipe. Two kickers up onto a raised box run down the left.
// Both ways meet above the halfpipe: 4.4 m walls, 18 m between their tops and steep enough (75
// degrees) that speed goes up them and comes back.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout bigPark() {
    constexpr double jumps = 8, boxes = -10;
    Layout l;
    constexpr double lower = 55;  // how much further down everything below the jumps lies than it was first laid out
    l.length = 727 + lower;
    l.startY = jumps;
    // Easy up to each lip, so speed settles, and steeper where the jumps land.
    l.pitch = {{15, 15}, {40, 15}, {54, 11.9}, {67, 11.9}, {78, 33.2}, {93, 33.2}, {110, 7}, {132, 6.6}, {158, 6.6}, {172, 8.8}, {187, 8.8}, {207, 34}, {233, 34}, {253, 7}, {274, 15.5}, {316, 15.5}, {330, 16.7}, {357, 16.7},
               {392, 37.8}, {421, 37.8}, {446, 5}, {472, 4.6}, {510 + lower, 5}, {527 + lower, 6}, {565 + lower, 14}, {685 + lower, 14}, {717 + lower, 7}};
    l.tilt = {{492 + lower, 0}, {510 + lower, -0.07}, {527 + lower, 0}};
    // Down the jumps, then from wall to wall.
    l.line = {{0, jumps}, {450 + lower, jumps}, {539 + lower, 0}, {553 + lower, 0}, {579 + lower, 4.5}, {607 + lower, -4.5}, {635 + lower, 4.5}, {663 + lower, -3}, {689 + lower, 0}};
    l.half = 9.0;
    struct Big { double from, lip, deck, landing, width, high; };
    for (const Big& b : {Big{54.2, 67, 13.7, 18, 10, 3.74}, {171.3, 187, 25.4, 28, 11, 4.25}, {329.7, 357, 44.7, 26, 13, 5.8}}) {
        l.tabletop(b.from, b.lip, b.deck, b.landing, jumps, b.width, b.high);
        l.tables.back().side = 4;
        // Poles at the lip and at the knuckle, where the landing starts: clear the second pair.
        for (double x : {b.lip, b.lip + b.deck}) for (double s : {-1.0, 1.0}) l.poles.push_back({x, jumps + s * (b.width / 2 + 0.5)});
    }
    l.jumpToBox(174, boxes, 8, 0.5, 2, 12, 3.6, 0.45);
    l.jumpToBox(316, boxes, 9, 0.7, 2.2, 16, 4, 0.55);
    for (double lip : {174.0, 316.0}) for (double s : {-1.0, 1.0}) l.poles.push_back({lip, boxes + s * 3.2});
    // Two rails between them, one to ride straight onto and one with a gap to pop over.
    l.rail(180, -4, 10, 0.4, 0.6);
    l.rail(322, -4.5, 12, 0.5, 0.2, 1);
    for (double s : {-1.0, 1.0}) { l.poles.push_back({180, -4 + s * 1.3}); l.poles.push_back({322, -4.5 + s * 1.3}); }
    // It runs on past the finish: where walls sink away, their edge is low and throws a fast rider out sideways.
    l.pipes.push_back({542 + lower, 733 + lower, 0, 3.2, 6, 1.309, 25, 30});
    for (double x = 567 + lower; x <= 722 + lower; x += 14) for (double s : {-1.0, 1.0}) l.poles.push_back({x, s * 9.3});
    // Trees down both sides, clear of every way down.
    for (int i = 0; i < 55; ++i) {
        const double x = 24 + 13.6 * i, out = 3.5 * std::sin(i * 2.4);
        l.tree(x, 31 + out);
        l.tree(x + 6, -31 + 3.5 * std::sin(i * 1.7 + 1));
    }
    l.sections = {{0, "Jumps right, boxes left", "Let it run at the jumps. Straight, flat and quiet over the lip."},
                  {125, "Up onto the box", "Left: pop up, land flat. Middle: a rail. Right: a longer jump."},
                  {270, "The big one", "Don't scrub speed now. Clear the second poles and land on the slope."},
                  {475 + lower, "Dropping into the pipe", "The hill leans left. Hold an edge and line it up.", "The hill leans left. Steer against it and line it up."},
                  {549 + lower, "The pipe", "Cross the flat bottom, ride up, turn on the wall."}};
    return l;
}

}  // namespace board::levels_
