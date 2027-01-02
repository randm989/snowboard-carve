// Space: how the place around the rider answers a sound, shared by the browser page and Unreal. A tunnel rings,
// an old barn is a wooden box, the walls of a ravine throw things back, and trees in deep snow give back nothing.
// It is worked out from the ground itself, so a new tunnel or gorge needs no mark to be heard. Ambience.h runs it.
//
// The two warnings (SoundFeel.h) never go into it, and all of it steps back while one of them sounds.
//
// SpaceEffect is the sound of it: samples in, samples out. Unreal runs it as it is. The page asks for the answer of
// each room to a single click and lets the browser do the rest, which comes to the same. Whatever is sent in is
// treated alike: a board, a fall, somebody's voice. Standard C++17, no engine or audio dependency.
#pragma once
#include "Courses.h"
#include "SoundFeel.h"
#include <cstdint>
#include <vector>

namespace board {

class Space {
public:
    enum Room { Tunnel, Barn, Valley, RoomCount };
    double room[RoomCount] = {};          // how loud each answers, against what is sent in
    struct Echo { double loud = 0, delay = 0.3, pan = 0; };
    Echo echo[2];                         // off the wall on the left and on the right
    double inside = 0;                    // under a roof, 0 to 1

    static constexpr double ring = 0.55, box = 0.5, wash = 0.32, back = 0.5;  // the loudest a tunnel, a barn, a ravine and one wall get
    static constexpr double stretch = 1.5;  // walls sound further off than they are, or the answer runs into the sound itself

    // How much of each sound goes in. What runs on and on fills up a roofed place, but is only noise as an echo.
    double send(SoundFeel::Loop l) const {
        static const double g[] = {0.5, 0.45, 0.8, 0, 0, 1, 0.15, 0.3, 0.7, 0.1, 0.5, 0.1, 0.4, 0.8, 0.6, 0.9, 0.9, 0.3};
        static_assert(sizeof g / sizeof *g == SoundFeel::LoopCount, "one for each loop");
        return g[l] * (0.3 + 0.7 * inside);
    }
    static double send(SoundFeel::Hit h) { return h == SoundFeel::Caught || h == SoundFeel::Crossed ? 0.5 : 1; }
    static constexpr double sendOther = 0.8;  // other riders, and what Ambience plays once; a voice goes in whole

    // Once a frame. `way` is where the ride is headed, `woods` how deep in the trees it is, `room` how much of
    // everything but the board there is room for just now.
    void update(const Course& c, const Vec3& at, const Vec3& way, double woods, double give, double dt) {
        if (!c.mountain) wall_[0] = wall_[1] = {};  // banks beside the other runs are only there to look at
        else for (int i = 0; i < 2; ++i) { look(c, at, way, next_); next_ = (next_ + 1) % looks; }
        if ((wait_ -= dt) <= 0) { wait_ = 0.1; roof_ = roofed(c, at); barn_ = c.mountain ? shed(*c.mountain, at) : 0; }

        const double quick = 1 - std::exp(-dt / 0.2), slow = 1 - std::exp(-dt / 0.6);
        inside += (std::max(roof_, barn_) - inside) * quick;
        near_[Tunnel] += (roof_ - near_[Tunnel]) * quick;
        near_[Barn] += (barn_ - near_[Barn]) * quick;
        const double open = (1 - 0.45 * woods) * (1 - inside);
        near_[Valley] += (rise(std::min(wall_[0].high, wall_[1].high), 0.07, 0.19) * open - near_[Valley]) * slow;
        const double most[] = {ring, box, wash};
        for (int i = 0; i < RoomCount; ++i) room[i] = near_[i] * most[i] * give;
        for (int i = 0; i < 2; ++i) {
            strong_[i] += (rise(wall_[i].high, 0.12, 0.28) * open - strong_[i]) * slow;
            const double want = std::max(0.16, std::min(0.9, stretch * 2 * wall_[i].off / 343)), move = 0.04 * dt;  // faster would bend the pitch
            Echo& e = echo[i];
            e.delay = strong_[i] < 0.02 ? want : e.delay + std::max(-move, std::min(move, want - e.delay));
            e.loud = back * strong_[i] * give;
            e.pan = i ? 0.7 : -0.7;
        }
    }

private:
    static constexpr int looks = 6;                // directions, three to each side
    struct Wall { double high = 0, off = 30; };    // how far up the skyline is, as a slope, and where most of that is reached, m
    Wall seen_[looks], wall_[2];
    int next_ = 0;
    double wait_ = 0, roof_ = 0, barn_ = 0, near_[RoomCount] = {}, strong_[2] = {};

