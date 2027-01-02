// Changes to the ride that are not settled yet, each with a switch, so that one can be taken out while
// playing to see whether it is what feels wrong. Standard C++17, no engine dependency.
//
// As they start is the game as it is meant to be now: whoever makes a change makes it the default, and `apply` here
// puts back how it was before. To add one, add it to `Which` and to `list`, and undo it in `apply`. Once it is
// approved, take those three lines out again, along with whatever only the old way needed.
//
// The menu (Settings, "New features", also when paused) and the tests find them by themselves.
// They are not saved, except for Pump (GameUi.h), and in company they are as they start, so that everybody rides the same.
#pragma once
#include "BoardSim.h"
#include "Boards.h"
#include "StickLean.h"

namespace board {

struct Trials {
    enum Which { Weight, Falls, Tracks, Stance, Speed, Spin, Triggers, Feet, Legs, Air, Carves, Follow, Calm, Slopes, Hands, Push, Holds, Flips, Whips, Fast, Ends, Level, Saves, Pump, Rails, Swing, Rolls, Count };
    struct About { const char* key; const char* name; const char* on; const char* off; };
    static const About& about(int i) {
        static const About list[] = {
            {"weight", "Quick weight shift", "Snappy edge changes, and weighting your front foot swings the tail.", "The slower weight shifts from before."},
            {"falls", "Ragdoll falls", "The body goes loose the moment you fall.", "Every fall starts the same, then you go loose. Getting up hasn't changed."},
            {"tracks", "Tracks you can feel", "Riding over a track bumps the board, and deep ruts guide it.", "Tracks still show up, but you won't feel them."},
            {"stance", "Low stance keeps you steady", "The lower you get at speed, the more your legs can take, so fast is about as hard as slow.", "You still crouch at speed, but it doesn't help."},
            {"speed", "A quarter faster", "Everything's 25 percent faster. Lines, edge hold, and jumps are the same.", "The slower speed from before. Everyone else stays fast."},
            {"spin", "Wind up your spins", "Hold jump and push the left stick one way, then let go and you spin the other way.", "You just spin the way you twist."},
            {"triggers", "Triggers warn of too much edge", "PS5 triggers stay loose until you press more edge than your lean can hold, then they push back a little.", "They push back harder the harder an edge holds, and chatter when you skid."},
            {"feet", "Feet on their own stick", "Right stick up presses your front foot and lifts the back one, down does the reverse. Left stick just leans.", "Left stick moves your body and feet together. Right stick up and down does nothing."},
            {"legs", "Stronger legs", "Your legs soak up over half more on heavy landings, and popping near the lip of a halfpipe drops you back onto the wall.", "The weaker legs from before, and popping in a pipe shoots you out to the flat bottom."},
            {"air", "Move in the air", "In the air, the right stick turns the board under you and presses either foot, and a lean slowly tips you that way.", "Once you're in the air, the board stays the way it left the snow."},
            {"carves", "Carve like real riders", "Hips drop into toe turns, you stand tall between edges, and your arms swing with each turn.", "The lower, stiffer body from before. It rides the same."},
            {"follow", "Body with some weight", "Your lean and twist chase the stick with a top speed and some momentum, on snow and in the air.", "Your body snaps to wherever the stick is."},
            {"calm", "Calmer balance", "You can be further off balance before you go down, and a new edge no longer snags on every turn.", "The stricter balance from before."},
            {"slopes", "Easier slope changes", "Your body goes with the slope by itself, and after a dip, drop, or landing you get a moment to find your balance.", "Your body stays put when the slope changes, and you get no extra time to recover."},
            {"hands", "Hand drags and board grabs", "L1 and R1, or V and N, are your hands. Drag the low one in a carve to lean farther, or grab the board in the air.", "Those buttons do nothing."},
            {"push", "Push when you're stuck", "Out of speed on the flat? Push the left stick up, or hold W, and you skate along on your back foot.", "You stay put until you restart."},
            {"holds", "Roll into switch", "Right stick to the side holds a stop. Roll it on around to the bottom and the board follows into switch.", "On Expert, holding the right stick keeps the board spinning. Rolling it does nothing."},
            {"flips", "Wind up your flips", "Hold jump and push the left stick all the way up for a backflip, or down for a front flip.", "Up is a front flip and down is a backflip."},
            {"whips", "Lift your back foot in quick turns", "Weight on your front foot, then roll the right stick over the top. Your back foot lifts and sets the tail down on the other side.", "The tail swings as hard as you flick the stick, and never leaves the snow."},
            {"fast", "Steady at speed", "Wind and snow top out your speed on any slope, and past about 55 km/h it stops getting harder to stay up.", "You keep picking up speed, and the edges get twitchier the faster you go."},
            {"ends", "Balance on your tail or nose", "Pull both sticks back and the nose comes up off the snow, or push both up to ride your nose. Hold them as you land a jump and you ride it out on that end.", "Too far over your tail or nose and you just go down."},
            {"level", "Level the board before you land", "In the air, push your front foot down until the board matches the slope. A board that lands level hits a lot softer.", "Your feet can tip the board in the air, but it won't change how you land."},
            {"saves", "Catch yourself with a hand", "Tipping over? Hold L1 or R1 on that side, or either one if you're going over your tail or nose, to push off the snow. It costs speed and your arm tires.", "A hand on the snow only helps a little in a carve."},
            {"pump", "Pump, hop, or ollie", "Tap jump at the top of a bump to pump it for speed, or right as you land to stomp it. Hold for a small hop, a little longer for a full one, and a second to pop off your tail.", "No pump and no ollie. A tap is a small hop."},
            {"rails", "Steer on rails", "Sliding off a box or rail? Lean the other way and the board comes back with you. Edges still wash out.", "Once you're on the metal, leaning doesn't change where you slide."},
            {"swing", "Every board spins its own way", "Short, soft boards whip around fast. Long, wide, or stiff ones take longer.", "The right stick turns every board about as fast."},
            {"rolls", "Wind up a barrel roll", "Hold jump, then squeeze a trigger to roll off the lip. The harder you squeeze, the more you roll.", "The triggers only set your edges, in a jump too."},
        };
        return list[i];
    }
    static int find(const char* key) { for (int i = 0; i < Count; ++i) { const char *a = about(i).key, *b = key; while (*a && *a == *b) ++a, ++b; if (*a == *b) return i; } return -1; }

