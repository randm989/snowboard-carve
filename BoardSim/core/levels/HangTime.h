// A whitebox: only its structure stands, to find out whether it's fun, before anything is built around it. Snow bursts out of the run ahead
// of the rider, hangs in the air and leaves a hole, and past every hole there is more than one way: off the wave in front of it and through
// the snow that hangs, along what is left beside it, or right around. First each hole on its own, then three so close that each way past one
// sets up the next, then three whole ways down side by side, and at last one that is as wide as it looks.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout hangTime() {
    Layout l;
    l.length = 1260;
    l.side = 76;
    l.pitch = {{0, 9}, {40, 13}, {240, 13.5}, {290, 15}, {585, 14.5}, {620, 14.5}, {655, 14.5}, {710, 11.5}, {770, 13.5}, {935, 14.5}, {970, 11}, {1050, 12.5}, {1088, 16.5}, {1178, 17}, {1222, 8}, {1260, 7}};
    l.line = {{0, 0}, {60, 0}, {150, -16}, {250, -10}, {360, -10}, {450, 6}, {600, 6}, {700, -4}, {950, -4}, {1060, 6}, {1190, 6}, {1260, 0}};
    l.half = {{0, 16}, {60, 13}, {280, 13}, {400, 14}, {590, 14}, {640, 18}, {672, 17}, {708, 6.5}, {925, 6.5}, {965, 15}, {1040, 18}, {1180, 16}, {1260, 18}};
    l.flat = {{0, 7}, {672, 7}, {708, 4}, {925, 4}, {960, 8}, {1260, 8}};
    l.bankLeft = l.bankRight = {{0, 0.1}, {60, 0.25}, {600, 0.25}, {650, 0.1}, {708, 0.35}, {925, 0.35}, {965, 0.1}, {1260, 0.1}};
    l.woods = {{0, 0.6}, {60, 0.85}, {1190, 0.85}, {1260, 0.4}};

    // `off` from the middle of the run. One with a `ramp` is a hole that nobody rides out of, `wide` m to each side.
    const auto burst = [&](double x, double off, double radius, double deep) {
        Charge c{x, l.line(x) + off, radius, deep};
        c.hangs = true;
        l.charges.push_back(c);
    };
    const auto hole = [&](double x, double off, double radius, double wide, double ramp) {
        burst(x, off, radius, 2.4);
        Charge& c = l.charges.back();
        c.ramp = ramp;
        c.across = wide / radius;
        c.pit = 6;
        for (double side : {-1.0, 1.0}) for (double by : {-6.0, 0.0, 6.0}) if (wide < 13) l.poles.push_back({x + by, c.y + side * (wide + 0.9)});  // where it will be, to be seen from far off
    };
    // Teach: one beside the run, one to ride through, and then a hole with room on the left and a ledge on the right.
    burst(140, 9, 5, 0.55);
    burst(212, 0, 5.5, 0.6);
    hole(330, 3.5, 4.2, 5.4, 1.2);
    // Build: whoever lands one of these is lined up for the next, and whoever goes around has to swing from side to side.
    hole(432, -6, 4.2, 5.4, 1.2);
    hole(500, 6, 4.2, 5.4, 1.2);
    hole(568, -5, 4.4, 5.4, 1.3);
    // Twist: straight on it's three holes from edge to edge. On the right a narrow shelf, on the left the long way around.
    for (double x : {772.0, 840.0, 908.0}) hole(x, 0, 4.3, 13.8, 1.3);
    const auto beside = [&](double x, double off) { return l.line(x) + off; };
    l.ways.push_back({"around", "The Long Way Around", "No holes, just a couple of bursts. More turns.", 620, 1060, {{620, beside(620, -6)}, {655, beside(655, -17)}, {690, beside(690, -28)}, {735, beside(735, -37)}, {785, beside(785, -45)}, {835, beside(835, -40)}, {885, beside(885, -45)}, {940, beside(940, -38)}, {1000, beside(1000, -20)}, {1060, beside(1060, -5)}}, {{620, 9}, {660, 14}, {735, 14}, {780, 11}, {940, 11}, {1060, 11}}});
    l.ways.push_back({"shelf", "The Shelf", "Narrow. Keep it straight and let it run.", 620, 985, {{620, beside(620, 6)}, {655, beside(655, 16)}, {690, beside(690, 23)}, {735, beside(735, 26)}, {780, beside(780, 25)}, {840, beside(840, 20)}, {900, beside(900, 25)}, {945, beside(945, 18)}, {985, beside(985, 8)}}, {{620, 7}, {660, 7.5}, {708, 6}, {755, 3.4}, {930, 3.4}, {985, 7}}});
    burst(800, l.ways[0].line(800) - l.line(800) + 5, 4.5, 0.5);
    burst(868, l.ways[0].line(868) - l.line(868) - 5, 4.5, 0.5);
    // The last: twice as long as the others, with a way past that has to be chosen early.
    hole(1132, 3, 6.2, 9, 1.9);

    for (double x : {300.0, 405.0, 612.0, 1075.0}) l.gate(x);
    l.sections = {{0, "Hang Time", "The snow's jumpy today. When it bursts, it stays up there."},
                  {180, "Go through it", "It's only snow. Ride right through."},
                  {285, "The first hole", "Up the wave and over. Or around it: there's lots of room on the left."},
                  {390, "One after the other", "Over them, around them, or a bit of both."},
                  {604, "Three ways down", "Straight on for the holes, right for the shelf, left for the long way around."},
                  {1045, "The big one", "It's a long way across. Need speed, or go left."},
                  {1192, "That's it", "Let it run."}};
    return l;
}

}  // namespace board::levels_
