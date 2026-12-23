// Lessons: short challenges that each teach one movement. Standard C++17, no engine dependency.
//
// It only reads the simulation. Everything is judged from what the board and body are really
// doing, never from which keys are down, so keyboard, controller, both stances and switch are
// all treated alike. When a try fails it looks back to where the balance was lost and says
// which movement was off.
//
// How a host runs one:
//     lessons.goofy = ...; lessons.device = ...;      any time
//     lessons.choose(i);                              then put the rider at lessons.start()
//     lessons.update(sim.s, dt);                      after every simulation step
//     lessons.view();                                 what to show
//     lessons.retry() or lessons.next();              then put the rider at lessons.start() again
#pragma once
#include "BoardSim.h"
#include "Courses.h"
#include <string>

namespace board {

enum class Device { Keyboard, PlayStation, Xbox };

// What went wrong, found by looking back from the end of a failed try.
enum class Fault {
    None,
    TooMuchLean,   // leaned past what a good edge could hold
    TooLittleEdge, // a lean with hardly any edge under it
    LetGoEarly,    // the edge came off while the body was still leaning
    BrokeLoose,    // the board turned too far across, and a skidding edge holds less
    TooMuchEdge,   // the edge pulled harder than the lean
    NoLean,        // an edge with an upright body
    LeanWrongWay,  // leaning away from the edge
    WrongEdge,     // the downhill edge dug in
    FlatSideways,  // sideways on a flat base until the snow tripped it
    Idle,          // knocked over while doing nothing
    HardLanding, HitSomething,
    TooFast, RanOut, Stalled, OtherFall,
};

struct LessonStart {
    CourseId course = CourseId::BunnyHill;
    double steepness = 1;      // passed to Course
    double x = 20, y = 0;      // metres
    Vec3 heading{1, 0, 0};     // lay it on the slope with onPlane
    double speed = 0;          // m/s
};

// Something to draw on the snow, in metres.
struct LessonMark {
    enum Kind { StopBox, Gate } kind;
    double x, y;               // centre
    double length, width;      // down the hill, across it
};

struct LessonView {
    const char* title = "";
    const char* say = "";      // what to do now. Controls stand in square brackets, such as [L2]
    const char* fix = "";      // what to change right now; empty while it is going well
    const char* result = "";   // after a try: what was learned, or what went wrong
    const char* tip = "";      // after a failed try: what to do differently
    double progress = 0;       // 0..1 through this step
    int step = 0, steps = 1;
    bool active = false;       // a lesson is running or has just ended
    bool passed = false, failed = false;
    bool good = false;         // doing it right at this moment
    int stars = 0;             // 1..3 once passed, by how calm the balance was
    Fault fault = Fault::None;
    // The edge this step wants, signed like State::edge. Both 0 when the step is not about edge.
    double edgeFrom = 0, edgeTo = 0;
};

class Lessons {
public:
    enum Id { Glide, HeelSlide, ToeSlide, Leaf, Stop, HoldHeel, HoldToe, Link, Scrub, StopBox, Deep, Steep, Save, Catch, Count };

    bool goofy = false;
    Device device = Device::Keyboard;
    int best[Count] = {};      // most stars so far; 0 not passed yet. The host may keep these

    static const char* titleOf(int i) { return plan(i).title; }
    static const char* teaches(int i) { return plan(i).teaches; }

    int current() const { return id_; }
    bool running() const { return id_ >= 0 && !view_.passed && !view_.failed; }

    void leave() { id_ = -1; view_ = {}; }
    void choose(int i) { id_ = std::max(0, std::min(int(Count) - 1, i)); misses_ = 0; begin(); }
    void retry() { if (id_ >= 0) begin(); }
    void next() { choose(id_ + 1 < Count ? id_ + 1 : 0); }

    LessonStart start() const {
        const Plan& p = plan(std::max(0, id_));
        LessonStart at;
        at.steepness = p.steepness;
        at.speed = p.speed * (1 - 0.1 * easier());
        if (p.across) at.heading = {0, sideOf(p.step[0].side), 0};
        return at;
    }

    int markCount() const { return id_ == StopBox ? 1 : 0; }
    LessonMark mark(int) const { return {LessonMark::StopBox, start().x + boxFrom + boxLength / 2, 0, boxLength, 14}; }

