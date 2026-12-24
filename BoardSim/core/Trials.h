// Changes to the ride that are not settled yet, each with a switch, so that one can be taken out while
// playing to see whether it is what feels wrong. Standard C++17, no engine dependency.
//
// As they start is the game as it is meant to be now: whoever makes a change makes it the default, and `apply` here
// puts back how it was before. To add one, add it to `Which` and to `list`, and undo it in `apply`. Once it is
// approved, take those three lines out again, along with whatever only the old way needed.
//
// The menu ("New changes" when paused, or 1 to 9 while riding) and the tests find them by themselves.
// They are not saved, and in company they are as they start, so that everybody rides the same.
#pragma once
#include "BoardSim.h"
#include "StickLean.h"

namespace board {

struct Trials {
    enum Which { Weight, Falls, Tracks, Stance, Speed, Spin, Triggers, Feet, Legs, Count };
    struct About { const char* key; const char* name; const char* on; const char* off; };
    static const About& about(int i) {
        static const About list[] = {
            {"weight", "Quick weight shift", "Edge to edge in a third of a second, and weight on the front foot swings the tail.", "The slower feet and body from before."},
            {"falls", "Physical falls", "The body is loose from the first moment of a fall.", "Each kind of fall starts the same way, and the body goes loose after that. Getting up is the same."},
            {"tracks", "Tracks you can feel", "Riding over a track knocks the board, and a trench guides it.", "Tracks look the same, but the board does not feel them."},
            {"stance", "Low stance steadies you", "The lower you get at speed, the more your legs can hold, so fast is about as hard as slow.", "You still crouch at speed, but it does not help."},
            {"speed", "A quarter faster", "Every speed is 25 percent higher. Lines, grip and jumps are the same.", "The slower ride from before. Other people keep the new speed."},
            {"spin", "Spin out of the wind-up", "Twist right while you hold the jump, and letting go unwinds you to the left.", "You spin the way you twisted."},
            {"triggers", "Triggers warn of too much", "PS5 triggers are loose until you press past what your lean can carry, and firm from there.", "They push back harder the harder an edge holds, and chatter when it scrapes."},
            {"feet", "Feet on their own stick", "Right stick up presses your front foot and lifts the back one, down the reverse. The left stick only leans your body.", "The left stick moves your body and your feet together, and right stick up and down does nothing."},
            {"legs", "Stronger legs", "Your legs take a third more on a hard landing, and a jump near the top of a halfpipe brings you back down its wall.", "The weaker legs, and a jump that pushes you out to the middle of the pipe."},
        };
        return list[i];
    }
    static int find(const char* key) { for (int i = 0; i < Count; ++i) { const char *a = about(i).key, *b = key; while (*a && *a == *b) ++a, ++b; if (*a == *b) return i; } return -1; }

    bool on[Count] = {true, true, true, true, true, true, true, true, true};
    int off() const { int n = 0; for (bool b : on) n += !b; return n; }

    // Before each step of the player's ride. Only touches what these changes brought. Triggers is not part of the ride,
    // so whoever plays TriggerFeel sets its pastLean.
    template <class SnowT, class AnimatorT> void apply(BoardSim& sim, StickLean& stick, SnowT& snow, AnimatorT& animator) const {
        ride(sim.tune);
        stick.keepsFront = on[Weight];
        stick.feetApart = on[Feet];
        animator.looseAtOnce = on[Falls];
        snow.felt = on[Tracks];
    }
    void ride(Tuning& t) const {
        const Tuning now;
        const bool w = on[Weight];
        t.leanSpeed = w ? now.leanSpeed : 2.2;
        t.quickFeet = w ? now.quickFeet : 0;
        t.edgeTime = w ? now.edgeTime : 0.09;
        t.edgeSpeed = w ? now.edgeSpeed : 1e9;
        t.lightTail = w ? now.lightTail : 0;
        t.heavyTail = w ? now.heavyTail : 0;
        t.noseGive = w ? now.noseGive : 0;
        t.noseSoaks = w ? now.noseSoaks : 0;
        t.pace = on[Speed] ? now.pace : 1;
        t.balance = on[Speed] ? now.balance : 0.476;  // a quarter faster there is a little less time to fall over
        t.lowSoaks = on[Stance] ? now.lowSoaks : 0;
        t.feetShift = on[Feet] ? now.feetShift : 0;
        t.bodyShift = on[Feet] ? now.bodyShift : 1;
        t.legLimit = on[Legs] ? now.legLimit : 6.5;
        t.wallFrom = on[Legs] ? now.wallFrom : 8;  // steeper than anything
        t.wallAll = on[Legs] ? now.wallAll : 9;
        t.windBack = on[Spin] ? now.windBack : -now.windBack;
    }
};

}  // namespace board
