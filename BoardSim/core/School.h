// School: the riding lesson inside a mission (Mission::school), taught by somebody who rides along. Standard C++17, no engine
// dependency.
//
// Every move is shown first and then ridden. While it is shown the learner's own time goes slowly, but for that one move, which
// answers as quickly as ever, and the camera comes close to the part of the body that makes it. Everybody else rides on at full
// speed. Then the same thing is done at full speed until it holds. How much there is to learn depends on how much of the riding
// the player does (Helper.h). What the teacher says about each move is in the mission's scene file, under `lesson=` and its key.
//
// Nothing is asked of somebody who can't do it from where they are: a move waits until they have some speed, and a turn goes to
// the other side from where they are heading. Whoever runs out of speed halfway is told how to get going, and the move waits again.
//
// On a run that a group takes together it teaches a few more on the way (Mission::teaches), each only on its own stretch of the
// hill: a move that isn't learned there is let go, so nobody is held up over it.
//
// Missions.h runs it. It sees the ride and words its advice the way Lessons.h does.
#pragma once
#include "Helper.h"
#include "Lessons.h"
#include "missions/Mission.h"
#include <cstring>

namespace board {

class School : private Lessons {
public:
    using Lessons::goofy;
    using Lessons::device;
    using Lessons::stick;
    int level = Helper::Expert;   // Helper::Level
    bool speaking = false;        // the teacher is still talking, so nothing moves on yet

    enum Look { Everything, Toes, Heels, Body, Board, Whole };  // Whole: all of the rider, from the side
    static constexpr double slowest = 0.2;  // of full speed, while a move is shown
    static constexpr double patience = 28;  // s on the way down, until what somebody doesn't get is let go
    static constexpr double longest = 9;    // s that this lasts for somebody who doesn't do it. They ride on at full speed then, and can still do it there

    // From the first move again.
    void begin() { at_ = 0; side_ = Toe; planned_ = level; after_ = ""; again(); }
    // What is taught on the way down and where, or nothing for the class.
    void follow(const std::vector<Taught>& way) { way_ = way; begin(); }
    // A new run down: whatever was half done starts over.
    void again() { done_ = off_ = wait_ = stall_ = 0; rest_ = 1.6; on_ = view_.good = false; standing_ = false; from_ = {}; travel_ = 1; slow_ = 1; close_ = 0; tip_ = None; brief_.clear(); fixText_.clear(); fix_ = nullptr; chained_ = got_ = popped_ = false; low_ = 0; twistWay_ = sideOf(Heel); backWay_ = -twistWay_; }

    int count() const { return int(moves().size()); }
    int learned() const { return std::min(at_, count()); }
    bool finished() const { return at_ >= count(); }
    // How many moves are shown in all, and by now: a partner learns the same ones.
    int shows() const { int n = 0; for (const Move& m : moves()) n += m.shown; return n; }
    int shown() const { int n = 0; for (int i = 0; i < learned(); ++i) n += moves()[size_t(i)].shown; return n; }
    // Whose turn it is as a partner sees it: what the i-th of those is about.
    Look lookOf(int i) const { for (const Move& m : moves()) if (m.shown && i-- == 0) return m.look; return Everything; }

    double slow() const { return slow_; }          // how fast the learner's time goes, 1 for normal
    double close() const { return ease(close_); }  // how far the camera has come in, 0 to 1
    Look look() const { return look_; }
    double side() const { return lookSide_; }      // of the board, 1 is the right
    const char* key() const { return on_ ? moves()[size_t(at_)].key : ""; }  // of the move that is on, for its scene
    // The same, or what was just learned until the next one comes up.
    const char* said() const { return on_ ? key() : after_; }
    // On the way down: whether a move is on or due here, so that nobody else begins to talk.
    bool busy() const { return on_ || due_; }
    double way() const { return sideOf(side_); }   // which side of the board belongs uphill in it, 1 is the right
    const std::string& brief() const { return brief_; }  // what to do, with its button
    const std::string& fix() const { return fixText_; }  // what is missing, or empty
    bool good() const { return view_.good; }
    double progress() const { return on_ ? std::min(1.0, done_ / moves()[size_t(at_)].need) : 0; }

