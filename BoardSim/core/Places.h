// What makes up the places to find on the open mountain. MountainPlaces.h lays them out, Mountain.h
// holds them, and Scenery.h has their shapes.
#pragma once
#include "BoardSim.h"
#include <string>

namespace board {

// A spot worth finding. The rider has found it on coming within `near` metres.
struct Place {
    std::string name;
    double x, y, near;
};

// Something standing there. Turned by yaw from downhill toward the right, then its front raised by tilt.
struct Thing {
    enum Kind { RockLow, RockTall, RockSplit, Tower, OldChair, Hut, Log, Bench, Cairn, Mitten, Fox, Door, Snowman, Skis, Goal, KindCount };
    Kind kind;
    double x, y, z, yaw, scale, tilt;
};

// The part of a thing that a board can hit, or ride on: a box with a flat top that may slope.
struct Solid {
    double x, y, c, s;           // its middle, and which way its length points
    double halfLong, halfWide;
    double top, slope;           // height in the middle, and rise per metre along it
    Surface surface;

    bool covers(double px, double py) const {
        const double dx = px - x, dy = py - y;
        return std::fabs(dx * c + dy * s) < halfLong && std::fabs(dy * c - dx * s) < halfWide;
    }
    double at(double px, double py) const { return top + slope * ((px - x) * c + (py - y) * s); }
};

// Kept free of trees.
struct Opening { double x, y, r; };

}  // namespace board
