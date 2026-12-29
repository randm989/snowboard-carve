// Picking a line: a narrow way down that no machine has ever been on. It winds through thick trees between rocks and
// short cliffs, and each of those has a way around it. Twice a track ducks into the trees and comes back out.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout goatPath() {
    Layout l;
    l.length = 960;
    l.wild = {5, 0.5, 0.1, 14.2};
    // Steps, as a ridge has them: steep, a breather, steeper.
    l.pitch = {{0, 11}, {36, 17}, {80, 28}, {148, 29}, {175, 11.5}, {285, 12.5}, {305, 13.5}, {345, 15}, {372, 30}, {440, 31}, {500, 31}, {525, 30}, {555, 12.5},
               {660, 13}, {690, 15}, {718, 33}, {785, 33}, {815, 23}, {880, 23}, {925, 14}, {960, 9}};
    l.line = {{0, 0}, {42, 0}, {86, 6}, {132, -6}, {180, 4}, {222, -5}, {266, 5}, {312, -7}, {360, 4}, {404, -4}, {446, 6}, {492, -5}, {538, 6},
              {584, -4}, {628, 5}, {670, -5}, {714, 6}, {762, -6}, {806, 5}, {850, -4}, {892, 4}, {930, 0}, {960, 0}};
    l.half = {{0, 12}, {45, 9}, {100, 8}, {135, 9.5}, {190, 7.5}, {240, 7.5}, {310, 10}, {355, 7.5}, {420, 7.5}, {485, 10}, {540, 7.5}, {600, 7}, {660, 7.5}, {735, 10}, {790, 7.5}, {880, 8}, {930, 14}, {960, 14}};
    l.tilt = {{0, 0}, {90, 0.04}, {180, -0.02}, {300, 0.04}, {420, -0.03}, {540, 0.03}, {700, -0.04}, {850, 0.02}, {940, 0}};
    l.woods = {{0, 0.5}, {50, 0.75}, {880, 0.75}, {940, 0.4}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.55);  // skied off in places, soft in others, never combed
    l.besides = 1;
    l.beside = surfaces::medium;
    l.chop = {{0, 0}, {50, 0.09}, {170, 0.09}, {195, 0.06}, {335, 0.06}, {360, 0.09}, {900, 0.09}, {950, 0}};
    l.patches = {{372, 392, -20, 2, surfaces::ice(), 0.45, 5}, {712, 740, -20, 20, surfaces::groomed, 0.8, 6}};

    // Each cliff takes one side of the run, a little higher than the last.
    l.cliff(134, -16.5, -8.5, 1.3, 12); l.cliff(400, -15, -7, 1.8); l.cliff(492, -2, 6, 1.6, 12); l.cliff(748, -16.5, -7.5, 2.4, 14);
    // Rocks stand by the inside of the bends and beside the cliffs.
    for (auto [x, y, size] : {std::array{102.0, -4.5, 1.0}, {158, -8.5, 0.9}, {200, 6.5, 1.0}, {240, 7.5, 1.2}, {262, -2.8, 0.8}, {290, 7.0, 1.1}, {340, -8, 1.0}, {384, 9, 1.0}, {424, 8.5, 1.3}, {444, -1.0, 0.8},
                              {514, -8.5, 1.1}, {560, -6.5, 0.9}, {606, 7.5, 1.2}, {724, 11.0, 1.2}, {712, -1.5, 0.9}, {780, 7.0, 1.2}, {828, 7.5, 1.0}, {868, -8.5, 0.9}}) l.boulder(x, y, size);
    // Small rolls that catch a rider who has stopped looking.
    l.mounds = {{64, 3, 9, 6, 0.5}, {204, -3, 10, 6, 0.6}, {372, 1, 10, 6, 0.6}, {606, 3, 10, 6, 0.6}, {866, -1, 10, 7, 0.6}, {898, 4, 9, 6, 0.5}};

    l.treeWay("thread", "The Thread", "In and out. Quick feet, eyes up.", 196, 352, {{196, 1}, {224, 9.5}, {248, 16}, {272, 18.5}, {298, 16}, {326, 12}, {352, 6}}, 226, 306, 316, {15, 0.08, 60, 2.6, 9}).half = {{318, 2.4}, {336, 9}};
    l.treeWay("dodge", "Dodge", "Tight in here. Keep it slow.", 556, 682, {{556, 0}, {582, -11}, {604, -16}, {626, -13}, {648, -14}, {682, -4}}, 586, 643, 652, {15, 0.08, 0, 2.6, 5}).half = {{654, 2.4}, {670, 8}};
    l.hem(48, 925);

    l.sections = {{0, "Never groomed", "No grooming on this one. Pick a line and take your time."},
                  {118, "First drop", "Cliff on the left. Go right to skip it."},
                  {200, "In and out", "Track ducks into the trees on the right. It comes back."},
                  {352, "Rocks", "Drop's on the left again, and it's bigger. Icy above it."},
                  {455, "Two ways", "Cliff in the middle. Right side goes around."},
                  {556, "Tight trees", "Trees on the left, or stay on the path."},
                  {700, "The steep bit", "Steepest part. Big drop on the left, so stay right."},
                  {860, "Runout", "Couple of rolls left. Then you're out."}};
    l.wander({{0, 0}, {410, 0}, {500, -11}, {560, -13}, {700, -13}, {840, -6}, {900, 6}, {960, 8}}, 0.9, 0);
    return l;
}

}  // namespace board::levels_