    const LessonView& view() const { return view_; }

    // Call once after each simulation step.
    void update(const State& s, double dt) {
        if (!running()) return;
        const Plan& p = plan(id_);
        const Step* step = &p.step[view_.step];
        const Seen v = see(s, sideOf(step->side));
        travel_ = s.travel;
        twistWay_ = v.twistWay;
        remember(s, dt);
        time_ += dt;
        if (!placed_) { from_ = s.pos; placed_ = true; }

        if (s.fall != Fall::None) {
            if (step->wantsFall && s.fall == Fall::CaughtEdge) { pass(); return; }
            fail(blame(s));
            return;
        }
        const double down = s.pos.x - from_.x;
        if (v.speed > p.tooFast) { fail(Fault::TooFast); return; }
        if (down > p.room || std::fabs(s.pos.y) > Course::halfWidth - 5) { fail(Fault::RanOut); return; }
        if (id_ == StopBox && down > boxFrom + boxLength) { fail(Fault::RanOut); return; }

        // How this moment counts.
        const double worth = worthNow(*step, v, down);
        still_ = !p.across && v.speed < 0.4 && worth <= 0 ? still_ + dt : 0;
        if (still_ > 4) { fail(Fault::Stalled); return; }
        view_.good = worth > 0;
        if (step->need > 0) {
            const double need = step->need * (1 - 0.2 * easier());
            if (worth > 0) { done_ += worth * dt; off_ = 0; }
            else {
                off_ += dt;
                if (step->hold && off_ > 0.2) done_ = std::max(0.0, done_ - 1.5 * need * dt);
            }
            view_.progress = std::min(1.0, done_ / need);
        } else {
            if (worth > view_.progress) off_ = 0; else off_ += dt;
            view_.progress = std::max(view_.progress, std::min(1.0, worth));
        }
        strainSum_ += std::min(1.5, s.strain) * dt;

        if (view_.progress >= 1) {
            if (++view_.step >= view_.steps) { --view_.step; pass(); return; }
            view_.progress = done_ = off_ = 0;
            fixText_.clear(); fix_ = nullptr;
            step = &p.step[view_.step];
        }
        coach(*step, see(s, sideOf(step->side)), s, dt);
        speak(*step);
    }

private:
    static constexpr double boxFrom = 18, boxLength = 8;
    enum Side { Heel = 1, Toe = -1 };

    // The ride as this step sees it. Positive is toward the edge the step wants.
    struct Seen {
        double edge, lean, balanced;
        double across;          // 0 pointing downhill, pi/2 straight across
        bool uphill;            // the wanted edge is on the uphill side
        bool over;              // turned past across, so the leading end points up the hill
        double speed, downhill; // m/s
        double drift;           // m/s across the hill, toward where the nose points with the wanted edge uphill
        double skid, strain;
        double turning;         // rad/s toward the wanted side
        double twistWay;        // twist that brings the wanted edge uphill
    };
    struct Step {
        const char* say;
        Side side;
        double need;            // how much is needed: seconds or metres. 0 means `worth` is the progress itself
        bool hold;              // has to be kept up; letting go loses it again
        double (*worth)(const Seen&);       // how much this moment counts, per second
        const char* (*fix)(const Seen&);    // what is missing when it does not count
        double edgeFrom = 0, edgeTo = 0;    // the edge to aim for, rad
        bool wantsFall = false;
    };
    struct Plan {
        const char* title;
        const char* teaches;
        const char* learned;
        double steepness, speed;
        bool across;            // starts across the hill, wanted edge uphill
        double tooFast, room;   // m/s, m
        int steps;
        Step step[4];
    };

