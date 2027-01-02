// The photographers beside a run (Layout::photographers): when each of them takes the player's picture, and where the camera points.
// And the end of a run, where the rider coasts to a stop by themselves while the player looks through the pictures.
// Standard C++17, no engine dependency. Who they are and how they look is in PhotoCrew.h.
//
// A photographer knows two things: what has to be in the picture besides the rider, and that they want the rider in the air, standing
// out against the sky. So once somebody leaves the snow they work out where that flight will go, pick the moment in it when there is
// the most sky round the rider, and wait for that. A rider alone in the snow is no picture (Josh, 2027-01-02): it takes in one or two other
// things that say what they are doing. Of a jump, where they took off and where they will land. Of a turn, the line they came along and
// where it leads. And where there is room left, a low sun or something that stands nearby (PhotoSights.h). Whoever goes round without a jump is taken as they pass, and whoever falls there is taken once more.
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
    enum Kind { Flying, Passing, Fallen, Carving, Trailing } kind = Flying;
    enum With { Takeoff = 1, Landing = 2, Line = 4, Sun = 8, Thing = 16, Asked = 32, Wild = 64 };
    int with = 0;              // what is in it besides the rider, and can be seen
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
    struct Sight { Vec3 foot; double tall, wide; };  // something that stands there
    std::vector<Photo> album;                // of this run, the first one first
    std::vector<Vec3> others;                // where everybody else is, set each frame: nobody is taken from behind somebody's back
    std::vector<Vec3> wild;                  // where animals are, set each frame: Life::wild
    std::vector<Sight> sights;               // of this run, near the photographers. See PhotoSights.h
    Vec3 sun;                                // the way to where it is painted, or nothing if it isn't there or too high

    void clear() { album.clear(); again(); }  // at the top, or on another run
    void again() { near_ = -1; }              // back at a saved spot: the pictures so far are kept

    const Photo* step(const Course& c, const State& s, const Tuning& tune, double dt) {
        const auto& all = c.photographers();
        if (all.empty()) return nullptr;
        if (!s.airborne) left_ = s.pos;
        if ((since_ += dt) > 0.1) { since_ = 0; came_.push_back(s.pos); if (came_.size() > 20) came_.erase(came_.begin()); }
        if (near_ < 0) {
            for (size_t i = 0; i < all.size(); ++i) if (inside(all[i], s.pos)) near_ = int(i);
            if (near_ < 0) return nullptr;
            taken_ = fell_ = false;
            due_ = -1;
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
            if (due_ < 0 || s.airTime > planned_ + 0.1) { planned_ = s.airTime; due_ = best(c, p, s, tune.gravity, flies_, lands_); }
            if (due_ >= 0 && s.airTime >= due_ && !behind(eyeOf(c, p), s.pos)) { taken_ = true; return take(c, s, Photo::Flying, flies_); }
        } else {
            due_ = -1;
            if (s.pos.x > p.passes && !behind(eyeOf(c, p), s.pos)) { taken_ = true; return take(c, s, Photo::Passing, 1); }
        }
        return nullptr;
    }

    static bool seen(const Course& c, const Photographer& p, const State& s) { return sky(c, eyeOf(c, p), s.pos + Vec3{0, 0, 0.2}) > -1; }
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

    // The rider, and what belongs to them. `off` is where they left the snow and `down` where they come back to it, for a jump. Everything goes in
    // as long as the rider doesn't get too small for it, what matters most first.
    Photo frame(const Course& c, const Photographer& p, const State& s, Photo::Kind kind) const {
        struct Shown { std::vector<Vec3> at; int what; double least; };  // how much of the picture's height a rider who stands has to keep, 0 to 1
        Photo out;
        out.eye = eyeOf(c, p);
        out.shape = p.shape;
        const Vec3 body = s.pos + s.up * 0.9, goes = unit({s.vel.x, s.vel.y, 0}), side{-goes.y, goes.x, 0};
        const double away = length(body - out.eye);
        std::vector<Vec3> in;
        for (const Vec3& by : {Vec3{0, 0, 1.7}, Vec3{0, 0, -1.3}, Vec3{1.2, 1.2, 0}, Vec3{-1.2, -1.2, 0}, Vec3{1.2, -1.2, 0}, Vec3{-1.2, 1.2, 0}}) in.push_back(body + by);
        const auto ground = [&](double x, double y) { return Vec3{x, y, c.hill(x, y)}; };
        const auto sees = [&](const Vec3& at) { return sky(c, out.eye, at + Vec3{0, 0, 0.6}) > -1; };
        std::vector<Shown> parts;
        if (!p.shows.empty()) {
            Shown all{{}, Photo::Asked, 0.05};
            for (const Vec3& v : p.shows) all.at.push_back(ground(v.x, v.y) + Vec3{0, 0, v.z});
            parts.push_back(all);
        }
        if (kind == Photo::Flying) {
            const Shown lands{{lands_ + side * 1.2, lands_ - side * 1.2, lands_ + goes * (p.shows.empty() ? 1.5 : 3.0)}, Photo::Landing, p.shows.empty() ? 0.07 : 0.055}, off{{left_ + side * 1.2, left_ - side * 1.2, left_ - goes * 1.5}, Photo::Takeoff, 0.07};
            if (sees(lands_)) parts.push_back(lands);
            if (sees(left_) || sees(left_ + Vec3{0, 0, 1.2})) parts.push_back(off);  // from below, the edge itself hides the snow on it
        } else {
            Shown line{{}, Photo::Line, 0.1};
            double gone = 0;
            for (size_t i = came_.size(); i-- > 0;) {  // as much of it as is a good 9 m long
                gone += length(came_[i] - (i + 1 < came_.size() ? came_[i + 1] : s.pos));
                if (gone > (p.wants == Photographer::Trail ? 13 : 9) || !sees(came_[i])) break;
                line.at.push_back(came_[i]);
            }
            if (gone > 4 && !line.at.empty()) { const Vec3 on = s.pos + goes * 2.5; line.at.push_back(ground(on.x, on.y)); parts.push_back(line); }
        }
        const Vec3 look = unit(body - out.eye);
        if (length(sun) > 0.5 && dot(unit(sun), look) > 0.75) {  // before anything else, because few photographers ever have it ahead of them
            const Vec3 at = out.eye + unit(sun) * 400;
            const Vec3 by = unit(cross({0, 0, 1}, sun)) * 30;  // with the ring that is painted round it
            if (sky(c, out.eye, at) > 0) parts.insert(parts.begin(), {{at + Vec3{0, 0, 30}, at + by, at - by}, Photo::Sun, 0.1});
        }
        // Birds going up, or a bear that looks on: the one nearest to the rider in the picture. Worth more than a tree.
        const Vec3* beast = nullptr;
        double by = std::cos(std::min(0.6, 9 / away));
        for (const Vec3& w : wild) {
            const Vec3 d = w - out.eye;
            const double far = length(d), cosine = dot(d, look) / std::max(1.0, far);
            if (cosine > by && far > 5 && far < 1.8 * away + 10 && sky(c, out.eye, w + Vec3{0, 0, 0.3}) > -1) { by = cosine; beast = &w; }
        }
        if (beast) { const double room = 1.4 * length(*beast - out.eye) / away; parts.push_back({{*beast + Vec3{0, 0, room}, *beast - Vec3{0, 0, 0.4}, *beast + Vec3{room, 0, 0}, *beast - Vec3{room, 0, 0}, *beast + Vec3{0, room, 0}, *beast - Vec3{0, room, 0}}, Photo::Wild, p.shows.empty() ? 0.1 : 0.055}); }
        // The thing nearest to the rider in the picture, that looks neither tiny nor overwhelming, and doesn't stand in front of them.
        const Sight* thing = nullptr;
        double most_ = 0.3;
        for (const Sight& it : sights) {
            const Vec3 d = it.foot + Vec3{0, 0, it.tall / 2} - out.eye;
            const double far = length(d), cosine = dot(d, look) / std::max(1.0, far), looks = it.tall / far * away;  // m, as tall as it would be where the rider is
            if (cosine < 0.8 || far < 6 || looks < 2 || looks > 9 || (far < away && cosine > std::cos(std::atan(2.2 / away) + it.wide / 2 / far))) continue;
            const double good = (cosine - 0.8) * 5 + 0.1 * std::min(4.0, looks);
            if (good > most_ && sky(c, out.eye, it.foot + Vec3{0, 0, 0.6 * it.tall}) > -1) { most_ = good; thing = &it; }
        }
        if (thing) parts.push_back({{thing->foot, thing->foot + Vec3{0, 0, thing->tall}}, Photo::Thing, kind == Photo::Flying ? 0.11 : 0.15});
        double needs = fit(out, in, body);
        for (const Shown& part : parts) {
            std::vector<Vec3> both = in;
            bool ahead = true;
            for (const Vec3& v : part.at) { both.push_back(v); ahead = ahead && dot(unit(v - out.eye), look) > 0.3; }
            Photo wider = out;
            if (!ahead) continue;
            const double then = fit(wider, both, body);
            if (1.8 / away / (2 * std::tan(wider.fov / 114.59)) < part.least) continue;
            wider.with |= part.what;
            out = wider;
            in = both;
            needs = then;
        }
        // Never closer than this, so that the hill around them is there too, and more of it if nothing stands nearby.
        const bool bare = !(out.with & (Photo::Thing | Photo::Sun | Photo::Asked | Photo::Landing));
        out.fov = std::max(out.fov, 2 * std::atan(0.5 * std::max(bare ? 11.0 : 7.5, p.high) / away) * 57.29578);
        out.fov = std::max(7.0, std::min(85.0, out.fov));
        // What is left over above and below goes to the mountains behind them rather than to the snow in front.
        const Vec3 f = unit(out.target - out.eye), up = cross(f, unit(cross({0, 0, 1}, f)));
        out.target = out.target + up * (0.5 * std::max(0.0, std::tan(out.fov / 114.59) - 1.07 * needs) * length(out.target - out.eye));
        return out;
    }