    // Before each step of the ride, after everything else that sets these: the move being shown keeps its real speed, and
    // nobody loses their balance over it while it is.
    void apply(Tuning& tune, State& s) const {
        const double quick = 1 / slow_;
        tune.quickEdge = look_ == Toes || look_ == Heels ? quick : 1;
        tune.quickLean = look_ == Body ? quick : 1;
        tune.quickFore = look_ == Whole ? quick : 1;
        tune.quickTwist = look_ == Board ? std::sqrt(quick) : 1;  // all of it would spin the board round on the spot
        if (slow_ > 0.95 || s.fall != Fall::None) return;
        s.grace = 1;
        if (look_ != Body) tune.assist = 1;  // the body looks after itself until the lesson gets to it
    }

    // After each step of the ride, with the time that passed for everybody else. `room` is whether there is hill enough left
    // to show another move on.
    // `soft` is whether they are in deep snow.
    void update(const State& s, bool room, double dt, bool soft = false) {
        if (planned_ != level) begin();
        if (!way_.empty()) place(s, soft, dt);
        const bool up = s.fall == Fall::None;
        if (!up) { done_ = off_ = 0; on_ = chained_ = got_ = popped_ = false; low_ = 0; wait_ = 0; rest_ = 1.2; standing_ = true; tip_ = None; brief_.clear(); fixText_.clear(); fix_ = nullptr; }
        const Move* m = finished() ? nullptr : &moves()[size_t(at_)];
        if (up && m && !on_) {
            if ((rest_ -= dt) <= 0 && (!speaking || chained_) && (room || !m->shown) && (way_.empty() || due_)) {
                wait_ += dt;
                if (chained_ || ready(*m, seen(s, 1))) {
                    side_ = pick(*m, seen(s, 1));
                    on_ = true;
                    got_ = popped_ = false;
                    done_ = off_ = since_ = wait_ = stall_ = 0;
                    seen_ = false;
                    if (m->shown) { look_ = m->look; lookSide_ = sideOf(side_); }
                }
            }
        }
        if (on_ && since_ > longest + (done_ > 0 ? 5 : 0)) seen_ = true;  // a little more for somebody who is getting it
        const bool showing = up && on_ && m && m->shown && !seen_;
        slow_ += clampTo((showing ? slowest : 1) - slow_, -1.6 * dt, up ? 1.3 * dt : 4 * dt);
        close_ += clampTo((showing ? 1 : 0) - close_, -dt / 0.9, dt / 0.8);
        if (!showing && close_ <= 0) look_ = Everything;
        if (!up) return;

        if (on_ && m && m->goes == Stops) side_ = pick(*m, seen(s, 1));  // either way will do, so it goes with them
        const double side = sideOf(side_);
        const Seen v = seen(s, side);
        travel_ = s.travel;
        if (!on_ || since_ == 0 || turning_ != side_) twistWay_ = v.twistWay;  // the same way for the whole move, also past sideways and in a skid
        turning_ = side_;
        if (v.across > 0.3) hillSide_ = v.uphill ? side : -side;
        if (v.across > 0.2) backWay_ = v.backWay;
        if (v.speed > 1.5) standing_ = false;
        view_.good = false;
        if (m && on_) {
            since_ += dt;
            if (hops(s, dt)) {
                // Down and up again in one go is all of it.
                if (m->does == Crouches) { ++at_; m = &moves()[size_t(at_)]; since_ = 1; }
                popped_ = true;
            }
            const double worth = got_ ? 1 : m->does == Crouches ? s.coil > 0.6 : m->does == Hops ? popped_ : m->worth(v);
            view_.good = worth > 0;
            if (m->once && done_ + worth * dt >= m->need) got_ = true;
            if (worth > 0) { done_ += worth * dt; off_ = 0; }
            else { off_ += dt; if (off_ > 0.3 && !m->shown) done_ = std::max(0.0, done_ - 0.8 * dt); }
            // What is shown stays for as long as it takes to hear about it and look at it.
            if (done_ >= m->need && !speaking && since_ > (m->shown ? 2.6 : 0.6)) {
                after_ = m->after;
                const double pause = ++at_ < count() ? moves()[size_t(at_)].rest : -1;
                const bool more = at_ < count() && (pause == 0 || (moves()[size_t(at_)].shown && m->shown && pause < 0 && way_.empty()));
                on_ = false;
                chained_ = more;
                rest_ = more ? 0 : pause > 0 ? pause : m->shown ? 0.15 : 1.3;
                done_ = off_ = 0;
            }
            // Out of speed, so nothing that is asked now would work.
            stall_ = worth <= 0 && v.speed < (stall_ > 0 ? 2.0 : 1.5) && slow_ > 0.95 && m->goes != Stops && !got_ ? stall_ + dt : 0;
            if (on_ && stall_ > 0.6) { on_ = chained_ = false; rest_ = done_ = off_ = 0; wait_ = 1; }
        }
        if ((told_ -= dt) > 0) return;
        told_ = 0.1;
        tellMove(v);
    }

