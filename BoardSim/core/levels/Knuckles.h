// Riding moguls: a field of them to learn on, trees standing among smaller ones, then a steeper field with bigger bumps.
// They are about 4 m apart on 27 to 32 degrees, each row half a bump to the side of the one above it. The lift runs straight over both fields, as over the bump runs it is most fun to be
// watched on, and its towers stand among the bumps.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout knuckles() {
    Layout l;
    l.length = 880;
    l.side = 30;
    l.wild = {8, 0.8, 0.6, 2.2};
    l.pitch = {{0, 10}, {45, 17}, {78, 27}, {215, 28}, {250, 17}, {290, 19}, {320, 25}, {390, 25}, {420, 16}, {450, 20}, {475, 32}, {575, 32}, {612, 15}, {640, 13}, {672, 16}, {694, 33}, {782, 33}, {815, 17}, {850, 10}, {880, 8}};
    l.line = {{0, 0}, {60, 0}, {130, 5}, {200, -4}, {260, 0}, {294, 4}, {326, -4}, {358, 4}, {390, -3}, {420, 0}, {480, -4}, {540, 4}, {600, 0}, {650, -2}, {690, -6}, {740, -7.5}, {785, -6}, {830, 0}, {880, 0}};
    l.half = {{0, 15}, {60, 12}, {120, 15}, {175, 11}, {215, 14}, {262, 9.5}, {330, 13}, {390, 10}, {430, 14}, {500, 11}, {560, 15}, {620, 15}, {660, 15}, {695, 9.5}, {780, 9.5}, {820, 17}, {880, 20}};
    l.woods = {{0, 0.5}, {60, 0.9}, {660, 0.9}, {685, 0.35}, {790, 0.35}, {800, 0.9}, {850, 0.3}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.35);
    l.besides = 1;
    l.beside = surfaces::medium;
    l.moguls = {{66, 226, -13, 8, 8.0, 4.4, 0.42}, {282, 400, -14, 14, 8.5, 4.6, 0.34}, {462, 586, -15, 15, 8.0, 4.4, 0.52}, {686, 790, -18, 3.5, 8.0, 4.4, 0.5}};
    // Every field has a way past the bumps, and none of them is free. The first has a strip along the right that the patrol keeps flat: no bumps, but it is
    // scraped to ice, with rocks to turn round on it. The last one is split by a row of rock: bumps on the left, and on the right a bare, fast chute with a drop at the top.
    l.patches = {{70, 222, 8.5, 16, surfaces::ice(), 0.55, 3}, {690, 786, 5.5, 18, surfaces::ice(), 0.35, 3}};
    for (auto [x, y] : {std::pair{288.0, -2.0}, {296, 13}, {304, -8.5}, {318, 3}, {328, -11.5}, {336, 9}, {349, -1.5}, {358, 12.5}, {366, -7}, {379, 4.5}, {388, -11}, {396, 7}}) l.tree(x, y);
    l.boulder(112, 14.2, 1.2); l.boulder(146, 10.2, 1.1); l.boulder(182, 14.4, 1.3); l.boulder(240, -9, 1.1); l.boulder(508, -13, 1.3); l.boulder(552, 11.5, 1.1);
    // One rock pokes out of the steep field.
    l.boulder(524, -9.5, 0.9);
    // The two airs of a competition field, one near the top and one near the bottom, for whoever wants the lift to cheer. Bumps on both sides.
    l.flowJump(488, 0, 5, {8, 1.0, 0.5, 0.56, 2});
    l.flowJump(542, 3.5, 6, {8, 1.0, 0.5, 0.56, 2});
    // The hill breaks away right above that split, so old firs at the head of the rocks say where it is from the flat above (below, once the side is cleared).
    for (int i = 0; i < 9; ++i) l.boulder(698 + 9.5 * i, 4.4 + 0.5 * std::sin(2.3 * i), 1.3 + 0.35 * std::sin(1.7 * i));
    l.ledges.push_back({704, 6.5, 18, 1.4, 10});
    l.hem(64, 810, 4.2);
    l.overhead = -46;
    l.sections = {{0, "Under the chair", "The lift runs right over these bumps. Go slow and turn on every one."},
                  {60, "First field", "Bumps on the left, or scraped ice and rocks on the right. Mind the towers."},
                  {240, "Breather", "Catch your breath. Trees next."},
                  {276, "Bumps and trees", "Same thing, just don't hit a tree."},
                  {430, "Look down there", "Steeper, and the bumps are bigger. Speed's the enemy.", "Steeper, and the bumps are bigger. Turn a lot."},
                  {590, "Catch your breath", "One more. Look at it from up here."},
                  {668, "Last field", "Bumps on the left. On the right a small drop, then it's bare and fast."},
                  {805, "Runout", "Shake your legs out."}};
    l.wander({{0, 0}, {50, -10}, {95, -24}, {160, -28}, {220, -23}, {285, -7}, {355, 12}, {430, 32}, {480, 36}, {530, 32}, {585, 21}, {640, 10}, {700, 3}, {790, 0}, {880, 8}}, 0.9, 0);
    // The bare side is a way of its own, so that the woods leave it open. Its poles stand where the flat ends, as nobody sees a drop from above.
    l.crossing("scrape", "The Scrape", "Bare snow and a small drop, then hold on. The bumps are on the left.", 648, 814, {{676, 11.5}, {690, 14}, {704, 14.5}, {740, 13.4}, {776, 11.5}, {794, 7}}, 5.2);
    for (auto [x, y] : {std::pair{689.0, 6.9}, {692, 5.9}, {695.5, 6.8}}) { l.tree(x, y); l.features.back().grown = true; }
    for (double x : {686.0, 702.5}) for (double out : {-5.0, 5.0}) l.poles.push_back({x, l.ways.back().line(x) + out});
    return l;
}

}  // namespace board::levels_
