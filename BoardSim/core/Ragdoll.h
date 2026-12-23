// Ragdoll: the rider's body once it has lost the board's balance. Standard C++17, no engine
// dependency.
//
// Twelve stiff parts joined where a body is joined, with the feet strapped to the board. They
// have weight, hit the snow, slide and tumble. Muscles pull each joint toward a wanted pose
// with only as much strength as they have, so a rider can brace or curl up but a hard enough
// hit still throws the limbs about.
//
// Everything here is in the world, in metres. Joints and contacts are solved as positions
// (extended position-based dynamics), which stays stable however hard the fall is.
#pragma once
#include "JointLimits.h"
#include <algorithm>
#include <array>

namespace rider {

class Ragdoll {
public:
    enum Part { Deck, Hips, Chest, Skull, UpperL, ForeL, UpperR, ForeR, LegL, ShinL, LegR, ShinR, PartCount };
    enum Group { Trunk, Neckline, Arms, Legs, GroupCount };
    struct Plane { Vec3 point, normal; };
    static Plane nothing() { return {{0, 0, -1e6}, {0, 0, 1}}; }
    // How hard each group of muscles tries, 0 to 1, and the turn it wants of each part from the one it hangs on.
    struct Muscles {
        std::array<double, GroupCount> effort{};
        std::array<Quat, PartCount> wanted;
    };

    bool awake = false;

    // Starts from a pose and the one `dt` before it, given in the world as if the ride stood still. The
    // body goes on at the speed it had, though the board under it may just have been stopped.
    template <class PoseAt>
    void start(const PoseAt& now, const PoseAt& before, const Vec3& speed, const Vec3& boardSpeed, double dt, int fitting = 30) {
        for (int i = 0; i < PartCount; ++i) {
            const Bone bone = parts()[i].bone;
            const BonePose a = before(bone), b = now(bone);
            const Vec3 out = parts()[i].middle - bones[bone].rest;
            body_[i].pos = b.pos + b.turn * out;
            body_[i].turn = unit(b.turn);
            body_[i].vel = cap((body_[i].pos - (a.pos + a.turn * out)) * (1 / dt), 9) + (i == Deck || i == ShinL || i == ShinR ? boardSpeed : speed);
            body_[i].rate = cap(spin(b.turn * a.turn.inverse()) * (1 / dt), 12);
        }
        under_.fill(nothing());
        beside_.fill(nothing());
        for (int k = 0; k < fitting; ++k) hold();  // a drawn pose does not quite fit the joints
        shock = settled = 0;
        rough = 1;
        topple = tip = sag = middleSpeed = roll = spinning = {};
        touched = blocked = leading = false;
        awake = true;
    }

    // `ground` gives the surface under a point, and `beside` the side of the nearest trunk. `middle` is
    // where the ride thinks the rider is: the body may not stray far from it until something is in its way.
    template <class GroundAt, class BesideAt>
    void step(const Muscles& muscles, const GroundAt& ground, const BesideAt& beside, const Vec3& middle, double dt) {
        if (dt <= 0) return;
        for (int i = 0; i < touchCount; ++i) {
            const Vec3 p = at(touches()[i].part, touches()[i].spot);
            under_[i] = ground(p);
            beside_[i] = beside(p);
        }
        const int steps = std::max(1, int(std::ceil(dt * 480 - 1e-6)));
        const double h = dt / steps;
        shock *= std::exp(-dt / 0.18);
        for (int k = 0; k < steps; ++k) substep(muscles, middle, h);
    }

    // Where a point of the rest pose, fixed to a part, is now.
    Vec3 at(int part, const Vec3& rest) const { return body_[part].pos + body_[part].turn * (rest - parts()[part].middle); }
    const Quat& turn(int part) const { return body_[part].turn; }
    const Vec3& speedOf(int part) const { return body_[part].vel; }
    const Vec3& spinOf(int part) const { return body_[part].rate; }
    Vec3 middle() const { return mean([](const Body& b) { return b.pos; }); }
    Vec3 speed() const { return mean([](const Body& b) { return b.vel; }); }

    void shift(const Vec3& by) { for (Body& b : body_) b.pos = b.pos + by; }  // all of it, as it lies

