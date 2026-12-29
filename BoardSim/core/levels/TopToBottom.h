// The reward: one long run whose stretches each bring back an earlier level.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout topToBottom() {
    Layout l;
    l.length = 1300;
    l.wild = {16, 1.0, 0.8, 7.7, false, 0.7};
    l.islands = {{100, 1, 80, 17, 11}, {640, 1, 95, 16, 10}, {1120, -1, 85, 15, 11}};
    l.pitch = {{0, 7}, {60, 9}, {210, 9}, {245, 6}, {268, 6}, {290, 23}, {350, 23}, {378, 5}, {570, 5}, {610, 9}, {765, 9}, {795, 10},
               {840, 10}, {865, 8.5}, {940, 9}, {970, 6}, {1020, 8}, {1080, 8}, {1130, 9}, {1210, 8}, {1300, 5}};
    l.line = {{0, 0}, {65, 8}, {135, -9}, {205, 8}, {262, 0}, {392, 0}, {436, 10}, {482, -10}, {534, 10}, {590, -9}, {660, 11}, {725, -12}, {785, 8},
              {820, 0}, {860, -7}, {900, 7}, {940, -4}, {980, 0}, {1030, 9}, {1100, -9}, {1165, 12}, {1240, -8}, {1300, 0}};
    l.half = {{0, 15}, {70, 20}, {150, 13}, {215, 17}, {262, 11}, {345, 21}, {395, 14}, {430, 6.5}, {500, 8}, {580, 6.5}, {620, 13}, {690, 10}, {775, 12}, {825, 22}, {880, 17}, {945, 21}, {985, 11}, {1040, 15}, {1090, 12}, {1140, 25}, {1200, 18}, {1250, 23}, {1300, 13}};
    l.flat = {{390, 0}, {430, 2.5}, {580, 2.5}, {615, 0}};
    l.bankLeft = l.bankRight = {{0, 0.15}, {40, 0.3}, {210, 0.3}, {255, 0.1}, {380, 0.1}, {430, 0.45}, {580, 0.45}, {625, 0.6}, {760, 0.6}, {810, 0.1}, {950, 0.1}, {990, 0.35}, {1240, 0.35}, {1300, 0.1}};
    l.woods = {{0, 0.5}, {240, 0.5}, {260, 0.9}, {580, 0.9}, {620, 0.6}, {780, 0.6}, {820, 0.9}, {950, 0.9}, {990, 0.5}, {1120, 0.5}, {1300, 0.3}};
    l.patches = {{810, 955, -45, 45, surfaces::powder}, {1060, 1088, -45, 45, surfaces::ice(), 0.7}};
    // Knolls beside the summit and the meadow, so that the open ends have shape.
    l.mounds = {{90, 24, 26, 14, 2}, {1140, -22, 34, 14, 1.8}, {1195, 28, 34, 14, 2}, {1265, -28, 34, 14, 1.4}};
    // Loose trees either side of the way through the glade.
    for (auto [x, y] : {std::pair{834.0, 5.0}, {850, -13}, {863, 5}, {876, -14}, {888, 13}, {901, -5}, {916, 11}, {932, -14}}) l.tree(x, y);
    for (double x : {65.0, 135.0, 205.0, 268.0, 276.0, 395.0, 430.0, 615.0, 815.0, 985.0, 1062.0, 1130.0, 1165.0, 1240.0, 1290.0}) l.gate(x);
    l.sections = {{0, "The summit", "Long, leaning turns. Let each bank finish it for you.", "Long, easy turns. Let each bank finish it for you."},
                  {235, "The drop", "Board across the hill, uphill edge, then side-slip it.", "Turn across the hill and slide it."},
                  {390, "The old cat track", "Quiet feet now. Small edges, early.", "Small turns, early."},
                  {590, "The gully", "Ride up one wall, turn, ride up the other."},
                  {785, "Through the trees", "Spot the gaps and turn before you reach them."},
                  {1015, "Gray ice", "Set your edge before the ice, then hold it still.", "Finish your turn before the ice, then ride it out."},
                  {1110, "Home stretch", "Nothing left to prove. Long, mellow turns to the lodge."}};
    // From the summit the left side is open to the valley. The drop is low, so that nobody who rides over it with the beginner's help is thrown.
    l.brinks = {{30, 80, 200, 540, -1, 6, 3}};
    // The gondola that came up here once.
    l.sights = {{Sight::Balloon, 235, -95, 0.4, 1, 42}, {Sight::Gondola, 1206, 26, 0.5, 1.8, -0.3, 0.22}, {Sight::Gondola, 1214, 31, 2.3, 1.8, -0.1, -0.12}, {Sight::Gondola, 1225, 27, 1.2, 1.8, -0.5, 0.3}};
    l.wander({{0, 0}, {50, 0}, {140, 20}, {240, 56}, {330, 48}, {545, -58}, {610, -50}, {760, 22}, {930, 40}, {1035, -30}, {1105, -48}, {1230, 14}, {1300, 48}});
    l.crossing("lodge", "Lodge Road", "Crosses the gully. Look uphill before you go.", 470, 1010, {{570, -12}, {668, -10}, {770, -18}, {900, -18}});
    l.tunnel(832, 7);
    l.arch(Sight::Bent, 588, 0, 1);
    l.arch(Sight::Arch, 1102, 0, 0.8);
    l.breakUp(45, l.length - 40, 60, 1, {});
    return l;
}

}  // namespace board::levels_
