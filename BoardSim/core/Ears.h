// The two halves of a split screen play through the same speakers. What belongs to the mountain or to somebody else on it is
// played by one of them only: the half whose rider hears it louder. What a player's own board and body do both play
// themselves. Standard C++17, no engine dependency.
//
// How a host runs it, once a frame, in each half, with the Ears that lie in the Pair:
//     listener.hear(channel, how loud it is here);     for each channel
//     listener.ask(anybody speaks or wants to, m to the nearest of those who do);
//     listener.update(dt);
//     listener.gain(channel), 0 to 1, goes on top of the sound's own loudness; listener.owns(channel) is for sounds played once
//     listener.floor() says whose people may be heard talking. A line that isn't let in is dropped.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>

namespace board {

// Plain numbers in shared memory, all zeros at first.
struct Ears {
    enum Channel { Breeze, Pines, Lift, Quake, Hum, Wind, Rush, Others, Engines, ChannelCount };
    struct Side {
        std::atomic<float> loud[ChannelCount];
        std::atomic<float> away;
        std::atomic<uint32_t> asks;
    };
    Side sides[2];
    std::atomic<uint32_t> second;  // a bit for each channel that the second half plays
    std::atomic<uint32_t> floor;   // the half whose people talk: 1, 2, or 0 for neither
};

class Listener {
public:
    enum Floor { Wait, Mine, Theirs };

    // Without another half everything is played here.
    void share(Ears* ears, int half) {
        if (ears_ == ears) return;
        ears_ = ears;
        half_ = half;
        for (double& g : gains_) g = ears && half == 2 ? 0 : 1;
        waited_ = 0;
    }
    void hear(int channel, double loud) { if (ears_) ears_->sides[half_ - 1].loud[channel] = float(loud); }
    void ask(bool talks, double away) { if (ears_) { ears_->sides[half_ - 1].away = float(away); ears_->sides[half_ - 1].asks = talks ? 1 : 0; } }
    void update(double dt) {
        if (ears_ && half_ == 1) decide(dt);
        for (int i = 0; i < Ears::ChannelCount; ++i) {
            const double to = owns(i) ? 1 : 0;
            gains_[i] += std::max(-dt / fade, std::min(dt / fade, to - gains_[i]));
        }
    }
    bool owns(int channel) const { return !ears_ || (((ears_->second >> channel) & 1) != 0) == (half_ == 2); }
    double gain(int channel) const { return gains_[channel]; }
    Floor floor() const {
        if (!ears_) return Mine;
        const uint32_t who = ears_->floor;
        return who == 0 ? Wait : who == uint32_t(half_) ? Mine : Theirs;
    }

private:
    static constexpr double fade = 0.15;   // s from one half to the other
    static constexpr double stays = 2;     // s that a sound stays with one of them, however they pass each other
    static constexpr double listens = 0.06;  // s that a voice waits for the other half to say that they hear it as well
    Ears* ears_ = nullptr;
    int half_ = 1;
    double gains_[Ears::ChannelCount] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
    double waited_ = 0;
    double kept_[Ears::ChannelCount] = {};  // s since each last changed sides

    // Only the first half does, so that they never disagree.
    void decide(double dt) {
        uint32_t second = ears_->second;
        for (int i = 0; i < Ears::ChannelCount; ++i) {
            const uint32_t bit = 1u << i, before = second & bit;
            if ((kept_[i] += dt) < stays) continue;
            const float mine = ears_->sides[0].loud[i], theirs = ears_->sides[1].loud[i];
            // Clearly louder, or it would go back and forth between two who ride side by side.
            if (second & bit) { if (mine > theirs * 1.2f + 0.01f || theirs <= 0) second &= ~bit; }
            else if (theirs > mine * 1.2f + 0.01f) second |= bit;
            if ((second & bit) != before) kept_[i] = 0;
        }
        ears_->second = second;
        const uint32_t who = ears_->floor;
        if (who && ears_->sides[who - 1].asks) return;  // nobody is cut off
        const bool first = ears_->sides[0].asks != 0, other = ears_->sides[1].asks != 0;
        waited_ = first || other ? waited_ + dt : 0;
        ears_->floor = first && other ? (ears_->sides[1].away < ears_->sides[0].away ? 2 : 1) : waited_ < listens ? 0 : first ? 1 : other ? 2 : 0;
        if (ears_->floor) waited_ = 0;
    }
};

}  // namespace board