    // Words in braces are filled in for the device, the stance and the way the board is running:
    // {edge} the foot weight this step wants, {other} the opposite one, {lean} leaning toward the
    // wanted edge, {away} leaning off it, {turn} twisting the board across, {back} twisting it downhill.
    static const Plan& plan(int i) {
        static constexpr double wide = 0.96;  // rad across the hill that counts as sideways
        static const auto sideways = [](const Seen& v) { return v.uphill && v.across > wide; };
        // Shared pieces of lessons that come once for each edge.
        static const auto stand = [](const Seen& v) { return v.uphill && v.edge > 0.15 && v.speed < 0.4 ? 1.0 : 0.0; };
        static const auto standFix = [](const Seen& v) -> const char* {
            return !v.uphill ? "Turn the board back across: {turn}." : v.edge < 0.15 ? "More weight on your {edge}." : "Keep that weight on. Let it settle."; };
        static const auto slip = [](const Seen& v) { return sideways(v) && v.edge > -0.02 && v.speed > 0.3 && v.speed < 3 ? v.downhill : 0.0; };
        static const auto slipFix = [](const Seen& v) -> const char* {
            return !sideways(v) ? "The nose is dropping. {Turn} to bring it back across."
                 : v.speed >= 3 ? "Too quick. More weight on your {edge}."
                 : v.speed <= 0.3 ? "Ease off your {edge} until it starts to slide." : nullptr; };
        static const auto brakeFix = [](const Seen& v) -> const char* {
            return v.over && v.speed > 0.8 ? "Turned too far. Let go of the twist sooner, and {turn} a touch."
                 : !sideways(v) ? "Bring the board across: {turn}, with your {edge} pressed." : v.edge < 0.3 ? "More weight on your {edge}." : v.lean < v.balanced - 0.1 ? "Lean against the pull: {lean}." : nullptr; };
        static const auto halt = [](const Seen& v) { return sideways(v) && v.speed < 0.5 ? 1.0 : 0.0; };
        static const auto carve = [](const Seen& v) { return v.edge > 0.12 && v.skid < 0.4 && v.turning > 0.03 && v.speed > 1.5 ? 1.0 : 0.0; };
        static const auto carveFix = [](const Seen& v) -> const char* {
            return v.edge < 0 ? "Other edge. Press your {edge}."
                 : v.skid >= 0.4 ? "The edge broke loose. Ease off and let the board point where it is going."
                 : v.edge < 0.12 ? "More weight on your {edge}." : v.speed <= 1.5 ? "Too slow to hold an edge. Let it run." : nullptr; };
        static const auto flat = [](const Seen& v) { return std::fabs(v.edge) < 0.08 && std::fabs(v.lean - v.balanced) < 0.2 ? 1.0 : 0.0; };
        static const auto flatFix = [](const Seen& v) -> const char* { return std::fabs(v.edge) >= 0.08 ? "Take the weight off your feet." : "Stand back up straight."; };
        // Down to walking pace while the edge scrapes. Coming to rest counts too.
        static const auto scrub = [](const Seen& v) { return v.uphill && (v.skid > 0.5 || v.speed < 3) ? 1 - (v.speed - 3) / 4 : 0.0; };
        static const auto scrubFix = [](const Seen& v) -> const char* {
            return !v.uphill || v.across < 0.5 ? "Turn it further across: press your {edge} and {turn}."
                 : v.edge < 0.1 ? "Press your {edge} before the downhill side catches."
                 : v.over ? "Turned too far. Let go of the twist sooner, and {turn} a touch."
                 : v.edge < 0.38 ? "More weight on your {edge} to scrape harder."
                 : v.lean < v.balanced - 0.15 ? "Lean against the pull: {lean}."
                 : v.skid < 0.5 ? "It is carving, not scraping. Ease off and {turn}." : nullptr; };
        static const auto calm = [](const Seen& v) { return std::fabs(v.edge) < 0.12 && std::fabs(v.lean) < 0.12; };
        static const auto release = [](const Seen& v) { return v.across < 0.6 && v.skid < 0.5 ? std::min(calm(v) ? 1.0 : 0.95, v.speed / 5) : 0.0; };
        static const auto releaseFix = [](const Seen& v) -> const char* { return v.edge > 0.2 ? "Lighter on your {edge}, and the nose will drop." : v.across >= 0.6 ? "Gently {back}. Too fast and the edge catches." : calm(v) ? nullptr : "Now flat, and stand up straight."; };
        static const auto deep = [](const Seen& v) { return v.edge > 0.42 && v.skid < 0.4 && v.speed > 2 ? 1.0 : 0.0; };
        static const auto deepFix = [](const Seen& v) -> const char* {
            return v.skid >= 0.4 ? "The edge broke loose. Ease off and start again." : v.lean < 0.25 ? "Lean first: {lean}." : "Deeper. Press your {edge} harder as you lean."; };
        static const auto across = [](const Seen& v) { return v.uphill ? v.across / 1.05 : 0.0; };
        static const auto acrossFix = [](const Seen& v) -> const char* {
            return v.edge < 0.06 ? "Press your {edge} lightly first. Twist does little on a flat board." : v.lean < 0.05 ? "Lean a little with it: {lean}." : "Now twist: {turn}."; };

        static const Plan plans[Count] = {
            {"Let it run", "Riding a flat board", "A flat board runs straight and asks nothing of you.",
             1, 1.5, false, 12, 60, 1,
             {{"Hands off. Stand flat and let the board run.", Heel, 20, false, [](const Seen& v) { return std::fabs(v.edge) < 0.12 && v.across < 0.5 ? v.speed : 0.0; }, flatFix}}},

            {"Slide on your heels", "Speed control with foot weight", "Your heels are your brake. More weight is slower, less is faster.",
             1.5, 0, true, 6, 45, 3,
             {{"Press your {edge} to stand still on the slope.", Heel, 1.2, true, stand, standFix, 0.2, 0.7},
              {"Ease off until the board slides sideways. {Turn} if the nose drops.", Heel, 4, false, slip, slipFix, 0.04, 0.3},
              {"Press your {edge} again to stop.", Heel, 0.5, true, halt, brakeFix, 0.3, 0.9}}},

            {"Slide on your toes", "The same brake, facing uphill", "Same movement, other foot weight. Both edges can hold you.",
             1.5, 0, true, 6, 45, 3,
             {{"Press your {edge} to stand still on the slope.", Toe, 1.2, true, stand, standFix, 0.2, 0.7},
              {"Ease off until the board slides sideways. {Turn} if the nose drops.", Toe, 4, false, slip, slipFix, 0.04, 0.3},
              {"Press your {edge} again to stop.", Toe, 0.5, true, halt, brakeFix, 0.3, 0.9}}},

            {"Falling leaf", "Steering a sideways slide", "Point either end a little downhill and you drift that way, on one edge the whole time.",
             1.5, 0, true, 6, 70, 2,
             {{"Stay on your {edge}. {Back} a little to drift toward the nose.", Heel, 4, false,
               [](const Seen& v) { return v.uphill && v.edge > 0.03 ? std::max(0.0, v.drift) : 0.0; },
               [](const Seen& v) -> const char* { return v.edge <= 0.03 ? "Keep some weight on your {edge}." : !v.uphill ? "Bring the board back across: {turn}." : v.speed < 0.3 ? "Ease off your {edge} a little." : "Let the nose point downhill a little: {back}."; }, 0.08, 0.4},
              {"Now {turn} until the tail points down, and drift back.", Heel, 3, false,
               [](const Seen& v) { return v.uphill && v.edge > 0.03 ? std::max(0.0, -v.drift) : 0.0; },
               [](const Seen& v) -> const char* { return v.edge <= 0.03 ? "Keep some weight on your {edge}." : v.speed < 0.3 ? "Ease off your {edge} a little." : "Bring the tail down: {turn}."; }, 0.08, 0.4}}},

            {"Stop", "Turning across the hill to stop", "Light edge, turn across, then press. That stops you anywhere.",
             1.25, 2.5, false, 11, 90, 3,
             {{"Stand flat and pick up a little speed.", Heel, 0, false, [](const Seen& v) { return v.speed / 4; }, flatFix},
              {"Lightly press your {edge} and {lean}, then {turn}.", Heel, 0, false, across, acrossFix, 0.1, 0.35},
              {"Press your {edge} harder and keep leaning until you stop.", Heel, 0.4, true, halt, brakeFix, 0.3, 0.9}}},

            {"Hold a heel edge", "Matching lean to edge", "The edge pulls, your lean answers. When they match it feels like nothing.",
             1, 4.5, false, 13, 90, 2,
             {{"Press your {edge} gently and {lean} by the same amount. Hold it.", Heel, 2, true, carve, carveFix, 0.12, 0.45},
              {"Let both go together and ride away flat.", Heel, 0.6, true, flat, flatFix}}},

            {"Hold a toe edge", "Matching lean to edge", "Both edges work the same way. Now you can turn either way.",
             1, 4.5, false, 13, 90, 2,
             {{"Press your {edge} gently and {lean} by the same amount. Hold it.", Toe, 2, true, carve, carveFix, 0.12, 0.45},
              {"Let both go together and ride away flat.", Toe, 0.6, true, flat, flatFix}}},

            {"Link your turns", "Changing edges", "Through flat, then onto the new edge. That is riding.",
             1, 4.5, false, 14, 180, 4,
             {{"Turn on your {edge}: press and {lean}.", Heel, 0.8, true, carve, carveFix, 0.12, 0.45},
              {"Come up through flat, then press your {edge} and {lean}.", Toe, 0.8, true, carve, carveFix, 0.12, 0.45},
              {"And back to your {edge}. {Lean}.", Heel, 0.8, true, carve, carveFix, 0.12, 0.45},
              {"Once more on your {edge}. {Lean}.", Toe, 0.8, true, carve, carveFix, 0.12, 0.45}}},

            {"Scrub your speed", "Skidding to slow down without stopping", "Scrape speed off, then ride on. Steep hills just got smaller.",
             1.5, 5.5, false, 14, 130, 3,
             {{"Press your {edge}, {lean}, then {turn} until the board scrapes.", Heel, 0, false, scrub, scrubFix, 0.38, 0.8},
              {"Good. Ease off your {edge}, and {back} gently until the nose drops.", Heel, 0, false, release, releaseFix},
              {"Now scrape it off on your {edge}: press, {lean}, {turn}.", Toe, 0, false, scrub, scrubFix, 0.38, 0.8}}},

            {"Stop in the box", "Choosing where you stop", "You decided where to stop, and you did.",
             1, 2.5, false, 11, 90, 1,
             {{"Ride down and stop inside the box.", Heel, 0.4, true, nullptr, nullptr}}},

            {"Lean on it", "A deep edge needs a deep lean", "Deep edge, deep lean. That push you feel is the turn holding you up.",
             1.25, 6.5, false, 17, 160, 2,
             {{"{Lean} hard, and press your {edge} hard with it.", Heel, 1, true, deep, deepFix, 0.42, 0.85},
              {"Come through flat, then the same on your {edge}.", Toe, 1, true, deep, deepFix, 0.42, 0.85}}},

            {"Scrub the steep", "The same scrape where it matters", "If you can slow down here, you can ride almost anything.",
             2, 6, false, 16, 150, 3,
             {{"Steeper now. Get across early and press your {edge} harder.", Heel, 0, false, scrub, scrubFix, 0.45, 0.9},
              {"Good. Ease off your {edge}, and {back} gently until the nose drops.", Heel, 0, false, release, releaseFix},
              {"Now scrape it off on your {edge}: press, {lean}, {turn}.", Toe, 0, false, scrub, scrubFix, 0.45, 0.9}}},

            {"Save it", "Feeling the limit and coming back", "You felt it going and brought it back. That feeling is your warning.",
             1.25, 5, false, 15, 160, 2,
             {{"Hold an edge and push the balance until it starts to go, without falling.", Heel, 0.8, false,
               [](const Seen& v) { return std::fabs(v.edge) > 0.12 && v.strain > 0.5 ? 1.0 : 0.0; },
               [](const Seen& v) -> const char* { return std::fabs(v.edge) <= 0.12 ? "Get onto an edge first." : "Still comfortable. Press more than you lean, or lean more than you press."; }},
              {"Now bring it back to calm.", Heel, 1, true,
               [](const Seen& v) { return v.strain < 0.3 ? 1.0 : 0.0; },
               [](const Seen&) -> const char* { return "Match your lean to the pull of the edge, or let both go."; }}}},

            {"Catch an edge on purpose", "Knowing what it feels like", "That is a caught edge. Sideways, at speed, with nothing on the uphill side. Now you know it coming.",
             1.25, 5, false, 15, 160, 2,
             {{"Press your {edge} and {turn} to get the board sideways.", Heel, 0, false, [](const Seen& v) { return v.uphill ? v.across / 0.9 : 0.0; }, acrossFix, 0.1, 0.4},
              {"Now take all the weight off your {edge}, and feel what happens.", Heel, 1, true, [](const Seen&) { return 0.0; },
               [](const Seen& v) -> const char* { return v.speed < 3 ? "Too slow to catch. Point it downhill and get some speed." : v.across < 0.7 ? "Get sideways again: {turn}." : "Let go completely, or press your {other}."; }, 0, 0, true}}},
        };
        return plans[std::max(0, std::min(int(Count) - 1, i))];
    }

