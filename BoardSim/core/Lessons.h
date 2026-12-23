// Lessons: short challenges that each teach one movement, and a coach that watches the ride.
// Standard C++17, no engine dependency. It only reads the simulation.
//
// A lesson is passed by what the board and the snow do, never by which buttons are down. After a
// fall the coach replays the last moments with one input changed a little, and names the smallest
// change that would have kept the rider up, so the advice is always something that works.
//
// The host builds Course(CourseId::BunnyHill, lesson.steepness), calls Coach::begin and place,
// holds the ride still while the phase is Ready, then calls Coach::update after each step.
#pragma once
#include "Courses.h"
#include <string>
#include <vector>

namespace board {

enum class LessonId { Glide, HeelSlip, ToeSlip, Stop, HeelHold, ToeHold, Limit, LinkTurns, Steep, Scrub, Count };

// Words in braces are filled in by `words`, for the controller in hand and the rider's stance.
struct Lesson {
    const char* title;
    const char* goal;
    const char* prompt;
    const char* praise;
    double steepness;  // of the bunny hill
    int across;        // 0 starts pointing downhill; -1 across it with the heels uphill, 1 the toes
    double speed;      // at the start, m/s
    int steps;         // how many times it has to be done
    double seconds;    // allowed for one try
};

inline const Lesson lessons[] = {
    {"Let it run", "Glide 30 metres.", "Hands off. A flat board runs straight by itself.",
     "That is a flat board: fast, and calm while it points where it is going.", 0.75, 0, 2, 1, 30},
    {"Heel brake", "Slide sideways, then stop. Three times.",
     "Ease off your {heels} until you slide. Press them again to stop.",
     "Your heels are your brake. You will use this everywhere.", 1.5, -1, 0, 3, 45},
    {"Toe brake", "The same, facing uphill. Three times.",
     "Ease off your {toes} until you slide. Press them again to stop.",
     "Now you can brake on both edges.", 1.5, 1, 0, 3, 45},
    {"Stop", "From a glide, come to a full stop.",
     "Light {heels} and {lean heels}, then {twist heels} until the board is across. Then more heels.",
     "You can stop. Everything else is safe to try now.", 1, 0, 4, 1, 30},
    {"Hold a heel edge", "Hold one clean curve for 2.5 seconds.",
     "Press your {heels} about a third of the way and {lean heels} just enough to match.",
     "That quiet pull is an edge holding. Remember how it feels.", 1, 0, 5, 1, 30},
    {"Hold a toe edge", "Hold one clean curve for 2.5 seconds.",
     "Press your {toes} about a third of the way and {lean toes} just enough to match.",
     "Both edges hold for you now.", 1, 0, 5, 1, 30},
    {"Find the limit", "Nearly lose it, then save it. Twice.",
     "Hold a curve and lean a little further, slowly, until you feel it going. Then press the edge harder to catch it.",
     "Now you know what the edge of balance feels like, and that you can come back from it.", 1, 0, 6, 2, 45},
    {"Link your turns", "Four clean turns, side to side.",
     "Lean into the new turn first, then let your feet follow: {heels}, {toes}, and again.",
     "That is snowboarding.", 1, 0, 4, 4, 45},
    {"Steep and slow", "Get down 50 metres of steep hill under 20 km/h.",
     "Slide down sideways on your {heels}. Ease off to go, press to slow. Little and often.",
     "Steep hills are just hills now.", 2.25, -1, 0, 1, 60},
    {"Scrub speed", "Skid from fast to slow without stopping. Twice.",
     "Light {heels} and {lean heels}, then {twist heels} to skid. Let the nose drop to go again.",
     "Speed is a choice now.", 1.5, 0, 7, 2, 45},
};
static_assert(sizeof(lessons) / sizeof(lessons[0]) == size_t(LessonId::Count), "one entry for each lesson");

enum class Device { Keyboard, Pad };

// Fills in the braces. `travel` is State::travel: lean and twist swap sides when riding switch.
inline std::string words(const char* text, Device device, bool goofy, int travel = 1) {
    std::string out;
    for (const char* c = text; *c; ++c) {
        if (*c != '{') { out += *c; continue; }
        std::string token;
        for (++c; *c && *c != '}'; ++c) token += *c;
        if (!*c) break;
        const bool pad = device == Device::Pad;
        const bool toes = token.find("toes") != std::string::npos;
        const bool footLeft = toes == goofy, bodyLeft = footLeft == (travel > 0);
        if (token.find("lean") == 0) out += std::string("lean ") + (bodyLeft ? "left" : "right") + (pad ? " (left stick)" : bodyLeft ? " (A)" : " (D)");
        else if (token.find("twist") == 0) out += std::string("twist ") + (bodyLeft ? "left" : "right") + (pad ? " (right stick)" : bodyLeft ? " (Q)" : " (E)");
        else out += std::string(toes ? "toes" : "heels") + (pad ? (footLeft ? " (L2)" : " (R2)") : (footLeft ? " (J)" : " (L)"));
    }
    return out;
}

class Coach {
public:
    enum class Phase { Ready, Riding, Passed, Missed };

