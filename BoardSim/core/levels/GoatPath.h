// Picking a line: the way that the wild goats take down a crag. It drops steeply, then goes along under a wall of rock to one side,
// drops again and goes back under another wall. No machine has ever been on it. Goats stand up on the rock, and one by every cliff,
// at the end where the way round is: go down where the goat is. Twice a track ducks into the trees and comes back out.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline Layout goatPath() {
    Layout l;
    l.length = 960;
    l.wild = {5, 0.5, 0.1, 14.2};
    // Steps, as a ridge has them: steep, a breather, steeper.
    l.pitch = {{0, 19}, {10, 28}, {50, 25}, {80, 28}, {148, 29}, {175, 11.5}, {285, 12.5}, {305, 13.5}, {345, 15}, {372, 30}, {440, 31}, {500, 31}, {525, 30}, {555, 12.5},
               {660, 13}, {690, 15}, {718, 33}, {775, 33}, {805, 22}, {850, 21}, {885, 19}, {925, 14}, {960, 9}};
    l.line = {{0, 0}, {38, -2}, {62, 7}, {98, -5}, {134, 6}, {180, 4}, {222, 0}, {266, 1}, {312, -1}, {360, 2}, {404, -4}, {446, 10}, {492, -9}, {538, 8},
              {584, 0}, {628, 1}, {670, 0.5}, {696, 4}, {714, 5.5}, {740, 5.5}, {796, 7}, {836, 9}, {892, 2}, {930, 0}, {960, 0}};
    // Narrower than its swings are wide: otherwise one line goes straight through them all. At the chute it is as wide as it was.
    l.half = {{0, 9}, {45, 6.8}, {100, 6}, {135, 7.2}, {190, 5.6}, {240, 5.6}, {310, 7.5}, {355, 5.6}, {420, 5.6}, {485, 7.5}, {540, 5.6}, {600, 5.3}, {655, 6}, {690, 8}, {716, 9}, {735, 7}, {800, 7}, {850, 7}, {880, 8}, {930, 14}, {960, 14}};
    l.tilt = {{0, 0}, {90, 0.04}, {180, -0.02}, {300, 0.04}, {420, -0.03}, {540, 0.03}, {700, -0.04}, {850, 0.02}, {940, 0}};
    l.woods = {{0, 0.5}, {50, 0.75}, {680, 0.75}, {700, 0.25}, {800, 0.25}, {830, 0.75}, {880, 0.75}, {940, 0.4}};
    l.thick = {{0, 0.7}, {870, 0.7}, {890, 0}, {960, 0}};  // high up and rocky, and slides keep the end of the chute bare
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.55);  // skied off in places, soft in others, never combed
    l.besides = 1;
    l.beside = surfaces::medium;
    l.chop = {{0, 0}, {50, 0.09}, {170, 0.09}, {195, 0.06}, {335, 0.06}, {360, 0.09}, {700, 0.09}, {715, 0.02}, {900, 0.02}, {950, 0}};
    l.patches = {{372, 392, -20, 2, surfaces::ice(), 0.45, 5}, {712, 725, -20, 20, surfaces::groomed, 0.8, 6}};

    // Each cliff takes one side of the run, a little higher than the last.
    l.cliff(134, -3, 4.5, 1.3, 12); l.cliff(400, -13, -5, 1.8); l.cliff(492, -6, 1.5, 1.6, 12); l.cliff(728, -22, -5, 1.6, 10);
    // Under the biggest one a fin of rock keeps the two ways apart, so the drop is the way into a chute that nobody can turn out of. It is dropped into where the
    // hill breaks away, while riders are still slow. The way round has a last small cliff of its own.
    for (int i = 0; i < 8; ++i) l.boulder(735 + 9.0 * i, -2.0 + 0.5 * std::sin(2.1 * i), 1.4 + 0.4 * std::sin(1.9 * i + 1));
    for (auto [x, y] : {std::pair{719.0, -3.2}, {722, -2.0}, {725, -3.4}, {727, -1.4}, {730, -2.8}}) { l.tree(x, y); l.features.back().grown = true; }
    // Rocks stand by the inside of the bends and beside the cliffs.
    for (auto [x, y, size] : {std::array{102.0, -14.5, 1.0}, {158, -3.2, 0.9}, {200, 6.5, 1.0}, {240, 7.5, 1.2}, {262, 6.8, 0.8}, {290, 7.0, 1.1}, {340, -8, 1.0}, {384, 5, 1.0}, {424, 8.5, 1.3}, {444, 4.5, 0.8},
                              {560, -6.5, 0.9}, {606, -7.0, 1.2}, {724, 11.0, 1.2}, {770, 13.2, 1.2}, {796, 0.6, 0.9}, {828, 13.5, 1.0}, {492, -17.2, 1.2}, {500, -17, 1.0}}) l.boulder(x, y, size);
    // Small rolls that catch a rider who has stopped looking.
    l.mounds = {{64, 3, 9, 6, 0.5}, {204, -3, 10, 6, 0.6}, {372, 1, 10, 6, 0.6}, {898, 4, 9, 6, 0.5}};

    l.tread = 1.0;
    l.treeWay("thread", "The Thread", "In and out. Quick feet, eyes up.", 196, 352, {{196, 1}, {224, 9.5}, {248, 16}, {272, 18.5}, {298, 16}, {326, 12}, {352, 6}}, 226, 306, 316, {{50,22},{-54,38},{50,38},{0,16}}, 2.2, 9).half = {{318, 2.4}, {336, 9}};
    l.treeWay("dodge", "Dodge", "Tight in here. Keep it slow.", 556, 682, {{556, 0}, {582, -11}, {604, -16}, {618, -14}, {648, -9}, {682, -4}}, 586, 639, 648, {{-46, 18}, {46, 32}, {0, 16}}, 2.2, 5).half = {{654, 2.4}, {670, 8}};
    // The chute under the biggest cliff, off to the left of the fin.
    l.ways.push_back({"chute", "The Chute", "Over the edge, round the fin, then out across the path.", 676, 960, Curve{{676, 0}, {700, -7}, {718, -12.5}, {800, -13}, {850, -13}, {900, -7}, {940, 4}}, 6.6});
    // It opens out below, as wide as what slides down it has made it.
    l.ways.back().half = {{805, 6.6}, {835, 18}, {910, 18}, {945, 9}}; l.ways.back().snow = surfaces::chopped;
    l.ways.back().sign = false;  // the firs show it, and between the two there is no room for a post
    // The two walls, on the uphill side where the way goes along under them, with a goat up there here and there.
    std::vector<size_t> perches;
    const auto crag = [&](double x0, double x1, int side) {
        int i = 0;
        for (double x = x0; x < x1; ++i) {
            const double end = std::min(1.0, std::min(x - x0, x1 - x) / 24), size = 1.5 + (1.3 + 0.5 * std::sin(5.1 * i)) * end;
            for (int row : {0, 1}) l.boulder(x + 2 * std::sin(7.7 * i + row) + 2 * row, l.line(x) + side * (l.half(x) + 3.2 + (1 + 1.9 * row) * size), size * (1 + 0.3 * row));
            if (i % 9 == 4) perches.push_back(l.features.size() - 2 + size_t(i % 2));
            x += 1.75 * size;
        }
    };
    crag(214, 336, -1); crag(588, 684, 1);
    l.cliff(837, -2, 5, 1.3, 12);
    l.hem(48, 925);

    l.sections = {{0, "Never groomed", "Only goats use this one. Pick a line and take your time."},
                  {100, "Follow the goat", "Big drop on the left. The goat's standing where it's safe to go by."},
                  {190, "Under the wall", "Hold your uphill edge along the rock. Track ducks into the trees on the right."},
                  {352, "Rocks", "Drop's on the left again, and it's bigger. Icy above it."},
                  {455, "Two ways", "Cliff in the middle. The goat's on the right, so go right."},
                  {556, "Back along the wall", "Rock's on your right now. Trees on the left, or stay on the path."},
                  {700, "The steep bit", "Drop's on the left, into a chute with rock on both sides. Goat says right."},
                  {822, "One more", "A last little drop. There's room on the right."},
                  {880, "Runout", "One roll left. Then you're out."}};
    l.wander({{0, 0}, {150, 0}, {200, -7}, {250, -22}, {310, -42}, {360, -54}, {420, -58}, {535, -58}, {590, -51}, {680, -22}, {725, -13}, {840, -8}, {900, 4}, {960, 6}}, 0.3, 0.3);
    const auto goat = [&](double x, double y, double turn, double size) { l.sights.push_back({Sight::Goat, x, y - l.line(x), turn, size}); };
    for (size_t i : perches) { const Feature& f = l.features[i]; goat((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2, 1.6 + 0.5 * std::sin(3.0 * double(i)), 1.4); }
    // By each cliff, on the rock at the end where the way round is.
    for (size_t i = 0; i < l.ledges.size(); ++i) { const Ledge& e = l.ledges[i]; const double y = e.y1 + 0.2; goat(e.lip(e.y1) - 0.5, y, i % 2 ? 1.8 : -1.3, 2.1); }
    return l;
}

}  // namespace board::levels_
