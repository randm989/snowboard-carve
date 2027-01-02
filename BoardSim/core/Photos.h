// The photographers beside a run (Layout::photographers): when each of them takes the player's picture, and where the camera points.
// And the end of a run, where the rider coasts to a stop by themselves while the player looks through the pictures.
// Standard C++17, no engine dependency. Who they are and how they look is in PhotoCrew.h.
//
// A photographer knows two things: what has to be in the picture besides the rider, and that they want the rider in the air, standing
// out against the sky. So once somebody leaves the snow they work out where that flight will go, pick the moment in it when there is
// the most sky round the rider, and wait for that. Some press once more right after, zoomed in on the rider. Whoever goes round without a jump is taken as they pass, and whoever falls there is taken once more.
//
// On other spots they want a turn, and press as it is at its hardest, or whoever shoots out of a chute, with the snow they threw up behind them.
//
//     if (const Photo* p = photos.step(course, state, tune, dt))    each step: take it now, as number p->slot
#pragma once
#include "Courses.h"
#include "Pilot.h"
#include "RideClock.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace board {

// What the camera saw when the button was pressed. The host makes a picture of it.
struct Photo {
    Vec3 eye, target;
    double fov = 30;           // from top to bottom, degrees
    double shape = 0.8;        // width over height
    int by = 0;                // which of the photographers
    enum Kind { Flying, Passing, Fallen, Closer, Carving, Trailing } kind = Flying;
    double good = 0;           // how much there is to see, to choose between them
    int slot = 0;              // the number that the host and the menus know it by. A better one may take over that of another
    double closeness() const { return std::min(1.0, std::tan(fov / 114.59) / 0.7); }  // how much closer things look than to the player, for Riders::lens
    std::string name() const { return painting(size_t(slot)); }
    static std::string painting(size_t number) { return "photo" + std::to_string(number); }  // what the menus call it, see ui::paintings()
};

class Photos {
public:
    static constexpr size_t most = 5;        // that the player is shown of one run. With more taken, the best
    static constexpr double eyes = 1.6;      // m over the snow
    static constexpr double zooms = 0.15;    // s from the wide picture to the closer one. The hosts make one picture a frame, so not at once
    std::vector<Photo> album;                // of this run, the first one first
    std::vector<Vec3> others;                // where everybody else is, set each frame: nobody is taken from behind somebody's back

    void clear() { album.clear(); again(); }  // at the top, or on another run
    void again() { near_ = -1; }              // back at a saved spot: the pictures so far are kept

    const Photo* step(const Course& c, const State& s, const Tuning& tune, double dt) {
        const auto& all = c.photographers();
        if (all.empty()) return nullptr;
        if (near_ < 0) {
            for (size_t i = 0; i < all.size(); ++i) if (inside(all[i], s.pos)) near_ = int(i);
            if (near_ < 0) return nullptr;
            taken_ = fell_ = false;
            due_ = zoom_ = -1;
            down_ = hardest_ = 0;
            if (s.fall != Fall::None) fell_ = true;
        }
        const Photographer& p = all[size_t(near_)];
        if (!inside(p, s.pos)) { near_ = -1; return nullptr; }
        if (s.fall != Fall::None && !s.rising) {
            down_ += dt;
            if (!fell_ && down_ > 0.6) { fell_ = taken_ = true; return take(c, s, Photo::Fallen, 2.5); }
            return nullptr;
        }
        if (zoom_ >= 0 && s.airborne && s.airTime >= zoom_) { zoom_ = -1; return take(c, s, Photo::Closer, flies_ - 1.5); }
        if (taken_) return nullptr;
        if (p.wants == Photographer::Trail) {
            if (s.pos.x < p.passes || !clear(c, p, s)) return nullptr;
            taken_ = true;
            return take(c, s, Photo::Trailing, 2 + 0.2 * length(s.vel));
        }
        if (p.wants == Photographer::Carve) {
            const double hard = s.airborne ? 0 : carved(s);
            hardest_ = std::max(hardest_, hard);
            const bool past = s.pos.x >= p.passes;
            if ((!past && (hardest_ < 1.5 || hard > 0.93 * hardest_)) || !clear(c, p, s)) return nullptr;
            taken_ = true;
            if (hardest_ < 1.5) return take(c, s, Photo::Passing, 1);
            return take(c, s, Photo::Carving, 1.5 + 0.45 * hardest_);
        }
        if (s.airborne) {
            // Worked out again every tenth of a second, because a rider who tucks or flips doesn't fly quite as a stone does.
            if (due_ < 0 || s.airTime > planned_ + 0.1) { planned_ = s.airTime; due_ = best(c, p, s, tune.gravity, flies_); }
            if (due_ >= 0 && s.airTime >= due_ && !behind(eyeOf(c, p), s.pos)) { taken_ = true; if (p.closer > 0) zoom_ = s.airTime + zooms; return take(c, s, Photo::Flying, flies_); }
        } else {
            due_ = -1;
            if (s.pos.x > p.passes && !behind(eyeOf(c, p), s.pos)) { taken_ = true; return take(c, s, Photo::Passing, 1); }
        }
        return nullptr;
    }

