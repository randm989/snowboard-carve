// The Switch Pro controller, on a cable and over Bluetooth, as plain bytes. Standard C++17, no engine or Windows
// dependency; whoever opens the device moves the bytes. It has to be asked for its reports first, and for how its sticks
// were measured at the factory. Its triggers only click, which Pad::clicks says.
//
// The buttons go by where they are, not by their letters: what is B here is Cross, as both are the lowest one.
#pragma once
#include "DualSense.h"
#include <cmath>

namespace switchpad {

inline constexpr uint16_t vendor = 0x057E, product = 0x2009;
inline constexpr int reportSize = 64;  // on a cable. Bluetooth uses the first 49

class Talk {
public:
    explicit Talk(bool wireless) : wireless_(wireless) {}

    // Something it sent. True if that has the sticks and buttons in it.
    bool read(const uint8_t* r, int size, dualsense::Pad& pad) {
        if (size > 0 && r[0] == 0x3F) { if (step_ > lastStep) step_ = modeStep; return false; }  // it has forgotten what it was asked for
        if (size < 12 || (r[0] != 0x30 && r[0] != 0x21)) return false;
        if (r[0] == 0x21 && size >= 20 + 18 && r[14] == 0x10) learn(r + 15, r + 20);
        using namespace dualsense;
        const auto both = [](const uint8_t* b, int i) { return i ? b[1] >> 4 | b[2] << 4 : b[0] | (b[1] & 15) << 8; };
        pad.leftX = along(both(r + 6, 0), 0); pad.leftY = -along(both(r + 6, 1), 1);  // up is more there, and less here
        pad.rightX = along(both(r + 9, 0), 2); pad.rightY = -along(both(r + 9, 1), 3);
        pad.l2 = pad.r2 = 0;
        pad.clicks = true;
        struct Is { int at; uint8_t bit; uint32_t button; };
        static constexpr Is is[] = {{3, 0x01, Square}, {3, 0x02, Triangle}, {3, 0x04, Cross}, {3, 0x08, Circle}, {3, 0x40, R1}, {3, 0x80, ZR}, {4, 0x01, Create}, {4, 0x02, Options},
            {5, 0x01, Down}, {5, 0x02, Up}, {5, 0x04, Right}, {5, 0x08, Left}, {5, 0x40, L1}, {5, 0x80, ZL}};
        pad.buttons = 0;
        for (const Is& i : is) if (r[i.at] & i.bit) pad.buttons |= i.button;
        return true;
    }

    // What to send it now, reportSize bytes, if anything. Ask when the last one is on its way. `now` in seconds, heavy and light
    // are 0..1, player is 1 or 2.
    bool next(double now, double heavy, double light, int player, uint8_t* out) {
        if (player != player_) { player_ = player; if (step_ > lampStep) step_ = lampStep; }
        std::memset(out, 0, reportSize);
        if (step_ <= lastStep) {
            if (now - sent_ < 0.05) return false;
            sent_ = now;
            if (step_ < modeStep && wireless_) step_ = modeStep;
            if (step_ < modeStep) { static constexpr uint8_t hello[] = {2, 3, 2, 4}; out[0] = 0x80; out[1] = hello[step_++]; return true; }
            head(0x01, 0, 0, out);
            switch (step_) {
            case modeStep: out[10] = 0x03; out[11] = 0x30; break;      // full reports, all the time
            case modeStep + 1: ask(0x603D, 18, out); break;            // the sticks as the factory measured them
            case modeStep + 2: ask(0x8010, 22, out); break;            // and as the player did, if they have
            case lampStep: out[10] = 0x30; out[11] = player_ == 2 ? 0x03 : 0x01; break;
            default: out[10] = 0x48; out[11] = 1;                      // it may shake
            }
            ++step_;
            return true;
        }
        // It stops by itself soon after the last word, so it is told again while it should go on.
        const bool shakes = heavy > 0 || light > 0, same = heavy == heavy_ && light == light_;
        if (now - sent_ < (same ? shakes ? 0.05 : 1e9 : 0.015)) return false;
        sent_ = now; heavy_ = heavy; light_ = light;
        head(0x10, heavy, light, out);
        return true;
    }

private:
    static constexpr int modeStep = 4, lampStep = 7, lastStep = 8;
    bool wireless_;
    int step_ = 0, player_ = 1;
    unsigned count_ = 0;
    double sent_ = -1, heavy_ = 0, light_ = 0;
    struct Axis { int middle = 2048, below = 1450, above = 1450; } axes_[4];  // left across and up, right across and up
    bool own_[2] = {};  // measured by the player

    double along(int v, int axis) const {
        const Axis& a = axes_[axis];
        return std::max(-1.0, std::min(1.0, double(v - a.middle) / (v < a.middle ? a.below : a.above)));
    }
    static void ask(uint32_t at, uint8_t size, uint8_t* out) {
        out[10] = 0x10;
        for (int i = 0; i < 4; ++i) out[11 + i] = uint8_t(at >> (8 * i));
        out[15] = size;
    }
    void learn(const uint8_t* asked, const uint8_t* data) {
        const uint32_t at = asked[0] | asked[1] << 8;
        if (at == 0x603D) { if (!own_[0]) stick(0, data); if (!own_[1]) stick(1, data + 9); }
        if (at == 0x8010) for (int i = 0; i < 2; ++i) if (const uint8_t* mine = data + 11 * i; mine[0] == 0xB2 && mine[1] == 0xA1) own_[i] = stick(i, mine + 2);
    }
    // Nine bytes, six numbers. The left one begins with how far it goes up from the middle, the right one with the middle.
    bool stick(int which, const uint8_t* b) {
        int v[6];
        for (int i = 0; i < 3; ++i) { v[2 * i] = b[3 * i] | (b[3 * i + 1] & 15) << 8; v[2 * i + 1] = b[3 * i + 1] >> 4 | b[3 * i + 2] << 4; }
        const int above = which ? 4 : 0, middle = which ? 0 : 2, below = which ? 2 : 4;
        for (const int i : v) if (i == 0xFFF || i < 300) return false;  // never written
        for (int k = 0; k < 2; ++k) axes_[2 * which + k] = {v[middle + k], v[below + k], v[above + k]};
        return true;
    }
    // Every report begins with how both grips shake.
    void head(uint8_t id, double heavy, double light, uint8_t* out) {
        out[0] = id;
        out[1] = uint8_t(count_++ & 15);
        const auto steps = [](double a) { return a <= 0 ? 0 : std::min(100, int(a < 0.12 ? a / 0.12 * 16 : a < 0.23 ? std::log2(a * 17) * 16 : std::log2(a * 8.7) * 32)); };
        const int high = steps(light), low = steps(heavy);
        for (int side = 0; side < 2; ++side) {
            uint8_t* const o = out + 2 + 4 * side;
            o[0] = high ? 0x74 : 0x00;
            o[1] = uint8_t(high ? 2 * high : 0x01);
            o[2] = uint8_t((low ? 0x3D : 0x40) | (low & 1 ? 0x80 : 0));
            o[3] = uint8_t(0x40 + low / 2);
        }
    }
};

}  // namespace switchpad