    LessonId id = LessonId::Glide;
    bool goofy = false;
    Phase phase = Phase::Ready;
    double progress = 0;  // 0..1 over the whole lesson
    int step = 0;         // how many of Lesson::steps are done
    int tries = 0;        // at this lesson, this one included
    double time = 0;      // s in this try, or since it ended
    const char* cue = ""; // what is missing right now
    std::string fix;      // after a miss: what to change; pass it through `words` like the prompt
    const char* why = ""; // after a fall: what happened
    unsigned passed = 0;  // one bit for each lesson, for the host to save

    const Lesson& lesson() const { return lessons[size_t(id)]; }
    bool hasPassed(LessonId which) const { return (passed >> unsigned(which)) & 1; }
    // The first lesson not passed yet, or the last one.
    LessonId next() const {
        for (int i = 0; i + 1 < int(LessonId::Count); ++i) if (!hasPassed(LessonId(i))) return LessonId(i);
        return LessonId(int(LessonId::Count) - 1);
    }

    // Starts a lesson, or tries the same one again.
    void begin(LessonId which) {
        if (which != id) tries = 0;
        id = which;
        ++tries;
        phase = Phase::Ready;
        progress = time = held = turned = start = overLimit = quiet = waited = 0;
        step = 0;
        side = 0;
        armed = false;
        cue = why = "";
        fix.clear();
        past.clear();
        missing.clear();
    }

    // Puts the rider where the lesson starts.
    void place(BoardSim& sim, const Course& course) const {
        const Ground g = course.sample(0, 0);
        const double across = lesson().across * (goofy ? -1 : 1);
        const Vec3 facing = across == 0 ? Vec3{1, 0, 0} : Vec3{0, across, 0};
        const Vec3 along = onPlane(facing, g.normal);
        sim.reset(g.point, along * (1 / length(along)), lesson().speed);
        if (across != 0) sim.s.edge = (across < 0 ? -1 : 1) * 0.5;  // already standing on the uphill edge
    }

    void go() { if (phase == Phase::Ready) phase = Phase::Riding; }

    // Call after every step of the ride, with the input that step was given.
    void update(const BoardSim& sim, const Input& in, const Course& course, double dt) {
        if (phase == Phase::Ready) return;
        time += dt;
        if (phase != Phase::Riding) return;
        const State& s = sim.s;
        if (s.fall != Fall::None) { fell(sim, course, dt); return; }
        past.push_back({s, in});
        if (past.size() > size_t(2 * window / dt)) past.erase(past.begin(), past.begin() + long(past.size() / 2));

        const char* wanted = "";
        watch(s, dt, wanted);
        if (phase != Phase::Riding) return;
        show(wanted, dt);
        progress = std::min(1.0, (step + std::min(1.0, progress)) / lesson().steps);
        if (step >= lesson().steps) {
            progress = 1;
            passed |= 1u << unsigned(id);
            end(Phase::Passed);
        } else if (time > lesson().seconds || s.pos.x > course.length) {
            fix = longestMissing();
            end(Phase::Missed);
        }
    }

private:
    struct Moment { State s; Input in; };
    struct Missing { const char* what; double seconds; };
    static constexpr double window = 1.5;  // s before a fall in which a change is tried
    std::vector<Moment> past;
    std::vector<Missing> missing;
    double held = 0, turned = 0, start = 0, overLimit = 0, quiet = 0, waited = 0;
    int side = 0;
    bool armed = false;

    void end(Phase how) { phase = how; time = 0; cue = ""; }

    // Edge toward the heels as a positive number.
    double heels(double leftOrRight) const { return goofy ? leftOrRight : -leftOrRight; }
    static double across(const State& s) { return std::fabs(s.heading.y) / std::max(1e-6, std::hypot(s.heading.x, s.heading.y)); }

