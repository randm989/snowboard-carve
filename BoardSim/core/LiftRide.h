// Taking the chairlift. A rider who glides into the lane at the bottom, at any speed they could stop from, is taken over:
// they slide to a halt across the hill in front of a chair, which scoops them up from behind, carries them round the
// wheel and up beside their own tracks, and sets them down past the top wheel, already sliding. Nobody has to stop first.
// Standard C++17, no engine dependency.
//
// The host asks step() before each step of the ride and leaves out its own while that says true. `clock` is the time of
// every chair, so whatever draws or hears the lift must use it.
#pragma once
#include "Courses.h"
#include "RideCamera.h"
#include "RiderFigure.h"
#include <vector>

namespace board {

class LiftRide {
public:
    enum Stage { Off, Glide, Sit, Up, Leave };

    double clock = 0;      // s. It stands still behind a menu, unless `shared`
    bool shared = false;   // riding with friends: the host sets the clock, to the same on every machine
    // Friends who are in a chair or on their way into one, so that the player can join them.
    struct Seat { int chair, side; Vec3 pos; };
    std::vector<Seat> friends;

    Stage stage() const { return stage_; }
    bool on() const { return stage_ != Off; }
    // The chair the player has or makes for, counted through all lifts as Scenery::chairAt does. -1 for none.
    int chair() const { return on() ? first_ + chair_ : -1; }

    // Off the lift, wherever the rider is. Call it whenever the ride is put somewhere else.
    void cancel() { also.clear(); stage_ = Off; companion_ = known_ = false; fade_ = fadeTo_ = 0; jump_ = false; shown_ = 0; }

    // Straight into a chair on its way up, that far from the top, with somebody known beside them.
    void board(State& s, bool goofy, const Course& course, double before, const rider::Outfit& theirs, bool theirGoofy) {
        cancel();
        if (course.lifts().empty()) return;
        const Lift& l = course.lifts()[0];
        lift_ = first_ = 0;
        const double want = l.yardEnd() - before;
        double least = 1e9;
        for (int j = 0; j < l.chairs; ++j) { const double off = std::fabs(l.alongAt(j, clock) - want); if (off < least) { least = off; chair_ = j; } }
        clock += (want - l.alongAt(chair_, clock)) / l.fast();
        side_ = 1;
        seed_ = chair_;
        companion_ = known_ = true;
        pair_ = false;
        dress_ = theirs; knownGoofy_ = theirGoofy;
        enter(Up);
        since_ = 5;  // and nobody has to be told at once that they can skip it
        fade_ = fadeTo_ = 0;
        jump_ = arrived_ = jumped_ = false;
        swung_ = {};
        moved_ = true;
        ride(s, l, goofy, course);
        moved_ = false;
        yaw_ = faces_; around_ = tip_ = 0; out_ = shown_ = 1;
    }

    // The same with another player in the other half of it, who does this too, with the other `side`. The clock is everybody's, so
    // they get the chair that is nearest to there.
    void boardWith(State& s, bool goofy, const Course& course, double before, double side) {
        const double time = clock;
        board(s, goofy, course, before, rider::Outfit(), false);
        if (!on()) return;
        clock = time;
        side_ = side;
        companion_ = false;
        pair_ = true;
        moved_ = true;
        ride(s, course.lifts()[0], goofy, course);
        moved_ = false;
    }