    // ---------- running a lesson ----------
    static double dig(double v) { return v < 0 ? -1.0 : 1.0; }
    double sideOf(Side side) const { return (goofy ? 1.0 : -1.0) * double(int(side)); }  // of the board, like State::edge
    double easier() const { return std::min(2, misses_ / 3); }  // asks for a little less after every third miss

    void begin() {
        const Plan& p = plan(id_);
        view_ = {};
        view_.title = p.title;
        view_.steps = p.steps;
        view_.active = true;
        done_ = off_ = strainSum_ = time_ = fixFor_ = wrongFor_ = still_ = 0;
        placed_ = false;
        fix_ = nullptr;
        fixText_.clear();
        travel_ = 1;
        twistWay_ = sideOf(p.step[0].side);
        filled_ = 0;
        speak(p.step[0]);
    }

    Seen see(const State& s, double side) const {
        const Vec3 right = cross(s.up, s.heading);
        const Vec3 fall = onPlane({0, 0, -1}, s.up);
        const double steep = length(fall);
        const Vec3 down = steep > 1e-6 ? fall * (1 / steep) : s.heading;
        const Vec3 goal = cross(s.up, down) * side;  // where the nose points with the wanted edge uphill
        const double along = clamp(dot(s.heading, down)), sideDown = dot(right, down);
        Seen v{};
        v.edge = s.edge * side; v.lean = s.lean * side; v.balanced = s.balancedLean * side;
        v.across = std::acos(std::fabs(along));
        v.uphill = sideDown * side < 0;
        v.over = along * s.travel < -0.3;
        v.speed = length(s.vel); v.downhill = dot(s.vel, down); v.drift = dot(s.vel, goal);
        v.skid = s.skid; v.strain = s.strain;
        v.turning = s.yawRate * side * (dot(s.vel, s.heading) < 0 ? -1 : 1);
        v.twistWay = dig(dot(right, goal));
        return v;
    }

