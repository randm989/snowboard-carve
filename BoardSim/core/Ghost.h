// Ghost: the player's own best ride down a course, kept and ridden again beside them. Standard
// C++17, no engine dependency. It reads the ride and never changes it.
//
// It keeps where the ride was and how it stood, not what the hands did, so a change to the physics
// does not send an old ghost into the trees. A change to the course does put it off the snow, so a
// ghost carries a mark of the ground it was ridden on, and one from other ground is not taken.
#pragma once
#include "BoardSim.h"
#include "Courses.h"
#include "RiderFigure.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace board {

class Ghost {
public:
    static constexpr double rate = 15;   // moments kept a second; the ride between them is filled in
    static constexpr int splits = 4;     // the course is timed in this many equal parts

    // A ride was just finished that is worth keeping: the host stores pack() and clears this.
    bool fresh = false;

    explicit Ghost(const Course& c) : course_(c), mark_(markOf(c)) {}

    // The player is at the top. With `counts` false this ride is not timed, and has no ghost.
    void reset(const State& s, bool counts) {
        if (!next_.moments.empty()) { best_ = std::move(next_); next_ = {}; }
        ride_ = {};
        ride_.moments.reserve(size_t(rate * 90));
        time_ = 0;
        passed_ = 0;
        part_ = 0;
        split_ = 0;
        splitAge_ = 1e9;
        on_ = counts && !course_.mountain;  // the open mountain has no finish to race to
        whole_ = on_;
        animator_ = rider::Animator(best_.goofy, 12);
        animator_.scarf = animator_.lively = animator_.limp = false;
        if (whole_) ride_.moments.push_back(momentOf(s));
    }
    // Back at a saved spot. The clock went back too, so there is nothing fair to race.
    void spoil() { on_ = whole_ = false; }

    // After each step of the player's ride.
    void step(const State& s, double dt) {
        if (!on_) return;
        splitAge_ += dt;
        if (s.fall != Fall::None) { whole_ = false; return; }  // the ghost waits with the clock
        time_ += dt;
        if (!whole_) return;
        while (time_ * rate >= double(ride_.moments.size())) keep(s);
        if (best_.seconds > 0 && s.pos.x >= course_.length * (part_ + 1) / splits) {
            split_ = time_ - reached(course_.length * ++part_ / splits);
            splitAge_ = 0;
        }
        if (s.pos.x <= course_.length) return;
        ride_.seconds = time_;
        keep(s);  // so that there is something to ride toward up to the line
        whole_ = false;
        if (best_.seconds > 0 && best_.seconds <= time_) return;
        next_ = ride_;
        next_.goofy = goofy;
        fresh = true;
    }

    bool goofy = false;                          // the player's stance, which the ghost keeps
    bool any() const { return best_.seconds > 0; }
    double seconds() const { return best_.seconds; }
    double time() const { return time_; }
    // At the last split passed: s behind the ghost, or ahead when negative, and s since then.
    double split() const { return split_; }
    double splitAge() const { return any() ? splitAge_ : 1e9; }

    // Where the ghost is now. False once it is home, or when there is none.
    bool now(State& s, double late = 0) const {
        if (!on_ || !any() || time_ - late > best_.seconds) return false;
        s = at(best_, time_ - late);
        return true;
    }

    // Adds the ghost to a list of triangles like the other riders', but pale and without a shadow.
    // It thins to nothing where it would stand in the player or in front of the camera.
    void draw(Shape& mesh, const Vec3& me, const Vec3& eye, const Vec3& way, double dt, double late = 0) {
        State s;
        if (!now(s, late)) return;
        animator_.update(s, {}, Tuning{}, dt);
        const Vec3 off = s.pos - eye;
        const double away = length(off);
        if (away > 160 || dot(off, way) < 0.45 * away - 4) return;
        const double whole = std::min(part((length(s.pos - me) - 1.2) / 1.6), part((away - 3) / 1.5)) * part((160 - away) / 30)
                           * part((best_.seconds - time_) / 0.4);
        if (whole <= 0.02) return;
        const size_t from = mesh.vertices.size();
        rider::Outfit pale;
        pale.jacket = 0.62; pale.trousers = 0.56; pale.hatTone = 0.6; pale.boardTone = 0.5;
        rider::drawRider(mesh, animator_, s, pale, away < 24 ? 2 : away < 65 ? 1 : 0, -0.025);
        for (size_t i = from; i + 2 < mesh.vertices.size(); i += 3) {
            Shape::Vertex* v = &mesh.vertices[i];
            const float x = (v[0].x + v[1].x + v[2].x) / 3, y = (v[0].y + v[1].y + v[2].y) / 3, z = (v[0].z + v[1].z + v[2].z) / 3, k = float(whole);
            for (int j = 0; j < 3; ++j) {
                v[j].x = x + (v[j].x - x) * k; v[j].y = y + (v[j].y - y) * k; v[j].z = z + (v[j].z - z) * k;
                v[j].tone = std::max(v[j].tone, 0.46f);
            }
        }
    }

