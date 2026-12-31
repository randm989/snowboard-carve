// The friends on the hill as the player sees them: their bodies, their tracks and the snow they move, all
// worked out here from the moments they send (Friends.h). Drawn with the other riders, in the same ink;
// only their scarves are coloured, a different one for each (Scarves.h). They pass through each other, since each machine sees the
// others a little late and could never agree on who hit whom. Standard C++17.
#pragma once
#include "Friends.h"
#include "Riders.h"
#include "RiderSnow.h"
#include <map>

namespace board {

class Company {
public:
    struct Member {
        Friend ride;
        rider::Animator body;
        rider::Outfit outfit;
        Snow::Wake wake;
        double sink = 0;
        std::vector<Limb> limbs;  // where a fallen body was in the last picture
        Vec3 head;    // the top of it, as last drawn
        Vec3 before;  // where they were a step ago
    };

    double liftClock = 0;  // the time of the chairs, from the host. Theirs are the same to within a few tenths of a second

    bool alike = false;  // with only one other, who then looks as they do on their own screen, but for the scarf
    void clear() { all_.clear(); }
    void leave(int who) { all_.erase(who); }
    // The colour somebody goes by, from Scarves.h. It can be told before they turn up.
    void dye(int who, int color) {
        dyes_[who] = color;
        const auto f = all_.find(who);
        if (f != all_.end()) f->second.outfit.scarf = color;
    }
    // Where to write a name over somebody, if they can be seen here at all. `there` is how much of them shows, 0 to 1.
    bool spot(int who, Vec3& head, double& there) const {
        const auto f = all_.find(who);
        if (f == all_.end() || !f->second.ride.here()) return false;
        head = length(f->second.head - f->second.ride.state().pos) < 5 ? f->second.head : f->second.ride.state().pos + Vec3{0, 0, 1.9};
        there = f->second.ride.strength();
        return true;
    }
    const std::map<int, Member>& members() const { return all_; }

    // For going to a friend: where they are as they are seen here, which way they go and how fast. Where
    // they have just been is the one place nearby that is sure to be clear.
    bool find(int who, Vec3& at, Vec3& way, double& speed) const {
        const auto f = all_.find(who);
        if (f == all_.end() || !f->second.ride.here()) return false;
        const State& s = f->second.ride.state();
        const double fast = std::hypot(s.vel.x, s.vel.y);
        way = fast > 1 ? Vec3{s.vel.x / fast, s.vel.y / fast, 0} : Vec3{1, 0, 0};
        at = s.pos - way * std::min(2.5, fast * 0.4);  // just behind, where they have come from
        speed = std::max(2.0, std::min(12.0 * ridePace, fast));
        return true;
    }

    // A place of the player's own at or beside `at`, facing `way`: a few metres from everybody in sight, with
    // clear snow around it and ahead. Friends who start together do not see each other yet, so each counts
    // to their own `seat`, the same on every machine.
    Vec3 beside(const Course& c, const Vec3& at, const Vec3& way, int seat) const {
        const double long_ = std::hypot(way.x, way.y);
        const Vec3 on = long_ > 0 ? Vec3{way.x / long_, way.y / long_, 0} : Vec3{1, 0, 0}, across{-on.y, on.x, 0};
        const double level = c.hill(at.x, at.y);
        std::vector<Vec3> places;
        for (int row = 0; row < 8 && int(places.size()) < seat + 16; ++row)
            for (int i = 0; i < 5; ++i) {
                const double side = (i % 2 ? 1 : -1) * apart * ((i + 1) / 2) + (row % 2 ? apart / 2 : 0);
                const Vec3 p = at + on * (row * 5.0) + across * side;
                bool good = c.clear(p.x, p.y, 1.2) && std::fabs(c.hill(p.x, p.y) - level) < 0.5 * std::hypot(side, row * 5.0) + 0.1;
                if (!c.mountain) good = good && std::fabs(p.y - c.trackCentre(p.x)) < c.trackHalf(p.x) - 1;
                for (double d = 2; d <= 6; d += 2) good = good && c.clear(p.x + on.x * d, p.y + on.y * d, 0.8);
                if (good || (row == 0 && i == 0)) places.push_back(p);
            }
        for (size_t i = 0; i < places.size(); ++i) {
            const Vec3& p = places[(size_t(seat) + i) % places.size()];
            bool taken = false;
            for (const auto& m : all_) if (m.second.ride.here()) { const Vec3& o = m.second.ride.state().pos; taken = taken || std::hypot(o.x - p.x, o.y - p.y) < 2; }
            if (!taken) return p;
        }
        return at;
    }

    // A packet from somebody. `who` is a small number that stays theirs. `beside`: they ride on this same computer.
    void receive(int who, const uint8_t* data, size_t size, double now, bool beside = false) {
        const auto f = all_.find(who);
        Member& m = f != all_.end() ? f->second : all_[who];
        if (f == all_.end()) { m.outfit = clothes(who); const auto d = dyes_.find(who); m.outfit.scarf = d != dyes_.end() ? d->second : -1; }
        if (beside) m.ride.tune.beside();
        m.ride.receive(data, size, now);
    }

