// A scripted rider, for judging levels and for the other people on the hill (Riders.h). It sees what a player sees (the line, solid things, ice,
// its own state and the balance marker) after a reaction delay, and answers with ordinary inputs.
// Its speeds, a skill's included, are in the ride's own time (Tuning::pace), where turning and braking are what they
// are at real gravity; its reactions and its body are in real time.
// Angles are in the travel frame: "right" is the rider's right whichever end of the board leads.
#pragma once
#include "Courses.h"
#include <functional>
#include <vector>

namespace board {

struct Skill {
    const char* name;
    double delay;          // reaction, s
    double noise;          // size of the wander in each input, 0..1 of full range
    double hand;           // fastest the thumbs move, full ranges per second
    double maxEdge;        // most tilt it will use, rad
    double lateral;        // hardest it likes to turn, g
    double speed;          // comfortable speed, m/s
    double look;           // how far ahead it looks, s
    double swing;          // fastest it swings the board across, rad/s
    double weave;          // how far it swings across a straight wide hill, m
    bool skid = true;      // can turn the board across to brake
    bool edges = true;     // uses its edges at all
};

namespace skills {
inline constexpr Skill beginner{"beginner", 0.25, 0.05, 3.0, 0.50, 0.35, 5.5, 1.3, 1.2, 2.0};
inline constexpr Skill intermediate{"intermediate", 0.18, 0.03, 4.0, 0.65, 0.55, 8.5, 1.2, 1.6, 4.0};
inline constexpr Skill expert{"expert", 0.12, 0.012, 6.0, 0.85, 0.80, 12.0, 1.1, 2.0, 5.0};
// Controls: an expert with one thing missing, to see what a level insists on.
inline constexpr Skill noBrakes{"no brakes", 0.12, 0.012, 6.0, 0.85, 0.80, 99.0, 1.1, 2.0, 5.0, false};
inline constexpr Skill noEdges{"no edges", 0.12, 0.012, 6.0, 0.85, 0.80, 12.0, 1.1, 2.0, 0.0, false, false};
}  // namespace skills

struct PilotOptions {
    std::function<double(double)> lane;  // y to ride at x, instead of the middle of the line
    bool handsOff = false;               // touches nothing
    double quickFeet = Tuning{}.quickFeet;  // of the ride it is given, as it knows its own feet
    double pace = Tuning{}.pace;         // of the ride it is given
    double sidecut = Tuning{}.sidecut;   // of the board it is on
    double steady = Tuning{}.steady;     // of the ride it is given
    double speed = 0;                    // instead of the skill's own, m/s
    int turn = 0;                        // it looks ahead once in 8 steps, and this is in which. A crowd takes turns, or all of it looks ahead in one picture
    bool precise = false;                // steers until it is on the metal or off the lip, where others are calm well before it, and comes to a jump at the speed it was told
    std::function<double(double)> middle, wide;  // the run at x and half its width, instead of the course's line
};

// Somebody else on the hill, as far as the pilot can tell: where, going which way, and how much room to leave.
struct Mover { double x, y, vx, vy, room; };

// Holds on to the course it is given. The numbers below were tuned by riding, not derived.
class Pilot {
public:
    double wantSpeed = 0, brake = 0;  // for reports: speed it is after, and how far across it wants the board, rad
    std::vector<Mover> others;        // whoever it has noticed
    bool halt = false;                // wants to stand still
    Skill& skill() { return k_; }     // may change on the way, as people do

