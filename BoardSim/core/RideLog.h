// RideLog: a whole ride, every step of it, so that it can be filmed later at any speed. A Moment (Replay.h) is made
// small, to be sent to friends; this keeps everything the pose, the snow and the camera read, at about 30 KB a second.
// The names of the numbers are in the file, so a ride from before a new one was added still plays. Standard C++17.
#pragma once
#include "BoardSim.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

namespace board {

class RideLog {
public:
    static constexpr int perSecond = 120;
    static constexpr double longest = 20 * 60;  // s, what comes after is not kept

    // What the ride began with.
    struct Start {
        double course = 0;       // its CourseId
        double steepness = 1;
        double goofy = 0, scarf = 0;
        double hours = -1;       // time of day, as in DayClock.h
        double liftClock = 0;    // s
        double alone = 0;        // nobody else was on the hill
    };
    Start start;

    void begin(const Start& from) { start = from; steps_.clear(); }
    // After each step. `ground` is how high the snow is there, which may have changed by the time it is played.
    void note(const State& s, const Input& in, double ground) {
        if (seconds() >= longest) return;
        steps_.emplace_back();
        Row& row = steps_.back();
        size_t i = 0;
        State copy = s;
        Input hands = in;
        each(copy, hands, ground, [&](const char*, auto& v) { row[i++] = float(double(v)); });
    }

    size_t size() const { return steps_.size(); }
    bool empty() const { return steps_.size() < 2; }
    double seconds() const { return steps_.empty() ? 0 : double(steps_.size() - 1) / perSecond; }

    struct Now { State s; Input in; double ground = 0; };
    // The ride at any time, between two steps too. Held at either end.
    Now at(double seconds) const {
        Now a;
        if (steps_.empty()) return a;
        const double t = std::max(0.0, std::min(this->seconds(), seconds)) * perSecond;
        const size_t i = std::min(size_t(t + 1e-6), steps_.size() - 1);
        a = whole(i);
        const double u = t - double(i);
        if (u < 1e-6 || i + 1 >= steps_.size()) return a;
        Now b = whole(i + 1);
        // Put somewhere else at once, or a step at which something starts: that begins with the step that says so.
        if (length(b.s.pos - a.s.pos) > 0.6) return a;
        const float *from = steps_[i].data(), *to = steps_[i + 1].data();
        size_t k = 0;
        each(a.s, a.in, a.ground, [&](const char*, auto& v) { blend(v, from[k], to[k], u); ++k; });
        a.s.heading = a.s.heading * (1 / std::max(1e-6, length(a.s.heading)));
        a.s.up = a.s.up * (1 / std::max(1e-6, length(a.s.up)));
        return a;
    }

    std::vector<uint8_t> save() const {
        std::string names;
        State s; Input in; double ground = 0;
        each(s, in, ground, [&](const char* name, auto&) { names += name; names += ' '; });
        std::string head = "RIDE1\n";
        Start from = start;
        eachStart(from, [&](const char* name, double& v) { head += std::string(name) + " " + std::to_string(v) + "\n"; });
        head += "steps " + std::to_string(steps_.size()) + "\nnumbers " + names + "\n";
        std::vector<uint8_t> out(head.begin(), head.end());
        const size_t at = out.size();
        out.resize(at + steps_.size() * sizeof(Row));
        for (size_t i = 0; i < steps_.size(); ++i) std::memcpy(out.data() + at + i * sizeof(Row), steps_[i].data(), sizeof(Row));
        return out;
    }
    bool load(const uint8_t* data, size_t size) {
        steps_.clear();
        start = {};
        size_t p = 0;
        const auto line = [&](std::string& to) {
            to.clear();
            while (p < size && data[p] != '\n') to += char(data[p++]);
            return p++ < size;
        };
        std::string text;
        if (!line(text) || text != "RIDE1") return false;
        size_t count = 0;
        std::vector<std::string> names;
        while (names.empty()) {
            if (!line(text)) return false;
            const size_t gap = text.find(' ');
            if (gap == std::string::npos) return false;
            const std::string name = text.substr(0, gap), rest = text.substr(gap + 1);
            if (name == "steps") count = size_t(std::strtoull(rest.c_str(), nullptr, 10));
            else if (name == "numbers") for (size_t a = 0, b; (b = rest.find(' ', a)) != std::string::npos; a = b + 1) names.push_back(rest.substr(a, b - a));
            else eachStart(start, [&](const char* known, double& v) { if (name == known) v = std::strtod(rest.c_str(), nullptr); });
            if (name == "numbers" && names.empty()) return false;
        }
        const size_t wide = names.size() * sizeof(float);
        if (count > size_t(longest * perSecond) + 2 || (size - p) / wide < count) return false;
        // Where each of our numbers stands in the file, if it is there.
        State s; Input in; double ground = 0;
        std::vector<int> from;
        Row rest{};
        size_t k = 0;
        each(s, in, ground, [&](const char* name, auto& v) {
            int found = -1;
            for (size_t i = 0; i < names.size(); ++i) if (names[i] == name) found = int(i);
            from.push_back(found);
            rest[k++] = float(double(v));
        });
        for (size_t i = 0; i < count; ++i) {
            steps_.push_back(rest);
            for (size_t n = 0; n < numbers; ++n) if (from[n] >= 0) std::memcpy(&steps_.back()[n], data + p + i * wide + size_t(from[n]) * sizeof(float), sizeof(float));
        }
        return true;
    }

