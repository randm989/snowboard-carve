// Riding moguls: big ones, as tall as a rider's chest and more, with deep powder on their tops and troughs scraped hard. A field to learn on, trees standing among the next,
// then a steeper field with the two airs of a competition, then one split by a row of rock. The bumps of a row are 10 to 11 m apart on 27 to 33 degrees, each row half a bump to the side of the one
// above it. A lane that everybody scrapes snakes through the first two fields from side to side and crosses the way straight down again and again, so there are always two ways that meet.
// The lift runs straight over it all, as over the bump runs it is most fun to be watched on, and its towers stand among the bumps.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout knuckles() {
    Layout l;
    l.length = 920;
    l.side = 34;
    l.wild = {8, 0.8, 0.6, 2.2};
    l.pitch = {{0, 20}, {10, 31}, {40, 30}, {62, 27}, {215, 28}, {250, 17}, {290, 20}, {320, 26}, {390, 26}, {416, 17}, {436, 20}, {456, 32}, {545, 32}, {568, 32}, {582, 18}, {600, 18}, {614, 28}, {640, 27}, {658, 15}, {680, 13}, {712, 16}, {734, 33}, {822, 33}, {855, 17}, {890, 10}, {920, 8}};
    l.line = {{0, 0}, {60, 0}, {130, 4}, {200, -4}, {260, 0}, {294, 4}, {326, -4}, {358, 4}, {390, -3}, {420, 0}, {480, -3}, {540, 3}, {640, 0}, {690, -2}, {730, -7}, {780, -8.5}, {825, -7}, {870, 0}, {920, 0}};
    l.half = {{0, 14}, {40, 14}, {70, 17}, {215, 17}, {262, 10}, {300, 15}, {390, 14}, {425, 13}, {490, 16}, {610, 16}, {660, 15}, {700, 15}, {735, 11}, {820, 11}, {860, 17}, {920, 20}};
    l.woods = {{0, 0.7}, {60, 0.9}, {700, 0.9}, {725, 0.35}, {830, 0.35}, {840, 0.9}, {890, 0.3}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.35);
    l.besides = 1;
    l.beside = surfaces::medium;
    l.moguls = {{54, 232, -25, 25, 20, 11, 1.5, 0.3, 3.0, 8.5, 118.7}, {282, 404, -24, 24, 19, 10.5, 1.25, 0.3, 3.0, 8, 122},
                {484, 546, -24, 24, 20, 11, 1.85, 0.35, 3.0, 8.5, 124}, {602, 650, -24, 24, 20, 11, 1.5, 0.35, 3.0, -8.5, 136}, {728, 834, -23, 3.5, 20, 11, 1.8, 0.35, 2.4, 6.5, 62}};
    // Trees beside the lane, on the outside of its bends, so that it turns round them and the way straight down passes 4 m or more from each.
    for (auto [x, y] : {std::pair{295.0, -3.0}, {306, -1.5}, {312, 13.5}, {318, 1.5}, {331, -9}, {340, 9}, {354, 14.5}, {362, -13.5}, {369, -2.8}, {380, 3.5}, {391, 6}, {398, -9}}) l.tree(x, y);
    // Everybody comes out of the second half of the steep field at 30 m/s and more, whatever they do. So the hill eases there, and the snow is cut up, to brake on.
    l.patches.push_back({562, 602, -24, 24, surfaces::chopped, 0.95, 4});
    // Rocks on the inside of the lane's bends in the first field.
    l.boulder(98, 13, 1.2); l.boulder(142, -13, 1.3); l.boulder(186, 13, 1.3); l.boulder(244, -9, 1.1); l.boulder(512, -14.5, 1.3); l.boulder(600, 14, 1.2);
    // The two airs of a competition field, each with a stretch combed flat to land on, for whoever wants the lift to cheer.
    l.flowJump(449, 0, 5, {8, 1.0, 0.5, 0.56, 2});
    l.flowJump(548, 2, 6, {8, 1.0, 0.5, 0.56, 2});
    // The hill breaks away right above that split, so old firs at the head of the rocks say where it is from the flat above (below, once the side is cleared).
    for (int i = 0; i < 9; ++i) l.boulder(738 + 9.5 * i, 4.4 + 0.5 * std::sin(2.3 * i), 1.3 + 0.35 * std::sin(1.7 * i));
    l.ledges.push_back({744, 6.5, 18, 1.4, 10});
    // Bands of rock stick out of the last field, each across the way straight on from the gap in the one above, on both sides of the split. So neither the scraped lane nor the bare snow
    // lets anybody just hold on: it takes a hard turn on the steepest snow of the run, or going too slowly for the bumps.
    const auto band = [&](double x, double from, double to, double lean) {
        for (double y = from; y <= to + 0.1; y += 2.3) l.boulder(x + lean * (y - from) + 0.8 * std::sin(1.9 * y + x), y, 1.15 + 0.3 * std::sin(2.7 * y + x));
    };
    band(752, -17, -9.5, 0.2); band(780, -10.5, -1, -0.2); band(808, -19, -9.5, 0.25);
    band(771, 14.4, 19, 0.2); band(796, 8, 12.6, -0.2); band(820, 8.6, 13.2, 0.2);
    l.hem(64, 850, 4.2);
    l.overhead = -46;
    l.sections = {{0, "Drop in", "It's steep from the first metre, and the lift runs right over it. Turn early."},
                  {46, "First field", "Turn in the hard troughs, or float over the soft tops. A scraped lane snakes through it all."},
                  {240, "Breather", "Catch your breath. Trees next."},
                  {276, "Bumps and trees", "Same thing, just don't hit a tree. The lane winds round them."},
                  {430, "Look down there", "Steeper, and the bumps are bigger. Speed's the enemy.", "Steeper, and the bumps are bigger. Turn a lot."},
                  {562, "Flat spot", "Dump your speed here. There's more bumps under it."},
                  {656, "Catch your breath", "One more. Look at it from up here."},
                  {704, "Last field", "Bumps on the left, a drop and bare snow on the right. Rocks in both, so pick your gap early."},
                  {845, "Runout", "Shake your legs out."}};
    l.wander({{0, 0}, {50, -10}, {95, -24}, {160, -28}, {220, -23}, {285, -7}, {355, 12}, {430, 32}, {490, 36}, {550, 32}, {625, 21}, {680, 10}, {740, 3}, {830, 0}, {920, 8}}, 0.9, 0);
    // The bare side starts on the left, crosses over the run on the flat, drops off on the right of the rocks and crosses back under them.
    l.crossing("scrape", "The Scrape", "A small drop, then bare snow with rocks in it. The bumps are on the left.", 652, 880, {{672, -6}, {692, 2}, {712, 11}, {730, 15}, {744, 15.3}, {790, 13.5}, {814, 10}, {838, 1}, {860, -7}}, 5.2);
    for (auto [x, y] : {std::pair{729.0, 6.9}, {732, 5.9}, {735.5, 6.8}}) { l.tree(x, y); l.features.back().grown = true; }
    // Painted: both sides of the way in, and the lip of the drop.
    for (double out : {-5.0, 5.0}) l.paintAlong(720, 742, [&](double x) { return l.ways.back().line(x) + out; });
    l.paintAcross(744.2, 14.4, 4.4);
    return l;
}

}  // namespace board::levels_
