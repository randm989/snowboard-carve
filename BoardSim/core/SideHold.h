// SideHold: how far a twist takes the board. Standard C++17, no engine dependency.
//
// A stick held to the side turns the board across its path and holds it there, however long it is held. The end that
// was leading stays the one that leads. To bring the other end round, the player rolls the stick on from the side to
// down: the board has to be across already, with the stick at that side, and from then on the end that led points
// wherever the stick does until the stick is let go (Josh, 2026-12-28). All the way down is riding switch, and rolling
// on or back brings the board on or back. A stick pushed down or to a corner from anywhere else is the weight on the
// back foot, as it always was. Let go in switch, they stay in switch until the stick has gone round like that again.
//
//     hold.follow(right, up, sim.s, path, down, dt);   each step, with what the feet's stick reads
#pragma once
#include "BoardSim.h"

namespace board {

class SideHold {
public:
    static constexpr double most = 1.4;  // how far across a stick to the side takes the board, rad

    void reset() { end_ = 0; ready_ = rolling_ = false; off_ = 0; }

    // The way the ride goes. At a crawl there is hardly one, so there it is down the hill.
    static Vec3 path(const State& s, const Ground& ground, double pace) {
        const double speed = length(s.vel) / pace, slow = 1 - smooth((speed - 0.5) / 2);
        return s.vel * (1 / pace) + onPlane(ground.down, s.up) * (6 * slow);
    }
    // How far an end of the board, 1 the nose and -1 the tail, points to the right of that, rad.
    static double angle(const State& s, const Vec3& path, int end) {
        const Vec3 lead = s.heading * double(end), aside = cross(s.up, lead);
        return length(path) > 0.05 ? std::atan2(-dot(path, aside), dot(path, lead)) : 0;
    }

    void follow(double right, double up, const State& s, const Vec3& path, const Vec3& down, double dt) {
        if (s.fall != Fall::None || s.walks()) { reset(); return; }
        off_ = s.airborne ? off_ + dt : 0;
        if (off_ > 0.4) { reset(); return; }  // a hop over a bump is nothing, after a jump it starts afresh
        if (std::max(std::fabs(right), std::fabs(up)) < 0.3) { reset(); return; }
        if (std::fabs(right) > 0.2 || rolling_) { if (!end_) end_ = s.travel; }
        else if (!ready_) end_ = 0;
        if (!end_) return;
        points_ = std::atan2(right, up);
        if (rolling_) return;
        const double side = right < 0 ? -1 : 1, across = side * angle(s, path, end_), hill = length(down) > 0.05 ? side * angle(s, down, end_) : 0;
        if (std::fabs(right) > 0.6 && std::fabs(up) < 0.35) ready_ = across > 1.0 || hill > 1.0;  // a carve across the hill is a start as good as a scrub
        else if (up > 0.35) ready_ = false;
        rolling_ = ready_ && up < -0.35;
    }

    int end() const { return end_; }             // the one that led when the stick went to the side, 0 while it hasn't
    bool rolling() const { return rolling_; }    // that end follows the stick
    double points() const { return points_; }    // where the stick points, to the right of up, rad

    // The end that leads now, as far as the stick settles it. Held to the side it is the same one all the while, also
    // when a steep bank makes them slide back for a moment, which is slow. Rolled round, it is 0 as long as the board lies across.
    int leads(double right, const State& s, const Vec3& path) const {
        if (!rolling_) return std::fabs(right) > 0.6 && length(s.vel) < 4 ? end_ : 0;
        const double off = std::fabs(angle(s, path, end_));
        return off < 0.8 ? end_ : off > 2.3 ? -end_ : 0;
    }

    // How far that end still has to turn, for a stick this far to the side.
    double left(double right, const State& s, const Vec3& path) const {
        const double now = angle(s, path, end_);
        return rolling_ ? std::remainder(points_ - now, 6.283185307) : (right < 0 ? -1 : 1) * (most - beyond(now, right));
    }
    // The same, stopping short of swinging the nose far up the hill. An edge pressed all the while bends the path that
    // way, and so does a bank. The board stops across the hill, or far enough across the path to brake.
    double leftOn(double right, const State& s, const Vec3& path, const Vec3& down) const {
        const double turns = left(right, s, path);
        if (rolling_ || length(down) < 0.05) return turns;
        const double way = right < 0 ? -1 : 1, lies = beyond(angle(s, down, end_), right);
        return way * std::min(turns * way, std::max(1.75 - lies, std::min(2.5 - lies, turns * way - (most - 0.95))));
    }
    // An angle toward the side of the stick. One that has swung past the back of it counts on, so the board comes back the way it went.
    static double beyond(double angle, double right) {
        const double a = right < 0 ? -angle : angle;
        return a < -2 ? a + 6.283185307 : a;    }

private:
    int end_ = 0;
    bool ready_ = false, rolling_ = false;
    double points_ = 0, off_ = 0;
    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};

}  // namespace board