    // Before each step of the ride. True while the lift has the rider, whose state it has then moved on.
    bool step(State& s, const Input& in, bool goofy, const Tuning& tune, const Course& course, double dt) {
        if (!shared) clock += dt;
        since_ += dt;
        fade_ += std::max(-dt / fadeTime, std::min(dt / fadeTime, fadeTo_ - fade_));
        if (stage_ == Off) {
            if (companion_ && lift_ < int(course.lifts().size())) {  // still sliding off in another direction
                const Lift& l = course.lifts()[size_t(lift_)];
                const double gone = l.since(chair_, l.leaves(Lift::getsOff), clock);
                companion_ = gone >= 0 && gone < 6.9;
            }
            if ((wait_ -= dt) > 0) return false;
            wait_ = 0.05;
            if (s.fall != Fall::None || s.airborne || !find(s, course)) return false;
            s.pushes = false;  // whoever pushed along up to here has the foot back in for the chair
            s.foot = s.stalled = 0;
            begin(s);
        }
        if (first_ >= 0 && lift_ >= int(course.lifts().size())) { cancel(); return false; }
        const Lift& l = course.lifts()[size_t(lift_)];
        in_ = in;
        time_ += dt;
        ahead_ = s.vel * dt;
        const State was = s;
        switch (stage_) {
            case Glide: glide(s, l, goofy, tune, course); break;
            case Sit: case Up: ride(s, l, goofy, course); break;
            case Leave: leave(s, l, goofy, course); break;
            default: break;
        }
        if (stage_ == Off) { arrived_ = true; return true; }  // on their own again from the next step on
        if (stage_ != Glide && !moved_ && dt > 0) s.vel = s.vel + ((s.pos - was.pos) * (1 / dt) - s.vel) * std::min(1.0, dt / 0.08);
        moved_ = false;
        s.chair = chair_;
        s.seatSide = side_;
        return true;
    }

    // Says once that the rider has just been set down at the top, which begins a new ride.
    bool arrived() { const bool was = arrived_; arrived_ = false; return was; }
    // Says once that the rider has jumped to another place, behind the fade.
    bool jumped() { const bool was = jumped_; jumped_ = false; return was; }

    // Straight to the top.
    bool canSkip() const { return (stage_ == Sit || stage_ == Up) && !jump_ && fade_ == 0 && far_ > 25; }
    void skip() { if (canSkip()) { jump_ = true; fadeTo_ = 1; } }
    double fade() const { return ease(fade_); }  // how much of the picture is bare paper
    // How strongly to say that they can: for a moment after sitting down, and again when somebody moves the sticks.
    double hint() const { return !canSkip() || stage_ != Up ? 0 : ease(since_ / 0.5) * (1 - ease((since_ - 4.5) / 0.8)); }

    // What the body is told instead of the player's hands: where to look.
    Input hands() const { Input h; h.twist = gaze_; return h; }

    // ---------- whoever shares the chair ----------
    bool companion() const { return companion_; }
    int companionChair() const { return companion_ || (pair_ && on()) ? first_ + chair_ : -1; }  // for Life::emptyChair, which else draws them more simply
    // Others who came along, in the chairs behind: how many behind, and on which side. A mission says who, after board().
    struct Also { int behind; double side; rider::Outfit wears; bool goofy; };
    std::vector<Also> also;
    int alsoCount() const { return on() ? int(also.size()) : 0; }
    int alsoChair(const Course& course, int k) const { return first_ + behind(course.lifts()[size_t(lift_)], also[size_t(k)].behind); }
    State alsoState(const Course& course, int k, Input& hands) const {
        const Also& a = also[size_t(k)];
        State s = seatedState(course, behind(course.lifts()[size_t(lift_)], a.behind), a.side, a.goofy);
        const double t = clock + 5.3 * k;
        hands = {};
        hands.twist = std::sin(t * 0.41) > 0.2 ? a.side * -0.7 : 0.4 * std::sin(t * 0.23);  // mostly at whoever sits beside them
        return s;
    }
    // How they are now, and what their body is told. `seed` tells them apart.
    State companionState(const Course& course, Input& hands, int& seed) const {
        seed = seed_;
        const State s = seatedState(course, chair_, -side_, theirGoofy());
        hands = {};
        // They look over at the player when they sit down, and now and then after that.
        const double t = clock + 3.7 * seed_, over = stage_ == Sit || (stage_ == Up && since_ < 3.5) || std::sin(t * 0.37) > 0.72 ? 0.85 : 0.35 * std::sin(t * 0.21);
        hands.twist = side_ * over;
        return s;
    }
    State seatedState(const Course& course, int chair, double side_of, bool goofy) const {
        State s;
        const Lift& l = course.lifts()[size_t(lift_)];
        const auto snow = [&](double x, double y) { return course.snowTop(x, y); };
        const Lift::Stranger p = l.stranger(chair, side_of, clock, snow);
        s.pos = p.board;
        const double gone = l.since(chair, l.leaves(Lift::getsOff), clock);  // up out of the chair
        const bool up = gone >= 0 && gone < 7;
        s.seated = p.seated > (up ? 0.9 : 0.02);
        s.airborne = p.seated > 0;
        // Standing, the nose goes first. In the chair the toes point ahead.
        const Vec3 f = p.way, side = Vec3{f.y, -f.x, 0} * (goofy ? -1 : 1);
        const double on_ = l.since(chair, l.boards(Lift::getsOn), clock), turned = on_ > -7 && on_ < 0 ? ease((1.6 + on_) / 0.9) : 1;
        const double a = (up ? 1 - ease(gone / 0.9) : turned) * pi / 2;
        s.heading = unit(f * std::cos(a) + side * std::sin(a));
        s.vel = f * p.speed;
        s.load = 9.81;
        return s;
    }
    // How whoever shares the chair stands and dresses: a stranger, or somebody known.
    bool theirGoofy() const { return known_ ? knownGoofy_ : goofy(seed_); }
    rider::Outfit theirClothes() const { return known_ ? dress_ : clothes(seed_); }
    static bool goofy(int seed) { return Lift::chance(seed, 99) < 0.35; }
    static rider::Outfit clothes(int seed) {
        using O = rider::Outfit;
        const auto luck = [seed](int k) { return Lift::chance(seed, 90 + k); };
        O o;
        o.tall = 0.92 + 0.12 * luck(0); o.broad = 0.94 + 0.12 * luck(1);
        o.jacket = luck(2) < 0.5 ? 0.45 + 0.25 * luck(3) : 0.12 + 0.2 * luck(3); o.trousers = o.jacket > 0.4 ? 0.12 : 0.5; o.hatTone = 0.08 + 0.4 * luck(4);
        o.hat = O::Hat(int(luck(5) * O::HatCount)); o.cut = O::Cut(int(luck(6) * O::CutCount)); o.pattern = int(luck(7) * 4);
        return o;
    }