    double settled = 0;    // 0 to 1, set by the rider once the ride has stopped: the snow packs round the body and holds it
    Vec3 middleSpeed;      // how the ride it belongs to is moving, m/s
    Vec3 topple;           // extra pull on the board, m/s2, to bring raised feet down
    Vec3 tip;              // and on the chest, to bring down one still crouched over the board
    Vec3 sag;              // and on the hips, when they are propped up in the air
    Vec3 roll, spinning;   // how the rider works the body round: about its own length, and flat on the snow, rad/s
    double lift = 0;       // and how fast the board is swung up to clear the snow on the way over, m/s
    double rough = 1;      // how much the snow drags on it, 1 on a groomed run
    bool leading = false;  // the ride follows the body, so nothing holds the body back
    double shock = 0;      // 0 to 1, how stunned by the last hit
    bool touched = false;  // the trunk or head has met the snow
    bool blocked = false;  // has met something standing in the way, and goes its own way from there
    static int parentOf(int part) { for (const Joint& j : joints()) if (j.child == part) return j.parent; return -1; }  // for the board, the left shin

private:
    struct Body { Vec3 pos, vel, rate; Quat turn; };
    struct PartInfo { Bone bone; Vec3 middle; double mass, inertia; };
    struct Joint {
        int parent, child;
        Vec3 spot;        // in the rest pose
        Group group;
        double strength;  // N m
        Joints kind;      // which of a person's joints, for how far it goes
        double side;      // 1 left, -1 right
        Vec3 axis;        // knees and elbows fold about this
        bool hinge() const { return kind == Joints::Knee || kind == Joints::Elbow; }
    };
    struct Touch { int part; Vec3 spot; double radius, grip; };
    static constexpr int touchCount = 29, jointCount = 12;
    using Pushes = std::array<double, touchCount>;

    std::array<Body, PartCount> body_;
    std::array<Plane, touchCount> under_, beside_;

    static Vec3 half(Bone a, Bone b) { return (bones[a].rest + bones[b].rest) * 0.5; }
    static const std::array<PartInfo, PartCount>& parts() {
        // Limbs spin about as easily every way here. It keeps them steady and nobody can tell.
        static const std::array<PartInfo, PartCount> list = {{
            {Board, {0, 0, 0.03}, 6, 0.6}, {Pelvis, {0, -0.03, 0.99}, 14, 0.22}, {Spine3, {0, -0.03, 1.36}, 25, 0.7}, {Head, {0, 0, 1.68}, 5, 0.06},
            {UpperArmL, half(UpperArmL, LowerArmL), 2.6, 0.05}, {LowerArmL, half(LowerArmL, HandL), 2.2, 0.05},
            {UpperArmR, half(UpperArmR, LowerArmR), 2.6, 0.05}, {LowerArmR, half(LowerArmR, HandR), 2.2, 0.05},
            {ThighL, half(ThighL, CalfL), 8, 0.16}, {CalfL, half(CalfL, FootL), 4, 0.10},
            {ThighR, half(ThighR, CalfR), 8, 0.16}, {CalfR, half(CalfR, FootR), 4, 0.10},
        }};
        return list;
    }
    // Knees point to the front and fold back, elbows the other way round.
    static Vec3 fold(Bone lower, const Vec3& front) {
        const Vec3 way = bones[lower + 1].rest - bones[lower].rest, axis = cross(way, front * -1);
        return axis * (1 / length(axis));
    }
    static const std::array<Joint, jointCount>& joints() {
        static const Vec3 knee{0, 1, 0}, elbow{0, -1, 0};
        static const std::array<Joint, jointCount> list = {{
            {Hips, Chest, bones[Spine2].rest, Trunk, 170, Joints::Back, 1, {}},
            {Chest, Skull, bones[Neck].rest, Neckline, 26, Joints::Neck, 1, {}},
            {Chest, UpperL, bones[UpperArmL].rest, Arms, 60, Joints::Arm, 1, {}},
            {Chest, UpperR, bones[UpperArmR].rest, Arms, 60, Joints::Arm, -1, {}},
            {UpperL, ForeL, bones[LowerArmL].rest, Arms, 40, Joints::Elbow, 1, fold(LowerArmL, elbow)},
            {UpperR, ForeR, bones[LowerArmR].rest, Arms, 40, Joints::Elbow, -1, fold(LowerArmR, elbow)},
            {Hips, LegL, bones[ThighL].rest, Legs, 170, Joints::Hip, 1, {}},
            {Hips, LegR, bones[ThighR].rest, Legs, 170, Joints::Hip, -1, {}},
            {LegL, ShinL, bones[CalfL].rest, Legs, 130, Joints::Knee, 1, fold(CalfL, knee)},
            {LegR, ShinR, bones[CalfR].rest, Legs, 130, Joints::Knee, -1, fold(CalfR, knee)},
            {ShinL, Deck, bones[FootL].rest, Legs, 60, Joints::Ankle, 1, {}},
            {ShinR, Deck, bones[FootR].rest, Legs, 60, Joints::Ankle, -1, {}},  // closes the loop
        }};
        return list;
    }
    static const std::array<Touch, touchCount>& touches() {
        static const std::array<Touch, touchCount> list = {{
            {Deck, {0.59, 0.145, 0}, 0, 0.30}, {Deck, {0.59, -0.145, 0}, 0, 0.30}, {Deck, {-0.59, 0.145, 0}, 0, 0.30}, {Deck, {-0.59, -0.145, 0}, 0, 0.30},
            {Deck, {0.77, 0, 0.09}, 0, 0.30}, {Deck, {-0.77, 0, 0.09}, 0, 0.30},
            {Deck, {0, 0.13, 0.02}, 0, 0.30}, {Deck, {0, -0.13, 0.02}, 0, 0.30},
            {Hips, {0.10, -0.03, 0.95}, 0.12, 0.45}, {Hips, {-0.10, -0.03, 0.95}, 0.12, 0.45},
            {Chest, {0, -0.03, 1.20}, 0.12, 0.45}, {Chest, {0.12, -0.02, 1.40}, 0.13, 0.45}, {Chest, {-0.12, -0.02, 1.40}, 0.13, 0.45},
            {Skull, {0, 0, 1.72}, 0.125, 0.35},
            {ForeL, bones[LowerArmL].rest, 0.05, 0.5}, {ForeR, bones[LowerArmR].rest, 0.05, 0.5},
            {ForeL, {0.60, -0.015, 1.02}, 0.05, 0.55}, {ForeR, {-0.60, -0.015, 1.02}, 0.05, 0.55},
            {ShinL, bones[CalfL].rest, 0.07, 0.45}, {ShinR, bones[CalfR].rest, 0.07, 0.45},
            {ShinL, half(CalfL, FootL), 0.07, 0.45}, {ShinR, half(CalfR, FootR), 0.07, 0.45},
            {Skull, {0, 0.08, 1.64}, 0.07, 0.35},
            // Between the others, so that a trunk does not fit in the gaps.
            {Deck, {0.30, 0.13, 0}, 0, 0.30}, {Deck, {0.30, -0.13, 0}, 0, 0.30}, {Deck, {-0.30, 0.13, 0}, 0, 0.30}, {Deck, {-0.30, -0.13, 0}, 0, 0.30},
            {LegL, half(ThighL, CalfL), 0.08, 0.45}, {LegR, half(ThighR, CalfR), 0.08, 0.45},
        }};
        return list;
    }