    // ---------- keeping it ----------
    // The best ride as one line of text, or nothing when there is none.
    std::string pack() const {
        const Run& r = next_.moments.empty() ? best_ : next_;
        if (r.moments.empty()) return "";
        std::vector<uint8_t> bytes;
        bytes.reserve(r.moments.size() * momentBytes);
        for (const Moment& m : r.moments) {
            for (int32_t v : m.place) for (int k = 0; k < 4; ++k) bytes.push_back(uint8_t(uint32_t(v) >> (8 * k)));
            for (int16_t v : m.stance) for (int k = 0; k < 2; ++k) bytes.push_back(uint8_t(uint16_t(v) >> (8 * k)));
        }
        char head[64];
        std::snprintf(head, sizeof head, "1 %u %.4f %d ", unsigned(mark_), r.seconds, int(r.goofy));
        return head + letters(bytes);
    }
    // False, and no ghost, for text that is damaged or from a course that has changed since.
    bool load(const std::string& text) {
        best_ = next_ = {};
        unsigned mark = 0;
        double seconds = 0;
        int version = 0, side = 0, used = 0;
        if (std::sscanf(text.c_str(), "%d %u %lf %d %n", &version, &mark, &seconds, &side, &used) < 4 || used <= 0) return false;
        if (version != 1 || mark != mark_ || !(seconds > 0 && seconds < 3600)) return false;
        std::vector<uint8_t> bytes;
        if (!read(text, size_t(used), bytes) || bytes.size() % momentBytes != 0) return false;
        const size_t count = bytes.size() / momentBytes;
        if (count < 2 || std::fabs(double(count) - seconds * rate) > 2) return false;
        Run r;
        r.seconds = seconds;
        r.goofy = side != 0;
        r.moments.resize(count);
        const uint8_t* p = bytes.data();
        for (Moment& m : r.moments) {
            for (int32_t& v : m.place) { v = int32_t(uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24); p += 4; }
            for (int16_t& v : m.stance) { v = int16_t(uint16_t(p[0] | p[1] << 8)); p += 2; }
        }
        best_ = std::move(r);
        return true;
    }

private:
    // Everything RiderPose.h reads while somebody is on their feet.
    enum { HeadX, HeadY, HeadZ, UpX, UpY, UpZ, VelX, VelY, VelZ, Edge, Lean, Load, YawRate, Press, SideForce, Balanced, Strain, Slip, Skid, AirTime, Buried, Flags, StanceCount };
    struct Moment { int32_t place[3]; int16_t stance[StanceCount]; };  // mm, then thousandths or hundredths
    static constexpr size_t momentBytes = 3 * 4 + StanceCount * 2;
    struct Run { std::vector<Moment> moments; double seconds = 0; bool goofy = false; };

    const Course& course_;
    const uint32_t mark_;
    Run ride_, best_, next_;   // this one, the one raced against, and the one to race from the next start
    rider::Animator animator_;
    double time_ = 0, split_ = 0, splitAge_ = 1e9;
    mutable size_t passed_ = 0;
    int part_ = 0;
    bool on_ = false, whole_ = false;