    // Follows the lesson. Leaves how far along the current step is in `progress`.
    void watch(const State& s, double dt, const char*& wanted) {
        const double speed = length(s.vel);
        const double tilt = std::fabs(s.edge);
        const bool cutting = tilt > 0.12 && s.skid < 0.15 && speed > 1.5 && s.strain < 1;
        progress = 0;
        switch (id) {
        case LessonId::Glide:
            if (tilt < 0.15 && s.slipAngle < 0.2) held += speed * dt;
            else wanted = "Flat board. Let go of everything.";
            finish(held / 30);
            break;

        case LessonId::HeelSlip:
        case LessonId::ToeSlip: {
            // Slide on the uphill edge, then stop on it.
            const double uphill = id == LessonId::HeelSlip ? heels(s.edge) : -heels(s.edge);
            if (across(s) < 0.6) { armed = false; wanted = id == LessonId::HeelSlip ? "The nose is dropping. {twist heels} to stay sideways." : "The nose is dropping. {twist toes} to stay sideways."; }
            else if (!armed) {
                if (speed > 0.8) armed = true;
                else wanted = id == LessonId::HeelSlip ? "Ease off your heels a little." : "Ease off your toes a little.";
            } else if (speed < 0.35 && uphill > 0.1) { armed = false; ++step; }
            else if (time > 1) wanted = id == LessonId::HeelSlip ? "Sliding. Press your heels to stop." : "Sliding. Press your toes to stop.";
            if (armed) progress = 0.5;
            break;
        }

        case LessonId::Stop:
            if (speed > 2) armed = true;
            if (speed < 0.4 && across(s) > 0.7) { held += dt; finish(held / 0.6); }
            else {
                held = 0;
                if (across(s) < 0.7) wanted = tilt < 0.1 ? "Start with a light edge. Twist needs it." : "Keep twisting until the board is across the hill.";
                else wanted = "Across. Now more edge, and lean into the hill.";
            }
            break;

        case LessonId::HeelHold:
        case LessonId::ToeHold: {
            const double right = id == LessonId::HeelHold ? heels(s.edge) : -heels(s.edge);
            if (cutting && right > 0) { held += dt; wanted = "Holding."; }
            else {
                held = std::max(0.0, held - dt);
                if (right < -0.05) wanted = "Other edge.";
                else if (s.skid >= 0.15) wanted = "It is skidding. Stop twisting and let the edge steer.";
                else if (speed <= 1.5) wanted = "Too slow to hold. Point it downhill and try again.";
                else if (s.strain >= 1) wanted = unbalanced(s);
                else wanted = id == LessonId::HeelHold ? "More heels." : "More toes.";
            }
            finish(held / 2.5);
            break;
        }

        case LessonId::Limit:
            // Out past what balance can absorb, then back and steady.
            if (!s.airborne && s.strain > 0.7 && speed > 1.5) { armed = true; held = 0; }
            if (!armed) wanted = speed < 1.5 ? "Point it downhill to get moving." : tilt < 0.12 ? "Get on an edge first." : "Lean further. Listen for it slipping.";
            else {
                progress = 0.5;
                if (s.strain < 0.4) { held += dt; if (held > 0.4) { armed = false; held = 0; ++step; progress = 0; } }
                else { held = 0; wanted = unbalanced(s); }
            }
            break;

        case LessonId::LinkTurns: {
            // A turn counts once a clean edge has brought the board round by a fair angle.
            const int now = s.edge > 0 ? 1 : -1;
            if (cutting && now != side) {
                turned += std::fabs(s.yawRate) * dt;
                if (turned > 0.45) { ++step; side = now; turned = 0; }
                else progress = turned / 0.45;
            } else if (!cutting) turned = std::max(0.0, turned - 0.3 * dt);
            if (s.skid >= 0.15) wanted = "It is skidding. Less twist, and let the edge steer.";
            else if (speed < 1.5) wanted = "Too slow. Let the nose point downhill.";
            else if (s.strain >= 1) wanted = unbalanced(s);
            else if (side != 0 && now == side && tilt > 0.05) wanted = "Now the other way. Lean first, feet follow.";
            else if (!cutting) wanted = "A little more edge.";
            break;
        }

        case LessonId::Scrub:
            if (!armed) { if (speed > 6) { armed = true; held = 0; } else wanted = "Let it run and pick up speed."; }
            if (armed) {
                start = std::max(start, speed);
                if (s.skid > 0.5) held += dt;
                progress = std::min(0.95, std::max(0.0, (start - speed) / (start - 3)));
                if (speed < 3) {
                    armed = false; start = 0; progress = 0;
                    if (held > 0.4) ++step;
                } else if (s.skid > 0.5) wanted = "Scrubbing. Keep it there.";
                else wanted = tilt < 0.1 ? "Start with a light edge." : "Turn the board further across.";
            }
            if (speed < 0.5) { quiet += dt; if (quiet > 0.5) wanted = "Do not stop. Let the nose drop."; } else quiet = 0;
            break;

        case LessonId::Steep:
            finish(s.pos.x / 50);
            if (speed > 5.56) {
                overLimit += dt;
                wanted = "Too fast! Press your heels.";
                if (overLimit > 1.5) { fix = "It ran away from you. Press earlier, before it feels fast."; end(Phase::Missed); }
            } else {
                overLimit = std::max(0.0, overLimit - dt);
                if (across(s) < 0.6) wanted = "The nose is dropping. {twist heels} to stay sideways.";
                else if (speed > 4) wanted = "Now slow it down. Press your heels.";
                else if (speed < 0.5 && time > 2) wanted = "Ease off a little to slide.";
            }
            break;

        case LessonId::Count: break;
        }
    }

