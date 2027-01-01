// A ride as a list of small moments, to play back or to send to somebody. A moment is everything that
// RiderPose.h needs to draw a rider, in 36 bytes, and ten a second are enough: what lies between two of
// them is a curve through both places at both speeds. A friend's ride over a network and your own
// ride from yesterday are the same moments, so Ghosts.h and Friends.h both read them. Standard C++17.
#pragma once
#include "Courses.h"
#include <array>
#include <cstdint>
#include <vector>

namespace board {

struct Moment {
    static constexpr size_t size = 36;    // bytes
    static constexpr int perSecond = 120; // ticks, the steps of the simulation
    static constexpr uint32_t longest = 0x7fffff;  // ticks that fit, 19 hours

    static constexpr int onLift = 7;  // in the place of a fall: in a chair, or on the way into one, which is then told instead of the strain

    uint32_t tick = 0;
    State s;             // what a drawing needs; the rest is left at rest
    double twist = 0;    // the shoulders lead a twist, so the body needs it too
    bool goofy = false;
    bool placed = false; // the rider was put here, and did not ride here from the moment before
    bool leaving = false; // about to take off, where the ground may already be falling away. Worked out, not sent

    using Bytes = std::array<uint8_t, size>;

    Bytes pack() const {
        Bytes b{};
        uint8_t* p = b.data();
        put(p, (tick & longest) | uint32_t(s.board >> 2 & 1) << 23, 3);  // no ride takes 19 hours, so its highest bit is free for the boards past the fourth
        const bool lift = s.chair >= 0 && s.fall == Fall::None;  // seven is no fall, and says so
        const bool walks = !lift && s.fall == Fall::None && s.walks();  // then there is no skid and no strain, and the foot is told in their place
        *p++ = uint8_t((lift ? onLift : int(s.fall)) | s.airborne << 3 | (s.travel < 0) << 4 | goofy << 5 | placed << 6 | (lift ? s.seated : s.rising || walks) << 7);  // rising without a fall is somebody pushing along
        // No hill is 20 km wide, so the two highest bits of x are free for the hands. They are kept as what differs from the sign, and rides from before there were any have none.
        const long x = whole(s.pos.x * 100, 0x1fffff), out = (s.handLeft > 0.5 ? 1 : 0) | (s.handRight > 0.5 ? 2 : 0);
        put(p, (x & 0x3fffff) | ((x < 0 ? 3 : 0) ^ out) << 22, 3);
        const long y = whole(s.pos.y * 100, 0x1fffff);  // and those of y for the board, in the same way
        put(p, (y & 0x3fffff) | ((y < 0 ? 3 : 0) ^ (s.board & 3)) << 22, 3);
        put(p, (whole(s.pos.z * 100, 0x1ffff) & 0x3ffff) | (s.airborne ? long(s.up.z < 0) : whole(s.rut * rutSteps, 31)) * 0x40000, 3);  // 18 bits, enough for 1300 m up or down, and 6. In the air there is no track, and they say whether the rider is upside down
        for (double v : {s.vel.x, s.vel.y, s.vel.z}) put(p, whole(v * 100, 0x7fff), 2);
        put(p, whole(std::atan2(s.heading.y, s.heading.x) * turnSteps, 0x7fff), 2);
        for (double v : {s.up.x * 127, s.up.y * 127, s.lean * leanSteps, s.edge * edgeSteps, s.balancedLean * leanSteps, s.yawRate * 20, s.sideForce * 32, twist * 127, s.pitch * leanSteps, s.press * 200, s.trim * 200})
            put(p, whole(v, 127), 1);
        for (double v : {walks ? (s.pushes ? 128 : 0) + s.foot * 127 : s.skid * 255, lift ? s.chair : walks ? (s.strides - std::floor(s.strides)) * 256 : s.strain * 100, lift ? s.seatSide > 0 : s.load * 2.5, s.sink * 400}) *p++ = uint8_t(std::lround(std::max(0.0, std::min(255.0, v))));
        return b;
    }
    // Any 36 bytes make a moment that is safe to draw, so it can come from a stranger.
    static Moment unpack(const uint8_t* p) {
        Moment m;
        State& s = m.s;
        const uint32_t first = uint32_t(take(p, 3));
        m.tick = first & longest;
        const int flags = *p++;
        const bool lift = (flags & 7) == onLift;
        s.fall = lift ? Fall::None : Fall(std::min(flags & 7, int(Fall::OverNose)));
        s.seated = lift && flags >> 7 & 1;
        s.airborne = flags >> 3 & 1;
        s.travel = flags >> 4 & 1 ? -1 : 1;
        m.goofy = flags >> 5 & 1;
        m.placed = flags >> 6 & 1;
        s.rising = s.fall != Fall::None && flags >> 7 & 1;
        const int x = take(p, 3), where = x & 0x3fffff;
        s.pos.x = (where >= 0x200000 ? where - 0x400000 : where) / 100.0;
        const int out = (x >> 22 & 3) ^ (where >= 0x200000 ? 3 : 0);
        s.handLeft = out & 1;
        s.handRight = out >> 1;
        const int y = take(p, 3), side = y & 0x3fffff;
        s.pos.y = (side >= 0x200000 ? side - 0x400000 : side) / 100.0;
        s.board = ((y >> 22 & 3) ^ (side >= 0x200000 ? 3 : 0)) | int(first >> 23 & 1) << 2;
        const int up = take(p, 3), low = up & 0x3ffff;
        s.pos.z = (low >= 0x20000 ? low - 0x40000 : low) / 100.0;
        const int high = (up - low) / 0x40000;
        const bool over = s.airborne && high == 1;
        s.rut = s.airborne ? 0 : high / rutSteps;
        for (double* v : {&s.vel.x, &s.vel.y, &s.vel.z}) *v = take(p, 2) / 100.0;
        const double yaw = take(p, 2) / turnSteps;
        s.up.x = take(p, 1) / 127.0;
        s.up.y = take(p, 1) / 127.0;
        s.up.z = std::sqrt(std::max(0.04, 1 - s.up.x * s.up.x - s.up.y * s.up.y)) * (over ? -1 : 1);
        s.up = s.up * (1 / length(s.up));
        s.heading = {std::cos(yaw), std::sin(yaw), 0};
        s.heading.z = -(s.heading.x * s.up.x + s.heading.y * s.up.y) / s.up.z;  // it lies along the board
        s.heading = s.heading * (1 / length(s.heading));
        s.lean = take(p, 1) / leanSteps;
        s.edge = take(p, 1) / edgeSteps;
        s.balancedLean = take(p, 1) / leanSteps;
        s.yawRate = take(p, 1) / 20.0;
        s.sideForce = take(p, 1) / 32.0;
        m.twist = take(p, 1) / 127.0;
        s.pitch = take(p, 1) / leanSteps;
        s.press = take(p, 1) / 200.0;
        s.trim = take(p, 1) / 200.0;
        s.skid = *p++ / 255.0;
        s.strain = *p++ / 100.0;
        if (!lift && s.fall == Fall::None && flags >> 7 & 1) {
            const int foot = p[-2];
            s.pushes = foot >= 128;
            s.foot = std::max(0.002, (foot & 127) / 127.0);
            s.strides = p[-1] / 256.0;
            s.skid = s.strain = 0;
        }
        s.load = *p++ / 2.5;
        s.sink = *p++ / 400.0;
        if (lift) { s.chair = int(std::lround(s.strain * 100)); s.seatSide = s.load > 0 ? 1 : -1; s.strain = 0; s.load = s.airborne ? 0 : 9.81; }
        m.finish();
        return m;
    }

