// The shadows that never move, worked out once for a stretch of ground: hills, banks and trees.
// Shared by the browser page and Unreal, which read them from a texture for the price of one lookup.
#pragma once
#include "Daylight.h"
#include <functional>
#include <vector>

namespace board {

// Something that stands on the snow and throws a long shadow.
struct Caster {
    enum Shape { Tree, Post } shape;
    double x, y, height, radius;  // radius at the widest
    int seed;
};

class ShadeMap {
public:
    double x0 = 0, y0 = 0, cell = 0.25;  // the corner nearest the start, and the size of one cell, in metres
    int columns = 0, rows = 0;           // along x, and along y
    std::vector<unsigned char> light;    // 255 is full sun; row by row, x runs fastest

    // height(x, y) is the ground. The map covers x0..x1, y0..y1.
    void build(double x0, double x1, double y0, double y1, double cell, const Daylight& day,
               const std::function<double(double, double)>& height, const std::vector<Caster>& casters);
};

}  // namespace board
