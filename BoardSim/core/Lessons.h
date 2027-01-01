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
#include "StickLean.h"
#include <string>

namespace board {

enum class Device { Keyboard, PlayStation, Xbox, Nintendo };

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
    NoseUnder,     // the nose went under in deep snow
    HalfSpin,      // came down from a spin with the board across
};

struct LessonStart {
    CourseId course = CourseId::BunnyHill;
    double steepness = 1;      // passed to Course
    double x = 20, y = 0;      // metres
    Vec3 heading{1, 0, 0};     // lay it on the slope with onPlane
    double speed = 0;          // m/s
};

// So far above the lip of a gap to start again. Where another gap lies in that stretch they stand below that one, and what is missing
// of the run-up they get as speed: put above it, they would have to clear that one first, and put into it they would only fall again.
inline void standAbove(LessonStart& to, const Course& course, const Notch& gap, double runUp) {
    to.x = gap.x - runUp;
    double below = to.x;
    for (const Notch& n : course.notches()) if (n.x < gap.x) below = std::max(below, n.x + n.gap + 14);
    to.speed = std::sqrt(to.speed * to.speed + 2 * 1.5 * (below - to.x));
    to.x = below;
}

// Something to draw on the snow, in metres.
struct LessonMark {
    enum Kind { StopBox, Gate, Line } kind;  // a line is painted across the hill
    double x, y;               // centre
    double length, width;      // down the hill, across it
};

struct LessonView {
    const char* title = "";
    const char* say = "";      // what to do now. Controls stand in square brackets, such as [L2]
    const char* brief = "";    // the same in a few words, for a quiet screen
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
    enum Id { Glide, HeelSlide, ToeSlide, Leaf, Stop, HoldHeel, HoldToe, Garland, Link, Scrub, StopBox, Deep, Slow, Steep, Save, Catch, Soft, Flick, Light, Trees, GetUp, Hop, Count };  // stars are kept by number: add new ones at the end

    bool goofy = false;
    Device device = Device::Keyboard;
    const StickLean* stick = nullptr;  // which way the stick leans; without it, sideways is across the board
    int best[Count] = {};      // most stars so far; 0 not passed yet. The host may keep these

    static const char* titleOf(int i) { return plan(i).title; }
    static CourseId courseOf(int i) { return plan(i).course; }
    static const char* teaches(int i) { return plan(i).teaches; }
    static Rating ratingOf(int i) {
        switch (i) {
        case Glide: case HeelSlide: case ToeSlide: case Stop: case HoldHeel: case HoldToe: case GetUp: return Rating::Green;
        case Leaf: case Garland: case Link: case Scrub: case StopBox: case Hop: return Rating::Blue;
        default: return Rating::Black;
        }
    }

    int current() const { return id_; }
    bool running() const { return id_ >= 0 && !view_.passed && !view_.failed; }

    void leave() { id_ = -1; view_ = {}; }
    void choose(int i) { id_ = std::max(0, std::min(int(Count) - 1, i)); misses_ = 0; begin(); }
    void retry() { if (id_ >= 0) begin(); }
    void next() { choose(id_ + 1 < Count ? id_ + 1 : 0); }
    // Carries on from an earlier copy of itself. A plain copy will not do, because the view
    // points at texts inside the one it was copied from. What was learned since then stays.
    void resume(const Lessons& then) {
        const int misses = misses_;
        const Device hands = device;
        const StickLean* const how = stick;
        int stars[Count];
        std::copy(std::begin(best), std::end(best), stars);
        *this = then;
        misses_ = misses;
        device = hands;
        stick = how;
        std::copy(std::begin(stars), std::end(stars), best);
        if (id_ < 0) return;
        filled_ = 0;
        speak(plan(id_).step[view_.step]);
        if (view_.failed) { view_.result = resultText_.c_str(); view_.tip = tipText_.c_str(); }
        if (view_.failed || view_.passed) view_.fix = "";
    }

    LessonStart start() const {
        const Plan& p = plan(std::max(0, id_));
        LessonStart at;
        at.course = p.course;
        at.steepness = p.steepness;
        at.x = p.x;
        at.y = levelOf(p.course).layout().route(p.x) + p.y * (goofy && id_ != Trees ? -1 : 1);  // the trees stand where they stand
        at.speed = ridePace * p.speed * (1 - 0.1 * easier());
        if (p.across) at.heading = {0, sideOf(p.step[0].side), 0};
        return at;
    }

    int markCount() const { return id_ == StopBox ? 1 : id_ == Hop ? hopLines : 0; }
    LessonMark mark(int i) const {
        if (id_ == Hop) return {LessonMark::Line, lineAt(i), 0, hopLine, 14};
        return {LessonMark::StopBox, start().x + boxFrom + boxLength / 2, 0, boxLength, 14};
    }

    const LessonView& view() const { return view_; }

    // Call once after each simulation step.
    void update(const State& s, double dt) {
        // Back on their feet where they fell: the step they were on starts again from there.
        if (view_.failed && fell_ && s.fall == Fall::None) carryOn();
        if (!running()) return;
        const Plan& p = plan(id_);
        const Step* step = &p.step[view_.step];
        const Seen v = see(s, sideOf(step->side));
        travel_ = s.travel;
        twistWay_ = v.twistWay;
        if (v.across > 0.3) hillSide_ = v.uphill ? sideOf(step->side) : -sideOf(step->side);
        if (v.across > 0.2) backWay_ = v.backWay;  // nearly straight, the word would flip back and forth
        remember(s, dt);
        if (id_ == Hop) followJump(s, dt);
        time_ += dt;
        if (!placed_) { from_ = s.pos; lane_ = levelOf(p.course).layout().route(p.x); placed_ = true; }

        if (s.fall != Fall::None) {
            if (id_ == GetUp) { lying(s, dt); return; }
            if (step->wantsFall && s.fall == Fall::CaughtEdge) { pass(); return; }
            fail(blame(s));
            fell_ = true;
            return;
        }
        const double down = s.pos.x - from_.x;
        if (v.speed > p.tooFast) { fail(Fault::TooFast); return; }
        if (down > p.room || std::fabs(s.pos.y - lane_) > Layout{}.side - 5) { fail(Fault::RanOut); return; }
        if (id_ == StopBox && down > boxFrom + boxLength) { fail(Fault::RanOut); return; }

        // How this moment counts.
        const double worth = worthNow(*step, v, down);
        if (v.speed > 1) standing_ = false;
        still_ = !p.across && !standing_ && v.speed < 0.4 && worth <= 0 ? still_ + dt : 0;
        if (still_ > (id_ == StopBox ? 8 : 4)) { fail(Fault::Stalled); return; }
        view_.good = worth > 0;
        if (step->need > 0) {
            const double need = step->need * (1 - 0.2 * easier());
            if (worth > 0) { done_ += worth * (step->hold ? dt : ridePace * dt); off_ = 0; }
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
            hop_ = {};
            fixText_.clear(); fix_ = nullptr; stepFor_ = 0;
            step = &p.step[view_.step];
        }
        coach(*step, see(s, sideOf(step->side)), s, dt);
        speak(*step);
    }

protected:  // School.h teaches with the same eyes and words
    // How long advice waits and stays, in seconds. Longer is easier to read but comes too late to
    // help; these were picked by comparing how many simulated beginners get through each lesson.
    static constexpr double settling = 0.8;   // the opening words stand alone at first
    static constexpr double patient = 0.75;   // a mistake has to last this long
    static constexpr double readable = 1.1;   // a line stays up at least this long, unless balance is going
    static constexpr double heard = 0.6;      // the same for a line about balance, which may be wrong a moment later
    static constexpr double crossing = 0.6;   // a new step is quiet about balance while the edges change
    static constexpr double boxFrom = 24, boxLength = 10;
    static constexpr double hopLine = 1.2, hopFirst = 28, hopApart = 24;  // painted lines to hop over, m
    static constexpr int hopLines = 6;
    enum Side { Heel = 1, Toe = -1 };