    Pilot(const Course& c, const Skill& skill, unsigned seed = 1, PilotOptions options = {})
        : c_(c), k_(skill), o_(std::move(options)), seed_(seed * 7919u + 17u) {
        if (o_.speed > 0) k_.speed = o_.speed;
        phase_ = random() * 6.28;
        for (const Feature& f : c.features) things_.push_back(&f);
        for (const Feature* f : things_) trees_ += f->kind == Feature::Trunk && !f->grown && std::fabs(f->y0 - middle(f->x0)) < wide(f->x0) - 1;
        if (trees_ * 100 < c.length) trees_ = std::min(trees_, 9);  // a few on a long run don't make it a wood, and neither do old firs that stand at a bend
        // It leaves logs to ride along and tunnels to others: coming onto either from the side is no way to do it.
        for (const Bit& b : c.bits()) if (b.kind == Bit::Beam || b.kind == Bit::Tunnel) {
            const bool under = b.kind == Bit::Tunnel;
            for (double a = under ? -20 : -5; a <= (under ? 2 : b.length()); a += 1.5) {
                double x, y;
                b.spot(a, 0, x, y);
                const double r = under ? b.half + 1.4 : b.half + 0.2;
                round_.push_back({Feature::Boulder, x - 0.75, x + 0.75, y - r, y + r, 1, surfaces::rock});
            }
        }
        for (const Feature& f : c.walls()) things_.push_back(&f);
        for (const Feature& f : round_) things_.push_back(&f);
        std::sort(things_.begin(), things_.end(), [](const Feature* a, const Feature* b) { return a->x0 < b->x0; });
        for (const Feature* f : things_) longest_ = std::max(longest_, f->x1 - f->x0);
    }

    Input operator()(const State& now, double dt) {
        if (o_.handsOff) return {};
        const size_t late = size_t(k_.delay / dt);
        if (seen_.empty()) { seen_.assign(late + 1, unhurried(now, o_.pace)); told_.assign(late + 1, 0); }
        seen_[tick_ % seen_.size()] = unhurried(now, o_.pace);
        const State& s = seen_[(tick_ + 1) % seen_.size()];
        look(s, dt);
        if (tick_ == 0 || (tick_ + size_t(o_.turn)) % 8 == 0) plan();
        steer(s);
        ++tick_;
        for (double& w : wander_) w += -w * dt / 0.4 + (random() - 0.5) * std::sqrt(24 * dt / 0.4);  // unit size, 0.4 s long
        return {hand(lean_, wantLean_ + wander_[0] * k_.noise, dt), hand(left_, std::max(0.0, -feet_), dt),
                hand(right_, std::max(0.0, feet_), dt), hand(twist_, twistWant_, dt),
                hand(fore_, foreFor(s, c_.surfaceAt(x_ + s.vel.x * 0.3, y_ + s.vel.y * 0.3)), dt)};
    }

private:
    static constexpr double g = 9.81;
    const Course& c_;
    Skill k_;
    PilotOptions o_;
    unsigned seed_;
    int trees_ = 0;  // standing inside the line: no swinging about for fun
    double phase_ = 0, longest_ = 0;
    std::vector<Feature> round_;  // what is no feature of the course, but to be ridden round
    std::vector<const Feature*> things_;
    std::vector<State> seen_;
    std::vector<double> told_;  // sideways push it expected from its own feet, over the last moments
    size_t tick_ = 0;
    double wander_[3] = {};
    double lean_ = 0, left_ = 0, right_ = 0, twist_ = 0, fore_ = 0;               // thumbs
    double wantLean_ = 0, feet_ = 0, twistWant_ = 0;                   // where they are going
    double x_ = 0, y_ = 0, v_ = 0, course_ = 0, across_ = 0, yaw_ = 0;  // where it believes it is
    double load_ = 9.81, roll_ = 0, givenWas_ = 0;
    double sideHill_ = 0, downHill_ = 0;                               // slope across and along the way it is going, g
    double ice_ = 0, bend_ = 0, side_ = 1, hit_ = 1e9;
    std::vector<double> lanes_;                                        // the lane, metre by metre from lanes0_
    double lanes0_ = 0, aim_ = 8, most_ = 0.1, shift_ = 0;
    size_t first_ = 0;
    bool quiet_ = false, metal_ = false, bent_ = false, braking_ = false, taking_ = false, swerving_ = false, room_[2] = {true, true};

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double wrap(double a) { return std::remainder(a, 6.28318530718); }
    double hand(double& at, double want, double dt) { return at = clamp(at + clamp(want - at, -k_.hand * dt, k_.hand * dt), -1, 1); }

