// StickLean: which way the lean stick leans the rider. Standard C++17, no engine dependency.
//
// The rider goes toward where the stick points on the screen, whichever way the board lies: across
// the hill in a stop, pulling the stick back leans back into the hill. The camera looks the way the
// ride is going, so that direction stands for the screen. Unlike the camera itself it does not lag
// behind a turn, so a stick held to the side through a clean carve stays a lean to the side.
//
// While the jump button is held on the snow, the same stick winds up the shoulders instead: the right thumb is on the
// button, so only the left one is free. The lean stays where it was when the button went down, and what the stick was
// already leaning is not taken for a wind-up.
//
// And while a rider pushes along on one foot (State::walks), it only says which way to go.
//
//     stick.reset(downhill);                     when a ride starts
//     Input in = stick.aim(asked, sim.s, dead, dt);   each step; asked.lean and asked.fore are the stick, right and up
#pragma once
#include "BoardSim.h"
#include <string>
#include <utility>

namespace board {

class StickLean {
public:
    enum Way { Up, Right, Down, Left };
    bool onScreen = true;  // false: sideways is always across the board and up is always its leading end

    bool swapped = false;  // the player has the feet on the left stick and the lean on the right one

    // Everything we say names the sticks as they usually are. This says it for the player's own hands.
    std::string worded(const std::string& said) const { return swapped ? swap(said) : said; }
    static std::string swap(std::string said) {
        for (size_t at = said.find(" stick"); at != std::string::npos; at = said.find(" stick", at + 6)) {
            for (const auto& [from, to] : {std::pair<const char*, const char*>{"left", "right"}, {"Left", "Right"}, {"right", "left"}, {"Right", "Left"}}) {
                const size_t n = std::char_traits<char>::length(from);
                if (at < n || said.compare(at - n, n, from) != 0) continue;
                said.replace(at - n, n, to);
                at += std::char_traits<char>::length(to) - n;
                break;
            }
        }
        return said;
    }

    bool keepsFront = true;  // see Trials.h
    bool rolls = true;       // the triggers wind up a roll while jump is held, see Trials.h
    bool feetApart = true;   // the feet have the other stick's up and down to themselves, see Trials.h

    // The other stick is the feet: sideways twists the board, and up presses the front foot down and lifts the back one.
    // Swinging the tail takes both at once, so a corner counts as all of each. A thumb pushing one way always strays
    // a little the other way, which is ignored. Takes what the stick reads, right and up.
    struct Feet { double twist, press; };
    static Feet feet(double right, double up) {
        const double most = std::max(std::fabs(right), std::fabs(up));
        if (most < 1e-6) return {0, 0};
        const double square = std::hypot(right, up) / most;
        right = clamp(right * square); up = clamp(up * square);
        const double dead = 0.08 + 0.15 * std::fabs(up), side = std::fabs(right), joins = 1.5 * dead;
        // Pushed up, what strays is only made very small. A stick rolled over the top from one side to the other passes there
        // (TailWhip.h), and the tail mustn't lose sight of it on the way.
        if (up > 0.5 && side < joins) return {std::copysign(past(joins, dead) * std::pow(side / joins, 3), right), past(up, 0.185)};
        return {past(right, dead), past(up, 0.185)};
    }
    // How far to the side the stick was, from what came of it.
    static double sideOf(const Feet& feet) {
        const double up = feet.press > 0 ? 0.185 + 0.815 * feet.press : 0, dead = 0.08 + 0.15 * up, joins = 1.5 * dead, least = past(joins, dead), side = std::fabs(feet.twist);
        if (up > 0.5 && side < least) return std::copysign(joins * std::cbrt(side / least), feet.twist);
        return side < 1e-6 ? 0 : std::copysign(dead + (1 - dead) * side, feet.twist);
    }

    void reset(const Vec3& facing) {
        const double k = std::hypot(facing.x, facing.y);
        way_ = k > 1e-6 ? Vec3{facing.x / k, facing.y / k, 0} : Vec3{1, 0, 0};
        quarter_ = 0;
        turned_ = true;
        letGo();
        leant_ = {}; ridden_ = {0, 0};
    }