    static double rise(double v, double from, double to) {
        const double t = std::max(0.0, std::min(1.0, (v - from) / (to - from)));
        return t * t * (3 - 2 * t);
    }
    // One look to the side, from the height of the ears. Every other one is to the right.
    void look(const Course& c, const Vec3& at, const Vec3& way, int i) {
        static constexpr double far[] = {5, 10, 16, 24, 34, 46, 60, 78, 100, 130};
        const int side = i % 2;
        const double a = (side ? 1 : -1) * 1.5708 + (i / 2 - 1) * 0.6, cs = std::cos(a), sn = std::sin(a);
        const double dx = way.x * cs - way.y * sn, dy = way.x * sn + way.y * cs, ear = c.hill(at.x, at.y) + 1.6;
        double up[10], most = 0;
        for (int k = 0; k < 10; ++k) most = std::max(most, up[k] = (c.hill(at.x + dx * far[k], at.y + dy * far[k]) - ear) / far[k]);
        int k = 0;
        while (k < 9 && up[k] < 0.75 * most) ++k;
        seen_[i] = {most, far[k]};
        Wall w{0, 0};
        for (int j = side; j < looks; j += 2) { w.high += seen_[j].high * 2 / looks; w.off += seen_[j].off * 2 / looks; }
        wall_[side] = w;
    }
    // How far a path has closed over the rider, looking some way ahead and back, so that the mouth is heard coming.
    static double roofed(const Course& c, const Vec3& at) {
        if (c.cavern().any()) return c.inside(at);
        if (!c.models.empty() && c.models.about(at, 8)) {  // of the ways up and to the sides, how many end at a model
            int shut = 0;
            for (int i = 0; i < 9; ++i) { const double a = i * 0.7854, out = i < 8 ? 0.8 : 0; shut += c.models.ray(at + Vec3{0, 0, 1}, Vec3{out * std::cos(a), out * std::sin(a), 1}, 8).tri >= 0; }
            return rise(shut / 9.0, 0.4, 0.9);
        }
        if (c.paths.empty()) return 0;
        const Paths::Spot on = c.paths.nearest(at);
        if (on.path < 0) return 0;
        const Path& p = c.paths.at(size_t(on.path));
        double sum = 0;
        for (double s : {-10.0, -5.0, 0.0, 5.0, 10.0}) {
            const double t = on.along + s;
            if (t >= 0 && t <= p.length) sum += rise(std::min(p.left(t), p.right(t)), 100, 175) / 5;
        }
        return std::min(1.0, 1.25 * sum);
    }
    static double shed(const Mountain& m, const Vec3& at) {
        double most = 0;
        for (const Shed& s : m.sheds) {
            const double dx = at.x - s.x, dy = at.y - s.y, c = std::cos(s.yaw), n = std::sin(s.yaw), u = std::fabs(dx * c + dy * n), v = std::fabs(dy * c - dx * n);
            if (v < s.halfWide && std::fabs(at.z - s.z) < s.high) most = std::max(most, rise(s.halfLong + 2 - u, 0, 4));
        }
        return most;
    }
};

class SpaceEffect {
public:
    struct Setting { float room[Space::RoomCount] = {}; struct { float loud = 0, delay = 0.3f, pan = 0; } echo[2]; };
    static constexpr double longest = 2.5;      // s, by when any room has gone quiet
    static constexpr double fromOther = 0.38;   // how much of an echo goes on to the wall across, over and over
    static constexpr double dullness = 2300;    // hertz above which snow and trees on a wall swallow it