    // ---------- the view ----------
    // Once a picture, after RideCamera::update: moves its eye to where the ride up is seen from. The lean and twist sticks
    // look round, and after a while the view drifts back to the tracks below.
    void look(RideCamera& cam, const Vec3& pos, const Course& course, double dt) {
        const bool lifted = stage_ == Sit || stage_ == Up || (stage_ == Leave && time_ < 0.15);
        shown_ = std::max(0.0, std::min(1.0, shown_ + (lifted ? dt / 1.6 : -dt / 1.5)));
        if (jumped2_) { shown_ = 1; yaw_ = faces_; around_ = tip_ = out_ = 0; jumped2_ = false; }
        if (shown_ <= 0 || lift_ < 0) { yaw_ = faces_; around_ = tip_ = out_ = 0; return; }
        const Lift& l = course.lifts()[size_t(std::min(lift_, int(course.lifts().size()) - 1))];
        const double toRun = l.ux * l.ry - l.uy * l.rx;  // 1 if the run is to the right of the chair
        yaw_ += std::remainder(faces_ - yaw_, 2 * pi) * (1 - std::exp(-dt / 0.5));
        const double turn = in_.twist + in_.lean, nod = in_.fore;
        still_ = std::fabs(turn) + std::fabs(nod) > 0.08 ? 0 : still_ + dt;
        if (stage_ == Sit || stage_ == Up) { around_ = std::max(-2.9, std::min(2.9, around_ + 1.5 * turn * dt)); tip_ = std::max(-0.7, std::min(0.75, tip_ + 0.8 * nod * dt)); }
        if (still_ > 5 || !lifted) { const double back = std::exp(-dt / 1.4); around_ *= back; tip_ *= back; }
        // Behind the chair in the stations, where it goes round, and out in front of it between them, looking back down.
        const double open = stage_ == Up && since_ > 1.5 && far_ > 14 ? 1 : 0;
        out_ = std::max(0.0, std::min(1.0, out_ + (open > out_ ? dt / 4.5 : open < out_ ? -dt / 4 : 0)));
        const double share = ease(out_), way = yaw_ + toRun * (viewTurn + (also.empty() ? 0 : 0.5)) * share + around_, down = stationDown + (viewDown - stationDown) * share - tip_;
        const Vec3 body = pos + Vec3{0, 0, 0.75};
        // From where the ride is seen to there, round the rider and not through them.
        const Vec3 off = body - cam.eye, sight = cam.target - cam.eye;
        const double k = ease(shown_), flat0 = std::hypot(off.x, off.y);
        const double turn0 = std::atan2(off.y, off.x), fall0 = std::atan2(-off.z, flat0), far0 = length(off), look0 = std::atan2(sight.y, sight.x), dip0 = std::atan2(-sight.z, std::hypot(sight.x, sight.y));
        const auto part = [k](double from, double to) { return from + (to - from) * k; };
        const auto round = [k](double from, double to) { return from + std::remainder(to - from, 2 * pi) * k; };
        const double stand = round(turn0, way + toRun * viewAside / viewBack * share), above = part(fall0, down + 0.06), back = part(far0, viewBack), to = round(look0, way), dip = part(dip0, down);
        Vec3 eye = body - Vec3{std::cos(stand) * std::cos(above), std::sin(stand) * std::cos(above), -std::sin(above)} * back;
        eye.z = std::max(eye.z, course.hill(eye.x, eye.y) + 0.6 + 0.3 * k);
        cam.eye = eye;
        cam.target = eye + Vec3{std::cos(to) * std::cos(dip), std::sin(to) * std::cos(dip), -std::sin(dip)} * 8;
        cam.fov = part(cam.fov, viewFov);
        cam.roll *= 1 - k;
        cam.unthin(1 - k);
        const double seen = std::remainder(way - faces_, 2 * pi);
        gaze_ += (std::max(-1.0, std::min(1.0, seen / 1.3)) - gaze_) * (1 - std::exp(-dt / 0.4));
    }
    double viewTurn = 1.95, viewDown = 0.34, stationDown = 0.42, viewBack = 3.5, viewAside = 0.9, viewFov = 66;

private:
    // The one that many behind theirs on the cable.
    int behind(const Lift& l, int n) const {
        const double next = l.alongAt((chair_ + 1) % l.chairs, clock) - l.alongAt(chair_, clock), up = next < 0 ? next + l.round() : next;
        const int way = up < l.round() / 2 ? -1 : 1;
        return ((chair_ + way * n) % l.chairs + l.chairs) % l.chairs;
    }
    static constexpr double pi = 3.14159265358979, fadeTime = 0.3, sitting = 0.5, leaving = 1.4, lastly = 0.45;
    Stage stage_ = Off;
    int lift_ = -1, first_ = 0, chair_ = 0, side_ = 1, seed_ = 0;
    double time_ = 0, since_ = 0, wait_ = 0, far_ = 0;      // s in this stage, since it began, until the next look; m to the top
    double fade_ = 0, fadeTo_ = 0;
    bool known_ = false, knownGoofy_ = false;
    rider::Outfit dress_;
    bool pair_ = false;  // with another player beside them, who is drawn like any friend
    bool companion_ = false, jump_ = false, arrived_ = false, jumped_ = false, jumped2_ = false, moved_ = false;
    Input in_;
    double faces_ = 0, yaw_ = 0, around_ = 0, tip_ = 0, still_ = 0, shown_ = 0, out_ = 0, gaze_ = 0;