    // The ride as this step sees it. Positive is toward the edge the step wants. Speeds are in the ride's own time,
    // as are those in the plans below, so a lesson asks for the same riding whatever `ridePace` is.
    struct Seen {
        double edge, lean, target, balanced;  // target is where the body is on its way to
        double across;          // 0 pointing downhill, pi/2 straight across
        bool uphill;            // the wanted edge is on the uphill side
        bool over;              // turned past across, so the leading end points up the hill
        double speed, downhill; // m/s, like all speeds here in the ride's own time (Tuning::pace)
        double drift;           // m/s across the hill, toward where the nose points with the wanted edge uphill
        double skid, strain;
        double turning;         // rad/s toward the wanted side
        double twistWay;        // twist that brings the wanted edge uphill
        double backWay;         // twist that points the leading end downhill
        double back;            // 0 centred, 1 sitting back as far as it goes, below 0 forward
        double rear;            // the same for the feet: 1 all on the back one, below 0 on the front one
        double nose;            // how plainly the leading tip can be felt going under, 0 to 1
    };
    struct Step {
        const char* brief;
        const char* say;
        Side side;
        double need;            // how much is needed: seconds or metres. 0 means `worth` is the progress itself
        bool hold;              // has to be kept up; letting go loses it again
        double (*worth)(const Seen&);       // how much this moment counts, per second
        const char* (*fix)(const Seen&);    // what is missing when it does not count
        double edgeFrom = 0, edgeTo = 0;    // the edge to aim for, rad
        bool wantsFall = false;
        bool early = false;                 // `fix` has something to say before the step stops counting
        bool fallen = false;                // starts lying in the snow, and is done once the rider stands
    };
    struct Plan {
        const char* title;
        const char* teaches;
        const char* learned;
        double steepness, speed;
        bool across;            // starts across the hill, wanted edge uphill
        double tooFast, room;   // m/s, m
        int steps;
        Step step[5];
        CourseId course = CourseId::BunnyHill;
        double x = 20;          // m down the course where it starts
        double y = 0;           // m to the side of the middle that a heel edge turns away from
    };

