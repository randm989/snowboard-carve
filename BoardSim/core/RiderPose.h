// RiderPose: turns the ride into a pose for every bone of the rider. Standard C++17, no
// engine dependency. It only reads the simulation and never changes it.
//
// There are no clips. Each frame the lean, edge, twist, load, slip and strain in
// board::State are turned into a Figure (hips, spine, hands and board), which is smoothed
// so arms and head trail the hips, then solved into bones with the feet fixed to the board.
// A fall is physics from its first moment: the ragdoll (Ragdoll.h) starts with the pose and
// speed the rider had. The Figures are then only what the rider tries to do about it, bracing,
// covering up and going loose. Riders who are not `limp` play a short sequence of Figures instead.
// With `State::rising` a fallen rider gets up from wherever they lie: round until the board is
// below the head, over onto the stomach, up on all fours, and the hands walk back to the feet.
// With `State::helped` too somebody is coming to pull them up (HelpUp in Riders.h), so they turn onto
// their seat instead, sit up with both arms out, and are drawn onto their feet by the hands.
//
// Output is in the rider's frame: origin under the board, X along the board's heading,
// Y right, Z out of the snow (Unreal axes), in metres. Each bone's rotation is relative to
// the model's rest pose, so in Unreal a bone's component-space rotation is
//     turn * referenceRotation
#pragma once
#include "BoardFlex.h"
#include "BoardSim.h"
#include "BodyGive.h"
#include "Courses.h"
#include "JointLimits.h"
#include "Ragdoll.h"
#include "RiderBones.h"
#include <array>
#include <initializer_list>
#include <vector>

namespace rider {

// A whole body in a few numbers. X runs along the board toward the rider's left foot, Y
// toward the toes, Z up. Goofy riders are the same Figure turned round at the end.
// Forward tips toward the toes, side tips toward the left foot, turn faces the left foot.
struct Figure {
    double yaw = 0;  // everything, about the board's middle
    Vec3 board{0, 0, 0};
    double boardForward = 0, boardSide = 0, boardTurn = 0;
    double flex = 0;  // how far the ends are bent up from the board's own shape, m: boardCamber is flat, more is bowed
    Vec3 hips{0, -0.05, 0.86};
    double hipsForward = 0, hipsSide = 0, hipsTurn = 0;
    double chestForward = 0, chestSide = 0, chestTurn = 0;  // on top of the hips
    double headForward = 0, headSide = 0, headTurn = 0;     // on top of the chest
    // From the middle of the chest, in its own axes.
    Vec3 left{0.42, 0.15, -0.28}, right{-0.42, 0.15, -0.28};
    double knees = 0.35;  // how far apart they point
};
// The board as it is modelled: arched off the snow in the middle, and touching it this far out.
inline constexpr double boardCamber = 0.015, boardContact = 0.59;
inline constexpr int figureSize = sizeof(Figure) / sizeof(double);
static_assert(sizeof(Figure) == 27 * sizeof(double), "Figure must hold only doubles");
inline double* numbers(Figure& f) { return &f.yaw; }
inline const double* numbers(const Figure& f) { return &f.yaw; }

// One moment of a sequence. At a hit the body arrives at full speed and stops there.
struct Key {
    double time;
    Figure figure;
    bool hit = false;
};

class Animator {
public:
    bool goofy = false;
    // Poses per second, for the drawn look of the trailer: 12 is "on twos". 0 is smooth.
    double posesPerSecond = 0;
    double offBeat = 0;  // how far into a drawing's time the first one is over, 0 to 1, so that a crowd isn't drawn anew all at once
    // The body gives and the board flexes with the snow. Off for the many riders seen from afar.
    bool lively = true;
    // Somebody else's ride, moved elsewhere and seen late. A body that falls is not quite the one they see, so it keeps close to theirs.
    bool guest = false;
    std::array<BonePose, BoneCount> pose;
    // A person's own way of holding themselves, added to what the ride asks for: a tuck, a tired slump,
    // stiff arms, a look over the shoulder. All nothing for the player.
    Figure manner = nothing();
    // Turned off for people who must cost little: the scarf, and the loose body once a fall is under way.
    bool scarf = true, limp = true;
    bool shaped = true;       // see Trials.h; false: the body carves as it did before it was measured against real riders
    bool looseAtOnce = true;  // see Trials.h; false: a fall starts as a Figure, and the body goes loose as it comes down
    bool resting = false;  // someone getting up stays down, sitting or on their knees, until this is cleared
    bool glances = false;  // somebody who fell sits up, stays there and looks at `glance`, a place in the world
    Vec3 glance;
    bool afoot = false;    // out of the bindings, so the board isn't there: its bones go far under the snow, where nobody sees it
    // Hands that have hold of something in the world: how much of each arm has gone there, 0 to 1, and where.
    struct Grip { std::array<Vec3, 2> at; double share = 0; } grip;
    // The right hand goes into the pocket on the left of the chest and brings something out on a flat palm, before them with a straight
    // arm. How much of the arm does that, how far it has come from the pocket, how far the palm is turned up, all 0 to 1.
    // Or it takes something from a place in the world first, palm down on it, and carries it from there: how much of the arm has gone to it.
    struct Offer { double share = 0, out = 0, up = 0, takes = 0; Vec3 from; } offer;
    double bodyScale = 1;  // Outfit::tall: how large the body is drawn, for what it takes hold of and looks at
    // Somebody on skis. They face the way they go, so the ride has to be handed over turned, by across() below.
    struct Skis {
        static constexpr double childs = 0.82;  // how long a child's are for their size
        bool on = false;
        double pizza = 0;  // 0 side by side, 1 the tips together and the tails far apart
        double tuck = 0;   // 1 is down in a racer's crouch
        double lean = 0;   // into a turn, rad, more is to the right. across() leaves it here
    } skis;
    // The same ride, as if on a board that lies across it under somebody who looks down the hill.
    static board::State across(board::State s, Skis& skis) {
        const bool falls = s.fall != board::Fall::None;
        skis.lean = falls ? 0 : clamp(s.lean, -0.9, 0.9) * s.travel;
        const Vec3 on = s.heading * s.travel;
        s.heading = cross(on, s.up);
        s.travel = 1;
        s.lean = falls ? s.fall == board::Fall::OverNose || s.fall == board::Fall::Collided ? 0.2 : -0.2 : 0;  // most sit down
        s.edge = s.leanRate = s.balancedLean = s.yawRate = s.skid = s.handDown = 0;
        return s;
    }
    // One held pose, as in a comic: nothing moves until `change` counts on, and then the next one is there at once. The figure is added to
    // how they would stand, but its hands are where they go, and with the boots free each foot may stand elsewhere. With `flutters`
    // their scarf goes on moving in the air meanwhile, on ones, and nothing else of them does. Whoever sits or lies is held just as they are.
    struct Still {
        bool on = false, flutters = false, looks = false;
        int change = 0;
        Figure figure = nothing();
        std::array<Vec3, 2> feet{};         // from where the board has them, left and right
        std::array<double, 2> toes{};       // and turned toward the left, rad
        std::array<double, 2> heels{};      // and with the heel up, rad
        Vec3 look;                          // a place in the world, if `looks`
    } panel;
    int drawings() const { return drawings_; }  // counts the poses that were drawn
    // For whoever is being helped up: the way their toes will point, level enough, and whether the other one is there yet.
    struct Helped { Vec3 toes; bool here = false; } help;
    const Animator* inStep = nullptr;  // drawn on the same frames as this one, so that hands which hold each other stay together
    static Figure nothing() { Figure f; for (int i = 0; i < figureSize; ++i) numbers(f)[i] = 0; return f; }

    void reset() {
        const bool was = lively, theirs = guest;
        const double beat = offBeat;
        *this = Animator(goofy, posesPerSecond);
        offBeat = beat;
        lively = was; guest = theirs;
    }
    explicit Animator(bool goofy_ = false, double posesPerSecond_ = 0) : goofy(goofy_), posesPerSecond(posesPerSecond_) {
        for (int i = 0; i < BoneCount; ++i) pose[size_t(i)].pos = bones[i].rest;
    }

    Vec3 wind;        // of a gust passing by, m/s: it blows the scarf about, and nothing else
    double sunk = 0;  // how deep in the snow the rider is drawn (Snow::sink), so that the scarf stays on top of it

    // Call once a frame, after the simulation. Getting up plays while `rising` is set, from
    // the last fall, or from sitting on the snow if there was none. With a course, a falling body
    // lands on its real bumps, banks and trunks. Without one the snow is flat under the board.
    void update(const board::State& s, const board::Input& in, const board::Tuning& tune, double dt, bool rising = false, const board::Course* course = nullptr) {
        board_ = s.board;
        dt = std::max(dt, 1e-4);  // also when no time has gone by, or speeds would be nothing over nothing
        dt = clamp(dt, 0, 0.05);
        clock_ += dt;
        fresh_ = false;
        if (panel.on && !settling_) { hold(s, in, tune, dt, rising, course); return; }
        if (!settling_) keeps_ = false;
        quick_ = tune.pace;
        const double face = goofy ? -1 : 1;
        const bool climbing = s.rising && s.fall != board::Fall::None && (doll_.awake || up_ == Up::Crawling);
        const bool landing = limp && !looseAtOnce && fallTime_ >= 0 && riseTime_ < 0;  // too soon, the body is not loose yet
        if (s.rising && !climbing && !landing) rising = true;  // seen from afar, without a loose body: by the numbers
        const bool sits = glances && s.fall != board::Fall::None && !s.rising;
        if (sits) { rising = true; side_ = -1; }
        board::State upright = s;  // what a rider getting up is aiming for
        if (rising) upright.lean = upright.edge = upright.strain = upright.yawRate = 0;
        if (climbing) { upright = stoodUp(s, 1 - smooth((upTime_ - onFeet) / (hops - onFeet))); upright.load = s.load; }  // just as the ride will set off, or the body would jump into it
        const double soon = 1 - std::exp(-dt / 0.2), up = s.fall == board::Fall::None && !rising && !s.seated ? 1 : 0;
        onSkis_ += ((skis.on ? up : 0) - onSkis_) * soon; pizza_ += (skis.pizza - pizza_) * soon; tuck_ += (skis.tuck - tuck_) * soon;
        if (!started_) { onSkis_ = skis.on ? up : 0; pizza_ = skis.pizza; tuck_ = skis.tuck; }
        Figure wanted = ride(upright, in, tune, face, dt);
        if (skis.on && !s.seated) wanted = skiing();
        if (rising || s.fall != board::Fall::None) step_ = {};
        if (s.fall != board::Fall::None || !started_) { pointed_ = s.heading; stoodOn_ = s.up; }
        if (rising) {
            if (riseTime_ < 0) {
                from_ = drawn();
                eased_ = {};
                riseTime_ = started_ ? 0 : 0.25;  // already sitting if nothing came before
                if (doll_.awake) from_ = lying();
                doll_.awake = false;
            }
            riseTime_ += dt;
            if (resting || sits) riseTime_ = std::min(riseTime_, 0.65);
            now_ = rise(riseTime_, wanted);
            if (resting) for (int i = 0; i < figureSize; ++i) numbers(now_)[i] += numbers(manner)[i];
            if (sits) {
                const Vec3 to = unit(glance - s.pos - s.up * 0.7);
                const double round = std::atan2(dot(to, s.heading), dot(to, cross(s.up, s.heading))), seen = smooth(riseTime_ / 0.65);
                now_.headTurn += (clamp(std::remainder((face > 0 ? round : round + pi) - now_.hipsTurn - now_.chestTurn, 2 * pi), -1.3, 1.3) - now_.headTurn) * seen;
                now_.headForward += (0.05 - now_.hipsForward - now_.chestForward - now_.headForward) * 0.7 * seen;
            }
            grounded_ = true;
            snapTo(now_);
        } else if (climbing) {
            getUp(s, course, wanted, face, dt);
        } else if (s.fall != board::Fall::None) {
            const bool lost = fallTime_ < 0;
            if (lost) {
                from_ = drawn(); fallTime_ = 0; still_ = stood_ = spent_ = 0; fell_ = false;
                side_ = s.lean * face < 0 ? -1 : 1; ahead_ = s.travel * face;
                pace_ = 0.8 + 0.35 * smooth(length(s.vel) / 11);  // a slow fall takes its time
                trunk_ = s.fall == board::Fall::Collided && course && trunkAhead(s, *course);
                gentle_ = s.fall == board::Fall::Collided || s.fall == board::Fall::Crumpled || s.airborne ? 0 : slowly(length(s.vel));
                caught_ = 0;
                luck_ = std::sin(clock_ * 37 + s.pos.x * 5 + s.pos.y * 3);  // no two are quite alike
            }
            fallTime_ += dt * pace_;
            guard_ += dt;
            up_ = Up::Down;
            if (lost && limp && looseAtOnce) letFly(s, face);
            if (lost) { eased_ = {}; late_ = 0; }
            now_ = doll_.awake ? loose() : fall(s.fall, fallTime_);
            grounded_ = true;
            if (doll_.awake || (limp && (fallTime_ >= (trunk_ ? 0 : letGo(s.fall)) || (course && atTrunk(s, *course))))) {
                if (!doll_.awake) tip(s, face, dt);
                tumble(s, course, face, dt);
            }
        } else {
            // They are up before this body is, so it is quick about the rest.
            if (guest && fallTime_ >= 0 && (doll_.awake || up_ == Up::Crawling)) { lying_ = doll_.awake ? body(s) : shapeOf(face); late_ = gather; }
            if (up_ == Up::Crawling && s.steady > 0 && !guest) speed_ = {};  // off the snow from the pose they are in
            else if (!started_ || fallTime_ >= 0) snapTo(wanted);
            fallTime_ = riseTime_ = -1;
            doll_.awake = fell_ = trunk_ = false;
            up_ = Up::Down;
            speedWas_ = s.vel;
            const double swung = turnedBy(s);
            keepUpright(s, face);
            follow(wanted, swung, dt);
            past_[0] = past_[1];
            past_[1] = {shaken(now_), facing(s), dt};
            grounded_ = false;
        }
        started_ = true;
        const bool riding = !rising && !climbing && s.fall == board::Fall::None;
        if (!riding || !lively) give_ = {};
        if (rising || up_ == Up::Crawling || !lively) {
            flex_ = {};
        } else if (doll_.awake) {
            const Vec3 going = doll_.speedOf(Ragdoll::Deck);
            flex_.tumble(dot(going - deckSpeed_, doll_.turn(Ragdoll::Deck) * Vec3{0, 0, 1}), dt);
            deckSpeed_ = going;
        } else {
            flex_.ride(s, in, course, s.press / tune.stance, dt);
            deckSpeed_ = s.vel;
            if (riding) give_.step(s, tune.gravity, tune.pace, face, flex_.nose, flex_.tail, dt);
        }

        wait_ -= dt;
        if (inStep ? !inStep->fresh_ : posesPerSecond > 0 && wait_ > 0) return;
        const double every = inStep ? inStep->posesPerSecond : posesPerSecond, held = every > 0 ? 1 / every : dt;
        wait_ = every > 0 ? std::max(0.0, wait_ + held * (drawings_ == 0 ? 1 - offBeat : 1)) : 0;
        fresh_ = true;
        ++drawings_;
        if (offer.takes > 0) taken_ = about({0, 0, 1}, face < 0 ? pi : 0) * (facing(s).inverse() * (offer.from - s.pos)) * (1 / bodyScale) + Vec3{0, 0, sunk};
        for (size_t i = 0; i < 2; ++i) if (grip.share > 0) holds_[i] = about({0, 0, 1}, face < 0 ? pi : 0) * (facing(s).inverse() * (grip.at[i] - s.pos)) * (1 / bodyScale) + Vec3{0, 0, sunk};
        handsShare_ = 1 - std::exp(-held / 0.05);
        if (up_ == Up::Crawling && s.helped && upTime_ < onFeet) sitUp(s, face, held); else if (up_ == Up::Crawling) crawl(s, face, held); else if (up_ == Up::Rolling || up_ == Up::Swinging) laidOut(s, course, face, held); else if (doll_.awake) assemble(body(s), face); else solve(riding ? shaken(now_) : now_, face);
        if (fell_ && riseTime_ >= 0 && riseTime_ < gather) gatherUp(s, face, riseTime_, dt);
        if (late_ > 0) { late_ -= held; assemble(mix(lying_, shapeOf(face), smooth(1 - late_ / gather)), face, true); }
        if (scarf) hangScarf(s, course, held);
        bindings();
        if (afoot) for (Bone b : {Board, BoardNose, BoardTail, BindingL, BindingR}) pose[size_t(b)].pos.z -= 6;
    }

    // Call after update with the ride itself. It changes nothing before a fall. From then on the ride goes
    // where the body does. A rider who is getting up (State::rising) is moved here, and stands at the end of it.
    void holdBack(board::State& s, double dt) {
        if (s.fall == board::Fall::None) return;
        if (up_ == Up::Ready) {
            const Vec3 off{home_.x - s.pos.x, home_.y - s.pos.y, 0};
            s.pos = s.pos + off - Vec3{0, 0, dot(off, s.up) / std::max(0.2, s.up.z)};  // along the slope, not out into the air
            s.heading = unit(board::onPlane(start_, s.up));
            s.vel = {};
            up_ = Up::Crawling;
            upTime_ = 0;
            wait_ = 0;  // the board has gone to where they will stand, so a pose held from before would be in the wrong place
        } else if (up_ == Up::Crawling && s.helped && upTime_ < onFeet) {
            // Round on the seat, with the hips where they are, until the feet are toward whoever helps.
            s.vel = {};
            const Vec3 side = cross(s.up, s.heading), across = board::onPlane(end_, s.up);
            const double left = std::atan2(dot(across, side), dot(across, s.heading)), turn = clamp(left, -4.5 * dt, 4.5 * dt) * smooth(upTime_ / 0.2);
            const double face = goofy ? -1 : 1;
            const Vec3 was = side * face;
            s.heading = unit(board::onPlane(s.heading * std::cos(turn) + side * std::sin(turn), s.up));
            const Vec3 by = (cross(s.up, s.heading) * face - was) * sitsBack;
            s.pos = s.pos + by - s.up * dot(by, s.up);
            turning_ = std::fabs(left);
        } else if (up_ == Up::Crawling) {
            s.vel = {};
            // On hands and knees, round the rest of the way until the board lies across the hill.
            const Vec3 across = board::onPlane(end_, s.up), side = cross(s.up, s.heading);
            const double left = std::atan2(dot(across, side), dot(across, s.heading)), turn = clamp(left, -2.0 * dt, 2.0 * dt);
            if (upTime_ > gather) s.heading = unit(board::onPlane(s.heading * std::cos(turn) + side * std::sin(turn), s.up));
            if (std::fabs(left) > 0.05) upTime_ = std::min(upTime_, fours);
            if (upTime_ >= hops) hop(s);
        } else if ((up_ == Up::Rolling || up_ == Up::Swinging) && gathered_ < gather) {
            s.vel = {};
        } else if (doll_.awake && !s.airborne) {
            doll_.leading = true;
            const Vec3 off = doll_.middle() - s.pos;
            const Vec3 going = doll_.speed() + (off - s.up * dot(off, s.up)) * 4;
            s.vel = s.vel + (going - s.up * dot(going, s.up) - s.vel) * (1 - std::exp(-dt / 0.05));
        }
    }

    // Seconds until a rider told to rise is standing.
    static constexpr double riseSeconds = 1.9;
    Figure figure() const { return shaken(now_); }
    const Ragdoll& ragdoll() const { return doll_; }
    // On hands and knees, and how far each hand, left or right, is off the snow on its way back to the feet, m.
    bool leaning() const { return up_ == Up::Crawling && !doll_.awake && !lifted_; }
    // For whoever helps them: 0 until they sit there with their arms out, and from then on how far up they are, 1 on their feet.
    bool reaching() const { return lifted_ && up_ == Up::Crawling && upTime_ >= reaches; }
    double pulled() const { return up_ != Up::Crawling || !lifted_ ? 0 : clamp((upTime_ - holds) / (onFeet - holds), 0, 1); }
    // The feet are bolted across the hill this far in front of the seat, m.
    static constexpr double sitsBack = 0.54;
    double handUp(int which) const { return upTime_ > fours + 0.88 ? 1 : 0.13 * std::sin(pi * plant_[size_t(which)].swing); }
    // The tips of the fingers, left or right, and how much of that hand trails in the snow, 0 to 1.
    Vec3 fingers(int which) const {
        const Bone hand = which ? HandR : HandL;
        return pose[size_t(hand)].pos + pose[size_t(hand)].turn * (unit(bones[hand].rest - bones[hand - 1].rest) * 0.09);
    }
    // Just over the middle of an open right hand, where something lies in it.
    Vec3 palm() const { return pose[HandR].pos + pose[HandR].turn * (unit(bones[HandR].rest - bones[LowerArmR].rest) * 0.075 + inside * 0.055); }
    double trailing(int which) const { return trail_[size_t(which)] * smooth((0.20 - pose[which ? HandR : HandL].pos.z) / 0.06); }
    // How much of each hand has hold of the board, 0 to 1.
    double grabbing(int which) const { return grab_[size_t(which)]; }
    // The boot that is out of its binding and on the snow, or root for none.
    Bone pushing() const { return step_.out >= 1 && step_.off.z < 0 ? step_.foot ? FootR : FootL : Root; }
    const BoardFlex& boardFlex() const { return flex_; }
    // How much longer and wider than the model a bone's part of it is to be drawn, about the bone. Only boards differ.
    Vec3 stretch(int bone) const {
        if (bone != Board && bone != BoardNose && bone != BoardTail) return {1, 1, 1};
        const board::Boards::Size z = board::Boards::size(board_, bone == BoardNose ? 1 : bone == BoardTail ? -1 : 0);
        return {z.along, z.across, z.up};
    }
    // holdBack has just moved the ride to where the rider gets up, so until the next update `pose` is not where the ride is.
    bool movedOn() const { return up_ == Up::Crawling && upTime_ == 0; }

private:
    // ---------- one held pose ----------
    void hold(const board::State& s, const board::Input& in, const board::Tuning& tune, double dt, bool rising, const board::Course* course) {
        const bool stands = s.fall == board::Fall::None && !rising && !s.seated;
        const bool same = keeps_ && kept_.change == panel.change && kept_.stands == stands && kept_.glances == glances && kept_.afoot == afoot && kept_.goofy == goofy && length(kept_.at - s.pos) < 0.05
            && kept_.offer.share == offer.share && kept_.offer.out == offer.out && kept_.offer.up == offer.up && kept_.offer.takes == offer.takes
            && kept_.grip.share == grip.share && length(kept_.grip.at[0] - grip.at[0]) < 0.01
            && !(panel.looks && kept_.time > 0.5 && length(panel.look - struck_.look) > 1);  // and eyes that follow something go after it in jumps
        kept_.time += dt;
        if (same) {
            if (!panel.flutters || !stands || !scarf) return;
            board::State at = s;
            at.vel = {};
            ++drawings_;
            hangScarf(at, course, dt);
            return;
        }
        const double face = goofy ? -1 : 1;
        keeps_ = true;
        kept_ = {panel.change, stands, glances, afoot, goofy, s.pos, offer, grip, 0};
        struck_ = panel;
        const double rate = posesPerSecond;
        posesPerSecond = 0;
        settling_ = true;
        if (stands) {
            const Figure own = manner;
            manner = nothing();
            board::State at = s;
            at.vel = {}; at.yawRate = 0;
            if (!started_ || fallTime_ >= 0 || riseTime_ >= 0) update(at, in, tune, dt, false, course);
            for (int i = 0; i < 40; ++i) base_ = ride(at, {}, tune, face, 0.05);
            if (skis.on) base_ = skiing();
            manner = own;
        } else for (int i = 0; i < 40; ++i) update(s, in, tune, 0.05, rising, course);  // however they sit or lie, they have settled into it
        settling_ = false;
        posesPerSecond = rate;
        if (!stands) return;
        eased_ = {};
        aside_ = {};
        step_ = {};
        give_ = {};
        flex_ = {};
        Figure f = base_;
        f.hipsTurn = f.chestTurn = f.headTurn = f.hipsSide = f.chestSide = 0;
        for (int i = 0; i < figureSize; ++i) numbers(f)[i] += numbers(struck_.figure)[i];
        f.left = struck_.figure.left; f.right = struck_.figure.right;
        f.headForward = struck_.figure.headForward + clamp(-0.85 * (f.hipsForward + f.chestForward), -0.95, 0.5);
        if (struck_.looks) {
            const Vec3 to = struck_.look - s.pos - s.up * (1.6 * bodyScale), right = cross(s.up, s.heading);
            const double round = std::remainder(std::atan2(dot(to, s.heading) * face, dot(to, right) * face) - f.yaw, 2 * pi), left = clamp(round, -2.0, 2.0) - f.hipsTurn - f.chestTurn;
            f.hipsTurn += 0.10 * left; f.chestTurn += 0.25 * left;
            f.headTurn = clamp(0.65 * left, -1.15, 1.15) + struck_.figure.headTurn;
            f.headForward = clamp(f.headForward - 0.8 * std::atan2(dot(to, s.up), std::hypot(dot(to, s.heading), dot(to, right))), -0.95, 0.7);
        }
        now_ = f;
        gaze_ = f.hipsTurn + f.chestTurn + f.headTurn;
        gazeSpeed_ = 0;
        for (int i = 0; i < figureSize; ++i) numbers(speed_)[i] = 0;
        grounded_ = false;
        trail_ = grab_ = {};
        handsShare_ = 1;
        wait_ = 0;
        fresh_ = true;
        ++drawings_;
        if (offer.takes > 0) taken_ = about({0, 0, 1}, face < 0 ? pi : 0) * (facing(s).inverse() * (offer.from - s.pos)) * (1 / bodyScale) + Vec3{0, 0, sunk};
        for (size_t i = 0; i < 2; ++i) if (grip.share > 0) holds_[i] = about({0, 0, 1}, face < 0 ? pi : 0) * (facing(s).inverse() * (grip.at[i] - s.pos)) * (1 / bodyScale) + Vec3{0, 0, sunk};
        solve(f, face);
        if (scarf) {  // it hangs as it would after a while, and only then holds still
            board::State at = s;
            at.vel = {};
            hung_ = false;
            for (int i = 0; i < 40; ++i) hangScarf(at, course, 0.05);
        }
        bindings();
        if (afoot) for (Bone b : {Board, BoardNose, BoardTail, BindingL, BindingR}) pose[size_t(b)].pos.z -= 6;
    }
    struct Kept { int change = 0; bool stands = false, glances = false, afoot = false, goofy = false; Vec3 at; Offer offer; Grip grip; double time = 0; } kept_;
    Still struck_;  // as it was when they jumped into it
    bool keeps_ = false, settling_ = false;
    int drawings_ = 0;
    Figure base_;    // how they would stand there by themselves

