// What a mission is: plain data, read by core/Missions.h. Nothing in here is a kind of mission. A chase is somebody who
// rides ahead and has to be met, a delivery is something that must not be dropped, and one mission may ask for both.
#pragma once
#include "../Courses.h"
#include "../VoiceLines.h"
#include <string>
#include <vector>

namespace board {

// A place: metres down a level, or on the mountain metres along one of its lines, by name.
struct Spot {
    double at = 0;
    double aside = 0;             // m to the right of the middle
    const char* line = nullptr;
};

// Somebody with a part in it. They ride with the player's own physics, so they can fall too.
struct Cast {
    enum Does {
        Rides,    // down the hill at their own speed, whatever the player does
        Leads,    // the same, but goes easy when the player drops back
        Follows,  // in the player's track, as fast as they dare
        Waits,    // sits in the snow
        Teaches,  // a school's teacher: a little ahead, and waits there for whoever is slower
        Learns,   // the player's partner: beside them, taught the same things. With `secret` nobody sees their name
        Joins,    // the rest of a class: down at their own speed, and waits at the bottom
        Meets,    // nobody sees them until the bottom, where they have been all along
    };
    const char* name = "";
    Does does = Rides;
    Spot from;
    double skill = 0.8;           // 0 to 1
    double speed = 8;             // m/s in the ride's own time, as in Skill
    double weave = 2;             // m they swing to each side
    int scarf = -1;               // from Scarves.h
    bool secret = false;          // no name over them until they are found
    Manner manner = Manner::Mellow;  // how they talk, and which of the two voices it is. Their looks come from the name,
    int voice = 0;                   // so the same name is the same person in every mission and after every restart
    double lead = 0;                 // on an outing, m they like to be ahead of the slower of the two
    bool twos = false;               // moves on twos whatever everybody else does
};

// One of School's moves taught on a run that is taken together, and the stretch of it, in m down the run, where it may begin.
struct Taught { const char* key; double from, until; };

struct Mission {
    const char* key = "";         // never changes, for saved progress
    const char* title = "";
    const char* kind = "";        // a few words for the menu
    Rating rating = Rating::Green;

    // The words, which is where a story goes. All but `goal` may be left empty.
    const char* who = "";         // who says them
    const char* before = "";      // ahead of the ride
    const char* goal = "";        // what to do, in one line
    const char* after = "";       // once it is done
    const char* lost = "";        // when it is not, in place of the plain reason

    // Where.
    CourseId course = CourseId::BunnyHill;
    Spot from;
    double speed = 2;             // m/s at the start, in the ride's own time
    // How the first seconds should feel, which the hill has to back up from `from` on. Every mission says it, and
    // tests/test_openings.cpp measures it: with somebody behind you the ground falls away at once, on a calm day it doesn't.
    enum class Feel { Unsaid, Calm, Brisk, Urgent } feel = Feel::Unsaid;
    bool crowd = false;           // other people about
    double hours = 0, hoursLate = 0;  // the time of day at the start and when `seconds` are up, on the mountain. 0 leaves it alone
    std::vector<Cast> cast;
    struct Tracks { int who; const char* line; double from, to; };
    std::vector<Tracks> tracks;   // already in the snow, in order, by somebody who came this way

    // A class (School.h): everybody rides down as often as it takes until the player and whoever Learns know it all, and meets
    // at the bottom. Nothing below has to be set for that.
    bool school = false;
    double lift = 0;              // begins in a chair, this many metres before the top, beside whoever Learns. On an outing the others are in the next ones
    bool story = false;           // part of the campaign
    int ones = 0;                 // how people move: 0 as the player has it in Settings, 1 everybody on ones, 2 everybody on twos

