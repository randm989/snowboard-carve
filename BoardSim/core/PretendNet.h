// A bad connection to test riding with friends on, without one. Packets are late by a different amount
// each time, come out of order and go missing. The reliable kind is sent again until it gets there and is
// handed over in order, as Unreal's reliable RPCs are. Standard C++17.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

namespace board {

struct Weather {
    const char* name;
    double delay;   // s one way
    double jitter;  // s more, for the unlucky ones
    double loss;    // share that never arrives
    double spike;   // chance that a packet starts a stall
    double stall;   // s that one lasts
    double twice = 0;  // chance that a packet comes a second time
    double wide = 0;   // bytes a second that fit through; more has to wait, and is lost after half a second. 0 for plenty
};
inline constexpr Weather weathers[] = {
    {"same house", 0.004, 0.004, 0, 0, 0},
    {"good", 0.035, 0.015, 0.005, 0, 0},
    {"usual wifi", 0.06, 0.05, 0.02, 0.002, 0.15},
    {"bad", 0.12, 0.12, 0.10, 0.006, 0.3},
};

// One direction between two machines.
class PretendNet {
public:
    using Bytes = std::vector<uint8_t>;
    Weather weather;
    long sent = 0, lost = 0, bytes = 0;

    explicit PretendNet(const Weather& w, uint32_t seed = 1) : weather(w), luck_(seed * 7919u + 13u) {}

    void send(const Bytes& b, double now) { fly({false, 0, b}, now); }
    void sendSurely(const Bytes& b, double now) { unheard_[next_] = {b, now}; fly({true, next_++, b}, now); }

    // What has arrived by now.
    std::vector<Bytes> arrived(double now) {
        std::vector<Bytes> out;
        while (!air_.empty() && air_.begin()->first <= now) {
            Packet p = std::move(air_.begin()->second);
            air_.erase(air_.begin());
            if (!p.sure) { out.push_back(std::move(p.bytes)); continue; }
            // The answer takes as long to get back, and can be lost as well.
            if (random() >= weather.loss) heard_.emplace(now + weather.delay, p.number);
            if (p.number >= wanted_) early_[p.number] = std::move(p.bytes);
            for (auto e = early_.find(wanted_); e != early_.end(); e = early_.find(++wanted_)) { out.push_back(std::move(e->second)); early_.erase(e); }
        }
        while (!heard_.empty() && heard_.begin()->first <= now) { unheard_.erase(heard_.begin()->second); heard_.erase(heard_.begin()); }
        for (auto& u : unheard_) if (now - u.second.when > 0.1 + 3 * weather.delay) { u.second.when = now; fly({true, u.first, u.second.bytes}, now); }
        return out;
    }
    bool quiet() const { return air_.empty() && unheard_.empty(); }

private:
    struct Packet { bool sure; uint32_t number; Bytes bytes; };
    struct Waiting { Bytes bytes; double when; };
    std::multimap<double, Packet> air_;
    std::multimap<double, uint32_t> heard_;
    std::map<uint32_t, Waiting> unheard_;
    std::map<uint32_t, Bytes> early_;
    uint32_t next_ = 0, wanted_ = 0, luck_;
    double stalled_ = 0, through_ = 0;

    double random() { luck_ = luck_ * 1664525u + 1013904223u; return double(luck_ >> 8) / 16777216.0; }
    void fly(Packet p, double now) {
        ++sent;
        bytes += long(p.bytes.size());
        if (random() < weather.spike) stalled_ = now + weather.stall;
        if (random() < weather.loss) { ++lost; return; }
        if (weather.twice > 0 && random() < weather.twice) air_.emplace(now + weather.delay + 4 * weather.jitter * random(), p);
        if (weather.wide > 0) {
            if (through_ > now + 0.5) { ++lost; return; }
            now = through_ = std::max(now, through_) + double(p.bytes.size() + 28) / weather.wide;
        }
        const double r = random();
        air_.emplace(std::max(now, stalled_) + weather.delay + weather.jitter * r * r, std::move(p));
    }
};

}  // namespace board