    // The slide to the chair, in the lift's own directions: brake from v0 to a crawl w, wait, and go with the chair.
    struct Slide {
        double T = 0, brake = 0, v0 = 0, w = 0, down0 = 0, aside0 = 0, asideTo = 0, drift = 0, turn0 = 0, end = 0;
        double speed(double t) const { return t < brake ? v0 + (w - v0) * t / brake : t < T - lastly ? w : w + (Lift::slow - w) * (t - T + lastly) / lastly; }
        double gone(double t) const {
            const double a = std::min(t, brake), b = std::max(0.0, std::min(t, T - lastly) - brake), c = std::max(0.0, t - (T - lastly));
            return (brake > 0 ? v0 * a + (w - v0) * a * a / 2 / brake : 0) + w * b + w * c + (Lift::slow - w) * c * c / 2 / lastly;
        }
        double aside(double t) const {  // starts the way they were going, and ends straight under the chair
            const double long_ = std::min(T, 2.5), u = std::min(1.0, t / long_), u2 = u * u, u3 = u2 * u;
            return aside0 * (2 * u3 - 3 * u2 + 1) + drift * long_ * (u3 - 2 * u2 + u) + asideTo * (3 * u2 - 2 * u3);
        }
    } slide_;

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    // The way the board points under somebody who faces `yaw`.
    static double across(double yaw, bool goofy) { return yaw + (goofy ? pi / 2 : -pi / 2); }