    double middle(double x) const { return o_.middle ? o_.middle(x) : c_.trackCentre(x) + c_.dodge(x); }
    double wide(double x) const { return o_.wide ? o_.wide(x) : c_.trackHalf(x); }
    // Whether a gap in the snow is less than `before` ahead, or less than `after` behind.
    bool leaping(double x, double before, double after) const {
        for (const Notch& n : c_.notches()) if (x > n.x - before && x < n.x + n.gap + after) return true;
        return false;
    }
    // The same for a whale of snow in the middle of the run, high enough that whoever lands on its back with the board across goes over.
    bool flying(double x, double before, double after) const {
        for (const FlowJump& j : c_.jumps()) if (j.shape.high >= 2 && x > j.lip - before && x < j.lip + 0.6 * j.shape.back() + after) return true;
        return false;
    }
    double lane(double x) const {
        if (o_.lane) return o_.lane(x);
        const double mid = middle(x), half = wide(x);
        const double bends = std::fabs(middle(x + 25) - mid) + std::fabs(middle(x - 25) - mid);
        const double room = trees_ > 10 ? 0 : clamp((half - 10) / 10, 0, 1) * clamp(1 - bends / 2, 0, 1) * clamp(x / 30, 0, 1) * (leaping(x, 60, 40) || flying(x, 40, 10) ? 0 : 1);
        return mid + room * k_.weave * std::sin(x * 6.28 / 60 + phase_);
    }

    // Carry the late picture forward to now, the way a rider leads a moving target.
    void look(const State& s, double dt) {
        const double on = k_.delay * o_.pace;
        v_ = length(s.vel);
        x_ = s.pos.x + s.vel.x * on;
        y_ = s.pos.y + s.vel.y * on;
        yaw_ = s.yawRate;
        const Vec3 down = onPlane(c_.fold.empty() ? Vec3{0, 0, -1} : c_.fold.down(s.pos.x, s.pos.y), s.up);
        load_ += (clamp(s.load, 4, 25) - load_) * dt / 0.48;  // over bumps it rides the average
        // How fast the body is rolling against the snow, which counts a bank tipping under it too.
        const double moves = o_.quickFeet * (1 - 0.5 * ice_);  // feet slip on ice
        // Not what it does itself: a quick move of its own feet is over at once and will not carry on.
        const double given = s.lean - moves * s.leanTarget;
        roll_ = clamp((given - givenWas_) * s.travel / dt, -3, 3);
        givenWas_ = given;
        course_ = v_ > 0.8 ? std::atan2(s.vel.y, s.vel.x) : std::atan2(down.y, std::max(0.02, down.x));
        across_ = wrap(std::atan2(s.heading.y * s.travel, s.heading.x * s.travel) - course_);
        const Vec3 way{std::cos(course_), std::sin(course_), 0};
        downHill_ = down.x * way.x + down.y * way.y;
        sideHill_ = down.y * way.x - down.x * way.y;
        if (v_ > 3) across_ = wrap(across_ + (yaw_ - (s.sideForce * s.travel + sideHill_) * g / v_) * on);
        ice_ = c_.iceAt(x_, y_);
        // Metal, a take-off or the air: whatever it was doing, it stops and stands still.
        quiet_ = metal_ = s.airborne;
        if (!s.airborne && !c_.mountain && c_.resting(Ground{}, s).surface.hold <= 0) quiet_ = metal_ = true;  // also with only an end of the board on it
        quiet_ |= !o_.precise && leaping(x_, 6, 12);  // over a gap, and until the board has settled
        bent_ = false;  // on metal that bends the body has to lean along
        for (double t : {0.0, 0.15, 0.3}) {
            if (o_.precise && t > 0) break;
            const int f = c_.featureAt(x_ + s.vel.x * t, y_ + s.vel.y * t);
            if (f >= 0 && c_.features[size_t(f)].ridden() && !o_.precise) quiet_ = true;
            if (f >= 0 && c_.features[size_t(f)].surface.hold <= 0 && c_.features[size_t(f)].ridden()) { quiet_ = metal_ = true; bent_ |= !s.airborne && c_.features[size_t(f)].bend; }
        }
    }

