// BoardSim: snowboard edge and balance model. Standard C++17, no engine dependency.
//
// Axes match Unreal (X forward, Y right, Z up, left-handed) but units are metres,
// radians, seconds. Convert to centimetres at the Unreal boundary.
//
// The rider is an inverted pendulum standing on the board. The only things that act
// on that pendulum are gravity, the sideways force from the snow, and a limited amount
// of balancing effort. Every fall comes out of that sum; no rule compares the inputs.
#pragma once
#include <algorithm>
#include <cmath>

namespace board {

struct Vec3 {
    double x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
};
inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 onPlane(const Vec3& v, const Vec3& n) { return v - n * dot(v, n); }

enum class Fall { None, WashedOut, OverEdged, CaughtEdge };

struct Input {
    double lean = 0;  // left stick, -1..1, left/right as seen in the direction of travel
    // Foot weight on each side of the board, 0..1. Sides are named as seen riding nose
    // first, so they stay with the same part of the foot when the rider goes switch.
    // Regular riders have heels on the left and toes on the right; goofy is the reverse.
    double left = 0;   // left trigger
    double right = 0;  // right trigger
};

struct Ground {
    Vec3 normal{0, 0, 1};
    Vec3 point{0, 0, 0};  // any point on the surface under the board
};

// Starting values chosen for feel, not measured from a real board.
struct Tuning {
    double gravity = 9.81;
    double maxLean = 0.90;        // full stick, rad
    double maxEdge = 1.05;        // full trigger, rad
    double triggerCurve = 1.3;    // above 1 gives finer control near zero
    double leanSpeed = 2.2;       // fastest the rider can move their body, rad/s
    double edgeTime = 0.09;       // ankle response, s
    double comHeight = 1.0;       // m
    double balance = 0.35;        // sideways imbalance the rider can absorb, in g
    double balanceP = 40, balanceD = 13;
    double fallAngle = 1.2;       // past this the rider is down, rad
    double sidecut = 9.0;         // m; smaller turns tighter
    double glide = 0.04;          // base friction
    double edgeDrag = 0.05;       // extra friction along a buried edge
    double flatGrip = 0.10;       // sideways friction with the base flat
    double edgeGrip = 1.7;        // sideways grip of a buried edge, in g
    double catchGrip = 2.5;       // grip of an edge that leads the slide, in g
    double catchAngle = 0.10;     // tilt at which a leading edge fully bites, rad
    double slipScale = 0.30;      // m/s of slip at which grip saturates
    double yawTime = 0.12;        // s
    double alignRate = 2.5;       // flat board swinging to point where it is going, 1/s
    double fallLineRate = 4.0;    // flat board swinging downhill, 1/s
    double airDrag = 0.0045;      // 1/m
    double slideFriction = 0.45;  // after a fall
};

struct State {
    Vec3 pos, vel;
    Vec3 heading{1, 0, 0};    // tail to nose
    double yawRate = 0;       // positive turns the nose right
    double edge = 0;          // positive buries the board's right-hand edge
    double lean = 0;          // rider roll from the slope normal, positive right
    double leanRate = 0;
    double leanTarget = 0;
    int travel = 1;           // +1 nose first, -1 tail first
    Fall fall = Fall::None;
    // Telemetry for camera, animation, rumble and tuning.
    double sideForce = 0;     // snow force toward the board's right, in g
    double balancedLean = 0;  // lean that would exactly balance sideForce, rad
    double strain = 0;        // 0 balanced, 1 at the limit of what the rider can absorb
    double slip = 0;          // sideways board speed, m/s
    bool catching = false;    // the leading edge is digging in
    double catchImpulse = 0;  // recent speed lost to a leading edge, m/s, signed
};

class BoardSim {
public:
    Tuning tune;
    State s;

    void reset(const Vec3& pos, const Vec3& heading, double speed = 0) {
        s = State{};
        s.pos = pos;
        s.heading = heading * (1.0 / length(heading));
        s.vel = s.heading * speed;
        if (speed < 0) s.travel = -1;
    }

    // Riding away from the natural direction.
    bool ridingSwitch() const { return s.travel < 0; }

    // Call at a fixed rate; 1/120 s is the intended step.
    void step(const Input& in, const Ground& g, double dt) {
        const int sub = 2;
        for (int i = 0; i < sub; ++i) advance(in, g, dt / sub);
    }

private:
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
    static double sign(double v) { return v < 0 ? -1.0 : 1.0; }