    static Vec3 flat(const Vec3& v) { return {v.x, v.y, 0}; }
    double high_ = 0;  // m over the snow, as they get up
    Vec3 ahead_;  // how far a step takes them
    Vec3 swung_;  // how far the swing of the chair put them from where the next stage begins

    void enter(Stage next) { stage_ = next; time_ = since_ = 0; }

    // Is the rider gliding into a lift, and is there a chair for them?
    bool find(const State& s, const Course& course) {
        int first = 0;
        const auto& all = course.lifts();
        for (size_t i = 0; i < all.size(); first += all[i].chairs, ++i) {
            const Lift& l = all[i];
            if (!l.open) continue;
            const double up = l.upOf(s.pos.x, s.pos.y), aside = l.asideOf(s.pos.x, s.pos.y) - Lift::apart / 2;
            if (up < 2.5 || up > 22 || std::fabs(aside) > 3.4) continue;
            const double down = -(s.vel.x * l.ux + s.vel.y * l.uy), out = s.vel.x * l.rx + s.vel.y * l.ry, v = std::hypot(down, out);
            // Only people who are on their way in: not those who cross the lane, climb out of it or shoot past.
            // Slowly across it is good enough.
            if (v > 4.5 && down < 0.45 * v) continue;
            if (down < -0.3 || std::fabs(aside + out * 0.6) > 3.6) continue;
            // When all that come are full, somebody makes room.
            if (!choose(l, up, aside + Lift::apart / 2, std::max(0.0, down), out, false) && !choose(l, up, aside + Lift::apart / 2, std::max(0.0, down), out, true)) continue;
            lift_ = int(i);
            first_ = first;
            return true;
        }
        return false;
    }

    // The chair, the side and the way to it that look most natural.
    bool choose(const Lift& l, double up, double aside, double down, double out, bool squeeze) {
        double best = 1e9;
        for (int j = 0; j < l.chairs; ++j) {
            const double at = l.alongAt(j, clock), back = at > l.round() / 2 ? at - l.round() : at;  // how far it still is
            if (back < -32 || back > l.boards(2)) continue;
            const int strangers = Lift::strangers(j);
            bool taken[2] = {strangers == 2 && !squeeze, strangers == 2 && !squeeze};  // left and right
            if (strangers == 1) taken[Lift::strangerSide(j) > 0] = true;
            double liking = strangers == 1 ? -1.2 : 0;
            for (const Seat& f : friends) if (f.chair == j && std::hypot(f.pos.x - l.bx, f.pos.y - l.by) < 60) { taken[f.side > 0] = true; liking = -6; }
            for (int k = 0; k < 2; ++k) {
                if (taken[k]) continue;
                const double side = k ? 1 : -1, to = Lift::apart / 2 + l.sideAcross(side, false);
                for (double T = 0.9; T < 6.6; T += 0.12) {
                    // Where the chair is by then, less the bit that they sit ahead of it.
                    const double then = l.alongAt(j, clock + T);
                    if (then > l.round() / 2 || then < l.boards(12) || then > l.boards(2.4)) continue;
                    const double end = Lift::yardUp(then) - 0.58, far = up - end;
                    if (far < 0) continue;
                    for (double w : {0.15, 0.4, 0.8, 1.3, 1.8, 2.4}) {
                        Slide m;
                        m.T = T; m.v0 = down; m.w = w; m.down0 = up; m.aside0 = aside; m.asideTo = to; m.drift = out; m.end = end;
                        const double rest = far - w * (T - lastly) - (w + Lift::slow) / 2 * lastly;  // what the braking has to cover
                        if (std::fabs(down - w) < 0.05) { if (std::fabs(rest) > 0.1) continue; m.brake = 0; }
                        else m.brake = 2 * rest / (down - w);
                        if (m.brake < (std::fabs(down - w) < 0.05 ? 0 : 0.15) || m.brake > T - lastly) continue;
                        const double hard = m.brake > 0 ? std::fabs(down - w) / m.brake : 0;
                        if (hard > (down > w ? 8.5 : 2)) continue;
                        double cost = 0.35 * std::max(0.0, hard - 3) * std::max(0.0, hard - 3) + 0.8 * T + liking + (w > 0.3 ? 0 : 0.2);
                        if (cost >= best) continue;
                        // Past the other chairs, and never through one.
                        for (int n = 0; n <= 10 && cost < best; ++n) {
                            const double t = T * n / 10, u = up - m.gone(t), a = m.aside(t);
                            for (int o = 0; o < l.chairs; ++o) {
                                const double c = l.alongAt(o, clock + t), cu = Lift::yardUp(c > l.round() / 2 ? c - l.round() : c);
                                if (cu > 45 || cu < -0.5) continue;
                                const double gap = u - cu;  // of the board, up the hill from the middle of the chair
                                if (gap > -0.5 && gap < 1.6 && std::fabs(a - Lift::apart / 2) < 1.5) cost += 2.5;
                            }
                        }
                        if (cost < best) { best = cost; slide_ = m; chair_ = j; side_ = int(side); companion_ = strangers > 0; }
                    }
                }
            }
        }
        return best < 1e8;
    }