    double worthNow(const Step& step, const Seen& v, double down) const {
        if (id_ != StopBox) return step.worth(v);
        return down > boxFrom && v.speed < 0.5 ? 1 : 0;
    }

    void pass() {
        view_.passed = true;
        view_.good = true;
        view_.progress = 1;
        const double strain = strainSum_ / std::max(0.01, time_);
        view_.stars = id_ == Save || id_ == Catch || strain < 0.15 ? 3 : strain < 0.35 ? 2 : 1;
        best[id_] = std::max(best[id_], view_.stars);
        misses_ = 0;
        view_.fix = "";
        view_.result = plan(id_).learned;
    }

    void fail(Fault why) {
        view_.failed = true;
        view_.good = false;
        view_.fault = why;
        ++misses_;
        explain(why);
        view_.fix = "";
        view_.result = resultText_.c_str();
        view_.tip = tipText_.c_str();
    }

    // ---------- live advice ----------
    // Balance comes first, then whatever the step is missing. A line has to be needed for a moment
    // before it shows, and stays long enough to be read.
    void coach(const Step& step, const Seen& v, const State& s, double dt) {
        const char* want = nullptr;
        double patience = 1.0;
        const double off = v.lean - v.balanced;
        if (s.strain > 0.6 && !s.airborne && v.speed > 1 && id_ != Save && !step.wantsFall) {
            const bool toWanted = off < 0;  // which way the body has to go
            want = v.balanced > 0.05 ? (toWanted ? "Lean into it more: {lean}." : "Leaning too far. Come up a little.")
                 : v.balanced < -0.05 ? (toWanted ? "Leaning too far. Come up a little." : "Lean into it more: {away}.") : "Stand up straight.";
            patience = 0.12;
        } else if (!view_.good) {
            want = id_ == StopBox ? (v.speed < 0.5 ? "Not there yet. Let it run a little." : nullptr) : step.fix(v);
        }
        fixFor_ += dt;
        if (want == fix_) { wrongFor_ = 0; return; }
        wrongFor_ += dt;
        if (wrongFor_ < (want ? patience : 0.3) || (fix_ && want && fixFor_ < 0.9)) return;
        fix_ = want;
        fixFor_ = wrongFor_ = 0;
        fixText_ = want ? fill(want, step.side) : "";
    }