    static bool seen(const Course& c, const Photographer& p, const State& s) { return sky(c, eyeOf(c, p), s.pos + Vec3{0, 0, 0.5}) > -1; }
    // Whether somebody else is between the lens and the rider, or so close beside that line that they would be big in the picture.
    bool behind(const Vec3& eye, const Vec3& at) const {
        const Vec3 to = at + Vec3{0, 0, 0.9} - eye;
        const double away = length(to);
        for (const Vec3& o : others) {
            const Vec3 d = o + Vec3{0, 0, 0.9} - eye;
            const double deep = dot(d, to) / std::max(0.1, away);
            if (deep > 0 && deep < 0.85 * away && length(d - to * (deep / away)) < 3.2 * deep / away + 0.8) return true;
        }
        return false;
    }
    bool clear(const Course& c, const Photographer& p, const State& s) const { return seen(c, p, s) && !behind(eyeOf(c, p), s.pos); }
    // How hard somebody is turning, for the eye: how far over they are, and how fast.
    static double carved(const State& s) {
        const Vec3 body = s.up * std::cos(s.lean) + cross(s.up, s.heading) * std::sin(s.lean);
        return (std::acos(std::max(-1.0, std::min(1.0, body.z))) - 0.3) * length(s.vel);
    }

    static Vec3 eyeOf(const Course& c, const Photographer& p) { return {p.x, p.y, c.hill(p.x, p.y) + eyes}; }

    // The hill as it is seen: with the snow that hangs out over the edge of a cliff (Scenery::buildCliffs), which nobody can stand on.
    static double snow(const Course& c, double x, double y) {
        const double z = c.hill(x, y);
        for (const Ledge& e : c.ledges()) {
            if (!e.crag || y <= e.y0 || y >= e.y1) continue;
            const double past = x - e.lip(y), size = 1.3 * std::min(1.0, e.tall(y) / 4.5);
            if (past > -0.35 && past < 1.5 * size) return std::max(z, c.hill(e.lip(y) - 0.35, y) - 0.3 * past * past / size);
        }
        return z;
    }

    // How far a spot stands out over whatever is behind it, seen from there: rad above the hill's outline, less than 0 in front of snow, -1 if hidden.
    static double sky(const Course& c, const Vec3& eye, const Vec3& at) {
        const double dx = at.x - eye.x, dy = at.y - eye.y, flat = std::max(0.5, std::hypot(dx, dy)), up = (at.z - eye.z) / flat;
        double skyline = -10;
        for (double r = 3; r < flat + 90; r += r < flat - 9 ? 4 : r < flat + 6 ? 0.5 : 2.5) {  // closely by the edge they came off
            const double rises = (snow(c, eye.x + dx * r / flat, eye.y + dy * r / flat) - eye.z) / r;
            if (r < flat - 0.3 && rises > up) return -1;
            if (r > flat) skyline = std::max(skyline, rises);
        }
        return std::atan(up) - std::atan(skyline);
    }

