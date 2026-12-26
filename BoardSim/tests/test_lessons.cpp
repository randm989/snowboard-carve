// Rides every lesson with simulated players. Each sees the ride 0.15 s late, and works either a
// controller that moves smoothly or keys that are tapped, so a lesson that passes here can be ridden.
#include "../core/Lessons.h"
#include "../core/RiderPose.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <vector>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool good_ = (c); if (!good_) ++failed; std::printf("%s  ", good_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// The ride toward one side of the board: +1 is the right-hand edge.
struct Look {
    double edge, lean, balanced, angle, turning, speed;  // angle: 0 downhill, pi/2 across with this side uphill
};
static Look look(const State& s, double side) {
    return {s.edge * side, s.lean * side, s.balancedLean * side, std::atan2(side * s.heading.y, s.heading.x), s.yawRate / ridePace * side, length(s.vel) / ridePace};
}
// What the player is trying for, toward `side`. Edge is a trigger amount, lean a body angle over full lean.
struct Want { double side = 1, edge = 0, lean = 0, twist = 0, fore = 0; bool up = false, jump = false; double foot = 0; };
using Pilot = std::function<Want(const State&, const LessonView&, double heel, double t)>;

static double cap(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
struct Hands {
    bool keys; std::mt19937 rng; double shaky;
    double v[5] = {}, wait[5] = {}, wobble[5] = {};
    double move(int i, double want, double dt) {
        std::normal_distribution<double> n;
        wobble[i] += -wobble[i] * dt / 0.4 + shaky * std::sqrt(2 * dt / 0.4) * n(rng);
        want = std::max(-1.0, std::min(1.0, want + (std::fabs(want) > 0.02 ? wobble[i] : 0)));
        if (!keys) { v[i] += std::max(-4 * dt, std::min(4 * dt, want - v[i])); return v[i]; }
        // Keys: 0.1 a tap, held to climb, easing away once released. Twist lets go quickly.
        wait[i] -= dt;
        const double e = want - v[i], toward = want < 0 ? -1 : 1;
        if (e * toward > (i == 2 || i == 4 ? std::fabs(want) > 0.9 ? 0 : 0.1 : 0.3)) { v[i] = std::max(-1.0, std::min(1.0, v[i] + toward * (v[i] * toward < 0 ? 10 : 2) * dt)); return v[i]; }
        const int d = e * toward > 0.05 ? int(toward) : e * toward < -0.09 ? -int(toward) : 0;
        if (d && wait[i] <= 0) { v[i] = std::max(-1.0, std::min(1.0, v[i] + d * 0.1)); wait[i] = 0.14; }
        else v[i] *= std::exp(-(i == 2 || i == 4 ? 10 : 1.2) * dt);
        return v[i];
    }
};
static int lines = 0, flashes = 0;  // advice shown, and gone before it could be read
struct Result { LessonView view; State s; double t; std::string result, tip, said; };

static Result attempt(int id, const Pilot& pilot, bool goofy = false, bool keys = false, unsigned seed = 1, double shaky = 0.02, double patience = 90, Device device = Device::Keyboard, bool stumble = false) {
    Lessons lessons; lessons.goofy = goofy; lessons.device = device; lessons.choose(id);
    const LessonStart at = lessons.start();
    const Course course(at.course, at.steepness);
    const Ground g = course.sample(at.x, at.y);
    BoardSim b; b.reset(g.point, onPlane(at.heading, g.normal), at.speed);
    Hands hands{keys, std::mt19937(seed), shaky};
    State seen[19]; for (auto& s : seen) s = b.s;
    rider::Animator figure(goofy); int lying = 0;
    Result r;
    const double heel = goofy ? 1 : -1;
    int i = 0, since = 0; std::string shown;
    if (stumble) {  // rides two seconds, falls, really gets up and stands there for six
        for (int n = 0; n < 240; ++n) { b.step({}, course.sample(b.s.pos.x, b.s.pos.y), course, 1.0 / 120); lessons.update(b.s, 1.0 / 120); }
        rider::Animator body(goofy);
        int lay = 0;
        for (int n = 0; n < 3600 && (lay == 0 || b.s.fall != Fall::None); ++n) {
            b.step(lay ? Input{} : Input{1, 0, 0, 0, 0}, course.sample(b.s.pos.x, b.s.pos.y), course, 1.0 / 120);
            if (b.s.fall != Fall::None && ++lay == 90) b.s.rising = true;
            lessons.update(b.s, 1.0 / 120);
            body.update(b.s, {}, b.tune, 1.0 / 120, false, &course); body.holdBack(b.s, 1.0 / 120);
        }
        for (int n = 0; n < 720; ++n) { b.step({}, course.sample(b.s.pos.x, b.s.pos.y), course, 1.0 / 120); lessons.update(b.s, 1.0 / 120); }
        // Off again: a light uphill edge, and the nose brought round.
        for (int n = 0; n < 2400 && (length(b.s.vel) < at.speed || std::fabs(b.s.heading.y) > 0.2) && lessons.running(); ++n) {
            const double up = cross(b.s.up, b.s.heading).z > 0 ? 1 : -1, off = std::atan2(b.s.heading.y * b.s.travel, b.s.heading.x * b.s.travel);
            const double press = std::fabs(off) > 0.4 ? 0.25 : 0;
            b.step({0, up < 0 ? press : 0, up > 0 ? press : 0, std::fabs(off) > 0.1 ? cap(-off * 1.5, -0.9, 0.9) : 0, 0}, course.sample(b.s.pos.x, b.s.pos.y), course, 1.0 / 120); lessons.update(b.s, 1.0 / 120);
        }
        for (auto& past : seen) past = b.s;
    }
    for (; i < patience * 120 && lessons.running(); ++i) {
        seen[i % 19] = b.s;
        const Want w = pilot(seen[(i + 1) % 19], lessons.view(), heel, i / 120.0);
        const double feet = hands.move(0, w.edge * w.side, 1 / 120.0), lean = hands.move(1, w.lean * w.side * b.s.travel, 1 / 120.0), twist = hands.move(2, w.twist, 1 / 120.0);
        const double fore = id >= Lessons::Soft ? hands.move(3, w.fore, 1 / 120.0) : 0;
        const double foot = id >= Lessons::Soft ? hands.move(4, w.foot, 1 / 120.0) : 0;
        b.step({lean, std::max(0.0, -feet), std::max(0.0, feet), twist, fore, w.jump, foot}, course.sample(b.s.pos.x, b.s.pos.y), course, 1.0 / 120);
        if (id == Lessons::GetUp) {
            lying = b.s.fall == Fall::None ? 0 : lying + 1;
            if (w.up && lying > 60) b.s.rising = true;
            if (lying > 15 * 120 && !w.up) break;  // nobody is going to get up
            figure.update(b.s, {}, b.tune, 1.0 / 120, false, &course); figure.holdBack(b.s, 1.0 / 120);
        }
        const int was = lessons.view().step;
        lessons.update(b.s, 1.0 / 120);
        if (shown != lessons.view().fix) {
            if (!shown.empty() && lessons.running() && was == lessons.view().step) { ++lines; flashes += i - since < 1.0 * 120; }
            shown = lessons.view().fix; since = i;
        }
        if (std::getenv("TRACE") && i % 60 == 0) std::printf("%5.1f st%d p%.2f x%5.1f y%5.1f v%4.1f ang%4.0f edge%5.2f lean%5.2f bal%5.2f str%.2f skid%.2f in %.2f %.2f %.2f  %s\n", i / 120.0, lessons.view().step, lessons.view().progress, b.s.pos.x - at.x, b.s.pos.y, length(b.s.vel), look(b.s, heel).angle * 57.3, b.s.edge * heel, b.s.lean * heel, b.s.balancedLean * heel, b.s.strain, b.s.skid, feet, lean, twist, lessons.view().fix);
        if (*lessons.view().fix && r.said.find(lessons.view().fix) == std::string::npos) r.said += std::string(" | ") + lessons.view().fix;
    }
    r.view = lessons.view(); r.s = b.s; r.t = i / 120.0; r.result = r.view.result; r.tip = r.view.tip;
    return r;
}

// ---------- a player who can ride ----------
static double turnTo(const Look& l, double angle, double side) { const double e = angle - l.angle - 0.3 * ridePace * l.turning;  // lets go before it gets there
    return std::fabs(e) < 0.08 ? 0 : cap(e * 2.5, -1, 1) * side; }
static double follow(const Look& l) { return l.balanced / 0.9; }  // lean the way the marker says
static Want slideAt(const State& s, double side, double speed, double angle = 1.5) {
    const Look l = look(s, side);
    return {side, cap(0.25 + (l.speed - speed) * 0.25, 0.08, 0.7), std::max(0.05, follow(l)), turnTo(l, angle, side)};
}
static Want brake(const State& s, double side, double full = 0.5) {
    const Look l = look(s, side);
    return {side, l.angle < 0.95 ? 0.25 : full, l.angle < 0.95 ? 0.25 : std::max(0.12, 0.3 * follow(l) + 0.2), turnTo(l, 1.45, side)};
}
static Want carve(const State& s, double side, double trigger) {
    const Look l = look(s, side);
    const double edge = std::pow(trigger, 1.3) * 1.05, pull = std::min(l.speed * l.speed * std::tan(edge) / 9 / 9.81, 1.7 * std::sin(edge) + 0.1);
    const double lean = (0.5 * std::atan(pull) + 0.5 * l.balanced) / 0.9;
    return {side, l.lean > -0.02 ? trigger : 0.1, lean, 0};  // the body goes first
}
static Want rideSkill(int id, const State& s, const LessonView& v, double heel, double t) {
    const double toe = -heel;
    switch (id) {
    case Lessons::HeelSlide: case Lessons::ToeSlide: { const double side = id == Lessons::HeelSlide ? heel : toe;
        if (v.step == 0) return {side, 0.5, 0.15, 0};
        return v.step == 1 ? slideAt(s, side, 0.9) : brake(s, side, 0.6); }
    case Lessons::Leaf: return slideAt(s, heel, 1.4, v.step == 0 ? 1.0 : 2.15);
    case Lessons::Stop: return v.step == 0 ? Want{} : brake(s, heel);
    case Lessons::HoldHeel: return v.step == 0 ? carve(s, heel, 0.35) : Want{};
    case Lessons::HoldToe: return v.step == 0 ? carve(s, toe, 0.35) : Want{};
    case Lessons::Garland: return v.step == 1 ? Want{} : carve(s, heel, 0.35);
    case Lessons::Link: return carve(s, v.step % 2 ? toe : heel, 0.35);
    case Lessons::Scrub: case Lessons::Steep: { if (v.step == 2) { const Look l = look(s, heel); return {heel, l.angle > 0.5 || l.lean > 0.1 ? 0.14 : 0, l.angle > 0.7 ? follow(l) : 0.02, l.angle > 0.6 ? cap((-1.0 - l.turning) * 0.6, -0.6, 0) * heel : 0}; }
        return brake(s, v.step > 2 ? toe : heel, id == Lessons::Steep ? 0.6 : 0.5); }
    case Lessons::StopBox: return s.pos.x - 20 < 20 ? Want{} : brake(s, heel, 0.55);
    case Lessons::Slow: return slideAt(s, heel, 2.2);
    case Lessons::Deep: return carve(s, v.step ? toe : heel, 0.62);
    case Lessons::Save: { Want w = carve(s, heel, 0.4); if (v.step == 0 && s.strain < 0.65) w.lean *= 0.3; return w; }
    case Lessons::Catch: { if (v.step == 0) return brake(s, heel, 0.25); return Want{}; }
    case Lessons::Soft: { Want w; w.fore = -std::min(0.95, 0.5 + 5 * s.buried); return w; }
    case Lessons::Flick: case Lessons::Trees: { const double side = v.step > 2 ? toe : heel; const Look l = look(s, side); Want w{side}; w.foot = 1;
        const double soon = l.angle + 0.35 * ridePace * l.turning;  // the board is quick and the eyes are late
        if (v.step == 1 || v.step == 3) return {side, 0.25, 0.15, l.lean < -0.08 || soon > 0.5 ? 0 : side, 0, false, false, 1};
        if (std::fabs(soon) > 0.4 && std::fabs(l.angle) > 0.3) w.twist = -cap(soon, -0.8, 0.8) * side;
        if (soon > 0.3) { w.edge = 0.2; w.lean = follow(l); }
        return w; }
    case Lessons::Light: { Want w; if (v.step == 3) w = {heel, 0.25, 0.25, heel}; if (v.step > 0) w.foot = -0.8; return w; }
    case Lessons::Hop: { const Look l = look(s, heel); Want w;
        if (s.airborne) return w;
        if (v.step == 0) { w.jump = s.coil < 0.9 && s.spring <= 0 && v.progress <= 0; return w; }
        if (v.step == 1) {  // down in time for the next line, and off just before it
            double left = 1e9; for (int i = 0; i < 6; ++i) { const double d = 20 + 28 + 24 * i - 0.6 - s.pos.x; if (d > 0) left = std::min(left, d); }
            w.jump = left < 8 && left > l.speed * ridePace * 0.3; return w; }
        w.jump = t > 0 && std::fabs(s.spun) < 2 && !(s.coil > 0.95 && std::fabs(s.wind) > 0.88); w.twist = w.jump ? heel : 0; return w; }
    case Lessons::GetUp: { if (v.step == 0) return {heel, 0, -0.8, 0};
        if (v.step == 1) { Want w; w.up = true; return w; }
        const double hill = cross(s.up, s.heading).z > 0 ? 1 : -1, off = std::atan2(s.heading.y * s.travel, s.heading.x * s.travel) + 0.2 * s.yawRate / ridePace;
        return {hill, std::fabs(off) > 0.4 ? 0.25 : 0, 0, std::fabs(off) > 0.15 ? cap(-off * 1.5, -0.9, 0.9) : 0}; }
    default: return {};
    }
}

// ---------- a beginner who only knows what the screen says ----------
// Reads the words and does them literally, at first by a guessed amount. Words like "more" and
// "ease off" move that amount. Remembers a little from one try to the next, as a person would.
struct Beginner {
    std::mt19937 rng;
    double press = 0, lean = 0, twist = 0;           // signed: right-hand edge, stick right, twist right
    double usualPress, usualLean, usualBack;         // what "press", "lean" and "sit back" mean to this person so far
    double back = 0, sat = 0;                        // sitting back, wanted and done
    std::string saying, fixing; double read = 0, wait = 0, tap = 0; int laterFoot = 0, laterTurn = 0; double laterPress = 0, laterAmount = 0, laterLean = 0; bool laterLeans = false; double hand = 0, body = 0;
    explicit Beginner(unsigned seed) : rng(seed) { std::uniform_real_distribution<double> u(0.2, 0.55); usualPress = u(rng); usualLean = u(rng); usualBack = std::uniform_real_distribution<double>(0.15, 0.7)(rng); }

    static bool has(const std::string& t, const char* what) { return t.find(what) != std::string::npos; }
    static int key(const std::string& t, const char* neg, const char* pos) { return has(t, neg) ? -1 : has(t, pos) ? 1 : 0; }
    // Which way a lean is told to go, right or up positive. A lean can also be up or down the stick.
    static int leanKey(const std::string& t) { return has(t, "ean back [S]") ? -1 : has(t, "ean forward [W]") ? 1 : key(t, "[A]", "[D]"); }
    static bool upright(const std::string& t) { return has(t, "ean back [S]") || has(t, "ean forward [W]"); }
    static std::string sameBut(std::string t) {  // with every lean named alike
        for (const char* w : {"ean back [S]", "ean forward [W]", "ean left [A]", "ean right [D]"}) for (size_t at; (at = t.find(w)) != std::string::npos;) t.replace(at, std::string(w).size(), "ean");
        return t;
    }
    bool footed = false;  // told to use the feet, not the body
    bool upDown = false;  // the thumb has gone that way
    // The board came round and the words now name another way: the thumb goes there, as far as it was.
    void roll(const std::string& t) { if (const int way = leanKey(t)) { lean = way * std::fabs(lean); laterLean = way * std::fabs(laterLean); body = way * std::fabs(body); upDown = upright(t); } }
    void start() { upDown = footed = false; press = lean = twist = hand = body = back = sat = 0; laterLeans = false; saying.clear(); fixing.clear(); laterFoot = laterTurn = 0; }

    Input act(const LessonView& v, double acrossNow, double dt) {
        const std::string say = v.say, fix = v.fix;
        if (say != saying || fix != fixing) { read += dt; if (read > 0.35) { read = 0; if (say != saying) { const bool same = sameBut(say) == sameBut(saying); saying = say; if (same) roll(say); else heed(say); } if (fix != fixing) { const bool same = sameBut(fix) == sameBut(fixing); fixing = fix; if (same || leanKey(fix)) roll(fix); if (!same) if (has(fix, ", then")) heed(fix); } } }  // time to read it
        const int foot = key(fixing, "[J]", "[L]"), stick = leanKey(fixing), turn = key(fixing, "[Q]", "[E]");
        const double side = press < 0 ? -1 : 1;
        if ((wait -= dt) < 0) { if (laterFoot) press = laterPress; if (laterTurn) twist = laterTurn * laterAmount; if (laterLeans) lean = laterLean; laterFoot = laterTurn = 0; laterLeans = false; }
        if ((has(fixing, "More weight") && !has(fixing, "t foot") && !has(fixing, "k foot")) || has(fixing, "Deeper") || has(fixing, "harder")) push(foot ? foot : side, 0.5 * dt);
        else if (has(fixing, "Ease off") || has(fixing, "Lighter") || has(fixing, "Let go") || has(fixing, "all the weight") || has(fixing, "Take the weight") || has(fixing, "go flat") || has(fixing, "ease off")) press -= std::copysign(std::min(std::fabs(press), 0.3 * dt), press);
        else if (foot && press * foot < 0.12) push(foot, 0.6 * dt);
        if (has(fixing, "too far. Come up") || has(fixing, "Stand") || has(fixing, "stand")) lean -= std::copysign(std::min(std::fabs(lean), 0.7 * dt), lean);
        else if (stick && !has(fixing, ", then")) lean = cap(lean + stick * 0.35 * dt, -1, 1);
        // A touch is a short push, then look. Otherwise twist until the board looks to be across.
        const std::string& now = fixing.empty() || !turn ? saying : fixing;
        if (has(now, "a touch")) { tap += dt; const int way = key(now, "[Q]", "[E]"); twist = way && std::fmod(tap, 1.0) < 0.35 && !(fixing.empty() && v.good) ? way * 0.5 : 0; }
        else if (turn && !has(fixing, ", then")) twist = turn * (has(fixing, "ently") ? 0.5 : 0.9);
        else if (!key(now, "[Q]", "[E]")) twist = 0;
        if (has(saying, "lick")) {  // a short one, let go of once the board is seen to have swung
            const bool home = has(saying, "straight");
            if (has(fixing, "lick") && turn) twist = turn * 0.9;
            if (home ? acrossNow < 0.4 : acrossNow > 0.45) twist = 0;
        }
        if ((has(now, "'s across") || has(saying, "'s across")) && acrossNow > 1.2) twist = 0, laterTurn = 0;
        if (upright(fixing)) {} else if (has(fixing, "front foot")) back = cap(back - 0.8 * dt, -1, 1); else if (has(fixing, "[S]") || has(fixing, "[K]")) back = cap(back + 0.5 * dt, 0, 1); else if (has(fixing, "[W]")) back = cap(back - 0.3 * dt, 0, 1);
        sat += cap(back - sat, -2.5 * dt, 2.5 * dt);
        hand += cap(press - hand, -1.8 * dt, 1.8 * dt); body += cap(lean - body, -2.5 * dt, 2.5 * dt);  // hands take time too
        return {upDown ? 0 : body, std::max(0.0, -hand), std::max(0.0, hand), twist, (upDown ? body : 0) - (footed ? 0 : sat), false, footed ? -sat : 0};
    }
    // Jumping goes by the button, the snow ahead and what was said after the last hop.
    double usualHold = 0, usualGap = 0, held = 0, rest = 0, sees = 0; bool down = false, wasUp = false;
    void hop(const LessonView& v, const State& s, Input& in, double dt) {
        if (usualHold == 0) { std::uniform_real_distribution<double> u(0, 1); usualHold = 0.1 + 0.5 * u(rng); usualGap = 0.3 + 5 * u(rng); sees = 6 + 8 * u(rng); }
        if (wasUp && !s.airborne) rest = 0.9;  // lands, looks and reads
        if (rest > 0 && rest - dt <= 0) {
            const std::string said = v.fix;
            if (has(said, "longer")) usualHold += 0.25, sees += 3;
            if (has(said, "Too late")) usualGap += 1.2; else if (has(said, "Too early")) usualGap = std::max(0.2, usualGap - 1.2);
            if (has(said, "partway")) usualHold += 0.3;
        }
        wasUp = s.airborne; rest -= dt;
        const bool line = has(saying, "line"), spin = has(saying, "spin");
        if (saying.empty() || s.airborne || s.fall != Fall::None) { down = false; held = 0; }
        else if (line) {
            double left = 1e9; for (int i = 0; i < 6; ++i) { const double d = 20 + 28 + 24 * i - 0.6 - s.pos.x; if (d > 0) left = std::min(left, d); }
            if (!down) down = left < sees && left > usualGap + 1; else if (left < usualGap || left > sees + 5) down = false;
        } else if (!down) { if (rest <= 0 && s.coil <= 0) down = true, held = 0; }
        else if ((held += dt) > usualHold + (spin && has(fixing, "Wind up more") ? 0.3 : 0)) down = false, rest = 1.5;
        in.jump = down; if (spin) in.lean = down ? key(saying, "[A]", "[D]") * 0.95 : 0;
    }
    void learn(Fault f) {
        if (f == Fault::HalfSpin) usualHold += 0.3;
        const double by = 0.12;
        if (f == Fault::TooMuchLean || f == Fault::BrokeLoose) usualLean -= by;
        if (f == Fault::TooLittleEdge || f == Fault::FlatSideways) usualPress += by;
        if (f == Fault::TooMuchEdge) usualPress -= by, usualLean += by / 2;
        if (f == Fault::NoLean) usualLean += by;
        if (f == Fault::NoseUnder) usualBack = cap(usualBack + by, 0, 0.95);
        usualLean = cap(usualLean, 0.1, 0.9); usualPress = cap(usualPress, 0.15, 0.85);
    }
private:
    void push(double way, double by) { press = cap(press + way * by, -1, 1); }
    void heed(const std::string& t) {
        const int foot = key(t, "[J]", "[L]"), stick = leanKey(t), turn = key(t, "[Q]", "[E]");
        const double soft = has(t, "gently") || has(t, "ightly") || has(t, "not quite enough") ? 0.7 : has(t, "hard") ? 1.6 : 1;
        if (has(t, "Ease off") || has(t, "all the weight") || has(t, "Let both go") || has(t, "flat and") || has(t, "Hands off") || has(t, "ease off")) { press *= has(t, "Ease") ? 0.4 : 0; if (!has(t, "Ease") || has(t, "tand up")) lean = 0; }
        if (has(t, "Come up") || has(t, "p to flat")) press = lean = 0;
        if (has(t, "Let everything go")) press = lean = back = 0;
        if (foot && !has(t, "ase off")) press = foot * cap(usualPress * soft, 0, 0.95);
        if (has(t, "[I]") || has(t, "[K]")) footed = true;
        if ((has(t, "[S]") && !upright(t)) || has(t, "[K]")) back = usualBack;
        if (has(t, "front foot")) back = -std::min(1.0, 0.45 + usualBack);
        if (stick) upDown = upright(t);
        if (stick) lean = stick * cap(usualLean * soft, 0, 0.95); else if (foot && press * foot < 0) lean = 0;
        twist = turn * (has(t, "gently") || has(t, "a little") ? 0.5 : 0.9);
        const size_t then = t.find("then"); laterFoot = laterTurn = 0; laterLeans = false; wait = 0.45;
        if (then == std::string::npos) return;
        const std::string after = t.substr(then);
        if (foot && key(after, "[J]", "[L]")) { laterFoot = foot; laterPress = press; press = 0; }
        if (stick && leanKey(after)) { laterLean = lean; laterLeans = true; lean = 0; }
        if (turn && key(after, "[Q]", "[E]")) { laterTurn = turn; laterAmount = std::fabs(twist); twist = 0; }
    }
};
// Tries until it works, up to `most`. Returns the tries it took, or 0.
static int lesson(int id, unsigned seed, bool goofy, bool keys, int most, std::string* log = nullptr, bool screen = false) {
    StickLean stick; stick.onScreen = screen;
    Lessons lessons; lessons.goofy = goofy; lessons.stick = &stick; lessons.choose(id);
    Beginner who(seed);
    for (int go = 1; go <= most; ++go) {
        const LessonStart at = lessons.start(); const Course course(at.course, at.steepness);
        const Ground g = course.sample(at.x, at.y);
        BoardSim b; b.reset(g.point, onPlane(at.heading, g.normal), at.speed); who.start(); rider::Animator body(goofy); int lay = 0; stick.reset(onPlane({1, 0, 0}, g.normal)); Hands hands{keys, std::mt19937(seed), 0};
        for (int i = 0; i < 90 * 120 && lessons.running(); ++i) {
            Input in = who.act(lessons.view(), std::acos(std::min(1.0, std::fabs(b.s.heading.x))), 1 / 120.0);
            if (keys) { const double feet = hands.move(0, in.right - in.left, 1 / 120.0); in = {hands.move(1, in.lean, 1 / 120.0), std::max(0.0, -feet), std::max(0.0, feet), hands.move(2, in.twist, 1 / 120.0), id >= Lessons::Soft || screen ? hands.move(3, in.fore, 1 / 120.0) : 0, false, hands.move(4, in.feet, 1 / 120.0)}; }
            if (id == Lessons::Hop) who.hop(lessons.view(), b.s, in, 1 / 120.0);
            in = stick.aim(in, b.s, 0, 1 / 120.0);
            b.step(in, course.sample(b.s.pos.x, b.s.pos.y), course, 1 / 120.0);
            if (id == Lessons::GetUp) {
                lay = b.s.fall == Fall::None ? 0 : lay + 1;
                if (lay > 60 + int(seed) * 3 && std::string(lessons.view().say).find("[R]") != std::string::npos) b.s.rising = true;  // reads it, then presses
                body.update(b.s, in, b.tune, 1 / 120.0, false, &course); body.holdBack(b.s, 1 / 120.0);
            }
            lessons.update(b.s, 1 / 120.0);
            if (std::getenv("TRACE") && i % 60 == 0) std::printf("%d %5.1f st%d p%.2f x%5.1f v%4.1f ang%4.0f edge%5.2f lean%5.2f bal%5.2f str%.2f skid%.2f in %.2f %.2f %.2f  %s\n", go, i / 120.0, lessons.view().step, lessons.view().progress, b.s.pos.x - at.x, length(b.s.vel), std::atan2(b.s.heading.y, b.s.heading.x) * 57.3, b.s.edge, b.s.lean, b.s.balancedLean, b.s.strain, b.s.skid, in.right - in.left, in.lean, in.twist, lessons.view().fix);
        }
        if (lessons.view().passed) return go;
        if (log) *log += "[" + std::to_string(lessons.view().step) + " " + lessons.view().result + "] ";
        if (std::getenv("TRACE")) std::printf("   %s %s\n", lessons.view().result, lessons.view().tip);
        who.learn(lessons.view().fault); lessons.retry();
    }
    return 0;
}

int main(int argc, char** argv) {
    const auto skilled = [](int id) { return [id](const State& s, const LessonView& v, double heel, double t) { return rideSkill(id, s, v, heel, t); }; };
    if (argc > 3) { std::printf("%d\n", lesson(std::atoi(argv[1]), unsigned(std::atoi(argv[2])), std::atoi(argv[2]) % 2, std::atoi(argv[2]) % 4 > 1, std::atoi(argv[3]), nullptr, true)); return 0; }  // <lesson> <person> <tries>, as in the first table
    if (argc > 1) {  // TRACE=1 test_lessons <lesson> [k for keys] prints one ride
        const Result r = attempt(std::atoi(argv[1]), skilled(std::atoi(argv[1])), false, argc > 2);
        std::printf("%s / %s\n", r.result.c_str(), r.tip.c_str());
        return 0;
    }

    const int only = std::getenv("ONLY") ? std::atoi(std::getenv("ONLY")) : -1;  // ONLY=17 test_lessons tries one lesson
    for (const bool screen : {true, false}) {
    std::printf("A beginner who only follows the words, up to 12 tries, 40 people, half on keys, leaning %s:\n", screen ? "by the screen" : "across the board");
    for (int id = 0; id < Lessons::Count; ++id) {
        if (only >= 0 && id != only) continue;
        int done = 0, first = 0; std::vector<int> tries; std::string log;
        for (unsigned seed = 1; seed <= 40; ++seed) { const int n = lesson(id, seed, seed % 2, seed % 4 > 1, 12, seed < 4 ? &log : nullptr, screen); done += n > 0; first += n == 1; tries.push_back(n ? n : 99); }
        std::sort(tries.begin(), tries.end());
        CHECK(done >= 17, "%-25s %2d get there, %2d at once, half by try %d  %s", Lessons::titleOf(id), done, first, tries[20], log.substr(0, 160).c_str());
    }
    }

    std::printf("\nA player who can ride, passes out of 20:\n");
    for (int id = 0; id < Lessons::Count; ++id) {
        if (only >= 0 && id != only) continue;
        int ok[3] = {}; double secs = 0, stars = 0; std::string why;
        for (int kind = 0; kind < 3; ++kind) for (unsigned seed = 1; seed <= 20; ++seed) {
            const Result r = attempt(id, skilled(id), kind == 2, kind == 1, seed);
            if (r.view.passed) { ++ok[kind]; if (!kind) { secs += r.t; stars += r.view.stars; } }
            else if (why.size() < 160) why += "[step " + std::to_string(r.view.step) + " " + r.result + "] ";
        }
        CHECK(std::min({ok[0], ok[1], ok[2]}) >= 10, "%-25s controller %2d, keys %2d, goofy %2d, %4.1f s, %.1f stars %s", Lessons::titleOf(id), ok[0], ok[1], ok[2], secs / std::max(1, ok[0]), stars / std::max(1, ok[0]), why.c_str());
    }

    std::printf("      advice shown to them %d times, gone within a second %d times\n", lines, flashes);

    std::printf("\nNothing is passed by accident, out of 20:\n");
    for (int id = 0; id < Lessons::Count; ++id) {
        if (only >= 0 && id != only) continue;
        int random = 0;
        const Result idle = attempt(id, [](const State&, const LessonView&, double, double) { return Want{}; });
        for (unsigned seed = 1; seed <= 20; ++seed) {
            std::mt19937 rng(seed * 77); Want w; double until = 0;
            random += attempt(id, [&](const State&, const LessonView&, double, double t) {
                if (t >= until) { std::uniform_real_distribution<double> u(-1, 1); until = t + 0.6 + u(rng) * 0.4; w = {1, u(rng) * 0.6, u(rng) * 0.6, u(rng)}; if (id >= Lessons::Soft) w.fore = u(rng), w.foot = u(rng); w.jump = id == Lessons::Hop && u(rng) > 0; }
                return w; }, false, false, seed).view.passed;
        }
        CHECK(idle.view.passed == (id == Lessons::Glide) && random <= 6, "%-25s hands off: %s; random inputs pass %d", Lessons::titleOf(id), idle.view.passed ? "passes" : idle.result.c_str(), random);
    }

    if (only < 0) {
        std::printf("\nThe weight has to be in the right place, and a fall is not the end:\n");
        for (int id : {int(Lessons::Flick), int(Lessons::Trees), int(Lessons::Light)}) {
            int passed = 0;
            for (unsigned seed = 1; seed <= 10; ++seed) passed += attempt(id, [id](const State& s, const LessonView& v, double heel, double t) { Want w = rideSkill(id, s, v, heel, t); w.fore = w.foot = 0; return w; }, false, false, seed).view.passed;
            CHECK(passed == 0, "%-25s ridden evenly weighted: %d of 10 pass", Lessons::titleOf(id), passed);
        }
        for (int id : {int(Lessons::HoldHeel), int(Lessons::HoldToe)}) {
            int passed = 0;
            for (unsigned seed = 1; seed <= 10; ++seed) passed += attempt(id, [id](const State& s, const LessonView& v, double heel, double t) { Want w = rideSkill(id, s, v, heel, t); w.lean = 0; return w; }, false, false, seed).view.passed;
            CHECK(passed == 0, "%-25s held without leaning: %d of 10 pass", Lessons::titleOf(id), passed);
        }
        for (int id : {int(Lessons::HoldHeel), int(Lessons::Link), int(Lessons::Flick), int(Lessons::Catch)}) {
            int passed = 0; std::string why;
            for (unsigned seed = 1; seed <= 10; ++seed) { const Result r = attempt(id, skilled(id), false, false, seed, 0.02, 90, Device::Keyboard, true); passed += r.view.passed; if (!r.view.passed) why = r.result; }
            CHECK(passed >= 8, "%-25s after getting up: %d of 10 pass  %s", Lessons::titleOf(id), passed, why.c_str());
        }
    }

    if (only < 0) {
        std::printf("\nNobody who has stopped across the hill is asked to turn further:\n");
        for (const bool goofy : {false, true}) for (int id : {int(Lessons::HoldHeel), int(Lessons::HoldToe), int(Lessons::Link), int(Lessons::Deep)}) {
            Lessons lessons; lessons.goofy = goofy; lessons.choose(id);
            const LessonStart at = lessons.start(); const Course course(at.course, at.steepness); const Ground g = course.sample(at.x, at.y);
            BoardSim b; b.reset(g.point, onPlane({0, (goofy ? 1.0 : -1.0) * (id == Lessons::HoldToe ? -1 : 1), 0}, g.normal), 0); b.s.up = g.normal;
            std::string wrong; bool told = false;
            for (int i = 0; i < 3 * 120 && lessons.running(); ++i) {
                b.s.edge = 0.2 * (goofy ? 1 : -1) * (id == Lessons::HoldToe ? -1 : 1);
                lessons.update(b.s, 1 / 120.0);
                const std::string fix = lessons.view().fix;
                told |= fix.find("back downhill") != std::string::npos;
                if (!fix.empty() && fix.find("downhill") == std::string::npos) wrong = fix;
            }
            CHECK(told && wrong.empty(), "%-25s %s %s", Lessons::titleOf(id), goofy ? "goofy" : "regular", wrong.c_str());
        }
    }

    std::printf("\nEach mistake is named:\n");
    struct Mistake { const char* what; int id; Pilot pilot; Fault expect; };
    const Mistake mistakes[] = {
        {"leans hard on a light edge", Lessons::HoldHeel, [](const State&, const LessonView&, double heel, double) { return Want{heel, 0.39, 1, 0}; }, Fault::TooMuchLean},
        {"leans with no edge", Lessons::HoldHeel, [](const State&, const LessonView&, double heel, double) { return Want{heel, 0, 0.9, 0}; }, Fault::TooLittleEdge},
        {"presses hard, leans a little", Lessons::Deep, [](const State&, const LessonView&, double heel, double) { return Want{heel, 1, 0.05, 0}; }, Fault::TooMuchEdge},
        {"holds a turn until it stops", Lessons::HoldHeel, [](const State&, const LessonView&, double heel, double) { return Want{heel, 0.85, 0.2, 0}; }, Fault::Stalled},
        {"presses hard, never leans", Lessons::Deep, [](const State&, const LessonView&, double heel, double) { return Want{heel, 1, 0, 0}; }, Fault::NoLean},
        {"leans the wrong way", Lessons::HoldToe, [](const State&, const LessonView&, double heel, double) { return Want{-heel, 0.45, -0.45, 0}; }, Fault::LeanWrongWay},
        {"drops the edge mid turn", Lessons::HoldHeel, [](const State& s, const LessonView&, double heel, double t) { return t < 1.6 ? carve(s, heel, 0.55) : Want{heel, 0, 0.9, 0}; }, Fault::LetGoEarly},
        {"sideways on the downhill edge", Lessons::Scrub, [](const State& s, const LessonView&, double heel, double t) { return t < 1.4 ? brake(s, heel, 0.25) : Want{-heel, 0.35, 0, 0}; }, Fault::WrongEdge},
        {"goes flat while sideways", Lessons::Scrub, [](const State& s, const LessonView&, double heel, double t) { return t < 1.4 ? brake(s, heel, 0.25) : Want{}; }, Fault::FlatSideways},
        {"winds up only half way", Lessons::Hop, [](const State& s, const LessonView& v, double heel, double t) { Want w = rideSkill(Lessons::Hop, s, v, heel, t); if (v.step == 2) { w.jump = s.coil < 0.9 && s.spring <= 0 && std::fabs(s.spun) < 0.3; w.twist = w.jump ? heel * 0.5 : 0; } return w; }, Fault::HalfSpin},
        {"stays centred in deep snow", Lessons::Soft, [](const State&, const LessonView&, double, double) { return Want{}; }, Fault::NoseUnder},
    };
    for (const Mistake& m : mistakes) if (only < 0 || m.id == only) for (bool goofy : {false, true}) for (bool keys : {false, true}) {
        int named = 0; std::string other;
        for (unsigned seed = 1; seed <= 10; ++seed) {
            const Result r = attempt(m.id, m.pilot, goofy, keys, seed, 0.02, 90);
            if (r.view.fault == m.expect || (m.expect == Fault::TooMuchEdge && r.view.fault == Fault::NoLean) || (m.expect == Fault::TooMuchLean && r.view.fault == Fault::TooLittleEdge)) ++named;  // each pair is one mistake seen from its two sides
            else if (other.empty()) other = r.view.passed ? "passed" : r.result + " " + std::to_string(r.t) + (r.s.fall == Fall::None ? " (no fall)" : "");
        }
        CHECK(named >= 8, "%-31s %s %s named %2d of 10  %s", m.what, goofy ? "goofy  " : "regular", keys ? "keys      " : "controller", named, other.c_str());
    }

    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