    // A run with a group: nobody is hurried. They ride a little ahead of whoever is slower, the player or the one who Learns,
    // each by their own `lead`, and pull over at the next of `stops` until both are near. It ends with the two of them coming in
    // to where the others stand, which the mission rides itself: the snow heaves up under them, both go down, and only they
    // have seen it (see Missions::play). Its scene after should be live.
    bool outing = false;
    std::vector<Taught> teaches;  // on the way, by whoever leads it. In School's order, and what somebody doesn't get there is let go
    // An outing that finds the cabin of its course: the ride stops there for its scene amid (AtCabin.h) and goes on from there,
    // without whoever Teaches, who got away from them in the trees and waits at the end.
    bool finds = false;
    // The same, but what was found there is brought back, and with its scene amid the mission is done. Whoever is with them stays for it.
    bool returns = false;
    // Done, it goes right on with the next of the campaign, with no result between.
    bool flows = false;
    bool credits = false;         // who made the game is told in the middle of the picture on the way down (Credits.h)
    // An outing on which the hill does odd things, one after another. First the snow heaves up under one of the cast, for a second, and
    // throws them. Later player 1's jacket lights up, and every time it does the run is about to change: where its trees fold, its
    // waves rise and its cavern opens is read from its Layout. At the end everybody stands together, as after an avalanche.
    // The first jump over a gap (the first of the level's notches) goes slowly until the player has got hold of the board, which is how they learn that they can.
    bool grabs = false;
    struct Omens {
        struct Trip { double at; int who; };  // m down the run, and which of the cast
        std::vector<Trip> trips;
        bool glows = false;   // the light in the jacket before everything in the level that changes: see lightUp in Missions.h. With trips it always does
        std::vector<double> marks;  // m down the run where the words of `odd` after the light happen, in order, in place of the trees, waves and the rest
        bool any() const { return glows || !trips.empty(); }
    } omens;
    // An outing with old tracks to go by: Layout::traces of its course. Whoever is away from all of them for too long has lost them, and
    // starts again. The group rides behind the player, so that the only tracks ahead are the old ones.
    struct Follow {
        double wide = 0;          // m from the nearest one that still counts as with them. Above 0 this is such an outing
        double calls = 2.5;       // s off them until somebody says so
        double loses = 9;         // and until they are lost
        const char* around = "";  // a way of the course that may be taken instead, by its key
        bool any() const { return wide > 0; }
    } follow;
    // On an outing: a hole that isn't cleared, or a fall while the land holds them on end or upside down, and it starts again from the top.
    bool deadly = false;
    // These of the cast turn up on the land overhead, at `overTo`, m down the run, when the player gets to `overAt`, and ride there.
    double overAt = 0, overTo = 0;
    std::vector<int> over;
    // An outing that ends where it began: everybody stands at the top again in fresh snow, and the tracks they made when they set off
    // go down from there and stop here, m down the run. 0 is an ordinary end at the bottom.
    double loops = 0;
    // `act moved` in its last scene, which has to be live: from one frame to the next everybody stands at the start of the mission of this key, on its
    // hill and at its time of day. "moved" has to be the last of `acts`. Best while the picture is on a face, as a big hill takes a moment to load.
    const char* top = "";
    double topHours = 0;  // the time of day there, as in DayClock.h, where it isn't that mission's own. Only on the open mountain: any other level keeps its own light
    // What happens there, in order, for `scene during odd=<word>`: a word for each trip, then the first light, the trees, the waves, the way down, and out again.
    // On an outing that follows tracks the last three are the first two times that they stray, and the first time they are back.
    std::vector<const char*> odd;
    // What its live scenes can ask of it, with a line `act <word>`, and what they can wait for, with `wait <word>`: the first of
    // `cues` is MissionView::cue at 1, and so on. Whatever carries them out is in Missions.h.
    std::vector<const char*> acts, cues;
    std::vector<double> stops;    // m down the run, where trails part or there is something to see

    // An avalanche comes down behind the player (Slide.h), and whoever it catches has lost. It is never far off and never quite
    // there: it goes at its own `pace`, less when it is closer than `close` and more when it is further off. The rest of the
    // cast ride a little ahead by their own `lead`.
    struct Avalanche {
        double head = 0;            // m that it is behind at the start. 0 is no avalanche
        double pace = 10;           // m/s in the ride's own time, for somebody who has all the controls
        double close = 32;          // m
        double soft = 0.62, middling = 0.82;  // of that, on Beginner and on Medium
        double breaks = 0;          // where the snow comes loose, m down the run, in a scene that shows it
        int thrower = -1;           // who of the cast throws the gem there, with `act throw`
        Vec3 into;                  // and where it goes: m down the run from them, to the right, and up
        int lost = -1;              // who of the cast it takes, near the end. The others look for them on foot when it lies still (Search.h)
        double loses = 0;           // m down the run, where they go down
        int finder = -1, helper = -1;  // who finds them, and who pulls them out
    } avalanche;

    // What it takes. Whatever is set has to be done, or not to happen.
    Spot to;                      // get here; `at` 0 is the end of the level. On a chase it is where they get away
    int meet = -1;                // get to this one of the cast instead
    double within = 3;            // m
    bool first = false;           // ahead of everybody who rides
    double seconds = 0;           // in this long
    double fine = 0;              // and this is a good time for it
    int falls = -1;               // no more falls than this
    const char* fragile = nullptr; // what spills, in one word: what is left of it is counted
    struct Tie {                  // keep to somebody
        int who = -1;
        double farthest = 40;     // m
        double beside = 0;        // m from their track, or 0 for anywhere
        double patience = 6;      // s that it may go wrong for, which come back while it goes well
    } tie;
};

}  // namespace board
