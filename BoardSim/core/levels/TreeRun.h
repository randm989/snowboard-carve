// To change this run, change Levels/tree-run.json. That is what is ridden. What is here is only left for when that file is missing or can't be read.
// Looking ahead: off the open run and into the trees, seven big banked turns on a track one rider wide, and a kicker back out.
// Laid after a real one, turn by turn and second by second (Josh, 2027-01-01): about 3 s from turn to turn, each held for 2 to 4 s, one straight
// in the middle with a kicker on it, and trunks at arm's length all the way.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout treeRun() {
    Layout l;
    l.length = 376;
    l.wild = {7, 0, 0, 9.9};
    // It begins steep, like the start of a boarder cross (Josh, 2026-12-30). The track runs across the hill for most of its way, so the hill is steeper than it rides.
    l.pitch = {{0, 20}, {3, 20}, {10, 6}, {60, 7.5}, {90, 8}, {150, 8}, {170, 6.5}, {218, 6.5}, {236, 8}, {284, 8}, {300, 8}, {317, 11}, {330, 11}, {350, 7}};
    l.snow = surfaces::untouched;
    l.chop = {{10, 0}, {26, 0.08}, {40, 0}};
    l.tread = 1.0;
    const Layout::Laid track = l.treeTurns(34, 0, {{38, 30}, {-46, 32}, {-46, 3}, {42, 38}, {50, 16}, {-30, 34}, {4, 24}, {4, 26, {Piece::Kick, 5, 0.7}}, {50, 40}, {-42, 34}, {-42, 8}, {4, 22}, {4, 24}}, 2.2, 5, l.pieces);
    l.line = track.line;
    l.carved = {{22, 0}, {36, 1}};
    l.kicker = track.end - 2;
    // The open run it leaves, and three ways back to that for whoever has had enough.
    const Curve open = {{12, -2}, {40, -14}, {70, -24}, {110, -26}, {250, -24}, {310, -16}, {350, 4}};
    l.ways.push_back({"road", "The Easy Way", "Groomed all the way. The trees will still be there.", 14, 350, open, {{14, 5}, {60, 8}, {300, 8}, {350, 7}}, surfaces::groomed, false, 0, false});
    for (double x : {78.0, 196.0, 262.0}) l.cutBack(l.line, open, 8.0, x);
    l.half = track.wide;
    l.woods = {{34, 0.2}, {48, 0.9}, {314, 0.9}, {330, 0.1}};
    l.patches = {{-60, 12, -60, 60, surfaces::groomed}, {312, 436, -45, 45, surfaces::groomed}};
    l.sections = {{0, "Into the trees", "Find the packed track. It's one board wide."},
                  {60, "Let the banks turn you", "Look where the track goes next. Your feet will follow."},
                  {166, "Out of the long one", "Stay straight and loose. A kicker, then the next turn."},
                  {280, "Back onto the run", "One more turn, then up and out."}};
    return l;
}

}  // namespace board::levels_