    // Words in braces are filled in for the device, the stance and the way the board is running:
    // {edge} the foot weight this step wants, {other} the opposite one, {lean} leaning toward the
    // wanted edge, {away} leaning off it, {turn} twisting the board across, {far} on past it, {back} twisting it downhill,
    // {sit} the control for sitting back, {rise} for coming forward again,
    // {front} for pressing the front foot and {rear} the back one, which stay the same while the tail swings, {up} for getting up,
    // {hill} the foot weight on the uphill side, whichever that is, {jump} the jump button, {wind} winding up for a spin.
    static const Plan& plan(int i) {
        static constexpr double wide = 0.96;  // rad across the hill that counts as sideways
        static const auto sideways = [](const Seen& v) { return v.uphill && v.across > wide; };
        // Shared pieces of lessons that come once for each edge.
        static const auto stand = [](const Seen& v) { return v.uphill && v.edge > 0.15 && v.speed < 0.4 ? 1.0 : 0.0; };
        static const auto standFix = [](const Seen& v) -> const char* {
            return !v.uphill || v.across < 0.9 ? "Nose is dropping. Press your {edge} and {turn} to bring it back across." : v.edge < 0.15 || v.speed > 0.5 ? "More weight on your {edge} until you stand still." : "Keep that weight on. Let it settle."; };
        static const auto slip = [](const Seen& v) { return sideways(v) && v.edge > -0.02 && v.speed > 0.3 && v.speed < 3 ? v.downhill : 0.0; };
        static const auto slipFix = [](const Seen& v) -> const char* {
            return !v.uphill || v.across < 1.15 ? v.edge < 0.08 ? "Nose is dropping. Lightly press your {edge} and {turn} to bring it back." : "Nose is dropping. {Turn} to bring it back across."
                 : v.speed >= 3 ? "Too fast. More weight on your {edge}."
                 : v.speed <= 0.3 ? "Ease off your {edge} until it starts to slide." : nullptr; };
        static const auto brakeFix = [](const Seen& v) -> const char* {
            return v.over && v.speed > 0.8 ? "Turned too far. {Turn} a touch."
                 : !sideways(v) ? "Bring the board across: {turn} with your {edge} pressed." : v.edge < 0.3 ? "More weight on your {edge}." : v.lean < v.balanced - 0.1 ? "Lean against the pull: {lean}." : nullptr; };
        static const auto halt = [](const Seen& v) { return sideways(v) && v.speed < 0.5 ? 1.0 : 0.0; };
        static const auto carve = [](const Seen& v) { return v.edge > 0.12 && v.skid < 0.4 && v.turning > 0.03 && v.speed > 1.5 ? 1.0 : 0.0; };
        // Round as far as it goes, or with no speed left to turn with. More of the same can't help then.
        static const auto spent = [](const Seen& v) -> const char* {
            return v.uphill && (v.over || v.across > (v.speed <= 2 ? 0.8 : 1.25)) ? "You're all the way across. Stay light on your {edge} and point it back downhill: {back}." : nullptr; };
        static const auto carveFix = [](const Seen& v) -> const char* {
            if (const char* first = spent(v)) return first;
            return v.edge < 0 ? "Wrong edge. Press your {edge}."
                 : v.skid >= 0.4 ? "Edge washed out. Ease off and let the board point where it's going."
                 : v.edge < 0.12 ? "More weight on your {edge}." : v.speed <= 1.5 ? "Too slow to hold an edge. Let it run." : v.turning <= 0.03 ? "More weight on your {edge}. It's barely turning." : nullptr; };
        // The same, with a body that leans as far as the edge pulls. That match is what holding an edge is.
        static const auto held = [](const Seen& v) { return carve(v) > 0 && v.lean > 0.08 && std::fabs(v.lean - v.balanced) < 0.16 ? 1.0 : 0.0; };
        static const auto heldFix = [](const Seen& v) -> const char* {
            if (const char* first = carveFix(v)) return first;
            return v.target < std::max(0.1, v.balanced - 0.1) ? "Edge holds, but you're standing tall. Lean with it: {lean}."
                 : v.target > v.balanced + 0.1 ? "Too much lean for this edge. More weight on your {edge}, or come up a bit." : nullptr; };
        static const auto flat = [](const Seen& v) { return std::fabs(v.edge) < 0.08 && std::fabs(v.lean - v.balanced) < 0.2 ? 1.0 : 0.0; };
        static const auto flatFix = [](const Seen& v) -> const char* { return std::fabs(v.edge) >= 0.08 ? "Take the weight off your feet." : "Stand back up straight."; };
        // Down to walking pace while the edge scrapes. Coming to rest counts too.
        static const auto scrub = [](const Seen& v) { return v.uphill && (v.skid > 0.5 || v.speed < 3) ? 1 - (v.speed - 3) / 4 : 0.0; };
        static const auto scrubFix = [](const Seen& v) -> const char* {
            return v.over && v.speed > 1.5 ? "Turned too far. {Turn} a touch."
                 : !v.uphill || v.across < 0.5 ? "Turn further across: press your {edge} and {turn}."
                 : v.edge < 0.1 ? "Press your {edge} before you catch your downhill edge."
                 : v.skid < 0.5 ? (v.speed > 3 ? "It's carving, not skidding. Lighter on your {edge}, and {turn} a touch." : nullptr)
                 : v.edge < 0.34 ? "More weight on your {edge} to scrub harder."
                 : v.lean < v.balanced - 0.2 ? "Lean against the pull: {lean}." : nullptr; };
        static const auto calm = [](const Seen& v) { return std::fabs(v.edge) < 0.12 && std::fabs(v.lean) < 0.12; };
        static const auto release = [](const Seen& v) { return v.across < 0.6 && v.skid < 0.5 ? std::min(calm(v) ? 1.0 : 0.95, v.speed / 5) : 0.0; };
        static const auto releaseFix = [](const Seen& v) -> const char* { return v.edge > 0.2 ? "Lighter on your {edge} and the nose will drop." : v.across >= 0.6 ? "Stay light on your {edge} and gently {back}. Flat base sideways will catch an edge." : calm(v) ? nullptr : "Now go flat, and stand up straight."; };
        static const auto deep = [](const Seen& v) { return v.edge > 0.42 && v.skid < 0.4 && v.speed > 2 ? 1.0 : 0.0; };
        static const auto deepFix = [](const Seen& v) -> const char* {
            if (v.speed <= 2) if (const char* first = spent(v)) return first;  // at speed a deep turn is round soon anyway
            return v.skid >= 0.4 ? "Edge washed out. Ease off and start again." : v.lean < v.balanced - 0.05 || v.lean < 0.15 ? "Lean in further: {lean}." : "Deeper. {Lean} and press your {edge} harder together."; };
        static const auto across = [](const Seen& v) { return v.uphill ? v.across / 1.05 : 0.0; };
        // Before a scrape the edge has to come loose as well, which only a light one does.
        static const auto loosen = [](const Seen& v) { return v.uphill ? std::min(v.skid > 0.5 || v.speed < 3 ? 1.0 : 0.9, v.across / 1.05) : 0.0; };
        static const auto acrossFix = [](const Seen& v) -> const char* {
            return v.over && v.speed > 1.5 ? "Turned too far. {Turn} a touch."
                 : v.edge > 0.26 && v.skid < 0.5 ? "Lighter on your {edge}, and keep twisting until it's across: {turn}."
                 : v.edge < 0.06 ? "Press your {edge} lightly first. Twist does little on a flat base." : v.lean < 0.05 ? "Lean a little with it: {lean}." : v.across > 0.96 ? nullptr : "Twist until it's across: {turn}."; };

        // Swinging the tail about the front foot. Only that turns the board so far, so quickly.
        static const auto flickOut = [](const Seen& v) { return v.uphill && v.rear < -0.4 ? v.across / 0.6 : 0.0; };
        static const auto flickOutFix = [](const Seen& v) -> const char* {
            return v.rear >= -0.4 ? "Back onto your front foot first: {front}." : v.edge < 0.05 ? "Lightly press your {edge} so it doesn't catch."
                 : v.across < 0.5 ? "Faster. Flick it: {turn}." : nullptr; };
        static const auto flickBack = [](const Seen& v) { return v.across < 0.35 && std::fabs(v.edge) < 0.12 ? 1.0 : 0.0; };
        static const auto flickBackFix = [](const Seen& v) -> const char* {
            return v.across > 0.4 ? (v.rear >= -0.4 ? "Back onto your front foot: {front}." : "Flick it straight: {back}.") : std::fabs(v.edge) > 0.1 ? "Take all the weight off your {edge}." : nullptr; };

        static const Plan plans[Count] = {
            {"Let it run", "Riding a flat base", "A flat base just wants to run straight.",
             1, 1.5, false, 12, 60, 1,
             {{"Just stand.", "Hands off. Stand flat and let it run.", Heel, 20, false, [](const Seen& v) { return std::fabs(v.edge) < 0.12 && v.across < 0.5 ? v.speed : 0.0; }, flatFix}}},

            {"Slide on your heels", "Speed control with foot weight", "Your heels are the brakes. Heavy is slow, light is fast.",
             1.5, 0, true, 6, 45, 3,
             {{"Settle on your {edge}.", "Press your {edge} to stand still on the slope.", Heel, 1.2, true, stand, standFix, 0.2, 0.7},
              {"Ease off. Let it slide.", "Ease off your {edge} until it slides sideways.", Heel, 4, false, slip, slipFix, 0.04, 0.3, false, true},
              {"And hold.", "Press your {edge} again to stop.", Heel, 0.5, true, halt, brakeFix, 0.3, 0.9}}},

            {"Slide on your toes", "Same brake, facing uphill", "Same move on your other edge. Either one can hold you.",
             1.5, 0, true, 6, 45, 3,
             {{"Settle on your {edge}.", "Press your {edge} to stand still on the slope.", Toe, 1.2, true, stand, standFix, 0.2, 0.7},
              {"Ease off. Let it slide.", "Ease off your {edge} until it slides sideways.", Toe, 4, false, slip, slipFix, 0.04, 0.3, false, true},
              {"And hold.", "Press your {edge} again to stop.", Toe, 0.5, true, halt, brakeFix, 0.3, 0.9}}},

            {"Falling leaf", "Steering a side-slip", "Point either end slightly downhill and drift that way, holding one edge the whole time.",
             1.5, 0, true, 6, 70, 2,
             {{"Light on your {edge}. Drift.", "Lightly press your {edge}, then {back} a touch to drift toward the nose.", Heel, 3, false,
               [](const Seen& v) { return v.uphill && v.edge > 0.03 && v.across > 0.65 ? std::max(0.0, v.drift) : 0.0; },
               [](const Seen& v) -> const char* { return v.edge <= 0.03 ? "Keep some weight on your {edge}." : v.speed > 2.6 ? "Too fast. More weight on your {edge}." : !v.uphill ? "Bring the board back across: {turn}." : v.speed < 0.3 || v.edge > 0.35 ? "Lighter on your {edge}. You want to slide, not lock in." : v.across > 1.35 ? "Let the nose point downhill: {back} a touch."
                    : v.across < 1 ? "That's enough. Hold it there: {turn} a touch." : nullptr; }, 0.08, 0.35, false, true},
              {"Now the other way.", "Lightly press your {edge}, and {far} a touch at a time until the tail points down.", Heel, 3, false,
               [](const Seen& v) { return v.uphill && v.edge > 0.03 ? std::max(0.0, -v.drift) : 0.0; },
               [](const Seen& v) -> const char* { return v.edge <= 0.03 ? "Keep some weight on your {edge}." : v.speed > 2.6 ? "Too fast. More weight on your {edge}." : v.edge > 0.35 ? "Lighter on your {edge}. You want to slide, not lock in." : v.speed < 0.3 ? "Ease off your {edge} a little." : v.over ? nullptr : "Bring the tail down: {far} a touch."; }, 0.08, 0.35}}},

            {"Stop", "Turning across the hill to stop", "Light edge, turn across, then press. That'll stop you anywhere.",
             1.25, 2.5, false, 11, 90, 3,
             {{"Let it run.", "Stand flat and pick up some speed.", Heel, 0, false, [](const Seen& v) { return v.speed / 4; }, flatFix},
              {"Light {edge}. Turn across.", "Lightly press your {edge} and {lean}, then {turn} until the board's across.", Heel, 0, false, across, acrossFix, 0.08, 0.24},
              {"Press, and hold.", "Press your {edge} harder and keep leaning until you stop.", Heel, 0.4, true, halt, brakeFix, 0.3, 0.9}}},

            {"Hold a heel edge", "Matching lean to edge", "The edge pulls and your lean balances it out. Get it right and it feels like nothing.",
             1, 4.5, false, 13, 90, 2,
             {{"Lean and {edge} together.", "Press your {edge} gently and {lean} to match. Hold it.", Heel, 2, true, held, heldFix, 0.18, 0.45},
              {"Let both go.", "Let both go together and ride away flat.", Heel, 0.6, true, flat, flatFix}}},

            {"Hold a toe edge", "Matching lean to edge", "Both edges work the same. Now you can turn either way.",
             1, 4.5, false, 13, 90, 2,
             {{"Lean and {edge} together.", "Press your {edge} gently and {lean} to match. Hold it.", Toe, 2, true, held, heldFix, 0.18, 0.45},
              {"Let both go.", "Let both go together and ride away flat.", Toe, 0.6, true, flat, flatFix}}},

            {"Garland", "Starting and ending a turn on one edge", "In and out of the same edge, whenever you want. Next up, linking turns.",
             1, 4, false, 13, 150, 3,
             {{"Turn on your {edge}.", "Gently press your {edge} and {lean} until you're heading across the hill.", Heel, 0, false, [](const Seen& v) { return v.uphill && v.edge > 0.1 ? v.across / 0.6 : 0.0; },
               [](const Seen& v) -> const char* { return v.edge > 0 && v.edge < 0.22 && v.skid < 0.4 && v.turning < 0.12 ? "More weight on your {edge}. It's turning, but slowly." : v.edge > 0.12 ? nullptr : carveFix(v); }, 0.2, 0.45, false, true},
              {"Flat. Let the nose drop.", "Let both go together. A flat base turns downhill by itself.", Heel, 0, false, [](const Seen& v) { return std::fabs(v.edge) < 0.08 ? 1.3 - v.across : 0.0; }, flatFix},
              {"And again.", "Again, gently press your {edge} and {lean}.", Heel, 0.8, true, carve, carveFix, 0.18, 0.45}}},

            {"Link your turns", "Changing edges", "Up through flat, then over to the new edge. That's riding.",
             1, 4.5, false, 14, 180, 4,
             {{"{Edge}.", "Gently press your {edge} and {lean}.", Heel, 0.8, true, carve, carveFix, 0.18, 0.45},
              {"Over to your {edge}.", "Come up to flat, then {lean} and gently press your {edge}.", Toe, 0.8, true, carve, carveFix, 0.18, 0.45},
              {"And back.", "Up to flat again, then {lean} and gently press your {edge}.", Heel, 0.8, true, carve, carveFix, 0.18, 0.45},
              {"Once more.", "Once more. Up to flat, then {lean} and gently press your {edge}.", Toe, 0.8, true, carve, carveFix, 0.18, 0.45}}},

            {"Scrub your speed", "Scrubbing speed without stopping", "Scrub speed off, then ride on. Steeps just got a lot easier.",
             1.5, 4.5, false, 14, 130, 5,
             {{"Light {edge}. Turn across.", "Lightly press your {edge} and {lean}, then {turn} until the board's across.", Heel, 0, false, loosen, acrossFix, 0.08, 0.22, false, true},
              {"Now scrub.", "Press your {edge} harder and keep leaning. Feel it scrub.", Heel, 0, false, scrub, scrubFix, 0.38, 0.8, false, true},
              {"Let it run again.", "Ease off to a light {edge} and stand up with it, then {back} gently until the nose drops.", Heel, 0, false, release, releaseFix},
              {"Light {edge}. Turn across.", "Other side. {Lean} and lightly press your {edge}, then {turn} until the board's across.", Toe, 0, false, loosen, acrossFix, 0.08, 0.22, false, true},
              {"And scrub.", "Press your {edge} harder and keep leaning.", Toe, 0, false, scrub, scrubFix, 0.38, 0.8, false, true}}},

            {"Stop in the box", "Choosing where you stop", "You picked your spot and parked it.",
             0.7, 2, false, 11, 90, 1,
             {{"Stop in the box.", "Ride down and stop inside the box. Start turning before you get there.", Heel, 0.4, true, nullptr, nullptr}}},

            {"Lean on it", "A deep edge needs a deep lean", "Deep edge, deep lean. That push you feel is the carve holding you up.",
             1.25, 6, false, 17, 160, 2,
             {{"Lean in. Deeper {edge}.", "{Lean} and press your {edge} together, deeper than before.", Heel, 1, true, deep, deepFix, 0.42, 0.75},
              {"Now your {edge}.", "Come up to flat, then {lean} and press your {edge} to match.", Toe, 1, true, deep, deepFix, 0.42, 0.75}}},

            {"Steep and slow", "Getting down anything", "No matter how steep, you can always side-slip down slowly.",
             2.25, 0, true, 9, 90, 1,
             {{"Slow on your {edge}.", "Press your {edge} and {lean} into the hill. Side-slip down slowly, board across.", Heel, 30, false,
               [](const Seen& v) { return sideways(v) && v.edge > 0.05 && v.speed < 5 ? v.downhill : 0.0; },
               [](const Seen& v) -> const char* {
                   return v.speed > 3 ? "Too fast. More weight on your {edge}."
                        : v.over ? "Turned too far. {Turn} a touch." : !v.uphill || v.across < 1.15 ? "Nose is dropping. {Turn} a touch."
                        : v.speed < 0.3 ? "Ease off your {edge} until it starts to slide." : nullptr; }, 0.15, 0.6, false, true}}},

            {"Scrub the steep", "Scrubbing speed where it matters", "If you can scrub speed here, you can ride almost anything.",
             2, 4.5, false, 16, 150, 5,
             {{"Light {edge}. Get across early.", "Steeper now. Lightly press your {edge} and {lean}, then {turn} until the board's across.", Heel, 0, false, loosen, acrossFix, 0.08, 0.22, false, true},
              {"Scrub hard.", "Press your {edge} much harder and keep leaning.", Heel, 0, false, scrub, scrubFix, 0.45, 0.9, false, true},
              {"Let it run again.", "Ease off to a light {edge} and stand up with it, then {back} gently until the nose drops.", Heel, 0, false, release, releaseFix},
              {"Light {edge}. Turn across.", "Other side. {Lean} and lightly press your {edge}, then {turn} until the board's across.", Toe, 0, false, loosen, acrossFix, 0.08, 0.22, false, true},
              {"Scrub hard.", "Press your {edge} much harder and keep leaning.", Toe, 0, false, scrub, scrubFix, 0.45, 0.9, false, true}}},

            {"Save it", "Feeling the limit and saving it", "You felt it going and saved it. That feeling is your warning.",
             1.25, 4.5, false, 15, 160, 2,
             {{"Hold {edge}. Lean too little.", "Press your {edge} and {lean}, but not quite enough. Feel it start to tip.", Heel, 0.6, false,
               [](const Seen& v) { return std::fabs(v.edge) > 0.12 && v.strain > 0.5 ? 1.0 : 0.0; },
               [](const Seen&) -> const char* { return "More weight on your {edge} until you feel it start to tip."; }, 0.25, 0.6},
              {"Save it.", "Now save it: ease off your {edge} and stand up, both together.", Heel, 1, true,
               [](const Seen& v) { return v.strain < 0.3 ? 1.0 : 0.0; },
               [](const Seen& v) -> const char* { return v.edge > 0.05 && v.lean > v.balanced + 0.1 ? "Falling in. Press your {edge} harder to catch it."
                    : std::fabs(v.edge) > 0.1 ? "Ease off your {edge} and stand up with it." : "Stand up straight."; }}}},

            {"Catch an edge on purpose", "Knowing what it feels like", "That's a caught edge: sideways, at speed, downhill edge digging in. Now you'll see it coming.",
             1.25, 5, false, 15, 160, 2,
             {{"Light {edge}. Turn across.", "Lightly press your {edge} and {lean}, then {turn} until the board's across.", Heel, 0, false, loosen,
               [](const Seen& v) -> const char* { return v.across > 0.96 && v.skid < 0.5 && v.edge > 0.08 ? "It's carving, not skidding. Lighter on your {edge}." : acrossFix(v); }, 0.08, 0.22, false, true},
              {"Now your {other}.", "Come up straight, then press your {other} on the downhill side, and feel what happens.", Heel, 1, true, [](const Seen&) { return 0.0; },
               [](const Seen& v) -> const char* { return v.speed < 3 && v.across > 0.7 ? "Too slow to catch an edge. Lightly press your {edge}, then {back} until it points downhill." : v.across < 0.7 ? v.speed < 4 ? nullptr : "Get sideways again. Lightly press your {edge} and {lean}, then {turn} until the board's across." : "Press your {other} harder."; }, 0, 0, true}}},

            {"Sit back in deep snow", "Keeping the nose up", "Weight back, nose up. Pow carries you as long as you keep moving.",
             1, 8, false, 20, 150, 2,
             {{"Sit back {sit}.", "Powder. Sit back about halfway: {sit}.", Heel, 0.6, true, [](const Seen& v) { return v.back > 0.25 ? 1.0 : 0.0; },
               [](const Seen&) -> const char* { return "Sit back before the nose goes under: {sit}."; }},
              {"Stay back. Float.", "Stay back, stay flat, and let it float.", Heel, 60, false,
               [](const Seen& v) { return v.back > 0.15 && v.nose < 0.5 ? v.speed : 0.0; },
               [](const Seen& v) -> const char* {
                   return v.nose > 0.15 ? "Nose is dipping. Further back: {sit}."
                        : v.back < 0.25 ? "Sit back again: {sit}."
                        : v.back > 0.8 && v.speed < 4 ? "All the way back acts like a brake. Come forward a bit: {rise}."
                        : std::fabs(v.edge) > 0.12 ? "Take the weight off your feet." : nullptr; }, 0, 0, false, true}},
             CourseId::Powder, 300},

            {"Flick the tail", "Quick turns off the front foot", "Weight up front, tail free. It's the quickest turn you have.",
             1, 4.5, false, 14, 200, 5,
             {{"Weight on your front foot {front}.", "Press your front foot, lift the back, and hold it: {front}. That frees the tail.", Heel, 0.4, true, [](const Seen& v) { return v.rear < -0.5 ? 1.0 : 0.0; },
               [](const Seen&) -> const char* { return "More weight on your front foot: {front}."; }},
              {"Light {edge}. Quick {turn}.", "Lightly press your {edge} and {lean}, then flick the tail out: {turn}. Just a quick one.", Heel, 0, false, flickOut, flickOutFix, 0.08, 0.3},
              {"And straight: {back}.", "Flick it straight again: {back}. Stand flat and tall as it comes around.", Heel, 0.5, true, flickBack, flickBackFix},
              {"Other side: {edge}, quick {turn}.", "Other side. {Lean} and lightly press your {edge}, then flick the tail out: {turn}.", Toe, 0, false, flickOut, flickOutFix, 0.08, 0.3},
              {"And straight: {back}.", "Flick it straight: {back}. Stand flat and tall as it comes around.", Toe, 0.5, true, flickBack, flickBackFix}}},

            {"Ride off your back foot", "A light nose takes the bumps", "Weight back, nose light: a smoother ride that turns slowly. Get centered again to turn quicker.",
             1, 6, false, 18, 135, 4,
             {{"Stand centered. Feel the bumps.", "Hands off. Stand centered and feel the bumps come up through your legs.", Heel, 20, false,
               [](const Seen& v) { return std::fabs(v.rear) < 0.25 ? v.speed : 0.0; },
               [](const Seen&) -> const char* { return "Stand centered for now. Let the stick go."; }},
              {"Now your back foot {rear}.", "Now press your back foot and lift the front: {rear}.", Heel, 0.5, true, [](const Seen& v) { return v.rear > 0.6 ? 1.0 : 0.0; },
               [](const Seen&) -> const char* { return "More weight on your back foot: {rear}."; }},
              {"Stay back. The nose soaks it up.", "Stay back and stand flat. The light nose floats over the bumps.", Heel, 25, false,
               [](const Seen& v) { return v.rear > 0.6 ? v.speed : 0.0; },
               [](const Seen& v) -> const char* { return v.rear < 0.65 ? "More weight on your back foot: {rear}." : std::fabs(v.edge) > 0.12 ? "Take the weight off your feet." : nullptr; }, 0, 0, false, true},
              {"Keep your weight back. {Turn}. It comes slow.", "Still on your back foot, lightly press your {edge} and {lean}, then {turn}. Give it a second.", Heel, 0, false,
               [](const Seen& v) { return v.uphill && v.rear > 0.5 ? v.across / 0.85 : 0.0; },
               [](const Seen& v) -> const char* { return v.rear < 0.55 ? "Stay over your back foot: {rear}." : v.edge < 0.06 ? "Lightly press your {edge}, or the twist won't do much." : v.across < 0.6 ? "Keep twisting: {turn}. A weighted tail takes time." : nullptr; }, 0.08, 0.3, false, true}},
             CourseId::Powder, 75, 16},

            {"Flick between the trees", "Using the quick turn", "Front foot, flick, and on to the next gap.",
             1, 4.5, false, 12, 100, 5,
             {{"Weight on your front foot {front}.", "Trees tight on both sides. Press your front foot, lift the back, and hold it: {front}.", Heel, 0.4, true, [](const Seen& v) { return v.rear < -0.5 ? 1.0 : 0.0; },
               [](const Seen&) -> const char* { return "More weight on your front foot: {front}."; }},
              {"Light {edge}. Quick {turn}.", "Lightly press your {edge} and {lean}, then flick the tail out: {turn}. Halfway across is plenty.", Heel, 0, false, flickOut, flickOutFix, 0.08, 0.3},
              {"And straight: {back}.", "Flick it straight again: {back}. Stand flat and tall as it comes around.", Heel, 0.5, true, flickBack, flickBackFix},
              {"Light {edge}. Quick {turn}.", "Other side. {Lean} and lightly press your {edge}, then flick the tail out: {turn}.", Toe, 0, false, flickOut, flickOutFix, 0.08, 0.3},
              {"Straight, and out: {back}.", "Flick it straight: {back}. Stay flat and ride out between the trees.", Toe, 15, false, [](const Seen& v) { return v.across < 0.4 ? v.speed : 0.0; }, flickBackFix}},
             CourseId::TopToBottom, 800, 2},

            {"Fall and get up", "Falling is part of it", "Down and up again, wherever you end up. A fall just costs you time now, not the whole run.",
             2, 0, true, 14, 170, 3,
             {{"Let yourself fall: {away}.", "Everybody falls. Lean out over the hill and take it: {away}.", Heel, 1, true, [](const Seen&) { return 0.0; },
               [](const Seen&) -> const char* { return "Further out, until you go: {away}."; }, 0, 0, true},
              {"Let go. Get up {up}.", "Let everything go, then tap {up} to get up right there. Holding it restarts you instead.", Heel, 0, false, nullptr, nullptr, 0, 0, false, false, true},
              {"Light {hill}, {back}.", "You're on your uphill edge. Lightly press your {hill}, then point it downhill and ride away: {back}.", Heel, 5, false,
               [](const Seen& v) { return v.across < 0.8 ? v.speed : 0.0; },
               [](const Seen& v) -> const char* {
                   const double hill = v.uphill ? v.edge : -v.edge;
                   return v.across < 0.8 ? nullptr : hill < 0.06 ? "Lightly press your {hill}, or you'll catch your downhill edge." : hill > 0.4 ? "Lighter on your {hill}, so the nose drops." : "Point it downhill: {back}."; }}}},

            {"Hop, then spin", "The jump button: when to let go, and a 180", "Wind up all the way for a 180. Tail leads now, which means you're riding switch.",
             0.6, 5, false, 20, 175, 3,
             {{"Hold {jump}. Let go to hop.", "Hold {jump} to bend your knees, then let go to pop.", Heel, 0, false, nullptr, nullptr},
              {"Hop the line. {jump}", "Hold {jump} as a line comes up, and let go right before it.", Heel, 0, false, nullptr, nullptr},
              {"Hold {jump}, {wind}. Let go.", "Now a spin. Hold {jump} and {wind} all the way, then let both go.", Heel, 0, false, nullptr, nullptr}}},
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
        done_ = off_ = strainSum_ = time_ = fixFor_ = wrongFor_ = still_ = stepFor_ = 0;
        placed_ = fell_ = standing_ = urgent_ = false;
        hop_ = {};
        passed_ = 0;
        fix_ = nullptr;
        fixText_.clear();
        travel_ = 1;
        twistWay_ = sideOf(p.step[0].side);
        backWay_ = -twistWay_;
        filled_ = 0;
        speak(p.step[0]);
    }

    void carryOn() {
        view_.failed = view_.good = fell_ = false;
        view_.fault = Fault::None;
        view_.result = view_.tip = "";
        view_.progress = done_ = off_ = still_ = wrongFor_ = stepFor_ = 0;
        fix_ = nullptr;
        fixText_.clear();
        hop_ = {};
        standing_ = true;                       // nobody is hurried off their first moment upright
        if (id_ != StopBox) placed_ = false;    // the box stays where it is, but the hill starts again here
        logged_ = 0;
        filled_ = 0;
        speak(plan(id_).step[view_.step]);
    }

    // In the lesson on getting up a fall is never the end of it, at any step.
    void lying(const State& s, double dt) {
        const Plan& p = plan(id_);
        int down = 0;
        while (!p.step[down].fallen) ++down;
        if (view_.step != down) { view_.step = down; view_.progress = done_ = off_ = fixFor_ = 0; fix_ = nullptr; fixText_.clear(); }
        view_.good = s.rising;
        standing_ = true;
        logged_ = 0;
        fixFor_ += dt;
        const char* say = s.rising ? "Nice. Takes a second to wind up, and it turns the board under you first." : nullptr;
        if (say != fix_) { fix_ = say; fixText_ = say ? say : ""; }
        speak(p.step[down]);
    }

    Seen see(const State& now, double side) const {
        const State s = unhurried(now);
        const Vec3 right = cross(s.up, s.heading);
        const Vec3 fall = onPlane({0, 0, -1}, s.up);
        const double steep = length(fall);
        const Vec3 down = steep > 1e-6 ? fall * (1 / steep) : s.heading;
        const Vec3 goal = cross(s.up, down) * side;  // where the nose points with the wanted edge uphill
        const double along = clamp(dot(s.heading, down)), sideDown = dot(right, down);
        Seen v{};
        v.edge = s.edge * side; v.lean = s.lean * side; v.target = s.leanTarget * side; v.balanced = s.balancedLean * side;
        v.across = std::acos(std::fabs(along));
        v.uphill = sideDown * side < 0;
        v.over = along * s.travel < -0.3;
        v.speed = length(s.vel); v.downhill = dot(s.vel, down); v.drift = dot(s.vel, goal);
        v.skid = s.skid; v.strain = s.strain;
        v.turning = s.yawRate * side * (dot(s.vel, s.heading) < 0 ? -1 : 1);
        v.twistWay = dig(dot(right, goal));
        v.backWay = dig(sideDown * s.travel);
        v.back = -s.pitchTarget * s.travel / Tuning().maxFore; v.nose = noseWarning(now);
        v.rear = stick && !stick->feetApart ? v.back : -(s.feet * s.travel - Tuning().bodyShift * v.back);
        return v;
    }

    double worthNow(const Step& step, const Seen& v, double down) const {
        if (step.fallen) return 1;  // standing again
        if (id_ == Hop) return hopWorth();
        if (id_ != StopBox) return step.worth(v);
        return down > boxFrom && v.speed < 0.5 ? 1 : 0;
    }

    // ---------- the lesson on jumping ----------
    // Follows each hop from the crouch to a moment after the landing, which is when it counts.
    static double lineAt(int i) { return plan(Hop).x + hopFirst + hopApart * i; }  // its middle
    void followJump(const State& s, double dt) {
        crouch_ = s.coil; wound_ = std::fabs(s.wind);
        if (s.airborne && s.hopped && !hop_.up) {  // a bounce on landing is still the same hop
            const double coil = hop_.coil; hop_ = {}; hop_.up = true; hop_.by = s.hopped; hop_.coil = coil; hop_.from = s.pos.x;
        }
        if (view_.step == 0 && s.beat != 0) hop_.tapped = true;  // which only pumps, see Trials::Pump
        if (hop_.up) hop_.spun = std::fabs(s.spun);
        if (!s.airborne) {
            if (hop_.up) { hop_.up = false; hop_.to = s.pos.x; hop_.landed = 0; judgeHop(); }
            // The legs are straight again by the time the board is off the snow, so keep how far down they were.
            else if (s.coil > 0.02) hop_.coil = std::max(s.coil, hop_.coil * std::exp(-dt / 0.3));
            hop_.landed += dt;
        }
        if (s.coil > 0.5 && s.beat == 0) hop_.note = nullptr;  // the next one is on its way
        if (hop_.tapped && s.beat == 0 && !s.airborne) { hop_.tapped = false; if (s.held <= 0) hop_.note = "Just a tap. Hold {jump} a bit longer."; }
        for (int i = 0; i < hopLines; ++i) if (view_.step == 1 && s.pos.x > lineAt(i) + hopLine && passed_ < i + 1) {
            passed_ = i + 1;
            if (!hop_.note && !hop_.over && s.coil < 0.3 && !s.airborne) hop_.note = "Straight across. Hold {jump} before the next line.";
        }
    }
    void judgeHop() {
        if (!hop_.by) return;
        if (view_.step == 0) { if (hop_.coil < 0.5) hop_.note = "Just a tap. Hold {jump} a bit longer."; return; }
        if (view_.step == 2) { if (std::fabs(hop_.spun) < halfTurn) hop_.note = "Only got partway. Hold {jump} and {wind} as far as you can."; return; }
        for (int i = 0; i < hopLines; ++i) {
            const double near = lineAt(i) - hopLine / 2, far = lineAt(i) + hopLine / 2;
            if (hop_.from < near && hop_.to > far) { hop_.over = true; return; }
            if (hop_.from >= near && hop_.from < far + 3) hop_.note = "Too late. Let go before you hit the line.";
            else if (hop_.to <= far && hop_.to > near - 8) hop_.note = hop_.coil < 0.8 ? "Not enough pop. Hold {jump} longer before you let go." : "Too early. Wait till the line is right at your nose.";
        }
    }
    double hopWorth() const {
        if (hop_.up || !hop_.by || hop_.landed < 0.35) return 0;
        return view_.step == 0 ? hop_.coil >= 0.5 : view_.step == 1 ? hop_.over : hop_.spun >= halfTurn && hop_.landed > 0.6;
    }
    const char* hopFix() const {
        if (hop_.note) return hop_.note;
        if (hop_.up) return nullptr;
        if (view_.step == 0) return crouch_ > 0.9 ? "Now let go." : nullptr;
        if (view_.step == 2) return crouch_ > 0.6 && wound_ < 0.8 ? "Wind up more: {wind}, all the way." : crouch_ > 0.9 ? "Now let both go." : nullptr;
        return nullptr;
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
        double patience = patient;
        const bool warned = s.strain > 0.6 && !s.airborne && v.speed > 1 && id_ != Save && !step.wantsFall;
        if (warned) {
            // `pull` is the way the ground pushes the body to lean. Look at where the body is already
            // going, not only where it is, or the advice would still be shouting "more" on the way.
            const double pull = dig(v.balanced), missing = (v.balanced - v.target) * pull, late = (v.balanced - v.lean) * pull;
            patience = 0.3;  // the triggers and the sound are for what happens faster than reading
            if (step.edgeFrom > 0 && late < 0 && v.target > 0.08 && v.edge > 0 && v.edge < step.edgeFrom + 0.1) want = "Press your {edge} harder to hold that lean.";
            else if (std::fabs(v.balanced) < 0.05) want = std::fabs(v.target) > 0.08 ? "Stand up straight." : nullptr;
            else if (late < 0) want = missing >= -0.05 ? nullptr : id_ == Deep && v.edge > 0 ? "Press your {edge} harder to hold that lean." : "Leaning too far. Come up a little.";
            else if (missing > 0.05 && s.strain < 1.1) want = pull > 0 ? "A little more lean: {lean}." : "A little more lean: {away}.";
            else if (s.strain > 0.85) want = v.edge * pull < 0.05 ? "Leaning too far. Come up a little." : v.edge > 0 ? "Too much edge. Ease off your {edge}." : "Too much edge. Ease off your {other}.";
        }
        // Up again on a board that lies across the hill: it has to point down before anything else can work.
        if (!want && standing_ && time_ > 0 && !plan(id_).across && v.across > 0.7 && v.speed < 1) want = "To get moving, lightly press your {hill}, then point it downhill: {back}.";
        if (!want && (step.fix || id_ == StopBox || id_ == Hop) && (!view_.good || step.early)) want = id_ == Hop ? hopFix() : id_ == StopBox ? boxFix(v, s.pos.x - from_.x) : step.fix(v);
        // Advice fades once the lesson has been passed, so nobody comes to lean on it.
        if (!warned && best[id_] > 0) patience *= 2.5;
        // The opening words need time to be read and tried. In Save, waiting is what makes you fall.
        stepFor_ += dt;
        if (want && !warned && !step.early && view_.step == 0 && id_ != Save && stepFor_ < settling) want = nullptr;
        // Changing edges upsets everybody for a moment, and the step has just told them how.
        if (warned && view_.step > 0 && stepFor_ < crossing) want = nullptr;
        fixFor_ += dt;
        if (want == fix_) { wrongFor_ = 0; return; }
        wrongFor_ += dt;
        if (wrongFor_ < (want ? patience : 0.15) || (fix_ && !(want && warned) && fixFor_ < (urgent_ ? heard : readable))) return;
        fix_ = want;
        urgent_ = warned;
        fixFor_ = wrongFor_ = 0;
        fixText_ = want ? fill(want, step.side) : "";
    }

    const char* boxFix(const Seen& v, double down) const {
        const Step& across = plan(Stop).step[1];
        if (down < boxFrom - 14) return v.speed < 0.5 ? "Not there yet. Let it run a bit." : nullptr;
        if (down < boxFrom && v.uphill && v.across > 0.96 && !v.over) return v.edge < 0.15 && v.speed > 1.5 ? "More weight on your {edge}." : v.speed < 1.5 ? "Short of the box. Ease off your {edge} and side-slip to it." : nullptr;
        if (v.uphill && v.speed < 2 && v.edge < 0.4) return "Right here. Press your {edge} harder to stop.";
        return v.uphill && v.across > 0.96 ? (v.speed > 2 ? plan(Stop).step[2].fix(v) : nullptr) : v.edge < 0.06 ? "Now. Lightly press your {edge} and {lean}, then {turn} until the board's across." : across.fix(v);
    }

    void speak(const Step& step) {
        const int key = (view_.step + 1) * 100000 + int(device) * 1000 + (goofy ? 100 : 0) + (travel_ > 0 ? 10 : 0) + (twistWay_ > 0 ? 1 : 0) + (backWay_ > 0 ? 2 : 0) + (hillSide_ > 0 ? 4 : 0) + (stick ? 1000000 * (1 + stick->quarter() + 4 * stick->onScreen + 8 * stick->swapped) : 0);
        if (key != filled_) { filled_ = key; sayText_ = fill(step.say, step.side); briefText_ = fill(step.brief, step.side); if (fix_) fixText_ = fill(fix_, step.side); }
        view_.say = sayText_.c_str();
        view_.brief = briefText_.c_str();
        view_.fix = fixText_.c_str();
        view_.edgeFrom = step.edgeFrom * sideOf(step.side);
        view_.edgeTo = step.edgeTo * sideOf(step.side);
    }

    // ---------- finding out what went wrong ----------
    struct Moment { double edge, lean, target, balanced, strain, slip, skid; bool catching; };
    static constexpr int kept = 300;  // 2.5 s at 120 Hz
    Moment log_[kept];
    int logged_ = 0;
    static constexpr double halfTurn = 1.95;  // rad in the air; the board slides round the rest
    struct Jump {
        bool up = false, by = false, over = false, tapped = false;  // in the air now, begun with the legs, cleared a line, too short a press
        double coil = 0, from = 0, to = 0, landed = 0, spun = 0;
        const char* note = nullptr;                 // what to do better next time
    } hop_;
    double crouch_ = 0, wound_ = 0;
    int passed_ = 0;  // lines behind the rider

    void remember(const State& s, double) {
        if (!placed_) logged_ = 0;
        if (s.fall == Fall::None) log_[logged_++ % kept] = {s.edge, s.lean, s.leanTarget, s.balancedLean, s.strain, s.slip, s.skid, s.catching};
    }
    const Moment& ago(int steps) const { return log_[(logged_ - 1 - std::max(0, std::min(steps, std::min(logged_, kept) - 1))) % kept]; }

    // A fall takes a while to finish, so go back to the last moment the rider could still hold it.
    Fault blame(const State& s) {
        faultSide_ = 0;
        if (id_ == Hop && hop_.by && hop_.spun > 0.5 && (hop_.up || hop_.landed < 3)) return Fault::HalfSpin;
        if (s.fall == Fall::Crumpled) return Fault::HardLanding;
        if (s.fall == Fall::Collided) return Fault::HitSomething;
        if (s.fall == Fall::OverNose) return Fault::NoseUnder;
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
            if (m.skid > 0.5 && edge > 0.2) return Fault::BrokeLoose;
            if (ago(lost + 70).edge * way > edge + 0.12) return Fault::LetGoEarly;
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
        case Fault::TooLittleEdge: what = "You leaned without an edge to hold you."; tip = "Press your {edge} as you lean, not after."; break;
        case Fault::LetGoEarly: what = "Your edge let go while you were still leaning."; tip = "Stand up as you ease off your {edge}, both at once."; break;
        case Fault::BrokeLoose: what = "Turned too far across and the edge washed out."; tip = "A skidding board doesn't hold as well, so lean less."; break;
        case Fault::TooMuchEdge: what = "Too much edge for your lean."; tip = "Press your {edge} less, or lean more: {lean}."; break;
        case Fault::NoLean: what = "The edge held but you stayed upright."; tip = "Lean with the edge: {lean}."; break;
        case Fault::LeanWrongWay: what = "You leaned away from your edge."; tip = "On your {edge}, {lean}."; break;
        case Fault::WrongEdge: what = "You caught your downhill edge."; tip = "When side-slipping, keep your weight on the uphill edge: {edge}."; break;
        case Fault::FlatSideways: what = "Caught an edge. You can't ride a flat base sideways."; tip = "Keep weight on your uphill edge: {edge}."; break;
        case Fault::Idle: what = "Nothing was holding you up when the hill pushed back."; tip = "Stay on it: a little lean or edge keeps you ready."; break;
        case Fault::HardLanding: what = "Took a heavy landing."; tip = "Scrub some speed first."; break;
        case Fault::NoseUnder: what = "Buried the nose."; tip = "Get your weight back before the snow gets deep: {sit}."; break;
        case Fault::HalfSpin: what = "Landed sideways and caught an edge."; tip = "Hold {jump} and {wind} all the way before you let go."; break;
        case Fault::HitSomething: what = "You hit something solid."; tip = id_ == Trees ? "Flick sooner, and look at the gap, not the tree." : "Look for the gaps."; break;
        case Fault::TooFast: what = "It got away from you."; tip = "Get on your uphill edge sooner to scrub speed."; break;
        case Fault::RanOut: what = id_ == StopBox ? "Blew past the box." : "Ran out of hill."; tip = id_ == StopBox ? "Start turning across before you get there." : "Start sooner, and follow the line up top."; break;
        case Fault::Stalled: what = id_ == StopBox ? "Stopped a bit short." : "Turned across the hill and ran out of speed."; tip = id_ == StopBox ? "Turn later, or ease off your {edge} and side-slip the rest." : "Ease off the edge sooner, while you still have speed."; break;
        default: break;
        }
        resultText_ = what;
        const Side side = faultSide_ ? (faultSide_ == sideOf(Heel) ? Heel : Toe) : plan(id_).step[view_.step].side;
        tipText_ = fill(tip, side);
    }

