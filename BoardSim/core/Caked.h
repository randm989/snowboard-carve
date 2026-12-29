// Snow that sticks to the rider where they lay in it, and shakes off as they ride. Standard C++17.
// Look/caked.hlsl draws it, and Look/make_look.py reads the table below.
#pragma once
#include "RiderPose.h"
#include "Snow.h"

namespace rider {

// Places on the outside of the clothes that snow sticks to, in the rest pose: where, how far round it the snow
// spreads, and which way it faces. Metres.
struct Patch { Bone bone; Vec3 at; double reach; Vec3 out; };
inline constexpr Patch patches[] = {
    {Head, {0, 0.139, 1.66}, 0.10, {0, 1, 0}},            // the face
    {Head, {0, 0.034, 1.828}, 0.12, {0, 0.2, 0.98}},      // the top of the hat
    {Head, {0, -0.15, 1.70}, 0.12, {0, -1, 0}},           // and its back and sides
    {Head, {0.10, 0, 1.70}, 0.11, {1, 0, 0}},
    {Head, {-0.10, 0, 1.70}, 0.11, {-1, 0, 0}},
    {Spine3, {0, 0.111, 1.36}, 0.17, {0, 1, 0}},          // chest and belly
    {Spine2, {0, 0.139, 1.13}, 0.17, {0, 1, 0}},
    {Spine3, {0.09, -0.17, 1.38}, 0.15, {0, -1, 0}},      // the back
    {Spine3, {-0.09, -0.17, 1.38}, 0.15, {0, -1, 0}},
    {Spine2, {0, -0.20, 1.17}, 0.17, {0, -1, 0}},
    {Pelvis, {0.09, -0.20, 0.95}, 0.15, {0, -1, 0}},      // the seat
    {Pelvis, {-0.09, -0.19, 0.95}, 0.15, {0, -1, 0}},
    {Pelvis, {0.245, -0.03, 0.92}, 0.16, {1, 0, 0}},      // the hips
    {Pelvis, {-0.24, -0.03, 0.92}, 0.16, {-1, 0, 0}},
    {UpperArmL, {0.316, -0.045, 1.425}, 0.14, {0.7, 0, 0.7}},  // the shoulders
    {UpperArmR, {-0.313, -0.045, 1.425}, 0.14, {-0.7, 0, 0.7}},
    {LowerArmL, {0.417, -0.13, 1.259}, 0.12, {0.36, -0.89, 0.27}},  // the elbows
    {LowerArmR, {-0.417, -0.13, 1.259}, 0.12, {-0.36, -0.89, 0.27}},
    {LowerArmL, {0.48, 0.045, 1.14}, 0.11, {0, 1, 0}},    // the forearms
    {LowerArmR, {-0.48, 0.045, 1.14}, 0.11, {0, 1, 0}},
    {HandL, {0.61, 0.07, 0.975}, 0.12, {0, 0.96, -0.29}},  // the gloves
    {HandR, {-0.61, 0.07, 0.975}, 0.12, {0, 0.96, -0.29}},
    {ThighL, {0.14, 0.09, 0.73}, 0.14, {0, 1, 0}},        // the legs, front and back
    {ThighR, {-0.14, 0.09, 0.73}, 0.14, {0, 1, 0}},
    {ThighL, {0.14, -0.135, 0.73}, 0.14, {0, -1, 0}},
    {ThighR, {-0.14, -0.135, 0.73}, 0.14, {0, -1, 0}},
    {CalfL, {0.19, 0.105, 0.49}, 0.13, {0, 1, 0}},        // the knees
    {CalfR, {-0.19, 0.105, 0.49}, 0.13, {0, 1, 0}},
    {CalfL, {0.22, 0.10, 0.34}, 0.13, {0, 1, 0}},         // the shins
    {CalfR, {-0.22, 0.10, 0.34}, 0.13, {0, 1, 0}},
    {CalfL, {0.22, -0.14, 0.33}, 0.13, {0, -1, 0}},       // and the calves
    {CalfR, {-0.22, -0.14, 0.33}, 0.13, {0, -1, 0}},
};
inline constexpr int patchCount = int(std::size(patches));

class Caked {
public:
    // How much snow to paint on each patch, 0 to 1. Little of it hardly shows, so this is more than is left there.
    std::array<float, size_t(patchCount)> on{};

