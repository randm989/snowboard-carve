// Two people who play a mission together, each in their own copy of the game (Missions::duo): what the copies tell each other
// about its scenes, so that both see one from start to end and neither can skip it for the other. On a split screen the talk
// over the ride is shared as well, one box for both. Standard C++17, no engine dependency.
//
// GameUi fills in `mine` and reads `theirs`. How a host carries it, once a frame before GameUi::update:
//     ui.duet.on = missions.duo;
//     send ui.duet.packed() after the mission's own bytes, and give what came to ui.duet.hear()
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace board {

struct Duet {
    struct Word {
        int scene = 0;       // that has their screen: its place in scenes().all, from 1, or 0
        int line = 0;        // they are done with this many of its beats
        int read = 0;        // and want the words of this one all at once, counted the same
        int talk = 0;        // what is said over their ride and was started by them, as `scene`
        int foot = 0;        // how high the box with it has to stand to clear what is below it, in fours of a 720-high picture
        bool holds = false;  // they hold the button that skips
        bool skips = false;  // both have held it for long enough
        bool alone = false;  // they gave up waiting for the other one, and go through this scene by themselves
        bool idle = false;   // nothing for them to do: a scene, the chair, or somebody else has their board
        bool rides = false;  // no menu covers their ride
        bool same = false;   // the teacher's words from the other half are for them too
    };
    static constexpr size_t size = 8;
    static constexpr double patience = 15;  // s that a scene waits for the other one to come
    static constexpr double holdFor = 0.6;  // s

    bool on = false;
    Word mine, theirs;

    std::vector<uint8_t> packed() const {
        const Word& w = mine;
        return {uint8_t(w.scene & 255), uint8_t(w.scene >> 8), uint8_t(std::min(w.line, 255)), uint8_t(std::min(w.read, 255)), uint8_t(w.talk & 255), uint8_t(w.talk >> 8), uint8_t(w.foot),
                uint8_t(int(w.holds) + 2 * int(w.skips) + 4 * int(w.alone) + 8 * int(w.idle) + 16 * int(w.rides) + 32 * int(w.same))};
    }
    void hear(const std::vector<uint8_t>& b) {
        if (b.size() != size) { theirs = {}; return; }
        const auto bit = [&](int i) { return (b[7] >> i & 1) != 0; };
        theirs = {b[0] | b[1] << 8, b[2], b[3], b[4] | b[5] << 8, b[6], bit(0), bit(1), bit(2), bit(3), bit(4), bit(5)};
    }
};

}  // namespace board
