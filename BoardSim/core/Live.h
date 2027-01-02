// Changing a level while somebody is in the middle of it, for development. Standard C++17, no engine dependency.
//
// Two things are needed for that. A hill that is built again has to leave its rider where they were, and whoever makes the
// change has to know what "that jump" is. `LiveRide` remembers the last stretch of the ride and does both: `leave` says where a
// rider goes on, which `Standing::on` finds on the new hill, and `tell` puts into words where they are and what stands around them, in the numbers of the level file.
#pragma once
#include "Practice.h"
#include <deque>

namespace board {

// Where somebody is, seen from the run, so that it still means something once the run is another one.
struct Standing {
    State state;
    double off = 0;      // m to the right of the middle of the run
    double over = 0;     // and above the ground
    double way = 0;      // the run's direction there, rad
    static double wayOf(const Course& c, double x) { return std::atan2(c.trackCentre(x + 1) - c.trackCentre(x - 1), 2); }
    static Standing of(const State& s, const Course& c) { return {s, s.pos.y - c.trackCentre(s.pos.x), s.pos.z - c.under(s.pos).point.z, wayOf(c, s.pos.x)}; }

    // The same on another hill. A spot that something stands on now gives way to the nearest free one, up the hill rather than down.
    State on(const Course& c) const {
        State s = state;
        const double x = std::max(1.0, std::min(c.length - 12, s.pos.x)), y = c.trackCentre(x) + off;
        const bool past = state.pos.x > c.length;  // beyond the finish nothing is built
        Vec3 at{past ? state.pos.x : x, past ? c.trackCentre(state.pos.x) + off : y, 0};
        if (!past && !Practice::fits(c, at.x, at.y)) {
            double least = 1e9;
            for (double back = 0; back <= 40; back += 1) for (double aside = -12; aside <= 12; aside += 1) {
                const double tx = x - back, ty = c.trackCentre(std::max(1.0, tx)) + off + aside, far = back + 0.8 * std::fabs(aside);
                if (far < least && Practice::fits(c, tx, ty)) { least = far; at.x = tx; at.y = ty; }
            }
        }
        const Ground g = c.sample(at.x, at.y);
        const double turn = wayOf(c, at.x) - way, cs = std::cos(turn), sn = std::sin(turn);
        const auto turned = [&](const Vec3& v) { return Vec3{v.x * cs - v.y * sn, v.x * sn + v.y * cs, v.z}; };
        s.vel = turned(s.vel);
        s.heading = turned(s.heading);
        s.pos = {at.x, at.y, g.point.z + (s.airborne ? std::max(0.0, over) : 0)};
        if (!s.airborne) {
            const double speed = length(s.vel);
            const Vec3 along = onPlane(s.vel, g.normal);
            s.vel = speed > 1e-6 && length(along) > 1e-6 ? along * (speed / length(along)) : Vec3{};
            const Vec3 nose = onPlane(s.heading, g.normal);
            if (length(nose) > 1e-6) s.heading = nose * (1 / length(nose));
            s.up = s.used = g.normal;
            s.load = -1;  // as at a start: the legs find out what they carry
            s.sink = s.noseSink = s.tailSink = 0;
        }
        return s;
    }
};

class LiveRide {
public:
    static constexpr double keeps = 25;     // s that it goes back
    static constexpr double before = 4.0;   // s ahead of a fall that its rider is put back to
    static constexpr double each = 0.25;

    void clear() { steps_.clear(); clock_ = 0; }
    // Every frame of a ride.
    void note(const State& s, const Course& c, double dt) {
        clock_ += dt;
        if (!steps_.empty() && std::hypot(s.pos.x - steps_.back().at.state.pos.x, s.pos.y - steps_.back().at.state.pos.y) > 12) clear();  // put somewhere else
        if (s.fall != Fall::None || s.seated || s.walks()) return;
        if (!steps_.empty() && clock_ - steps_.back().when < each) return;
        steps_.push_back({Standing::of(s, c), clock_});
        while (clock_ - steps_.front().when > keeps) steps_.pop_front();
    }

    // Where they are to go on, taken before the hill goes: right where they are, or after a fall a few seconds ahead of it.
    Standing leave(const State& s, const Course& was) const {
        if (s.fall == Fall::None && !s.seated && !s.walks()) return Standing::of(s, was);
        for (size_t i = steps_.size(); i-- > 0;) {
            const Standing& at = steps_[i].at;
            if (i == 0 || (steps_.back().when - steps_[i].when >= before && !at.state.airborne && at.state.strain < 0.6)) return at;
        }
        State fresh;  // nothing is known of the ride
        fresh.pos = s.pos;
        return Standing::of(fresh, was);
    }