    template <class F> Vec3 mean(const F& of) const {
        Vec3 sum; double mass = 0;
        for (int i = 0; i < PartCount; ++i) { sum = sum + of(body_[i]) * parts()[i].mass; mass += parts()[i].mass; }
        return sum * (1 / mass);
    }

    void substep(const Muscles& m, const Vec3& middle, double h) {
        pull(m, h);
        const Vec3 astray = body_[Hips].pos - middle;
        const Vec3 level{astray.x, astray.y, 0};
        const double off = length(level), slack = 0.5;
        // It is held back from going further, but not reeled in: a body thrown past a ride that has stopped
        // stays where it lands, and is never dragged back up the hill.
        const Vec3 going{body_[Hips].vel.x - middleSpeed.x, body_[Hips].vel.y - middleSpeed.y, 0};
        const double closing = off > slack ? -dot(going, level) / off - 0.3 * length(middleSpeed) : 0;
        const double held = std::max(0.0, std::min(1.0, -closing / 0.5));
        const Vec3 back = off > slack && !blocked && !leading ? level * (-(off - slack) * 25 * (0.5 + off - slack) / off * held) : Vec3{};
        std::array<Body, PartCount> old = body_;
        body_[Deck].vel = body_[Deck].vel + topple * h;
        for (int i : {int(ShinL), int(ShinR)}) body_[i].vel = body_[i].vel + topple * h;
        body_[Chest].vel = body_[Chest].vel + tip * h;
        body_[Hips].vel = body_[Hips].vel + sag * h;
        if (length(roll) + length(spinning) > 0) work(h);
        for (Body& b : body_) {
            // Packed in, the snow carries it, or a body propped on its knees would sink a little for ever.
            b.vel = cap(b.vel * (1 - 25 * settled * h) + (Vec3{0, 0, -9.81 * (1 - settled)} + back) * h, 40);
            b.rate = cap(b.rate * (1 - (0.8 + 4 * settled) * h), 22);
            b.pos = b.pos + b.vel * h;
            b.turn = unit(spun(b.rate * h) * b.turn);
        }
        Pushes push{}, came{}, shove{}, met{};
        for (int i = 0; i < touchCount; ++i) {
            came[i] = dot(speedAt(i), under_[i].normal);
            met[i] = dot(speedAt(i), beside_[i].normal);
        }
        for (int k = 0; k < 3; ++k) { hold(); land(under_, push, came, h); land(beside_, shove, met, h); }
        for (int i = 0; i < PartCount; ++i) {
            body_[i].vel = (body_[i].pos - old[i].pos) * (1 / h);
            body_[i].rate = spin(body_[i].turn * old[i].turn.inverse()) * (1 / h);
        }
        for (int i = 0; i < touchCount; ++i) {
            if (push[i] > 0) rub(i, under_[i].normal, push[i] / h, came[i]);
            if (shove[i] > 0) { blocked = true; rub(i, beside_[i].normal, shove[i] / h, met[i]); }
        }
    }

