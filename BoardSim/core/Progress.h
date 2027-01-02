// What a player can earn: two goals on every run, and the runs, boards and menus that open one after the other.
// Standard C++17, no engine dependency. The menus (GameUi.h) ask it what is open and what to do next.
//
// Josh's rules (2027-01-01): show a few things, tease the next, and let there be about three ways to get on at any time.
// So every locked thing wants ONE thing, and they stand in three lanes: one opens by riding, one by learning to ride better,
// and one by finding something or riding with somebody. Only the first that is still locked in each lane is named on the map.
// Nothing that was open closes again: GameUi keeps a record "open.<key>" from the moment something opens.
//
// A new run needs no line here. Without one it opens after a few others, by how hard it is (see `otherwise`).
#pragma once
#include "Courses.h"
#include "Lessons.h"
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace board {

struct Progress {
    // ---------- the goals of a run ----------
    // Fast is a finish under a limit, and Clean one without a crash. They pull against each other, so the limit has to be one that
    // a careful ride misses. It's from the best ride we can work out (playtest/Pro.h, All-mountain or Stiff) and about a tenth on top.
    // For a run whose length has changed since, it changes along.
    struct Pace { const char* run; double limit, length; };
    static const std::vector<Pace>& paces() {
        static const std::vector<Pace> all = {
            {"bunny-hill", 32, 400}, {"mine-road", 130, 992}, {"sidewinder", 222, 2860}, {"ricochet", 116, 1587}, {"frozen-river", 62, 1080}, {"gully", 50, 920},
            {"boarder-cross", 101, 1342}, {"high-wire", 105, 1640}, {"tree-run", 39, 376}, {"bottomless", 42, 760}, {"park", 40, 690}, {"big-park-two", 160, 2835},
            {"park-avenue", 250, 4420}, {"top-to-bottom", 84, 1540}, {"goat-path", 45, 960}, {"kennys-run", 67, 802}, {"knuckles", 40, 920}, {"keyhole", 42, 968},
            {"spines", 52, 1278}, {"long-way", 214, 3400}, {"impossible", 43, 850}, {"blasting", 75, 1145}, {"folding", 143, 2620}, {"lopsided", 127, 2420}, {"groundswell", 85, 1720},
            {"own-single-file", 83, 900}, {"own-thirty-tries", 69, 688}, {"own-block-by-block", 48, 431}};  // 15% above the best a pro can do on them, see playtest/BestLine.h
        return all;
    }
    // s, or 0 for a run without goals: those on the mountain have no finish, and most whiteboxes are still changing.
    // The same for the parts of the story, by "story/" and their key: s on the board from the top, without the talking. Where speed isn't the point
    // it isn't here, and Fast is something else: see GameUi::reach. From scripted riders, 2027-01-02: one who rides briskly makes it, one who brakes for
    // the bends doesn't. On the packed track of "clearing" everybody is about as quick, so there it's a stop or a fall that misses it.
    static const std::vector<Pace>& story() {
        static const std::vector<Pace> all = {{"story/sidewinder", 225, 0}, {"story/clearing", 126, 0}, {"story/easy-money", 150, 0}, {"story/one-more", 125, 0},
            {"story/off-the-mountain", 125, 0}, {"story/good-riddance", 95, 0}, {"story/put-it-back", 125, 0}};
        return all;
    }
    static double limit(const std::string& run, double length) {
        for (const Pace& p : story()) if (run == p.run) return p.limit;
        for (const Pace& p : paces()) if (run == p.run) return std::round(p.limit * (length > 0 ? length / p.length : 1));
        return 0;
    }
    static bool hasGoals(const std::string& run) { return limit(run, 0) > 0; }

    // ---------- what opens what ----------
    enum Kind { Finish, Fast, Clean, Learn, Errand, Story, Ways, Places, Win, Runs, FastRuns, CleanRuns, Done, Tumbles, Boards_ };
    struct Ask {
        Kind kind;
        const char* on = "";  // the key of a run or a mission
        int many = 1;         // how often, or for Learn which lesson
    };
    enum Lane { Ride, Skill, Find, LaneCount };
    struct Gate { Lane lane; const char* key; Ask ask; };

    // A run's key as in GameUi::keyOf. These three are open from the start, and so is the test run.
    static constexpr const char* starts[] = {"bunny-hill", "mine-road", "sidewinder"};
    // A hard run for somebody who can ride already. With no more than these falls it opens everything up to a single black diamond.
    static constexpr const char* test = "knuckles";
    static constexpr int testFalls = 3;
    static bool first(const std::string& key) { for (const char* s : starts) if (key == s) return true; return key == test; }

    // In each lane, in the order they're met.
    static const std::vector<Gate>& runs() {
        static const std::vector<Gate> all = {
            {Ride, "mountain/East Ridge", {Finish, "mine-road"}},
            {Ride, "gully", {Finish, "sidewinder"}},
            {Ride, "boarder-cross", {Fast, "bunny-hill"}},
            {Ride, "mountain/Slow Sunday", {Finish, "mountain/East Ridge"}},
            {Ride, "high-wire", {Clean, "mine-road"}},
            {Ride, "top-to-bottom", {Finish, "gully"}},
            {Ride, "mountain/Last Light", {Finish, "mountain/Slow Sunday"}},
            {Ride, "big-park-two", {Finish, "park"}},
            {Ride, "goat-path", {Finish, "high-wire"}},
            {Ride, "own-cross-elbow-room", {Finish, "boarder-cross"}},
            {Ride, "mountain/Spindrift", {Clean, "top-to-bottom"}},
            {Ride, "park-avenue", {Finish, "big-park-two"}},
            {Ride, "own-cross-double-or-nothing", {Fast, "boarder-cross"}},
            {Ride, "spines", {Finish, "goat-path"}},
            {Ride, "own-cross-mind-the-gap", {Finish, "own-cross-double-or-nothing"}},
            {Ride, "impossible", {Finish, "spines"}},

            {Skill, "frozen-river", {Learn, "", Lessons::Glide}},
            {Skill, "ricochet", {Learn, "", Lessons::Link}},
            {Skill, "park", {Learn, "", Lessons::Hop}},
            {Skill, "tree-run", {Learn, "", Lessons::Scrub}},
            {Skill, "own-pick-a-lane", {Clean, "park"}},
            {Skill, "bottomless", {Learn, "", Lessons::Soft}},
            {Skill, "own-single-file", {Learn, "", Lessons::Flick}},
            {Skill, "own-thirty-tries", {Finish, "own-single-file"}},
            {Skill, "own-block-by-block", {Finish, "own-thirty-tries"}},
            {Skill, "keyhole", {Learn, "", Lessons::Steep}},

            {Find, "mountain/Homeward", {Story, "", 1}},
            {Find, "mountain/The Smuggler", {Errand, "first-day"}},
            {Find, "long-way", {Ways, "", 1}},
            {Find, "mountain", {Story, "", 2}},
            {Find, "mountain/The Long Quiet", {Errand, "last-chair"}},
            {Find, "blasting", {Ways, "", 4}},
            {Find, "kennys-run", {Story, "", 4}},
            {Find, "folding", {Places, "", 5}},
        };
        return all;
    }
    // A run that nobody has written a line for.
    static Ask otherwise(Rating r) { return {Runs, "", r == Rating::Green ? 2 : r == Rating::Blue || r == Rating::Park ? 6 : r == Rating::Open ? 10 : 12}; }

    // Four rivals' courses, and the one that test riders win least. The race board is quicker nearly everywhere, so while anybody has it the
    // pick of a board is settled. That's why it comes last, for a win there, and no goal of a run needs it.
    static constexpr const char* hardestRace = "own-cross-mind-the-gap";

    // Boards, by their number in Boards, without the first one. What earns each says what it is for.
    static const std::vector<Ask>& boards() { static const std::vector<Ask> all = {{}, {CleanRuns, "", 1}, {CleanRuns, "", 3}, {Ways, "", 2}, {Win, hardestRace}}; return all; }

    // Menus, each from the moment it helps, with why.
    struct Menu { const char* key; const char* name; Ask ask; const char* why; };
    static const std::vector<Menu>& menus() {
        static const std::vector<Menu> all = {
            {"menu.lessons", "Lessons", {Tumbles, "", 1}, "Lessons are in the main menu now. Short ones, a skill at a time."},
            {"menu.missions", "Missions", {Done, "", 3}, "People around here could use a hand. Look under Missions."},
            {"menu.board", "Board", {Boards_, "", 1}, "You've got more than one board now. Pick one before you drop in."},
            {"menu.practice", "Practice a spot", {Tumbles, "", 2}, "Same spot keeps getting you? Pause and pick Practice a spot."}};
        return all;
    }

    // ---------- how far the player is ----------
    // GameUi fills this in from what it has saved.
    struct Known {
        std::function<bool(const std::string&)> finished;                     // a run
        std::function<double(const std::string&)> record;                     // by its full name
        std::function<std::string(const std::string&)> nameOf;                // of a run or a mission, by its key
        int story = 0, ways = 0, places = 0, runs = 0, fast = 0, clean = 0, done = 0, tumbles = 0, boards = 0;
    };
    static int have(const Ask& a, const Known& k) {
        switch (a.kind) {
        case Finish: return k.finished(a.on);
        case Fast: return k.record(std::string("goal.fast.") + a.on) > 0;
        case Clean: return k.record(std::string("goal.clean.") + a.on) > 0;
        case Learn: return k.record(std::string("star.") + Lessons::titleOf(a.many)) > 0;
        case Errand: return k.record(std::string("mission.") + a.on) > 0;
        case Win: return k.record(std::string("win.") + a.on) > 0;
        case Story: return k.story;
        case Ways: return k.ways;
        case Places: return k.places;
        case Runs: return k.runs;
        case FastRuns: return k.fast;
        case CleanRuns: return k.clean;
        case Done: return k.done;
        case Tumbles: return k.tumbles;
        default: return k.boards;
        }
    }
    static int wants(const Ask& a) { return a.kind < Story || a.kind == Win ? 1 : a.many; }
    static bool met(const Ask& a, const Known& k) { return have(a, k) >= wants(a); }

    // What is left to do, to go after "Opens when you ".
    static std::string words(const Ask& a, const Known& k) {
        const int left = std::max(1, wants(a) - have(a, k));
        static const char* const numbers[] = {"no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"};
        const std::string n = left <= 10 ? numbers[left] : std::to_string(left);
        const bool begun = have(a, k) > 0;
        const auto count = [&](const std::string& one, const std::string& more) { return (begun ? n + " more " : left == 1 ? "a " : n + " ") + (left == 1 ? one : more); };
        switch (a.kind) {
        case Finish: return "finish " + k.nameOf(a.on);
        case Fast: return "beat the Fast time on " + k.nameOf(a.on);
        case Clean: return "get down " + k.nameOf(a.on) + " without a crash";
        case Learn: return std::string("pass the lesson \"") + Lessons::titleOf(a.many) + "\"";
        case Errand: return "do the mission \"" + k.nameOf(a.on) + "\"";
        case Win: return "win the race on " + k.nameOf(a.on);
        case Story: return left == 1 ? "ride the next campaign mission" : "ride the next " + n + " campaign missions";
        case Ways: return "find " + count("side trail", "side trails");
        case Places: return "find " + count("place", "places") + " on The Mountain";
        case Runs: return "finish " + count("run", "runs");
        case FastRuns: return "beat the Fast time on " + count("run", "runs");
        case CleanRuns: return "get down " + count("run", "runs") + " without a crash";
        default: return "keep riding";
        }
    }
};

}  // namespace board