    // The ride's own picture, moved in to the part that is being shown. `at` is where the rider is drawn.
    template <class View> static View closeUp(const View& game, const State& s, const Vec3& at, const Course& course, Look look, double side, double much) {
        if (much <= 0 || look == Everything) return game;
        const Vec3 up = s.up;
        Vec3 way = onPlane(length(s.vel) > 0.5 ? s.vel : s.heading * double(s.travel), up);
        way = way * (1 / std::max(1e-6, length(way)));
        const Vec3 right = cross(up, way), toes = cross(up, s.heading) * side;
        Vec3 eye, target;
        double fov = 40;
        switch (look) {
        case Toes: case Heels:
            target = at + toes * 0.10 + s.heading * (0.16 * s.travel) + up * 0.14;
            eye = target + toes * 0.95 - way * 0.85 + up * 0.38;
            break;
        case Whole:
            target = at + up * 0.72;
            eye = target + right * 2.5 - way * 1.5 + up * 0.25;
            fov = 44;
            break;
        case Body:  // from behind, or right and left would change places
            target = at + up * 1.12;
            eye = target - way * 2.7 + right * 0.4 + up * 0.3;
            break;
        default:
            target = at + up * 0.12;
            eye = target - way * 1.55 + right * 1.05 + up * 1.6;
            fov = 46;
            break;
        }
        eye.z = std::max(eye.z, course.height(eye.x, eye.y) + 0.22);
        View v = game;
        const auto mid = [much](const Vec3& a, const Vec3& b) { return a + (b - a) * much; };
        v.eye = mid(game.eye, eye);
        v.target = mid(game.target, target);
        v.fov += (fov - v.fov) * much;
        v.roll *= 1 - much;
        return v;
    }

private:
    // Which side a move is for: its own, the other one from where they are heading, the one they are on already, or either.
    // Straight: down the hill, and no side to it.
    enum Goes { Fixed, Away, Along, Stops, Straight };
    enum Does { Rides, Crouches, Hops };  // what `worth` can't see
    struct Move {
        const char* key;             // of its words in the scene file
        bool shown;                  // in slow motion, close up. Otherwise ridden at full speed
        Look look;
        Side side;                   // for somebody who rides straight down, unless it is an edge's own
        Goes goes;
        const char* brief;
        double need;                 // s that it has to go well
        double (*worth)(const Seen&);
        const char* (*fix)(const Seen&);
        Does does = Rides;
        bool once = false;           // done the moment it works, with nothing to keep up
        double rest = -1;            // s before it, once the one ahead of it is done. 0: in the same moment
        const char* after = "";      // for its scene, once it is done
        bool soft = false;           // only in deep snow
    };

