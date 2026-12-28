// The USB reports of the PS5 and PS4 controllers, as plain bytes. Standard C++17, no engine or Windows
// dependency; whoever opens the device moves the bytes. Bluetooth uses other reports.
#pragma once
#include "TriggerFeel.h"
#include <cstdint>
#include <cstring>

namespace dualsense {

inline constexpr uint16_t vendor = 0x054C, products[] = {0x0CE6, 0x0DF2};  // standard, Edge
inline constexpr uint16_t olderProducts[] = {0x05C4, 0x09CC};              // the PS4 controller, first and second make
inline constexpr int inputSize = 64, outputSize = 48, olderOutputSize = 32; // report id included

enum Button : uint32_t { Up = 0x01, Right = 0x02, Down = 0x04, Left = 0x08, Square = 0x10, Cross = 0x20, Circle = 0x40, Triangle = 0x80, L1 = 0x100, R1 = 0x200, Create = 0x1000, Options = 0x2000 };

struct Pad {
    double leftX = 0, leftY = 0, rightX = 0, rightY = 0;  // -1..1, right and down are positive
    double l2 = 0, r2 = 0;                                // 0..1
    uint32_t buttons = 0;
};

// older: a PS4 controller, which sends the same in another order.
inline bool read(const uint8_t* report, int size, Pad& pad, bool older = false) {
    if (size < inputSize || report[0] != 0x01) return false;
    const auto stick = [](uint8_t v) { return std::max(-1.0, (v - 128) / 127.0); };
    pad.leftX = stick(report[1]);
    pad.leftY = stick(report[2]);
    pad.rightX = stick(report[3]);
    pad.rightY = stick(report[4]);
    const uint8_t* const pull = report + (older ? 8 : 5);
    const uint8_t* const pressed = report + (older ? 5 : 8);
    pad.l2 = pull[0] / 255.0;
    pad.r2 = pull[1] / 255.0;
    // The D-pad comes as a direction, clockwise from up, with 8 for none.
    constexpr uint32_t ways[] = {Up, Up | Right, Right, Right | Down, Down, Down | Left, Left, Left | Up};
    const int way = pressed[0] & 0x0F;
    pad.buttons = (pressed[0] & 0xF0u) | (way < 8 ? ways[way] : 0u) | (pressed[1] & 0x33u) << 8;
    return true;
}

// One trigger's 11 bytes: a mode, a mask of the ten zones along the pull that are active, then
// three bits of strength for each zone. The same strength all the way, except for a wall.
inline void pack(const board::TriggerForce& force, uint8_t* out) {
    std::memset(out, 0, 11);
    out[0] = 0x05;  // off
    const int level = std::min(8, int(force.strength * 8 + 0.5));
    if (force.kind == board::TriggerForce::Slack || level < 1) return;
    const bool chatter = force.kind == board::TriggerForce::Chatter;
    out[0] = chatter ? 0x26 : 0x21;
    uint32_t zones = 0, active = 0;
    for (int zone = 0; zone < board::TriggerForce::zones; ++zone) {
        const int here = force.kind == board::TriggerForce::Wall ? std::min(8, int(force.strength * force.along[zone] * 8 + 0.5)) : level;
        if (here < 1) continue;
        active |= 1u << zone;
        zones |= uint32_t(here - 1) << (3 * zone);
    }
    out[1] = uint8_t(active);
    out[2] = uint8_t(active >> 8);
    for (int i = 0; i < 4; ++i) out[3 + i] = uint8_t(zones >> (8 * i));
    if (chatter) out[9] = uint8_t(std::min(255.0, std::max(1.0, force.hertz)));
}

// heavy and light are the two rumble motors, 0..1.
inline void write(const board::TriggerForce& left, const board::TriggerForce& right, double heavy, double light, uint8_t* report) {
    std::memset(report, 0, outputSize);
    report[0] = 0x02;
    report[1] = 0x0F;  // rumble, and both triggers
    report[3] = uint8_t(std::min(1.0, std::max(0.0, light)) * 255);
    report[4] = uint8_t(std::min(1.0, std::max(0.0, heavy)) * 255);
    pack(right, report + 11);
    pack(left, report + 22);
}

// A PS4 controller has the two motors, but no push in its triggers. Writes olderOutputSize bytes.
inline void writeOlder(double heavy, double light, uint8_t* report) {
    std::memset(report, 0, olderOutputSize);
    report[0] = 0x05;
    report[1] = 0x01;  // rumble only, so its light stays as it is
    report[4] = uint8_t(std::min(1.0, std::max(0.0, light)) * 255);
    report[5] = uint8_t(std::min(1.0, std::max(0.0, heavy)) * 255);
}

}  // namespace dualsense