    // Rides ahead in its head: follow the lane shifted sideways by `shift`, aiming `ease` times as far
    // ahead as usual. Returns metres until that
    // meets something, how close it passes to anything, and where it ends up. It gives up once the way costs more than `spare`, see plan.
    struct Path { double hit, near, x, y, bend; };
    Path ride(double shift, double reach, double ease = 1, double spare = 1e18) const {
        const double step = 0.8, ahead = aim_ * ease, start = clamp(yaw_ / std::max(2.0, v_), -0.15, 0.15);
        Path p{1e9, 9, x_, y_, 0};
        double a = course_, bend = start;
        const double slew = most_ * 2.2 / o_.pace / std::max(2.0, v_) * step;  // the body needs time to change sides
        size_t from = first_;
        double stony = 0;  // metres of bare rock on the way: one stone is nothing, a bed of them stops the board
        for (double d = 0; d < reach; d += step) {
            bool stone = false;
            const double lead = v_ * 0.25 * o_.pace, turned = bend * lead;  // aim from where a turn can begin to bite
            const double px = p.x + lead * std::cos(a + turned / 2), py = p.y + lead * std::sin(a + turned / 2);
            const double down = downBy(px, ahead), to = std::atan2(laneNear(px + down) + shift - py, down) - a - turned;
            const double want = clamp(2 * std::sin(clamp(to, -1.5, 1.5)) / ahead, -most_, most_);
            if (d == 0) p.bend = want;
            if (costs(p) > spare) return p;
            bend += clamp(want - bend, -slew, slew);
            a += bend * step;
            p.x += std::cos(a) * step;
            p.y += std::sin(a) * step;
            for (const Mover& m : others) {  // where they will be by the time it gets there
                const double t = d / std::max(2.0, v_), gap = std::hypot(m.x + m.vx / o_.pace * t - p.x, m.y + m.vy / o_.pace * t - p.y) - m.room;
                p.near = std::min(p.near, gap + 0.03 * d);
                if (gap < 0) { p.hit = d; return p; }
            }
            while (from < things_.size() && things_[from]->x0 < p.x - longest_ - 2) ++from;
            for (size_t i = from; i < things_.size() && things_[i]->x0 < p.x + 2; ++i) {
                const Feature& f = *things_[i];
                if (f.x1 < p.x - 2 || f.y0 > p.y + 2 || f.y1 < p.y - 2) continue;
                if (f.ridden()) {  // taken on purpose if the lane runs up the middle of it
                    const double at = laneNear(f.x0);
                    const double in = std::min(0.2, (f.y1 - f.y0) / 4);
                    if (at > f.y0 + in && at < f.y1 - in) continue;
                }
                const double dx = std::max({f.x0 - p.x, p.x - f.x1, 0.0}), dy = std::max({f.y0 - p.y, p.y - f.y1, 0.0}), gap = std::hypot(dx, dy);
                p.near = std::min(p.near, gap + 0.03 * d);  // further off there is time to do better
                if (gap < 0.35 && f.kind != Feature::Rock) { p.hit = d; return p; }
                stone |= gap <= 0;
            }
            if (stone && (stony += step) > 3) { p.hit = d; return p; }
        }
        return p;
    }
    // What a hard turn and a near miss cost, which only grows along the way.
    double costs(const Path& p) const { return 3.76 * std::fabs(p.bend) / most_ + 3.2 * std::max(0.0, 1.2 - p.near); }
    // Whether an arc of that bend is free of trees.
    bool openFor(double bend, double reach) const {
        double x = x_, y = y_, a = course_;
        for (double d = 0; d < reach; d += 0.8) {
            a += bend * 0.8;
            x += std::cos(a) * 0.8;
            y += std::sin(a) * 0.8;
            for (size_t i = first_; i < things_.size() && things_[i]->x0 < x + 1; ++i)
                if (things_[i]->kind == Feature::Trunk && x < things_[i]->x1 + 0.6 && y > things_[i]->y0 - 0.6 && y < things_[i]->y1 + 0.6) return false;
        }
        return true;
    }
    // How far down the hill a spot of the lane lies that is so far along it. The same, unless the lane runs well across the hill.
    double downBy(double x, double along) const {
        double down = 0;
        for (int i = 0; i < 60 && along > 0; ++i) {
            const double steep = std::fabs(laneNear(x + down + 1) - laneNear(x + down)), each = steep > 0.5 ? std::sqrt(1 + steep * steep) : 1, part = std::min(1.0, along / each);
            down += part;
            along -= each;
        }
        return std::max(1.0, down);
    }
    double laneNear(double x) const {
        const double at = clamp(x - lanes0_, 0, double(lanes_.size()) - 1.001);
        const size_t i = size_t(at);
        return lanes_[i] + (lanes_[i + 1] - lanes_[i]) * (at - double(i));
    }