    void speak(const Step& step) {
        const int key = (view_.step + 1) * 100000 + int(device) * 1000 + (goofy ? 100 : 0) + (travel_ > 0 ? 10 : 0) + (twistWay_ > 0 ? 1 : 0);
        if (key != filled_) { filled_ = key; sayText_ = fill(step.say, step.side); if (fix_) fixText_ = fill(fix_, step.side); }
        view_.say = sayText_.c_str();
        view_.fix = fixText_.c_str();
        view_.edgeFrom = step.edgeFrom * sideOf(step.side);
        view_.edgeTo = step.edgeTo * sideOf(step.side);
    }

    // ---------- finding out what went wrong ----------
    struct Moment { double edge, lean, target, balanced, strain, slip, skid; bool catching; };
    static constexpr int kept = 300;  // 2.5 s at 120 Hz
    Moment log_[kept];
    int logged_ = 0;

    void remember(const State& s, double) {
        if (!placed_) logged_ = 0;
        if (s.fall == Fall::None) log_[logged_++ % kept] = {s.edge, s.lean, s.leanTarget, s.balancedLean, s.strain, s.slip, s.skid, s.catching};
    }
    const Moment& ago(int steps) const { return log_[(logged_ - 1 - std::max(0, std::min(steps, std::min(logged_, kept) - 1))) % kept]; }