    void finish(double share) { progress = share; if (share >= 1) { ++step; progress = 0; } }

    // Which way the rider is out of balance: past the lean the ground supports, or short of it.
    static const char* unbalanced(const State& s) {
        const double way = s.balancedLean < 0 ? -1 : 1;
        return (s.lean - s.balancedLean) * way > 0 ? "Too much lean. Catch it with more edge." : "Too much edge. Ease it, or lean in more.";
    }

    // A cue has to stay true for a moment before it is shown, and is remembered if it lasts.
    void show(const char* wanted, double dt) {
        waited = wanted == cue ? 0 : waited + dt;
        if (waited > 0.25) { cue = wanted; waited = 0; }
        if (!*cue) return;
        for (Missing& m : missing) if (m.what == cue) { m.seconds += dt; return; }
        missing.push_back({cue, dt});
    }
    std::string longestMissing() const {
        const Missing* most = nullptr;
        for (const Missing& m : missing) if (!most || m.seconds > most->seconds) most = &m;
        return most ? std::string("Out of time. ") + most->what : "Out of time.";
    }

    void fell(const BoardSim& sim, const Course& course, double dt) {
        const char* reasons[] = {"", "You leaned further than the edge could hold.", "The edge dug in harder than your lean could match.",
                                 "The downhill side of the board dug into the snow.", "Your legs could not soak that up.", "You hit something solid."};
        why = reasons[int(sim.s.fall)];
        fix = smallestFix(sim, course, dt);
        end(Phase::Missed);
    }

    // Rides the last moments again with a little more or less of one input, held throughout.
    std::string smallestFix(const BoardSim& fallen, const Course& course, double dt) const {
        const size_t count = std::min(past.size(), size_t(window / dt));
        if (count < 10) return "";
        const Moment* from = &past[past.size() - count];
        const size_t extra = size_t(0.7 / dt);
        const double sizes[] = {0.08, 0.15, 0.25, 0.4, 0.6};
        for (double size : sizes) {
            int best = -1;
            double calmest = 1e9;
            for (int kind = 0; kind < 4; ++kind) {
                const double change = kind % 2 ? size : -size;
                BoardSim again;
                again.tune = fallen.tune;
                again.s = from[0].s;
                double worst = 0;
                for (size_t i = 1; i < count + extra && again.s.fall == Fall::None; ++i) {
                    Input in = from[std::min(i, count - 1)].in;
                    if (kind < 2) in.lean = std::max(-1.0, std::min(1.0, in.lean + change * again.s.travel));
                    else {
                        const double feet = std::max(-1.0, std::min(1.0, in.right - in.left + change));
                        in.left = std::max(0.0, -feet);
                        in.right = std::max(0.0, feet);
                    }
                    again.step(in, course.sample(again.s.pos.x, again.s.pos.y), dt);
                    if (i + extra > count) worst = std::max(worst, again.s.strain);
                }
                if (again.s.fall == Fall::None && worst < calmest) { calmest = worst; best = kind; }
            }
            if (best < 0) continue;
            double was = 0;
            for (size_t i = 0; i < count; ++i) was += (best < 2 ? from[i].in.lean * from[i].s.travel : from[i].in.right - from[i].in.left) / double(count);
            return describe(best < 2, best % 2 ? 1 : -1, was, size);
        }
        return "";
    }

    std::string describe(bool body, int way, double was, double size) const {
        const bool less = was * way < 0 && std::fabs(was) >= 0.7 * size;
        const std::string part = heels(less ? -way : way) > 0 ? "heels" : "toes";
        const std::string amount = size < 0.12 ? "A touch " : size < 0.3 ? "A bit " : "A lot ";
        const std::string change = amount + (less ? "less " : "more ");
        if (body) return change + "lean toward your " + part + " would have saved it.";
        return change + "weight on your {" + part + "} would have saved it.";
    }
};

}  // namespace board
