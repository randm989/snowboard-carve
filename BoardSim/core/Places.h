// What makes up the places to find on the open mountain. MountainPlaces.h lays them out, Mountain.h
// holds them, and Scenery.h has their shapes.
#pragma once
#include "BoardSim.h"
#include <string>

namespace board {

// A spot worth finding, or the entrance of a line through the trees. A place is found on coming within
// `near` metres, a line on meeting it anywhere.
struct Place {
    enum Kind { Line, Clearing, Rocks, Trees, Ice, Hut, View, Gully, Oddity };
    std::string name;
    double x, y, near;
    double z = 0;       // of the middle of what there is to see
    double radius = 0;  // how big it looks, m
    double pull = 0;    // how interesting it is, 0 to 1
    Kind kind = Oddity;
    int trail = -1;     // the line's number, for a Line
    bool found = false;
};

// What the mountain is like around a spot.
struct Terrain {
    double groomed = 0;  // 0 to 1
    double pitch = 0;    // metres down per metre
    double trees = 0;    // trunks per 100 square metres
    double hard = 0;     // 0 is for beginners, 1 for experts
    double crowd = 0;    // how busy it should be: 0 is empty, 1 a groomed run by the lift
    int trail = -1;      // the run or line this is on, if any
};

// Gentle ground away from every run and line, with no tree within `room` metres.
struct Quiet { double x, y, z, room; };

// Something standing there. Turned by yaw from downhill toward the right, then its front raised by tilt.
struct Thing {
    enum Kind { RockLow, RockTall, RockSplit, Tower, OldChair, Hut, Log, Bench, Cairn, Mitten, Fox, Door, Snowman, Skis, Goal, Plane, Rib, Skull, Igloo, Flags, Lookout, Bell, Stump, Hollow, Boat, Piano, Signpost, OutLeft, OutRight, MapBoard, Clock, StoneMan, BigBoard, Mast, BlankSign, Own, KindCount = Own + 40 };  // from Own on, ten for each of the areas in Areas.h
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

// A roof that can be ridden under, for the sound of it. `yaw` is the way through.
struct Shed { double x, y, z, yaw, halfLong, halfWide, high; };

// Kept free of trees.
struct Opening { double x, y, r; };

}  // namespace board
