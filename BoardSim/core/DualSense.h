// The reports of the PS5 and PS4 controllers on a cable and over Bluetooth, as plain bytes. Standard C++17, no engine or Windows
// dependency; whoever opens the device moves the bytes. Over Bluetooth the same bytes have others around them, and a checksum.
#pragma once
#include "TriggerFeel.h"
#include <cstdint>
#include <cstring>

namespace dualsense {

inline constexpr uint16_t vendor = 0x054C, products[] = {0x0CE6, 0x0DF2};  // standard, Edge
inline constexpr uint16_t olderProducts[] = {0x05C4, 0x09CC};              // the PS4 controller, first and second make
inline constexpr int inputSize = 64, outputSize = 48, olderOutputSize = 32; // report id included
inline constexpr int wirelessSize = 78;  // both ways, for both

enum Button : uint32_t { Up = 0x01, Right = 0x02, Down = 0x04, Left = 0x08, Square = 0x10, Cross = 0x20, Circle = 0x40, Triangle = 0x80, L1 = 0x100, R1 = 0x200, ZL = 0x400, ZR = 0x800, Create = 0x1000, Options = 0x2000 };

struct Pad {
    double leftX = 0, leftY = 0, rightX = 0, rightY = 0;  // -1..1, right and down are positive
    double l2 = 0, r2 = 0;                                // 0..1
    uint32_t buttons = 0;
    bool clicks = false;                                  // its triggers only click: l2 and r2 stay 0, and ZL and ZR say so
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

// What is checked at the end of every wireless report. `seed` stands for which way it goes: 0xA1 in, 0xA2 out.
inline uint32_t checksum(uint8_t seed, const uint8_t* bytes, int size) {
    uint32_t crc = 0xFFFFFFFFu;
    const auto add = [&](uint8_t b) { crc ^= b; for (int i = 0; i < 8; ++i) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0u); };
    add(seed);
    for (int i = 0; i < size; ++i) add(bytes[i]);
    return ~crc;
}

// Over Bluetooth. Until it is asked for more (see askMore), a controller sends short reports, without half of what it knows.
// `full` says that this was not one of those.
inline constexpr uint8_t askMore = 0x05;  // the feature report whose reading makes it send full ones
inline bool readWireless(const uint8_t* report, int size, Pad& pad, bool older, bool& full) {
    full = false;
    if (size >= 10 && report[0] == 0x01) {  // short, and both makes order it as the PS4 one does
        uint8_t as[inputSize] = {};
        std::memcpy(as, report, 10);
        return read(as, inputSize, pad, true);
    }
    const int skip = older ? 2 : 1;
    if (size < wirelessSize || report[0] != (older ? 0x11 : 0x31)) return false;
    const uint8_t* const end = report + wirelessSize - 4;
    if (checksum(0xA1, report, wirelessSize - 4) != (uint32_t(end[0]) | uint32_t(end[1]) << 8 | uint32_t(end[2]) << 16 | uint32_t(end[3]) << 24)) return false;
    uint8_t as[inputSize];
    std::memcpy(as, report + skip, inputSize);
    as[0] = 0x01;
    full = true;
    return read(as, inputSize, pad, older);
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

// The row of lights under the touchpad shows whose it is, 1 or 2. Call it after write().
inline void number(int player, uint8_t* report) {
    report[2] |= 0x10;
    report[44] = player == 2 ? 0x0A : 0x04;
}

// Makes what write() or writeOlder() gave into a wireless report of wirelessSize bytes. `count` goes up with each.
inline void wrap(const uint8_t* report, bool older, unsigned count, uint8_t* out) {
    std::memset(out, 0, wirelessSize);
    if (older) {
        out[0] = 0x11;
        out[1] = 0xC0;  // it has controls in it, and a checksum
        std::memcpy(out + 3, report + 1, 10);
    } else {
        out[0] = 0x31;
        out[1] = uint8_t((count & 15) << 4);
        out[2] = 0x10;
        std::memcpy(out + 3, report + 1, outputSize - 1);
    }
    const uint32_t sum = checksum(0xA2, out, wirelessSize - 4);
    for (int i = 0; i < 4; ++i) out[wirelessSize - 4 + i] = uint8_t(sum >> (8 * i));
}

}  // namespace dualsense