    bool on[Count] = {true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, false, false, true, true, true, true};
    int off() const { int n = 0; for (bool b : on) n += !b; return n; }

    // Before each step of the player's ride. Only touches what these changes brought. Triggers is not part of the ride,
    // so whoever plays TriggerFeel sets its pastLean, and whoever has a Helper sets its holds.
    template <class SnowT, class AnimatorT> void apply(BoardSim& sim, StickLean& stick, SnowT& snow, AnimatorT& animator, int board = Boards::AllMountain) const {
        ride(sim.tune);
        Boards::fit(sim.tune, board, sim.s.travel);
        sim.s.board = board;
        stick.keepsFront = on[Weight];
        stick.feetApart = on[Feet];
        stick.rolls = on[Rolls];
        animator.looseAtOnce = on[Falls];
        snow.felt = on[Tracks];
        animator.shaped = on[Carves];  // only how the body looks
    }
    void ride(Tuning& t) const {
        const Tuning now;
        const bool w = on[Weight];
        t.leanSpeed = !w ? 2.2 : on[Follow] ? now.leanSpeed : 4;
        t.quickFeet = w ? now.quickFeet : 0;
        t.edgeTime = w ? now.edgeTime : 0.09;
        t.edgeSpeed = w ? now.edgeSpeed : 1e9;
        t.lightTail = w ? now.lightTail : 0;
        t.heavyTail = w ? now.heavyTail : 0;
        t.noseGive = w ? now.noseGive : 0;
        t.noseSoaks = w ? now.noseSoaks : 0;
        t.pace = on[Speed] ? now.pace : 1;
        t.balance = on[Calm] ? now.balance : on[Speed] ? 0.465 : 0.476;  // a quarter faster there is a little less time to fall over
        t.lowSoaks = on[Stance] ? now.lowSoaks : 0;
        t.feetShift = on[Feet] ? now.feetShift : 0;
        t.bodyShift = on[Feet] ? now.bodyShift : 1;
        t.legLimit = on[Legs] ? now.legLimit : 6.5;
        t.wallFrom = on[Legs] ? now.wallFrom : 8;  // steeper than anything
        t.wallAll = on[Legs] ? now.wallAll : 9;
        const bool a = on[Air];
        t.airTwist = a ? now.airTwist : 0;
        t.airFeet = a ? now.airFeet : 0;
        t.armTip = a ? now.armTip : 0;
        t.armRoll = a ? now.armRoll : 0;
        t.lipTip = a ? now.lipTip : 0;
        t.lipRoll = a ? now.lipRoll : 0;
        t.slowLess = on[Calm] ? now.slowLess : 0;
        t.catchLight = on[Calm] ? now.catchLight : 1;
        const bool f = on[Follow];
        t.getsGoing = f ? now.getsGoing : 0;
        t.twistGoing = f ? now.twistGoing : 0;
        t.twistSpeed = f ? now.twistSpeed : 1e9;
        t.airTwistSpeed = f ? now.airTwistSpeed : 6;
        t.slopeGoes = on[Slopes] ? now.slopeGoes : 0;
        t.grace = on[Slopes] ? now.grace : 0;
        t.handHolds = on[Hands] ? now.handHolds : 0;  // which leaves them where they are
        t.pushes = on[Push] ? now.pushes : 0;
        t.fastWind = on[Fast] ? now.fastWind : 0;
        t.fastSnow = on[Fast] ? now.fastSnow : 0;
        t.steady = on[Fast] ? now.steady : 0;
        t.rears = on[Ends] ? 1 : 0;
        t.levels = on[Level] ? 0.5 : 0;
        t.handSaves = on[Saves] ? 0.8 : 0;
        t.pumps = on[Pump] ? 1 : 0;
        t.railTips = on[Rails] ? now.railTips : 0;
        t.swings = on[Swing] ? 1 : 0;
        t.windBack = on[Spin] ? now.windBack : -now.windBack;
        t.flipBack = on[Flips] ? now.flipBack : -now.flipBack;
    }
};

}  // namespace board