    // Works out what follows from the rest.
    void finish() {
        const double across = dot(s.vel, cross(s.up, s.heading)), along = dot(s.vel, s.heading);
        s.slip = across;
        s.slipAngle = std::atan2(std::fabs(across), std::fabs(along));
        s.handDown = BoardSim::handOn(s, Tuning{});
    }

    // The ride at a tick between two moments.
    static Moment between(const Moment& a, const Moment& b, double tick) {
        const double span = double(b.tick) - double(a.tick);
        if (span <= 0 || tick >= b.tick) return b;
        if (b.placed || tick <= a.tick) return a;
        const double u = (tick - a.tick) / span, u2 = u * u, u3 = u2 * u, t = span / perSecond;
        Moment m = a;  // falls and jumps begin at the moment that says so
        m.tick = uint32_t(tick);
        State& s = m.s;
        const State& p = a.s;
        State q = b.s;
        // On soft snow the place is that of its surface, and in the air that of the board. It changes over at take-off.
        if (q.airborne && !p.airborne) { q.pos = q.pos + p.up * p.sink; q.sink = p.sink; m.leaving = true; }
        s.pos = p.pos * (2 * u3 - 3 * u2 + 1) + p.vel * (t * (u3 - 2 * u2 + u)) + q.pos * (3 * u2 - 2 * u3) + q.vel * (t * (u3 - u2));
        const auto mix = [u](double from, double to) { return from + (to - from) * u; };
        s.vel = p.vel * (1 - u) + q.vel * u;
        if (s.airborne && dot(p.up, q.up) < 0.97) {  // in a flip, where which way the board points says little
            tumbled(p, q, u, s);
        } else {
            s.up = p.up * (1 - u) + q.up * u;
            s.up = s.up * (1 / length(s.up));
            s.heading = turned(p.heading, q.heading, u, s.up);
        }
        s.lean = mix(p.lean, q.lean);
        s.pitch = mix(p.pitch, q.pitch);
        s.press = mix(p.press, q.press);
        s.trim = mix(p.trim, q.trim);
        s.sink = mix(p.sink, q.sink);
        s.rut = mix(p.rut, q.rut);
        s.edge = mix(p.edge, q.edge);
        s.balancedLean = mix(p.balancedLean, q.balancedLean);
        s.yawRate = mix(p.yawRate, q.yawRate);
        s.sideForce = mix(p.sideForce, q.sideForce);
        s.skid = mix(p.skid, q.skid);
        s.strain = mix(p.strain, q.strain);
        s.load = mix(p.load, q.load);
        if (p.walks()) {
            s.foot = mix(p.foot, q.foot);
            s.strides = mix(p.strides, q.strides + (q.strides < p.strides - 0.3 ? 1 : 0));  // into the next push
        }
        s.handLeft = mix(p.handLeft, q.handLeft);
        s.handRight = mix(p.handRight, q.handRight);
        m.twist = mix(a.twist, b.twist);
        m.finish();
        return m;
    }