    // `dead` is how much weight toward the nose or tail is ignored, so that leaning to the side does not shift it by accident.
    Input aim(Input asked, const State& s, double dead, double dt) {
        follow(s, dt);
        // On the hill, or in the air over level ground, whichever way up the rider is.
        const Vec3 high = s.airborne ? Vec3{0, 0, 1} : s.up, level = unit(onPlane(way_, high));
        flip_ = roll_ = 0;
        asked.toward = level * asked.fore + cross(high, level) * asked.lean;
        asked.toward = asked.toward * (1 / std::max(1.0, length(asked.toward)));
        asked.ahead = std::max(0.0, asked.fore);
        if (s.walks()) {  // the stick only steers now, and is no lean until some time after the foot is back in, or until it is let go
            letGo();
            leant_ = {}; ridden_ = {0, 0};
            used_ = {asked.lean, asked.fore};
            slow_ = true;
            asked.lean = asked.fore = 0;
            return asked;
        }
        windUp(asked, s, dt);
        asked.flips = level * flip_ + cross(s.up, s.heading) * roll_;
        asked.flips = asked.flips * (1 / std::max(1.0, length(asked.flips)));
        if (s.airborne) {  // what was spent on winding up doesn't tip them either
            asked.toward = level * past(asked.fore, dead) + cross(high, level) * asked.lean;
            asked.toward = asked.toward * (1 / std::max(1.0, length(asked.toward)));
        }
        if (onScreen) {
            // In a flip the board is at times on edge to the way they go, but never to what lies beside it.
            const Vec3 beside = unit(onPlane(cross(high, level), s.up));
            const Vec3 ahead = s.flips() ? cross(beside, s.up) : unit(onPlane(way_, s.up)), aside = cross(s.up, ahead);
            const Vec3 lead = s.heading * double(s.travel);
            const Vec3 over = cross(s.up, lead);
            const Push stick{asked.lean, asked.fore};
            // Forward is onto the front foot for as long as the board points anywhere near that way.
            // So the weight stays there while the tail swings about, rather than falling down the hill.
            const double lies = dot(ahead, lead), t = std::max(0.0, std::min(1.0, (lies - 0.2) / 0.35));
            const double foot = keepsFront && asked.fore > 0 ? t * t * (3 - 2 * t) : 0;
            const double side = asked.lean * dot(aside, over) + asked.fore * dot(ahead, over) * (1 - foot);
            asked.fore = clamp(asked.lean * dot(aside, lead) + asked.fore * (lies + (1 - lies) * foot));
            asked.lean = clamp(side);
            // Up on one end, up and down stay along the board while it spins, or nobody could hold on to it.
            if (s.stood) { asked.lean = clamp(stick.lean * dot(aside, over)); asked.fore = clamp(stick.fore); }
        }
        asked.fore = past(asked.fore, dead);
        return asked;
    }

    // Where to push the stick for a lean over the board's right side (side > 0) or its left, and over
    // its leading end or back from it.
    Way across(double side, int travel) const { return onScreen ? turned(side > 0 ? Right : Left) : side * travel > 0 ? Right : Left; }
    Way along(bool back, int travel) const { return onScreen ? turned(back == (travel > 0) ? Down : Up) : back ? Down : Up; }
    int quarter() const { return onScreen ? quarter_ : 0; }  // changes when the answers above do

    static const char* key(Way w) { static const char* const keys[] = {"W", "D", "S", "A"}; return keys[w]; }
    static const char* word(Way w) { static const char* const words[] = {"forward", "right", "back", "left"}; return words[w]; }
    static const char* push(Way w) { static const char* const words[] = {"up", "right", "down", "left"}; return words[w]; }

    // Sideways on the screen, -1 to 1, for something across the board; and up it.
    double rightward(const State& s) const { return onScreen ? dot(cross(s.up, s.heading), unit(cross(s.up, way_))) : s.travel; }
    double upward(const State& s) const { return onScreen ? dot(cross(s.up, s.heading), unit(onPlane(way_, s.up))) : 0; }

private:
    Vec3 way_{1, 0, 0};
    int quarter_ = 0;      // of a turn to the right that the nose lies from the top of the screen
    bool turned_ = true;   // the quarter is to be found afresh

    // The jump. Everything here is the stick itself, before it is turned to the board.
    struct Push { double lean = 0, fore = 0; };
    Push leant_;           // the lean a moment ago, so that a stick pushed just before the button still winds up
    Push held_;            // the lean that is kept while the button is down
    Push used_;            // what the stick was pushed for winding up. It is no lean until it comes back
    Feet before_{0, 0};    // how far the stick was over already when the button went down
    Feet ridden_{0, 0};    // the triggers, left and right, as they were a moment ago, so that a squeeze together with the button still counts
    Feet edges_{0, 0}, more_{0, 0};  // how far the triggers, left and right, were down when the button went down, and what they have been pressed since
    double roll_ = 0;      // how far that winds them up for a roll, 1 over the right edge
    double flip_ = 0;      // how far it is wound up for a flip, 1 away from the camera
    double off_ = 0;       // s since the board last touched the snow
    bool pressed_ = false;
    bool slow_ = false;    // what is used was for pushing along, and takes longer to count again
    static constexpr double moment = 0.15, bump = 0.25, handsBack = 0.4, footBack = 1.2;  // s
    static constexpr double flipFrom = 0.7, rollFrom = 0.3;

    void letGo() { edges_ = more_ = {0, 0}; roll_ = 0; held_ = used_ = {}; before_ = {0, 0}; off_ = 0; pressed_ = slow_ = false; }
    // The stick while winding up. A flip has a wide dead zone, so a thumb that strays on its way to the side only spins, and the
    // further it is into a flip, the more it can stray to the side. Near the corners it is both at once.
    static Feet wound(double right, double up) {
        const double most = std::max(std::fabs(right), std::fabs(up));
        if (most < 1e-6) return {0, 0};
        const double square = std::hypot(right, up) / most;
        right = clamp(right * square); up = clamp(up * square);
        const double flips = past(up, flipFrom);
        return {past(right, 0.08 + 0.15 * std::fabs(up) + 0.35 * std::fabs(flips)), flips};
    }
    static double further(double now, double before) { return (now - before) / std::max(1 - std::fabs(before), 0.05); }
    static double less(double v, double most) { return std::copysign(std::min(std::fabs(v), std::fabs(most)), v); }
    static double unused(double used, double now) { return used * now <= 0 ? 0 : less(used, now); }