    // Every number that is kept. A new one in State belongs here too; test_film.cpp notices when one is missing.
    template <class S, class I, class G, class F> static constexpr void each(S& s, I& in, G& ground, F use) {
        const auto way = [&](const char* x, const char* y, const char* z, auto& v) { use(x, v.x); use(y, v.y); use(z, v.z); };
        way("pos.x", "pos.y", "pos.z", s.pos);
        way("vel.x", "vel.y", "vel.z", s.vel);
        way("heading.x", "heading.y", "heading.z", s.heading);
        way("up.x", "up.y", "up.z", s.up);
        way("rolling.x", "rolling.y", "rolling.z", s.rolling);
        way("used.x", "used.y", "used.z", s.used);
        way("arms.x", "arms.y", "arms.z", s.arms);
        way("over.x", "over.y", "over.z", s.over);
        way("flip.x", "flip.y", "flip.z", s.flip);
        way("leant.x", "leant.y", "leant.z", s.leant);
        way("bow.x", "bow.y", "bow.z", s.bow);
        way("swung.x", "swung.y", "swung.z", s.swung);
        way("loose.x", "loose.y", "loose.z", s.loose);
#define ONE(name) use(#name, s.name);
        ONE(airborne) ONE(airTime) ONE(load) ONE(yawRate) ONE(edge) ONE(lean) ONE(leanRate) ONE(leanTarget) ONE(pitch) ONE(pitchRate) ONE(pitchTarget)
        ONE(feet) ONE(lifted) ONE(reared) ONE(stood) ONE(poised) ONE(arm) ONE(saving) ONE(press) ONE(upright) ONE(noseSink) ONE(tailSink) ONE(braced) ONE(low) ONE(sideUsual) ONE(coil) ONE(held) ONE(beat) ONE(stomp) ONE(missed) ONE(settled) ONE(touched) ONE(reach) ONE(tail) ONE(owed) ONE(worked) ONE(small) ONE(spring) ONE(wind) ONE(spin)
        ONE(spent) ONE(shifty) ONE(leanGoes) ONE(pitchGoes) ONE(feetGoes) ONE(twistGoes) ONE(shiftyGoes) ONE(twist) ONE(tuck) ONE(handLeft) ONE(handRight) ONE(handDown) ONE(flipped) ONE(hopped) ONE(spun) ONE(travel)
        { int fall = int(s.fall); use("fall", fall); s.fall = Fall(fall); }
        ONE(pushes) ONE(foot) ONE(strides) ONE(stalled) ONE(taken) ONE(rising) ONE(helped) ONE(grace) ONE(steady) ONE(rut) ONE(sideForce) ONE(balancedLean) ONE(strain) ONE(slip) ONE(dug) ONE(slipAngle) ONE(pile) ONE(skid) ONE(catching)
        ONE(push) ONE(catchImpulse) ONE(sink) ONE(plunge) ONE(lift) ONE(trim) ONE(buried) ONE(nosePush) ONE(foreStrain) ONE(seated) ONE(chair) ONE(seatSide) ONE(board)
#undef ONE
        use("in.lean", in.lean); use("in.left", in.left); use("in.right", in.right); use("in.twist", in.twist); use("in.fore", in.fore); use("in.jump", in.jump); use("in.feet", in.feet); use("in.handLeft", in.handLeft); use("in.handRight", in.handRight);
        use("ground", ground);
    }
    static constexpr size_t numbers = 138;  // of them

private:
    using Row = std::array<float, numbers>;
    std::deque<Row> steps_;  // grows without ever moving what is there, which would be felt while riding

    template <class F> static void eachStart(Start& s, F use) {
        use("course", s.course); use("steepness", s.steepness); use("goofy", s.goofy); use("scarf", s.scarf); use("hours", s.hours); use("liftClock", s.liftClock); use("alone", s.alone);
    }
    static void blend(double& v, float a, float b, double u) { v = a + (double(b) - a) * u; }
    static void blend(bool&, float, float, double) {}
    static void blend(int&, float, float, double) {}
    static void read(double& v, float f) { v = f; }
    static void read(bool& v, float f) { v = f != 0; }
    static void read(int& v, float f) { v = int(f); }
    Now whole(size_t i) const {
        Now n;
        size_t k = 0;
        each(n.s, n.in, n.ground, [&](const char*, auto& v) { read(v, steps_[i][k++]); });
        return n;
    }
};

constexpr size_t rideLogNumbers() {
    State s;
    Input in;
    double ground = 0;
    size_t n = 0;
    RideLog::each(s, in, ground, [&n](const char*, auto&) { ++n; });
    return n;
}
static_assert(rideLogNumbers() == RideLog::numbers, "RideLog::numbers should be how many each() names");

}  // namespace board
