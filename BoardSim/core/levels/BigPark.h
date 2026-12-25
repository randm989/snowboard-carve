// The big end of the game: air, somewhere to land it, and a pipe. Three tabletops run down the right,
// each longer, and every one falls away past its deck at about the angle a rider comes down at, so the
// legs take about a metre's worth of drop at most. Landing short, on the deck, is a thump; far too fast flies
// past the slope to the flat, and folds the legs. Two kickers up onto a raised box run down the left.
// Both ways meet above the halfpipe: 4.4 m walls, 18 m between their tops and steep enough (75
// degrees) that speed goes up them and comes back.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout bigPark() {
    constexpr double jumps = 8, boxes = -10;
    Layout l;
    l.length = 550;
    l.startY = jumps;
    // Easy up to each lip, so speed settles, and steeper where the jumps land.
    l.pitch = {{38, 10}, {58, 8}, {74, 8}, {83, 14}, {96, 14}, {114, 6.5}, {138, 7}, {152, 7.5}, {166, 16}, {177, 16}, {198, 6}, {236, 6.5}, {258, 7.5}, {278, 19}, {299, 19}, {325, 6}, {350, 6}, {388, 14}, {508, 14}, {540, 7}};
    // The hill leans to the pipe below the last landing, and topples whoever only stands there.
    l.tilt = {{305, 0}, {328, -0.07}, {350, 0}};
    // Down the jumps, then from wall to wall.
    l.line = {{0, jumps}, {305, jumps}, {362, 0}, {376, 0}, {402, 4.5}, {430, -4.5}, {458, 4.5}, {486, -3}, {512, 0}};
    l.half = 9.0;
    struct Big { double from, lip, deck, landing, width, high; };
    for (const Big& b : {Big{62, 72, 5, 16, 9, 1.3}, {138, 150, 9, 14, 10, 2.1}, {240, 256, 12, 30, 11, 3.0}}) {
        l.tabletop(b.from, b.lip, b.deck, b.landing, jumps, b.width, b.high);
        // Poles at the lip and at the knuckle, where the landing starts: clear the second pair.
        for (double x : {b.lip, b.lip + b.deck}) for (double s : {-1.0, 1.0}) l.poles.push_back({x, jumps + s * (b.width / 2 + 0.5)});
    }
    l.jumpToBox(104, boxes, 8, 0.55, 2, 10, 2.6, 0.45);
    l.jumpToBox(222, boxes, 9, 0.85, 2.2, 12, 2.8, 0.55);
    for (double lip : {104.0, 222.0}) for (double s : {-1.0, 1.0}) l.poles.push_back({lip, boxes + s * 2.8});
    // Two rails between them, one to ride straight onto and one with a gap to pop over.
    l.rail(112, -4, 10, 0.4, 0.6);
    l.rail(194, -4.5, 12, 0.5, 0.2, 1);
    for (double s : {-1.0, 1.0}) { l.poles.push_back({112, -4 + s * 1.3}); l.poles.push_back({194, -4.5 + s * 1.3}); }
    // It runs on past the finish: where walls sink away, their edge is low and throws a fast rider out sideways.
    l.pipes.push_back({365, 556, 0, 3.2, 6, 1.309, 25, 30});
    for (double x = 390; x <= 545; x += 14) for (double s : {-1.0, 1.0}) l.poles.push_back({x, s * 9.3});
    // Trees down both sides, clear of every way down.
    for (int i = 0; i < 38; ++i) {
        const double x = 24 + 13.6 * i, out = 3.5 * std::sin(i * 2.4);
        l.tree(x, 31 + out);
        l.tree(x + 6, -31 + 3.5 * std::sin(i * 1.7 + 1));
    }
    l.sections = {{0, "Jumps right, boxes left", "Check your speed early, then stay quiet over the lip."},
                  {92, "Up onto the box", "Left: pop up, land flat. Middle: a rail. Right: a longer jump."},
                  {180, "The big one", "Carry your speed. Clear the second poles, land on the slope."},
                  {302, "Dropping into the pipe", "The hill leans left. Hold an edge and line it up.", "The hill leans left. Steer against it and line it up."},
                  {372, "The pipe", "Cross the flat bottom, ride up, turn on the wall."}};
    return l;
}

}  // namespace board::levels_