    static constexpr double pi = 3.14159265358979;
    static constexpr double thigh = 0.408, calf = 0.400, upperArm = 0.287, foreArm = 0.256;
    static constexpr int scarfPoints = 6;
    static constexpr Vec3 inside{0.7071, 0, -0.7071};  // the way the right palm looks as the hand is modelled

    Figure now_, from_, speed_;
    double gaze_ = 0, gazeSpeed_ = 0;  // where the eyes point, turned from the toes toward the left foot
    Vec3 pointed_, stoodOn_;           // the way the board pointed and the snow faced, a frame ago
    double curled_ = 0;  // how far drawn up in a flip
    double drawn_ = 0, rolls_ = 0;  // pulled in to turn faster in the air, or stretched out (negative), and how much of that is a flip
    double clock_ = 0, swing_ = 0, whip_ = 0, thrown_ = 0, over_ = 0, topple_ = 0, press_ = 0, lead_ = 0, aimed_ = 0, fold_ = 0, alarm_ = 0, strain_ = 0, guard_ = 0, paddle_ = 0, wait_ = 0, careful_ = 0, fallTime_ = -1, riseTime_ = -1, side_ = 1, ahead_ = 1, gentle_ = 0, caught_ = 0, elbowsIn_ = 0;
    double sweeping_ = 0, toeArms_ = 0, heelArms_ = 0;  // how big a turn the arms swing for, and how far they have come
    double toeing_ = 0, heeling_ = 0, linking_ = 0, leaned_ = 0, rolling_ = 0;  // how much of a toe and a heel turn the body is in, and how quickly turn follows turn
    std::array<double, 2> trail_{}, grab_{};  // how far each hand, left and right, has gone to the snow and to the board
    double leads_ = 1, leans_ = 1;            // 1 when the left foot leads, and when they lean over the toes, else -1
    double rolled_ = 0;                       // how much of the board's roll onto one end is drawn with that, 0 to 1
    double tucked_ = 0, drives_ = 0, timed_ = 0, pushed_ = 9;  // a tap, as drawn: legs up, legs down, how well that was timed, and s since
    double missed_ = 0, sinceMiss_ = 9;                       // and one that was meant to be and wasn't, -1 too early and 1 too late
    double stomped_ = 0, stompWas_ = 0, sinceStomp_ = 9;       // the last landing that was stomped, and s since
    double sprung_ = 0;                       // how much of an ollie the arms still show in the air, 0 to 1
    double loads_ = 0;                        // how far the tail is bent for an ollie, as drawn, 0 to 1
    double reared_ = 0;                       // how far the board stands up on its tail (or its nose, negative) as drawn, rad
    double stoop_ = 0, short_ = 0;            // how far the body bends down for the snow, 0 to 1, and how much too far off the hand still was, m
    double sit_ = 0;  // how far into a chairlift, 0 to 1
    // The back foot while it pushes. How far it is out, how much of the body goes with it, and the foot itself: where it is from its place on
    // the board, turned toward the left foot, and up on its toes. `reach` is how far the hand has gone to the binding.
    struct Step { double out = 0, stance = 0, reach = 0, toes = 0, heel = 0; Vec3 off; size_t foot = 1; } step_;
    BonePose empty_;  // the binding it left
    double pace_ = 1, luck_ = 0, still_ = 0, crouched_ = 0, stood_ = 0, spent_ = 0;
    bool started_ = false, grounded_ = false, hung_ = false, fell_ = false;
    Ragdoll doll_;
    BoardFlex flex_;
    int board_ = 0;  // which of Boards.h they stand on
    BodyGive give_;
    BonePose eased_;  // how far the hips were moved to give the leg joints room
    Vec3 deckSpeed_;
    bool trunk_ = false;  // rode into a tree
    struct Past { Figure figure; Quat frame; double dt = 0; };
    std::array<Past, 2> past_;  // the last two moments of the ride
    enum class Up { Down, Stopping, Rolling, Swinging, Ready, Crawling } up_ = Up::Down;  // how far the rider is with getting up
    bool lifted_ = false, fresh_ = false;            // being pulled up, and a pose was drawn in this frame
    double alone_ = 0, turning_ = 0;                 // s since they asked, and how far round on the seat there is to go, rad
    Vec3 taken_;                                     // and where `offer` takes from
    std::array<Vec3, 2> holds_;                      // where `grip` is, in the axes that a pose is solved in
    double upTime_ = 0, stage_ = 0;     // s on the way up, and since the roll or the swing round began
    double rollTime_ = 0, turned_ = 0, lay_ = 0, way_ = 1, swung_ = 0, raised_ = -1, gathered_ = 0;  // see rolling onto the stomach
    Vec3 lie_, head_, lieUp_, slide_;
    Vec3 off_;                  // the way they set off once up
    Vec3 home_, start_, end_;   // where the board will stand, and the way it points as the rider lies and as they stand
    struct Planted { Vec3 at, from; double swing = 1; };
    std::array<Quat, 4> arms_;      // upper from the chest and lower from the upper, left and right, as last drawn on the way up
    std::array<Planted, 2> plant_;  // hands on the snow, in the world
    Vec3 speedWas_;       // of the ride before the fall
    double quick_ = 1;    // the pace of the ride, for the hop back into it
    struct Stem { double x, y, radius; };
    std::vector<Stem> trunks_;  // that a fallen body could run into
    std::array<Vec3, 2> aside_;  // how far each hand is held off the thighs and the snow
    double handsShare_ = 1;      // how much of that a hand catches up with before the next pose
    Vec3 scarf_[2][scarfPoints], scarfSpeed_[2][scarfPoints];  // in the world

    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
    static Vec3 unit(const Vec3& v) { const double l = length(v); return l > 1e-9 ? v * (1 / l) : Vec3{0, 0, 1}; }

    // ---------- riding ----------
    // Upright on skis, facing where they go: the whole body leans into the turn, and the chest less than the legs.
    Figure skiing() const {
        const double p = smooth(pizza_), t = smooth(tuck_) * (1 - p), l = skis.lean;
        const auto mix3 = [&](const Vec3& easy, const Vec3& wedge, const Vec3& low) { return easy * (1 - p - t) + wedge * p + low * t; };
        const auto mixed = [&](double easy, double wedge, double low) { return easy * (1 - p - t) + wedge * p + low * t; };
        Figure f;
        f.flex = boardCamber;
        const Vec3 over = mix3({0, -0.08, 0.80}, {0, -0.13, 0.76}, {0, -0.24, 0.56});
        f.hips = {-std::sin(l) * over.z, over.y, std::cos(l) * over.z};
        f.hipsForward = mixed(0.22, 0.28, 0.85); f.chestForward = mixed(0.25, 0.20, 0.50); f.headForward = mixed(-0.35, -0.35, -1.0);
        f.hipsSide = -0.75 * l; f.chestSide = 0.45 * l; f.headSide = 0.25 * l;
        f.left = mix3({0.30, 0.34, -0.20}, {0.46, 0.26, -0.06}, {0.13, 0.44, -0.02});
        f.right = {-f.left.x, f.left.y, f.left.z};
        f.knees = mixed(0.05, -0.25, 0.05);
        return f;
    }
    // Where the left boot goes from a board's stance, and how far its toes turn in. The tips of the skis never cross.
    void wedge(double& out, double& in) const {
        const double p = smooth(pizza_), x = 0.12 + 0.20 * p, tip = 0.90 * (bodyScale < 0.8 ? Skis::childs : 1);
        out = (x - bones[FootL].rest.x) * onSkis_;
        in = p * std::asin((x - 0.05) / tip) * onSkis_;
    }
    double onSkis_ = 0, pizza_ = 0, tuck_ = 0;

    Figure ride(const board::State& s, const board::Input& in, const board::Tuning& tune, double face, double dt) {
        const double edge = s.edge * face, lean = s.lean * face;        // positive toward the toes
        const double ahead = s.travel * face;                           // positive when the left foot leads
        const double toe = clamp(std::sin(edge) / 0.75, 0, 1), heel = clamp(-std::sin(edge) / 0.75, 0, 1);
        const Vec3 right = cross(s.up, s.heading);
        const Vec3 vel = s.vel * (1 / tune.pace);  // they look at home at the speeds they are used to
        const double speed = length(vel);
        const double pace = clamp(speed / 10, 0, 1);
        const double along = dot(vel, s.heading) * face, across = dot(vel, right) * face, rise = dot(vel, s.up);
        const double carve = std::max(toe, heel) * (1 - s.skid), scrape = std::max(toe, heel) * s.skid;
        // Every start of a turn and every bump takes the strain past 1 for a few hundredths of a second, and
        // a rider who is not falling takes no notice. It is strain that lasts which ends in a fall, so the
        // fight comes on slowly at first: a fifth of it after 0.1 s, most of it after 0.35 s.
        const double soon = 1 - std::exp(-dt / 0.12);
        alarm_ += (smooth((s.strain - 0.65) / 0.4) * (s.airborne ? 0.4 : 1) - alarm_) * soon;
        strain_ += (alarm_ - strain_) * soon;
        const double shaken = strain_;
        // The fight for balance. The feet are bolted down, so no step can save it: it is up to the
        // hips and arms. topple_ is which way the body is going over, +1 is over the toes, and how
        // near its limit it is. Going forward the hips shoot back while the hands and head go out in
        // front, and the arms circle the way the body is falling, which turns the body the other way.
        over_ += (std::tanh((s.lean - s.balancedLean) * face / 0.08) - over_) * (1 - std::exp(-dt / 0.10));
        topple_ = over_ * shaken;
        const double forward = std::max(0.0, topple_), backward = std::max(0.0, -topple_);
        swing_ += dt * (7 + 7 * shaken) * (topple_ > 0 ? -1 : 1);
        // Past saving: strained beyond the limit, still going over, and less than half a second from
        // down. From then on it is about the landing. People start to move their hands about 0.12 s
        // after they are caught out (first muscle activity in released forward falls, pmc.ncbi.nlm.nih.gov/articles/PMC7054927).
        const double going = s.leanRate * face * (topple_ > 0 ? 1 : -1), left = (1.2 - std::fabs(s.lean)) / std::max(0.01, going);
        const double gently = slowly(length(s.vel));
        const bool lost = !s.airborne && s.strain > 1 && going > 0 && lean * topple_ > 0 && left < 0.45 + 0.35 * gently;  // there is more time in a slow one
        guard_ = lost ? guard_ + dt : std::max(0.0, std::min(guard_, 0.4) - 2 * dt);
        const double guard = guarding();

        Figure f;
        // Ankles in boots, knees and hips can only stand a body so far off a tipped board. Past that,
        // in the last moments of going over, the falling body takes the board with it.
        const double tipped = lean + within(edge - lean, -0.95, 0.95);
        f.boardForward = tipped;
        f.board = {0, 0, std::fabs(std::sin(tipped)) * tune.halfWidth};
        // Knees take a moment to give, so a landing sinks in rather than snapping down.
        press_ += ((s.airborne ? 0 : clamp(s.load / tune.gravity - 1, -0.6, 3)) - press_) * (1 - std::exp(-dt / 0.06));
        const double press = press_;
        // Weight presses the camber flat. On edge the board bows until its whole curved side is on the
        // snow, which takes the depth of the sidecut times how steeply it is tipped. A landing
        // squashes it further, and in the air the camber springs back.
        const double weight = s.airborne ? 0 : std::hypot(std::max(0.0, s.load) / tune.gravity, s.sideForce);
        const double sidecut = boardContact * boardContact / (2 * tune.sidecut);
        const double bow = std::min(sidecut * std::fabs(std::tan(clamp(edge, -1.2, 1.2))), 0.05) * (1 - s.skid) * clamp(weight, 0, 1.5);
        f.flex = std::min(boardCamber * smooth(weight / 0.8) + 1.2 * bow + 0.018 * clamp(press, 0, 2) * (1 - carve), 0.075);

        // Legs: standing easily when slow. The faster it goes the lower and more careful the stance, which
        // people get from ankles, knees and hips rather than from bending over at the waist. An edge
        // and a load lower it further, though less when it is low already. Tucked in the air
        // and reaching for the ground on the way down.
        const double fast = board::lowAt(speed);
        careful_ = started_ ? careful_ + (fast - careful_) * (1 - std::exp(-dt / 0.5)) : fast;
        const double low = careful_;
        // The trunk is held the way real riders hold it (crouch). The legs go halfway from there to a deeper bend (bent),
        // because good riders do so little with their legs that it hardly shows in a game.
        double bent = 0.04 + 0.32 * low, crouch = shaped ? 0.36 * std::pow(low, 1.5) : bent;
        for (double* c : {&bent, &crouch}) *c += (0.12 * carve + 0.10 * scrape) * (1 - 0.4 * low) + clamp(press * 0.12, -0.05, 0.26) + 0.06 * shaken;
        if (s.airborne) for (double* c : {&bent, &crouch}) *c += (0.36 - 0.16 * smooth(-rise / 4) - *c) * smooth(s.airTime / 0.25);  // a hop is not a jump
        // Curled up in a flip, more so when they hurry it along, and stretched out when they hold it back.
        const double fast_ = length(s.flip), hurried = s.flips() && tune.armTip > 0 ? clamp(dot(s.arms, s.flip) / (fast_ * tune.armTip), -1, 1) : 0;
        curled_ += ((s.airborne ? smooth(fast_ / 2.5) * (hurried > 0 ? 0.45 + 0.55 * hurried : 0.45 * (1 + hurried)) : 0) - curled_) * (1 - std::exp(-dt / 0.10));
        for (double* c : {&bent, &crouch}) *c += 0.22 * curled_;
        // Going over quickly from one edge to the other the knees fold and let the board through under
        // the body, or it would be thrown up over the top of its own legs.
        const double across_ = dt > 0 ? std::fabs(s.leanTarget - aimed_) / dt : 0;
        aimed_ = s.leanTarget;
        fold_ += ((s.airborne ? 0 : smooth(across_ / 3.5) * smooth(1 - std::fabs(s.lean) / 0.5)) - fold_) * (1 - std::exp(-dt / 0.03));
        bent += 0.06 * fold_;
        crouch += 0.06 * fold_;
        // The shape of a carve, measured from film of good riders (see README.md, "Shape of a carve"). Toe side the
        // hips go in over the snow and the body is one line from board to head, with no bend at the waist. Heel side
        // the legs reach out and the chest stays upright. Between the two they stand tall for a moment. The quicker
        // turn follows turn, the longer the legs and the wider the arms.
        const double settle = 1 - std::exp(-dt / 0.05), cut = shaped && !s.airborne && s.coil <= 0 ? (1 - s.skid) * smooth((speed - 2) / 4) * (1 - shaken) : 0;
        toeing_ += (cut * smooth(lean / 0.5) - toeing_) * settle;
        heeling_ += (cut * smooth(-lean / 0.5) - heeling_) * settle;
        rolling_ += ((started_ ? (s.lean - leaned_) / dt : 0) - rolling_) * (1 - std::exp(-dt / 0.06));  // most of it is the feet, which leanRate leaves out
        leaned_ = s.lean;
        const double hurry = cut * smooth((std::fabs(rolling_) - 0.6) / 1.4);
        linking_ += (hurry - linking_) * (1 - std::exp(-dt / (hurry > linking_ ? 0.12 : 0.9)));
        // A big turn passes through the body in order (measured from a carve in slow motion): the chest goes in first, the
        // legs catch up, and the arms swing wide and arrive last, still up as the turn ends.
        const double late = 1 - std::exp(-dt / 0.16);
        sweeping_ += (cut * smooth((std::fabs(lean) - 0.22) / 0.26) - sweeping_) * (1 - std::exp(-dt / 0.25));
        toeArms_ += (toeing_ - toeArms_) * late;
        heelArms_ += (heeling_ - heelArms_) * late;
        const double leading = 0.20 * std::tanh(0.9 * rolling_ * face) * cut * (1 - 0.6 * linking_);
        const double shape = toeing_ + heeling_, tall = linking_ * smooth(1 - std::fabs(lean) / 0.45);
        // Slow, nobody bothers to bend: they lean over nearly straight. Fast and deep they sit low, unless they are in a hurry.
        const double sits = 0.02 + low * (0.28 - 0.06 * toeing_ - 0.10 * linking_);
        crouch += (sits + clamp(press * 0.12, -0.05, 0.26) - crouch) * std::min(1.0, shape) * (0.8 + 0.15 * linking_);
        crouch += (0.08 - crouch) * 0.85 * tall;
        const double coiled = 0.27 * (1 - 0.4 * low) * s.coil;  // down for a jump, and straight again as the legs push
        crouch += coiled;
        const double legs = shaped ? 0.5 * (bent + coiled + crouch) : crouch, height = 0.95 - legs;

        // Hips go into the turn further than the chest does, so the body bends over the edge:
        // sitting back over the heels, or knees and hips driven over the toes.
        const double hipLean = lean * 1.05;
        f.hips = {0.03 * ahead * pace, std::sin(hipLean) * height - 0.04 - 0.15 * heel - 0.05 * legs + 0.05 * toe, std::cos(hipLean) * height};
        f.hipsForward = lean * 0.85 + 0.12 + 1.1 * crouch + 0.06 * low + 0.10 * heel - 0.22 * toe;
        f.chestForward = 0.10 + 1.0 * crouch - 0.10 * low - lean * 0.45 + 0.30 * heel - 0.16 * toe;
        f.hips.y += 0.045 * toeing_;
        f.hipsForward += (lean * 0.95 + 0.10 - f.hipsForward) * 0.9 * toeing_;
        f.chestForward += (0.06 - f.chestForward) * 0.8 * toeing_ - 0.14 * heeling_;
        f.hipsForward += 0.4 * leading;
        f.chestForward += 0.6 * leading;
        f.hipsSide = 0.05 * ahead * pace;
        f.chestSide = 0.05 * ahead * pace - 0.10 * ahead * scrape;
        f.knees = 0.35 + 0.10 * low + 0.2 * heel - 0.12 * toe;

        // Along the board: the hips slide over the foot that takes the weight, and the body follows
        // less. In deep snow the board tips up under it, and the leading arm comes up to help.
        const double along_ = clamp(s.pitch * face, -0.8, 0.8), sitting = smooth(-along_ * ahead / 0.25);
        f.boardSide = -s.trim * face;
        f.hips.x += 0.85 * std::sin(along_) * height + 0.07 * s.feet * face;  // the body stays up over the pressing foot without leaning
        f.hips.z -= 0.07 * smooth(std::fabs(along_) / 0.3);
        f.hipsSide += 0.45 * along_;
        f.chestSide += 0.35 * along_;
        // Wound up for a flip the body bows over one end of the board, or over an edge of it, ready to be thrown the other way.
        const double bowed = clamp(dot(s.bow, s.heading) * face, -1, 1), bowedOver = clamp(dot(s.bow, right) * face, -1, 1);
        f.hips.x += 0.13 * bowed;
        f.hipsSide += 0.22 * bowed;
        f.chestSide += 0.30 * bowed;
        f.hips.y -= 0.05 * bowedOver;
        f.hipsForward += 0.25 * bowedOver;
        f.chestForward += 0.30 * bowedOver;
        // The nose going under is a fall forward along the board, and is fought the same way.
        const double diving = board::noseWarning(s) * smooth((s.foreStrain - 0.2) / 0.6);
        f.hips.x -= 0.12 * ahead * diving;
        f.chestSide += 0.25 * ahead * diving;

        // Turned a little toward travel, more on the heels. In a twist the hips and
        // shoulders go first and the board follows; the shoulders also lead a carved turn.
        // With the weight over the front foot the back leg swings the light tail round instead, and all it
        // has to push against is the rest of the body, so the shoulders go a little the other way.
        const double light = smooth((s.travel * (tune.feetShift * s.feet + tune.bodyShift * s.pitchTarget / tune.maxFore) - 0.2) / 0.7);
        // For a jump the shoulders wind up much further than that against the board, and in a spin they are ahead of it.
        const double spinning = s.airborne ? smooth(std::fabs(s.yawRate) / 3) : 0;
        // Turning the board in the air takes the shoulders the other way, and they stay there for as long as it is turned.
        const bool turns = tune.airTwist > 0 && (s.airborne || std::fabs(s.shifty) > 0.05);
        const double twisted = turns ? 1.7 * s.shifty / tune.airTwist - clamp(s.yawRate * 0.1, -0.6, 0.6) * spinning : s.coil > 0 ? -1.5 * s.wind / tune.windMost : -s.twist * (1 - 1.4 * light) * (1 - spinning) - clamp(s.yawRate * 0.1, -0.6, 0.6) * spinning;
        lead_ += (twisted - lead_) * (1 - std::exp(-dt / 0.05));
        // A quick turn of the board needs something to push against. The shoulders and arms are thrown one way
        // and the board snaps round the other, which leaves the body wound up for the next one, back again.
        // whip_ is how much of that is going on, none in a carve, and thrown_ how far the board has gone round
        // under the body, which comes round after it.
        const double snap = s.fall != board::Fall::None || s.airborne || s.coil > 0 || turns ? 0 : smooth((std::fabs(s.yawRate) - 1.5) / 2);
        whip_ += (snap - whip_) * (1 - std::exp(-dt / (snap > whip_ ? 0.05 : 0.45)));
        thrown_ = (thrown_ + s.yawRate * snap * dt) * std::exp(-dt / 0.8);
        const double whip = whip_, whipped = whip * std::tanh(1.3 * thrown_ + 0.10 * s.yawRate * snap);  // to the left when above 0
        const double round = whipped * ahead > 0 ? whipped : 0.65 * whipped;  // never so far that the back is to the run
        const double lead = lead_ * (1 - whip);
        const double turning = clamp(-s.yawRate * 0.12, -0.25, 0.25) * (1 - s.skid) * (1 - light);
        f.hipsTurn = ahead * (0.20 + 0.12 * heel - 0.08 * toe) * (1 - 0.3 * whip) + 0.35 * lead + 0.5 * turning + 0.45 * round;
        f.chestTurn = ahead * (0.22 + 0.10 * heel) * (1 - 0.7 * whip) + 0.45 * lead + turning + 0.65 * round;
        f.chestForward -= 0.22 * whip;

        // Eyes stay level and look where the rider is going.
        const double want = speed > 0.6 && std::fabs(along) + std::fabs(across) > 0.3 ? std::atan2(along, across) : ahead * pi / 2;
        // Sliding back toward the heels they keep to the shoulder they were looking over, until the tail plainly leads.
        const double look = across < 0 && want * ahead < 0 ? ahead * (pi - pi / 2 * smooth((2 * pi - std::fabs(want) - 3.5) / 0.7)) : want;
        // Looking further round than a neck goes easily, the shoulders and hips open up that way too.
        const double aside = look - f.hipsTurn - f.chestTurn, further = clamp((aside - clamp(aside, -0.9, 0.9)) * 0.35, -0.35, 0.35);
        f.hipsTurn += further;
        f.chestTurn += further;
        f.headTurn = clamp(look - f.hipsTurn - f.chestTurn, -1.25, 1.25) * 0.92;
        f.headForward = clamp(-(f.hipsForward + f.chestForward) * 0.85, -0.95, 0.5);
        f.headSide = -0.5 * (f.hipsSide + f.chestSide);

        // Arms: relaxed and low, forward to balance a heel turn, the back one trailing to the
        // snow in a deep toe turn, wide in the air, and circling when balance is going.
        const double deep = smooth((std::fabs(lean) - 0.45) / 0.35) * toe;
        // Tipping in the air is paid for by arms that circle the other way.
        const double toNose = tune.armTip > 0 ? dot(s.arms, right) / tune.armTip * face : 0, toToes = tune.armRoll > 0 ? -dot(s.arms, s.heading) / tune.armRoll * face : 0;
        const double works = clamp(std::hypot(toNose, toToes), 0, 1);
        paddle_ += dt * 9.5;
        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            const bool front = which * ahead > 0;
            Vec3 h{which * (0.36 + 0.06 * pace + 0.08 * low), 0.16 + 0.06 * low, -0.36 + 0.08 * low};  // out over the nose and tail when it is fast
            if (front) h = h + Vec3{which * 0.06, 0.02, 0.10};
            if (front) h.z -= 1.1 * std::fabs(further);  // bent over with the shoulders open, that arm would be up by the ear
            h = h + Vec3{which * (front ? 0 : 0.20), 0.20, front ? 0.10 : 0.26} * heel + Vec3{which * 0.06, -0.12, 0.10} * toe;
            h = h + Vec3{which * 0.05, 0.03, 0.16} * scrape;
            if (toe > 0) h = h + (front ? Vec3{which * 0.06, -0.04, 0.12} : Vec3{which * 0.02, 0.38, -0.12}) * deep;
            // Thrown round with the shoulders and past them: one arm across the chest, the other out
            // behind and long, or bent over like this its elbow would stand up beside the head.
            const double after = which * whipped;
            h = h + (Vec3{which * (0.65 - 0.27 * std::max(0.0, -after)), 0.18 - 0.38 * after, -0.09 - 0.19 * std::max(0.0, after) + 0.27 * std::max(0.0, -after)} - h) * (0.95 * whip);
            if (s.airborne) h = h + Vec3{which * 0.08, 0.08, 0.20} * smooth(s.airTime / 0.15);  // out in front and tense, ready for the snow
            if (curled_ > 0.01) h = h + (Vec3{which * 0.30, 0.34, -0.34} - h) * curled_;  // round the knees
            if (works > 0.02 && !s.flips()) {
                const double turn = paddle_ + (i ? 2.7 : 0);
                h = h + (Vec3{which * 0.46 + 0.24 * toNose * std::cos(turn), 0.20 + 0.24 * toToes * std::cos(turn), 0.10 + 0.27 * std::sin(turn)} - h) * smooth(works / 0.6);
            }
            if (s.airborne && tune.airTwist > 0) h.z -= 0.34 * clamp(std::fabs(s.shifty) / tune.airTwist, 0, 1);  // low when wound against the board, or one stands up behind the head
            if (!s.airborne) h = h + Vec3{which * 0.04, -0.06, -0.10} * s.coil;  // back and down, ready to swing up
            // In linked turns they balance the body like a pole. Heel side the front arm is out behind at the height of the
            // shoulder and the back one reaches over the toes; toe side the front hand comes down across the knees and the
            // back one goes up.
            const double swings = 0.25 * low + 0.75 * std::max(linking_, sweeping_);
            const double toeSwing = toeing_ + (toeArms_ - toeing_) * sweeping_, heelSwing = heeling_ + (heelArms_ - heeling_) * sweeping_;
            // With time for a big turn it is calmer and larger: heel side the back arm reaches further out and the front one
            // hangs by the hip, and toe side the back hand comes up to the height of the face.
            const double calm = sweeping_ * (1 - linking_);
            h = h + ((front ? Vec3{which * (0.58 - 0.14 * calm), 0.06 - 0.08 * calm, -0.30 * calm} : Vec3{which * 0.44, 0.36 + 0.12 * calm, -0.20 + 0.14 * calm}) - h) * (heelSwing * swings);
            h = h + ((front ? Vec3{which * 0.30, 0.38 - 0.12 * calm, -0.36 - 0.02 * calm} : Vec3{which * (0.50 - 0.06 * calm), 0.30 - 0.04 * calm, 0.16 + 0.16 * calm}) - h) * (toeSwing * swings);
            const double phase = swing_ + (i ? 2.7 : 0), circle = std::cos(phase), high = std::sin(phase);  // one arm up as the other comes down
            h = h + Vec3{which * 0.10, 0.09 * circle, 0.26 + 0.12 * high} * (shaken * (1 - std::fabs(topple_)));
            const Vec3 circling = topple_ > 0 ? Vec3{which * (0.36 + 0.05 * high), 0.30 + 0.18 * smooth(lean / 0.4) + 0.24 * circle, 0.12 + 0.32 * high}
                                              : Vec3{which * (0.46 + 0.05 * high), 0.16 + 0.26 * circle, 0.14 + 0.28 * high};
            h = h + (circling - h) * std::fabs(topple_);
            if (front) h = h + Vec3{0, 0.04, 0.16} * sitting;
            h = h + (Vec3{which * 0.36 + ahead * 0.08, 0.30 + 0.16 * round, 0.16 + 0.26 * high} - h) * diving;  // clear of the shoulder all the way round
            // Then the hands go up before the face, or down behind to meet the snow.
            h = h + ((topple_ > 0 ? Vec3{which * 0.19, 0.42, 0.24 + 0.04 * which} : Vec3{which * 0.46, -0.20, -0.34}) - h) * guard;
            h.z += 0.008 * std::sin(clock_ * 1.7);
            (i ? f.right : f.left) = h;
        }
        reachOut(f, s, face, look, dt);  // before a fall has its say, which takes the arms over
        tapped(f, s, ahead, dt);
        onOneEnd(f, s, face, dt);
        drawIn(f, s, tune, ahead, hurried, dt);
        // In a slow fall the knees and hips fold toward the snow and both arms reach for it, straight down from the shoulders or behind them.
        const double catching = guard * gently;
        if (catching > 0) {
            const bool over = topple_ > 0;
            const Figure landing = over ? onFours() : seated();
            f.hips.z -= (over ? 0.24 : 0.20) * catching;
            f.hips.y -= 0.10 * catching;
            if (over) f.hipsForward += 0.25 * catching;
            else {
                const double upright = -0.30 - f.hipsForward - f.chestForward;  // leaning back a little, where the ride leaves them folded double
                f.hipsForward += 0.6 * upright * catching;
                f.chestForward += 0.4 * upright * catching;
            }
            f.headForward += (landing.headForward - f.headForward) * catching;
            const double pitch = f.hipsForward + f.chestForward, outward = over ? 0.35 : -0.55, down = over ? 0.95 : 0.85;
            for (int i = 0; i < 2; ++i) {
                const double which = i ? -1 : 1;
                const Vec3 h{which * 0.25, 0.52 * (down * std::sin(pitch) + outward * std::cos(pitch)), 0.52 * (outward * std::sin(pitch) - down * std::cos(pitch))};
                Vec3& hand = i ? f.right : f.left;
                hand = hand + (h - hand) * catching;
            }
        }
        push(f, s, face, look, dt);
        const double sway = shaken * std::sin(swing_ * 0.8);
        f.chestForward += 0.10 * sway;
        f.chestSide += 0.08 * shaken * std::cos(swing_ * 0.6);
        f.hips.y += -0.035 * sway - 0.17 * forward + 0.06 * backward;
        f.hips.z -= (shaped ? 0.09 : 0.04) * forward;  // down as well, or the boots would not let them go back from so tall a stance
        f.hipsForward += 0.35 * forward;
        f.chestForward += (0.35 - 0.16 * smooth(lean / 0.4)) * forward + 0.22 * backward + 0.15 * guard;
        f.headForward += topple_ > 0 ? -0.25 * forward : 0.6 * guard;  // eyes up going forward, chin in going back