    // The next moment due, which is a little before or after this step.
    void keep(State s) {
        s.pos = s.pos + s.vel * (double(ride_.moments.size()) / rate - time_);
        ride_.moments.push_back(momentOf(s));
    }
    static double part(double v) { return std::max(0.0, std::min(1.0, v)); }
    static int16_t small(double v, double times) { return int16_t(std::lround(std::max(-32767.0, std::min(32767.0, v * times)))); }
    static Moment momentOf(const State& s) {
        Moment m;
        m.place[0] = int32_t(std::lround(s.pos.x * 1000)); m.place[1] = int32_t(std::lround(s.pos.y * 1000)); m.place[2] = int32_t(std::lround(s.pos.z * 1000));
        const double fine[] = {s.heading.x, s.heading.y, s.heading.z, s.up.x, s.up.y, s.up.z};
        for (int i = 0; i < 6; ++i) m.stance[i] = small(fine[i], 10000);
        const double coarse[] = {s.vel.x, s.vel.y, s.vel.z};
        for (int i = 0; i < 3; ++i) m.stance[VelX + i] = small(coarse[i], 100);
        m.stance[Edge] = small(s.edge, 1000); m.stance[Lean] = small(s.lean, 1000); m.stance[Load] = small(s.load, 100);
        m.stance[YawRate] = small(s.yawRate, 1000); m.stance[Press] = small(s.press, 1000); m.stance[SideForce] = small(s.sideForce, 1000);
        m.stance[Balanced] = small(s.balancedLean, 1000); m.stance[Strain] = small(s.strain, 1000); m.stance[Slip] = small(s.slip, 100);
        m.stance[Skid] = small(s.skid, 1000); m.stance[AirTime] = small(s.airTime, 1000); m.stance[Buried] = small(s.buried, 1000);
        m.stance[Flags] = int16_t((s.airborne ? 1 : 0) | (s.travel < 0 ? 2 : 0));
        return m;
    }
    static State at(const Run& r, double t) {
        const double place = std::max(0.0, std::min(double(r.moments.size() - 1), t * rate));
        const size_t i = std::min(size_t(place), r.moments.size() - 1), j = std::min(i + 1, r.moments.size() - 1);
        const Moment &a = r.moments[i], &b = r.moments[j];
        const double w = place - double(i);
        const auto stance = [&](int k, double times) { return (a.stance[k] + (b.stance[k] - a.stance[k]) * w) / times; };
        const auto metres = [&](int k) { return (a.place[k] + (double(b.place[k]) - a.place[k]) * w) / 1000; };
        const auto way = [&](int k, const Vec3& otherwise) {
            const Vec3 v{stance(k, 1), stance(k + 1, 1), stance(k + 2, 1)};
            return length(v) > 1 ? v * (1 / length(v)) : otherwise;
        };
        State s;
        s.pos = {metres(0), metres(1), metres(2)};
        s.heading = way(HeadX, s.heading); s.up = way(UpX, s.up);
        s.vel = {stance(VelX, 100), stance(VelY, 100), stance(VelZ, 100)};
        s.edge = stance(Edge, 1000); s.lean = stance(Lean, 1000); s.load = stance(Load, 100);
        s.yawRate = stance(YawRate, 1000); s.press = stance(Press, 1000); s.sideForce = stance(SideForce, 1000);
        s.balancedLean = stance(Balanced, 1000); s.strain = stance(Strain, 1000); s.slip = stance(Slip, 100);
        s.skid = stance(Skid, 1000); s.airTime = stance(AirTime, 1000); s.buried = stance(Buried, 1000);
        const Moment& near = w < 0.5 ? a : b;
        s.airborne = near.stance[Flags] & 1;
        s.travel = near.stance[Flags] & 2 ? -1 : 1;
        return s;
    }
    // When the ghost first came this far down.
    double reached(double x) const {
        const auto& m = best_.moments;
        while (passed_ < m.size() && m[passed_].place[0] < x * 1000) ++passed_;
        if (passed_ == 0) return 0;
        if (passed_ >= m.size()) return best_.seconds;
        const double from = m[passed_ - 1].place[0], to = m[passed_].place[0];
        return std::min(best_.seconds, (double(passed_ - 1) + (x * 1000 - from) / (to - from)) / rate);
    }

    // Changes with the length, the line or the shape of the ground.
    static uint32_t markOf(const Course& c) {
        uint32_t h = 2166136261u;
        const auto add = [&h](double v) { h = (h ^ uint32_t(int32_t(std::lround(v * 20)))) * 16777619u; };
        add(c.length);
        if (c.mountain) return h;
        for (int i = 0; i <= 64; ++i) {
            const double x = c.length * i / 64, y = c.trackCentre(x);
            add(y);
            for (double side : {-4.0, 0.0, 4.0}) add(c.height(x, y + side));
        }
        return h;
    }

    static constexpr const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    static std::string letters(const std::vector<uint8_t>& b) {
        std::string t;
        t.reserve(b.size() * 4 / 3 + 4);
        uint32_t held = 0;
        int bits = 0;
        for (uint8_t v : b) {
            held = held << 8 | v;
            for (bits += 8; bits >= 6;) { bits -= 6; t += alphabet[held >> bits & 63]; }
        }
        if (bits) t += alphabet[held << (6 - bits) & 63];
        return t;
    }
    static bool read(const std::string& t, size_t from, std::vector<uint8_t>& b) {
        uint32_t held = 0;
        int bits = 0;
        for (size_t i = from; i < t.size(); ++i) {
            const char c = t[i];
            const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '-' ? 62 : c == '_' ? 63 : -1;
            if (v < 0) return false;
            held = held << 6 | uint32_t(v);
            if ((bits += 6) >= 8) { bits -= 8; b.push_back(uint8_t(held >> bits)); }
        }
        return true;
    }
};

}  // namespace board