private:
    int near_ = -1;
    bool taken_ = false, fell_ = false;
    double flies_ = 0, hardest_ = 0;  // what the jump or the turn is worth so far
    double due_ = -1, planned_ = 0, down_ = 0;  // s in the air: when to press, and when that was worked out
    Vec3 left_, lands_;               // where this jump began, and where it will end
    std::vector<Vec3> came_;          // the last two seconds, every tenth of one
    double since_ = 0;

    // Turns the camera until as much is left over on one side as on the other, and sets the lens so that all of it is in.
    // Returns half of what it needs from top to bottom, a metre off.
    static double fit(Photo& out, const std::vector<Vec3>& in, const Vec3& body) {
        out.target = body;
        double high = 0, wide = 0;
        for (int pass = 0; pass < 6; ++pass) {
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
        out.fov = 2 * std::atan(1.07 * std::max(high, wide / out.shape)) * 57.29578;
        return high;
    }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    static bool inside(const Photographer& p, const Vec3& at) { return at.x > p.x0 && at.x < p.x1 && at.y > p.y0 && at.y < p.y1; }

    const Photo* take(const Course& c, const State& s, Photo::Kind kind, double good) {
        Photo one = frame(c, c.photographers()[size_t(near_)], s, kind);
        if (!one.with || (one.with == Photo::Line && kind != Photo::Trailing)) return nullptr;  // somebody alone in the snow
        good += 1.5 * ((one.with & Photo::Sun) > 0) + 0.3 * ((one.with & Photo::Thing) > 0) + 1.2 * ((one.with & Photo::Wild) > 0) + 0.5 * ((one.with & Photo::Landing) > 0 && (one.with & Photo::Takeoff) > 0);
        int slot = int(album.size());
        if (album.size() >= most) {
            size_t least = 0;
            for (size_t i = 1; i < album.size(); ++i) if (album[i].good < album[least].good) least = i;
            if (album[least].good >= good) return nullptr;
            slot = album[least].slot;
            album.erase(album.begin() + std::ptrdiff_t(least));
        }
        one.by = near_;
        one.kind = kind;
        one.good = good;
        one.slot = slot;
        album.push_back(one);
        return &album.back();
    }
    // When in the flight to press, in s since it began, or less than 0 for a hop that isn't worth it.
    static double best(const Course& c, const Photographer& p, const State& s, double gravity, double& good, Vec3& lands) {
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
        // Whoever brushes the face of a cliff on the way down goes on to its foot, and that is where the snow is that catches them.
        for (int i = 0; i < 60; ++i) {
            const double dx = c.hill(at.x + 0.5, at.y) - c.hill(at.x - 0.5, at.y), dy = c.hill(at.x, at.y + 0.5) - c.hill(at.x, at.y - 0.5), steep = std::hypot(dx, dy);
            if (steep < 1.1) break;
            at = at - Vec3{dx, dy, 0} * (0.5 / steep);
        }
        lands = {at.x, at.y, c.hill(at.x, at.y)};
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