    // The rider alone, and so much of what is round them.
    static Photo zoomed(const Course& c, const Photographer& p, const State& s) {
        Photo out;
        out.eye = eyeOf(c, p);
        out.shape = p.shape;
        out.target = s.pos + s.up * 0.9 - Vec3{0, 0, 0.12 * p.closer};  // more of the cliff than of the sky
        out.fov = 2 * std::atan(p.closer / 2 / std::max(1.0, length(out.target - out.eye))) * 57.29578;
        return out;
    }

    // Everything that has to be in it, with the rider, as close as that allows.
    static Photo frame(const Course& c, const Photographer& p, const State& s) {
        Photo out;
        out.eye = eyeOf(c, p);
        out.shape = p.shape;
        std::vector<Vec3> in;
        const Vec3 body = s.pos + s.up * 0.9;
        for (const Vec3& by : {Vec3{0, 0, 2.6}, Vec3{0, 0, -1.3}, Vec3{1.3, 1.3, 0}, Vec3{-1.3, -1.3, 0}, Vec3{1.3, -1.3, 0}, Vec3{-1.3, 1.3, 0}}) in.push_back(body + by);
        if (p.shows.empty()) {  // the snow under them, so that one sees how high they are, and what they leave behind
            in.push_back({s.pos.x, s.pos.y, std::max(c.hill(s.pos.x, s.pos.y), s.pos.z - 3.5)});
            if (p.wants != Photographer::Air) in.push_back(body - unit(s.vel) * 3);
        }
        const size_t own = in.size();
        for (const Vec3& v : p.shows) in.push_back({v.x, v.y, c.hill(v.x, v.y) + v.z});
        for (;;) {
            out.target = body;
            double high = 0, wide = 0;
            for (int pass = 0; pass < 6; ++pass) {  // turns until as much is left over on one side as on the other
                const Vec3 f = unit(out.target - out.eye), r = unit(cross({0, 0, 1}, f)), u = cross(f, r);
                double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
                for (const Vec3& v : in) {
                    const Vec3 d = v - out.eye;
                    const double z = std::max(0.5, dot(d, f)), x = dot(d, r) / z, y = dot(d, u) / z;
                    x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
                }
                wide = (x1 - x0) / 2; high = (y1 - y0) / 2;
                out.target = out.eye + (f + r * ((x0 + x1) / 2) + u * ((y0 + y1) / 2)) * length(body - out.eye);
            }
            out.fov = 2 * std::atan(std::max(1.07 * std::max(high, wide / p.shape), 0.5 * p.high / length(body - out.eye))) * 57.29578;
            if (out.fov < 72 || in.size() <= own) break;
            size_t far = own;  // too much to ask from there: does without what is furthest from the rider
            for (size_t i = own; i < in.size(); ++i) if (length(in[i] - body) > length(in[far] - body)) far = i;
            in.erase(in.begin() + std::ptrdiff_t(far));
        }
        out.fov = std::max(7.0, std::min(85.0, out.fov));
        return out;
    }

private:
    int near_ = -1;
    bool taken_ = false, fell_ = false;
    double flies_ = 0, hardest_ = 0;  // what the jump or the turn is worth so far
    double due_ = -1, zoom_ = -1, planned_ = 0, down_ = 0;  // s in the air: when to press, when to press again, and when the first was worked out

    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    static bool inside(const Photographer& p, const Vec3& at) { return at.x > p.x0 && at.x < p.x1 && at.y > p.y0 && at.y < p.y1; }