    // Puts a riding board on the ground as it is here and now, in case the snow has changed since. `tracks`
    // says that the track it rode in is there as well.
    void settle(const Course& course, bool tracks) {
        if (leaving || s.airborne || s.fall != Fall::None || (!course.models.empty() && course.under(s.pos).apart)) return;
        const double z = course.height(s.pos.x, s.pos.y);
        if (std::fabs(z - (s.pos.z - s.rut)) < 0.25) s.pos.z = z + (tracks ? s.rut : 0);
    }

    // Part of the way round from one heading to another, along a board whose base faces `up`.
    // Part of the way round the one axis that takes the first board to the second.
    static void tumbled(const State& p, const State& q, double part, State& s) {
        const Vec3 a[3] = {p.heading, cross(p.up, p.heading), p.up}, b[3] = {q.heading, cross(q.up, q.heading), q.up};
        Vec3 axis;
        double same = 0;
        for (int i = 0; i < 3; ++i) { axis = axis + cross(a[i], b[i]); same += dot(a[i], b[i]); }
        const double sine = length(axis) / 2, angle = std::atan2(sine, (same - 1) / 2) * part;
        if (sine < 1e-6) return;
        axis = axis * (0.5 / sine);
        const auto round = [&](const Vec3& v) { return v * std::cos(angle) + cross(axis, v) * std::sin(angle) + axis * (dot(axis, v) * (1 - std::cos(angle))); };
        s.up = round(p.up);
        s.heading = round(p.heading);
    }
    static Vec3 turned(const Vec3& from, const Vec3& to, double part, const Vec3& up) {
        const double a = std::atan2(from.y, from.x), b = std::atan2(to.y, to.x), yaw = a + std::remainder(b - a, 6.283185307179586) * part;
        const Vec3 flat = onPlane({std::cos(yaw), std::sin(yaw), 0}, up);
        return flat * (1 / std::max(1e-6, length(flat)));
    }

