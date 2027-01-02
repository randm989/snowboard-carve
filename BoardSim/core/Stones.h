#pragma once
#include <cmath>
#include <cstdint>
#include <unordered_set>

namespace board {

// Where rock or wood shows through the snow, by small squares. The ride knows a rock only by the face that the board can't hold on,
// but a boulder is drawn well out on both sides of that. Scenery fills it from what it draws.
struct Stones {
    static constexpr double cell = 0.12;  // m
    std::unordered_set<uint64_t> spots;
    static uint64_t key(double x, double y) { return uint64_t(uint32_t(int(std::floor(x / cell)))) << 32 | uint32_t(int(std::floor(y / cell))); }
    bool at(double x, double y) const { return spots.count(key(x, y)) > 0; }
};

}  // namespace board