    // All that somebody has to know who hears "make that one bigger", and can't see the hill. Places are as in the level file.
    std::string tell(const State& s, const Course& c, const Layout& l, const std::string& file) const {
        std::string t = "File: " + file + "\n";
        const OwnLevel* own = riddenLevel(c.id);
        const auto place = [&](double at) { return num(own ? own->told(at) : at); };  // as the file counts it
        if (own && !own->alongs.empty()) t += "This level has a \"route\": every x below is metres along it, as in the file. An off below is measured straight to the side, so where the run goes across the hill it is larger than the one in the file, which is square to the run.\n";
        const double x = s.pos.x, off = s.pos.y - l.line(x), speed = length(s.vel);
        t += "Rider: x " + place(x) + ", off " + num(off) + " (" + side(off) + "), " + num(speed * 3.6) + " km/h" + (s.airborne ? ", in the air, " + num(std::max(0.0, s.pos.z - c.under(s.pos).point.z)) + " m up" : "") + ". The run there is " + num(2 * l.half(x)) + " m wide and " + num(c.pitchAt(x)) + " degrees steep. The finish is at " + place(l.length) + ".\n";
        if (s.fall != Fall::None) t += std::string("They have just fallen: ") + fell(s.fall) + ".\n";
        if (const int on = c.wayAt(s.pos.x, s.pos.y); on >= 0) t += std::string("They are on the side trail \"") + c.ways()[size_t(on)].name + "\".\n";

        t += "\nThe last seconds of the ride, newest last (seconds ago, x, off, km/h):\n";
        double said = -1e9;
        for (const Step& p : steps_) if (p.when - said > 0.95) {
            said = p.when;
            t += num(clock_ - p.when) + " s: " + place(p.at.state.pos.x) + ", " + num(p.at.off) + ", " + num(length(p.at.state.vel) * 3.6) + (p.at.state.airborne ? " in the air" : "") + "\n";
        }

        t += "\nThe run from here (x, degrees steep, m wide, how far the middle goes to the right in the next 20 m):\n";
        for (double at = std::max(0.0, std::floor(x / 20) * 20 - 40); at <= std::min(l.length, x + 200); at += 20) t += place(at) + ": " + num(c.pitchAt(at)) + ", " + num(2 * l.half(at)) + ", " + num(l.line(at + 20) - l.line(at)) + "\n";

        t += "\nWhat is built around here, from the top down:\n";
        std::vector<std::pair<double, std::string>> all = around(c, l);
        std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        int count = 0;
        for (const auto& [at, what] : all) if (at > x - 120 && at < x + 250 && ++count <= 60) t += "- x " + place(at) + " (" + (at < x ? num(x - at) + " m back up the hill" : num(at - x) + " m ahead") + "): " + what + "\n";
        if (count == 0) t += "nothing\n";
        return t;
    }

private:
    struct Step { Standing at; double when; };
    std::deque<Step> steps_;
    double clock_ = 0;

    static std::string num(double v) {
        char t[32];
        std::snprintf(t, sizeof t, std::fabs(v) < 20 ? "%.1f" : "%.0f", v);
        return std::string(t) == "-0.0" ? "0.0" : t;
    }
    static std::string side(double off) { return std::fabs(off) < 0.5 ? "in the middle" : num(std::fabs(off)) + " m " + (off < 0 ? "left" : "right") + " of the middle"; }
    static const char* fell(Fall f) {
        switch (f) {
        case Fall::WashedOut: return "leaned too far and slid out";
        case Fall::OverEdged: return "thrown to the outside of a turn";
        case Fall::CaughtEdge: return "caught an edge";
        case Fall::Crumpled: return "landed or hit a bump too hard for the legs";
        case Fall::Collided: return "ran into something";
        case Fall::OverNose: return "went over the nose";
        default: return "went down";
        }
    }