    // A fall takes a while to finish, so go back to the last moment the rider could still hold it.
    Fault blame(const State& s) {
        faultSide_ = 0;
        if (s.fall == Fall::Crumpled) return Fault::HardLanding;
        if (s.fall == Fall::Collided) return Fault::HitSomething;
        if (logged_ == 0) return Fault::OtherFall;
        int lost = 0;
        while (lost < std::min(logged_, kept) - 1 && ago(lost).strain > 0.9) ++lost;
        const Moment& m = ago(lost);
        const double way = dig(s.lean);  // the side they went down on
        const double edge = m.edge * way, target = m.target * way;
        if (s.fall == Fall::CaughtEdge) {
            // Blame the feet as they were when the snow first took hold.
            int first = lost;
            for (int i = 0; i < std::min(logged_, kept); ++i) if (ago(i).catching) first = i; else if (i > first + 30) break;
            const Moment& c = ago(first);
            faultSide_ = -dig(c.slip);  // the edge that would have held: the trailing one
            double dug = 0;
            for (int i = 0; i <= first; ++i) dug = std::max(dug, ago(i).edge * dig(c.slip));
            return dug > 0.06 ? Fault::WrongEdge : Fault::FlatSideways;
        }
        if (std::fabs(m.edge) < 0.06 && std::fabs(m.target) < 0.1) return Fault::Idle;
        if (edge > 0.06 || (std::fabs(m.edge) <= 0.06 && target > 0)) {  // fell toward the edge
            faultSide_ = way;
            if (m.skid > 0.5) return Fault::BrokeLoose;
            if (ago(lost + 50).edge * way > edge + 0.12) return Fault::LetGoEarly;
            return edge < 0.25 ? Fault::TooLittleEdge : Fault::TooMuchLean;
        }
        faultSide_ = dig(m.edge);  // thrown away from the edge
        if (target > 0.08) return Fault::LeanWrongWay;
        return std::fabs(m.target) < 0.12 ? Fault::NoLean : Fault::TooMuchEdge;
    }