    void begin(const State& s) {
        enter(Glide);
        seed_ = first_ + chair_;
        known_ = false;
        slide_.turn0 = std::atan2(s.heading.y, s.heading.x);
        around_ = tip_ = 0;
        fade_ = fadeTo_ = 0;
        jump_ = arrived_ = jumped_ = false;
    }

    // Down on the snow, braking on the heels like anybody who stops at a lift.
    void glide(State& s, const Lift& l, bool goofy, const Tuning& tune, const Course& course) {
        const Slide& m = slide_;
        if (time_ >= m.T) { enter(Sit); ride(s, l, goofy, course); return; }
        const double t = time_, up = m.down0 - m.gone(t), aside = m.aside(t), h = 1e-3;
        const double down = m.speed(t), out = (m.aside(t + h) - m.aside(t)) / h, faces = std::atan2(-l.uy, -l.ux);
        const Ground g = course.sample(l.xAt(up, aside), l.yAt(up, aside));
        const double face = goofy ? -1 : 1, turned = ease(t / std::min(0.9, 0.75 * m.T));
        const double yaw = m.turn0 + std::remainder(across(faces, goofy) - m.turn0, 2 * pi) * turned;
        State n;
        n.pos = g.point;
        n.up = g.normal;
        n.heading = unit(onPlane({std::cos(yaw), std::sin(yaw), 0}, g.normal));
        const Vec3 way{-l.ux * down + l.rx * out, -l.uy * down + l.ry * out, 0};
        n.vel = way + Vec3{0, 0, -(way.x * g.normal.x + way.y * g.normal.y) / g.normal.z};
        n.load = 0.5 * tune.gravity;  // no more snow in the air than somebody who knows how to stop
        const double braking = t < m.brake ? std::max(0.0, (m.v0 - m.w) / m.brake) : 0;
        brake_ += (std::min(1.0, braking / 6) * turned - brake_) * std::min(1.0, 1.0 / 120 / 0.12);
        n.edge = -face * (0.10 * turned + 0.40 * brake_);
        n.lean = n.leanTarget = n.balancedLean = -face * 0.42 * brake_;
        n.skid = turned * (down > 0.2);
        const double fast = length(n.vel);
        n.slip = dot(n.vel, cross(n.up, n.heading));
        n.slipAngle = fast > 0.05 ? std::atan2(std::fabs(n.slip), std::fabs(dot(n.vel, n.heading))) : 0;
        n.sideForce = -face * 0.5 * brake_;
        n.travel = dot(n.vel, n.heading) < -0.05 ? -1 : 1;
        s = n;
        faces_ = faces;
        // Over the shoulder, to see the chair come.
        gaze_ += ((t > m.T - 1.6 ? side_ * 1.0 : 0) - gaze_) * std::min(1.0, 1.0 / 120 / 0.25);
    }
    double brake_ = 0;

