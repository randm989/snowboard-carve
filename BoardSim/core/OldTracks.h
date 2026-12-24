// The lines the player rode before, for the open mountain. On the groomed runs they last until the snowcats come. Tracks.h presses a ride into the ground, which
// takes many rides to show. This keeps the look of the last few apart from it: each stays a clear line
// in the snow, a little fainter with every ride after it. It never changes the ground. Standard C++17.
#pragma once
#include "BoardSim.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

namespace board {

// A spot on the track of one board.
struct TrackMark {
    Vec3 pos;                  // middle of what the board pressed
    float nx = 0, ny = 0;      // slope of the ground, for the light
    float wide = 0, deep = 0;  // m
    float ink = 0;             // how dark, 0 to 1
    bool joined = false;       // to the mark before it: false after a jump, a fall or a new start
    bool laid = false;         // it is in the fine snow now
    float born = -1e8f;        // when, as Groomer::stamp. One from a file is older than anything
    bool wiped() const { return ink <= 0; }
};

class OldTracks {
public:
    static constexpr size_t kept = 8;      // rides
    static constexpr size_t shortest = 70;  // marks, about 30 m; less is not worth a place

    std::deque<std::vector<TrackMark>> rides;  // the newest is last
    bool changed = false;                      // since the owner of the file last saved

    // How much of a ride's track is left, 0 to 1.
    double left(size_t ride) const { return 0.9 * (1 - double(rides.size() - 1 - ride) / double(kept)); }

    // stays(x, y): whether a track lasts there.
    template <class Marks, class Stays> void add(const Marks& marks, const Stays& stays) {
        std::vector<TrackMark> ride;
        bool broken = true;
        for (const TrackMark& m : marks) {
            if (!stays(m.pos.x, m.pos.y)) { broken = true; continue; }
            ride.push_back(m);
            ride.back().joined = m.joined && !broken;
            ride.back().laid = false;
            broken = false;
        }
        if (ride.size() < shortest) return;
        rides.push_back(std::move(ride));
        if (rides.size() > kept) rides.pop_front();
        changed = true;
    }
    void clear() { changed = changed || !rides.empty(); rides.clear(); }
    void relay() { for (auto& r : rides) for (TrackMark& m : r) m.laid = false; }

    std::vector<uint8_t> save() const {
        size_t size = 8;
        for (const auto& r : rides) size += 4 + each * r.size();
        std::vector<uint8_t> out(size);  // written in place: it is saved at a restart, which must not take long
        uint8_t* at = out.data();
        std::memcpy(at, "OLD1", 4);
        at += 4;
        put(at, uint32_t(rides.size()));
        for (const auto& r : rides) {
            put(at, uint32_t(r.size()));
            for (const TrackMark& m : r) {
                put(at, float(m.pos.x)); put(at, float(m.pos.y)); put(at, float(m.pos.z));
                for (float v : {m.nx, m.ny}) *at++ = uint8_t(int8_t(std::max(-127.0f, std::min(127.0f, v * 100)) + (v < 0 ? -0.5f : 0.5f)));
                for (float v : {m.wide * 100, m.deep * 250, m.ink * 255}) *at++ = uint8_t(std::max(0.0f, std::min(255.0f, v)) + 0.5f);
                *at++ = m.joined;
            }
        }
        return out;
    }
    // Leaves everything as it was when the file is no good.
    bool load(const uint8_t* data, size_t size) {
        if (size < 8 || std::memcmp(data, "OLD1", 4) != 0) return false;
        const uint8_t *at = data + 4, *end = data + size;
        const uint32_t count = get<uint32_t>(at);
        std::deque<std::vector<TrackMark>> all;
        if (count > kept) return false;
        for (uint32_t i = 0; i < count; ++i) {
            if (end - at < 4) return false;
            const uint32_t marks = get<uint32_t>(at);
            if (size_t(end - at) / each < marks) return false;
            std::vector<TrackMark> ride(marks);
            for (TrackMark& m : ride) {
                m.pos.x = double(get<float>(at)); m.pos.y = double(get<float>(at)); m.pos.z = double(get<float>(at));
                if (!std::isfinite(m.pos.x) || !std::isfinite(m.pos.y) || !std::isfinite(m.pos.z)) return false;
                m.nx = float(int8_t(*at++)) / 100; m.ny = float(int8_t(*at++)) / 100;
                m.wide = float(*at++) / 100; m.deep = float(*at++) / 250; m.ink = float(*at++) / 255;
                m.joined = *at++ != 0;
            }
            all.push_back(std::move(ride));
        }
        if (at != end) return false;
        rides = std::move(all);
        return true;
    }

private:
    static constexpr size_t each = 18;  // bytes a mark takes in the file
    template <class T> static void put(uint8_t*& at, T v) { std::memcpy(at, &v, sizeof(T)); at += sizeof(T); }
    template <class T> static T get(const uint8_t*& at) { T v; std::memcpy(&v, at, sizeof(T)); at += sizeof(T); return v; }
};

// There is one mountain, so there is one set of these.
inline OldTracks& oldTracks() {
    static OldTracks all;
    return all;
}

}  // namespace board