    static Setting settingOf(const Space& s) {
        Setting to;
        for (int i = 0; i < Space::RoomCount; ++i) to.room[i] = float(s.room[i]);
        for (int i = 0; i < 2; ++i) { to.echo[i].loud = float(s.echo[i].loud); to.echo[i].delay = float(s.echo[i].delay); to.echo[i].pan = float(s.echo[i].pan); }
        return to;
    }
    void prepare(double rate) {
        rate_ = rate;
        for (int i = 0; i < Space::RoomCount; ++i) halls_[i].prepare(Space::Room(i), rate);
        for (int i = 0; i < 2; ++i) { line_[i].assign(size_t(rate) + 8, 0.0f); dull_[i] = 0; }
        head_ = 0; now_ = to_ = {}; low_ = 0;
    }
    void set(const Setting& s) { to_ = s; }
    // Adds nothing of the sound itself, only the answer to it.
    void process(const float* in, float* left, float* right, int frames) {
        if (line_[0].empty()) return;
        const float ease = float(1 - std::exp(-1 / (0.02 * rate_))), damp = float(1 - std::exp(-6.2832 * dullness / rate_)), rumble = float(1 - std::exp(-6.2832 * 110 / rate_));
        const int size = int(line_[0].size());
        for (int n = 0; n < frames; ++n) {
            low_ += (in[n] - low_) * rumble;
            const float x = in[n] - low_;
            float l = 0, r = 0;
            for (int i = 0; i < Space::RoomCount; ++i) {
                now_.room[i] += (to_.room[i] - now_.room[i]) * ease;
                float a, b;
                halls_[i].step(x, a, b);
                l += a * now_.room[i]; r += b * now_.room[i];
            }
            float back[2];
            for (int i = 0; i < 2; ++i) {
                now_.echo[i].loud += (to_.echo[i].loud - now_.echo[i].loud) * ease;
                now_.echo[i].delay += (to_.echo[i].delay - now_.echo[i].delay) * ease;
                double at = head_ - std::max(0.01, std::min(0.98, double(now_.echo[i].delay))) * rate_;
                if (at < 0) at += size;
                const int k = int(at);
                const float t = float(at - k), y = line_[i][size_t(k)] * (1 - t) + line_[i][size_t(k + 1 == size ? 0 : k + 1)] * t;
                back[i] = dull_[i] += (y - dull_[i]) * damp;
                const float turn = (to_.echo[i].pan + 1) * 0.785398f;
                l += back[i] * now_.echo[i].loud * std::cos(turn); r += back[i] * now_.echo[i].loud * std::sin(turn);
            }
            for (int i = 0; i < 2; ++i) line_[i][size_t(head_)] = x + float(fromOther) * back[1 - i];
            if (++head_ == size) head_ = 0;
            left[n] += l; right[n] += r;
        }
    }
    // A room's answer to one click: the left ear's samples, then the right's.
    static std::vector<float> clicked(Space::Room which, double rate) {
        const int n = int(longest * rate);
        std::vector<float> out(size_t(2 * n), 0.0f);
        Hall h;
        h.prepare(which, rate);
        for (int i = 0; i < n; ++i) h.step(i == 0 ? 1.0f : 0.0f, out[size_t(i)], out[size_t(n + i)]);
        return out;
    }

private:
    // Eight delays that feed each other, each losing a little and more of the top every time round. What goes in is
    // smeared first, so that no single note stands out.
    struct Hall {
        static constexpr int lines = 8, smears = 4;
        struct Ring { std::vector<float> v; size_t at = 0; void size(double n) { v.assign(size_t(std::max(1.0, n)), 0.0f); at = 0; } float& here() { return v[at]; } void on() { if (++at == v.size()) at = 0; } };
        Ring line[lines], smear[smears];
        float keep[lines] = {}, soft[lines] = {}, damp = 1, gain = 1;
        void prepare(Space::Room which, double rate) {
            // Shortest and longest way round, s; how long until it has died away; the top it keeps, Hz; and what brings it to the loudness of what went in.
            static const struct { double from, to, dies, top, gain; } is[] = {{0.017, 0.043, 1.5, 9000, 1.4}, {0.007, 0.019, 0.38, 3200, 2.92}, {0.053, 0.127, 1.9, 1700, 4.6}};
            const auto& k = is[which];
            static const double spread[lines] = {0, 0.131, 0.283, 0.401, 0.547, 0.683, 0.839, 1}, smearing[smears] = {0.0047, 0.0036, 0.0127, 0.0093};
            for (int i = 0; i < lines; ++i) {
                const double t = k.from * std::pow(k.to / k.from, spread[i]);
                line[i].size(std::round(t * rate) + i % 2);
                keep[i] = float(std::pow(10.0, -3 * t / k.dies)); soft[i] = 0;
            }
            for (int i = 0; i < smears; ++i) smear[i].size(std::round(smearing[i] * rate * (which == Space::Valley ? 2.3 : which == Space::Barn ? 0.6 : 1)));
            damp = float(1 - std::exp(-6.2832 * k.top / rate));
            gain = float(k.gain);
        }
        void step(float x, float& l, float& r) {
            for (Ring& s : smear) { const float was = s.here(), in = x - 0.62f * was; s.here() = in; x = was + 0.62f * in; s.on(); }
            float y[lines], sum = 0;
            l = r = 0;
            for (int i = 0; i < lines; ++i) {
                soft[i] += (line[i].here() * keep[i] - soft[i]) * damp;
                sum += y[i] = soft[i];
                (i % 2 ? r : l) += (i & 2 ? -1 : 1) * y[i];
            }
            for (int i = 0; i < lines; ++i) { line[i].here() = y[i] - sum * (2.0f / lines) + (i & 4 ? -x : x) * 0.3536f; line[i].on(); }
            l *= gain; r *= gain;
        }
    };
    Hall halls_[Space::RoomCount];
    std::vector<float> line_[2];
    float dull_[2] = {}, low_ = 0;
    int head_ = 0;
    double rate_ = 48000;
    Setting now_, to_;
};

}  // namespace board