    // A rider down on the snow gets round with hands, hips and heels, which is more than twelve parts can
    // push with. The body and legs are helped round as one, and still have to find their way over the snow.
    void work(double h) {
        const Vec3 about = middle(), turning = roll + spinning;
        const double rolls = length(roll), share = std::min(1.0, 14 * h);
        const Vec3 along = rolls > 0 ? roll * (1 / rolls) : Vec3{};
        for (int i : {int(Deck), int(Hips), int(Chest), int(LegL), int(ShinL), int(LegR), int(ShinR)}) {
            Body& b = body_[i];
            const Vec3 want = cross(turning, b.pos - about);
            const Vec3 now = b.vel - (rolls > 0 ? along * dot(b.vel, along) : Vec3{0, 0, b.vel.z});
            b.vel = b.vel + (want - now) * share;
            b.rate = b.rate + (turning - b.rate) * share;
            if (i != Hips && i != Chest) b.vel.z += (lift - b.vel.z) * share * (i == LegL || i == LegR ? 0.5 : 1);
        }
    }

    // Muscles turn each joint toward what is wanted, as fast as their strength allows.
    void pull(const Muscles& m, double h) {
        for (const Joint& j : joints()) {
            Body &a = body_[j.parent], &b = body_[j.child];
            const double ia = 1 / parts()[j.parent].inertia, ib = 1 / parts()[j.child].inertia;
            const bool second = j.parent == ShinR;  // both feet are on one board, and one ankle steers it
            const Vec3 want = second ? b.rate - a.rate : cap(spin(a.turn * m.wanted[j.child] * b.turn.inverse()) * 14, 14);
            const double effort = m.effort[j.group];
            // Even a limp joint is stiff enough not to swing like a gate.
            const Vec3 pushed = cap((want - (b.rate - a.rate)) * (1 / (ia + ib)), j.strength * effort * h);
            a.rate = a.rate - pushed * ia;
            b.rate = b.rate + pushed * ib;
            // Nearing the end of its range it pushes back by itself, more the nearer it is.
            Vec3 back;
            if (j.hinge()) {
                const double bent = folded(j), most = ranges[j.kind == Joints::Knee ? KneeBend : ElbowBend].most * degree;
                if (bent > 0) back = a.turn * j.axis * (within(bent, 0, most) - bent);
            } else {
                const Quat now = a.turn.inverse() * b.turn;
                back = a.turn * spin(eased(j.kind, now, j.side) * now.inverse());
            }
            const Vec3 stiff = cap(back * (60 * h / (ia + ib)), j.strength * h);
            a.rate = a.rate - stiff * ia;
            b.rate = b.rate + stiff * ib;
            const Vec3 drag = cap((b.rate - a.rate) * (1 / (ia + ib)), j.strength * 0.05 * h);
            a.rate = a.rate + drag * ia;
            b.rate = b.rate - drag * ib;
        }
    }