    void windUp(Input& in, const State& s, double dt) {
        if (s.fall != Fall::None) { letGo(); leant_ = {}; ridden_ = {0, 0}; return; }
        off_ = s.airborne ? off_ + dt : 0;
        if (off_ > bump) pressed_ = false;  // a jump held through the air for the next one starts afresh where it lands
        if (in.jump && !s.airborne) {
            if (!pressed_) { edges_ = ridden_; held_ = leant_; before_ = wound(held_.lean, held_.fore); }
            pressed_ = true;
            slow_ = false;
            const Feet now = wound(in.lean, in.fore);
            before_ = {unused(before_.twist, now.twist), unused(before_.press, now.press)};
            flip_ = further(now.press, before_.press);
            if (swapped) {  // the left stick is the feet then
                const double own = past(in.feet, flipFrom);
                in.twist = past(in.twist, 0.35 * std::fabs(own));
                flip_ += own;
            }
            flip_ = clamp(flip_);
            if (rolls) {  // the edge they ride on into the jump stays as it is, and only what is pressed on top of that winds them up
                edges_ = {std::min(edges_.twist, in.left), std::min(edges_.press, in.right)};
                roll_ = past(further(in.right, edges_.press), rollFrom) - past(further(in.left, edges_.twist), rollFrom);
                more_ = {in.left - edges_.twist, in.right - edges_.press};
                in.left = edges_.twist; in.right = edges_.press;
            } else roll_ = 0;
            in.twist = clamp(in.twist + further(now.twist, before_.twist));
            used_ = {in.lean - held_.lean, in.fore - held_.fore};
            in.lean = held_.lean; in.fore = held_.fore;
            return;
        }
        if (!in.jump) pressed_ = false;
        // Held forward since the push, it would sink the nose in deep snow, so that waits until it has been let go.
        // The thumb is still over from winding up, which must not throw the rider that way. Back on the snow it soon counts again.
        const double fades = s.airborne || s.coil > 0 ? 1 : std::exp(-dt / (slow_ ? footBack : handsBack));
        used_ = {unused(used_.lean, in.lean) * fades, unused(used_.fore, in.fore) * (slow_ ? 1 : fades)};
        in.lean -= used_.lean; in.fore -= used_.fore;
        more_ = {unused(more_.twist, in.left) * fades, unused(more_.press, in.right) * fades};
        in.left -= more_.twist; in.right -= more_.press;
        const double k = 1 - std::exp(-dt / moment);
        leant_.lean += (in.lean - leant_.lean) * k; leant_.fore += (in.fore - leant_.fore) * k;
        ridden_ = {ridden_.twist + (in.left - ridden_.twist) * k, ridden_.press + (in.right - ridden_.press) * k};
    }

    static double clamp(double v) { return std::max(-1.0, std::min(1.0, v)); }
    static double past(double v, double dead) { const double much = std::fabs(v); return much > dead ? std::copysign((much - dead) / (1 - dead), v) : 0; }
    static Vec3 unit(const Vec3& v) { const double k = length(v); return k > 1e-9 ? v * (1 / k) : Vec3{1, 0, 0}; }
    Way turned(Way w) const { return Way((int(w) + quarter_) % 4); }

    void follow(const State& s, double dt) {
        // At a crawl the way the ride is going means little, so the last one stands.
        const double flat = std::hypot(s.vel.x, s.vel.y);
        if (s.fall == Fall::None && s.up.z < 0.4 && !s.flips() && length(s.vel) > 0.5) {  // on a wall or upside down there is no level way to go
            way_ = s.vel * (1 / length(s.vel));
        } else if (s.fall == Fall::None && flat > 0.5) {
            const Vec3 going{s.vel.x / flat, s.vel.y / flat, 0};
            const double brisk = std::min(1.0, (flat - 0.5) / 2);  // the camera turns slowly at a crawl too
            way_ = way_ + (going - way_) * (1 - std::exp(-dt * brisk / (0.15 + 0.6 * (1 - brisk))));
            const double k = std::hypot(way_.x, way_.y);
            way_ = k > 0.05 ? way_ * (1 / k) : going;
        }
        const double pi = 3.14159265358979, half = pi / 2;
        const Vec3 ahead = unit(onPlane(way_, s.up));
        const double angle = std::atan2(dot(s.heading, cross(s.up, ahead)), dot(s.heading, ahead));
        double off = angle - quarter_ * half;
        off -= 2 * pi * std::round(off / (2 * pi));
        if (turned_ || std::fabs(off) > 0.95) quarter_ = (int(std::lround(angle / half)) + 4) % 4;  // past the middle, so that words do not flicker
        turned_ = false;
    }
};

}  // namespace board