    // Decide the bend to ride: the line if that is open, otherwise the best way round.
    void plan() {
        lanes0_ = x_ - 15;  // long enough for the feature it stands on
        lanes_.resize(90);
        for (size_t i = 0; i < lanes_.size(); ++i) lanes_[i] = lane(lanes0_ + double(i));
        first_ = size_t(std::lower_bound(things_.begin(), things_.end(), x_ - longest_ - 2, [](const Feature* f, double at) { return f->x0 < at; }) - things_.begin());
        // Lining up for a jump or a box, it looks further ahead, to come in straight and calm.
        aim_ = std::max(4.0, v_ * k_.look * 0.85 * (taking_ ? 1.4 : 1));
        most_ = std::min({trees_ > 10 ? 0.06 : 1.0, std::tan(k_.maxEdge) / radius(), k_.lateral * g / std::max(4.0, v_ * v_)});
        const double reach = clamp(v_ * k_.look * 3.9, 12, 42);
        Path path = ride(0, reach);
        if (path.hit < 1e8 || path.near < 1.0) {
            const double off = y_ - laneNear(x_), was = shift_;
            double best = 1e18;
            for (double ease : {2.5, 1.0}) for (int i = -14; i <= 14; ++i) {
                const double shift = i == -14 ? 0 : i == -13 ? was : off + i;
                // Most of them are worse than the best so far before they have gone anywhere, and needn't be ridden to the end.
                const double spare = best - 0.235 * std::fabs(shift) - 3.3 * std::fabs(shift - was) + 1e-6;
                if (spare < 0) continue;
                const Path p = ride(shift, reach, ease, spare);
                if (costs(p) > spare) continue;
                double cost = 3.76 * std::fabs(p.bend) / most_ + (p.hit < 1e8 ? 20 + 80 * (1 - p.hit / reach) : 0) + 3.2 * std::max(0.0, 1.2 - p.near);
                cost += 0.235 * std::fabs(shift) + 3.3 * std::fabs(shift - was) + 5 * std::max(0.0, std::fabs(p.y - middle(p.x)) - wide(p.x) + 1);
                if (cost < best) { best = cost; path = p; shift_ = shift; }
            }
        } else shift_ = 0;
        bend_ = path.bend;
        hit_ = path.hit;

        // Braking swings it wide, so it needs room on that side.
        for (int side : {0, 1}) room_[side] = trees_ < 10 || openFor(side ? 0.0332 : -0.0332, 14);
        swerving_ = trees_ >= 10 && std::fabs(bend_) > 0.6 * most_;

        // Speed: no more than is comfortable, than the bends ahead allow, or than stops short of a dead end.
        const double slow = 2.0;  // m/s^2 it trusts itself to brake at
        wantSpeed = k_.speed;
        for (double d = 0; d < v_ * k_.look * 2 + 6; d += 3) {
            const double x = x_ + d, h = 4, way = (lane(x + h) - lane(x - h)) / (2 * h), flat = std::fabs(way) > 0.5 ? 1 / std::sqrt(1 + way * way) : 1, turn = std::fabs(lane(x + h) - 2 * lane(x) + lane(x - h)) / (h * h) * flat * flat * flat;
            const double grip = k_.lateral * (1 - 0.65 * c_.iceAt(x, lane(x)));
            wantSpeed = std::min(wantSpeed, std::sqrt(grip * g / std::max(turn, 0.005) + 2 * slow * d));
        }
        taking_ = false;
        // Lined up with a big jump it lets the board run: slower, it only comes down on the deck.
        for (const Table& t : c_.tables())
            if (k_.speed > 7 && t.height > 2 && x_ > t.x0 - 100 && x_ < t.foot && std::fabs(y_ - t.y) < t.half + 1 && std::fabs(lane(t.lip) - t.y) < t.half) { if (!o_.precise) wantSpeed = 99; taking_ = true; }
        // And at a hole right across the way: a board turned to brake on the wave before it goes into it.
        for (const Charge& c : c_.charges()) if (c.across > 1 && c.ramp > 0 && x_ > c.x - c.radius - 24 && x_ < c.x + c.radius + 4) { if (!o_.precise) wantSpeed = 99; taking_ = true; }
        // Nor on a wall with nothing beside it: a board turned across slides back down and off the edge.
        for (double d : {0.0, 12.0, 24.0}) if (c_.dodge(x_ + d) != 0) { if (!o_.precise) wantSpeed = 99; taking_ = true; break; }
        // Nor does anybody brake in front of a gap.
        if (leaping(x_, 32, 12)) { if (!o_.precise) wantSpeed = 99; taking_ = true; }
        if (flying(x_, 32, 0)) { if (!o_.precise) wantSpeed = 99; taking_ = true; }
        // The same on the way to a kicker up onto a box: turning across to brake just before one is how to miss it.
        const Feature* kicker = nullptr;
        if (k_.speed > 7) for (auto f = std::lower_bound(things_.begin(), things_.end(), x_, [](const Feature* a, double at) { return a->x0 < at; }); f != things_.end() && (*f)->x0 < x_ + 75; ++f) {
            const Feature& t = **f;
            if (t.kind == Feature::Ramp && t.height > 0.4 && lane(t.x1) > t.y0 && lane(t.x1) < t.y1) kicker = &t;
            else if (t.kind == Feature::Box && kicker && t.x0 < kicker->x1 + 6 && lane(t.x0) > t.y0 && lane(t.x0) < t.y1) { if (!o_.precise) wantSpeed = 99; taking_ = true; }
        }
        // Among trees it slows down with how many stand in the way ahead.
        int trees = 0;
        for (auto f = std::lower_bound(things_.begin(), things_.end(), x_ + 1, [](const Feature* a, double at) { return a->x0 < at; }); f != things_.end() && (*f)->x0 < x_ + 30; ++f) {
            const Feature& t = **f;
            if (t.kind == Feature::Trunk) trees += std::fabs(t.y0 - y_) < 10;
            else if (t.ridden()) taking_ |= t.x0 < x_ + v_ * 3 && lane(t.x0) > t.y0 && lane(t.x0) < t.y1;
        }
        wantSpeed *= clamp(1.2 - 0.1 * trees, 0.729, 1);
        // Land that climbs ahead takes the speed by itself, and it takes speed to get up it.
        if (!c_.fold.empty()) for (double d = 0; d < 90; d += 10) if (const Vec3 away = c_.fold.down(x_ + d, lane(x_ + d)); onPlane(away, c_.sample(x_ + d, lane(x_ + d)).normal).x < 0.12) { wantSpeed = 99; break; }
        if (halt) wantSpeed = 0;
        if (hit_ < 1e8 && hit_ > v_ * 0.6) wantSpeed = std::min(wantSpeed, std::max(7.31, std::sqrt(2 * slow * std::max(0.0, hit_ - 2))));
    }

    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
    double radius() const { Tuning t; t.sidecut = o_.sidecut; t.steady = o_.steady; return BoardSim::radius(t, v_); }
    // How fast an edge turns the board, rad/s. A nearly flat board also swings down the hill by itself.
    double turnOf(double edge) const { return v_ * std::tan(edge) / radius() + 4 * sideHill_ * (1 - smooth(std::fabs(edge) / 0.35)); }
    double edgeFor(double rate) const {
        double best = 0, off = 1e9;
        for (int i = -20; i <= 20; ++i) {
            const double e = k_.maxEdge * i / 20, miss = std::fabs(turnOf(e) - rate) + 0.05 * std::fabs(e);
            if (miss < off) { off = miss; best = e; }
        }
        return best;
    }
    // Sideways push to expect from an edge, as a share of the weight on it. Cutting, the edge pushes as
    // hard as its bend needs; sliding, it gives all the grip it has; on the wrong side it trips.
    double pushOf(double edge, double slide, double loose, double way) const {
        const double hold = 1 - 0.8 * ice_, tilt = std::fabs(edge), most = hold * 1.7 * std::sin(tilt) * (1 - 0.55 * loose) + 0.1 * hold;
        const double need = (v_ * turnOf(edge) - sideHill_ * g) / load_, cap = need * edge >= 0 ? most : 0.1 + 2.5 * hold * smooth(tilt / 0.1);
        return clamp(need, -cap, cap) * (1 - slide) + std::copysign(most, way) * slide;
    }
    // The nearest edge to the one wanted that pushes between lo and hi.
    double within(double edge, double slide, double loose, double way, double lo, double hi) const {
        const double push = pushOf(edge, slide, loose, way);
        if (push >= lo && push <= hi) return edge;
        double best = edge, off = 1e9, from = -k_.maxEdge, to = k_.maxEdge;
        if (slide > 0.3) (way > 0 ? from : to) = std::copysign(0.12, way);  // the edge in front would trip
        for (int i = 0; i <= 40; ++i) {
            const double e = from + (to - from) * i / 40, p = pushOf(e, slide, loose, way);
            const double miss = std::max({0.0, lo - p, p - hi}) + 0.02 * std::fabs(e - edge);
            if (miss < off) { off = miss; best = e; }
        }
        return best;
    }