    // In the order they are taught. Each level only has what is the player's own to do.
    const std::vector<Move>& moves() const {
        static const auto turns = [](const Seen& v) { return v.uphill && v.across > 0.12 ? 1.0 : 0.0; };
        static const auto turned = [](const Seen& v) { return v.uphill && v.across > 0.4 && v.speed > 1 ? 1.0 : 0.0; };
        static const auto turnedFix = [](const Seen& v) -> const char* { return v.uphill && v.across > 0.4 ? nullptr : "Keep steering: {turn}."; };
        static const auto across = [](const Seen& v) { return v.uphill && v.across > 0.8 ? 1.0 : 0.0; };
        static const auto acrossFix = [](const Seen& v) -> const char* { return v.across > 0.8 && v.uphill ? nullptr : "All the way: {turn}."; };
        static const auto stopped = [](const Seen& v) { return v.across > 0.7 && v.speed < 0.6 ? 1.0 : 0.0; };
        static const auto stoppedFix = [](const Seen& v) -> const char* { return v.across < 0.8 ? "Turn it all the way across: {turn}, and hold." : nullptr; };
        static const auto leans = [](const Seen& v) { return v.lean > 0.12 ? 1.0 : 0.0; };
        static const auto leansFix = [](const Seen&) -> const char* { return "Bring your shoulders over: {lean}."; };
        // Medium: the edge comes by itself with the turn, and the body has to go along.
        static const auto together = [](const Seen& v) { return v.uphill && v.across > 0.25 && v.lean > 0.05 && std::fabs(v.lean - v.balanced) < 0.25 && v.speed > 1 ? 1.0 : 0.0; };
        static const auto togetherFix = [](const Seen& v) -> const char* {
            return v.across <= 0.25 || !v.uphill ? "Steer into it: {turn}." : v.lean < v.balanced ? "Lean with the turn: {lean}." : "Come up a little. You're leaning past the turn."; };
        static const auto leanedFix = [](const Seen& v) -> const char* { return v.across < 0.8 ? "Turn it all the way across: {turn}, and hold." : v.lean < v.balanced - 0.1 ? "Lean into the hill: {lean}." : nullptr; };
        // Expert: the player's own edge too.
        static const auto presses = [](const Seen& v) { return v.edge > 0.12 ? 1.0 : 0.0; };
        static const auto pressesFix = [](const Seen& v) -> const char* { return v.edge < -0.05 ? "Other foot weight. Press your {edge}." : "Squeeze gently: {edge}."; };
        static const auto both = [](const Seen& v) { return v.edge > 0.08 && v.lean > 0.08 ? 1.0 : 0.0; };
        static const auto bothFix = [](const Seen& v) -> const char* { return v.edge <= 0.08 ? "Keep some weight on your {edge}." : "Bring your body over with it: {lean}."; };
        static const auto held = [](const Seen& v) { return v.edge > 0.12 && v.skid < 0.5 && v.lean > 0.06 && std::fabs(v.lean - v.balanced) < 0.18 && v.speed > 1.5 ? 1.0 : 0.0; };
        static const auto heldFix = [](const Seen& v) -> const char* {
            return v.edge < 0 ? "Wrong edge. Press your {edge}." : v.skid >= 0.5 ? "It's sliding out. Ease off and start again."
                 : v.edge < 0.12 ? "More weight on your {edge}." : v.speed <= 1.5 ? "Too slow to hold an edge. Let it run."
                 : v.lean < v.balanced ? "The edge is pulling. Lean with it: {lean}." : "Too much lean. More {edge}, or come up a little."; };
        static const auto swings = [](const Seen& v) { return v.uphill && v.across > 0.5 ? 1.0 : 0.0; };
        static const auto swingsFix = [](const Seen& v) -> const char* { return v.edge < 0.05 ? "A little weight on your {edge} first, so it doesn't catch." : "Now bring it across: {turn}."; };
        static const auto halted = [](const Seen& v) { return v.uphill && v.across > 0.9 && v.speed < 0.6 ? 1.0 : 0.0; };
        static const auto haltedFix = [](const Seen& v) -> const char* {
            return !v.uphill || v.across < 0.9 ? (v.edge < 0.06 ? "Lightly press your {edge} first." : "Bring it across: {turn}.") : v.edge < 0.3 ? "Now more weight on your {edge}." : v.lean < v.balanced - 0.1 ? "Lean against the pull: {lean}." : nullptr; };

        static const std::vector<Move> beginner = {
            {"steer", true, Board, Heel, Away, "{Turn}.", 1.0, turns, turnedFix},
            {"turn", false, Everything, Heel, Away, "Make a turn. {Turn}, and hold it.", 0.5, turned, turnedFix},
            {"turn-back", false, Everything, Toe, Away, "Now the other way: {turn}.", 0.5, turned, turnedFix},
            {"brake", true, Board, Heel, Away, "{Turn}, all the way.", 0.8, across, acrossFix},
            {"stop", false, Everything, Heel, Stops, "Come to a stop: {turn}, all the way, and hold it.", 0.4, stopped, stoppedFix}};
        static const std::vector<Move> medium = {
            {"steer", true, Board, Heel, Away, "{Turn}.", 1.0, turns, turnedFix},
            {"lean", true, Body, Heel, Along, "{Lean}.", 1.0, leans, leansFix},
            {"turn", false, Everything, Heel, Away, "Put them together. {Turn} and {lean}.", 0.8, together, togetherFix},
            {"turn-back", false, Everything, Toe, Away, "Now the other way. {Turn} and {lean}.", 0.8, together, togetherFix},
            {"brake", true, Board, Heel, Away, "{Turn}, all the way.", 0.8, across, acrossFix},
            {"stop", false, Everything, Heel, Stops, "Come to a stop. {Turn}, hold it, and {lean} into the hill.", 0.4, stopped, leanedFix}};
        static const std::vector<Move> expert = {
            {"toes", true, Toes, Toe, Fixed, "Press your {edge}.", 1.0, presses, pressesFix},
            {"lean", true, Body, Toe, Fixed, "Hold your {edge} and {lean}.", 1.0, both, bothFix},
            {"toe-turn", false, Everything, Toe, Fixed, "Hold a turn on your {edge}. {Lean} to match.", 1.0, held, heldFix},
            {"heels", true, Heels, Heel, Fixed, "Press your {edge}.", 1.0, presses, pressesFix},
            {"heel-turn", false, Everything, Heel, Fixed, "Hold a turn on your {edge}. {Lean} to match.", 1.0, held, heldFix},
            {"twist", true, Board, Heel, Away, "Lightly press your {edge}, then {turn}.", 0.8, swings, swingsFix},
            {"stop", false, Everything, Heel, Stops, "Stop. Light {edge}, {turn} until you're across, then press harder.", 0.4, halted, haltedFix}};
        // On the way down. Beginners have nothing of their own to lean with.
        static const auto none = [](const Seen&) { return 0.0; };
        static const auto lowFix = [](const Seen&) -> const char* { return "Keep {jump} held down."; };
        static const auto hopFix = [](const Seen&) -> const char* { return "Hold {jump} till you're all the way down, then let go."; };
        static const auto front = [](const Seen& v) { return v.rear < -0.5 ? 1.0 : 0.0; };
        static const auto frontFix = [](const Seen&) -> const char* { return "Further forward: {front}."; };
        static const auto flicks = [](const Seen& v) { return v.uphill && v.rear < -0.4 && v.across > 0.55 ? 1.0 : 0.0; };
        static const auto flicksFix = [](const Seen& v) -> const char* { return v.rear >= -0.4 ? "Lean forward first: {front}." : "Quick now: {turn}."; };
        static const auto edgesFix = [](const Seen& v) -> const char* { return v.rear >= -0.4 ? "Lean forward first: {front}." : v.edge < 0.05 ? "A little weight on your {edge}, so it doesn't catch." : "Quick now: {turn}."; };
        static const auto sits = [](const Seen& v) { return v.back > 0.25 ? 1.0 : 0.0; };
        static const auto sitsFix = [](const Seen&) -> const char* { return "Lean back: {sit}."; };
        static const auto floats = [](const Seen& v) { return v.back > 0.15 && v.nose < 0.5 && v.speed > 1.5 ? 1.0 : 0.0; };
        static const auto floatsFix = [](const Seen& v) -> const char* { return v.nose > 0.15 || v.back < 0.25 ? "Nose is dipping. Further back: {sit}." : nullptr; };
        static const std::vector<Move> hop = {
            {"crouch", true, Whole, Heel, Straight, "Hold {jump} to get low.", 0.8, none, lowFix, Crouches},
            {"hop", false, Everything, Heel, Straight, "Now let go of {jump}!", 0.01, none, hopFix, Hops, true, 0},
            {"hop-again", false, Everything, Heel, Straight, "One more. Hold {jump}, then let go.", 0.01, none, hopFix, Hops, true, 1.2, "hopped"}};
        static const auto withLean = [](const char* out, const char* back, const char* (*tip)(const Seen&)) {
            std::vector<Move> all = hop;
            all.insert(all.end(), {
                {"front", true, Whole, Heel, Straight, "Lean onto your front foot: {front}.", 0.8, front, frontFix},
                {"flick", false, Everything, Heel, Away, out, 0.03, flicks, tip, Rides, true, 0},
                {"flick-back", false, Everything, Toe, Away, back, 0.03, flicks, tip, Rides, true, 0.5, "flicked"},
                {"back", true, Whole, Heel, Straight, "Lean back: {sit}.", 0.8, sits, sitsFix, Rides, false, -1, "", true},
                {"float", false, Everything, Heel, Straight, "Stay back and let it float.", 1.2, floats, floatsFix, Rides, false, 0, "floated", true}});
            return all;
        };
        static const std::vector<Move> hopLean = withLean("Stay forward and flick the tail out: {turn}.", "Now the other way: {front} and {turn}.", flicksFix),
            hopLeanEdge = withLean("Stay forward, lightly press your {edge}, and flick the tail out: {turn}.", "Other way: {front}, light {edge}, and {turn}.", edgesFix);
        if (!way_.empty()) return planned_ == Helper::Beginner ? hop : planned_ == Helper::Medium ? hopLean : hopLeanEdge;
        return planned_ == Helper::Beginner ? beginner : planned_ == Helper::Medium ? medium : expert;
    }