        // Standing still: slow breathing.
        const double still = 1 - smooth(speed / 1.5);
        f.chestForward += 0.015 * still * std::sin(clock_ * 1.7);
        f.hips.z += 0.004 * still * std::sin(clock_ * 1.7 + 0.6);
        for (int i = 0; i < figureSize; ++i) numbers(f)[i] += numbers(manner)[i];

        // Into a chairlift and out of it again.
        sit_ = started_ ? clamp(sit_ + (s.seated ? 1 : -1) * dt / 0.55, 0, 1) : s.seated;
        if (sit_ > 0) {
            const Figure seat = inChair(in.twist);
            for (int i = 0; i < figureSize; ++i) numbers(f)[i] += (numbers(seat)[i] - numbers(f)[i]) * smooth(sit_);
        }
        return f;
    }

    // A tap of the jump button. The knees come right up under the arms, and then the legs push. Pushed down the back of a bump the
    // rider stands tall over the front foot and throws the arms down. Pushed against the snow as it comes up it throws them back instead, arms
    // in the air. Tapped at the touchdown, they sink into the landing and stand on it, wide and low.
    void tapped(Figure& f, const board::State& s, double ahead, double dt) {
        const auto toward = [&](double& v, double to, double up, double down) { v += (to - v) * (1 - std::exp(-dt / (to > v ? up : down))); };
        const bool rides = s.fall == board::Fall::None && !s.airborne;
        if (rides && s.stomp > stompWas_ + 0.25) stomped_ = std::min(1.0, 0.3 + s.stomp), sinceStomp_ = 0;
        stompWas_ = s.stomp;
        sinceStomp_ += dt;
        if (s.fall != board::Fall::None || (s.airborne && s.airTime > 0.15)) stomped_ = 0;
        // Any big landing folds the legs. What tells a stomp apart is how it goes on: straight up out of it, arms out level, and
        // steady. Mistimed, the legs had nothing left and they are thrown upright, or they fold over their knees with both arms flapping.
        const double sinks = stomped_ * smooth(sinceStomp_ / 0.05) * (1 - smooth((sinceStomp_ - 0.14) / 0.10)), stands = stomped_ * smooth((sinceStomp_ - 0.14) / 0.10) * (1 - smooth((sinceStomp_ - 0.75) / 0.35));
        if (s.fall != board::Fall::None) missed_ = 0;
        else if (std::fabs(s.missed) > 0.9 && rides && sinceMiss_ > 0.3) missed_ = s.missed < 0 ? -1 : 1, sinceMiss_ = 0;
        sinceMiss_ += dt;
        const double wrong = std::fabs(missed_) * smooth(sinceMiss_ / 0.05) * (1 - smooth((sinceMiss_ - 0.50) / 0.30)), early = missed_ < 0 ? wrong : 0, tardy = missed_ > 0 ? wrong : 0;
        const bool pushing = rides && s.beat == 2;
        toward(tucked_, rides && s.beat == 1 ? 1 : pushing ? smooth((s.coil - 0.25) / 0.5) : 0, 0.05, 0.05);
        if (pushing) timed_ = s.timing(), pushed_ = 0;
        pushed_ += dt;
        toward(drives_, pushing ? smooth((0.80 - s.coil) / 0.25) : rides && pushed_ < 0.28 && s.beat != 1 && s.held <= 0 ? 1 : 0, 0.04, 0.10);
        const double other = 1 - std::max({sinks, stands, wrong}), tuck = tucked_ * other, drive = drives_ * other, good = drive * smooth((timed_ - 0.15) / 0.45), bad = drive * smooth((-timed_ - 0.15) / 0.45), set = std::max(0.0, drive - good - bad);
        if (tuck + drive + sinks + stands + wrong < 0.01) return;
        // Where a hand goes, told along the board and across it, however far the shoulders are turned.
        const double turned = f.hipsTurn + f.chestTurn, c = std::cos(turned), n = std::sin(turned);
        const auto arm = [&](bool front, const Vec3& h, double much) {
            Vec3& hand = (front ? 1 : -1) * ahead > 0 ? f.left : f.right;
            const double x = h.x * (front ? 1 : -1) * ahead;
            hand = hand + (Vec3{x * c - h.y * n, h.y * c + x * n, h.z} - hand) * much;
        };
        // The hips go straight down toward the board, whatever it is tipped to, or up from it.
        const auto reach = [&](double tall, double much) { const double now = length(f.hips); f.hips = f.hips * (1 + (tall / std::max(0.1, now) - 1) * much); };
        // Seen from behind, what shows is how tall they are and how far the arms reach out over the toes and heels.
        // Racers swallow a roller whole, knees to the chest and arms up like wings, and then stamp down its back as long as they can get.
        // Where a push gives nothing, they only sink into a low, wide stance over the middle of the board, and sit there for a moment.
        reach(0.34, tuck);
        f.hipsForward += 0.45 * tuck;
        f.chestForward += 0.20 * tuck;
        arm(true, {0.16, 0.54, 0.34}, 0.95 * tuck);
        arm(false, {0.16, -0.54, 0.34}, 0.95 * tuck);
        reach(0.56, set);
        arm(true, {0.20, 0.50, -0.22}, 0.95 * set);
        arm(false, {0.20, -0.50, -0.22}, 0.95 * set);
        reach(1.02, good);
        f.hips.x += 0.14 * ahead * good;
        f.hipsForward *= 1 - 0.65 * good;
        f.chestForward *= 1 - 0.75 * good;
        f.chestSide += 0.14 * ahead * good;
        arm(true, {0.10, 0.34, -0.50}, 0.95 * good);
        arm(false, {0.10, -0.38, -0.46}, 0.95 * good);
        reach(0.60, bad);
        f.hips.x -= 0.20 * ahead * bad;
        f.chestSide -= 0.35 * ahead * bad;
        f.hipsForward -= 0.20 * bad;
        arm(true, {0.26, 0.40, 0.56}, bad);
        arm(false, {0.38, -0.34, 0.50}, bad);
        const auto trunk = [&](double hips, double chest, double much) { f.hipsForward += (hips - f.hipsForward) * 0.9 * much; f.chestForward += (chest - f.chestForward) * 0.9 * much; };
        reach(0.40, sinks);
        trunk(0.70, 0.10, sinks);
        reach(0.98, stands);
        trunk(0.04, -0.06, stands);
        for (const double much : {sinks, stands}) arm(true, {0.14, 0.60, 0.02}, 0.95 * much), arm(false, {0.14, -0.60, 0.02}, 0.95 * much);
        const double flails = 0.12 * std::sin(sinceMiss_ * 16);
        reach(0.66, early);
        trunk(-0.10, -0.30, early);
        f.hips.x -= 0.22 * ahead * early;
        f.chestSide -= 0.45 * ahead * early;
        arm(true, {0.22, 0.34, 0.56 + flails}, early);
        arm(false, {0.34, -0.36, 0.48 - flails}, early);
        reach(0.38, tardy);
        trunk(1.00, 0.65, tardy);
        arm(true, {0.14, 0.50, 0.34 + flails}, 0.95 * tardy);
        arm(false, {0.14, -0.50, 0.34 - flails}, 0.95 * tardy);
        f.headForward = clamp(-(f.hipsForward + f.chestForward) * 0.85, -0.95, 0.5);
        f.flex = std::min(0.09, f.flex + 0.035 * std::max(0.0, timed_) * drive + 0.045 * std::max(sinks, tardy));
    }

    // A body turns faster the closer everything is to the axis it turns about, and slower stretched out. So whoever hurries a
    // spin along pulls their arms and legs in like a skater, and opens wide to hold it back. In a flip they fold up
    // round their knees, or go as long as they can with the arms up past the head.
    void drawIn(Figure& f, const board::State& s, const board::Tuning& tune, double ahead, double hurried, double dt) {
        const bool flies = s.airborne && s.fall == board::Fall::None;
        const double eases = 1 - std::exp(-dt / 0.07), free = 1 - std::max(grab_[0], grab_[1]);
        rolls_ += ((flies && s.flips() ? 1 : 0) - rolls_) * eases;
        drawn_ += ((flies ? s.flips() ? hurried : s.pulls(tune.airTwist) : 0) - drawn_) * eases;
        const double in = smooth(std::max(0.0, drawn_) / 0.8) * free, out = smooth(std::max(0.0, -drawn_) / 0.8) * free, over = rolls_;
        if (in + out < 0.01) return;
        const auto toward = [](double& v, double to, double much) { v += (to - v) * much; };
        const auto reach = [&](double tall, double much) { const double now = length(f.hips); f.hips = f.hips * (1 + (tall / std::max(0.1, now) - 1) * much); };
        // Told from the chest, which in a spin is turned a long way round from the board.
        const auto arms = [&](const Vec3& h, double lower, double much) {
            for (const double which : {1.0, -1.0}) {
                Vec3& hand = which > 0 ? f.left : f.right;
                hand = hand + (Vec3{which * h.x, h.y, h.z - (which * ahead > 0 ? 0 : lower)} - hand) * much;
            }
        };
        reach(0.62 - 0.20 * over, 0.95 * in);
        toward(f.hipsForward, 0.50 + 0.45 * over, 0.9 * in);
        toward(f.chestForward, 0.25 + 0.55 * over, 0.9 * in);
        arms(Vec3{0.06, 0.27, -0.16} * (1 - over) + Vec3{0.20, 0.36, -0.34} * over, 0.08 * (1 - over), 0.95 * in);
        reach(0.97, 0.95 * out);
        toward(f.hipsForward, 0.02, 0.9 * out);
        toward(f.chestForward, -0.06, 0.9 * out);
        arms(Vec3{0.64, 0.04, 0.06} * (1 - over) + Vec3{0.20, 0.06, 0.64} * over, 0, 0.95 * out);
        f.headForward = clamp(-(f.hipsForward + f.chestForward) * 0.85, -0.95, 0.5);
    }

    // A hand held out on purpose. In a carve the one on the low side goes down to the snow, and the body gets as low as
    // that takes. In the air it takes hold of the board between the feet: the front hand of the heel edge, the back one of the
    // toe edge, with the body folded up over it. `look` is where the eyes point.
    // Up on the tail or the nose. A little way up is the usual ride with the board tipped. Halfway up the body
    // stands tall over that end with the other knee drawn up and the arms wide. At the limit the hips hang out
    // past the end, the chest is folded over and one hand is down by the snow.
    void onOneEnd(Figure& f, const board::State& s, double face, double dt) {
        const double goes = s.fall != board::Fall::None || s.airborne ? 0 : s.reared + s.travel * flex_.tune.pops * flex_.loads;
        loads_ += ((s.fall != board::Fall::None || s.airborne ? 0 : flex_.loads) - loads_) * (1 - std::exp(-dt / (s.airborne ? 0.10 : 0.045)));
        reared_ += (goes - reared_) * (1 - std::exp(-dt / (s.fall != board::Fall::None ? 0.12 : 0.045)));
        const double up = std::fabs(reared_);
        rolled_ = 0;
        // Seen from behind, an ollie is a rider folded down low with the front arm thrown up, and the other low and wide.
        // Off the snow the arm goes on up and stays there while the nose does.
        if (s.hopped && s.airborne && s.airTime < 0.05 && loads_ > 0.2) sprung_ = std::max(sprung_, loads_);
        else if (!s.airborne || s.airTime > 0.30) sprung_ *= std::exp(-dt / 0.10);
        const auto arms = [&](const Vec3& front, const Vec3& back, double much) {
            const double ahead = s.travel * face, turned = f.hipsTurn + f.chestTurn, c = std::cos(turned), n = std::sin(turned);
            for (const bool first : {true, false}) {
                const Vec3& h = first ? front : back;
                Vec3& hand = (first ? 1 : -1) * ahead > 0 ? f.left : f.right;
                const double x = h.x * (first ? 1 : -1) * ahead;
                hand = hand + (Vec3{x * c - h.y * n, h.y * c + x * n, h.z} - hand) * much;
            }
        };
        if (s.airborne && sprung_ > 0.01) arms({0.16, 0.24, 0.62}, {0.34, -0.46, 0.10}, 0.95 * smooth(s.airTime / 0.08) * sprung_);
        if (up < 0.002) { reared_ = 0; return; }
        const double end = reared_ > 0 ? -face : face, out = 0.62;
        const double far = smooth((up - 0.60) / 0.50) * (1 - loads_), tall = smooth(up / 0.5) * (1 - far) * (1 - loads_);
        const double sway = 0.04 * std::sin(clock_ * 5.1) + 0.03 * std::sin(clock_ * 7.7);
        // The end stood on is bent into a curve, and the board rests wherever along it the curve lies flat on the snow.
        rolled_ = smooth(up / 0.15);
        const double tips = std::max(0.0, up + end * face * flex_.rock * rolled_ - flex_.tune.sinks * flex_.spread), sine = std::sin(tips), cosine = std::cos(tips);
        const double bent = std::atan(std::max(0.0, bentUp(end, f.flex, face) - boardCamber) / boardContact);
        double low = 0;
        for (int i = 1; i <= 31; ++i) { const Vec3 p = curve(0.02 * i, bent); low = std::min(low, p.z * cosine - p.x * sine); }
        const Vec3 tip = curve(out, bent);
        f.boardSide += end * tips;
        f.board = f.board + Vec3{end * (out - tip.x * cosine - tip.z * sine), 0, -low};
        const auto to = [&](const Figure& g, double much) {
            f.hips = f.hips + (g.hips - f.hips) * much;
            for (const auto part : {&Figure::hipsForward, &Figure::hipsSide, &Figure::hipsTurn, &Figure::chestForward, &Figure::chestSide, &Figure::chestTurn,
                                    &Figure::headForward, &Figure::headSide, &Figure::headTurn, &Figure::knees}) f.*part += (g.*part - f.*part) * much;
            f.left = f.left + (g.left - f.left) * much;
            f.right = f.right + (g.right - f.right) * much;
        };
        const double turned = f.headTurn;
        Figure stands;
        stands.hips = {end * (out - 0.26), -0.02, 0.98};
        stands.hipsForward = 0.20; stands.chestForward = 0.12; stands.hipsSide = -end * 0.10; stands.chestSide = end * 0.10;
        stands.headTurn = turned; stands.knees = 0.30;
        stands.left = {0.50, 0.08, 0.10 + sway}; stands.right = {-0.50, 0.08, 0.10 - sway};
        Figure hangs;
        hangs.hips = {end * (out + 0.22), -0.04, 0.46};
        hangs.hipsForward = 0.95; hangs.hipsTurn = end * 0.95; hangs.chestForward = 0.70; hangs.chestTurn = end * 0.40;
        hangs.headForward = -0.75; hangs.headTurn = 0; hangs.knees = 0.30;
        const double fold = hangs.hipsForward + hangs.chestForward;
        const Vec3 down{end * 0.24, 0.52 * std::sin(fold), -0.52 * std::cos(fold)}, high{-end * 0.52, -0.12 * std::sin(fold), 0.16 + sway};
        hangs.left = end > 0 ? down : high; hangs.right = end > 0 ? high : down;
        // Strength of the two in turn: the second is laid over what the first has made of the ride.
        to(stands, std::min(1.0, tall + far));
        to(hangs, far);
        // Bending the tail for an ollie they stay low and sit right back over that foot, front leg long and front arm up ahead.
        Figure sits;
        sits.hips = {end * 0.50, -0.16, 0.44};
        sits.hipsForward = 0.75; sits.chestForward = 0.20; sits.hipsSide = end * 0.30; sits.chestSide = end * 0.22;
        sits.headTurn = turned; sits.headSide = -end * 0.20; sits.knees = 0.35;
        sits.left = f.left; sits.right = f.right;
        to(sits, 0.9 * smooth(loads_));
        arms({0.30, 0.46, 0.44}, {0.30, -0.48, -0.10}, 0.95 * smooth(loads_));
    }