    void steer(const State& s) {
        const double lost = std::fabs(across_) > 1.75 ? 0 : 1;  // going backwards: flatten until it calls the other end the front
        const double moves = o_.quickFeet * (1 - 0.5 * ice_);
        // It sees itself late, but knows what its own hands have asked for since.
        const double asked = moves * (lean_ * 0.9 - s.leanTarget * s.travel);
        const double body = s.lean * s.travel + asked + roll_ * (k_.delay + 0.19);
        double edge = edgeFor(bend_ * v_), turn = -across_ * 1.78;  // turn: how fast to swing the board, rad/s
        bool twisting = std::fabs(across_) > 0.3 || (v_ < 3 && std::fabs(across_) > 0.1);

        // Among trees it brakes only for a dead end: swinging the board costs more room than it saves.
        // Braking: lean to one side, set that edge lightly, then turn the board across its path.
        brake = 0;
        const double over = v_ - wantSpeed;
        double tilt = 0;
        if (k_.skid && v_ > (halt ? 0.3 : 1.5) && ice_ < 0.5 && !(taking_ && over < 4 && !o_.precise) && !swerving_) {
            const double need = clamp(downHill_ - 0.05 - 0.0045 * v_ * v_ / g + 0.102 * over, 0, 0.8);
            if (over > (braking_ ? -1 : trees_ <= 10 ? 0 : hit_ < 1e8 ? 4 : 99) && need > (braking_ ? 0.03 : 0.07)) {
                tilt = clamp(0.30 + 0.45 * need, 0.3, k_.maxEdge);
                brake = std::asin(clamp(need / (0.10 + 1.7 * std::sin(tilt) * 0.45), 0.382, 0.94));
                if (halt) brake = std::max(brake, 1.2);
            }
        }
        if (brake > 0 && !room_[side_ > 0]) {
            if (room_[side_ < 0] && !braking_) side_ = -side_; else brake = 0;
        }
        braking_ = brake > 0;
        if (braking_) {
            // The side that also bends the way it wants to go. Change sides only for a real reason: at speed, one that
            // is still there further ahead. Following every swing of its own path, it would never get the board across.
            if (!(halt && v_ < 9) && bend_ * side_ < -0.0135 && (v_ < 11 || ride(shift_, 1, 4).bend * side_ < -0.005) && room_[side_ < 0]) side_ = -side_;
            const double k = clamp(across_ * side_ / 0.6, 0, 1);
            if (across_ * side_ > -0.1) {
                edge = side_ * (0.177 + (tilt - 0.177) * k);
                turn = 1.78 * (side_ * brake * clamp(body * side_ / 0.21, 0, 1) - across_);
            } else edge = -side_ * 0.134;
            twisting = true;
        } else if (std::fabs(bend_) > 0.01) side_ = bend_ > 0 ? 1 : -1;
        double twist = 0;
        if (twisting) {
            turn = clamp(turn, -k_.swing, k_.swing);
            if (braking_ && v_ > 3) turn += 0.672 * std::sin(s.balancedLean * s.travel) * g / v_;  // the path itself is bending
            twist = clamp(turn / 3.5 + (o_.quickFeet > 0 ? 0.35 : 0.131) * (turn - yaw_), -1, 1);
        }
        // Sliding sideways, only the edge behind the slide is safe.
        if (std::fabs(across_) > 0.12 && v_ * std::fabs(std::sin(across_)) > 0.35 && edge * across_ <= 0.15 * std::fabs(across_)) edge = std::copysign(0.15, across_);
        edge = clamp(edge, -k_.maxEdge, k_.maxEdge) * (1 - 0.6 * ice_) * lost;
        if (quiet_ || !k_.edges) edge = 0;
        if (quiet_) twist = 0;

        // The body has the furthest to go, so the lean goes first and the edge only follows
        // as far as the body has come. The same rule puts the board back under a rider who is falling.
        // A board being twisted across pushes with all its grip at once.
        const bool swinging = braking_ && across_ * side_ > -0.1;
        const double way = swinging ? side_ : across_, loose = clamp((std::fabs(across_) - 0.26) / 0.35, 0, 1);
        const double slide = clamp((std::fabs(across_) - (swinging ? 0.077 : 0.049)) / 0.17, 0, 1);
        const double goal = quiet_ ? 0 : clamp(std::atan(pushOf(edge, slide, loose, way)), -0.538, 0.538);
        if (k_.edges && !metal_ && v_ > 2) edge = within(edge, slide, loose, way, std::tan(clamp(body, -1.1, 1.1)) - 0.15, std::tan(clamp(body, -1.1, 1.1)) + 0.15);
        // What the balance marker showed beyond what its feet should have done.
        double& before = told_[tick_ % told_.size()];
        const double was = told_[(tick_ + 1) % told_.size()];
        before = std::atan(pushOf(edge, slide, loose, way));
        const double reach = o_.quickFeet > 0 ? 0.8 : 0.4;
        wantLean_ = bent_ ? clamp(s.balancedLean * s.travel, -0.5, 0.5) / 0.9 : metal_ ? 0 : (clamp(goal, body - reach, body + reach) + 0.3 * clamp(s.balancedLean * s.travel - was, -0.3, 0.3)) / 0.9;
        if (!lost) wantLean_ = clamp(wantLean_, -0.14, 0.14);  // a neutral stick lets the ends swap
        wantLean_ = clamp(wantLean_, -1, 1);
        const double want = edge * s.travel;
        feet_ = std::copysign(std::pow(std::fabs(want) / 1.05, 1 / 1.3), want);
        if (!metal_ && k_.edges && feet_ != 0) feet_ += wander_[1] * k_.noise;
        twistWant_ = clamp(twist + wander_[2] * k_.noise, -1, 1);
    }
};

}  // namespace board