    const Taught* stretch(int i) const { if (i < count()) for (const Taught& t : way_) if (!std::strcmp(t.key, moves()[size_t(i)].key)) return &t; return nullptr; }
    // Lets go of what is behind them, or takes too long, and comes to deep snow when they do.
    void place(const State& s, bool soft, double dt) {
        const auto drop = [this] { ++at_; on_ = chained_ = got_ = popped_ = false; rest_ = 0.5; done_ = off_ = wait_ = stall_ = 0; };
        softFor_ = soft ? std::min(1.0, std::max(0.0, softFor_) + dt) : std::max(-1.0, std::min(0.0, softFor_) - dt);
        const double x = s.pos.x;
        const auto deep = [&](int i) { return i < count() && moves()[size_t(i)].soft; };
        if (softFor_ > 0.25 && !deep(at_)) {
            int i = at_;
            while (i < count() && !deep(i)) ++i;
            if (const Taught* t = stretch(i); t && x > t->from) { at_ = i - 1; drop(); }
        }
        if (on_ && deep(at_) && softFor_ < -0.8) { on_ = chained_ = false; rest_ = done_ = 0; }
        // What begins at one place belongs together, so the rest of it goes as well.
        while (!finished()) {
            const Taught* t = stretch(at_);
            if (t && x <= t->until + (on_ ? 40 : 0) && !(on_ && since_ > patience)) break;
            const double from = t ? t->from : -1;
            do drop(); while (stretch(at_) && stretch(at_)->from == from);
        }
        const Taught* t = stretch(at_);
        due_ = t && x > t->from && (!deep(at_) || softFor_ > 0.25);
    }
    // Whether the legs have just thrown them off the snow, from far enough down.
    bool hops(const State& s, double dt) {
        const bool up = s.airborne && s.hopped, just = up && !flew_;
        flew_ = up;
        if (just && low_ > 0.5) { low_ = 0; return true; }
        if (!s.airborne) low_ = std::max(s.coil, low_ * std::exp(-dt / 0.3));  // straight again by the time they are up
        return false;
    }