    void reachOut(Figure& f, const board::State& s, double face, double look, double dt) {
        const double ahead = s.travel * face, lean = s.lean * face, low = s.lean * s.travel > 0 ? 1 : 0;
        const bool lies = s.fall != board::Fall::None;
        leads_ = ahead; leans_ = lean < 0 ? -1 : 1;
        for (int i = 0; i < 2; ++i) {
            const double held = lies ? 0 : i ? s.handRight : s.handLeft;
            const double down = s.airborne || i != low ? 0 : held * smooth((std::fabs(lean) - 0.22) / 0.2);
            const double hold = s.airborne ? held * smooth((s.airTime - 0.04) / 0.08) : 0;  // a bump is no jump
            trail_[size_t(i)] += (down - trail_[size_t(i)]) * (1 - std::exp(-dt / (0.07 + 0.03 * sweeping_)));  // longer from high up in a big turn
            grab_[size_t(i)] += (hold - grab_[size_t(i)]) * (1 - std::exp(-dt / (hold > grab_[size_t(i)] ? 0.08 : 0.05)));
            const double free = 1 - guarding();
            trail_[size_t(i)] = std::min(trail_[size_t(i)], free);
            grab_[size_t(i)] = std::min(grab_[size_t(i)], free);
            const double which = i ? -1 : 1, rest = held * (1 - trail_[size_t(i)]) * (1 - grab_[size_t(i)]) * (1 - strain_) * free;
            Vec3& hand = i ? f.right : f.left;
            hand = hand + (Vec3{which * 0.46, 0.10, -0.34} - hand) * (0.7 * rest);  // out to the side, ready
        }
        const double drags = std::max(trail_[0], trail_[1]);
        stoop_ = clamp(stoop_ + (drags > 0.5 ? clamp(short_ * 14, -2.5, 5) : -4) * dt, 0, 1);
        if (stoop_ > 0) {
            const double which = trail_[1] > trail_[0] ? -1 : 1, much = stoop_ * smooth(drags), hipLean = lean * 1.05;
            f.hips = f.hips - Vec3{0, std::sin(hipLean), std::cos(hipLean)} * ((lean > 0 ? 0.24 : 0.26) * much);
            if (lean > 0) {
                f.hipsForward += 0.50 * much; f.chestForward += 0.75 * much; f.hipsSide += 0.15 * which * much; f.chestSide += 0.40 * which * much;
            } else {
                f.hipsForward -= 0.20 * much; f.chestForward -= 0.35 * much; f.hipsSide += 0.20 * which * much; f.chestSide += 0.50 * which * much; f.chestTurn += 0.25 * which * much;
            }
            f.headForward = clamp(-(f.hipsForward + f.chestForward) * 0.85, -0.95, 0.5);
            f.headSide = -0.5 * (f.hipsSide + f.chestSide);
        }
        const double both = grab_[0] + grab_[1], folded = std::min(1.0, both);
        if (folded > 0.001) {
            Figure g = nothing();
            for (int i = 0; i < 2; ++i) {
                const double which = i ? -1 : 1, share = grab_[size_t(i)] / both;
                const bool front = which * ahead > 0;
                const Vec3 hips = front ? Vec3{0.10 * which, -0.28, 0.48} : Vec3{0, -0.19, 0.50};
                g.hips = g.hips + hips * share;
                g.hipsForward += 1.10 * share;
                g.chestForward += (front ? 1.0 : 0.9) * share;
                g.chestSide += (front ? 0.50 : 0.05) * which * share;
                g.chestTurn -= (front ? 0.55 : 0.40) * which * share;
                g.knees += (front ? 0.5 : 0.4) * share;
            }
            const auto fold = [&](double& at, double to) { at += (to - at) * folded; };
            f.hips = f.hips + (g.hips - f.hips) * folded;
            f.hips.z -= 0.07 * folded * (both - folded);  // it takes more to reach with both
            fold(f.hipsForward, g.hipsForward); fold(f.hipsSide, 0); fold(f.hipsTurn, 0);
            fold(f.chestForward, g.chestForward); fold(f.chestSide, g.chestSide); fold(f.chestTurn, g.chestTurn);
            fold(f.knees, g.knees); fold(f.headForward, -0.95); fold(f.headSide, 0);
            // The free arm goes up and out, for balance and for show.
            for (int i = 0; i < 2; ++i) {
                Vec3& hand = i ? f.right : f.left;
                hand = hand + (Vec3{(i ? -1 : 1) * 0.52, 0.02, 0.22} - hand) * (folded * (1 - grab_[size_t(i)]));
            }
        }
        if (stoop_ > 0 || folded > 0.001) f.headTurn = clamp(look - f.hipsTurn - f.chestTurn, -1.25, 1.25) * 0.92;
    }

