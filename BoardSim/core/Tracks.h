// The player's own marks on the open mountain. A ride is noted while it happens and pressed into the
// snow once it is over, so the ground never changes under a rider. The marks can be saved and are kept
// apart from the mountain's own file, so they still fit when that one is made again.
#pragma once
#include "Mountain.h"
#include <map>
#include <set>

namespace board {

class Tracks {
public:
    std::vector<int64_t> touched;  // tiles changed so far, for whoever draws them. The drawer empties it.
    int weight = 4;  // the player counts as this many riders, so a few runs make a line worth following

    // Call after every step of a ride on the mountain.
    void note(const State& s) {
        moved_ += std::hypot(s.pos.x - lastX_, s.pos.y - lastY_);
        lastX_ = s.pos.x;
        lastY_ = s.pos.y;
        if (moved_ < 0.4) return;
        Pass p;
        if (moved_ < 3 && Wear::touches(s, moved_, p)) ride_.push_back(p);  // further means the rider was put somewhere else
        moved_ = 0;
    }
    const std::vector<Pass>& ride() const { return ride_; }
    void forget() { ride_.clear(); moved_ = 0; }

    // Presses the noted ride into the snow and forgets it. Says whether anything changed. Nothing else
    // may be reading the mountain meanwhile.
    bool press(Mountain& m) {
        const bool any = press(m, ride_);
        ride_.clear();
        moved_ = 0;
        return any;
    }
    // Anyone's ride. Riders who share a mountain get the same snow by pressing the same rides in the same order.
    bool press(Mountain& m, const std::vector<Pass>& ride) {
        std::vector<Pass> soft;  // groomed runs are smoothed again every night
        std::set<int64_t> near;
        for (const Pass& p : ride) {
            if (m.groomed(p.x, p.y) > 0.5) continue;
            soft.push_back(p);
            const int tx = Wear::tileOf(p.x), ty = Wear::tileOf(p.y);
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) near.insert(Wear::key(tx + i, ty + j));
        }
        if (soft.empty()) return false;
        std::vector<int64_t> pressed(near.begin(), near.end());
        for (int64_t key : pressed) {  // slumping snow can reach one tile further
            const int tx = int(key >> 32), ty = int(int32_t(key & 0xffffffff));
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) remember(m, Wear::key(tx + i, ty + j));
        }
        touched.insert(touched.end(), pressed.begin(), pressed.end());
        for (int n = 0; n < weight; ++n) for (const Pass& p : soft) m.wear.press(p);
        m.wear.slump(1, pressed);
        return true;
    }

    // Tiles that hold marks, for whoever draws them.
    std::vector<int64_t> changed() const { std::vector<int64_t> all; for (const auto& b : before_) all.push_back(b.first); return all; }

    // What the player changed, tile by tile. Two bytes a cell, as in Wear::save.
    std::vector<uint8_t> save(const Mountain& m) const {
        std::vector<uint8_t> tiles;
        uint32_t count = 0;
        for (const auto& b : before_) {
            const Wear::Tile* now = m.wear.tile(b.first);
            if (!now) continue;
            std::vector<uint8_t> cells;
            bool any = false;
            for (size_t i = 0; i < now->height.size(); ++i) cells.push_back(small((now->height[i] - b.second.height[i]) / 0.004f, any));
            for (size_t i = 0; i < now->packed.size(); ++i) cells.push_back(small((now->packed[i] - b.second.packed[i]) * 127, any));
            if (!any) continue;
            ++count;
            Wear::put32(tiles, uint32_t(uint64_t(b.first) >> 32));
            Wear::put32(tiles, uint32_t(b.first & 0xffffffff));
            tiles.insert(tiles.end(), cells.begin(), cells.end());
        }
        std::vector<uint8_t> out = {'T', 'R', 'K', '1'};
        Wear::put32(out, count);
        out.insert(out.end(), tiles.begin(), tiles.end());
        return out;
    }
    // The tiles that save() wrote, without laying them down.
    static std::vector<int64_t> tilesIn(const uint8_t* data, size_t size) {
        std::vector<int64_t> all;
        const size_t each = 8 + 2 * Wear::side * Wear::side;
        for (size_t i = 8; i + each <= size; i += each) {
            const uint8_t* at = data + i;
            uint32_t hi = 0, lo = 0;
            Wear::get32(at, data + size, hi);
            Wear::get32(at, data + size, lo);
            all.push_back(int64_t(uint64_t(hi) << 32 | lo));
        }
        return all;
    }
    // Lays saved marks on a mountain that has just been loaded.
    bool load(Mountain& m, const uint8_t* data, size_t size) {
        const uint8_t *at = data, *end = data + size;
        uint32_t count = 0;
        if (size < 8 || std::memcmp(at, "TRK1", 4) != 0) return false;
        at += 4;
        Wear::get32(at, end, count);
        if (size_t(end - at) != size_t(count) * (8 + 2 * Wear::side * Wear::side)) return false;
        for (uint32_t n = 0; n < count; ++n) {
            uint32_t hi = 0, lo = 0;
            Wear::get32(at, end, hi);
            Wear::get32(at, end, lo);
            const int64_t key = int64_t(uint64_t(hi) << 32 | lo);
            remember(m, key);
            Wear::Tile& t = m.wear.tile(key);
            for (float& h : t.height) h = std::max(float(-m.wear.tune.deepest), std::min(float(m.wear.tune.highest), h + float(int8_t(*at++)) * 0.004f));
            for (float& p : t.packed) p = std::max(0.0f, std::min(1.0f, p + float(int8_t(*at++)) / 127.0f));
        }
        return true;
    }
    // Back to the mountain as it was.
    void clear(Mountain& m) {
        for (const auto& b : before_) {
            m.wear.tile(b.first) = b.second;
            touched.push_back(b.first);
        }
        before_.clear();
        ride_.clear();
    }

private:
    std::vector<Pass> ride_;
    std::map<int64_t, Wear::Tile> before_;  // every tile the player may have changed, as it was
    double moved_ = 0, lastX_ = 0, lastY_ = 0;

    void remember(const Mountain& m, int64_t key) {
        if (before_.count(key)) return;
        const Wear::Tile* t = m.wear.tile(key);
        before_[key] = t ? *t : Wear::Tile{};
    }
    static uint8_t small(float v, bool& any) {
        const int8_t n = int8_t(std::lround(std::max(-127.0f, std::min(127.0f, v))));
        any = any || n != 0;
        return uint8_t(n);
    }
};

}  // namespace board