    void hold() {
        for (const Joint& j : joints()) {
            pin(j.parent, j.child, j.spot);
            const Quat &a = body_[j.parent].turn, &b = body_[j.child].turn;
            if (j.hinge()) {
                const Vec3 axis = a * j.axis;
                twist(j.parent, j.child, cross(axis, b * j.axis) * 0.5);
                const double bent = folded(j), most = ranges[j.kind == Joints::Knee ? KneeBend : ElbowBend].most * degree;
                // Turned past the far end, it is nearer to folding all the way than to going back through straight.
                const double over = bent > 0 ? std::max(0.0, bent - most) : bent < -1.6 ? bent + 6.2832 - most : bent;
                if (over != 0) twist(j.parent, j.child, axis * over);
            } else {
                const Quat now = a.inverse() * b;
                twist(j.parent, j.child, a * spin(now * stopped(j.kind, now, j.side).inverse()));
            }
        }
    }
    double folded(const Joint& j) const {
        const Quat &a = body_[j.parent].turn, &b = body_[j.child].turn;
        return foldOf(a * boneWay(parts()[j.parent].bone), b * boneWay(parts()[j.child].bone), a * j.axis);
    }
    // Shares out a turn that is `over` too far from parent to child.
    void twist(int a, int b, const Vec3& over) {
        const double ia = 1 / parts()[a].inertia, ib = 1 / parts()[b].inertia, each = 1 / (ia + ib);
        body_[a].turn = unit(spun(over * (ia * each)) * body_[a].turn);
        body_[b].turn = unit(spun(over * (-ib * each)) * body_[b].turn);
    }
    double give(int part, const Vec3& arm, const Vec3& way) const {
        const Vec3 c = cross(arm, way);
        return 1 / parts()[part].mass + dot(c, c) / parts()[part].inertia;
    }
    void shift(int part, const Vec3& arm, const Vec3& push) {
        body_[part].pos = body_[part].pos + push * (1 / parts()[part].mass);
        body_[part].turn = unit(spun(cross(arm, push) * (1 / parts()[part].inertia)) * body_[part].turn);
    }
    void kick(int part, const Vec3& arm, const Vec3& push) {
        body_[part].vel = body_[part].vel + push * (1 / parts()[part].mass);
        body_[part].rate = body_[part].rate + cross(arm, push) * (1 / parts()[part].inertia);
    }
    void pin(int a, int b, const Vec3& spot) {
        const Vec3 pa = at(a, spot), pb = at(b, spot), gap = pa - pb;
        const double d = length(gap);
        if (d < 1e-7) return;
        const Vec3 way = gap * (1 / d), ra = pa - body_[a].pos, rb = pb - body_[b].pos;
        const Vec3 push = gap * (1 / (give(a, ra, way) + give(b, rb, way)));
        shift(a, ra, push * -1);
        shift(b, rb, push);
    }

    Vec3 speedAt(int touch) const {
        const Touch& t = touches()[touch];
        return body_[t.part].vel + cross(body_[t.part].rate, at(t.part, t.spot) - body_[t.part].pos);
    }
    // Snow gives a little under a hard landing.
    void land(const std::array<Plane, touchCount>& planes, Pushes& push, const Pushes& came, double h) {
        const double soft = 4e-6 / (h * h);
        for (int i = 0; i < touchCount; ++i) {
            const Touch& t = touches()[i];
            const Plane& g = planes[i];
            const Vec3 p = at(t.part, t.spot), arm = p - body_[t.part].pos - g.normal * t.radius;
            double deep = t.radius - dot(p - g.point, g.normal);
            // Stopped as fast as it came, but eased out if it was in there already: a trunk, the side of a
            // box or a drawn pose that reached into the snow must not shoot it out.
            deep = std::min(deep, std::max(0.0, -came[i]) * 1.5 * h + 0.004 + (g.normal.z < 0.3 ? 0 : 0.05 * deep));
            if (deep <= 0 && push[i] <= 0) continue;
            const double more = std::max(-push[i], (deep - soft * push[i]) / (give(t.part, arm, g.normal) + soft));
            push[i] += more;
            shift(t.part, arm, g.normal * more);
        }
    }
    // Snow drags on whatever slides over it, and swallows the bounce.
    void rub(int touch, const Vec3& n, double pressed, double came) {
        const Touch& t = touches()[touch];
        const Vec3 arm = at(t.part, t.spot) - body_[t.part].pos - n * t.radius;
        const auto speed = [&] { return body_[t.part].vel + cross(body_[t.part].rate, arm); };
        const double out = dot(speed(), n), keep = std::max(0.0, -came * 0.12);
        if (out > keep) kick(t.part, arm, n * ((keep - out) / give(t.part, arm, n)));
        const Vec3 along = speed() - n * dot(speed(), n);
        const double slip = length(along);
        if (slip > 1e-6) {
            const Vec3 way = along * (1 / slip);
            kick(t.part, arm, way * -std::min(slip / give(t.part, arm, way), pressed * t.grip * rough * (1 + 1.5 * settled)));
        }
        if (t.part == Hips || t.part == Chest || t.part == Skull) {
            touched = true;
            shock = std::max(shock, std::min(1.0, (-came - 1.0) / 4));
        }
    }
};

}  // namespace rider