    // Call each frame after Animator::update. What comes off flies away as snow of `snow`.
    void update(const Animator& animator, const board::State& s, const board::Course& course, board::Snow& snow, double dt) {
        if (dt <= 0) return;
        const bool down = s.fall != board::Fall::None;
        if (fallen_ && !down && !rose_) reset();  // put back on their feet somewhere, not got up
        if (animator.panel.on && !down) reset();  // a scene that holds them still is seen from close by, and they have brushed it off
        fallen_ = down;
        rose_ = s.rising;
        const Vec3 right = cross(s.up, s.heading);
        const auto world = [&](const Vec3& v) { return s.heading * v.x + right * v.y + s.up * v.z; };
        for (int i = 0; i < patchCount; ++i) {
            const Patch& p = patches[i];
            const BonePose& bone = animator.pose[size_t(p.bone)];
            const Vec3 from = world(bone.pos + bone.turn * (p.at - bones[p.bone].rest)), at = s.pos - s.up * snow.sink + from;
            Moving& m = moving_[size_t(i)];
            // How the ride moves comes from its speed: it goes in steps, more of them in one frame than the next, which is no shaking.
            const Vec3 speed = known_ ? s.vel + (from - m.from) * (1 / dt) : s.vel;
            const Vec3 smooth = m.speed + (speed - m.speed) * (known_ ? 1 - std::exp(-dt / 0.06) : 1.0);
            const double shaken = known_ ? length(smooth - m.speed) / dt : 0;  // m/s2
            m.from = from; m.speed = smooth;
            double& snowed = m.snow;
            if (down) stick(snowed, at, world(bone.turn * p.out), length(smooth), course, dt);
            on[size_t(i)] = snowed > 0.005 ? float(0.3 + 0.7 * std::pow(snowed, 0.75)) : 0;
            if (snowed <= 0) continue;
            // It melts and blows away slowly, and comes off in lumps where the body is shaken: at a hop, a landing or a swing of the arms.
            const double loosened = (1.0 / 70 + (down ? 0 : 0.006 * length(s.vel)) + 0.016 * std::max(0.0, std::min(shaken, 60.0) - 9)) * (down ? 0.3 : 1);
            const double off = std::min(snowed, (0.12 + snowed) * (1 - std::exp(-loosened * dt)));
            snowed -= off;
            m.due += off * p.reach * p.reach * 0.005;  // most of it blows away too fine to see
            if (m.due > 5e-6) {
                snow.crumb(at, smooth * 0.8 + world(bone.turn * p.out) * 0.4, m.due);
                m.due = 0;
            }
        }
        known_ = true;
    }
    void reset() { *this = {}; }
    // The most on any patch.
    double most() const { return double(*std::max_element(on.begin(), on.end())); }

private:
    struct Moving { Vec3 from, speed; double snow = 0, due = 0; };  // snow: how much is there, 0 to 1. due: come off and not flying yet, m^3
    std::array<Moving, size_t(patchCount)> moving_{};
    bool known_ = false, fallen_ = false, rose_ = false;

    static void stick(double& snowed, const Vec3& at, const Vec3& out, double speed, const board::Course& course, double dt) {
        const double top = course.height(at.x, at.y), hill = course.hill(at.x, at.y);
        board::Ground g;
        if (!course.paths.empty()) g = course.under(at);
        else { g = course.sample(at.x, at.y); g.point = {at.x, at.y, top > hill + 2 ? hill : top}; }  // a tree is not snow
        const double gap = dot(at - g.point, g.normal), facing = -dot(out, g.normal);
        const double loose = g.surface.loose, close = 0.05 + g.surface.depth;  // deep snow comes up round the body
        if (gap > close || loose <= 0) return;  // metal and rock leave nothing
        const double want = std::min(1.0, loose / 0.75) * std::max(0.0, std::min(1.0, 0.35 + facing + 4 * g.surface.depth));
        snowed = std::max(snowed, snowed + (want - snowed) * (1 - std::exp(-(2 + 2 * speed) * dt)));
    }
};

}  // namespace rider