    static std::vector<std::pair<double, std::string>> around(const Course& c, const Layout& l) {
        std::vector<std::pair<double, std::string>> all;
        const auto add = [&](double x, const std::string& what) { all.push_back({x, what}); };
        const OwnLevel* own = riddenLevel(c.id);
        const auto place = [&](double x) { return num(own ? own->told(x) : x); };
        const auto at = [&](double x, double y) { return "off " + num(y - l.line(x)); };
        for (const FlowJump& j : l.jumps) add(j.lip, "a jump (jumps), " + at(j.lip, j.y) + ", " + num(j.shape.high) + " m high, " + num(2 * j.half) + " m wide");
        for (const Table& t : l.tables) add(t.lip, "a tabletop (tabletops), " + at(t.lip, t.y) + ", " + num(t.height) + " m high, deck " + num(t.knuckle - t.lip) + " m");
        for (const Notch& n : l.notches) add(n.x, "a gap to jump (gaps), " + num(n.gap) + " m");
        for (const Ledge& e : l.ledges) add(e.x, "a cliff (cliffs), from off " + num(e.y0 - l.line(e.x)) + " to " + num(e.y1 - l.line(e.x)) + ", " + num(e.height) + " m high");
        for (const Rollers& r : l.rollers) add(r.x0, std::to_string(r.count) + " rollers (rollers), " + num(r.height) + " m high, down to x " + place(r.x0 + r.length()));
        for (const Moguls& m : l.moguls) add(m.x0, "moguls (moguls), down to x " + place(m.x1));
        for (const Pillow& p : l.pillows) add(p.x, "a powder pillow (pillows), " + at(p.x, p.y) + ", " + num(p.high) + " m high");
        for (const Rib& r : l.ribs) add(r.x0, "a spine of snow (spines), " + at(r.x0, r.y0) + ", down to x " + place(r.x1));
        for (const Mound& m : l.mounds) add(m.x, std::string(m.height < 0 ? "a hollow" : "a mound") + " (mounds), " + at(m.x, m.y) + ", " + num(m.height) + " m");
        for (const Pipe& p : l.pipes) add(p.x0, "a halfpipe (pipes), " + at(p.x0, p.y) + ", down to x " + place(p.x1));
        for (const Quarter& q : l.quarters) add(q.x0, std::string(q.faces ? "a quarter pipe" : "a spine jump") + ", down to x " + place(q.x1));
        for (const Brink& b : l.brinks) add(b.x0, std::string("an open edge (drops) on the ") + (b.side > 0 ? "right" : "left") + ", " + num(b.deep) + " m deep, down to x " + place(b.x1));
        for (const Island& i : l.islands) add(i.x, std::string("an island of trees (islands) on the ") + (i.side > 0 ? "right" : "left"));
        for (const Way& w : l.ways) { add(w.x0, std::string("the side trail \"") + w.name + "\" leaves, on the " + (w.line((w.x0 + w.x1) / 2) > l.line((w.x0 + w.x1) / 2) ? "right" : "left") + " (down to x " + place(w.x1) + ")"); add(w.x1, std::string("the side trail \"") + w.name + "\" is back"); }
        for (const Bit& b : l.bits) add(b.x, std::string(Bit::called(b.kind)) + ", " + Bit::forms(b.kind)[size_t(b.form)] + " (features, tunnels, or by itself from scatter), " + at(b.x, b.y) + ", " + num(b.high) + " m high, " + num(2 * b.half) + " m wide");
        for (const Sight& s : l.sights) if (s.kind != Sight::BlackIce) add(s.x, "something to look at (sights), off " + num(s.off));
        for (const Charge& q : l.charges) add(q.x, "dynamite (dynamite), " + at(q.x, q.y));
        for (const Feature& f : c.features) {
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
            if (f.kind == Feature::Box || f.kind == Feature::Rail) add(f.x0, std::string(f.kind == Feature::Box ? "a box (boxes), " : "a rail (rails), ") + at(f.x0, y) + ", " + num(f.x1 - f.x0) + " m long, " + num(f.height) + " m high");
            else if (f.kind == Feature::Ramp) add(f.x1, "a kicker (kickers), " + at(f.x1, y) + ", " + num(f.height) + " m high");
            else if (f.kind == Feature::Rock) add(f.x0, "bare rock (rockBeds), " + at(x, y));
            else if (f.kind == Feature::Boulder && f.drawn) add(x, "a boulder, " + at(x, y));
            else if (f.kind == Feature::Trunk && std::fabs(y - l.line(x)) < l.half(x)) add(x, "a tree in the run, " + at(x, y));
        }
        return all;
    }
};

}  // namespace board