    // After each step of the player's ride. Before Riders::step or after, it makes no difference.
    void step(double now, double dt, const Course& course, Riders& riders, Snow& snow) {
        for (auto& each : all_) {
            Member& m = each.second;
            m.before = m.ride.state().pos;
            m.ride.step(now, dt, &course);
            if (!m.ride.here()) continue;
            if (m.ride.state().seated) m.ride.hold(seatNear(course, m.ride.state()));
            const State& s = m.ride.state();
            if (m.ride.moved()) { m.wake = {}; m.limbs.clear(); m.sink = 0; m.body.reset(); m.before = s.pos; }
            Ground g = course.sample(s.pos.x, s.pos.y);
            g.rut = s.rut;  // of the track they ride in, which they felt themselves
            g.surface.depth = std::max(0.0, g.surface.depth + std::min(0.0, s.rut));
            const bool near = snow.reaches(s.pos.x, s.pos.y, 1);
            const double deep = near ? snow.other(m.wake, s, tuning_, g, dt) : s.sink + s.rut;  // further off the ride itself says how deep, and no track is drawn that they could lie in
            if (s.fall != Fall::None && !s.airborne) m.sink += (Snow::lying(g.surface) - m.sink) * dt / 0.25;  // as the player does
            else m.sink += (deep - m.sink) * dt / 0.05;
            riders.trails.note(Trails::guests + each.first, s, tuning_, g, near);
        }
    }
    // Once a frame, after Riders::draw, which it adds to. `blend` is how far the frame is between the last two steps.
    void draw(Riders& riders, Snow& snow, const Course& course, const Vec3& eye, const Vec3& way, double dt, double blend = 1) {
        for (auto& each : all_) {
            Member& m = each.second;
            if (!m.ride.here()) continue;
            State s = m.ride.state();
            s.pos = m.before + (s.pos - m.before) * blend;
            const double away = length(s.pos - eye);
            m.body.lively = false;  // that is the player's
            m.body.guest = true;
            m.body.scarf = away < 65;  // further off its ends are too small to see
            m.body.goofy = m.ride.moment().goofy;
            Tuning theirs = tuning_;
            Boards::fit(theirs, s.board, s.travel);  // a wide board on its edge holds them higher
            m.body.update(s, {0, 0, 0, m.ride.moment().twist}, theirs, dt, false, &course);
            rider::tumble(m.body, s, course, snow, dt, m.sink, m.limbs);
            const rider::BonePose& skull = m.body.pose[rider::Head];
            const Vec3 top = skull.pos + skull.turn * Vec3{0, 0, 0.3};
            m.head = s.pos + (s.heading * top.x + cross(s.up, s.heading) * top.y + s.up * top.z) * worn(m).tall;
            // Somebody lying down has a back or a board higher than the head, and a name should cover neither.
            if (s.fall != Fall::None)
                for (int b = rider::Board; b < rider::ScarfA1; ++b) { const Vec3& p = m.body.pose[size_t(b)].pos; m.head.z = std::max(m.head.z, s.pos.z + s.heading.z * p.x + cross(s.up, s.heading).z * p.y + s.up.z * p.z + 0.3); }
            if (away < riders.tune.ahead && dot(s.pos - eye, way) > -4) riders.drawGuest(m.body, worn(m), s, m.sink, snow, eye, m.ride.strength());
        }
    }

    // Everybody who is in a chair or has picked one, for LiftRide.
    template <class Seat> void seats(std::vector<Seat>& all) const {
        all.clear();
        for (const auto& m : all_) if (m.second.ride.here() && m.second.ride.state().chair >= 0) { const State& s = m.second.ride.state(); all.push_back({s.chair, s.seatSide, s.pos}); }
    }

private:
    // Seen late, they would hang beside their chair, so they go in the one that is nearest here.
    Vec3 seatNear(const Course& course, const State& s) const {
        Vec3 best = s.pos;
        double least = 9;
        for (const Lift& l : course.lifts()) {
            if (std::fabs(l.asideOf(s.pos.x, s.pos.y)) > 6) continue;
            for (int i = 0; i < l.chairs; ++i) {
                const Vec3 at = Lift::boardUnder(l.chairAt(i, liftClock), s.seatSide);
                if (length(at - s.pos) < least) { least = length(at - s.pos); best = at; }
            }
        }
        return best;
    }
    static constexpr double apart = 3;     // m between friends who start together
    std::map<int, Member> all_;
    std::map<int, int> dyes_;
    Tuning tuning_;

    // What the player wears, as near as an outfit comes to it.
    rider::Outfit worn(const Member& m) const {
        using O = rider::Outfit;
        if (!alike) return m.outfit;
        O o{1.00, 1.00, 0.08, 0.12, 0.42, 0.50, O::Pompom, O::Puffy, 0, false};
        o.scarf = m.outfit.scarf;
        return o;
    }
    // Told apart by shape and by light and dark too, not only by the scarf.
    static rider::Outfit clothes(int who) {
        using O = rider::Outfit;
        static const O sets[] = {
            {1.00, 1.00, 0.62, 0.08, 0.06, 0.10, O::Beanie, O::Baggy, 0, false},
            {0.95, 0.95, 0.07, 0.45, 0.62, 0.55, O::Helmet, O::Plain, 1, true},
            {1.04, 1.06, 0.30, 0.10, 0.62, 0.06, O::Pompom, O::Puffy, 2, false},
            {0.97, 0.98, 0.10, 0.62, 0.30, 0.30, O::Hood, O::Long, 3, false},
            {1.02, 1.00, 0.68, 0.30, 0.10, 0.06, O::Helmet, O::Puffy, 1, false},
            {0.93, 0.94, 0.20, 0.20, 0.66, 0.45, O::Pompom, O::Baggy, 0, true},
            {1.03, 1.04, 0.45, 0.06, 0.06, 0.62, O::Hood, O::Baggy, 2, true},
        };
        return sets[size_t(who % 7 + 7) % 7];
    }
};

}  // namespace board