    // Out of speed on the flat (BoardSim::pushAlong). Down to the back binding with that hand to open it, the foot goes over in front
    // of the toe edge, and then it is a scooter: the body turns to the nose over the front leg, and the foot pushes and swings.
    void push(Figure& f, const board::State& s, double face, double look, double dt) {
        const bool leaves = s.pushes;
        step_.foot = face > 0 ? 1 : 0;
        // Never faster than a leg goes, also when the ride has the foot back in at once.
        step_.out = started_ ? step_.out + clamp(s.foot - step_.out, -dt / 0.2, dt / 0.2) : s.foot;
        const double wants = leaves ? smooth(step_.out / 0.2) * (1 - smooth((step_.out - 0.45) / 0.25)) : 0;
        step_.reach += (wants - step_.reach) * (1 - std::exp(-dt / 0.05));
        step_.stance += ((leaves ? smooth((step_.out - 0.3) / 0.5) : smooth(step_.out / 0.5)) - step_.stance) * (1 - std::exp(-dt / 0.05));
        if (step_.out <= 0) step_.off = {}, step_.toes = step_.heel = 0;
        if (step_.out <= 0 && step_.stance < 0.001 && step_.reach < 0.001) { step_.stance = step_.reach = 0; return; }

        // The foot on the snow stays put as the board goes past it, up on its toes at the end, and is carried forward again low over the snow.
        constexpr double down = board::BoardSim::strideDown;
        const double part = s.strides - std::floor(s.strides), planted = clamp(part / down, 0, 1), carried = smooth((part - down) / (1 - down));
        const double back = part < down ? planted : 1 - carried, lifts = part < down ? 0 : std::sin(pi * (part - down) / (1 - down));
        const double away = smooth(leaves ? (step_.out - 0.5) / 0.5 : (step_.out - 0.15) / 0.75);  // from the binding to there, or back again
        const double heel = 0.45 * smooth((back - 0.5) / 0.5) * (leaves ? 1 : smooth((step_.out - 0.6) / 0.4));
        const double over = leaves ? 0.17 * std::sin(pi * away) : 0.15 * smooth(step_.out / 0.35) * (1 - smooth((step_.out - 0.6) / 0.4));  // up out of it, or held over it and stamped in
        if (step_.out > 0) {
            step_.off = Vec3{face * (0.42 - 0.66 * back), 0.29, -0.035 + 0.10 * lifts + 0.13 * std::sin(heel)} * away + Vec3{0, 0, over};
            step_.toes = face * 1.15 * away;
            step_.heel = heel * away;
        }
        const double much = step_.stance, swings = (0.5 - back) * 2, dips = 0.03 * (1 - lifts);
        const auto to = [](double& at, double wanted, double share) { at += (wanted - at) * share; };
        to(f.hips.x, face * (0.13 - 0.03 * swings), much); to(f.hips.y, 0.05, much); to(f.hips.z, 0.80 - dips, much);
        to(f.hipsForward, 0.26, much); to(f.hipsSide, 0.10 * face, much); to(f.hipsTurn, 0.75 * face, much);
        to(f.chestForward, 0.20 + 0.04 * swings, much); to(f.chestSide, 0, much); to(f.chestTurn, face * (0.45 - 0.16 * swings), much);
        to(f.knees, 0.25, much);
        const double low = step_.reach;
        to(f.hips.x, -face * 0.06, low); to(f.hips.y, -0.20, low); to(f.hips.z, 0.62, low);
        to(f.hipsForward, 0.85, low); to(f.hipsSide, -0.10 * face, low); to(f.hipsTurn, 0, low);
        to(f.chestForward, 0.70, low); to(f.chestSide, -0.22 * face, low); to(f.chestTurn, 0.20 * face, low);
        // The arms go against the legs, as in walking: the hand on the side of the pushing foot is forward while the foot is back.
        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1, with = size_t(i) == step_.foot ? -swings : swings;
            Vec3& hand = i ? f.right : f.left;
            hand = hand + (Vec3{which * 0.33, 0.12 + 0.17 * with, -0.37 + 0.05 * std::fabs(with)} - hand) * much;
            if (size_t(i) != step_.foot) hand = hand + (Vec3{which * 0.40, 0.20, -0.22} - hand) * low;
        }
        const double all = std::max(much, low);
        to(f.headTurn, clamp(look - f.hipsTurn - f.chestTurn, -1.25, 1.25) * 0.92 * (1 - 0.7 * low), all);  // eyes down on the strap
        to(f.headForward, clamp(-(f.hipsForward + f.chestForward) * 0.85, -0.95, 0.5) * (1 - 0.8 * low), all);
        to(f.headSide, -0.5 * (f.hipsSide + f.chestSide), all);
    }

    // Sitting in a chair with the board hanging off the feet, turned so that it stays clear of the neighbour's. The
    // legs swing a little, and the eyes go wherever `look` says, 1 is far to the right.
    Figure inChair(double look) const {
        const double sway = std::sin(clock_ * 1.45), slow = std::sin(clock_ * 0.83 + 1);
        Figure f;
        f.board = {0, 0.05 * sway, 0.012 * sway * sway};
        f.boardForward = 0.16 + 0.10 * sway;
        f.boardSide = 0.05 * slow;
        f.boardTurn = 0.5 + 0.03 * slow;
        f.hips = {0, -0.46, 0.50};
        f.hipsForward = -0.15; f.chestForward = 0.26 + 0.012 * std::sin(clock_ * 1.7);
        const double turn = clamp(-look, -1, 1);
        f.chestTurn = 0.35 * turn; f.headTurn = 0.95 * turn;
        f.headForward = 0.05 + 0.20 * std::fabs(turn);  // what there is to see lies below
        f.left = {0.22, 0.30, -0.36}; f.right = {-0.22, 0.30, -0.36};  // hands on the thighs
        f.knees = 0.18;
        return f;
    }

    // How far the board has swung round since the last frame, to the right.
    double turnedBy(const board::State& s) {
        const double by = dot(s.heading, cross(s.up, pointed_));
        pointed_ = s.heading;
        return std::fabs(by) < 0.4 ? by : 0;  // further than that it was put somewhere else
    }

    // When the snow tips the board, in a single frame on a lump, the body stays as it was in the world
    // and comes after it on its springs.
    void keepUpright(const board::State& s, double face) {
        const double over = -std::asin(clamp(dot(s.up, cross(stoodOn_, s.heading)), -0.5, 0.5)) * face, height = now_.hips.z;
        const double along = std::asin(clamp(dot(stoodOn_, s.heading), -0.5, 0.5)) * face;
        stoodOn_ = s.up;
        now_.hips = now_.hips + Vec3{along * height, over * height, -over * now_.hips.y - along * now_.hips.x};
        now_.hipsForward += over;
        now_.hipsSide += along;
    }

    // Each part closes on its target like a weight on a spring. Hips are quick, arms are
    // loose and swing past. The board is never smoothed: it is exactly where the physics says.
    void follow(const Figure& wanted, double swung, double dt) {
        const auto chase = [&](double* at, double* speed, const double* to, int count, double frequency, double damping) {
            const double w = 2 * pi * frequency;
            const int steps = 1 + int(dt * w * 2);
            for (int i = 0; i < count; ++i)
                for (int k = 0; k < steps; ++k) {
                    const double h = dt / steps;
                    speed[i] += (w * w * (to[i] - at[i]) - 2 * damping * w * speed[i]) * h;
                    at[i] += speed[i] * h;
                }
        };
        const Figure& t = wanted;
        now_.yaw = 0;
        now_.board = t.board; now_.boardForward = t.boardForward; now_.boardSide = t.boardSide; now_.boardTurn = t.boardTurn;
        chase(&now_.flex, &speed_.flex, &t.flex, 1, 7, 0.4);
        chase(&now_.hips.x, &speed_.hips.x, &t.hips.x, 3, 7, 0.9);
        chase(&now_.hipsForward, &speed_.hipsForward, &t.hipsForward, 3, 6, 0.9);
        chase(&now_.chestForward, &speed_.chestForward, &t.chestForward, 3, 3.6, 0.7);
        chase(&now_.headForward, &speed_.headForward, &t.headForward, 2, 3.2, 0.85);
        // The eyes stay on the run while the board and the shoulders swing about under them.
        const double look = t.hipsTurn + t.chestTurn + t.headTurn;
        gaze_ += swung;
        chase(&gaze_, &gazeSpeed_, &look, 1, 3.2, 0.85);
        now_.headTurn = clamp(gaze_ - now_.hipsTurn - now_.chestTurn, -1.25, 1.25);
        chase(&now_.left.x, &speed_.left.x, &t.left.x, 6, 2.4 + 1.6 * whip_, 0.55);
        chase(&now_.knees, &speed_.knees, &t.knees, 1, 4, 1);
    }

    // The pose with what the snow is doing to the body on top.
    Figure shaken(Figure f) const {
        const BodyGive& g = give_;
        f.hips = f.hips + g.hips;
        f.hips.z = std::max(f.hips.z, std::min(now_.hips.z, 0.46));  // thighs on the calves
        f.hipsSide += g.hipsSide;
        f.chestForward += g.chestForward; f.chestSide += g.chestSide;
        f.headForward += g.headForward - 0.4 * g.chestForward;  // eyes stay on the run
        f.headSide += g.headSide;
        f.left = f.left + g.left; f.right = f.right + g.right;
        f.knees += 0.5 * std::max(0.0, -g.hips.z);
        return f;
    }

    // The pose as it was last drawn, with the hips where the joints let them be.
    Figure drawn() const {
        Figure f = shaken(now_);
        const Trunk hips = leaningOf(eased_.turn * tilt(f.hipsForward, f.hipsSide, f.hipsTurn));
        f.hips = f.hips + eased_.pos;
        f.hipsForward = hips.bend; f.hipsSide = hips.side; f.hipsTurn = hips.turn;
        return f;
    }

    void snapTo(const Figure& f) {
        now_ = f;
        gaze_ = f.hipsTurn + f.chestTurn + f.headTurn;
        gazeSpeed_ = 0;
        speed_ = Figure();
        for (int i = 0; i < figureSize; ++i) numbers(speed_)[i] = 0;
    }

    // ---------- falling ----------
    static Figure play(const Figure& from, std::initializer_list<Key> list, double time) {
        std::array<Key, 10> k;
        int n = 1;
        k[0] = {0, from};
        for (const Key& key : list) k[size_t(n++)] = key;
        if (time >= k[size_t(n - 1)].time) return k[size_t(n - 1)].figure;
        size_t i = 0;
        while (time >= k[i + 1].time) ++i;
        const double span = k[i + 1].time - k[i].time, u = (time - k[i].time) / span;
        const auto slope = [&](size_t a, size_t b, int c) {
            return (numbers(k[b].figure)[c] - numbers(k[a].figure)[c]) / (k[b].time - k[a].time);
        };
        Figure out;
        for (int c = 0; c < figureSize; ++c) {
            const double here = slope(i, i + 1, c);
            // Through a key at the pace of its neighbours, but resting wherever it turns back.
            const auto through = [&](double before, double after) { return before * after <= 0 ? 0 : 2 * before * after / (before + after); };
            const double start = i == 0 ? here : k[i].hit ? here * 0.3 : through(slope(i - 1, i, c), here);
            const double end = k[i + 1].hit ? here * 1.4 : i + 2 < size_t(n) ? through(here, slope(i + 1, i + 2, c)) : 0;
            const double a = numbers(k[i].figure)[c], b = numbers(k[i + 1].figure)[c], u2 = u * u, u3 = u2 * u;
            numbers(out)[c] = a * (2 * u3 - 3 * u2 + 1) + start * span * (u3 - 2 * u2 + u) + b * (3 * u2 - 2 * u3) + end * span * (u3 - u2);
        }
        return out;
    }

    // Flat on the front, arms ahead, board on its toe edge behind.
    static Figure prone() {
        Figure f;
        f.board = {0, -0.12, 0.14}; f.boardForward = 1.35;
        f.hips = {0, 0.76, 0.14}; f.hipsForward = 1.52;
        f.chestForward = -0.10; f.headForward = -0.35; f.headTurn = 0.5;
        f.left = {0.30, 0.10, 0.42}; f.right = {-0.34, 0.12, 0.30};
        f.knees = 0.2;
        return f;
    }
    // Flat on the back, board on its heel edge.
    static Figure supine() {
        Figure f;
        f.board = {0, 0.10, 0.14}; f.boardForward = -1.25;
        f.hips = {0, -0.72, 0.14}; f.hipsForward = -1.45;
        f.chestForward = 0.12; f.headForward = 0.30; f.headTurn = -0.3;
        f.left = {0.52, -0.08, 0.02}; f.right = {-0.50, -0.08, 0.16};
        f.knees = 0.5;
        return f;
    }
    // Sitting on the snow, board across in front.
    static Figure seated() {
        Figure f;
        f.board = {0, 0.16, 0.12}; f.boardForward = -0.75;
        f.hips = {0, -0.42, 0.15}; f.hipsForward = -0.30;
        f.chestForward = 0.55; f.headForward = -0.10; f.headTurn = 0.5;
        f.left = {0.22, 0.40, -0.20}; f.right = {-0.36, -0.10, -0.42};
        f.knees = 0.5;
        return f;
    }

    // Each fall moves the way that balance was lost. side_ is +1 toward the toes.
    Figure fall(board::Fall kind, double t) const {
        const bool toes = side_ > 0;
        switch (kind) {
        case board::Fall::WashedOut: {
            // The board slides out from under a rider who settles into the snow, low and slow.
            if (toes) {
                Figure drop = prone(), prop = prone();
                drop.board = {0, -0.15, 0.10}; drop.boardForward = 0.95; drop.hips = {0, 0.18, 0.52}; drop.hipsForward = 0.75;
                drop.chestForward = -0.10; drop.left = {0.34, 0.42, 0.02}; drop.right = {-0.34, 0.42, -0.04};
                prop.hipsForward = 1.38; prop.chestForward = -0.62; prop.headForward = -0.35; prop.headTurn = 0.2;
                prop.left = {0.26, 0.36, 0.02}; prop.right = {-0.28, 0.34, 0.06};
                Figure slid = prop;
                slid.board.y -= 0.08; slid.hipsSide = 0.12;
                return play(from_, {{0.28, drop}, {0.55, prop, true}, {1.3, slid}}, t);
            }
            Figure sit = seated(), hip = seated();
            sit.board = {0, 0.12, 0.08}; sit.boardForward = -0.60; sit.hips = {-0.02, -0.42, 0.40}; sit.hipsForward = -0.35;
            sit.chestForward = 0.55; sit.left = {0.44, -0.20, -0.30}; sit.right = {-0.42, -0.28, -0.30};
            hip.board = {0.05, 0.30, 0.13}; hip.boardForward = -1.05; hip.hips = {-0.05, -0.48, 0.14}; hip.hipsForward = -0.72;
            hip.hipsSide = -0.25; hip.chestForward = 0.42; hip.chestSide = 0.15; hip.headForward = 0.15;
            hip.left = {0.46, -0.16, -0.36}; hip.right = {-0.44, -0.36, -0.44};
            Figure slid = hip;
            slid.board.y += 0.06; slid.left = {0.32, 0.30, -0.22};
            return play(from_, {{0.28, sit}, {0.50, hip, true}, {1.3, slid}}, t);
        }
        case board::Fall::OverEdged: {
            // The edge holds, so the rider is thrown over it and turns right over in the air.
            const Figure land = toes ? supine() : prone();
            const double total = side_ * (2 * pi - (toes ? 1.45 : 1.52));
            const auto tucked = [&](double turned, double out, double up) {
                Figure f;
                const double a = total * turned, reach = 0.58;
                f.hips = {0, side_ * out, up};
                f.hipsForward = a;
                f.board = f.hips - Vec3{0, std::sin(a) * reach, std::cos(a) * reach};
                f.boardForward = a + side_ * 0.15;
                f.chestForward = 0.55; f.headForward = 0.25;
                f.left = {0.17, 0.33, 0.02 + 0.10 * turned}; f.right = {-0.19, 0.30, 0.10 + 0.10 * turned};  // arms in, to come round quicker
                return f;
            };
            const auto landed = [&](double bounce) {
                Figure f = land;
                const double shift = side_ * 1.25 - land.hips.y;
                f.hips.y += shift; f.board.y += shift;
                f.hips.z += bounce; f.board.z += bounce * 1.8;
                f.hipsForward += side_ * 2 * pi; f.boardForward += side_ * 2 * pi;
                return f;
            };
            return play(from_, {{0.18, tucked(0.22, 0.45, 0.98)}, {0.36, tucked(0.48, 0.80, 1.12)}, {0.54, tucked(0.76, 1.08, 0.78)},
                                {0.70, landed(0), true}, {0.84, landed(0.10)}, {0.98, landed(0), true}, {1.4, landed(0)}}, t);
        }
        case board::Fall::CaughtEdge: {
            // The board stops dead. A straight body is slapped flat, then the legs whip up behind.
            Figure plank = toes ? prone() : supine(), flat = plank, whip = plank;
            plank.board = {0, 0, 0.10}; plank.boardForward = side_ * 0.80;
            plank.hips = {0, side_ * 0.62, 0.52}; plank.hipsForward = side_ * 1.05; plank.chestForward = side_ * -0.15;
            plank.left = toes ? Vec3{0.24, 0.42, 0.20} : Vec3{0.42, 0.25, 0.42}; plank.right = toes ? Vec3{-0.22, 0.42, 0.26} : Vec3{-0.42, 0.25, 0.42};
            plank.headForward = side_ * -0.35;
            flat.hips.y = side_ * 0.84; flat.board.y = side_ * 0.02; flat.headForward = side_ * -0.45; flat.chestForward = side_ * -0.20;
            whip.hips.y = side_ * 0.84;
            if (toes) { whip.board = {0, 0.42, 0.62}; whip.boardForward = 2.75; whip.chestForward = -0.05; whip.headForward = 0.10; whip.hipsForward = 1.68; }
            else { whip.board = {0, -0.55, 0.92}; whip.boardForward = -2.70; whip.chestForward = 0.35; whip.headForward = 0.45; whip.hipsForward = -1.75; }
            Figure rest = toes ? prone() : supine();
            rest.hips.y = side_ * 0.88; rest.board.y = side_ * 0.06;
            return play(from_, {{0.09, plank}, {0.15, flat, true}, {0.42, whip}, {0.78, rest, true}, {1.2, rest}}, t);
        }
        case board::Fall::Crumpled: {
            // The legs fold and the rider drops straight down onto the board, then slumps.
            Figure fold, low;
            fold.board = {0, 0, 0}; fold.boardForward = side_ * 0.08; fold.flex = 0.06;
            fold.hips = {0, -0.16, 0.42}; fold.hipsForward = 0.55; fold.chestForward = 0.95; fold.headForward = 0.35;
            fold.left = {0.36, 0.30, -0.30}; fold.right = {-0.36, 0.30, -0.30}; fold.knees = 0.8;
            low = fold;
            low.hips = {0, -0.20, 0.34}; low.chestForward = 1.10; low.flex = 0.02;
            Figure slump;
            if (toes) {
                slump.board = {0, -0.28, 0.12}; slump.boardForward = 1.05; slump.hips = {0, 0.10, 0.46}; slump.hipsForward = 1.15;
                slump.chestForward = 0.35; slump.headForward = 0.40; slump.left = {0.22, 0.46, 0.06}; slump.right = {-0.22, 0.46, 0.02};
            } else {
                slump = seated();
                slump.hipsForward = 0.05; slump.chestForward = 0.85; slump.headForward = 0.45; slump.headTurn = 0;
                slump.left = {0.24, 0.36, -0.22}; slump.right = {-0.24, 0.36, -0.22};
            }
            return play(from_, {{0.13, fold, true}, {0.30, low}, {0.55, low}, {1.05, slump}}, t);
        }
        case board::Fall::Collided: {
            // The board stops and the body carries on over the end of it, swinging round to
            // land face down with the head pointing the way they were going.
            Figure pitch, over;
            pitch.board = {0, 0, 0.14}; pitch.boardSide = ahead_ * 0.35;
            pitch.hips = {ahead_ * 0.38, 0.05, 0.80}; pitch.hipsSide = ahead_ * 0.75; pitch.chestSide = ahead_ * 0.45;
            pitch.yaw = -ahead_ * 0.35; pitch.chestForward = 0.25;
            pitch.left = {0.12, 0.40, 0.30}; pitch.right = {-0.16, 0.36, 0.38};  // both arms up in front of the face
            over.yaw = -ahead_ * 1.15; over.board = {0, -0.10, 0.52}; over.boardForward = 1.45; over.boardSide = ahead_ * 0.25;
            over.hips = {0, 0.62, 0.58}; over.hipsForward = 1.75; over.hipsSide = ahead_ * 0.15;
            over.left = {0.30, 0.25, 0.42}; over.right = {-0.30, 0.25, 0.42}; over.headForward = -0.2;
            Figure flat = prone();
            flat.yaw = -ahead_ * 1.45; flat.hips.y = 0.86; flat.board.y = 0.05; flat.board.z = 0.30; flat.boardForward = 1.9;
            Figure rest = flat;
            rest.board = {0, 0.06, 0.14}; rest.boardForward = 1.35; rest.left = {0.44, 0.10, 0.22};
            return play(from_, {{0.16, pitch}, {0.38, over}, {0.54, flat, true}, {0.85, rest, true}, {1.3, rest}}, t);
        }
        case board::Fall::OverNose: {
            // The nose is stuck and the rest swings up over it: head first over the end of the
            // board, tail in the air, and down on the back in soft snow beyond.
            Figure tip, over, land;
            tip.board = {ahead_ * 0.05, 0, -0.02}; tip.boardSide = ahead_ * 0.40;
            tip.hips = {ahead_ * 0.48, 0.02, 0.80}; tip.hipsSide = ahead_ * 0.85; tip.chestSide = ahead_ * 0.20;
            tip.left = {ahead_ * 0.40 + 0.16, 0.20, 0.30}; tip.right = {ahead_ * 0.40 - 0.16, 0.24, 0.36};  // reaching for the snow ahead
            tip.headSide = -ahead_ * 0.45;
            over.board = {ahead_ * 0.42, -0.02, 0.62}; over.boardSide = ahead_ * 1.55;
            over.hips = {ahead_ * 1.02, 0.02, 0.70}; over.hipsSide = ahead_ * 1.85; over.chestSide = ahead_ * 0.25; over.chestForward = 0.35;
            over.left = {ahead_ * 0.22 + 0.20, 0.30, 0.40}; over.right = {ahead_ * 0.22 - 0.20, 0.30, 0.40};
            land = supine();
            land.yaw = ahead_ * 1.35; land.hips = land.hips + Vec3{ahead_ * 1.25, 0.3, 0.02}; land.board = {ahead_ * 0.90, 0.60, 0.70};
            land.left = {0.62, 0.05, 0.10}; land.right = {-0.62, 0.05, 0.16};  // spread out, winded
            Figure rest = land;
            rest.board.z = 0.18;
            return play(from_, {{0.20, tip}, {0.44, over}, {0.68, land, true}, {1.2, rest}}, t);
        }
        default: return from_;
        }
    }

    // Back onto the feet: from the front by way of hands and knees, from the back by sitting up.
    Figure rise(double t, const Figure& standing) const {
        Figure start = from_;
        start.hipsForward = std::remainder(start.hipsForward, 2 * pi);
        start.boardForward = std::remainder(start.boardForward, 2 * pi);
        Figure push, up = standing;
        up.board = {0, 0, 0}; up.boardForward = 0;
        push.board = {0, 0, 0.04}; push.boardForward = side_ > 0 && fallTime_ >= 0 ? 0.35 : -0.30;
        push.hips = {0, -0.16, 0.50}; push.hipsForward = 0.65; push.chestForward = 0.60; push.headForward = -0.55; push.knees = 0.6;
        if (side_ > 0 && fallTime_ >= 0) {
            Figure kneel;
            kneel.board = {0, -0.30, 0.12}; kneel.boardForward = 1.05; kneel.hips = {0, 0.14, 0.47}; kneel.hipsForward = 1.20;
            kneel.chestForward = 0.10; kneel.headForward = -0.55; kneel.left = {0.20, 0.52, 0.04}; kneel.right = {-0.20, 0.52, 0.04};
            push.left = {0.24, 0.45, -0.10}; push.right = {-0.24, 0.45, -0.10};
            return play(start, {{0.65, kneel}, {1.25, push}, {riseSeconds, up}}, t);
        }
        push.left = {0.30, 0.46, -0.12}; push.right = {-0.40, -0.12, -0.30};
        if (!started_) return play(seated(), {{0.3, seated()}, {0.7, seated()}, {1.25, push}, {riseSeconds, up}}, t);
        return play(start, {{0.65, seated()}, {1.25, push}, {riseSeconds, up}}, t);
    }

    // ---------- getting up by themselves ----------
    // On a slope the rider first swings round where they lie, until the board is below the head: with the
    // head downhill there is no getting up. Then over onto the stomach. The loose body does both, helped round.
    // From there on hands and knees, and the hands walk back until the feet have the weight.
    static constexpr double fours = 0.56, onFeet = 2.05, hops = 2.42;  // s from lying on the stomach

    static Figure onFours() {
        Figure f;
        f.board = {0, -0.30, 0.12}; f.boardForward = 1.05;
        f.hips = {0, 0.10, 0.50}; f.hipsForward = 1.30; f.chestForward = 0.12; f.headForward = -0.60;
        f.knees = 0.3;
        return f;
    }

    // Upright against the slope, on the edge above, or by `share` on the way there from square to the board, with nothing left of the ride before the fall.
    static board::State stoodUp(const board::State& s, double share) {
        const double uphill = share * cross(s.up, s.heading).z;
        board::State stood;
        stood.pos = s.pos; stood.heading = s.heading; stood.up = s.up;
        stood.steady = 1;
        stood.lean = std::asin(clamp(uphill, -0.9, 0.9));
        stood.edge = clamp(0.8 * uphill, -0.45, 0.45);
        return stood;
    }

    // ---------- pulled up by somebody ----------
    // Over onto the back if they are not on it, up to sit with the feet down the hill, and both arms out. There they stay
    // until the other one is there, but not for ever. Then up over the heels by the hands, and the hop as ever.
    static constexpr double reaches = 0.66, holds = 0.88;  // s from starting to sit up: arms out, and pulled. On their feet at onFeet, by a quicker clock

    static Figure sitting() {
        Figure f = seated();
        f.board = {0, 0, 0.12}; f.boardForward = -0.75;
        f.hips = {0, -sitsBack, 0.15}; f.hipsForward = -0.15; f.chestForward = 0.62; f.headForward = -0.30; f.headTurn = 0;
        f.left = {0.30, 0.34, -0.16}; f.right = {-0.30, 0.34, -0.16};
        return f;
    }
    static Figure pulledUp(double t, const Figure& stood) {
        Figure reach = sitting(), taken, half, up = stood;
        reach.hipsForward = 0.12; reach.chestForward = 0.72; reach.headForward = -0.55; reach.hips.y += 0.03;
        reach.left = {0.21, 0.50, 0.12}; reach.right = {-0.21, 0.50, 0.12};
        taken = reach;
        taken.board = {0, 0, 0.08}; taken.boardForward = -0.50; taken.hips = {0, -0.50, 0.28}; taken.hipsForward = 0.40; taken.chestForward = 0.62;
        half.board = {0, 0, 0.03}; half.boardForward = -0.26; half.hips = {0, -0.36, 0.58}; half.hipsForward = 0.72; half.chestForward = 0.42; half.headForward = -0.50; half.knees = 0.5;
        half.left = reach.left; half.right = reach.right;
        return play(sitting(), {{0.40, sitting()}, {reaches, reach}, {holds, reach}, {holds + 0.27, taken}, {holds + 0.72, half}, {onFeet, up}}, t);
    }

    void getUp(const board::State& s, const board::Course* course, const Figure& wanted, double face, double dt) {
        grounded_ = true;
        if (up_ == Up::Ready) { up_ = Up::Crawling; upTime_ = 0; }  // a friend's figure, whose ride is moved elsewhere
        if (up_ == Up::Crawling && s.helped && upTime_ < onFeet) {
            const double before = upTime_;
            upTime_ += dt * (before > holds ? 1.8 : 1);
            alone_ += dt;
            // Nobody came after all: then up by themselves from there.
            if (before <= reaches && (turning_ > 0.1 || (!help.here && alone_ < 3.5))) upTime_ = std::min(upTime_, reaches);
            now_ = pulledUp(upTime_, wanted);
            grip.share = help.here ? smooth((upTime_ - reaches) / (holds - reaches)) * (1 - smooth((upTime_ - onFeet + 0.22) / 0.2)) : 0;
            return;
        }
        if (s.helped) grip.share = 0;
        if (up_ == Up::Crawling) {
            upTime_ += dt;
            now_ = climb(upTime_, wanted);
            return;
        }
        if (up_ == Up::Down) { up_ = Up::Stopping; upTime_ = alone_ = 0; from_ = now_; lifted_ = s.helped; }
        fallTime_ += dt;
        upTime_ += dt;
        const Vec3 uphill = board::onPlane({0, 0, 1}, s.up);
        const double steep = length(uphill);
        if (up_ == Up::Stopping) {
            tumble(s, course, face, dt);
            const bool sitting = side_ < 0 && caught_ > 0.6;
            if ((upTime_ < (lifted_ ? 0.10 : 0.32) && !sitting) || (length(doll_.speed()) > 0.7 && upTime_ < 5)) return;  // stretched out first
            lieDown(s, face);
            if (lifted_) {
                if (turned_ < 1.7) return sitDown(s, face, course);
                // On their front: the same roll the other way round, onto the back.
                if (up_ == Up::Swinging) lie_ = lie_ - across() * (rollWidth * pi);
                up_ = Up::Rolling;
                lay_ = pi;
                rollTime_ = rolled;
                while (rollTime_ > thrown && overBy(rollTime_) > turned_ + 0.05) rollTime_ -= 0.01;
            } else if (sitting && up_ == Up::Rolling) rollTime_ = std::max(rollTime_, 0.52);  // propped up already, so straight into the roll
        }
        slide_ = slide_ * std::exp(-dt / 0.15);
        lie_ = lie_ + slide_ * dt + clearOfTrunks(course) * std::min(1.0, 4 * dt);
        stage_ += dt;
        if (lifted_ && up_ == Up::Rolling) {
            rollTime_ -= 2.4 * dt * (0.35 + 0.65 * smooth(stage_ / 0.3));
            if (rollTime_ <= 0.60) sitDown(s, face, course);
            return;
        }
        if (up_ == Up::Rolling) {
            rollTime_ += dt * (0.35 + 0.65 * smooth(stage_ / gather));
            if (rollTime_ >= rolled) {
                lie_ = lie_ + across() * (rollWidth * pi);
                turned_ = pi;
                up_ = Up::Swinging;
                stage_ = swung_ = 0;
                for (Planted& p : plant_) p = {};
            }
        }
        const double away = std::atan2(dot(cross(head_, uphill), s.up), dot(head_, uphill));  // of the head from straight up the hill
        if (up_ == Up::Swinging && (steep < 0.09 || std::fabs(away) < (swung_ > 0 ? 0.15 : 0.6))) {
            // On hands and knees where the hips are now.
            start_ = cross(head_ * face, s.up);
            end_ = steep < 0.09 ? start_ : cross(uphill * (face / steep), s.up);
            home_ = roomNear(lie_ - head_ * onFours().hips.y, end_, course);
            off_ = wayDown(home_, s.up, course);
            up_ = Up::Ready;
            fell_ = true;
            for (Planted& p : plant_) p = {};
            return;
        }
        if (up_ == Up::Swinging) {
            swung_ += dt;
            const double turn = clamp(away, -1, 1) / std::max(0.35, std::min(1.0, std::fabs(away))) * 2.4 * smooth(swung_ / 0.28) * dt;
            head_ = unit(board::onPlane(head_ * std::cos(turn) + cross(lieUp_, head_) * std::sin(turn), lieUp_));  // not s.up, which moves with the bumps and would skew the body
        }
    }

    // From the back, or near it, to where they will sit: with the hips where they are, and the feet for now where they point.
    void sitDown(const board::State& s, double face, const board::Course* course) {
        const Vec3 up = lieUp_, hips = lie_ + across() * (rollWidth * std::max(0.0, overBy(std::min(rollTime_, 0.60))));
        const Vec3 toes = length(help.toes) > 0.1 ? unit(board::onPlane(help.toes, up)) : head_ * -1.0;
        start_ = cross(head_ * -face, up);
        end_ = cross(toes * face, up);
        const Vec3 stands = hips + toes * sitsBack, moved = roomNear(stands, end_, course) - stands;
        home_ = hips + moved - head_ * sitsBack;
        off_ = wayDown(home_, s.up, course);
        turning_ = pi;
        up_ = Up::Ready;
        fell_ = true;
        for (Planted& p : plant_) p = {};
    }

    void sitUp(const board::State& s, double face, double dt) {
        if (doll_.awake) { lying_ = body(s); doll_.awake = false; }
        solve(now_, face);
        if (upTime_ < gather) gatherUp(s, face, upTime_, dt);
        const Quat back = pose[Spine3].turn.inverse();
        arms_ = {back * pose[UpperArmL].turn, back * pose[UpperArmR].turn, pose[UpperArmL].turn.inverse() * pose[LowerArmL].turn, pose[UpperArmR].turn.inverse() * pose[LowerArmR].turn};
    }

    // ---------- from the back onto the stomach ----------
    // Up on both elbows, the feet drawn in. One arm is thrown up and across, the shoulders go after it over
    // the other elbow, then the hips and the board, and both hands land beside the chest. Then, with the head
    // still downhill, the hands walk round to the side until the board is below. All of it is laid out on the
    // snow: `head_` is where the head points, `turned_` how far over the body is, from face up to face down.
    static constexpr double rolled = 1.55, thrown = 0.86, rollWidth = 0.13;  // s, s, and m along the snow for each radian
    Vec3 across() const { return cross(head_, lieUp_) * way_; }  // the way the body rolls

    void lieDown(const board::State& s, double face) {
        lieUp_ = s.up;
        const Quat hips = doll_.turn(Ragdoll::Hips), chest = doll_.turn(Ragdoll::Chest);
        const Vec3 at = doll_.at(Ragdoll::Hips, bones[Pelvis].rest), front = chest * Vec3{0, 1, 0};
        const Vec3 feet = doll_.at(Ragdoll::Deck, bones[Board].rest), shoulders = doll_.at(Ragdoll::Chest, bones[Spine3].rest);
        // Folded double, the head can be beyond the feet, so the hips and back say best which way they lie.
        const Vec3 along = hips * Vec3{0, 0, 1} + chest * Vec3{0, 0, 1} + unit(shoulders - feet) * 0.7;
        head_ = unit(board::onPlane(along, s.up));
        const double lies = std::atan2(dot(cross(s.up, front), head_), dot(s.up, front));
        turned_ = std::fabs(lies);
        way_ = lies < 0 ? -1 : 1;
        if (turned_ > pi - 0.8) {
            // On the stomach the board says it better still.
            const Vec3 nose = board::onPlane(doll_.turn(Ragdoll::Deck) * Vec3{face, 0, 0} + hips * Vec3{face * 0.5, 0, 0}, s.up);
            if (length(nose) > 0.3) head_ = cross(s.up, unit(nose)) * face;
            up_ = Up::Swinging;
        } else {
            // Flat on the back they may choose, and going down the hill is easier.
            const Vec3 down = board::onPlane({0, 0, -1}, s.up);
            if (turned_ < 0.6) { way_ = dot(cross(head_, s.up), down) < 0 ? -1 : 1; turned_ = lies * way_; }
            up_ = Up::Rolling;
            rollTime_ = 0;
            // Anywhere near their back they go onto their elbows first. Well over on one side, the rest is enough.
            lay_ = turned_;
            if (turned_ > 1.7) while (rollTime_ < rolled && overBy(rollTime_) < turned_) rollTime_ += 0.01;
        }
        lie_ = at - s.up * dot(at - s.pos, s.up);
        if (up_ == Up::Rolling) lie_ = lie_ - across() * (rollWidth * std::max(0.0, turned_)); else turned_ = pi;
        slide_ = board::onPlane(doll_.speed(), s.up);
        stage_ = swung_ = 0;
        raised_ = -1;
        for (Planted& p : plant_) p = {};
        gathered_ = 0;
        lying_ = body(s);
    }
    static double overBy(double t) { return pi * smooth((t - thrown) / 0.53) - 0.24 * std::sin(pi * clamp((t - 0.52) / 0.50, 0, 1)); }

    // Away from any trunk the body would lie in, m.
    Vec3 clearOfTrunks(const board::Course* course) const {
        Vec3 out;
        if (course) for (double far : {-0.8, -0.4, 0.0, 0.4, 0.8}) {
            const Vec3 p = lie_ + head_ * far;
            course->trunksNear(p.x, p.y, 1.5, [&](double x, double y, double half) {
                const Vec3 off{p.x - x, p.y - y, 0};
                const double in = half + 0.3 - length(off);
                if (in > 0) out = out + unit(off) * in;
            });
        }
        return cap(out, 0.4);
    }
    static double snowAt(const board::State& s, const board::Course* course, const Vec3& p) {
        if (!course) return p.z - dot(p - s.pos, s.up) / std::max(0.2, s.up.z);
        if (course->spatial()) { const board::Ground g = course->under(p); return p.z - dot(p - g.point, g.normal) / std::max(0.2, g.normal.z); }
        const double z = course->height(p.x, p.y), hill = course->hill(p.x, p.y);  // under a tree there is snow like anywhere else
        return z > hill + 2 ? hill : z;
    }

    // As if rolling onto the right side, with the left arm thrown. The other way is its mirror.
    static Figure rolling(double t) {
        Figure lying, elbows, wound, side, front;
        lying.hips = {0, 0, 0.80}; lying.board = {0, 0.02, 0}; lying.boardForward = 0.35; lying.headForward = 0.2;
        elbows.hips = {0, 0, 0.72}; elbows.board = {0, 0, 0}; elbows.boardForward = 0.55;
        elbows.hipsForward = 0.24; elbows.chestForward = 0.74; elbows.headForward = 0.35; elbows.knees = 0.35;
        wound = elbows;
        wound.hips.z = 0.60; wound.board.y = 0.16; wound.boardForward = 0.85; wound.chestTurn = 0.52; wound.chestForward = 0.50; wound.headTurn = -0.3;
        side.hips = {0, 0, 0.70}; side.board = {0.30, 0.14, 0}; side.boardForward = 0.45; side.boardSide = 0.30; side.hipsSide = -0.15; side.hipsTurn = 0.20;
        side.chestForward = 0.20; side.chestTurn = -0.62; side.headForward = 0.1; side.headTurn = -0.5; side.knees = 0.3;
        front = stomach();
        return play(lying, {{0.46, elbows}, {0.58, elbows}, {thrown, wound}, {thrown + 0.29, side}, {rolled - 0.08, front}, {rolled, front}}, t);
    }
    static Figure stomach() {
        Figure f;
        f.hips = {0, 0, 0.94}; f.board = {0, 0, 0}; f.boardForward = 0.10;
        f.chestForward = -0.30; f.headForward = -0.45; f.knees = 0.2;
        return f;
    }
    static Figure mirrored(Figure f) {
        for (double* v : {&f.yaw, &f.board.x, &f.boardSide, &f.boardTurn, &f.hips.x, &f.hipsSide, &f.hipsTurn, &f.chestSide, &f.chestTurn, &f.headSide, &f.headTurn, &f.left.x, &f.right.x}) *v = -*v;
        std::swap(f.left, f.right);
        return f;
    }
    // Through these places at these times.
    struct Spot { double time; Vec3 at; };
    static Vec3 passing(std::initializer_list<Spot> list, double t) {
        const Spot* p = list.begin();
        if (t <= p->time) return p->at;
        for (; p + 1 != list.end(); ++p) if (t < p[1].time) return p->at + (p[1].at - p->at) * smooth((t - p->time) / (p[1].time - p->time));
        return p->at;
    }

    void laidOut(const board::State& s, const board::Course* course, double face, double dt) {
        const bool swinging = up_ != Up::Rolling;
        Figure f;
        if (!swinging) {
            turned_ = overBy(rollTime_);
            if (lay_ <= 1.7) turned_ += (lay_ - turned_) * (1 - smooth(stage_ / 0.6));
            f = rolling(rollTime_);
        } else {
            f = stomach();
            Figure paddling = f;  // the feet up behind, so that the board does not drag
            paddling.hips.z = 0.64; paddling.board.y = -0.50; paddling.boardForward = 1.20; paddling.chestForward = -0.45;
            const double share = smooth((swung_ - 0.3) / 0.4);
            for (int i = 0; i < figureSize; ++i) numbers(f)[i] += (numbers(paddling)[i] - numbers(f)[i]) * share;
        }
        if (way_ < 0) f = mirrored(f);
        const Vec3 roll = across();
        const Quat turned = face < 0 ? about({0, 0, 1}, pi) : Quat{};
        const Quat lies = about(head_, way_ * turned_) * axes(cross(lieUp_, head_), lieUp_, head_) * turned.inverse();  // from the pose as it is solved to the world
        Vec3 hips = lie_ + (swinging ? Vec3{} : roll * (rollWidth * std::max(0.0, turned_)));
        hips.z = snowAt(s, course, hips);
        const auto draw = [&] {
            Figure high = f;
            high.hips.z += 5; high.board.z += 5;
            grounded_ = false;
            eased_ = {};
            aside_ = {};
            solve(high, face);
            eased_ = {};
            grounded_ = true;
        };
        draw();
        const Vec3 middle = pose[Pelvis].pos;
        // As low as it goes: whatever would be deepest in the snow rests on it.
        double low = 9;
        const auto rest = [&](Bone b, const Vec3& at, double radius) {
            const Vec3 p = hips + lies * (pose[size_t(b)].pos + pose[size_t(b)].turn * (at - bones[b].rest) - middle);
            low = std::min(low, (p.z - snowAt(s, course, p)) * lieUp_.z - radius);
        };
        for (double x : {-0.1, 0.1}) rest(Pelvis, {x, -0.03, 0.95}, 0.12);
        for (double x : {-0.12, 0.12}) rest(Spine3, {x, -0.02, 1.40}, 0.13);
        for (Bone b : {CalfL, CalfR}) rest(b, bones[b].rest, 0.07);
        for (double x : {-0.59, 0.59}) for (double y : {-0.13, 0.13}) rest(Board, {x, y, 0}, -0.04);  // an edge digs in
        for (double x : {-0.77, 0.77}) rest(Board, {x, 0, 0.09}, -0.04);
        raised_ = raised_ < -0.5 ? -low : raised_ + (-low - raised_) * (1 - std::exp(-dt / 0.04));
        hips = hips + lieUp_ * raised_;

        // Hands and elbows on the snow. Out from the middle of where they lay: toward the head, the way they roll, and up.
        const auto spot = [&](const Vec3& p) {
            Vec3 at = lie_ + head_ * p.x + roll * p.y;
            at.z = snowAt(s, course, at);
            return at + lieUp_ * p.z;
        };
        const Quat chest = lies * pose[Spine3].turn;
        const Vec3 breast = hips + lies * (pose[Spine3].pos - middle) + chest * Vec3{0, 0.03, 0.10};
        std::array<Vec3, 2> hands, elbows;
        double propped[2] = {0, 0};
        const size_t under = way_ > 0 ? 1 : 0, over = 1 - under;  // right and left, rolling to the right
        if (!swinging) {
            const double t = rollTime_, far = rollWidth * pi;
            hands[under] = spot(passing({{0.0, {0.10, 0.36, 0.06}}, {1.27, {0.16, 0.36, 0.05}}, {1.39, {0.30, far - 0.22, 0.16}}, {rolled - 0.04, {0.44, far - 0.30, 0.05}}}, t));
            hands[over] = spot(passing({{0.0, {0.10, -0.36, 0.06}}, {0.56, {0.16, -0.36, 0.05}}, {0.80, {0.60, -0.76, 0.50}}, {0.98, {0.66, -0.12, 0.98}}, {1.14, {0.58, 0.46, 0.70}}, {1.31, {0.46, far + 0.34, 0.05}}}, t));
            elbows[under] = spot({0.38, 0.27, 0.03});
            elbows[over] = spot({0.38, -0.27, 0.03});
            propped[under] = 1 - smooth((t - 1.10) / 0.20);
            propped[over] = 1 - smooth((t - 0.56) / 0.14);
        } else {
            const double ahead = std::atan2(dot(cross(head_, board::onPlane({0, 0, 1}, lieUp_)), lieUp_), dot(head_, board::onPlane({0, 0, 1}, lieUp_))) > 0 ? 1 : -1;
            const Vec3 left = cross(head_, lieUp_);  // of someone face down
            for (size_t i = 0; i < 2; ++i) {
                Planted& p = plant_[i];
                Vec3 best = lie_ + head_ * 0.44 + left * (i ? -0.32 : 0.32);
                best = best + cross(lieUp_, head_) * (ahead * 0.05);
                if (length(p.at) == 0) p = {best, best, 1};
                if (p.swing >= 1 && plant_[1 - i].swing >= 1 && length(best - p.at) > 0.18) p = {p.at + (best - p.at) * 1.8, p.at, 0};
                p.swing = std::min(1.0, p.swing + dt / 0.17);
                hands[i] = p.from + (p.at - p.from) * smooth(p.swing);
                hands[i].z = snowAt(s, course, hands[i]);
                hands[i] = hands[i] + lieUp_ * (0.05 + 0.12 * std::sin(pi * p.swing));
            }
        }
        for (size_t i = 0; i < 2; ++i) (i ? f.right : f.left) = chest.inverse() * (hands[i] - breast);
        draw();
        for (int i = 0; i < 2; ++i) {
            if (propped[i] <= 0) continue;
            const Bone upper = i ? UpperArmR : UpperArmL, lower = Bone(upper + 1), hand = Bone(upper + 2);
            const auto in = [&](const Vec3& p) { return middle + lies.inverse() * (p - hips); };
            const Vec3 from = pose[size_t(upper)].pos, natural = pose[size_t(lower)].pos - from;
            const Vec3 wrist = bend(upper, lower, hand, from, in(hands[size_t(i)]), natural * (1 - propped[i]) + (in(elbows[size_t(i)]) - from) * propped[i], {0, -1, 0}, upperArm, foreArm);
            put(hand, wrist, pose[size_t(lower)].turn * about({1, 0, 0}, 0.12));
            easeArm(upper, i ? -1 : 1);
        }

        // Into the ride's own axes, and out of however they lay.
        const Quat out = facing(s).inverse();
        for (int b = Board; b < ScarfA1; ++b) put(Bone(b), out * (hips + lies * (pose[size_t(b)].pos - middle) - s.pos), out * lies * pose[size_t(b)].turn);
        const bool first = gathered_ == 0;
        if (gathered_ < gather) {
            gathered_ += dt;
            gatherUp(s, face, gathered_, dt);
            fitJoints(s, face);
            assemble(body(s), face, true);
        }
        easeArms(face, first ? 0 : dt);
        // The loose body goes along, for whatever asks where they are.
        const Quat frame = facing(s);
        const Shape drawn = shapeOf(face);
        const auto world = [&](Bone b) { return BonePose{s.pos + frame * pose[size_t(b)].pos, frame * (b == Board ? drawn.board.turn : pose[size_t(b)].turn)}; };
        const Ragdoll before = doll_;
        doll_.start(world, world, {}, {}, dt);
        doll_.movedFrom(before, dt);
    }

    // The nearest place with room for the board and the body, clear of trunks and of the sides of boxes and rocks.
    static Vec3 roomNear(const Vec3& at, const Vec3& along, const board::Course* course) {
        if (!course) return at;
        const auto above = [&](const Vec3& p) { return course->height(p.x, p.y) - course->hill(p.x, p.y); };
        const auto clear = [&](const Vec3& p) {
            const double here = above(p);
            for (double r : {-0.95, -0.6, -0.3, 0.3, 0.6, 0.95}) if (std::fabs(above(p + along * r) - here) > 0.12) return false;
            bool room = here < 2;
            course->trunksNear(p.x, p.y, 1.5, [&](double x, double y, double half) { room = room && std::hypot(p.x - x, p.y - y) > half + 0.5; });
            return room;
        };
        for (double far = 0; far < 1.7; far += 0.2)
            for (int k = 0; k < (far > 0 ? 12 : 1); ++k) {
                const Vec3 p = at + Vec3{std::cos(k * pi / 6), std::sin(k * pi / 6), 0} * far;
                if (clear(p)) return p;
            }
        return at;
    }

    // Down the hill, or as near to that as there is room between the trunks.
    static Vec3 wayDown(const Vec3& at, const Vec3& up, const board::Course* course) {
        const Vec3 down = board::onPlane({0, 0, -1}, up);
        if (!course) return down;
        Vec3 best = down;
        double most = 0;
        for (double turn : {0.0, 0.2, -0.2, 0.4, -0.4, 0.6, -0.6, 0.8, -0.8}) {
            const Vec3 way = down * std::cos(turn) + cross(up, down) * std::sin(turn), step = unit(way);
            double room = 9;
            for (double far = 0.5; far < room; far += 0.5) {
                const Vec3 p = at + step * far;
                course->trunksNear(p.x, p.y, 1.2, [&](double x, double y, double half) { if (std::hypot(p.x - x, p.y - y) < half + 0.5) room = std::min(room, far); });
            }
            if (room > most + 0.5) { most = room; best = way; }
        }
        return best;
    }

    Figure climb(double t, const Figure& stood) const {
        Figure back = onFours(), squat, up = stood;
        back.board = {0, -0.13, 0.06}; back.boardForward = 0.50;
        back.hips = {0, -0.06, 0.70}; back.hipsForward = 1.38; back.chestForward = 0.50; back.headForward = -0.45; back.knees = 0.4;
        squat.board = {}; squat.boardForward = 0.12;
        squat.hips = {0, -0.20, 0.47}; squat.hipsForward = 0.86; squat.chestForward = 0.62; squat.headForward = -0.55; squat.knees = 0.55;
        squat.left = {0.42, 0.30, -0.24}; squat.right = {-0.42, 0.30, -0.24};
        // The arms swing forward and pull the rest up after them.
        Figure rising = squat;
        for (int i = 0; i < figureSize; ++i) numbers(rising)[i] += (numbers(up)[i] - numbers(squat)[i]) * 0.62;
        rising.left = {0.34, 0.52, 0.16}; rising.right = {-0.34, 0.52, 0.16};
        if (t < onFeet) return play(onFours(), {{fours, onFours()}, {fours + 0.56, back}, {fours + 0.90, squat}, {fours + 1.24, rising}, {onFeet, up}}, t);
        // Down once more, the shoulders wound up against the way the board will go, and off.
        Figure low = stood, off = stood;
        low.hips.z -= 0.25; low.hips.y -= 0.07; low.hipsForward += 0.31; low.chestForward += 0.12; low.chestTurn += 0.42;
        low.left = {0.48, -0.10, -0.32}; low.right = {-0.48, -0.10, -0.32};
        off.hips.z += 0.04; off.chestTurn -= 0.38;
        off.left = {0.46, 0.34, 0.08}; off.right = {-0.46, 0.34, 0.08};
        return play(up, {{0.23, low}, {hops - onFeet, off, true}}, t - onFeet);
    }

    // A quarter turn in the air, so that the board points down the hill with the usual foot in front, and off they go.
    // The ride does the flying and the landing.
    void hop(board::State& s) const {
        board::State up;
        up.pos = s.pos + s.up * 0.01; up.heading = s.heading; up.up = s.up;
        up.steady = 1;
        up.load = 0;
        up.airborne = true;
        const Vec3 off = board::onPlane(off_, s.up), way = length(off) > 0.02 ? unit(off) : s.heading;
        const double spring = 2.1 * quick_, inAir = 2 * spring / (9.81 * quick_ * quick_ * s.up.z);
        up.vel = s.up * spring + way * (0.6 * quick_);
        up.yawRate = std::atan2(dot(way, cross(s.up, s.heading)), dot(way, s.heading)) / inAir;
        s = up;
    }

    // The pose on the way up. Each hand stays where it was put on the snow until it is moved.
    void crawl(const board::State& s, double face, double dt) {
        const Quat frame = facing(s), turned = face < 0 ? about({0, 0, 1}, pi) : Quat{};
        if (doll_.awake) { lying_ = body(s); doll_.awake = false; }
        const double t = upTime_, reach = 0.88 - 0.54 * smooth((t - fours) / 0.62), let = smooth((t - fours - 0.62) / 0.26);
        for (size_t i = 0; i < 2; ++i) {
            Planted& p = plant_[i];
            const Vec3 best = s.pos + frame * (turned * Vec3{(i ? -1 : 1) * (0.24 + 0.14 * smooth((t - fours - 0.05) / 0.45)), reach, 0.05});
            if (length(p.at) == 0) p = {best, best, 1};
            if (p.swing >= 1 && plant_[1 - i].swing >= 1 && length(best - p.at) > 0.15) p = {p.at + (best - p.at) * 1.8, p.at, 0};
            p.swing = std::min(1.0, p.swing + dt / 0.16);
        }
        const auto aside = aside_;
        solve(now_, face);
        aside_ = aside;
        Figure f = now_;
        const Quat chest = turned.inverse() * pose[Spine3].turn;
        const Vec3 middle = turned.inverse() * pose[Spine3].pos + chest * Vec3{0, 0.03, 0.10};
        for (size_t i = 0; i < 2; ++i) {
            const Planted& p = plant_[i];
            Vec3 at = p.from + (p.at - p.from) * smooth(p.swing);
            at = at + s.up * (0.05 + 0.13 * std::sin(pi * p.swing) - dot(at - s.pos, s.up));
            Vec3& hand = i ? f.right : f.left;
            hand = hand + (chest.inverse() * (turned.inverse() * (frame.inverse() * (at - s.pos)) - middle) - hand) * (1 - let);
        }
        solve(f, face);
        if (t < gather) gatherUp(s, face, t, dt);
        easeArms(face, t > dt * 1.5 ? dt : 0);
    }

    // An arm that comes off the snow and round a knee, or is thrown across the chest, takes a moment over it.
    void easeArms(double face, double dt) {
        if (dt > 0) {
            Shape b = shapeOf(face);
            const auto ease = [&](const Quat& from, const Quat& to) {
                return rider::unit(spun(cap(spin(to * from.inverse()) * (1 - std::exp(-dt / 0.06)), 10 * dt)) * from);
            };
            for (size_t i = 0; i < 2; ++i) {
                const Quat upper = b.chest * ease(arms_[i], b.chest.inverse() * b.upperArm[i]);
                b.foreArm[i] = upper * ease(arms_[i + 2], b.upperArm[i].inverse() * b.foreArm[i]);
                b.upperArm[i] = upper;
            }
            assemble(b, face);
        }
        const Quat back = pose[Spine3].turn.inverse();
        arms_ = {back * pose[UpperArmL].turn, back * pose[UpperArmR].turn, pose[UpperArmL].turn.inverse() * pose[LowerArmL].turn, pose[UpperArmR].turn.inverse() * pose[LowerArmR].turn};
    }

    // ---------- tumbling ----------
    // How far into each fall the rider stops being thrown and the snow takes over, just before the hit.
    static double letGo(board::Fall kind) {
        switch (kind) {
        case board::Fall::WashedOut: return 0.24;
        case board::Fall::OverEdged: return 0.56;
        case board::Fall::CaughtEdge: return 0.10;
        case board::Fall::Crumpled: return 0.13;
        case board::Fall::Collided: return 0.33;
        case board::Fall::OverNose: return 0.40;
        default: return 0;
        }
    }
    // How far the hands have got on their way to break the fall, 0 to 1.
    double guarding() const { return smooth((guard_ - 0.12) / 0.20); }

    // How much of a fall at this speed can be caught on the hands, 1 at walking pace.
    double slowly(double speed) const { return 1 - smooth((speed / quick_ - 3) / 2.5); }

    // What each kind of fall leaves time for. This is what keeps them telling apart once they tumble.
    struct Instinct {
        double brace;  // hands out to the snow on the way down
        double curl;   // knees and chin in, to roll with it
    };
    static Instinct instinct(board::Fall kind) {
        switch (kind) {
        case board::Fall::WashedOut: return {0.9, 0};  // seen coming: sits into it on a hand
        case board::Fall::OverEdged: return {0.4, 0.9};  // thrown over: tucks and rolls out
        case board::Fall::CaughtEdge: return {1.0, 0.1};  // no warning: the hands are always late
        case board::Fall::Crumpled: return {0.7, 0.15};  // legs gone: catches the snow either side
        case board::Fall::OverNose: return {0.8, 0.7};  // tips over slowly into something soft: rolls with it
        default: return {0.5, 0.4};  // sees it coming: covers up all the way
        }
    }

    // The rider's frame in the world.
    static Quat facing(const board::State& s) { return axes(s.heading, cross(s.up, s.heading), s.up); }

    // A tree in the way stops the body too. It is let go of at once, still at the speed of the ride, and
    // the trunk does the rest. Played out by the numbers it would go over the board and right through.
    bool trunkAhead(const board::State& s, const board::Course& course) const {
        const Vec3 way = unit(speedWas_);
        for (double far = 0; far < 1.2; far += 0.15) {
            const double x = s.pos.x + way.x * far, y = s.pos.y + way.y * far;
            if (course.height(x, y) > course.hill(x, y) + 2) return true;
        }
        return false;
    }

    // The throw knows nothing of trees, so it is cut short where it would go through one.
    bool atTrunk(const board::State& s, const board::Course& course) const {
        const Vec3 hips = s.pos + facing(s) * pose[Pelvis].pos + s.vel * 0.05;
        bool found = false;
        course.trunksNear(hips.x, hips.y, 1.5, [&](double x, double y, double half) { found = found || std::hypot(hips.x - x, hips.y - y) < half + 0.45; });
        return found;
    }

    // Hands the thrown body over as it was a frame ago, moving as fast as it was drawn moving.
    void tip(const board::State& s, double face, double dt) {
        const auto held = pose;
        const double back = 1.0 / 240;
        const double then = std::max(back * pace_, fallTime_ - dt * pace_);
        solve(fall(s.fall, then - back * pace_), face);
        const auto before = pose;
        solve(fall(s.fall, then), face);
        const Vec3 origin = s.pos - s.vel * dt;
        const Quat frame = facing(s), turned = face < 0 ? about({0, 0, 1}, pi) : Quat{};
        const auto world = [&](const std::array<BonePose, BoneCount>& from) {
            return [&from, origin, frame, turned](Bone b) {
                const BonePose& p = from[size_t(b)];
                return BonePose{origin + frame * p.pos, frame * p.turn * (b == Board ? turned : Quat{})};
            };
        };
        doll_.start(world(pose), world(before), trunk_ ? speedWas_ : s.vel, trunk_ ? speedWas_ : s.vel, back);
        fell_ = true;
        pose = held;
    }

    // The moment balance is lost the body is let go of, as it was and moving as it was.
    void letFly(const board::State& s, double face) {
        if (past_[0].dt <= 0) return;
        const auto held = pose;
        const Quat turned = face < 0 ? about({0, 0, 1}, pi) : Quat{};
        const BonePose eased = eased_;
        solve(past_[0].figure, face);
        const auto before = pose;
        eased_ = eased;
        solve(past_[1].figure, face);
        const Vec3 origin = s.pos - s.vel * past_[1].dt;
        const auto world = [&](const std::array<BonePose, BoneCount>& from, const Quat& frame) {
            return [&from, origin, frame, turned](Bone b) {
                const BonePose& p = from[size_t(b)];
                return BonePose{origin + frame * p.pos, frame * p.turn * (b == Board ? turned : Quat{})};
            };
        };
        doll_.start(world(pose, past_[1].frame), world(before, past_[0].frame), speedWas_, trunk_ ? speedWas_ : s.vel, past_[1].dt);
        fell_ = true;
        pose = held;
    }

    // What a body does of itself once nothing can be done: knees and elbows a little bent, and no more.
    Figure loose() const {
        Figure f;
        f.hips = {0, -0.14, 0.72}; f.hipsForward = 0.40; f.chestForward = 0.30; f.headForward = 0.10;
        f.left = {0.40, 0.24, -0.08}; f.right = {-0.40, 0.24, -0.08};
        return play(from_, {{0.35, f}}, fallTime_);
    }

    void tumble(const board::State& s, const board::Course* course, double face, double dt) {
        // The trunks in reach of the body.
        const Vec3 hips = doll_.at(Ragdoll::Hips, bones[Pelvis].rest);
        trunks_.clear();
        if (course) course->trunksNear(hips.x, hips.y, 2.5, [&](double x, double y, double half) { trunks_.push_back({x, y, half}); });
        const Vec3 cameFrom = unit(Vec3{-speedWas_.x, -speedWas_.y, 0});
        const auto beside = [&](const Vec3& p) {
            Ragdoll::Plane found = Ragdoll::nothing();
            double least = 1;
            for (const Stem& t : trunks_) {
                const Vec3 out{p.x - t.x, p.y - t.y, 0};
                const double away = length(out) - t.radius;
                if (away >= least) continue;
                least = away;
                // Having ridden into a tree, all of the body goes back the way it came, not each part its own way.
                const Vec3 way = trunk_ && away < -0.3 * t.radius ? cameFrom : unit(out);
                found = {Vec3{t.x, t.y, p.z} + way * t.radius, way};
            }
            return found;
        };
        const auto flat = [&](const Vec3& p) { return p.z - dot(p - s.pos, s.up) / std::max(0.2, s.up.z); };
        const bool loose = dot(s.loose, s.loose) > 0;
        if (s.taken) {  // however fast it came, it goes down there too
            const Vec3 off = s.pos - doll_.middle(), miss = s.vel + off * 4 - doll_.speed();
            doll_.push(Vec3{miss.x, miss.y, std::min(0.0, miss.z)} * (1 - std::exp(-dt / 0.12)));
        }
        if (loose && !s.taken) doll_.push((s.vel + (s.pos - doll_.middle()) * 4 - doll_.speed()) * (1 - std::exp(-dt / 0.12)));  // nor away from the ride, however hard somebody ran into them
        doll_.falls = loose ? s.loose : Vec3{0, 0, -9.81};
        const auto ground = [&](const Vec3& p) -> Ragdoll::Plane {
            if (s.taken && course) { const double z = course->hill(s.pos.x, s.pos.y); return {{p.x, p.y, z}, {0, 0, 1}}; }  // a narrow hole has no room for walls
            if (loose) return Ragdoll::nothing();  // not on any land any more
            if (!course) return {{p.x, p.y, flat(p)}, s.up};
            if (course->spatial()) { const board::Ground g = course->under(p); return {g.point, g.normal}; }  // which may be a wall or a roof
            // Under a tree there is snow like anywhere else.
            const auto top = [&](double x, double y) { const double z = course->height(x, y), hill = course->hill(x, y); return z > hill + 2 ? hill : z; };
            const double e = 0.08, z = top(p.x, p.y), snow = course->hill(p.x, p.y);
            if (z > snow + 0.2 && p.z < z - 0.2) {  // inside a box: out by the nearest side
                for (double away = 0.05; away < 1; away += 0.05)
                    for (const Vec3& out : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, -1, 0}}) {
                        const Vec3 there = p + out * away;
                        if (top(there.x, there.y) < course->hill(there.x, there.y) + 0.1) return {there, out};
                    }
            }
            const double dx = top(p.x + e, p.y) - z, dy = top(p.x, p.y + e) - z;
            if (std::fabs(dx) > 1 || std::fabs(dy) > 1) return {{p.x, p.y, z}, {0, 0, 1}};
            return {{p.x, p.y, z}, unit({-dx / e, -dy / e, 1})};
        };

        // What the rider is trying to do, drawn well clear of the snow so nothing holds it back.
        Ragdoll::Muscles m;
        Figure aim = protect(s, dt, m);
        const auto held = pose;
        aim.hips.z += 5; aim.board.z += 5;
        grounded_ = false;
        eased_ = {};
        solve(aim, face);
        eased_ = {};
        elbowsIn_ = 0;
        grounded_ = true;
        const Quat turned = face < 0 ? about({0, 0, 1}, pi) : Quat{};
        const auto turnOf = [&](int part) {
            static constexpr Bone of[Ragdoll::PartCount] = {Board, Pelvis, Spine3, Head, UpperArmL, LowerArmL, UpperArmR, LowerArmR, ThighL, CalfL, ThighR, CalfR};
            return part == Ragdoll::Deck ? pose[Board].turn * turned : pose[size_t(of[part])].turn;
        };
        for (int i = 0; i < Ragdoll::PartCount; ++i)
            if (const int p = Ragdoll::parentOf(i); p >= 0) m.wanted[size_t(i)] = turnOf(p).inverse() * turnOf(i);
        pose = held;

        // Held only once it is down, or a body could be left standing on its head.
        const auto above = [&](int part, Bone b) { const Vec3 p = doll_.at(part, bones[b].rest); return dot(p - ground(p).point, s.up); };
        const double hipsUp = above(Ragdoll::Hips, Pelvis);
        double boardUp = 9;  // its lowest corner
        for (const Vec3& tip : {Vec3{0.77, 0, 0.09}, Vec3{-0.77, 0, 0.09}, Vec3{0.59, 0.145, 0}, Vec3{0.59, -0.145, 0}, Vec3{-0.59, 0.145, 0}, Vec3{-0.59, -0.145, 0}}) {
            const Vec3 p = doll_.at(Ragdoll::Deck, tip);
            boardUp = std::min(boardUp, dot(p - ground(p).point, s.up));
        }
        // Once held it stays held, or a small shift would let go of it and make it twitch.
        const bool down = doll_.settled > 0.5 || (boardUp < 0.12 && ((hipsUp < 0.35 && above(Ragdoll::Deck, Board) < 0.5) || (hipsUp < 0.48 && still_ > 0.9) || (caught_ > 0.8 && hipsUp < 0.68)));
        doll_.settled = down && length(s.vel) < (doll_.settled > 0.5 ? 0.3 : caught_ > 0.8 ? 0.6 : 0.05) && !s.airborne ? std::min(1.0, doll_.settled + dt / (caught_ > 0.8 ? 0.4 : 1.2)) : 0;
        const Vec3 front = doll_.turn(Ragdoll::Chest) * Vec3{0, 1, 0};
        // Feet in the air with no speed left to roll on: let them drop to the side they lean.
        const Vec3 lean = doll_.at(Ragdoll::Deck, bones[Board].rest) - doll_.at(Ragdoll::Chest, bones[Spine3].rest);
        const Vec3 level = lean - s.up * dot(lean, s.up);
        const double upended = std::max(smooth((dot(lean, s.up) - 0.35) / 0.3), smooth((boardUp - 0.08) / 0.1) * smooth((still_ - 0.3) / 0.4)) * smooth((fallTime_ - 0.9) / 0.3);
        doll_.topple = unit(unit(length(level) > 0.05 ? level : front) - s.up * 0.8) * (20 * upended * (1 - doll_.settled) * (side_ > 0 ? 1 - caught_ : 1));
        // Still crouched over the board, sliding on as if nothing had happened: over it goes, the way it leans already.
        const bool tripped = s.fall == board::Fall::OverEdged;  // thrown over at once, where the others may pass through a crouch on the way
        crouched_ = dot(lean, s.up) < (tripped ? -0.35 : -0.45) && fallTime_ > 0.1 ? crouched_ + dt : 0;
        const double standing = smooth((crouched_ - (tripped ? 0.05 : 0.3)) / 0.3) * smooth(length(s.vel) - 0.5);
        doll_.tip = unit(length(level) > 0.05 ? level * -1.0 : front) * ((tripped ? 20 : 14) * standing * (1 - caught_));
        // Folding up for the catch can bring them back over the board. It is too late for that, so over they go.
        const double chestUp = above(Ragdoll::Chest, Spine3);
        if (gentle_ > 0 && !s.rising) doll_.tip = doll_.tip + unit(cross(s.up, s.heading)) * ((s.lean < 0 ? -9 : 9) * gentle_ * smooth((chestUp - 0.62) / 0.15) * (1 - smooth((fallTime_ - 0.7) / 0.3)));
        // Stopped with the hips propped up between the head and the board: nobody lies like that, so they sink to the side they are already on.
        const Vec3 along = unit(level), over = doll_.at(Ragdoll::Hips, bones[Pelvis].rest) - doll_.at(Ragdoll::Chest, bones[Spine3].rest);
        const Vec3 beyond = over - s.up * dot(over, s.up) - along * dot(over, along);
        doll_.sag = (unit(length(beyond) > 0.02 ? beyond : cross(s.up, along)) - s.up) * (6 * smooth((hipsUp - 0.24) / 0.1) * smooth((0.8 - length(s.vel)) / 0.6) * (1 - doll_.settled) * smooth((fallTime_ - 0.9) / 0.3) * (1 - caught_));
        if (s.rising) { doll_.settled = 0; doll_.topple = doll_.tip = doll_.sag = {}; }
        // Deep snow holds a body back and ice hardly does. Getting up, they dig in to stop.
        const board::Surface under = course ? course->under(hips).surface : board::Surface{};
        doll_.rough = (0.5 + 0.5 * std::min(1.0, under.hold)) * (1 + 2 * under.depth) * (s.rising && length(doll_.speed()) > 0.6 ? 2.2 : 1);
        doll_.middleSpeed = s.vel;
        doll_.step(m, ground, beside, s.pos + facing(s) * (about({0, 0, 1}, face < 0 ? pi : 0) * Vec3{now_.hips.x, now_.hips.y, 0}), dt);
        if (guest) {
            const Vec3 off = board::onPlane(s.pos - doll_.middle(), s.up);
            doll_.shift(unit(off) * (std::max(0.0, length(off) - 0.15) * (1 - std::exp(-dt / 0.25))));
        }
    }

    // The keyed fall, bent by whatever the body is really doing: bracing for the snow, covering
    // up while it tumbles, then going loose, breathing, and lifting the head to look about.
    Figure protect(const board::State& s, double dt, Ragdoll::Muscles& m) {
        Figure f = now_;
        const Instinct will = instinct(s.fall);
        const Quat chest = doll_.turn(Ragdoll::Chest);
        const Vec3 front = chest * Vec3{0, 1, 0}, going = doll_.speed();
        const double onBack = dot(front, s.up);  // 1 lying face up, -1 face down
        const double speed = length(going), whirl = length(doll_.spinOf(Ragdoll::Chest));
        const double danger = std::max(smooth((speed - 1.2) / 3), smooth((whirl - 2.5) / 4));
        still_ = speed < 0.35 && whirl < 0.8 ? still_ + dt : 0;
        const double calm = smooth(still_ / 0.5);

        const Vec3 middle = doll_.at(Ragdoll::Chest, bones[Spine3].rest + Vec3{0, 0.03, 0.10});
        const double high = dot(middle - s.pos, s.up);
        const auto toward = [](Vec3& hand, const Vec3& to, double share) { hand = hand + (to - hand) * clamp(share, 0, 1); };

        // Bracing: hands to where the chest is about to land, elbows ready to give.
        // A chest still upright comes down the way it leans out from the board, on its front or on its back.
        const double ready = doll_.touched ? 0 : will.brace * guarding() * gentle_;
        const double backward = smooth((onBack - 0.7 * dot(middle - s.pos, front) / std::max(0.2, length(middle - s.pos)) + 0.1) / 0.4);
        const double brace = ready * (1 - backward), coming = ready * backward;
        // A fall at speed is no use bracing for: what can be saved is the head, for as long as the tumbling lasts.
        const double covers = danger * (1 - gentle_ * slowly(0.7 * speed)) * smooth((fallTime_ - 0.06) / 0.14);
        elbowsIn_ = covers;
        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            Vec3& hand = i ? f.right : f.left;
            Vec3 land = middle + front * 0.28 + chest * Vec3{which * 0.22, 0, 0.18} + going * 0.05;
            land = land - s.up * (dot(land - s.pos, s.up) - 0.06);
            Vec3 there = chest.inverse() * (land - middle);
            there.y = std::max(there.y, 0.08);
            toward(hand, there, brace);
            toward(hand, {which * 0.50, -0.10, -0.24}, coming);  // backwards, the hands go down behind
            // Covering: both hands behind the head, and the elbows squeezed together in front of the face.
            toward(hand, {which * 0.10, -0.12, 0.33 + 0.02 * which}, covers);
            // At rest: whatever the arms were doing, they lie down by themselves.
            toward(hand, {which * (0.42 + 0.05 * luck_), 0.12, onBack < 0 ? 0.22 + 0.12 * which * luck_ : -0.10}, 0.6 * calm);
        }

        // The chin is always tucked away from the snow, and the body curls to roll.
        const double tuck = std::max(danger, doll_.touched ? 0.0 : 1.0);
        f.headForward += ((onBack > -0.2 ? 0.65 : -0.45 + 1.1 * covers) - f.headForward) * 0.8 * tuck;
        f.headTurn += (0.55 * luck_ - f.headTurn) * 0.7 * tuck * (onBack < 0 ? 1.0 : 0.3);
        const double curl = will.curl * danger;
        f.chestForward += (0.75 - f.chestForward) * curl;
        // Knees up: the hips fold and the board comes in under them.
        const Quat hips = tilt(f.hipsForward, f.hipsSide, f.hipsTurn);
        f.board = f.board + (f.hips + hips * Vec3{0, 0.30, -0.52} - f.board) * (0.8 * curl);

        // Slowly breathing, then up on the neck for a look.
        f.chestForward += 0.05 * calm * std::sin(clock_ * 2.6);
        const double look = smooth((still_ - 0.9) / 0.6);
        f.headForward += ((onBack < 0 ? -0.65 : 0.55) - f.headForward) * look;
        const double turn = 0.5 * std::sin((still_ - 0.9) * 1.3);
        f.headTurn += (turn - f.headTurn) * look;

        // A slow fall is caught: forward on hands and knees, back on the seat with the hands behind.
        const Vec3 shoulders = doll_.at(Ragdoll::Chest, bones[Spine3].rest), feet = doll_.at(Ragdoll::Deck, bones[Board].rest);
        const bool over = side_ > 0;
        const double spill = smooth((0.95 - gentle_) / 0.15) * smooth((fallTime_ - 1.2) / 0.6);  // only half caught, they end up lying down after all
        const double hold = gentle_ * smooth((over ? 0.3 - onBack : onBack + 0.6) / 0.5) * slowly(0.7 * speed) * (1 - spill);
        caught_ += (hold - caught_) * (1 - std::exp(-dt / 0.06));
        if (hold > 0) {
            Figure c = over ? onFours() : seated();
            const Vec3 off = board::onPlane(shoulders - feet, s.up), way = length(off) > 0.05 ? unit(off) : board::onPlane(front, s.up);
            for (int i = 0; i < 2; ++i) {
                const double which = i ? -1 : 1;
                Vec3 land = doll_.at(Ragdoll::Chest, bones[i ? UpperArmR : UpperArmL].rest) + way * (over ? 0.08 : 0.40) + chest * Vec3{which * 0.06, 0, 0} + going * 0.06;
                land = land - s.up * (dot(land - s.pos, s.up) - 0.05);
                (i ? c.right : c.left) = chest.inverse() * (land - middle);
            }
            for (int i = 0; i < figureSize; ++i) numbers(f)[i] += (numbers(c)[i] - numbers(f)[i]) * hold;
        }

        const std::array<double, Ragdoll::GroupCount> firm = over ? std::array<double, Ragdoll::GroupCount>{1.8, 1, 3.5, 1.2} : std::array<double, Ragdoll::GroupCount>{2.5, 1, 3.5, 0.8};
        if (s.rising && caught_ > 0.6) {
            m.effort = firm;
            return f;
        }
        if (s.rising) {
            // Long and firm, to turn over as one, hands by the chest.
            Figure flat;
            flat.hips = {0, -0.02, 0.84}; flat.hipsForward = 0.05; flat.headForward = onBack < 0 ? -0.35 : 0.3;
            flat.left = {0.26, 0.30, 0.02}; flat.right = {-0.26, 0.30, 0.02}; flat.knees = 0.15;
            // An arm still up beside the head comes down in front of the face. The shortest way is over the top, and no shoulder goes there.
            for (int i = 0; i < 2; ++i) {
                const Quat arm = chest.inverse() * doll_.turn(i ? Ragdoll::UpperR : Ragdoll::UpperL);
                const double raise = raisedOf(arm, boneWay(i ? UpperArmR : UpperArmL), i ? -1 : 1).raise;
                toward(i ? flat.right : flat.left, {i ? -0.20 : 0.20, 0.42, 0.18}, smooth((raise - 1.5) / 0.6));
            }
            m.effort = {0.8, 0.8, 0.6, 0.7};
            still_ = stood_ = spent_ = 0;
            return flat;
        }
        const double able = 1 - 0.85 * doll_.shock, trying = 0.25 + 0.75 * std::max(danger, high > 0.5 ? 1.0 : 0.0);
        m.effort[Ragdoll::Trunk] = 0.6 * able * trying * (1 - 0.3 * calm) * (1 - 0.8 * doll_.settled);
        m.effort[Ragdoll::Arms] = able * trying * (1 - 0.6 * calm);
        // Down and at a stop, the legs go limp for good, or every small shift would set them kicking again.
        spent_ = high < 0.5 && length(s.vel) < 0.3 ? spent_ + dt : 0;
        // Legs that have just given way stay gone for a while.
        // So do those of a body brought to a stop on its feet against a trunk.
        stood_ = doll_.blocked && high > 0.5 && speed < 1.5 ? stood_ + dt : std::max(0.0, stood_ - 0.5 * dt);
        const double gone = std::max(s.fall == board::Fall::Crumpled ? smooth((1.1 - fallTime_) / 0.4) : 0, smooth(stood_ / 0.25));
        // The legs have lost: they give way under the body and only pull the knees in.
        m.effort[Ragdoll::Legs] = able * (0.06 + 0.12 * trying + 0.35 * will.curl * danger) * (1 - 0.95 * calm) * (1 - 0.95 * gone) * (1 - doll_.settled) * (1 - smooth((spent_ - 1) / 0.8));
        m.effort[Ragdoll::Neckline] = std::max(able * trying, look);
        m.effort[Ragdoll::Arms] = std::max(m.effort[Ragdoll::Arms], 1.6 * covers * (1 - 0.4 * doll_.shock));
        for (size_t i = 0; i < firm.size(); ++i) m.effort[i] += (firm[i] - m.effort[i]) * hold;
        return f;
    }

    // ---------- between ragdoll and bones ----------
    // The few places that decide a whole pose, in the rider's frame.
    struct Shape {
        BonePose hips, board;  // the board turned as if its nose were at the left foot
        Quat chest, head;
        std::array<Vec3, 2> hand, elbow, knee;
        std::array<Quat, 2> upperArm, foreArm, thigh, shin;
    };
    Shape lying_;
    double late_ = 0;  // s that a guest still takes to be on their feet
    static constexpr double gather = 0.55;  // s to pull a sprawled body together

    Shape body(const board::State& s) const {
        const Quat out = facing(s).inverse();
        const auto at = [&](int part, Bone b) { return out * (doll_.at(part, bones[b].rest) - s.pos); };
        Shape b;
        b.hips = {at(Ragdoll::Hips, Pelvis), out * doll_.turn(Ragdoll::Hips)};
        b.board = {at(Ragdoll::Deck, Board), out * doll_.turn(Ragdoll::Deck)};
        b.chest = out * doll_.turn(Ragdoll::Chest);
        b.head = out * doll_.turn(Ragdoll::Skull);
        b.hand = {at(Ragdoll::ForeL, HandL), at(Ragdoll::ForeR, HandR)};
        b.elbow = {at(Ragdoll::ForeL, LowerArmL), at(Ragdoll::ForeR, LowerArmR)};
        b.knee = {at(Ragdoll::ShinL, CalfL), at(Ragdoll::ShinR, CalfR)};
        b.upperArm = {out * doll_.turn(Ragdoll::UpperL), out * doll_.turn(Ragdoll::UpperR)};
        b.foreArm = {out * doll_.turn(Ragdoll::ForeL), out * doll_.turn(Ragdoll::ForeR)};
        b.thigh = {out * doll_.turn(Ragdoll::LegL), out * doll_.turn(Ragdoll::LegR)};
        b.shin = {out * doll_.turn(Ragdoll::ShinL), out * doll_.turn(Ragdoll::ShinR)};
        return b;
    }
    Shape shapeOf(double face) const {
        Shape b;
        b.hips = pose[Pelvis];
        b.board = {pose[Board].pos, pose[Board].turn * (face < 0 ? about({0, 0, 1}, pi) : Quat{})};
        b.chest = pose[Spine3].turn;
        b.head = pose[Head].turn;
        b.hand = {pose[HandL].pos, pose[HandR].pos};
        b.elbow = {pose[LowerArmL].pos, pose[LowerArmR].pos};
        b.knee = {pose[CalfL].pos, pose[CalfR].pos};
        b.upperArm = {pose[UpperArmL].turn, pose[UpperArmR].turn};
        b.foreArm = {pose[LowerArmL].turn, pose[LowerArmR].turn};
        b.thigh = {pose[ThighL].turn, pose[ThighR].turn};
        b.shin = {pose[CalfL].turn, pose[CalfR].turn};
        return b;
    }
    // From one place of the upper arm on the chest to another the way a shoulder goes. The shortest turn can lead through
    // where no arm goes, and with the hands behind the head it may be one way round now and the other a frame later.
    static Quat mixArm(const Quat& a, const Quat& b, size_t which, double share) {
        const double side = which ? -1 : 1;
        const Vec3 rest = boneWay(which ? UpperArmR : UpperArmL);
        const Raised p = raisedOf(a, rest, side), q = raisedOf(b, rest, side);
        const double x = p.raise * std::cos(p.toward) * (1 - share) + q.raise * std::cos(q.toward) * share;
        const double y = p.raise * std::sin(p.toward) * (1 - share) + q.raise * std::sin(q.toward) * share;
        return raised({std::hypot(x, y), std::atan2(y, x), p.turn + (q.turn - p.turn) * share}, rest, side);
    }
    static Shape mix(const Shape& a, const Shape& b, double share) {
        const auto way = [&](const Vec3& p, const Vec3& q) { return p + (q - p) * share; };
        Shape m;
        m.hips = {way(a.hips.pos, b.hips.pos), between(a.hips.turn, b.hips.turn, share)};
        m.board = {way(a.board.pos, b.board.pos), between(a.board.turn, b.board.turn, share)};
        m.chest = between(a.chest, b.chest, share);
        m.head = between(a.head, b.head, share);
        for (size_t i = 0; i < 2; ++i) {
            m.hand[i] = way(a.hand[i], b.hand[i]);
            m.elbow[i] = way(a.elbow[i], b.elbow[i]);
            m.knee[i] = way(a.knee[i], b.knee[i]);
            m.upperArm[i] = m.chest * mixArm(a.chest.inverse() * a.upperArm[i], b.chest.inverse() * b.upperArm[i], i, share);
            m.foreArm[i] = m.upperArm[i] * between(a.upperArm[i].inverse() * a.foreArm[i], b.upperArm[i].inverse() * b.foreArm[i], share);  // the elbow stays one a person has
            m.thigh[i] = between(a.thigh[i], b.thigh[i], share);
            m.shin[i] = between(a.shin[i], b.shin[i], share);
        }
        return m;
    }

    // From lying as the body came to rest into the pose just solved: a little closer each frame, from
    // wherever the last one got to.
    void gatherUp(const board::State& s, double face, double time, double dt) {
        const Shape up = shapeOf(face);
        const double before = smooth((time - dt) / gather), after = smooth(time / gather);
        assemble(mix(lying_, up, clamp((after - before) / std::max(1e-6, 1 - before), 0, 1)), face, after);
        // Halfway between two poses is not always one a body can make, so the joints have a say.
        fitJoints(s, face);
        lying_ = body(s);
        assemble(mix(lying_, up, smooth((time / gather - 0.5) / 0.5)), face, after);  // all of the way by the end, so that nothing jumps
    }

    void fitJoints(const board::State& s, double face) {
        const Shape drawn = shapeOf(face);
        const Quat frame = facing(s);
        const auto world = [&](Bone b) { return BonePose{s.pos + frame * pose[size_t(b)].pos, frame * (b == Board ? drawn.board.turn : pose[size_t(b)].turn)}; };
        doll_.start(world, world, {}, {}, 1.0 / 60, 150);
        doll_.awake = false;
    }

    // Bones for a Shape, with every limb at its true length and both feet on the board. `lift` is how much
    // of the way it is raised to clear the flat snow under the ride, which is not quite the snow it lay on.
    void assemble(Shape b, double face, double lift = 0) {
        const auto ankle = [&](Bone foot) { return b.board.pos + b.board.turn * (seat(foot, 0, face).pos - bones[Board].rest); };
        const auto hip = [&](Bone leg) { return b.hips.pos + b.hips.turn * (bones[leg].rest - bones[Pelvis].rest); };
        for (int pass = 0; pass < 6; ++pass)
            for (int i = 0; i < 2; ++i) {
                const Vec3 gap = ankle(i ? FootR : FootL) - hip(i ? ThighR : ThighL);
                const double d = length(gap);
                b.board.pos = b.board.pos - unit(gap) * (d - clamp(d, 0.12, (thigh + calf) * 0.997));
            }
        put(Root, {}, {});
        put(Board, b.board.pos, b.board.turn);
        bendBoard({b.board.pos - b.board.turn * bones[Board].rest, b.board.turn}, 0, face);
        if (face < 0) turnBoardBack();
        put(Pelvis, b.hips.pos, b.hips.turn);
        const Quat third = between({}, b.hips.turn.inverse() * b.chest, 1.0 / 3);
        carry(Spine1, third);
        carry(Spine2, third);
        carry(Spine3, third);
        const Quat nod = between({}, pose[Spine3].turn.inverse() * b.head, 0.4);
        carry(Neck, nod);
        carry(Head, pose[Neck].turn.inverse() * b.head);
        const BonePose chest = pose[Spine3];
        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            const size_t at = size_t(i);
            const Bone foot = i ? FootR : FootL, leg = i ? ThighR : ThighL;
            const Bone shin = i ? CalfR : CalfL;
            // In a leg slammed straight the knee is as good as on the line from hip to ankle, and a hair behind it would draw
            // the leg folded forward. So it always stays a little on the side the thigh faces.
            const Vec3 kneeAt = b.knee[at] - hip(leg), down = unit(ankle(foot) - hip(leg)), front = b.thigh[at] * Vec3{0, 1, 0};
            const Vec3 pole = kneeAt + front * std::max(0.0, 0.02 - dot(kneeAt - down * dot(kneeAt, down), front));
            put(foot, bend(leg, shin, foot, hip(leg), ankle(foot), pole, {0, 1, 0}, Animator::thigh, calf), b.board.turn * seat(foot, 0, face).turn);
            // Turned about its own length as the body has it, which a nearly straight leg does not show.
            for (const auto& [bone, turn] : {std::pair{leg, b.thigh[at]}, std::pair{shin, b.shin[at]}})
                pose[size_t(bone)].turn = arc(turn * boneWay(bone), pose[size_t(bone)].turn * boneWay(bone)) * turn;
            const Bone collar = i ? ClavicleR : ClavicleL, upper = i ? UpperArmR : UpperArmL, lower = i ? LowerArmR : LowerArmL, hand = i ? HandR : HandL;
            const Vec3 aim = chest.turn.inverse() * (b.hand[at] - chest.pos) - Vec3{0, 0.03, 0.10};
            const double hitch = clamp((aim.z + 0.05) * 0.4, -0.05, 0.15), reach = clamp((aim.y - 0.1) * 0.3, -0.12, 0.15);
            carry(collar, about({0, 1, 0}, -which * hitch) * about({0, 0, 1}, which * reach));
            carry(upper);
            const Vec3 elbow = pose[size_t(upper)].pos + b.upperArm[at] * boneWay(upper);
            put(upper, pose[size_t(upper)].pos, b.upperArm[at]);
            put(lower, elbow, b.foreArm[at]);
            put(hand, elbow + b.foreArm[at] * boneWay(lower), b.foreArm[at] * about({1, 0, 0}, 0.12));
            easeArm(upper, which, true);
        }
        if (lift <= 0) return;
        double low = 0;
        for (int i = Pelvis; i < ScarfA1; ++i) low = std::min(low, pose[size_t(i)].pos.z - 0.05);
        for (int i = Board; i < ScarfA1; ++i) pose[size_t(i)].pos.z -= low * lift;
    }

    // Where the ragdoll came to rest, as the nearest Figure, so getting up knows which way it faces.
    Figure lying() {
        const double face = goofy ? -1 : 1;
        lying_ = shapeOf(face);
        const Quat hips = lying_.hips.turn;
        const Vec3 front = hips * Vec3{0, 1, 0}, left = hips * Vec3{1, 0, 0};
        side_ = front.z < 0 ? 1 : -1;
        Figure f = side_ > 0 ? prone() : supine();
        f.yaw = std::hypot(left.x, left.y) > 0.2 ? std::remainder(std::atan2(left.y, left.x) - (face < 0 ? pi : 0), 2 * pi) : 0;
        const Vec3 there = about({0, 0, 1}, -f.yaw - (face < 0 ? pi : 0)) * lying_.hips.pos;
        const double moved = there.y - f.hips.y;
        f.hips.x = f.board.x = there.x;
        f.hips.y += moved; f.board.y += moved;
        return f;
    }

    // ---------- solving ----------
    // The shortest turn from one direction to another.
    static Quat arc(const Vec3& a, const Vec3& b) {
        const Vec3 u = unit(a), v = unit(b), c = cross(u, v);
        const double w = 1 + dot(u, v), size = std::sqrt(dot(c, c) + w * w);
        return size < 1e-6 ? Quat{} : Quat{c.x / size, c.y / size, c.z / size, w / size};
    }
    // The turn that carries one pair of directions onto another.
    static Quat turnBetween(const Vec3& fromDir, const Vec3& fromPole, const Vec3& toDir, const Vec3& toPole) {
        const auto frame = [](const Vec3& dir, const Vec3& pole) {
            const Vec3 z = unit(dir), x = unit(pole - z * dot(pole, z));
            return axes(x, cross(z, x), z);
        };
        return frame(toDir, toPole) * frame(fromDir, fromPole).inverse();
    }

    static Quat tilt(double forward, double side, double turn) {
        return about({1, 0, 0}, -forward) * about({0, 1, 0}, side) * about({0, 0, 1}, -turn);
    }

    void put(Bone b, const Vec3& pos, const Quat& turn) { pose[size_t(b)] = {pos, rider::unit(turn)}; }  // from one frame to the next, rounding would add up
    // Carried along by its parent, with an extra turn of its own.
    void carry(Bone b, const Quat& extra = {}) {
        const BonePose& p = pose[size_t(bones[b].parent)];
        put(b, p.pos + p.turn * (bones[b].rest - bones[bones[b].parent].rest), p.turn * extra);
    }

    // Both ends turn about the middle, each its own way. The model shares itself out between the three
    // bones in proportion to how far along it is, which makes that an even curve.
    double bentUp(double way, double even, double face) const {
        const double up = even + (way * face > 0 ? flex_.nose : flex_.tail);
        return stoodUp() ? boardContact * std::tan(std::min(1.0, std::atan(up / boardContact) + (reared_ * way * face < 0 ? flex_.stood : flex_.spread))) : up;
    }
    bool stoodUp() const { return flex_.stood > 0 && reared_ != 0; }
    // A place on the board as the model bends it, out from the middle and up, for an end turned up by `bent`.
    static Vec3 curve(double u, double bent) {
        const double share = std::min(1.0, u / boardContact);
        return {u * (1 - share * (1 - std::cos(bent))), 0, share * u * std::sin(bent)};
    }
    void bendBoard(const BonePose& deck, double even, double face) {
        const Vec3 middle = deck.pos + deck.turn * bones[Board].rest;
        for (Bone end : {BoardNose, BoardTail}) {
            const double way = end == BoardNose ? 1 : -1, along = board::Boards::size(board_, way * face > 0 ? 1 : -1).along;
            const Quat bent = about({0, 1, 0}, -way * std::atan(bentUp(way, even, face) / boardContact)) * about({1, 0, 0}, -way * flex_.twist);
            const Vec3 out = bones[end].rest - bones[Board].rest;
            put(end, middle + deck.turn * (bent * Vec3{out.x * along, out.y, out.z}), deck.turn * bent);
        }
    }
    // A goofy rider's figure is turned round, but the board under it is not.
    void turnBoardBack() {
        const Quat back = about({0, 0, 1}, pi);
        for (Bone b : {Board, BoardNose, BoardTail}) pose[size_t(b)].turn = pose[size_t(b)].turn * back;
        std::swap(pose[BoardNose], pose[BoardTail]);
    }
    // Where a boot sits on the bent and twisted deck, in the deck's own axes.
    BonePose seat(Bone foot, double even, double face) const {
        const Vec3 rest = bones[foot].rest;
        const double way = rest.x > 0 ? 1 : -1, along = std::fabs(rest.x) / boardContact, up = bentUp(way, even, face);
        if (stoodUp()) {  // bent far, the deck is drawn in toward the middle as well
            const double bent = std::atan(up / boardContact), u = std::fabs(rest.x);
            const Vec3 at = curve(u, bent);
            const Quat turn = about({0, 1, 0}, -way * std::atan2(2 * along * std::sin(bent), 1 - 2 * along * (1 - std::cos(bent)))) * about({1, 0, 0}, -way * flex_.twist * along);
            return {Vec3{way * at.x, 0, at.z} + turn * Vec3{0, rest.y, rest.z}, turn};
        }
        const Quat turn = about({0, 1, 0}, -way * std::atan(2 * up * along / boardContact)) * about({1, 0, 0}, -way * flex_.twist * along);
        return {Vec3{rest.x, 0, up * along * along} + turn * Vec3{0, rest.y, rest.z}, turn};
    }

    // Two bones from `from` to `to`, bent toward `pole`. Returns where the end really got to.
    Vec3 bend(Bone upper, Bone lower, Bone end, const Vec3& from, Vec3 to, const Vec3& pole, const Vec3& restPole, double a, double b) {
        const Vec3 way = unit(to - from);
        // Folded as far as it goes, a limb still has some length.
        const double most = ranges[upper == ThighL || upper == ThighR ? KneeBend : ElbowBend].most * degree;
        const double d = clamp(length(to - from), std::sqrt(a * a + b * b + 2 * a * b * std::cos(most)), (a + b) * 0.998);
        to = from + way * d;
        const Vec3 out = unit(pole - way * dot(pole, way));
        const double x = (a * a - b * b + d * d) / (2 * d);
        const Vec3 joint = from + way * x + out * std::sqrt(std::max(0.0, a * a - x * x));
        put(upper, from, turnBetween(bones[lower].rest - bones[upper].rest, restPole, joint - from, out));
        put(lower, joint, turnBetween(bones[end].rest - bones[lower].rest, restPole, to - joint, out));
        return to;
    }

    void solve(Figure f, double face) {
        Quat boardTurn = tilt(f.boardForward, f.boardSide, f.boardTurn);
        Quat hipsTurn = tilt(f.hipsForward, f.hipsSide, f.hipsTurn);
        // Pressed on one end, the board rolls onto the curve that end is bent into.
        const double rock = flex_.rock * face * (1 - rolled_);
        if (std::fabs(rock) > 1e-4) {
            const double bow = std::max(0.02, bentUp(rock > 0 ? 1 : -1, f.flex, face) - boardCamber);
            f.board = f.board + boardTurn * Vec3{0, 0, std::min(rock * rock * boardContact * boardContact / (4 * bow), std::fabs(rock) * boardContact / 2)};
            boardTurn = boardTurn * about({0, 1, 0}, rock);
        }
        // Pressed down, it is the middle that goes to the snow, not the ends that come up.
        f.board = f.board - boardTurn * Vec3{0, 0, clamp(f.flex, 0, boardCamber)};
        // Boots that are free stand elsewhere: both in a held pose, or the one that pushes.
        std::array<Vec3, 2> stepped{};
        std::array<double, 2> toed{}, heeled{};
        if (keeps_ && afoot) stepped = struck_.feet, toed = struck_.toes, heeled = struck_.heels;
        else if (onSkis_ > 0.001) { double out, in; wedge(out, in); stepped = {Vec3{out, 0, 0}, Vec3{-out, 0, 0}}; toed = {-in, in}; }
        else if (step_.out > 0) stepped[step_.foot] = step_.off, toed[step_.foot] = step_.toes;
        const auto ankle = [&](Bone foot) { return f.board + boardTurn * seat(foot, f.flex, face).pos + stepped[foot == FootR]; };
        const auto hip = [&](Bone leg) { return f.hips + hipsTurn * (bones[leg].rest - bones[Pelvis].rest); };

        // Lying on the snow, nothing may sink into it.
        const auto liftBoard = [&] {
            double low = 0;
            for (double way : {-1.0, 1.0}) for (double y : {-0.13, 0.13})
                for (const Vec3& p : {Vec3{boardContact * way, y, 0}, Vec3{0.76 * way, y * 0.6, 0.08}}) low = std::min(low, (f.board + boardTurn * p).z);
            f.board.z -= low;
        };
        if (grounded_) { f.hips.z = std::max(f.hips.z, 0.13); liftBoard(); }
        // Legs only reach so far. Riding, the hips come to the board; falling, the board comes along.
        for (int pass = 0; pass < 8; ++pass) {
            for (int i = 0; i < 2; ++i) {
                const Vec3 gap = ankle(i ? FootR : FootL) - hip(i ? ThighR : ThighL);
                const double d = length(gap), fit = clamp(d, 0.30, (thigh + calf) * 0.985);
                const Vec3 move = unit(gap) * (d - fit);
                if (grounded_) f.board = f.board - move; else f.hips = f.hips + move;
            }
            if (grounded_) liftBoard();
        }

        std::array<Vec3, 2> knees;
        for (size_t i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            knees[i] = boardTurn * Vec3{which * f.knees, 1, 0.25} + hipsTurn * Vec3{which * f.knees * 0.5, 0.6, 0};
            if (toed[i] == 0) continue;
            const Quat round = about({0, 0, 1}, -toed[i]);  // the hips have turned with a foot that pushes, and not with those of a held pose
            knees[i] = step_.out > 0 ? round * (boardTurn * Vec3{which * 0.35, 1, 0.25}) + hipsTurn * Vec3{0, 0.6, 0} : round * knees[i];
        }
        // On one's knees the boot lies back further than an ankle in it would go, and the leg takes no notice of that.
        static constexpr double boots = 1.35;
        const auto boot = [&](Bone foot, double most) {
            const size_t at = foot == FootR;
            const Quat up = step_.out > 0 && at == step_.foot ? about({1, 0, 0}, -step_.heel) : heeled[at] != 0 ? about({1, 0, 0}, -std::min(heeled[at], most)) : Quat{};
            return BonePose{ankle(foot), about({0, 0, 1}, -toed[at]) * boardTurn * seat(foot, f.flex, face).turn * up};
        };
        std::array<BonePose, 2> feet = {{boot(FootL, boots), boot(FootR, boots)}};
        // Starting from most of the last frame's answer keeps it from changing its mind between two ways out.
        const Vec3 asked = f.hips;
        const Quat askedTurn = hipsTurn;
        if (grounded_) eased_ = {};
        const bool stepping = step_.out > 0 || step_.stance > 0;  // with a leg in the air there are many ways out, so it looks for the nearest and goes there in its own time
        if (!stepping) {
            f.hips = f.hips + eased_.pos * 0.85;
            hipsTurn = between({}, eased_.turn, 0.85) * hipsTurn;
        }
        easeLegs(f.hips, hipsTurn, feet, knees);
        if (stepping) {
            const double soon = 0.5 * handsShare_;
            f.hips = asked + eased_.pos + (cap(f.hips - asked, 0.12) - eased_.pos) * soon;
            hipsTurn = between(eased_.turn, spun(cap(spin(hipsTurn * askedTurn.inverse()), 0.35)), soon) * askedTurn;
            for (int pass = 0; pass < 6; ++pass) for (size_t i : {step_.foot, 1 - step_.foot}) {
                const Vec3 gap = feet[i].pos - hip(i ? ThighR : ThighL);
                const double d = length(gap);
                f.hips = f.hips + unit(gap) * (d - clamp(d, 0.30, (thigh + calf) * 0.985));
            }
        }
        eased_ = {f.hips - asked, hipsTurn * askedTurn.inverse()};
        feet = {{boot(FootL, pi), boot(FootR, pi)}};

        put(Root, {}, {});
        put(Board, f.board + boardTurn * bones[Board].rest, boardTurn);
        bendBoard({f.board, boardTurn}, f.flex, face);
        put(Pelvis, f.hips, hipsTurn);

        const Trunk back = leaningOf(eased(Joints::Back, tilt(f.chestForward, f.chestSide, f.chestTurn), 1));
        const Trunk neck = leaningOf(eased(Joints::Neck, tilt(f.headForward, f.headSide, f.headTurn), 1));
        const Quat third = tilt(back.bend / 3, back.side / 3, back.turn / 3);
        carry(Spine1, third);
        carry(Spine2, third);
        carry(Spine3, third);
        carry(Neck, tilt(neck.bend * 0.4, neck.side * 0.4, neck.turn * 0.35));
        carry(Head, tilt(neck.bend * 0.6, neck.side * 0.6, neck.turn * 0.65));
        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            // Legs.
            const Bone foot = i ? FootR : FootL, leg = i ? ThighR : ThighL;
            const Vec3 ankleAt = bend(leg, i ? CalfR : CalfL, foot, hip(leg), feet[size_t(i)].pos, knees[size_t(i)], {0, 1, 0}, thigh, calf);
            put(foot, ankleAt, feet[size_t(i)].turn);

            // Arms. The shoulder rises and reaches a little with the hand.
            const Bone collar = i ? ClavicleR : ClavicleL, upper = i ? UpperArmR : UpperArmL, lower = i ? LowerArmR : LowerArmL, hand = i ? HandR : HandL;
            const Vec3 aim = i ? f.right : f.left;
            const double lift = clamp((aim.z + 0.05) * 0.9, -0.05, 0.4), reach = clamp((aim.y - 0.1) * 0.6, -0.25, 0.3);
            carry(collar, about({0, 1, 0}, -which * lift) * about({0, 0, 1}, which * reach));
            carry(upper);
            const BonePose chest = pose[Spine3];
            const Vec3 middle = chest.pos + chest.turn * Vec3{0, 0.03, 0.10};
            Vec3 target = middle + chest.turn * aim;
            const double floor = grounded_ ? 0.05 : 0.06;
            target.z = std::max(target.z, floor);
            const Vec3 from = pose[size_t(upper)].pos;
            const auto offThighs = [&](Vec3 at) {
                for (int k = 0; k < 4; ++k) at = clearOf(at, pose[size_t(k % 2 ? ThighR : ThighL)].pos, pose[size_t(k % 2 ? CalfR : CalfL)].pos, 0.15, from);
                return at;
            };
            target = offThighs(target);
            // Over a few frames, so that a hand swinging fast past a thigh goes round it and does not jump.
            Vec3& aside = aside_[size_t(i)];
            const Vec3 needed = target - (middle + chest.turn * aim);
            aside = grounded_ && up_ != Up::Crawling ? needed : aside + (needed - aside) * handsShare_;
            target = offThighs(middle + chest.turn * aim + aside);
            const double drags = trail_[size_t(i)], grabs = grab_[size_t(i)];
            if (drags > 0.001) {  // onto the snow beside the board, trailing a little
                const Vec3 snow{from.x + 0.06 * which - 0.10 * leads_, from.y + 0.16 * leans_, 0.10};
                short_ = length(snow - from) - 0.93 * (upperArm + foreArm);
                target = target + (snow - target) * smooth(drags);
            }
            if (grabs > 0.001) {
                const Vec3 rim = f.board + boardTurn * Vec3{which * 0.09, which * leads_ > 0 ? -0.14 : 0.14, 0.0};
                target = target + (rim - target) * smooth(grabs);
            }
            if (step_.reach > 0.001 && size_t(i) == step_.foot) {
                const Vec3 strap = f.board + boardTurn * (seat(i ? FootR : FootL, f.flex, face).pos + Vec3{0.05 * which, 0.09, 0.05 + 0.03 * std::sin(20 * step_.out)});
                target = target + (strap - target) * smooth(step_.reach);
            }
            if (grip.share > 0.001) target = target + (holds_[size_t(i)] - target) * grip.share;
            const double offers = i ? smooth(offer.share) : 0, takes = i ? smooth(offer.takes) : 0;
            if (offers > 0.001) {
                const Vec3 ahead = unit(Vec3{(chest.turn * Vec3{0, 1, 0}).x, (chest.turn * Vec3{0, 1, 0}).y, 0});
                const Vec3 pocket = middle + chest.turn * Vec3{0.0, 0.125 + 0.012 * std::sin(clock_ * 9), -0.05 + 0.016 * std::sin(clock_ * 7)}, straight = from + unit(ahead + Vec3{0, 0, -0.06}) * (0.99 * (upperArm + foreArm));
                const double t = smooth(offer.out);
                target = target + (pocket + (straight - pocket) * t + ahead * (0.10 * std::sin(pi * t)) - target) * offers;
            }
            Vec3 elbowWay = chest.turn * elbowFor(chest.turn.inverse() * (target - from), {which * 0.55, -0.65 + 0.55 * whip_, -0.45 - 0.35 * whip_ + 0.5 * clamp(aim.z, 0, 0.5)}, which) * (1 - elbowsIn_) + chest.turn * Vec3{which * 0.10, 1, 0.25} * (2 * elbowsIn_);  // below the arms as they whip round, not up behind the back
            if (offers > 0.001) {  // the forearm lies across the chest with the fingers in the pocket
                const double in = offers * (1 - smooth(offer.out));
                elbowWay = unit(elbowWay) * (1 - in) + chest.turn * unit({-1, 0.25, -0.55}) * in;
            }
            if (grip.share > 0.001) elbowWay = unit(elbowWay) * (1 - grip.share) + chest.turn * unit({which * 1.0, -0.2, -0.5}) * grip.share;  // out to the side, so it never flips while the hand is held
            const auto arm = [&] {
                const Vec3 wrist = bend(upper, lower, hand, from, target, elbowWay, {0, -1, 0}, upperArm, foreArm);
                put(hand, wrist, pose[size_t(lower)].turn * about({1, 0, 0}, 0.12));
                easeArm(upper, which);
                // An elbow under the snow is swung up out of it.
                if (pose[size_t(lower)].pos.z < 0.05) {
                    bend(upper, lower, hand, from, wrist, elbowWay + Vec3{0, 0, 3}, {0, -1, 0}, upperArm, foreArm);
                    pose[size_t(hand)].turn = pose[size_t(lower)].turn * about({1, 0, 0}, 0.12);
                    easeArm(upper, which);
                }
                if (offers > 0.001 || takes > 0.001) {  // the palm turns down over what it takes, and then up under it, two thirds of it in the forearm as in a real arm
                    const Vec3 along = unit(pose[size_t(hand)].turn * (bones[hand].rest - bones[lower].rest)), flat = pose[size_t(hand)].turn * inside;
                    const Vec3 to = unit(Vec3{0, 0, 1} - along * along.z), is = unit(flat - along * dot(flat, along)), side = cross(is, to);
                    const double up = std::atan2(dot(side, along), dot(is, to)), down = up > 0 ? up - pi : up + pi, share = smooth(offer.up) * offers;
                    const double turn = up * share + down * takes * (1 - share);
                    pose[size_t(lower)].turn = about(along, turn * 0.67) * pose[size_t(lower)].turn;
                    pose[size_t(hand)].turn = about(along, turn) * pose[size_t(hand)].turn;
                }
            };
            arm();
            if (takes > 0.001) {  // the wrist goes wherever it has to for the palm to be on it
                const Vec3 goal = palm() + (taken_ - palm()) * (takes * (1 - offers));
                for (int k = 0; k < 6; ++k) { target = target + (goal - palm()); arm(); }
            }
        }

        if (grounded_) {  // rest the trunk and head on the snow rather than in it
            const Vec3 crown = pose[Head].pos + pose[Head].turn * Vec3{0, 0.02, 0.12};
            const double low = std::min({0.0, crown.z - 0.13, pose[Spine3].pos.z - 0.12, pose[CalfL].pos.z - 0.06, pose[CalfR].pos.z - 0.06});
            for (int b = Pelvis; b < ScarfA1; ++b) if (b != FootL && b != FootR) pose[size_t(b)].pos.z -= low;
            if (low < -1e-3) refit(knees);
        }

        const Quat round = about({0, 0, 1}, f.yaw + (face < 0 ? pi : 0));
        for (int b = Board; b < ScarfA1; ++b) put(Bone(b), round * pose[size_t(b)].pos, round * pose[size_t(b)].turn);
        if (step_.out > 0) {
            const BonePose there = seat(step_.foot ? FootR : FootL, f.flex, face);
            empty_ = {round * (f.board + boardTurn * there.pos), round * boardTurn * there.turn};
        }
        if (face < 0) turnBoardBack();
    }

    // The bindings go with the boots, except the one that is empty.
    void bindings() {
        for (size_t i = 0; i < 2; ++i) {
            const BonePose& at = step_.out > 0 && step_.foot == i ? empty_ : pose[i ? FootR : FootL];
            put(i ? BindingR : BindingL, at.pos, at.turn);
        }
    }

    // After the body is lifted, the legs are bent again to meet the board.
    void refit(const std::array<Vec3, 2>& knees) {
        for (int i = 0; i < 2; ++i) {
            const Bone leg = i ? ThighR : ThighL, foot = i ? FootR : FootL;
            pose[size_t(foot)].pos = bend(leg, i ? CalfR : CalfL, foot, pose[size_t(leg)].pos, pose[size_t(foot)].pos, knees[size_t(i)], {0, 1, 0}, thigh, calf);
        }
    }

    // ---------- keeping to what joints can do ----------
    // The feet are bolted down, so where a hip or an ankle would go too far it is the hips that move
    // and turn, and the knees that point another way, until every joint has enough room.
    void easeLegs(Vec3& hips, Quat& hipsTurn, const std::array<BonePose, 2>& feet, std::array<Vec3, 2>& knees) {
        struct Room { double least, most; };
        std::array<std::array<Room, 6>, 2> room{};
        for (int pass = 0; pass < 20; ++pass) {
            Vec3 move;
            Quat turned;
            bool easy = true;
            for (size_t i = 0; i < 2; ++i) {
                const double side = i ? -1 : 1;
                const Bone leg = i ? ThighR : ThighL, shin = i ? CalfR : CalfL, foot = i ? FootR : FootL;
                const Vec3 from = hips + hipsTurn * (bones[leg].rest - bones[Pelvis].rest);
                bend(leg, shin, foot, from, feet[i].pos, knees[i], {0, 1, 0}, thigh, calf);
                const Quat upper = pose[size_t(leg)].turn;
                const Swing h = swingOf(hipsTurn.inverse() * upper, boneWay(leg), side);
                const Ankle a = ankleOf(pose[size_t(shin)].turn.inverse() * feet[i].turn, shin, side);
                const double angle[6] = {h.bend, h.out, h.turn, a.bend, a.roll, a.turn};
                static constexpr Motion of[6] = {HipBend, HipOut, HipTurn, AnkleBend, AnkleRoll, AnkleTurn};
                double to[6];
                for (size_t k = 0; k < 6; ++k) {
                    const double least = ranges[of[k]].least * degree, most = ranges[of[k]].most * degree;
                    if (pass == 0) {  // how much of its range each may use, more the harder it is asked
                        const double soft = within(angle[k], least, most);
                        room[i][k] = {std::min(soft, 0.8 * least), std::max(soft, 0.8 * most)};
                    }
                    to[k] = stopped(angle[k], room[i][k].least, room[i][k].most);
                    if (std::fabs(to[k] - angle[k]) > 1e-3) easy = false;
                }
                // The hip: tip the pelvis after the thigh.
                const Quat wanted = upper * swung({to[0], to[1], (h.turn + to[2]) / 2}, boneWay(leg), side).inverse();
                turned = between({}, wanted * hipsTurn.inverse(), 0.5) * turned;
                // The ankle: stand the shin up, and bring the hip along.
                const Vec3 stand = about({0, 0, 1}, -side * toesOut) * (standing(to[3], to[4], side) * Vec3{0, 0, 1});
                const Vec3 knee = pose[size_t(shin)].pos, better = feet[i].pos + feet[i].turn * stand * calf;
                move = move + (better - knee) * 0.7;
                // Turning, at the hip or the shin: swing the knee round.
                const Vec3 way = unit(feet[i].pos - from);
                const double swing = side * ((to[2] - h.turn) - (to[5] - a.turn)) * 0.5;
                knees[i] = about(way, swing) * unit(knees[i] + (better - knee) * 2);
            }
            if (easy) break;
            hips = hips + move * 0.5;
            hipsTurn = turned * hipsTurn;
            for (int k = 0; k < 2; ++k) for (size_t i = 0; i < 2; ++i) {  // legs only reach so far
                const Vec3 gap = feet[i].pos - hips - hipsTurn * (bones[i ? ThighR : ThighL].rest - bones[Pelvis].rest);
                const double d = length(gap);
                hips = hips + unit(gap) * (d - clamp(d, 0.30, (thigh + calf) * 0.985));
            }
        }
    }

    // A hand rests on a thigh, not in it. The arm comes from the shoulder, so a hand asked for inside or
    // under the thigh lies on that side, and slides off it instead of flipping from one side to the other.
    static Vec3 clearOf(const Vec3& hand, const Vec3& hip, const Vec3& knee, double room, const Vec3& shoulder) {
        const Vec3 along = knee - hip, near = hip + along * clamp(dot(hand - hip, along) / dot(along, along), 0, 1);
        const Vec3 side = shoulder - near, over = unit(side - along * (dot(side, along) / dot(along, along)));
        Vec3 off = hand - near;
        const double high = dot(off, over), aside = length(off - over * high), top = std::sqrt(std::max(0.0, room * room - aside * aside));
        if (high < top) off = off + over * ((top - high) * smooth((room + 0.10 - aside) / 0.10));
        return near + (length(off) < room ? unit(off) * room : off);
    }

    // Which way an elbow points with the hand at `reach` from the shoulder, in the chest's axes. As
    // `liked`, unless a shoulder can't turn that far: reaching behind, it swings round to where it can.
    static Vec3 elbowFor(const Vec3& reach, const Vec3& liked, double side) {
        const Vec3 way = unit(reach), like = unit(liked - way * dot(liked, way));
        const Vec3 plain = raisedTo(std::acos(clamp(-way.z, -1, 1)), std::atan2(way.y, way.x * side), side) * Vec3{0, -1, 0};
        return like + plain * (2 * smooth((0.2 - dot(like, plain)) / 1.2));
    }

    // An arm asked to go further than a shoulder lets it stops short, and the hand with it.
    void easeArm(Bone upper, double side, bool only = false) {
        const Bone lower = Bone(upper + 1), hand = Bone(upper + 2);
        const Quat chest = pose[Spine3].turn, was = pose[size_t(upper)].turn;
        const Quat turn = chest.inverse() * was, now = chest * (only ? stopped(Joints::Arm, turn, side) : eased(Joints::Arm, turn, side)), by = now * was.inverse();
        const Vec3 from = pose[size_t(upper)].pos;
        for (Bone b : {upper, lower, hand}) put(b, from + by * (pose[size_t(b)].pos - from), by * pose[size_t(b)].turn);
    }

    // ---------- scarf ----------
    // Two tails of points in the world, so speed, turns and falls trail them by themselves.
    void hangScarf(const board::State& s, const board::Course* course, double dt) {
        // Square to each other, or the knot would come out beside the neck: somebody who waits on a slope may point a little into it.
        const Vec3 fwd = s.heading, right = unit(cross(s.up, fwd)), up = cross(fwd, right);
        const auto out = [&](const Vec3& p) { return s.pos + fwd * p.x + right * p.y + up * p.z; };
        const auto in = [&](const Vec3& v) { return Vec3{dot(v, fwd), dot(v, right), dot(v, up)}; };
        const BonePose chest = pose[Spine3], neck = pose[Neck];
        for (int tail = 0; tail < 2; ++tail) {
            const Bone first = tail ? ScarfB1 : ScarfA1;
            const double piece = tail ? 0.11 : 0.13;
            Vec3* p = scarf_[tail];
            Vec3* v = scarfSpeed_[tail];
            const Vec3 knot = out(chest.pos + chest.turn * (bones[first].rest - bones[Spine3].rest));
            if (!hung_ || length(p[0] - knot) > 1.5) {
                const Vec3 hang = out(chest.pos + chest.turn * (bones[first].rest - bones[Spine3].rest + Vec3{0, -0.04, -0.12})) - knot;
                for (int i = 0; i < scarfPoints; ++i) { p[i] = knot + unit(hang) * (piece * i); v[i] = {}; }
            }
            // The snow, rock or box under each piece, above or below the snow under the board. A trunk is not under it.
            const bool tipped = up.z < 0.3;  // over in a flip, up from the board is down into the snow
            Vec3 facing[scarfPoints];  // the way out of it
            double floor[scarfPoints];
            for (int i = 0; i < scarfPoints; ++i) {
                facing[i] = tipped ? Vec3{0, 0, 1} : up;
                floor[i] = tipped ? -1e3 : sunk;
                if (!course) continue;
                if (course->spatial()) {  // the snow there may face another way than the snow under the board
                    const board::Ground g = course->under(p[i]);
                    facing[i] = g.normal;
                    floor[i] = dot(g.point - s.pos, g.normal) + sunk;
                    continue;
                }
                const double z = course->height(p[i].x, p[i].y), hill = course->hill(p[i].x, p[i].y);
                floor[i] = dot(Vec3{p[i].x, p[i].y, z > hill + 2 ? hill : z} - s.pos, facing[i]) + sunk;
            }
            const int steps = 1 + int(dt * 240);
            const double h = std::max(1e-5, dt / steps);  // never nothing, also when no time has passed
            const Vec3 last = p[0];
            const double speed = length(s.vel);
            const double gust = 1 + 0.3 * std::sin(clock_ * 1.7) + 0.25 * std::sin(clock_ * 4.1 + 2);
            const Vec3 breeze = Vec3{0.5, 0.9, 0} * (gust * std::sin(clock_ * 0.6 + 1)) + wind * (1.6 * gust), pulled = cap((knot - last) * (1 / std::max(dt, 1e-3)), 30);
            for (int k = 1; k <= steps; ++k) {
                Vec3 before[scarfPoints];
                for (int i = 0; i < scarfPoints; ++i) before[i] = p[i];
                p[0] = last + (knot - last) * (double(k) / steps);
                const double at = clock_ - dt + h * k;
                for (int i = 1; i < scarfPoints; ++i) {
                    // The wind of the ride pulls with the square of the speed: slow, the cloth hangs and sways, at 30 km/h
                    // it trails, and flat out it stands straight back and snaps. Waves run along it, and gusts come and go.
                    const double wave = at * (7 + 1.3 * speed) - i * 1.1 + tail * 1.9;
                    const double strength = gust * (0.9 * speed + 0.13 * speed * speed) + 1.6 * length(wind);
                    const Vec3 ripple = right * (std::sin(wave) * strength) + up * (std::sin(wave * 0.7 + 1) * 0.8 * strength);
                    const Vec3 air = breeze - v[i];
                    v[i] = v[i] + (Vec3{0, 0, -6.0} + ripple + air * (0.4 + 0.3 * speed + 0.25 * length(wind)) + (pulled - v[i]) * 1.6) * h;
                    p[i] = p[i] + v[i] * h;
                }
                const Vec3 low = out(pose[Pelvis].pos), high = out(neck.pos);
                const std::array<std::array<Vec3, 2>, 4> arms = {{{out(pose[UpperArmL].pos), out(pose[LowerArmL].pos)}, {out(pose[LowerArmL].pos), out(pose[HandL].pos)},
                                                                  {out(pose[UpperArmR].pos), out(pose[LowerArmR].pos)}, {out(pose[LowerArmR].pos), out(pose[HandR].pos)}}};
                for (int pass = 0; pass < 4; ++pass)
                    for (int i = 1; i < scarfPoints; ++i) {
                        const Vec3 gap = p[i] - p[i - 1];
                        const Vec3 fix = unit(gap) * (length(gap) - piece);
                        if (i == 1) p[i] = p[i] - fix; else { p[i] = p[i] - fix * 0.6; p[i - 1] = p[i - 1] + fix * 0.4; }
                        // Outside the back, and above the snow.
                        const Vec3 spine = high - low;
                        const Vec3 near = low + spine * clamp(dot(p[i] - low, spine) / dot(spine, spine), 0, 1);
                        const double away = length(p[i] - near), keep = 0.19 - 0.06 * sit_;
                        if (away < keep) p[i] = near + unit(p[i] - near) * keep;
                        const Vec3 skull = out(pose[Head].pos + pose[Head].turn * Vec3{0, 0, 0.12});
                        if (length(p[i] - skull) < 0.17) p[i] = skull + unit(p[i] - skull) * 0.17;
                        if (i > 1) for (const auto& arm : arms) {  // the knot itself lies on the shoulders
                            const Vec3 bone = arm[1] - arm[0], off = p[i] - arm[0] - bone * clamp(dot(p[i] - arm[0], bone) / dot(bone, bone), 0, 1);
                            const double from = length(off);
                            if (from < 0.085) p[i] = p[i] + unit(off) * ((0.085 - from) * 0.5);
                        }
                        if (sit_ > 0.5 && dot(p[i] - s.pos, up) < 1.25) {  // in front of the back of the chair, or over it
                            const Vec3 toes = right * (goofy ? -1 : 1);
                            p[i] = p[i] + toes * std::max(0.0, -0.60 - dot(p[i] - s.pos, toes));
                        }
                        const double height = dot(p[i] - s.pos, facing[i]);
                        if (height < floor[i] + 0.03) p[i] = p[i] + facing[i] * (floor[i] + 0.03 - height);
                    }
                // Cloth let go from under a rolling body slides out. It does not crack like a whip.
                const Vec3 carried = p[0] - before[0];
                for (int i = 1; i < scarfPoints; ++i) {
                    p[i] = before[i] + carried + cap(p[i] - before[i] - carried, (7 + std::min(4.0, 0.3 * speed)) * h);
                    v[i] = (p[i] - before[i]) * (1 / h);
                }
            }
            for (int i = 0; i + 1 < scarfPoints; ++i) {
                const Vec3 way = unit(in(p[i + 1] - p[i]));
                Vec3 wide = i ? pose[size_t(first + i - 1)].turn * Vec3{1, 0, 0} : chest.turn * Vec3{1, 0, 0};
                if (length(cross(wide, way)) < 0.1) wide = chest.turn * Vec3{0, 0, 1};
                put(Bone(first + i), in(p[i] - s.pos), turnBetween({0, -1, 0}, {1, 0, 0}, way, wide));
            }
        }
        hung_ = true;
    }
};

}  // namespace rider
