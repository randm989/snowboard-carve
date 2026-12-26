// The big end of the game: air, somewhere to land it, and a pipe. Three tabletops run down the right. A rider
// who lets the board run is in the air for about 1.1, 1.5 and 1.8 seconds, and 1.5, 1.9 and 2.2 with a hop at the lip. Every one
// falls away past its deck, up to 30 degrees steep, near the angle a rider comes down at. Landing short, on the
// deck, is a thump; far too fast flies past the slope to the flat, and folds the legs. Below the last one it is
// nearly level for 100 m, to lose speed before the pipe. Two kickers up onto a raised box run down the left.
// Both ways meet above the halfpipe: 4.4 m walls, 18 m between their tops and steep enough (75
// degrees) that speed goes up them and comes back.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout bigPark() {
    constexpr double jumps = 8, boxes = -10;
    Layout l;
    l.length = 727;
    l.startY = jumps;
    // Easy up to each lip, so speed settles, and steeper where the jumps land.
    l.pitch = {{45, 14}, {75, 10}, {92, 9}, {103, 17}, {122, 17}, {143, 8.5}, {190, 10.5}, {207, 9}, {221, 26}, {250, 26}, {278, 8}, {325, 9}, {352, 9}, {372, 30}, {420, 30}, {453, 5.4}, {472, 5.2}, {510, 5.4}, {527, 6}, {565, 14}, {685, 14}, {717, 7}};
    // The hill leans to the pipe below the last landing, and topples whoever only stands there.
    l.tilt = {{492, 0}, {510, -0.07}, {527, 0}};
    // Down the jumps, then from wall to wall.
    l.line = {{0, jumps}, {450, jumps}, {539, 0}, {553, 0}, {579, 4.5}, {607, -4.5}, {635, 4.5}, {663, -3}, {689, 0}};
    l.half = 9.0;
    struct Big { double from, lip, deck, landing, width, high; };
    for (const Big& b : {Big{77, 90, 10, 24, 9, 3.0}, {190, 205, 15, 34, 10, 3.2}, {333, 350, 21, 58, 11, 3.3}}) {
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
    l.pipes.push_back({542, 733, 0, 3.2, 6, 1.309, 25, 30});
    for (double x = 567; x <= 722; x += 14) for (double s : {-1.0, 1.0}) l.poles.push_back({x, s * 9.3});
    // Trees down both sides, clear of every way down.
    for (int i = 0; i < 51; ++i) {
        const double x = 24 + 13.6 * i, out = 3.5 * std::sin(i * 2.4);
        l.tree(x, 31 + out);
        l.tree(x + 6, -31 + 3.5 * std::sin(i * 1.7 + 1));
    }
    l.sections = {{0, "Jumps right, boxes left", "Let it run at the jumps. Straight, flat and quiet over the lip."},
                  {130, "Up onto the box", "Left: pop up, land flat. Middle: a rail. Right: a longer jump."},
                  {270, "The big one", "Don't scrub speed now. Clear the second poles and land on the slope."},
                  {475, "Dropping into the pipe", "The hill leans left. Hold an edge and line it up.", "The hill leans left. Steer against it and line it up."},
                  {549, "The pipe", "Cross the flat bottom, ride up, turn on the wall."}};
    return l;
}

}  // namespace board::levels_