    void ride(State& s, const Lift& l, bool goofy, const Course& course) {
        if (jump_ && fade_ >= 1) {
            // To whichever chair is about to go round the top wheel.
            const double want = l.yardEnd() - 1.5;
            double least = 1e9;
            for (int j = 0; j < l.chairs; ++j) { const double off = std::fabs(l.alongAt(j, clock) - want); if (off < least) { least = off; chair_ = j; } }
            jump_ = false;
            fadeTo_ = 0;
            jumped_ = jumped2_ = moved_ = true;
        }
        const Lift::Chair c = l.chairAt(chair_, clock);
        if (stage_ == Sit && time_ == 0) swung_ = flat(s.pos + ahead_ - Lift::boardUnder(c, side_));
        const Vec3 seat = Lift::boardUnder(c, side_) + swung_ * (stage_ == Sit ? 1 - ease(time_ / sitting) : 0);
        State n;
        n.pos = seat;
        if (stage_ == Sit) {
            const double k = ease(time_ / sitting), snow = course.sample(seat.x, seat.y).point.z;
            n.pos.z = snow + (seat.z - snow) * k;
            if (time_ >= sitting) enter(Up);
        }
        faces_ = c.yaw;
        n.heading = {std::cos(across(c.yaw, goofy)), std::sin(across(c.yaw, goofy)), 0};
        n.up = {0, 0, 1};
        n.vel = moved_ ? Vec3{std::cos(c.yaw), std::sin(c.yaw), 0} * c.speed : s.vel;
        n.airborne = n.seated = true;
        n.load = 0;
        s = n;
        far_ = l.yardEnd() - c.along;
        if (stage_ == Up && c.along >= l.leaves(Lift::getsOff)) {
            // Behind a menu, with friends, the chair may have gone on without them.
            enter(Leave);
            jump_ = false;
            fadeTo_ = 0;
            leave(s, l, goofy, course);
        }
    }

    // Up from the seat and away from under the chair, toward the run.
    void leave(State& s, const Lift& l, bool goofy, const Course& course) {
        const double t = time_, side = l.sideAcross(side_, false), down = Lift::getsOff + 0.58 + Lift::slow * t + 0.5 * 0.9 * t * t, out = 0.5 * 1.3 * t * t;
        double x = l.xAt(l.length - down, Lift::apart / 2 + side + out), y = l.yAt(l.length - down, Lift::apart / 2 + side + out);
        if (t == 0) swung_ = flat(s.pos - Vec3{x, y, 0});
        x += swung_.x * (1 - ease(t / 0.5)); y += swung_.y * (1 - ease(t / 0.5));
        const Ground g = course.sample(x, y);
        if (t == 0) high_ = std::max(0.0, s.pos.z - g.point.z);
        const double vd = Lift::slow + 0.9 * t, vo = 1.3 * t, faces = std::atan2(-l.uy, -l.ux);
        const Vec3 way{-l.ux * vd + l.rx * vo, -l.uy * vd + l.ry * vo, 0};
        const double k = 1 - ease(t / 0.4), to = std::atan2(way.y, way.x), from = across(faces, goofy);
        const double yaw = from + std::remainder(to - from, 2 * pi) * ease(t / (leaving * 0.8));
        faces_ = faces;
        State n;
        n.pos = g.point;
        n.up = unit(g.normal * (1 - k) + Vec3{0, 0, 1} * k);
        n.heading = unit(onPlane({std::cos(yaw), std::sin(yaw), 0}, n.up));
        n.vel = way + Vec3{0, 0, -(way.x * g.normal.x + way.y * g.normal.y) / g.normal.z};
        n.load = 2;  // they step off lightly
        if (k > 0) {
            n.pos.z += high_ * k;
            n.airborne = true;
            n.airTime = t;
            n.load = 0;
        }
        n.steady = 1;
        moved_ = true;  // the speed is given
        s = n;
        if (t >= leaving) stage_ = Off;
    }
};

}  // namespace board
