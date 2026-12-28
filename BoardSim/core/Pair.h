// Two riders on one computer. Each half of the screen is a whole copy of the game, so each has its own ride,
// camera, menus and clock, and the two work on different cores. The second one joins the first as a friend from
// another machine would (Together.h), only through memory that both can see instead of a network.
//
// The first copy makes the Pair, starts the second one, and both keep telling each other through it how they
// stand. Whoever hosts gives Together a Junction, which has the partner and the far friends behind one Link; when
// the first is a guest of somebody far off, the Junction carries the partner's packets there too. Standard C++17.
#pragma once
#include "Ears.h"
#include "Wire.h"
#include <atomic>
#include <cstring>
#include <new>

namespace board {

// Lies in the shared memory, so it is plain numbers only. Fresh memory is all zeros.
struct Pair {
    static constexpr uint32_t mark = 0x48500002;           // raise it when anything here changes
    static constexpr uint64_t partner = uint64_t(1) << 63; // the address of the other half
    static constexpr uint32_t room = 1u << 20;             // bytes on their way to one half
    enum Device : int32_t { Nothing = -2, Keys = -1 };     // or a controller, counted from 0

    // One writes and the other reads, so nobody has to wait. What finds no room is lost, like on a network.
    struct Way {
        std::atomic<uint32_t> in, out;  // bytes ever written and read; they roll over together
        uint8_t bytes[room];

        bool put(const Bytes& b) {
            const uint32_t at = in.load(std::memory_order_relaxed), size = uint32_t(b.size());
            if (size == 0 || size + 4 > room - (at - out.load(std::memory_order_acquire))) return false;
            uint8_t head[4];
            for (int i = 0; i < 4; ++i) head[i] = uint8_t(size >> (8 * i));
            write(at, head, 4);
            write(at + 4, b.data(), size);
            in.store(at + 4 + size, std::memory_order_release);
            return true;
        }
        bool take(Bytes& b) {
            const uint32_t at = out.load(std::memory_order_relaxed), there = in.load(std::memory_order_acquire) - at;
            if (there < 4) return false;
            uint8_t head[4];
            read(at, head, 4);
            const uint32_t size = uint32_t(head[0]) | uint32_t(head[1]) << 8 | uint32_t(head[2]) << 16 | uint32_t(head[3]) << 24;
            if (size > there - 4) { out.store(at + there, std::memory_order_release); return false; }  // makes no sense, so start afresh
            b.resize(size);
            read(at + 4, b.data(), size);
            out.store(at + 4 + size, std::memory_order_release);
            return true;
        }

    private:
        void write(uint32_t at, const uint8_t* from, uint32_t n) {
            const uint32_t start = at % room, first = std::min(n, room - start);
            std::memcpy(bytes + start, from, first);
            std::memcpy(bytes, from + first, n - first);
        }
        void read(uint32_t at, uint8_t* to, uint32_t n) const {
            const uint32_t start = at % room, first = std::min(n, room - start);
            std::memcpy(to, bytes + start, first);
            std::memcpy(to + first, bytes, n - first);
        }
    };
    struct Half {
        std::atomic<uint64_t> window;  // its number in Windows, once there is one
        std::atomic<uint32_t> ready;   // its picture can be seen
        std::atomic<int32_t> device;   // what steers it
    };

    std::atomic<uint32_t> made;
    Way ways[2];                       // to the first half, and to the second
    Half halves[2];
    std::atomic<int32_t> x, y, wide, tall;  // the piece of the screen that both share, in pixels
    std::atomic<uint32_t> stacked;     // one above the other, not side by side
    std::atomic<uint32_t> shown;       // the screen is split
    std::atomic<uint32_t> far;         // the first half is a guest of somebody far off, and so is the second
    std::atomic<uint32_t> swap;        // goes up when the second half wants the other controls
    std::atomic<uint32_t> over;        // either wants to end it
    std::atomic<uint32_t> whole;       // both only watch, so the first half has all of the screen
    Ears ears;

    void begin() { stacked = shown = far = swap = over = whole = 0; halves[0].device = halves[1].device = Nothing; made.store(mark, std::memory_order_release); }
    bool good() const { return made.load(std::memory_order_acquire) == mark; }

    struct Place { int x, y, wide, tall; };
    // Where a half goes. An odd pixel goes to the second, so that no line of the desktop shows between them.
    Place place(int half) const {
        const int w = wide, h = tall;
        if (whole && !half) return {x, y, w, h};
        if (stacked) return half ? Place{x, y + h / 2, w, h - h / 2} : Place{x, y, w, h / 2};
        return half ? Place{x + w / 2, y, w - w / 2, h} : Place{x, y, w / 2, h};
    }
    // Who gets what, by how many controllers there are (Josh, 2026-12-25). The first player always has one, as a keyboard
    // has too few keys for two. The second gets the other controller, or the keyboard when there is none. Only two
    // controllers can be swapped.
    static void share(int pads, bool swapped, int32_t& first, int32_t& second) {
        first = pads > 0 ? 0 : int32_t(Nothing);
        second = pads > 1 ? 1 : int32_t(Keys);
        if (swapped && pads > 1) std::swap(first, second);
    }
};

// The second half's way to the first.
class PairLink : public Link {
public:
    PairLink(Pair& pair, int half) : pair_(pair), half_(half) {}
    void send(uint64_t to, const Bytes& b) override { if (to == Pair::partner) pair_.ways[1 - half_].put(b); }
    bool receive(uint64_t& from, Bytes& b) override { from = Pair::partner; return pair_.ways[half_].take(b); }

private:
    Pair& pair_;
    int half_;
};

// Whatever goes far, and the partner beside it. On the far way, what is to or from somebody's partner has two bytes
// in front, because both halves of a screen share one address there. Such a partner's address has `second` set.
class Junction : public Link {
public:
    static constexpr uint64_t second = uint64_t(1) << 62;
    Link* far = nullptr;       // Steam or the home network, or neither
    PairLink* near_ = nullptr; // the partner, or nobody
    uint64_t through = 0;      // the far host whose guest the player is. The partner is a guest there too, then

    void send(uint64_t to, const Bytes& b) override {
        if (to == Pair::partner) { if (near_) near_->send(to, b); }
        else if (!far) return;
        else if (to & second) far->send(to & ~second, marked(b));
        else far->send(to, b);
    }
    bool receive(uint64_t& from, Bytes& b) override {
        while (near_ && near_->receive(from, b)) {
            if (!through || !far) return true;
            far->send(through, marked(b));
        }
        while (far && far->receive(from, b)) {
            if (b.size() < 2 || b[0] != 0x54 || b[1] != 0x43) return true;
            b.erase(b.begin(), b.begin() + 2);
            if (!through) { from |= second; return true; }
            if (from == through && near_) near_->send(Pair::partner, b);
        }
        return false;
    }
    void drop(uint64_t who) override { if (far && who != Pair::partner && !(who & second)) far->drop(who); }

private:
    static Bytes marked(const Bytes& b) { Bytes out = {0x54, 0x43}; out.insert(out.end(), b.begin(), b.end()); return out; }  // Together's own packets begin with 0x53
};

}  // namespace board
