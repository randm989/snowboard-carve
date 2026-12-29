// Riding moguls: a field of them to learn on, trees standing among smaller ones, then a steeper field with bigger bumps.
// They are about 4 m apart on 27 to 32 degrees, each row half a bump to the side of the one above it. The lift runs straight over both fields, as over the bump runs it is most fun to be
// watched on, and its towers stand among the bumps.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout knuckles() {
    Layout l;
    l.length = 640;
    l.side = 30;
    l.wild = {8, 0.8, 0.6, 2.2};
    l.pitch = {{0, 10}, {45, 17}, {78, 27}, {215, 28}, {250, 17}, {290, 19}, {320, 25}, {390, 25}, {420, 16}, {450, 20}, {475, 32}, {575, 32}, {612, 13}, {640, 9}};
    l.line = {{0, 0}, {60, 0}, {130, 5}, {200, -4}, {260, 0}, {294, 4}, {326, -4}, {358, 4}, {390, -3}, {420, 0}, {480, -4}, {540, 4}, {600, 0}};
    l.half = {{0, 15}, {60, 12}, {120, 15}, {175, 11}, {215, 14}, {262, 9.5}, {330, 13}, {390, 10}, {430, 14}, {500, 11}, {560, 15}, {620, 18}};
    l.woods = {{0, 0.5}, {60, 0.9}, {590, 0.9}, {625, 0.3}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.35);
    l.besides = 1;
    l.beside = surfaces::medium;
    l.moguls = {{66, 226, -13, 15, 8.0, 4.4, 0.42}, {282, 400, -14, 14, 8.5, 4.6, 0.34}, {462, 586, -15, 15, 8.0, 4.4, 0.52}};
    for (auto [x, y] : {std::pair{288.0, -2.0}, {296, 13}, {304, -8.5}, {318, 3}, {328, -11.5}, {336, 9}, {349, -1.5}, {358, 12.5}, {366, -7}, {379, 4.5}, {388, -11}, {396, 7}}) l.tree(x, y);
    l.boulder(176, 13.5, 1.2); l.boulder(240, -9, 1.1); l.boulder(508, -13, 1.3); l.boulder(552, 11.5, 1.1);
    // One rock pokes out of each field.
    l.boulder(128, -4.5, 0.8); l.boulder(530, 5.5, 0.9);
    l.hem(64, 600, 4.2);
    l.overhead = -46;
    l.sections = {{0, "Under the chair", "The lift runs right over these bumps. Go slow and turn on every one."},
                  {60, "First field", "Turn on the tops, slide down the backs. Mind the towers."},
                  {240, "Breather", "Catch your breath. Trees next."},
                  {276, "Bumps and trees", "Same thing, just don't hit a tree."},
                  {430, "Look down there", "Steeper, and the bumps are bigger. Speed's the enemy.", "Steeper, and the bumps are bigger. Turn a lot."},
                  {590, "Runout", "Shake your legs out."}};
    l.wander({{0, 0}, {50, -10}, {95, -24}, {160, -28}, {220, -23}, {285, -7}, {355, 12}, {430, 32}, {480, 36}, {530, 32}, {585, 21}, {640, 8}}, 0.9, 0);
    return l;
}

}  // namespace board::levels_