    // Round past sideways is still turned all the way.
    Seen seen(const State& s, double side) const { Seen v = see(s, side); if (v.over) v.across = std::max(v.across, 1.5); return v; }
    // How far they are turned toward the right of the hill, a moment from now. `v` is seen for the right.
    static double headed(const Seen& v) { return (v.uphill ? v.across : -v.across) + 0.25 * clampTo(v.turning, -2, 2); }
    // Whether somebody could do it from where they are. They need less speed for it the longer it takes them.
    bool ready(const Move& m, const Seen& v) const {
        if (m.goes == Stops && v.across > 0.6 && !standing_) return true;  // as good as stopping already
        if (v.speed < std::max(2.6, 4.2 - 0.3 * wait_)) return false;
        if (m.goes == Straight) return v.across < 0.6;
        if (m.goes != Fixed) return planned_ != Helper::Expert || v.across < 0.35;  // their own edges have to change over first
        return v.across < 0.35 || (v.across < 0.9 && v.uphill == (sideOf(m.side) > 0));  // an edge that is downhill would catch
    }
    Side pick(const Move& m, const Seen& v) const {
        if (m.goes == Fixed || m.goes == Straight) return m.side;
        const double now = headed(v), enough = m.goes == Stops ? 0.5 : 0.15;
        const Side right = sideOf(Heel) > 0 ? Heel : Toe, left = right == Heel ? Toe : Heel;
        if (std::fabs(now) < enough) return m.goes == Away ? (side_ == Heel ? Toe : Heel) : side_;
        return (now > 0) == (m.goes == Away) ? left : right;
    }