    const Photo* take(const Course& c, const State& s, Photo::Kind kind, double good) {
        int slot = int(album.size());
        if (album.size() >= most) {
            size_t least = 0;
            for (size_t i = 1; i < album.size(); ++i) if (album[i].good < album[least].good) least = i;
            if (album[least].good >= good) return nullptr;
            slot = album[least].slot;
            album.erase(album.begin() + std::ptrdiff_t(least));
        }
        const Photographer& p = c.photographers()[size_t(near_)];
        Photo one = kind == Photo::Closer ? zoomed(c, p, s) : frame(c, p, s);
        one.by = near_;
        one.kind = kind;
        one.good = good;
        one.slot = slot;
        album.push_back(one);
        return &album.back();
    }
    // When in the flight to press, in s since it began, or less than 0 for a hop that isn't worth it.
    static double best(const Course& c, const Photographer& p, const State& s, double gravity, double& good) {
        const Vec3 eye = eyeOf(c, p);
        Vec3 at = s.pos, goes = s.vel;
        double when = -1, top = -1e9, t = 0, out = std::hypot(goes.x, goes.y) * s.airTime;
        for (; t < 5; t += 0.05) {
            if (t > 0.1 && at.z < c.hill(at.x, at.y) + 0.2) break;
            out += std::hypot(goes.x, goes.y) * 0.05;
            if (const double since = s.airTime + t; since > 0.2 && at.z > snow(c, at.x, at.y) + 0.1) {  // out of the snow that hangs over the edge
                // All of them against the sky is what counts, and some room round that is better still. Then that they are well away from the
                // lip, and how high they are: with no sky behind any of it, the top of the flight is the moment.
                const double clear = sky(c, eye, at) * length(at - eye);  // m, from the board up
                const double worth = std::min(clear, 1.0) + 0.15 * std::min(std::max(0.0, clear - 1), 4.0) + 0.6 * std::min(1.0, out / 3) + 0.15 * (at.z - s.pos.z);
                if (worth > top) { top = worth; when = since; }
            }
            at = at + goes * 0.05;
            goes.z -= gravity * 0.05;
        }
        good = 2 + 2 * (s.airTime + t) + std::max(0.0, std::min(1.0, top));
        return s.airTime + t < 0.5 ? -1 : when;
    }
};

// Past the finish of a run there is nothing left to ride, so the rider does it themselves: straight on, and slower, until they stand.
class RunOut {
public:
    // Ask each step, and give the ride these hands while it is so.
    bool on(const Course& c, const State& s, double finish) {
        if (finish > 0 && !c.mountain && s.pos.x > c.length) return true;
        hands_.reset();
        rests_ = false;
        return false;
    }
    Input ride(const Course& c, const State& s, double dt) {
        if (s.fall != Fall::None) return {};
        if (!hands_) {
            PilotOptions o;
            const double aside = s.pos.y - c.trackCentre(s.pos.x);
            o.lane = [&c, aside](double x) { return c.trackCentre(x) + aside; };
            Skill k = skills::expert;
            k.weave = 0;
            hands_.emplace(c, k, 9, o);
        }
        hands_->halt = true;
        return (*hands_)(s, dt);
    }
    // After the step.
    void slow(State& s, double dt) {
        if (s.fall != Fall::None || s.airborne || !hands_) return;
        const double v = length(s.vel);
        if (v >= 0.35 && !rests_) s.vel = s.vel * std::max(0.0, std::exp(-0.6 * dt) - 1.5 * dt / v);  // the second part is for the last of it: a slope would have them creep on for ever
        else { if (!rests_) rest_ = s.pos; rests_ = true; s.pos = rest_; s.vel = {}; }
    }
    void clear() { hands_.reset(); rests_ = false; }  // before the course goes

private:
    std::optional<Pilot> hands_;
    bool rests_ = false;
    Vec3 rest_;
};

}  // namespace board