    // ---------- words ----------
    std::string fill(const char* text, Side side) const {
        static const char* const names[4][4] = {  // twist left, right, foot left, right
            {"Q", "E", "J", "L"}, {"right stick", "right stick", "L2", "R2"}, {"right stick", "right stick", "LT", "RT"}, {"right stick", "right stick", "ZL", "ZR"}};
        static const StickLean byBoard = [] { StickLean b; b.onScreen = false; return b; }();
        const StickLean& hand = stick ? *stick : byBoard;
        const char* const* keys = names[int(device)];
        const auto foot = [&](int which) {
            return std::string(which > 0 ? "heels" : "toes") + " [" + keys[sideOf(Side(which)) > 0 ? 3 : 2] + "]"; };
        const auto lean = [&](double way) {
            const StickLean::Way to = hand.across(way, travel_);
            return std::string("lean ") + StickLean::word(to) + " [" + (device == Device::Keyboard ? StickLean::key(to) : "left stick") + "]"; };
        const auto twist = [&](double way) { return std::string("twist ") + (way > 0 ? "right [" : "left [") + keys[way > 0 ? 1 : 0] + "]"; };
        // Always on the left stick, as the right thumb holds the jump. Said the other way round where all of it is swapped below.
        const auto wind = [&](double way) { return std::string("twist ") + (way > 0 ? "right [" : "left [") + (device == Device::Keyboard ? way > 0 ? "D" : "A" : hand.swapped ? "right stick" : "left stick") + "]"; };
        const auto fore = [&](bool back) { 
            const StickLean::Way to = hand.along(back, travel_);
            return device == Device::Keyboard ? std::string("[") + StickLean::key(to) + "]" : std::string("[left stick] ") + StickLean::push(to); };
        const auto feet = [&](bool back) {
            if (!hand.feetApart) return fore(back);
            return std::string(device == Device::Keyboard ? back ? "[K]" : "[I]" : back ? "[right stick] down" : "[right stick] up"); };
        const auto front = [&] {
            if (hand.feetApart) return feet(false);
            const StickLean::Way to = hand.onScreen ? StickLean::Up : hand.along(false, travel_);
            return device == Device::Keyboard ? std::string("[") + StickLean::key(to) + "]" : std::string("[left stick] ") + StickLean::push(to); };
        const double turn = twistWay_ ? twistWay_ : sideOf(side);
        std::string out;
        for (const char* c = text; *c; ++c) {
            if (*c != '{') { out += *c; continue; }
            std::string word;
            for (++c; *c && *c != '}'; ++c) word += *c;
            const bool capital = word[0] < 'a';
            if (capital) word[0] = char(word[0] + 32);
            std::string said = word == "edge" ? foot(side) : word == "other" ? foot(-side) : word == "lean" ? lean(sideOf(side))
                             : word == "away" ? lean(-sideOf(side)) : word == "turn" ? twist(turn) : word == "far" ? twist(-backWay_)
                             : word == "sit" ? fore(true) : word == "rise" ? fore(false) : word == "front" ? front() : word == "rear" ? feet(true) : word == "hill" ? foot(hillSide_ == sideOf(Heel) ? Heel : Toe) : word == "jump" ? std::string(device == Device::Keyboard ? "[Space]" : device == Device::PlayStation ? "[Cross]" : "[A]")
                             : word == "wind" ? wind(sideOf(Heel)) : word == "up" ? std::string(device == Device::Keyboard ? "[R]" : device == Device::PlayStation ? "[Circle]" : device == Device::Xbox ? "[B]" : "[A]") : twist(backWay_);
            if (capital) said[0] = char(said[0] - 32);
            out += said;
            if (!*c) break;
        }
        return hand.worded(out);
    }

    static double clamp(double v) { return std::max(-1.0, std::min(1.0, v)); }

    int id_ = -1, misses_ = 0, travel_ = 1, filled_ = 0;
    double twistWay_ = 0, backWay_ = 0, faultSide_ = 0, hillSide_ = 1;
    LessonView view_;
    double done_ = 0, off_ = 0, time_ = 0, strainSum_ = 0, fixFor_ = 0, wrongFor_ = 0, still_ = 0, stepFor_ = 0;
    bool placed_ = false, urgent_ = false, fell_ = false, standing_ = false;
    Vec3 from_;
    double lane_ = 0;        // the middle of the hill where it is done, y
    const char* fix_ = nullptr;
    std::string sayText_, briefText_, fixText_, resultText_, tipText_;
};

}  // namespace board
