// Picking a line: a narrow way down that no machine has ever been on. It winds through thick trees between rocks and
// short cliffs, and each of those has a way around it. Twice a track ducks into the trees and comes back out.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout goatPath() {
    Layout l;
    l.length = 960;
    // Steps, as a ridge has them: steep, a breather, steeper.
    l.pitch = {{0, 10}, {40, 14}, {90, 20}, {150, 20}, {180, 13}, {220, 13}, {250, 22}, {325, 22}, {360, 13}, {405, 13}, {440, 19}, {500, 23}, {550, 23}, {590, 13},
               {645, 13}, {680, 25}, {760, 25}, {800, 14}, {880, 15}, {930, 11}, {960, 8}};
    l.line = {{0, 0}, {42, 0}, {86, 6}, {132, -6}, {180, 4}, {222, -5}, {266, 5}, {312, -7}, {360, 4}, {404, -4}, {446, 6}, {492, -5}, {538, 6},
              {584, -4}, {628, 5}, {670, -5}, {714, 6}, {762, -6}, {806, 5}, {850, -4}, {892, 4}, {930, 0}, {960, 0}};
    l.half = {{0, 12}, {45, 9}, {100, 8}, {135, 9.5}, {190, 7.5}, {240, 7.5}, {310, 10}, {355, 7.5}, {420, 7.5}, {485, 10}, {540, 7.5}, {600, 7}, {660, 7.5}, {735, 10}, {790, 7.5}, {880, 8}, {930, 14}, {960, 14}};
    l.tilt = {{0, 0}, {90, 0.04}, {180, -0.02}, {300, 0.04}, {420, -0.03}, {540, 0.03}, {700, -0.04}, {850, 0.02}, {940, 0}};
    l.woods = {{0, 0.5}, {50, 1}, {880, 1}, {940, 0.4}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.55);  // skied off in places, soft in others, never combed
    l.besides = 1;
    l.beside = surfaces::medium;
    l.chop = {{0, 0}, {50, 0.09}, {900, 0.09}, {950, 0}};
    l.patches = {{285, 330, -30, 0, surfaces::ice(), 0.45, 5}, {690, 725, -20, 20, surfaces::groomed, 0.8, 6}};

    // Each cliff takes one side of the run, a little higher than the last.
    l.cliff(134, -16.5, -8.5, 1.3, 12); l.cliff(312, -18, -9, 1.8); l.cliff(492, -2, 6, 1.6, 12); l.cliff(738, 4, 13, 2.4, 14);
    // Rocks stand by the inside of the bends and beside the cliffs.
    for (auto [x, y, size] : {std::array{102.0, -4.5, 1.0}, {158, -8.5, 0.9}, {200, 6.5, 1.0}, {240, 7.5, 1.2}, {262, -2.8, 0.8}, {290, 7.0, 1.1}, {340, -8, 1.0}, {384, 9, 1.0}, {424, 8.5, 1.3}, {444, -1.0, 0.8},
                              {514, -8.5, 1.1}, {560, -6.5, 0.9}, {606, 7.5, 1.2}, {690, -7.5, 1.2}, {712, -1.5, 0.9}, {780, 7.0, 1.2}, {828, 7.5, 1.0}, {868, -8.5, 0.9}}) l.boulder(x, y, size);
    // Small rolls that catch a rider who has stopped looking.
    l.mounds = {{64, 3, 9, 6, 0.5}, {204, -3, 10, 6, 0.6}, {372, 1, 10, 6, 0.6}, {606, 3, 10, 6, 0.6}, {866, -1, 10, 7, 0.6}, {898, 4, 9, 6, 0.5}};

    l.ways = {{"thread", "The Thread", "In and out. Quick feet, eyes up.", 190, 356, {{190, 0}, {222, 14}, {244, 21}, {266, 17}, {288, 22}, {310, 17}, {332, 15}, {356, 6}}, 3.6, surfaces::groomed, true, 340},
              {"dodge", "Dodge", "Tight in here. Keep it slow.", 548, 700, {{548, 0}, {582, -14}, {602, -20}, {622, -16}, {642, -20}, {662, -15}, {680, -13}, {700, -4}}, 3.6, surfaces::groomed, true, 682}};
    l.hem(48, 925);

    l.sections = {{0, "Never groomed", "No grooming on this one. Pick a line and take your time."},
                  {118, "First drop", "Cliff on the left. Go right to skip it."},
                  {200, "In and out", "Track ducks into the trees on the right. It comes back."},
                  {278, "Rocks", "Drop's on the left again, and it's bigger. Icy above it."},
                  {455, "Two ways", "Cliff in the middle. Right side goes around."},
                  {556, "Tight trees", "Trees on the left, or stay on the path."},
                  {672, "The steep bit", "Steepest part. Big drop on the right, rocks on the left."},
                  {860, "Runout", "Couple of rolls left. Then you're out."}};
    return l;
}

}  // namespace board::levels_