    void explain(Fault why) {
        const char *what = "You lost your balance.", *tip = "Try again.";
        switch (why) {
        case Fault::TooMuchLean: what = "Too much lean for that edge."; tip = "Lean less, or press your {edge} harder with it."; break;
        case Fault::TooLittleEdge: what = "You leaned with almost no edge under you."; tip = "Press your {edge} as you lean, not after."; break;
        case Fault::LetGoEarly: what = "Your edge let go while you were still leaning."; tip = "Stand up as you ease off your {edge}, both together."; break;
        case Fault::BrokeLoose: what = "The board turned too far and the edge broke loose."; tip = "A scraping edge holds less, so lean less once it skids."; break;
        case Fault::TooMuchEdge: what = "Too much edge for your lean."; tip = "Press your {edge} less, or lean further: {lean}."; break;
        case Fault::NoLean: what = "Your edge gripped but your body stayed upright."; tip = "Lean with the edge: {lean}."; break;
        case Fault::LeanWrongWay: what = "You leaned away from your edge."; tip = "On your {edge}, {lean}."; break;
        case Fault::WrongEdge: what = "Your downhill edge dug in."; tip = "When you slide sideways, stay on your uphill edge: {edge}."; break;
        case Fault::FlatSideways: what = "Sideways on a flat board, the snow tripped you."; tip = "Keep weight on your uphill edge: {edge}."; break;
        case Fault::Idle: what = "Nothing was holding you up when the hill pushed."; tip = "Stay on it: a little lean or edge keeps you ready."; break;
        case Fault::HardLanding: what = "Landed too hard."; tip = "Take it slower."; break;
        case Fault::HitSomething: what = "You hit something solid."; tip = "Look for open snow."; break;
        case Fault::TooFast: what = "It got away from you."; tip = "Press your uphill edge sooner to keep the speed down."; break;
        case Fault::RanOut: what = id_ == StopBox ? "You slid past the box." : "You ran out of hill."; tip = id_ == StopBox ? "Start turning across before you reach it." : "Start sooner, and follow the line at the top."; break;
        case Fault::Stalled: what = "You turned across the hill and came to a stop."; tip = "Let the edge go sooner, while you still have speed."; break;
        default: break;
        }
        resultText_ = what;
        const Side side = faultSide_ ? (faultSide_ == sideOf(Heel) ? Heel : Toe) : plan(id_).step[view_.step].side;
        tipText_ = fill(tip, side);
    }

    // ---------- words ----------
    std::string fill(const char* text, Side side) const {
        static const char* const names[3][6] = {  // lean left, right, twist left, right, foot left, right
            {"A", "D", "Q", "E", "J", "L"},
            {"left stick", "left stick", "right stick", "right stick", "L2", "R2"},
            {"left stick", "left stick", "right stick", "right stick", "LT", "RT"}};
        const char* const* keys = names[int(device)];
        const auto foot = [&](int which) {
            return std::string(which > 0 ? "heels" : "toes") + " [" + keys[sideOf(Side(which)) > 0 ? 5 : 4] + "]"; };
        const auto lean = [&](double way) {  // the stick is as seen in the direction of travel
            return std::string("lean ") + (way * travel_ > 0 ? "right [" : "left [") + keys[way * travel_ > 0 ? 1 : 0] + "]"; };
        const auto twist = [&](double way) { return std::string("twist ") + (way > 0 ? "right [" : "left [") + keys[way > 0 ? 3 : 2] + "]"; };
        const double turn = twistWay_ ? twistWay_ : sideOf(side);
        std::string out;
        for (const char* c = text; *c; ++c) {
            if (*c != '{') { out += *c; continue; }
            std::string word;
            for (++c; *c && *c != '}'; ++c) word += *c;
            const bool capital = word[0] < 'a';
            if (capital) word[0] = char(word[0] + 32);
            std::string said = word == "edge" ? foot(side) : word == "other" ? foot(-side) : word == "lean" ? lean(sideOf(side))
                             : word == "away" ? lean(-sideOf(side)) : word == "turn" ? twist(turn) : twist(-turn);
            if (capital) said[0] = char(said[0] - 32);
            out += said;
            if (!*c) break;
        }
        return out;
    }

    static double clamp(double v) { return std::max(-1.0, std::min(1.0, v)); }

    int id_ = -1, misses_ = 0, travel_ = 1, filled_ = 0;
    double twistWay_ = 0, faultSide_ = 0;
    LessonView view_;
    double done_ = 0, off_ = 0, time_ = 0, strainSum_ = 0, fixFor_ = 0, wrongFor_ = 0, still_ = 0;
    bool placed_ = false;
    Vec3 from_;
    const char* fix_ = nullptr;
    std::string sayText_, fixText_, resultText_, tipText_;
};

}  // namespace board
