// Music: which tune plays, and how loud, shared by the browser page and Unreal. It outlives a run: a fall, a restart
// or a new level never cuts a tune off. It gives way to the board's warnings (SoundFeel.h), gently, so that it doesn't
// pump. Sound/Music/make_music.py writes the tunes. Standard C++17, no engine or audio dependency.
#pragma once
#include "Daylight.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace board {

class Music {
public:
    enum Tune { FirstChair, DuskLaps, NightGroomer, DeepPowder, LastLight, TuneCount };
    struct Piece {
        const char* file;
        double seconds;
        double often;  // against the others
    };
    static const Piece& piece(int tune) {
        static const Piece all[TuneCount] = {{"first_chair", 150, 1}, {"dusk_laps", 160, 3}, {"night_groomer", 167, 3}, {"deep_powder", 153, 1}, {"last_light", 150, 1}};
        return all[tune];
    }
    // How loud a tune is at 1, against the board's sounds: at the usual setting a held edge is about 9 dB over it.
    static constexpr double gain = 0.55;

    int tune = -1;     // which one plays, or -1 for none
    int serial = 0;    // goes up with each one: play it from its start
    double level = 0;  // 0 to 1

    // Once a frame. `wanted` is the player's setting, 0 to 1. While `wait` is set, as during the opening film, nothing begins.
    void update(const Daylight& day, double speed, double warning, double wanted, bool menu, bool wait, double dt) {
        if (dt <= 0) return;
        pace_ += (speed - pace_) * (1 - std::exp(-dt / 20));
        if (tune < 0) {
            if (wanted <= 0 || wait || (rest_ -= dt) > 0) return;
            tune = next(day);
            ++serial;
            at_ = loud_ = 0;
        }
        at_ += dt;
        const double left = piece(tune).seconds - at_;
        const double room = menu ? 1 : 1 - 0.65 * std::clamp((warning - 0.1) / 0.4, 0.0, 1.0);
        room_ += (room - room_) * (1 - std::exp(-dt / (room < room_ ? 0.12 : 1.8)));
        loud_ += (wanted - loud_) * (1 - std::exp(-dt / 0.15));
        level = loud_ * room_ * std::clamp(left / 4, 0.0, 1.0);
        if (left > 0 && (wanted > 0 || level > 0.002)) return;
        tune = -1;
        level = 0;
        rest_ = left > 0 ? 1 : 10 + 15 * random();  // a while with only the mountain; at once if it was turned off and on
    }

private:
    double at_ = 0, rest_ = 1.5, room_ = 1, loud_ = 0, pace_ = 0;
    int last_ = -1;
    uint32_t seed_ = 71;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }

    // The favourites come round most. The hour, the snow and the speed of the last minute tip it, and none plays twice running.
    int next(const Daylight& day) {
        if (last_ < 0) return last_ = DuskLaps;
        double share[TuneCount], sum = 0;
        for (int i = 0; i < TuneCount; ++i) share[i] = i == last_ ? 0 : piece(i).often;
        if (day.elevation < 12) share[DuskLaps] *= 2, share[LastLight] *= 2;
        if (day.snowfall > 0.5) share[DeepPowder] *= 2;
        if (pace_ > 11) share[NightGroomer] *= 2;
        for (double s : share) sum += s;
        double pick = random() * sum;
        int found = last_ == DuskLaps ? NightGroomer : DuskLaps;
        for (int i = 0; i < TuneCount; ++i) if (share[i] > 0 && (pick -= share[i]) < 0) { found = i; break; }
        return last_ = found;
    }
};

}  // namespace board
