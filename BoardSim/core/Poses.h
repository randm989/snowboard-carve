// The poses that people hold in a scene, one after the other as in a comic: how they stand is there at once, and then nobody moves.
// A scene asks for one by its name (data/scenes/README.md). For whoever it says nothing about, one is picked by what they say.
// Standard C++17, no engine dependency.
#pragma once
#include "RiderPose.h"
#include <cstring>
#include <string>
#include <vector>

namespace rider {

struct Pose {
    const char* name;
    Vec3 left, right;             // the hands, from the middle of the chest: toward their left, ahead, up
    double bend = 0, lean = 0;    // of the back: forward, and to their left
    double hips = 0;              // bent forward there as well
    double nod = 0, tilt = 0;     // of the head
    Vec3 shift;                   // of the hips
    double turn = 0;              // of the shoulders to their left
    Vec3 stepL, stepR;            // of the boots, when they are out of their bindings
    double toesL = 0, toesR = 0;
    double heelL = 0, heelR = 0;  // of the boots, up from the snow, rad: 1.4 is on the tips of the toes, 2.7 lies back with the sole up, as on one's knees
};

inline const std::vector<Pose>& poses() {
    static const std::vector<Pose> all = [] {
        std::vector<Pose> p;
        const auto add = [&](const char* name, Vec3 left, Vec3 right) -> Pose& { p.push_back({}); Pose& one = p.back(); one.name = name; one.left = left; one.right = right; one.stepL = {-0.10, 0.05, 0}; one.stepR = {0.10, -0.03, 0}; one.toesL = 0.15; one.toesR = -0.15; return one; };
        // Standing about.
        { Pose& o = add("stands", {0.27, 0.07, -0.46}, {-0.29, 0.03, -0.46}); o.shift = {0.035, 0, -0.005}; o.lean = -0.04; o.tilt = 0.03; }
        { Pose& o = add("waits", {0.30, 0.06, -0.44}, {-0.19, 0.02, -0.33}); o.shift = {-0.05, 0, -0.01}; o.lean = 0.07; o.tilt = -0.05; }  // a hand on the hip
        { Pose& o = add("hips", {0.20, 0.03, -0.34}, {-0.20, 0.03, -0.34}); o.bend = -0.06; o.nod = 0.03; }
        { Pose& o = add("crossed", {-0.09, 0.25, -0.13}, {0.10, 0.21, -0.17}); o.bend = -0.05; o.shift = {0.04, 0, 0}; o.lean = -0.05; }
        { Pose& o = add("huddles", {-0.05, 0.22, -0.20}, {0.07, 0.24, -0.08}); o.bend = 0.20; o.nod = 0.10; o.tilt = 0.05; }
        { Pose& o = add("clasps", {0.03, 0.24, -0.25}, {-0.03, 0.26, -0.24}); o.bend = 0.10; o.nod = 0.05; }
        // Talking.
        { Pose& o = add("explains", {0.28, 0.07, -0.42}, {-0.24, 0.36, -0.10}); o.bend = 0.06; o.turn = 0.10; o.tilt = -0.05; }
        { Pose& o = add("offers", {0.33, 0.30, -0.16}, {-0.33, 0.30, -0.16}); o.bend = 0.04; o.nod = -0.05; }
        { Pose& o = add("shrugs", {0.38, 0.24, -0.13}, {-0.38, 0.24, -0.13}); o.bend = -0.03; o.tilt = 0.17; o.nod = 0.04; }
        { Pose& o = add("points", {0.20, 0.03, -0.34}, {-0.12, 0.50, 0.07}); o.bend = 0.10; o.turn = 0.25; o.shift = {0, 0.03, 0}; o.stepR = {0.06, -0.16, 0}; o.stepL = {-0.06, 0.14, 0}; }
        { Pose& o = add("thumbs", {0.20, 0.03, -0.34}, {-0.30, 0.02, 0.16}); o.bend = -0.06; o.turn = -0.15; o.tilt = -0.08; }  // over the shoulder
        { Pose& o = add("counts", {0.05, 0.28, -0.12}, {-0.03, 0.33, -0.06}); o.bend = 0.08; o.nod = 0.12; }
        // Glad.
        { Pose& o = add("cheers", {0.27, 0.12, -0.36}, {-0.30, 0.10, 0.54}); o.bend = -0.12; o.lean = 0.12; o.nod = -0.12; }
        { Pose& o = add("whoops", {0.36, 0.08, 0.50}, {-0.36, 0.08, 0.50}); o.bend = -0.16; o.nod = -0.16; }
        { Pose& o = add("fist", {0.28, 0.05, -0.42}, {-0.27, 0.31, -0.03}); o.bend = 0.05; o.lean = 0.05; o.turn = 0.12; }
        { Pose& o = add("laughs", {0.04, 0.17, -0.27}, {-0.30, 0.06, -0.42}); o.bend = 0.26; o.nod = -0.22; o.tilt = 0.10; }
        // Not so glad.
        { Pose& o = add("thinks", {-0.10, 0.20, -0.17}, {-0.02, 0.19, 0.12}); o.bend = 0.05; o.nod = 0.08; o.tilt = 0.06; o.shift = {0.04, 0, 0}; }
        { Pose& o = add("scratches", {0.27, 0.06, -0.44}, {-0.13, -0.02, 0.30}); o.bend = 0.05; o.tilt = 0.14; o.nod = 0.08; }
        { Pose& o = add("holds-back", {0.29, 0.33, -0.07}, {-0.29, 0.35, -0.05}); o.bend = -0.17; o.hips = -0.05; o.nod = 0.10; o.shift = {0, -0.05, -0.02}; o.stepR = {0.06, -0.22, 0}; o.stepL = {-0.06, 0.06, 0}; }  // both palms out
        { Pose& o = add("despairs", {0.15, 0.03, 0.30}, {-0.15, 0.03, 0.30}); o.bend = 0.07; o.nod = 0.10; }  // hands on the head
        { Pose& o = add("scolds", {0.20, 0.03, -0.34}, {-0.12, 0.38, 0.12}); o.bend = 0.18; o.turn = 0.12; o.shift = {0, 0.03, 0}; }
        // Looking.
        { Pose& o = add("peers", {0.16, 0.30, -0.36}, {-0.16, 0.30, -0.36}); o.bend = 0.38; o.hips = 0.35; o.nod = -0.05; o.shift = {0, -0.12, -0.10}; }
        { Pose& o = add("shades", {0.28, 0.05, -0.42}, {-0.08, 0.20, 0.27}); o.bend = 0.03; o.lean = 0.04; o.stepL = {-0.06, 0.12, 0}; o.stepR = {0.06, -0.10, 0}; }  // a hand over the eyes
        { Pose& o = add("hand", {0.28, 0.06, -0.42}, {-0.07, 0.34, 0.06}); o.bend = 0.10; o.nod = 0.10; o.tilt = 0.05; }  // looks at their own
        // Doing.
        { Pose& o = add("reaches", {0.23, 0.18, -0.34}, {-0.12, 0.46, -0.12}); o.bend = 0.34; o.hips = 0.14; o.nod = 0.05; o.shift = {0, 0.02, -0.03}; o.stepR = {0.05, -0.14, 0}; o.stepL = {-0.05, 0.12, 0}; }
        { Pose& o = add("carries", {0.18, 0.30, -0.20}, {-0.12, 0.42, -0.10}); o.bend = 0.10; o.nod = 0.22; }
        { Pose& o = add("flings", {0.42, 0.26, -0.02}, {-0.30, 0.34, 0.36}); o.bend = 0.18; o.lean = 0.12; o.turn = 0.55; o.shift = {0.05, 0.05, -0.03}; o.stepL = {0, 0.24, 0}; o.stepR = {0, -0.16, 0}; }
        // Down in the snow, for people out of their boards. The knees are under the hips and the boots behind them.
        const auto kneel = [](Pose& o) { o.shift = {0, 0.02, -0.46}; o.stepL = {-0.12, -0.42, -0.07}; o.stepR = {0.12, -0.42, -0.07}; o.toesL = o.toesR = 0; o.heelL = o.heelR = 2.8; };
        { Pose& o = add("kneels", {0.16, 0.28, -0.36}, {-0.16, 0.28, -0.36}); kneel(o); o.bend = 0.22; o.nod = 0.15; }
        { Pose& o = add("digs", {0.13, 0.42, -0.42}, {-0.15, 0.30, -0.46}); kneel(o); o.hips = 0.45; o.bend = 0.45; o.nod = 0.35; o.shift.y = -0.10; }
        { Pose& o = add("scoops", {0.05, 0.30, -0.44}, {-0.34, 0.34, -0.20}); kneel(o); o.hips = 0.40; o.bend = 0.35; o.turn = -0.35; o.nod = 0.35; o.shift.y = -0.08; }  // throws it aside
        { Pose& o = add("comforts", {0.10, 0.44, -0.24}, {-0.10, 0.44, -0.24}); kneel(o); o.hips = 0.10; o.bend = 0.20; o.nod = 0.12; }
        { Pose& o = add("sits", {0.24, 0.26, -0.34}, {-0.24, 0.26, -0.34}); o.shift = {0, -0.12, -0.74}; o.stepL = {-0.02, 0.44, 0}; o.stepR = {0.03, 0.52, 0}; o.heelL = -0.25; o.heelR = -0.35; o.hips = -0.12; o.bend = 0.42; o.nod = 0.18; }
        { Pose& o = add("buried", {0.34, 0.26, -0.14}, {-0.30, 0.34, -0.10}); o.bend = 0.14; o.tilt = 0.14; o.nod = 0.06; }  // for somebody in the snow up to the chest
        { Pose& o = add("pulled", {0.10, 0.50, 0.05}, {-0.10, 0.50, 0.05}); o.bend = 0.30; o.hips = 0.15; o.nod = 0.05; }
        { Pose& o = add("pulls", {0.10, 0.50, -0.10}, {-0.10, 0.50, -0.10}); o.hips = 0.10; o.bend = 0.10; o.shift = {0, -0.16, -0.14}; o.nod = 0.15; o.stepL = {-0.06, 0.16, 0}; o.stepR = {0.06, -0.14, 0}; }
        { Pose& o = add("calls", {0.09, 0.17, 0.17}, {-0.09, 0.17, 0.17}); o.bend = -0.05; o.nod = -0.12; o.shift = {0.02, 0, 0}; }  // hands round the mouth
        return p;
    }();
    return all;
}
inline const Pose* poseCalled(const std::string& name) { for (const Pose& p : poses()) if (name == p.name) return &p; return nullptr; }

// What somebody does as they say something in this mood, another one each time, and how they stand while others talk.
inline const Pose& poseFor(const std::string& who, const std::string& mood, bool speaks, int times) {
    static const std::vector<std::vector<const char*>> talks = {
        {"explains", "offers", "waits", "hips"},                 // plainly
        {"offers", "fist", "laughs", "cheers"},                  // glad
        {"hips", "scolds", "crossed", "shrugs"},                 // annoyed
        {"clasps", "scratches", "holds-back", "thinks"},         // worried
        {"waits", "thumbs", "crossed", "shrugs"}};               // wry
    static const std::vector<const char*> rests = {"stands", "crossed", "waits", "clasps", "hips"};
    unsigned h = 0;
    for (const char c : who) h = h * 31 + static_cast<unsigned char>(c);
    if (!speaks) return *poseCalled(rests[(h + unsigned(times)) % rests.size()]);
    const auto& of = talks[mood == "happy" || mood == "grin" ? 1 : mood == "annoyed" ? 2 : mood == "worried" ? 3 : mood == "wry" ? 4 : 0];
    return *poseCalled(of[(h + unsigned(times)) % of.size()]);
}

// Somebody in that pose. `round` turns all of them to their left, which only boots without a board can do.
inline void strike(Animator::Still& s, const Pose& p, double round = 0) {
    Figure f = Animator::nothing();
    f.yaw = -round;
    f.hips = p.shift; f.hipsForward = p.hips;
    f.chestForward = p.bend; f.chestSide = p.lean; f.chestTurn = p.turn;
    f.headForward = p.nod; f.headSide = p.tilt;
    f.left = p.left; f.right = p.right;
    s.figure = f;
    s.feet = {p.stepL, p.stepR};
    s.toes = {p.toesL, p.toesR};
    s.heels = {p.heelL, p.heelR};
}

}  // namespace rider