    // Whole numbers, lowest byte first. The ones for a place are the same in a shared ride in the snow.
    static long whole(double v, long most) { return std::isfinite(v) ? std::lround(std::max(-double(most), std::min(double(most), v))) : 0; }
    static void put(uint8_t*& p, long v, int bytes) { for (int i = 0; i < bytes; ++i) *p++ = uint8_t(uint32_t(v) >> (8 * i)); }
    static int take(const uint8_t*& p, int bytes) {
        uint32_t v = 0;
        for (int i = 0; i < bytes; ++i) v |= uint32_t(*p++) << (8 * i);
        const uint32_t sign = 1u << (8 * bytes - 1);
        return int(int64_t(v ^ sign) - int64_t(sign));
    }

private:
    static constexpr double turnSteps = 0x7fff / 3.14159265358979, leanSteps = 80, edgeSteps = 105, rutSteps = 50;
};

// Says which steps of a ride are worth keeping: one every so often, and any at which something starts.
class MomentPicker {
public:
    int every;  // steps
    explicit MomentPicker(int every_ = 12) : every(every_) {}
    void reset() { *this = MomentPicker(every); }
    // After each step. `placed` says that the rider has just been put somewhere.
    bool pick(const State& s, bool placed) {
        const bool now = placed || ++since_ >= every || s.fall != fall_ || s.airborne != airborne_ || s.pushes != pushes_;
        fall_ = s.fall;
        airborne_ = s.airborne;
        pushes_ = s.pushes;
        if (now) since_ = 0;
        return now;
    }

private:
    int since_ = 0;
    Fall fall_ = Fall::None;
    bool airborne_ = false, pushes_ = false;
};

// One ride from its start.
class Tape {
public:
    std::vector<Moment::Bytes> moments;

    void clear() { moments.clear(); picker_.reset(); steps_ = 0; placed_ = true; }
    void note(const State& s, const Input& in, bool goofy) {
        if (steps_ >= Moment::longest) return;
        if (picker_.pick(s, placed_)) {
            Moment m;
            m.tick = steps_; m.s = s; m.twist = in.twist; m.goofy = goofy; m.placed = placed_;
            moments.push_back(m.pack());
            placed_ = false;
        }
        ++steps_;
    }
    // Forgets what came after a moment, because the rider went back to it.
    void rewind(double seconds) {
        const double tick = seconds * Moment::perSecond;
        while (!moments.empty() && at(moments.size() - 1).tick > tick) moments.pop_back();
        steps_ = uint32_t(std::lround(tick));
        picker_.reset();
        if (moments.empty()) placed_ = true;
    }

    bool empty() const { return moments.size() < 2; }
    Moment at(size_t i) const { return Moment::unpack(moments[i].data()); }
    double begins() const { return moments.empty() ? 0 : at(0).tick / double(Moment::perSecond); }
    double ends() const { return moments.empty() ? 0 : at(moments.size() - 1).tick / double(Moment::perSecond); }

    // The ride at a time in seconds, held at either end.
    Moment play(double seconds) const {
        const double tick = seconds * Moment::perSecond;
        size_t lo = 0, hi = moments.size() - 1;
        while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; (at(mid).tick <= tick ? lo : hi) = mid; }
        return Moment::between(at(lo), at(hi), tick);
    }

private:
    MomentPicker picker_;
    uint32_t steps_ = 0;
    bool placed_ = true;
};

}  // namespace board