    void advance(const Input& in, const Ground& ground, double dt) {
        const Vec3 n = ground.normal * (1.0 / length(ground.normal));
        s.vel = onPlane(s.vel, n);
        s.heading = onPlane(s.heading, n);
        s.heading = s.heading * (1.0 / length(s.heading));
        const Vec3 gravity{0, 0, -tune.gravity};
        const Vec3 downhill = onPlane(gravity, n);
        const double load = tune.gravity * n.z;  // normal force per unit mass

        if (s.fall != Fall::None) { slide(downhill, load, ground, n, dt); return; }

        const Vec3 right = cross(n, s.heading);
        const double vLong = dot(s.vel, s.heading);
        const double vLat = dot(s.vel, right);
        const double speed = length(s.vel);
        if (vLong > 0.4) s.travel = 1;
        if (vLong < -0.4) s.travel = -1;

        // Feet.
        const double weightRight = std::pow(clamp(in.right, 0, 1), tune.triggerCurve);
        const double weightLeft = std::pow(clamp(in.left, 0, 1), tune.triggerCurve);
        const double edgeTarget = (weightRight - weightLeft) * tune.maxEdge;
        s.edge += (edgeTarget - s.edge) * (1 - std::exp(-dt / tune.edgeTime));
        const double tilt = std::fabs(s.edge);
        const double hold = smooth(tilt / 0.35);

        // Snow. A tilted board is supported when it slides away from its buried edge,
        // and trips when it slides toward it.
        const bool leading = vLat * s.edge > 0;
        const double grip = tune.flatGrip + (leading ? tune.catchGrip * smooth(tilt / tune.catchAngle)
                                                     : tune.edgeGrip * std::sin(tilt));
        const double sideAcc = -grip * load * std::tanh(vLat / tune.slipScale);
        const double alongAcc = -(tune.glide + tune.edgeDrag * std::sin(tilt)) * load * std::tanh(vLong / 0.1)
                                - tune.airDrag * speed * vLong;
        s.catching = leading && grip > 0.6 && std::fabs(vLat) > 0.25;
        s.catchImpulse *= std::exp(-dt / 0.8);
        if (s.catching) s.catchImpulse -= sideAcc * dt;

        // Steering: sidecut on edge, drifting toward travel and the fall line when flat.
        double yawTarget = vLong * std::tan(s.edge) / tune.sidecut;
        if (speed > 0.05) yawTarget += (1 - hold) * tune.alignRate * vLat * vLong / (speed * speed) * std::min(1.0, speed);
        yawTarget += (1 - hold) * tune.fallLineRate * s.travel * dot(downhill, right) / tune.gravity;
        s.yawRate += (yawTarget - s.yawRate) * (1 - std::exp(-dt / tune.yawTime));

        // Balance.
        const double wanted = clamp(in.lean, -1, 1) * s.travel * tune.maxLean;
        s.leanTarget += clamp(wanted - s.leanTarget, -tune.leanSpeed * dt, tune.leanSpeed * dt);
        const double tipping = (load * std::sin(s.lean) - sideAcc * std::cos(s.lean)) / tune.comHeight;
        const double limit = tune.balance * tune.gravity / tune.comHeight;
        const double effort = clamp(tune.balanceP * (s.leanTarget - s.lean) - tune.balanceD * s.leanRate - tipping,
                                    -limit, limit);
        s.leanRate += (tipping + effort) * dt;
        s.lean += s.leanRate * dt;

        s.sideForce = sideAcc / tune.gravity;
        s.balancedLean = std::atan2(sideAcc, load);
        s.strain = std::fabs(tipping) / limit;
        s.slip = vLat;

        // Motion.
        s.vel = s.vel + (downhill + right * sideAcc + s.heading * alongAcc) * dt;
        const double turn = s.yawRate * dt;
        s.heading = s.heading * std::cos(turn) + right * std::sin(turn);
        move(ground, n, dt);

        if (std::fabs(s.lean) > tune.fallAngle) s.fall = cause();
    }

    // Names the fall after the fact, for feedback only.
    Fall cause() const {
        const double side = sign(s.lean);
        if (s.catchImpulse * side > 0.8) return Fall::CaughtEdge;
        if (std::fabs(s.edge) > 0.05 && side != sign(s.edge)) return Fall::OverEdged;
        return Fall::WashedOut;
    }

    void slide(const Vec3& downhill, double load, const Ground& ground, const Vec3& n, double dt) {
        const double speed = length(s.vel);
        const double drag = tune.slideFriction * load * dt;
        s.vel = speed > drag ? s.vel * (1 - drag / speed) + downhill * dt : Vec3{};
        s.strain = s.sideForce = 0;
        s.catching = false;
        move(ground, n, dt);
    }

    void move(const Ground& ground, const Vec3& n, double dt) {
        s.pos = s.pos + s.vel * dt;
        s.pos = s.pos - n * dot(s.pos - ground.point, n);
    }
};

}  // namespace board