    void tellMove(const Seen& v) {
        // Somebody who has stopped, or just got up, has to get going before anything else can work.
        const bool stop = !finished() && on_ && moves()[size_t(at_)].goes == Stops;
        still_ = v.speed < 1 && !stop && slow_ > 0.95 && (way_.empty() || busy()) ? still_ + 0.1 : 0;
        const bool waits = !finished() && !on_ && wait_ > 0.5 && (way_.empty() || due_), slow = v.speed < 2.6;
        // One thing at a time: the way downhill is the same advice at any speed, so its words stay until it is taken, and nothing
        // changes over a moment's skid.
        const bool turned = v.across > (tip_ == Go || tip_ == Straighten ? 0.3 : 0.4);
        const Tip fits = still_ > 1.2 || (standing_ && v.speed < 1 && way_.empty()) ? Go : !waits ? None : !turned ? Run : tip_ == Go || tip_ == Straighten ? tip_ : slow ? Go : Straighten;
        const std::string text = fits == None ? "" : fits == Run ? "Let it run till you pick up a little speed." : fill(fits == Straighten ? "Straighten out first: {back}."
                               : planned_ == Helper::Expert ? "To get moving, lightly press your {hill}, then point it downhill: {back}." : "To get moving, point it downhill: {back}.", Heel);
        tipFor_ += 0.1;
        tipSoon_ = text == brief_ ? 0 : tipSoon_ + 0.1;
        if (tip_ == None || fits == None || (tipSoon_ > 0.5 && tipFor_ > 0.8)) {
            if (fits != None && (tip_ == None || text != brief_)) { brief_ = text; tipFor_ = tipSoon_ = 0; }
            tip_ = fits;
        }
        if (tip_ != None) { fixText_.clear(); return; }
        if (finished() || !on_) { brief_.clear(); fixText_.clear(); fix_ = nullptr; return; }
        const Move& m = moves()[size_t(at_)];
        brief_ = m.goes == Stops && done_ >= m.need ? "That's it. You've stopped." : got_ ? "That's it." : fill(m.brief, side_);  // Walt may still be talking
        const char* want = off_ > 2.2 && since_ > 4 ? m.fix(v) : nullptr;
        if (view_.good || since_ < 4) { fix_ = nullptr; fixText_.clear(); }
        else if (want && (fixFor_ += 0.1) > 1.1) { fix_ = want; fixText_ = fill(want, side_); fixFor_ = 0; }
    }

    static double clampTo(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double ease(double t) { t = clampTo(t, 0, 1); return t * t * (3 - 2 * t); }

    std::vector<Taught> way_;
    const char* after_ = "";               // what was learned last, for its scene
    bool due_ = false;                     // they are where the next one is taught
    double softFor_ = 0;                   // s in deep snow, below 0 out of it
    bool got_ = false, popped_ = false, flew_ = false;  // it worked once. They hopped, and are still up from it
    double low_ = 0;                       // how far down for a jump they were a moment ago
    int at_ = 0, planned_ = Helper::Expert;
    bool on_ = false;                      // the move at_ is being done now
    bool chained_ = false;                 // and follows the last one in the same slow moment
    Side side_ = Toe;                      // it is for, or the last one was
    Side turning_ = Toe;                   // and the one that twistWay_ was found for
    double wait_ = 0, stall_ = 0;          // s that it has been waiting for them to be ready, and that they have had no speed in it
    enum Tip { None, Go, Straighten, Run } tip_ = None;  // what to do before anything else can start
    double tipFor_ = 0, tipSoon_ = 0;      // s that it has been shown, and that another would fit better
    bool seen_ = false;                    // and has been shown for long enough
    double slow_ = 1, close_ = 0, rest_ = 0, since_ = 0, told_ = 0;
    Look look_ = Everything;
    double lookSide_ = 1;
    std::string brief_;
};

}  // namespace board
