// BoardSim: snowboard edge and balance model. Standard C++17, no engine dependency.
//
// Axes match Unreal (X forward, Y right, Z up, left-handed) but units are metres,
// radians, seconds. Convert to centimetres at the Unreal boundary.
//
// The rider is an inverted pendulum standing on the board, both side to side and along it. The
// only things that act on that pendulum are gravity, the force from the ground, and a limited
// amount of balancing effort. Losing balance comes out of that sum; no rule compares the inputs.
//
// Snow, ice, metal and rock all go through the same equations. A Surface is only numbers.
#pragma once
#include <algorithm>
#include <cmath>

namespace board {

struct Vec3 {
    double x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
};
inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 onPlane(const Vec3& v, const Vec3& n) { return v - n * dot(v, n); }

enum class Fall { None, WashedOut, OverEdged, CaughtEdge, Crumpled, Collided, OverNose };

struct Input {
    double lean = 0;  // left stick, -1..1, left/right as seen in the direction of travel
    // Foot weight on each side of the board, 0..1. Sides are named as seen riding nose
    // first, so they stay with the same part of the foot when the rider goes switch.
    // Regular riders have heels on the left and toes on the right; goofy is the reverse.
    double left = 0;   // left trigger
    double right = 0;  // right trigger
    double twist = 0;  // right stick, -1..1: hips and shoulders turning the board under the rider. The left one while jump is held, see StickLean.h
    double fore = 0;   // left stick up and down, -1..1: 1 leans over the end that leads, -1 sits back from it
    bool jump = false; // held, the rider gets down for a jump and a twist winds up the body; let go, both come undone
    double feet = 0;   // right stick up and down, -1..1: 1 presses the foot at the leading end down and lifts the other, -1 the reverse
    // The rider's own hands, each held out on its side while this is set. The one on the side they lean to reaches the
    // snow and drags on it; in the air each takes hold of the board on its side, which changes nothing about the jump.
    // Riders stand turned toward where they go, so the left hand is on the left of the way in either stance, and riding switch too.
    bool handLeft = false, handRight = false;
    // For pushing along on one foot: where the lean stick points on the hill, as long as it is pushed, whichever way the
    // board lies, and how far it is pushed forward, 0 to 1. StickLean fills them in; without them nobody ever pushes.
    Vec3 toward{0, 0, 0};
    double ahead = 0;
    // Also StickLean's: while jump is held, which way over the hill the body winds up for a flip, up to 1 long. The flip goes
    // the other way, like a spin does.
    Vec3 flips{0, 0, 0};
    double lifts = 0;  // how far they pick the back foot up to carry the tail over the snow, 0 to 1. See TailWhip.h
    int leads = 0;  // the end, 1 the nose and -1 the tail, that they have just brought round to lead on purpose. See SideHold.h
};

// What the board is touching. `hold` is how well an edge can sink in and push against it:
// 1 is groomed snow and 0 is anything an edge cannot cut.
struct Surface {
    double glide = 0.04;   // friction along the board
    double scrape = 0.10;  // friction sideways, before any help from an edge
    double hold = 1.0;
    double loose = 1.0;    // how much of it a sideways board can plough up into a pile
    double depth = 0;      // soft snow the board can sink through before something firm carries it, m
    double flies = 1;      // how much of it a fast board throws up into its own way, which slows it down: see fastWind. 0 is packed too hard for that
    double heavy = 1;      // how much a nose that has gone under is held back by it. Cold, dry powder weighs next to nothing
    double icy = 0;        // how much of it is ice, which gives a board no snow to throw: see Snow::shave. The ride doesn't ask
};
inline Surface mix(const Surface& a, const Surface& b, double t) {
    return {a.glide + (b.glide - a.glide) * t, a.scrape + (b.scrape - a.scrape) * t, a.hold + (b.hold - a.hold) * t,
            a.loose + (b.loose - a.loose) * t, a.depth + (b.depth - a.depth) * t, a.flies + (b.flies - a.flies) * t, a.heavy + (b.heavy - a.heavy) * t, a.icy + (b.icy - a.icy) * t};
}
namespace surfaces {
inline constexpr Surface groomed{};
inline constexpr Surface powder{0.06, 0.14, 0.8, 1.4};
inline constexpr Surface medium{0.06, 0.14, 0.75, 1.4, 0.2};  // soft enough to land in, too shallow to lose the nose in
inline constexpr Surface untouched{0.06, 0.14, 0.75, 1.4, 0.25};  // beside a line between trees that everybody rides
inline constexpr Surface deep{0.06, 0.14, 0.7, 1.4, 0.5};  // powder that nobody has packed down
inline constexpr Surface bottomless{0.06, 0.14, 0.7, 1.4, 0.8, 1, 0};  // cold and light, up to the waist, as it gathers under a cliff
inline constexpr Surface chopped{0.09, 0.13, 0.95, 1.2};  // cut up by boards and never groomed, as between trees: firm but slow
inline constexpr Surface churned{0.13, 0.15, 0.95, 1.2};  // pushed together into loose heaps by everybody who cuts the same corner: slower still
inline constexpr Surface metal{0.05, 0.06, 0.0, 0.0};
inline constexpr Surface wood{0.10, 0.12, 0.0, 0.0};  // a log, barked by many boards
inline constexpr Surface rock{0.35, 0.45, 0.0, 0.0};
inline constexpr Surface firm{0.04, 0.10, 1.0, 0.25};  // groomed and then packed hard: an edge holds as well, but boards hardly mark it
// The snow of paths and pieces that may turn over, pressed on by everybody who rides them: a loop needs all of a rider's speed.
inline Surface pressed(Surface s) { s.flies = 0; return s; }
// How firm snow is, 0..1, for drawing it: 1 is groomed or cut up, 0 is powder.
inline double firmness(const Surface& s) {
    const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
    return (1 - ease(s.depth / 0.12)) * (1 - ease((s.loose - chopped.loose) / 0.15));
}
inline Surface ice() { Surface s = mix(groomed, metal, 0.8); s.icy = 1; return s; }
// Scraped by everybody who turns there: as slippery as if three tenths of it were ice, but it is snow, and is drawn as snow.
inline Surface scraped() { Surface s = mix(firm, ice(), 0.3); s.icy = 0; return s; }
// Loose snow slides off steep ground, from about 40 degrees on and all of it at 50. What stays is packed hard, or as
// icy as it was: an edge holds in it, but nothing lies on it to plough or leave a track in. `flat` is the upward part
// of the ground's normal.
inline double bares(double flat) { const double t = std::max(0.0, std::min(1.0, (0.77 - flat) / 0.13)); return t * t * (3 - 2 * t); }
inline Surface lying(const Surface& snow, double flat) {
    if (flat >= 0.77 || snow.loose <= 0) return snow;
    Surface packed = snow.loose < 1 ? snow : groomed;
    packed.loose = packed.depth = 0;
    return mix(snow, packed, bares(flat));
}
}  // namespace surfaces

// The ground directly under the board. A drop is a sudden fall in `point`; anything that
// rises by more than Tuning::stepHeight at once is a wall, whether box side, rock or tree.
struct Ground {
    Vec3 normal{0, 0, 1};
    Vec3 point{0, 0, 0};
    Surface surface;
    double rut = 0;  // how far tracks in the snow put `point` above or below the hill itself, m
    bool bends = false;  // snow that may turn over, as in a loop (Paths.h): see carryTime in Tuning
    // Where the whole land folds (Fold.h) the ride goes on as if its hill lay still, and gravity leans instead.
    Vec3 down{0, 0, -1};
    Vec3 turns{0, 0, 0};  // how fast the land turns under someone going down the hill, rad/m about each axis
    double curls = 0;     // and how fast it tips up to the right for someone going that way, rad/m
    bool apart = false;   // not the hill, so the tracks that are kept by x and y don't lie on it
    // Across something hard that is narrower than the board or the stance, such as a box or a rail: which way the board can tip over it,
    // to its right as it goes down the hill. 1 long with the metal under the feet, and half that where only an end or an edge still
    // lies on it. Zero on all that is as wide as a hill, and on a hollow box, which the board lies in.
    Vec3 over{0, 0, 0};
};

// Starting values, most of them chosen for feel, not measured from a real board.
// How far down into a careful crouch people go for a speed, 0 to 1. None of it up to 3 m/s, all of it at 15.
inline double lowAt(double speed) {
    const double t = std::max(0.0, std::min(1.0, (speed - 3) / 12));
    return t * t * (3 - 2 * t);
}

// How fast the whole ride runs against the slope it is on. The hill, the snow and the board work in the ride's own
// time, which passes this much quicker than the clock, so every speed is higher by as much and the lines, the grip in
// g, the jumps and the stopping distances are what they were. The rider's feet, body and balance stay in real time.
inline constexpr double ridePace = 1.25;

struct Tuning {
    double pace = ridePace;       // see above; 1 is the slope as physics has it
    double gravity = 9.81;
    double maxLean = 0.90;        // full stick, rad
    double maxEdge = 1.05;        // full trigger, rad
    double triggerCurve = 1.3;    // above 1 gives finer control near zero
    // The stick says where the body should be, and the body follows. It can only go so fast, and has to get up to that
    // speed and slow down again, so a stick thrown from side to side turns no one round on the spot.
    double getsGoing = 0.10;      // s to get a move to its top speed, or out of it; 0 is a body without weight
    double leanSpeed = 3.8;       // fastest the rider can move their body, rad/s
    double twistSpeed = 16.0;     // fastest they can twist the board on the snow, 1 is from none to all of it, 1/s
    double twistGoing = 0.04;     // the same as getsGoing for that; the board itself takes `yawTime` on top
    double quickFeet = 0.85;      // share of such a move made by the feet, which slide the light board under the body
    double edgeTime = 0.05;       // ankle response, s
    double edgeSpeed = 10.0;      // fastest an ankle can roll, rad/s
    double comHeight = 1.0;       // m, standing easily
    double lowSoaks = 1.0;        // share of a sudden change in the sideways push that a rider crouching low takes up in the legs
    double lowReach = 0.30;       // the most of it that bent legs have room for, in g
    double lowFeels = 0.40;       // how long until a new push is through to the body, s
    double lowTime = 0.5;         // how long a rider takes to get down for the speed, s
    double balance = 0.55;       // how forgiving riding is: sideways imbalance a rider working at it can absorb, in g
    double slowLess = 0.10;       // share of that missing when hardly moving: a slow board can't be steered back under you
    double slowFrom = 8, slowTo = 14;  // m/s: all of it is missing up to the first speed, none from the second
    double reflexes = 0.35;       // the same for one who touches nothing
    double cradle = 5.0;          // snow on both sides of a sunk board steadies it: how much more they absorb, per metre deep
    double reflexSpeed = 4.0;     // speed by which only half of that is automatic, m/s
    double reflexLeast = 0.12;    // share of it that is automatic at any speed
    double slackTime = 1.0;       // how long a rider stays braced after easing off, s
    double balanceP = 40, balanceD = 13;
    double fallAngle = 1.2;       // past this the rider is down, rad
    // A lesson can slow a rider down and leave the one move it is about at its real speed: how much quicker that move is
    // than the rest of the ride. 1 for everybody else. See School.h.
    double quickEdge = 1, quickLean = 1, quickTwist = 1, quickFore = 1;
    double sidecut = 9.0;         // m; smaller turns tighter
    double edgeDrag = 0.05;       // extra friction along a buried edge
    double slides = 1;            // share of that and of the snow's own friction that this board's base and edges feel
    double edgeGrip = 1.7;        // sideways grip of an edge buried in groomed snow, in g
    double calm = 0;              // how much more of that is left at speed, as a share, where a stiff board lies still and a soft one shakes
    double calmFrom = 8, calmTo = 16;  // m/s: none of it up to the first speed, all from the second
    double catchGrip = 2.5;       // grip of an edge that leads the slide, in g
    double catchDigs = 0.50;      // m of sliding sideways before a leading edge has dug in and trips the board with all of it.
    double catchLight = 0.10;     // share of that at first, so a new edge set while the board still drifts only drags a little
    double catchAngle = 0.10;     // tilt at which a leading edge fully bites, rad
    double skidGrip = 0.45;       // share of edgeGrip left once the edge skids instead of cutting
    double gripAngle = 0.26;      // slip angle where a cutting edge starts to break loose, rad
    double skidAngle = 0.61;      // slip angle where it is fully skidding, rad
    double twistRate = 3.5;       // how fast the board pivots with all of a twist behind it, rad/s
    double swings = 1;            // how much of a board's own weight and length is felt in that, see Boards::fit. 0 turns them all alike
    double twistFlat = 0.35;      // share of a twist that needs neither lean nor foot weight
    double twistLean = 0.30;      // share that comes from leaning into it; the rest needs an edge to push on
    double baseDrag = 3.2;        // how much sideways friction under a flat base resists a twist
    double edgeLock = 0.85;       // how much of that a cutting edge takes away
    double tailFlick = 0.7;       // how much faster than twistRate the back leg swings a tail that carries no weight
    double lightTail = 1;         // how far weight on the front foot frees the tail for that
    double feetShift = 1;         // how much of the weight pressing with one foot puts on it
    double bodyShift = 0.35;      // how much leaning the body all the way over it does
    double feetSpeed = 10;        // how fast the feet change over, 1 is from even to all the way, 1/s
    double liftUp = 0.05;         // time to pick the back foot up, s
    double liftDown = 0.16;       // and to set it down until the tail stands on the snow again, s
    // Three tries, all 0 for as long as they are switched off, see Trials.h.
    // Standing on one end of the board: weight far enough over the tail or the nose tips the board up onto it, the more the further
    // out it is, and the feet then press out there. So a rider who lands on the tail is not down yet, and can hold it or bring it
    // back. In soft snow that end sinks instead.
    double rears = 0;             // 1 with it
    double rearFrom = 0.30;       // how far from the middle the feet have to press for that, m
    double rearLate = 1.1;        // going over by themselves they get there when the feet would need this many times what they can do
    double rearPulls = 0.10;      // the same with the other foot pulled all the way up, which is a butter
    double rearOut = 0.16;        // how much further out the board stands for each rad it is up, m
    double rearRoom = 0.045;      // how far to either side of there the feet can press, m
    double rearMost = 1.25;       // no board goes up further, rad
    double rearNose = 0.55;       // the angle on the nose, for the same place of the feet, as a share of the one on the tail: it is harder to stand on
    double rearHelps = 0.7;       // up there the body follows the pull to the side by itself, for this share. The sticks have enough to do
    double rearTime = 0.13;       // time to go up or come down, s
    // Coming down, a board the feet have already turned to the slope leaves the legs that much less to take up.
    double levels = 0;            // how far the feet can tip the board for that, rad, in place of airFeet
    // A hand put down when they are going over that way, to the side or backward, pushes them up again for as long as the arm lasts.
    double handSaves = 0;         // how hard at most, in g
    double handBack = 0.24;       // lean backward from which it reaches the snow, all the way 0.2 further, rad
    double armLasts = 0.55;       // s of pushing that hard before the arm gives way
    double armRests = 4.0;        // s until it is as good as new
    double saveDrag = 0.30;       // what pushing that hard slows them, in g
    double liftHolds = 0.5;       // share of the grip that is the front foot's, with the tail off the snow
    double heavyTail = 0.5;       // share of a twist lost with all the weight on the back foot
    double pileLength = 4.0;      // sideways slide that ploughs up a full pile if none spills, m
    double pileSpill = 0.6;       // time for a pile to spill away by itself, s
    double pileShed = 1.5;        // run along the board's length that clears it past the raised tip, m
    double pileDrag = 0.35;       // force to shove a full pile of groomed snow, in g per m/s
    double slipScale = 0.30;      // m/s of slip at which grip saturates
    // On a box or a rail no edge steers, but a rider who leans to one side of it presses the board down there. It tips over
    // the metal, and what carries them then pushes that way too. Only off a flat base: up on an edge there is nothing to tip.
    double railTips = 0.24;       // the most of that push, in g
    double railLean = 0.45;       // lean across the board that brings all of it, rad
    double railFore = 0.12;       // the same along it, for a board that lies across the rail
    double railFeels = 0.15;      // share of it that they get by themselves against slipping aside, without bringing them back to the middle
    double railSlip = 0.5;        // m/s of slipping at which that is all there
    double railFrees = 0.8;       // how little the metal holds a board against a twist: it only touches what lies between the feet
    double yawTime = 0.12;        // s
    double alignRate = 2.5;       // flat board swinging to point where it is going, 1/s
    double fallLineRate = 4.0;    // flat board swinging downhill, 1/s
    double airDrag = 0.0045;      // 1/m
    // What stops the ride from going faster and faster. A slope pulls pace^2 times as hard here as a real one, so against
    // the wind of a real rider everybody would end up 1.25 times too fast. From `fastFrom` on the wind grows to match,
    // and the snow, which has to get out of the way ever quicker, holds a little more too. Nothing below that changes.
    double fastWind = 0.0020;     // how much more air there is to push through, 1/m
    double fastSnow = 0.35;       // how much more the snow holds, as a share of its glide
    double fastFrom = 29, fastTo = 33;  // none of it up to the first speed, all of that at the second and ever more past it, m/s
    // An edge can turn the board no harder than the snow holds it. Past the speed where a carve asks for all of that, the
    // same edge draws a wider turn with the same push, so riding gets no harder from there on.
    double steady = 1;            // 0 turns as tight as the sidecut at any speed, and tears the edge loose
    double pushesOut = 1.5;       // how much of that a full twist into the turn takes away again
    double steadyRoom = 1.0;      // that speed, as a share of what the grip works out to
    double slideFriction = 0.45;  // after a fall
    double halfWidth = 0.13;      // board centre to edge, m
    double hardTilt = 0.03;       // tilt at which the base leaves a hard surface, rad
    double softTilt = 0.17;       // extra tilt before it leaves snow that the edge sinks into, rad
    double bodyInertia = 0.10;    // roll inertia about the rider's middle, relative to about their feet
    double sheer = 0.6;           // ground whose normal points up less than this, about 53 degrees, is a cliff, and nobody's legs follow it down
    double pumpPulls = 4;         // and ground that falls away faster than this, g, is an edge: legs can't push a board down that quickly
    double absorbTime = 0.10;     // how long the legs take to soak up a bump, s
    double legLimit = 10.6;       // load at which the legs give way, in g
    double stepHeight = 0.20;     // tallest sudden rise the board can ride over, m
    double noseReach = 0.75;      // from the middle of the board to its tip, m
    double bodyReach = 0.35;      // half the width of a fallen rider, m
    double airControl = 2.0;      // how fast the rider can shift their lean in the air, rad/s^2
    // Along the board. The feet stand apart that way, which holds the rider without any effort.
    double maxFore = 0.22;        // full stick, rad from where the rider stands balanced
    double frontFoot = 0.25;      // the leading foot also pulls its end of the board up; m further back at full stick
    double foreEase = 0.5;        // how long the rider takes to lean into a steady push or drag, s
    double unready = 0.5;         // share of the push on a buried nose that they never get used to
    double foreSpeed = 1.6;       // fastest the rider can move their weight along the board, rad/s
    double stance = 0.32;         // how far from the middle the feet can press, m
    double legsGive = 0.5;        // share of a change in the slope along the board that the knees take up
    double noseGive = 0.5;        // share of a bump's tilt that a nose with no weight on it takes up
    double kneeRoom = 0.8;        // share of a change in the slope along the board that a front foot pulled all the way up leaves room for
    double noseSoaks = 1.5;       // how much longer it spreads the bump's push over
    double foreP = 18, foreD = 8;
    // Without a thought people stay square to the snow. What they lean on purpose for a turn comes on top of that.
    double slopeGoes = 0.5;       // share of a change in the slope that the body goes along with by itself
    // Grace after the slope changes or the snow hits hard: for a moment the rider absorbs more, and then that fades.
    double grace = 1;             // 0 is none, 1 all of what follows
    double assist = 0;            // help with the lean while it lasts. Only the easier difficulties have it (Helper.h)
    double graceTime = 2.0;       // from all of it to none, s
    double graceTilt = 0.12;      // a change in the slope that brings all of it, rad
    double graceFrom = 0.04;      // and one too small to count
    double graceOver = 0.4;       // how long a slope takes to be the one the rider is used to, s
    double graceHit = 0.5;        // how much heavier or lighter than usual a rider gets before it counts, in g
    double graceWide = 0.75;       // how much more upset the rider absorbs, as a share of the usual
    double graceHelp = 0.7;       // with all of the assist, share of a lean further off balance than graceRoom that is taken back
    double graceRoom = 0.25;      // how far off balance they can lean before that sets in, so it never steers for them, rad
    double graceGoes = 0.4;       // and how much more of the slope the body goes along with
    // Where the snow turns the rider over and presses hard, as in a loop (Ground::bends). It would hold on a hill too, but
    // there it would change how drops into powder and the halfpipe ride.
    double carryTime = 0.12;      // how long it takes the body to go along with snow that keeps on turning, s
    double carryFrom = 1.2;       // the turning it takes for that, all of it from twice as much, rad/s
    double carryMost = 6.0;       // the most of it that counts, so that a landing stays a jolt, rad/s
    double pressFrom = 1.8;       // load past which the feet hold more, all of it from 1 more, in g
    // Jumping. The legs push from however far down the rider got, and that gives the speed off the snow.
    double jumpDown = 0.15;       // how quickly the rider gets down for it, s; a tap gets a little way
    double jumpReach = 0.21;      // how far the legs push from all the way down, m
    double jumpPush = 2.0;        // how hard, on top of carrying the rider, in g
    // A tap of the same button lifts the legs for a beat and puts them back down, without a jump. Over a crest and down its
    // far side that is a pump, and right at a touchdown it is a stomp. Off unless switched on, see Trials.h.
    double pumps = 0;             // 1 with it
    double tapMost = 0.105;       // held for less than this it is a tap, s: one of a tenth of a second still is
    double tapAir = 0.20;         // the same for a press that began in the air, to stomp the landing, s
    // Held longer it is a jump, and how long says which: a small hop, a full one, and in the end one off the tail as well.
    double hopMost = 0.375;       // held for less than this it is a small hop, s
    double hopPush = 0.65;        // the share of the push that goes into that one
    double hopBends = 0.75;       // and how far they get down for it at most
    double tailFrom = 1.0;        // held for longer than this they sit back and bend the tail, s
    double tailTime = 0.25;       // how long that takes, s
    double tailBend = 0.15;       // how far the end of it comes up, m
    double tailHard = 150;        // how stiff it is, for each kg of the rider, N/m. What it takes to bend comes back in the jump
    double pumpReach = 0.40;      // how far the body comes down to the board and goes up again, m
    double pumpDown = 0.30;       // how long the legs take to straighten again, s
    double pumpHolds = 0.15;      // how much of the weight legs that straighten keep on snow that falls away under them, in g
    double stompHolds = 0.25;     // how much more load a landing on legs that are just folding can take, as a share
    double pumpWide = 0.12;       // how much further off balance the rider can be after any pump on the snow, as a share: feet set, weight in the middle
    double stompWide = 0.30;      // and how much further off balance the rider can be after it, as a share
    double stompTime = 1.0;       // until that is gone, s
    double stompLate = 0.12;      // how long after the touchdown a tap still steadies, s
    double stompFrom = 0.35;      // a tap near the end of a shorter jump than this, s, was hardly meant for its landing
    // Riding up something steep, a push square to it would throw the rider back down into a halfpipe. There they
    // push only as far out as it takes to come down on the same wall, and turn the board over to point down it.
    double wallFrom = 0.6;        // steepness from which they do, all of it from wallAll on, rad
    double wallAll = 1.0;
    double wallClear = 0.6;       // speed away from the wall they aim for, m/s
    double wallRise = 0.35;       // share of the push they have left that takes them further up
    double wallTurn = 5.0;        // fastest they turn the board over, rad/s
    // Off the top of a wall that stands nearly upright they do so without a jump too: the legs push off the last of it, no more than
    // it takes to drop back in. A bank or a quarter pipe is not that steep, and sends them over as ever.
    double lipFrom = 1.15;        // steepness from which they do, all of it from lipAll on, rad
    double lipAll = 1.35;
    double lipPush = 3.0;         // the most their legs give for it, m/s
    double windMost = 1.0;        // how far the shoulders turn against the board, rad
    double windSpeed = 4.0;       // how fast, rad/s
    double windSpin = 4.6;        // turning speed that the whole rider gets out of each radian, 1/s
    double windBack = 1;          // 1 spins the way the body comes undone, -1 the way it was twisted; see Trials.h
    // A flip is wound up the same way, along the hill in place of round the board. It turns the whole rider about the middle of the body.
    // Curled up a body turns faster and stretched out slower, so leaning the way it goes gets round sooner, and leaning
    // against it later.
    double flipSpin = 4.0;        // the most turning speed out of it, rad/s
    double flipBack = 1;          // like windBack, for flips
    double flipCurls = 0.45;      // how much faster all curled up, as a share
    double flipOpens = 0.50;      // and how much slower stretched out
    double spinCurls = 0.45;      // the same for a spin, with the stick that turns the board held the way it goes
    double spinOpens = 0.50;      // or against it
    double flipAbout = 0.8;       // from the board to the middle of the body, m
    double flipHead = 1.3;        // and to the top of the head, crouched, m
    // In the air there is nothing to push against, so how much the rider is turning in all stays as it was on leaving the
    // snow. One half of the body can still turn against the other, for as long as it does. Twisted at the hips, the board
    // goes one way and the shoulders the other. Circling arms tip the rest of the body the other way: some 6 kg m^2/s
    // against a crouched body of about 10 kg m^2. Whoever is already going over at the lip keeps going. All of that is a way
    // in the world, not on the board, so a lean forward tips a spinning rider forward all the way round.
    double airTwist = 1.15;       // how far the board turns against the shoulders, rad
    double airTwistSpeed = 3.4;   // how fast at most, rad/s
    double airFeet = 0.25;        // how far the feet tip the board along its length, one pressing and the other pulled up, rad
    double armTip = 0.65;         // how fast the arms tip the rider the way they are flying or back from it, at a full lean, rad/s
    double armRoll = 0.40;        // the same to the side, where they reach less
    double armTime = 0.12;        // how long the arms take to get going, s
    double lipTip = 2.0;          // how fast a body leans over at the lip, for each radian it is out of balance, 1/s
    double lipRoll = 0.6;         // the same to the side, less, or a wobble at the lip throws beginners over by the landing
    double lipMost = 0.5;         // the most of that, rad/s
    double landsUpTo = 1.2;       // how far off the snow's own tilt the board can come down and still have the feet under the body, rad
    // A hand on the snow. It can push up but not pull, so it holds a rider who leans too far, and does nothing for one
    // thrown the other way.
    double handTime = 0.10;       // how long it takes to put one out or take it back, s
    double handFrom = 0.42;       // lean from which it can reach the snow, with all its weight on it from handAll on, rad
    double handAll = 0.62;
    double handHolds = 0.22;      // how much more they absorb on that side, in g
    double handSinks = 2.0;       // how much less soft snow bears it, for each m deep
    double handLean = 0.10;       // how much further they dare to lean on it at a full stick, rad
    double handDrag = 0.03;       // what it slows them, in g
    // Soft snow. Planing is what 0.36 m^2 of base gets from throwing 130 kg/m^3 of snow downward,
    // with a rider of 80 kg. The rest is chosen for feel.
    double bearing = 1.0;         // load that sinks the board half way through soft snow, in g
    double squeeze = 1.0;         // what it takes to press snow together, in g per m/s
    double sinkTime = 0.25;       // how fast the board tips when the snow gives more at one end, s
    double padArm = 0.36;         // board centre to the middle of its front or back half, m
    double planing = 0.060;       // lift for each radian the board is tipped up against the snow, in g per (m/s)^2
    double tipHeight = 0.10;      // how far the nose and tail are raised, m
    double tipAngle = 0.35;       // how steeply, rad
    double tipShare = 0.04;       // share of the lift that the raised tip adds
    double noseDrag = 0.012;      // push of the snow on a buried nose, in g per (m/s)^2 for each metre under
    double noseWeight = 0.2;      // share of that which also presses the nose down
    // Out of speed on the flat, the back foot comes out of its binding and pushes. See `pushAlong` below.
    double pushes = 1;            // 0 and nobody ever does
    double pushAfter = 0.35;      // how long they have to stand there with the stick forward, s
    double pushSpeed = 3.2;       // as fast as that gets on the flat, m/s
    double pushPower = 3.0;       // how hard the foot pushes, m/s^2. This is also what it can climb
    double pushReach = 0.72;      // how far the foot goes back along the board in one push, m
    double pushSwing = 0.42;      // how long it takes to come forward again, s
    double pushRoom = 5;          // how far there must be no trunk ahead for them to strap in and ride, m
    double clipSpeed = 2.0;       // how fast they must be going to strap in, m/s
    double bumpSpeed = 3.5;       // running into something slower than this only stops them, m/s
    double footOut = 0.85;        // to undo the binding and get the foot onto the snow, s
    double footIn = 0.40;         // to bring it back and stamp it in, s
};

struct State {
    Vec3 pos, vel;
    Vec3 heading{1, 0, 0};    // tail to nose
    Vec3 up{0, 0, 1};         // out of the board's base; the ground normal while touching
    int board = 0;            // which of Boards.h they ride, so that everybody can draw it. The ride itself goes by the tuning
    bool airborne = false;
    double airTime = 0;       // length of the current or last jump, s
    double load = -1;         // force through the legs per unit mass, m/s^2; negative until first contact
    double yawRate = 0;       // positive turns the nose right
    double edge = 0;          // positive buries the board's right-hand edge
    double lean = 0;          // rider roll from `up`, positive right
    double leanRate = 0;
    double leanTarget = 0;    // the lean they have got to on the way to what the stick asks for
    double leanGoes = 0, pitchGoes = 0, feetGoes = 0, twistGoes = 0, shiftyGoes = 0;  // how fast each such move is going
    double twist = 0;         // how far they are twisting the board on the snow, -1 to 1
    double pitch = 0;         // rider's lean along the board from `up`, positive toward the nose
    double pitchRate = 0;
    double pitchTarget = 0;
    double feet = 0;          // which foot presses down while the other is lifted, 1 is the one toward the nose
    double reared = 0;        // how far the board is tipped up onto one end, rad: positive on its tail, negative on its nose
    double poised = 0;        // how far they mean to stay up there, 0 to 1
    double arm = 0;           // how much of what an arm can take is used up, 0 to 1
    double saving = 0;        // how hard a hand is pushing them up again, 0 to 1
    double lifted = 0;        // how far the tail is off the snow, 0 to 1
    double press = 0;         // where along the board the feet are pressing, m toward the nose
    Vec3 rolling;             // how fast the snow has been turning the rider over, rad/s about each axis
    double upright = 0;       // the pitch at which the rider feels upright, against drag they have got used to
    double noseSink = 0, tailSink = 0;  // how deep each half of the board is in soft snow, m
    double braced = 0;        // 0 slack, 1 actively working to balance
    double low = 0;           // how far the rider has got down for the speed, 0 to 1
    double sideUsual = 0;     // the sideways push that has got through to the body, m/s^2
    double coil = 0;          // how far down for a jump, 0 to 1
    double held = 0;          // how long the button has been down, s; it, beat, stomp and touched only with Tuning::pumps
    double tail = 0;          // how far the tail, whichever end that is now, is bent for an ollie, 0 to 1
    double owed = 0;          // speed that a press has brought so far, before it is clear whether it is a tap, m/s
    double worked = 0;        // speed that the last tap has brought, or cost, m/s. Only for what shows and tells how well it was timed
    double stomp = 0;         // how well the last landing was stomped, 0 to 1, fading
    double settled = 0;       // how much of that steadiness is left of the last pump, 0 to 1, fading
    double missed = 0;        // a tap meant for the last landing that came too early, down to -1, or too late, up to 1, fading. Only for what shows and tells it
    double touched = 9;       // since the last landing, s
    double reach = 0;         // how fast the legs are straightening after snow that falls away, m/s in the ride's own time
    double spring = 0;        // how fast the legs are straightening in one, m/s in the ride's own time, as is `spin`
    double wind = 0;          // how far the shoulders are twisted against the board for it, rad, positive right
    double spin = 0;          // turning speed the body has got out of coming undone, rad/s; the board joins in off the snow
    double spent = 0;         // twist of the stick that went into that wind-up, and does nothing more until it is let go
    double shifty = 0;        // how far the board is turned against the shoulders in the air, rad, positive right
    double tuck = 0;          // how far the feet have tipped it there, rad, positive nose down
    // In the air, each about an axis in the world that spinning does not take along, rad/s:
    Vec3 arms;                // how fast circling arms are tipping the rider
    Vec3 over;                // the same from going over at the lip, which nothing stops
    Vec3 flip;                // and from a flip; the last two in the ride's own time
    Vec3 leant;               // the lean they left the snow with, as a push of the stick, which takes no arms to hold
    Vec3 bow;                 // which way over the hill the body is wound up for a flip, up to 1 long
    Vec3 swung;               // how far a flip has carried the board from where it would be without, m
    double flipped = 0;       // how far they have flipped since they last left the ground, kept after landing, rad, always positive
    // How well timed the push of a tap is while it lasts: 1 brings as much as a good roller gives, below 0 it costs speed.
    double timing() const { return beat == 2 && !airborne ? std::tanh(worked / 0.12) : 0; }
    // In a spin: how far they pull themselves in to hurry it, up to 1, or stretch out to hold it back, down to -1.
    double pulls(double airTwist) const {
        const auto most = [](double v) { return std::max(-1.0, std::min(1.0, v)); };
        return airTwist > 0 && airborne ? most(shifty / airTwist) * most(yawRate / 2) : 0;
    }
    bool flips() const { return dot(flip, flip) > 0; }
    double handLeft = 0, handRight = 0;  // how far each of the rider's own hands is held out, for the snow or for the board, 0 to 1
    double handDown = 0;      // how much of its weight the one on the side they lean to has on the snow, 0 to 1
    bool hopped = false;      // the current or last time in the air began with the legs, not only with the ground
    double spun = 0;          // how far the board has turned since it last left the ground, kept after landing, rad, positive right
    int travel = 1;           // +1 nose first, -1 tail first
    bool small = false;       // the jump let go last was a small hop
    int beat = 0;             // a tap of the jump button: 1 the legs are coming up, 2 they are going down again
    int stood = 0;            // which end led when it stood up. Until it is down and the feet are even again, forward and back stay that way round however far it spins
    Fall fall = Fall::None;
    bool taken = false;       // a hole has them, and the body goes where this goes, see Gone.h
    Vec3 loose;               // off the land for good, and pulled this way instead, m/s^2 in real time. All zeros for everybody else, see Gone.h
    bool rising = false;      // down, and trying to get up by themselves; rider::Animator does it and says when
    bool helped = false;      // and somebody is on their way to pull them up, see Riders::help
    double grace = 0;         // 1 right after a change of slope or a heavy hit, fading; see Tuning. Kept up at every difficulty
    Vec3 used{0, 0, 1};       // the slope the rider is used to, as an upward normal
    double steady = 0;        // 1 just after getting up, while the rider keeps their own balance and lets the player take over
    // Pushing along with the back foot, on the snow in front of the toe edge.
    bool pushes = false;      // the foot is out, or on its way out; while it goes back in this is off already
    double foot = 0;          // how far it is out of its binding, 0 to 1
    double strides = 0;       // pushes so far. The part after the point is how far this one is: up to strideDown the foot is on the snow
    double stalled = 0;       // how long they have wanted to go forward and could not, s
    bool walks() const { return pushes || foot > 0; }  // no balance, no edges and no falls for as long as this is so
    // Telemetry for camera, animation, rumble and tuning.
    double rut = 0;           // how far a track under the board puts it above or below the hill itself, m
    double sideForce = 0;     // ground force toward the board's right, in g
    double balancedLean = 0;  // lean that would need no balancing effort, rad
    double strain = 0;        // 0 balanced, 1 at the limit of what the rider can absorb
    double slip = 0;          // sideways board speed, m/s
    double dug = 0;           // how far an edge that leads a slide has dug itself in, 0 to 1
    double slipAngle = 0;     // between where the board points and where it goes, 0..pi/2
    double pile = 0;          // snow heaped against the side that leads, positive on the right; 1 is full
    double skid = 0;          // 0 the edge is cutting along its length, 1 it is scraping across
    bool catching = false;    // the leading edge is digging in
    double push = 0;          // sideForce averaged over the last moments, in g
    double catchImpulse = 0;  // recent speed lost to a leading edge, m/s, signed
    double sink = 0;          // how deep the middle of the board is in soft snow, m
    double plunge = 0;        // how fast it is going deeper, m/s
    double lift = 0;          // share of the load carried by planing, in g
    double trim = 0;          // how far the board is tipped nose up in it, rad
    double buried = 0;        // snow over the tip that leads, m
    double nosePush = 0;      // how hard that snow holds the board back, in g
    double foreStrain = 0;    // like strain, along the board
    // In a chairlift (LiftRide.h). The ride itself never sets or reads these.
    bool seated = false;
    int chair = -1;           // of the nearest lift, from when somebody makes for it until they get off
    int seatSide = 0;         // -1 or 1: which half of the chair, 1 is the side toward the right of whoever sits in it
};

class BoardSim {
public:
    Tuning tune;
    State s;

    void reset(Vec3 pos, Vec3 heading, double speed = 0) {  // copies: they are often taken from the state that it clears
        s = State{};
        s.pos = pos;
        s.heading = heading * (1.0 / length(heading));
        s.vel = s.heading * speed;
        if (speed < 0) s.travel = -1;
    }

    // How much of the grace after a jolt the rider gets, 0 to 1. One who does nothing at all isn't trying to stay up.
    double eased() const { return tune.grace * smooth(s.grace) * std::max(s.braced, tune.assist); }

    // Sideways grip of an edge on the far side of a slide, in groomed snow, in g.
    static double edgeHolds(const Tuning& tune, double tilt, double skid, double speed) {
        return tune.edgeGrip * std::sin(tilt) * (1 - skid * (1 - tune.skidGrip)) * (1 + tune.calm * smooth((speed - tune.calmFrom) / (tune.calmTo - tune.calmFrom)));
    }

    // Radius of the turn that an edge draws, m, for each tan of its tilt: the sidecut's, until the grip is used up.
    // Pressed harder the edge holds more, and across a slope the hill pulls as well. Both bend the path, and a board that
    // came round slower than its path would end up on the wrong edge. `load` and `pull` are in m/s^2.
    static double radius(const Tuning& tune, double speed, double load = 0, double pull = 0) {
        const double most = tune.steadyRoom * tune.steadyRoom * (tune.edgeGrip * std::max(tune.gravity, load) + std::fabs(pull)) * tune.sidecut;
        return tune.sidecut * (1 + tune.steady * std::max(0.0, speed * speed / most - 1));
    }
    // How much of what only fast riders feel there is at this speed: 0 up to fastFrom, 1 at fastTo, and 4 twice as far on.
    static double rushing(const Tuning& tune, double speed) { const double t = std::max(0.0, (speed - tune.fastFrom) / (tune.fastTo - tune.fastFrom)); return t * t; }
    static double windDrag(const Tuning& tune, double speed, double flies = 1) { return tune.airDrag + tune.fastWind * flies * rushing(tune, speed); }

    // Riding away from the natural direction.
    bool ridingSwitch() const { return s.travel < 0; }

    // How far the weight is over the foot at the leading end (which = 1) or at the other (-1), 0 to 1.
    static double overFoot(const State& s, const Tuning& tune, int which) {
        return smooth((which * s.travel * (tune.feetShift * s.feet + tune.bodyShift * s.pitchTarget / tune.maxFore) - 0.2) / 0.7);
    }

    // How much weight the hand on the side they lean to has on the snow, 0 to 1. The other one is up in the air.
    static double handOn(const State& s, const Tuning& tune) {
        if (s.airborne || s.fall != Fall::None) return 0;
        return (s.lean * s.travel > 0 ? s.handRight : s.handLeft) * smooth((std::fabs(s.lean) - tune.handFrom) / (tune.handAll - tune.handFrom));
    }

    // Whether the board lies against a trunk with either end. `rise` says how far something stands above a place.
    template <class Rise> static bool against(const State& s, const Rise& rise) {
        for (double r = 0.1; r < 0.9; r += 0.1) for (const double way : {1.0, -1.0}) if (rise(s.pos + s.heading * (way * r)) > 1.2) return true;
        return false;
    }

    // Call at a fixed rate; 1/120 s is the intended step.
    void step(const Input& in, const Ground& g, double dt) {
        if (!pushAlong(in, g, [&](const Vec3&) { return g; }, [](const Vec3&) { return true; }, dt)) ride(in, g, dt);
    }

    // The same on a hill that can be asked its height anywhere, so that the nose and a fallen
    // body meet what stands in their way, and not only the middle of the board. On metal the whole base carries it.
    template <class Hill> void step(const Input& in, const Ground& middle, const Hill& hill, double dt) {
        if (dot(s.loose, s.loose) > 0) { s.airborne = true; s.vel = s.vel + s.loose * dt; s.pos = s.pos + s.vel * dt;
            if (s.taken) {  // to the middle of the hole, clear of its walls, and down to its floor
                const double slows = std::exp(-dt / 0.45);
                s.vel.x *= slows; s.vel.y *= slows;
                if (s.pos.z < middle.point.z) { s.pos.z = middle.point.z; s.vel.z = 0; }
            }
            return;
        }
        Ground g = hill.resting(middle, s);
        // In the air over the wall of a gap, that wall drawn on upward is something to run into, though the board is over its top already.
        // So what counts is the snow where this step ends, as long as the board is over that all through the step.
        if (s.airborne && s.fall == Fall::None && std::fabs(g.normal.z) < 0.3) {
            const Vec3 next = s.pos + s.vel * dt;
            if (const Ground there = hill.beneath(next); dot(next - there.point, there.normal) > 0 && dot(s.pos - there.point, there.normal) > 0) g = there;
        }
        if (pushAlong(in, g, [&](const Vec3& at) { return hill.beneath(at); }, [&](const Vec3& way) { return roomAhead(hill, g, way, tune.pushRoom) >= tune.pushRoom; }, dt)) {
            if (s.airborne || length(s.vel) <= 0) return;
            if (const double room = roomAhead(hill, g, s.heading, tune.noseReach); room < tune.noseReach) {  // up to a trunk and no further
                s.pos = s.pos - s.vel * dt;
                s.vel = {};
                Vec3 away{0, 0, 0};  // and off one that they stand right against, or they would never get past it
                for (int i = 0; i < 8; ++i) {
                    const Vec3 side = onPlane({std::cos(i * 0.7854), std::sin(i * 0.7854), 0}, g.normal);
                    if (hill.rise(s.pos + side * 0.2, g.normal) + g.rut > tune.stepHeight) away = away - side;
                }
                s.pos = s.pos + away * (0.3 * dt);
            }
            return;
        }
        // Beside a cliff its face goes on upward past the edge, as far as `ride` knows, and the head would hit air there. So ask what is under the head itself.
        headFree_ = s.airborne && s.flips() && g.normal.z < 0.6 && hill.rise(s.pos + s.up * tune.flipHead, g.normal) < 0;
        ride(in, g, dt);
        headFree_ = false;
        if (s.fall == Fall::None) {
            meet(hill, g, s.heading * double(s.travel), tune.noseReach);
            return;
        }
        const double speed = length(s.vel);
        if (speed < 0.05) return;
        const Vec3 ahead = s.vel * (1 / speed), aside = cross(s.up, ahead);
        for (const double turn : {0.0, 0.8, -0.8, 1.57, -1.57}) meet(hill, g, ahead * std::cos(turn) + aside * std::sin(turn), tune.bodyReach);
    }

    // Of one push, the part that the foot is on the snow.
    static constexpr double strideDown = 0.4;
    // What it takes to keep a flat board moving over this, as the sine of a slope: friction, and pressing a trench through soft snow.
    double resists(const Surface& under) const { return under.glide * tune.slides + tune.bearing * under.depth * (std::log(2.0) - 0.5) / (4 * tune.padArm); }

private:
    bool headFree_ = false;  // upside down with nothing but air where the head is, though the ground below is as steep as a wall

    void ride(const Input& in, const Ground& g, double dt) {
        const int sub = 2;
        const Input hands = s.steady > 0 ? steadied(in, dt) : in;
        hurry(1 / tune.pace);
        for (int i = 0; i < sub; ++i) advance(hands, g, tune.pace * dt / sub, dt / sub);
        hurry(tune.pace);
        s.rut = s.airborne ? 0 : g.rut;
    }

    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
    static double sign(double v) { return v < 0 ? -1.0 : 1.0; }

    // Between the speeds that everybody else sees and those in the ride's own time.
    void hurry(double by) {
        s.vel = s.vel * by;
        s.yawRate *= by;
        s.plunge *= by;
        s.slip *= by;
    }

    // Somebody who has just got up lands with the board flat and pointing down the hill, and balances for the
    // first two seconds. It gives way to the player's own hands sooner, from the first press on.
    Input steadied(const Input& in, double dt) {
        const bool taken = std::max({std::fabs(in.lean), in.left, in.right, std::fabs(in.twist), std::fabs(in.fore), std::fabs(in.feet)}) > 0.15 || in.jump;
        if (!s.airborne) s.steady = std::max(0.0, s.steady - dt / (taken ? 0.8 : 2.0));
        const double w = smooth(2 * s.steady);
        const double back = 0.5 * smooth((s.sink - 0.05) / 0.08);  // sat back in deep snow, to keep the nose up
        const auto mix = [w](double own, double held) { return own + (held - own) * w; };
        return {mix(in.lean, clamp(s.balancedLean * s.travel / tune.maxLean, -1, 1)), mix(in.left, 0), mix(in.right, 0), mix(in.twist, 0), mix(in.fore, -back), in.jump, mix(in.feet, 0), in.handLeft, in.handRight, in.toward * (s.airborne ? 1 - w : 1), in.ahead, in.flips};
    }

    // ---------- pushing along ----------
    // Somebody who has run out of speed where the hill won't start the board again takes the back foot out, sets it on the snow in
    // front of the toe edge and pushes, like on a scooter. The lean stick says which way. Nothing here can throw them over. Once the hill
    // ahead carries the board they stamp the foot back in and ride. All of it is in real time and real speeds.
    // Says whether it has made this step, in place of the ride. `at` gives the ground at another place, and
    // `open` says whether nothing stands close ahead.
    template <class At, class Open> bool pushAlong(const Input& in, const Ground& g, const At& at, const Open& open, double dt) {
        if (s.fall != Fall::None || s.seated || tune.pushes <= 0) { s.pushes = false; s.foot = s.stalled = 0; return false; }
        const Vec3 n = g.normal * (1.0 / length(g.normal));
        const Vec3 pull = onPlane(g.down, n);
        const double holds = resists(g.surface), steep = length(pull), stick = std::min(1.0, length(in.toward));
        if (!s.walks()) {
            // Not on a hill that would take them if they let it: whoever stands on that has stopped on purpose, or is letting it slip.
            // In a hollow, such as the well round a tree, the hill leads nowhere however steep its sides are.
            const double creeps = length(s.vel);
            const bool idle = !s.airborne && !in.jump && stick > 0.5 && creeps < 1, forward = in.ahead > 0.5;
            const bool still = idle && forward && creeps < 0.4 && steep < holds + 0.08 && dot(pull, in.toward) < (holds + 0.012) * stick;
            const bool stuck = still || (idle && (hollow(at, pull, holds) || against(s, [&](const Vec3& to) { return at(to).point.z - to.z; })) && (forward || shutIn(at)));
            s.stalled = stuck ? s.stalled + dt : 0;
            if (s.stalled < tune.pushAfter) return false;
            s.pushes = true;
            s.stalled = s.strides = 0;
            s.travel = 1;
        }
        const double high = dot(s.pos - g.point, n);
        if (high > 0.25) { strapIn(); return false; }  // off a ledge, which the ride knows about
        if (high < -tune.stepHeight) {  // half in a trunk, after a bump: out of it by the shortest way
            Vec3 out = s.vel * -1;
            double nearest = 1;
            for (int i = 0; i < 16; ++i) for (double r = 0.1; r < nearest; r += 0.1) {
                const Vec3 to = onPlane({std::cos(i * 0.3927), std::sin(i * 0.3927), 0}, n);
                const Ground there = at(s.pos + to * r);
                if (dot(s.pos + to * r - there.point, there.normal) > -tune.stepHeight) { nearest = r; out = to; break; }
            }
            s.pos = s.pos + out * dt;
            s.vel = {};
            return true;
        }
        s.pos = s.pos - n * high;
        s.up = s.used = n;
        s.heading = onPlane(s.heading, n);
        s.heading = s.heading * (1.0 / length(s.heading));
        const Vec3 right = cross(n, s.heading);
        double speed = dot(s.vel, s.heading);

        // Round to where the stick points, on the foot that stays strapped in. Across a steeper bit the board comes round by itself.
        const double off = stick > 0.2 ? std::atan2(dot(in.toward, right), dot(in.toward, s.heading)) : 0;
        const double way = std::fabs(off) > 2.6 && std::fabs(s.yawRate) > 0.2 ? sign(s.yawRate) * std::fabs(off) : off;  // right behind them, one way round is as good as the other
        const double most = 2.8 - 0.4 * clamp(speed, 0, tune.pushSpeed), steeper = std::max(0.0, steep - holds - 0.06);
        const bool sunk = steeper > 0 && hollow(at, pull, holds, 0.3);
        const double lets = stick > 0.2 ? clamp(dot(pull, in.toward) / std::max(steep * stick, 1e-6) + 0.3, 0, 1) : 1;  // unless they want up it
        const double slips = sunk ? 0 : 6 * lets * steeper * dot(pull, right) / std::max(steep, 1e-6);
        const double wants = s.pushes ? (clamp(4 * way, -most, most) + slips * 4) * smooth((s.foot - 0.5) / 0.3) : 0;
        s.yawRate += (wants - s.yawRate) * (1 - std::exp(-dt / tune.yawTime));
        turn(dt);

        // The foot. On the snow it stays where it is and the board goes past it.
        const double down = dot(pull, s.heading), drive = s.pushes && s.foot >= 1 ? stick * smooth((std::cos(off) - 0.3) / 0.5) : 0;
        const double part = s.strides - std::floor(s.strides);
        const bool planted = part < strideDown;
        double gets = tune.gravity * (down - holds);
        if (s.foot >= 1) {
            const double climbs = smooth((holds - down - 0.15) / 0.1);  // up something steep they stamp the foot in and go step by step
            if (planted && drive > 0.05) gets += (tune.pushPower + climbs * tune.gravity * (holds - down)) * clamp((1.1 * tune.pushSpeed * (1 - 0.6 * climbs) * drive - speed) / 0.5, 0, 1);
            else if (sunk && drive <= 0.05) gets = std::min(gets, -2.0);  // no sliding down to the trunk unless they mean to
            else if (stick > 0.2 && std::cos(off) < -0.2) gets -= 2;  // turning back, the foot stops them first
            if (speed > 1.2 * tune.pushSpeed) gets = std::min(gets, 0.0);  // and it keeps a short dip from running away with them
            double goes = planted ? std::max(speed, drive > 0.05 ? 0.5 : 0) / tune.pushReach * strideDown : (1 - strideDown) / tune.pushSwing;
            if (drive <= 0.05) {  // held clear of the snow while they glide, and set down once they stand
                if (!planted && speed > 0.35) goes = part < 0.85 ? goes : 0;
                if (planted && speed < 0.1) goes = 0;
            }
            s.strides = !planted && part + goes * dt >= 1 ? std::floor(s.strides) + 1 : s.strides + goes * dt;
        }
        if (s.pushes && s.foot < 1) speed *= std::exp(-dt / 0.08);  // whichever way the board still crept, it stands while they take the foot out
        else speed = std::max(0.0, speed + gets * dt);  // the foot on the snow never lets them roll back
        s.vel = s.heading * speed;

        if (s.pushes && s.foot >= 1 && speed > tune.clipSpeed && down > holds + 0.015 && hillCarries(at, speed) && open(s.heading) && open(s.heading + right * 0.3) && open(s.heading - right * 0.3)) s.pushes = false;
        s.foot = clamp(s.foot + (s.pushes ? dt / tune.footOut : -dt / tune.footIn), 0, 1);
        calmDown(g, dt);
        if (!s.pushes && s.foot <= 0) strapIn();
        s.pos = s.pos + s.vel * dt;
        return true;
    }

    // Whether the hill keeps them going from here without the foot: over the next 12 m it has to give back what the snow takes,
    // and on the way there nothing may stop them, such as the far side of a well.
    template <class At> bool hillCarries(const At& at, double speed) const {
        const double from = 0.5 * speed * speed / (tune.pace * tune.pace), stride = 0.75;
        const Vec3 way = level(s.heading);
        double takes = 0, left = from, lowest = s.pos.z;
        for (int i = 1; i <= 16; ++i) {
            const Ground there = at(s.pos + way * (stride * i));
            takes += resists(there.surface) * stride;
            left = from + tune.gravity * (s.pos.z - there.point.z - takes);
            lowest = std::min(lowest, there.point.z);
            if (left < 0.4 * from || there.point.z > lowest + 0.3) return false;
        }
        return left >= from;
    }

    // Whether a board let go here would soon stand still again: within 4 m straight down from here the snow or a trunk rises
    // higher than it can get. With a `rim`, m, also when it only has to climb that much on the far side.
    template <class At> bool hollow(const At& at, const Vec3& pull, double holds, double rim = 1e9) const {
        const Vec3 way = level(pull);
        double lowest = s.pos.z;
        for (double r = 0.3; r < 4; r += 0.3) {
            const double z = at(s.pos + way * r).point.z;
            if (z > s.pos.z - holds * r || z > lowest + rim) return true;
            lowest = std::min(lowest, z);
        }
        return false;
    }
    // Whether something rises close by, on any side. Out of there the stick may point any way, for they often face the trunk.
    template <class At> bool shutIn(const At& at) const {
        for (int i = 0; i < 8; ++i) for (const double r : {1.0, 2.0})
            if (at(s.pos + Vec3{std::cos(i * 0.7854), std::sin(i * 0.7854), 0} * r).point.z > s.pos.z + 0.4) return true;
        return false;
    }
    static Vec3 level(const Vec3& v) { return Vec3{v.x, v.y, 0} * (1 / std::max(1e-9, std::hypot(v.x, v.y))); }

    // What the ride keeps about edges, balance and snow goes back to rest, so that nothing old is left in it when it takes over.
    void calmDown(const Ground& g, double dt) {
        const double fades = std::exp(-dt / 0.12);
        for (double* v : {&s.edge, &s.lean, &s.pitch, &s.feet, &s.lifted, &s.reared, &s.saving, &s.twist, &s.shifty, &s.wind, &s.coil, &s.tail, &s.low, &s.pile, &s.push, &s.handLeft, &s.handRight, &s.strain, &s.sideForce, &s.balancedLean, &s.upright, &s.press, &s.catchImpulse, &s.skid}) *v *= fades;
        s.leanTarget = s.lean; s.pitchTarget = s.pitch;
        s.leanRate = s.pitchRate = s.leanGoes = s.pitchGoes = s.feetGoes = s.twistGoes = s.shiftyGoes = s.sideUsual = s.spring = s.spin = s.spent = s.tuck = 0;
        s.arms = s.over = s.flip = s.bow = s.swung = {};
        s.handDown = s.slip = s.slipAngle = s.dug = s.nosePush = s.foreStrain = s.buried = s.trim = s.lift = s.plunge = s.braced = s.steady = s.grace = s.held = s.stomp = s.settled = s.missed = s.reach = s.tail = s.owed = s.worked = 0;
        s.beat = 0;
        s.catching = false;
        s.rolling = {};
        s.sink += (0.5 * g.surface.depth - s.sink) * (1 - std::exp(-dt / 0.2));
        s.noseSink = s.tailSink = s.sink;
        const double weight = -dot(g.down, s.up) * tune.gravity;
        s.load = s.load < 0 ? weight : weight + (s.load - weight) * fades;
        s.rut = g.rut;
    }

    // The foot is in again. For a moment they keep their own balance, as after getting up.
    void strapIn() {
        s.pushes = false;
        s.foot = s.stalled = 0;
        s.yawRate = 0;
        s.steady = s.braced = s.grace = 1;
    }

    // How far the way is free of anything the board can't ride over, up to `reach`, m.
    template <class Hill> double roomAhead(const Hill& hill, const Ground& g, const Vec3& way, double reach) const {
        double before = 0;
        for (double r = 0; r <= reach; r += 0.1) {
            const double now = hill.rise(s.pos + way * r, g.normal) + g.rut;
            if (now > tune.stepHeight && now - before > tune.stepHeight) return r;
            before = now;
        }
        return reach;
    }

    // `dt` is in the ride's own time and `real` by the clock, for what the rider's body does.
    void advance(const Input& in, const Ground& ground, double dt, double real) {
        const Vec3 n = ground.normal * (1.0 / length(ground.normal));
        const Vec3 gravity = ground.down * tune.gravity - cross(ground.turns * s.vel.x + Vec3{ground.curls * s.vel.y, 0, 0}, s.vel);
        double height = dot(s.pos - ground.point, n);
        // Someone in the air may be that far down in soft snow and have hit nothing: they leave deep powder from as low as they had sunk.
        if (height < -tune.stepHeight - (s.airborne ? ground.surface.depth : 0)) {
            // At rest and only just under: no trunk, but somebody who got up on a steep face and slid in where it ends. They would stay there for good.
            if (height > -0.6 && length(s.vel) < 0.05) { s.pos = s.pos - n * height; height = 0; }
            else { collide(dt); return; }
        }

        const Vec3 stood = s.up;
        const double bent = s.coil;
        const int beat = s.beat;
        const bool rode = !s.airborne;
        // Contact. The ground can push but not pull, so it is left behind when it drops away.
        if (s.airborne) {
            // Upside down it is the head that comes first.
            if (!headFree_ && s.flips() && s.fall == Fall::None && height > 0 && height + tune.flipHead * dot(s.up, n) < 0) { s.fall = Fall::Crumpled; s.flip = {}; }
            if (height <= 0) {
                s.airborne = false;
                s.rolling = {};
                stompOn(in, real);
                if (!in.jump && s.beat == 0 && !(tune.pumps > 0 && s.held > 0 && s.held < tune.tapAir)) { s.coil = s.wind = 0; s.bow = {}; }
                s.sink = std::min(-height, ground.surface.depth);
                if (s.steady > 0) s.yawRate = 0;  // the hop ends where they meant it to
                // Meeting the snow, the feet level out again under a body that stays as it was.
                const double tucked = s.tuck;
                tip(-s.tuck, 0);
                s.pitch += s.tuck;
                s.tuck = 0;
                if (tune.levels > 0 || tune.rears > 0) {
                    // What the feet have turned toward the snow already, the knees need not take up. Turned away from it they give up nothing, as ever.
                    const double off = std::asin(clamp(dot(n, s.heading), -1, 1));
                    const double done = tune.levels <= 0 || tucked * off <= 0 ? 0 : sign(off) * std::min(std::fabs(tucked), std::fabs(off));
                    tip(done, 0);
                    const double left = off - done, leans = std::fabs(s.pitch - (1 - tune.legsGive) * left);
                    const double lands = std::max(0.0, std::fabs(left) - 0.15) * smooth((leans - 0.3) / 0.15) * (1 - smooth(ground.surface.depth / 0.2));
                    s.reared = tune.rears * sign(left) * std::min(lands, tune.rearMost) * (left < 0 ? tune.rearNose : 1);  // on one end first, and from there it is up to them
                }
                const bool flew = s.flips();
                s.flip = {};
                if (comesDownOver(n)) { if (flew) s.fall = Fall::Crumpled; return; }
            }
        } else if (height > 0.10 || (!ground.bends && !ground.apart && std::acos(clamp(s.up.z, -1, 1)) > tune.lipFrom && dot(s.vel, n) > 1 && dot(s.up, n) < 0.7)) {
            leaveGround();  // or the wall they came up has ended, and nobody bends round an edge that sharp
        }
        const bool fresh = s.load < 0;  // only just put here
        if (!s.airborne) {
            const double push = legs(in, ground.surface, dt, real);
            const bool cliff = n.z < tune.sheer && !ground.bends && !ground.apart && s.vel.z < -0.5 * length(s.vel);  // loops and the walls of a pipe stand that steep too, but are meant to be ridden
            const double raw = support(ground.surface, push - dot(gravity, n), -dot(s.vel, n), dt) + follows(in, push - dot(gravity, n) - dot(s.vel, n) / dt, dt, cliff);
            if (s.load < 0) s.load = -dot(gravity, n);
            const double bump = 1 - smooth(-dot(s.vel, n) / 1.5);  // the raised nose can bend over a bump, but does nothing for a landing
            s.load += (raw - s.load) * (1 - std::exp(-dt / (tune.absorbTime * (1 + tune.noseSoaks * overFoot(-1) * bump))));
            if (s.load <= 0 || (raw <= 0 && cliff)) leaveGround();  // over the edge of a cliff there is nothing left to feel for
            else if (s.spring > 0 && s.coil <= 0) jumpOff(-dot(gravity, n));
        }
        if (s.airborne) { fly(in, gravity, dt, real); return; }
        s.swung = s.swung * std::exp(-real / 0.15);
        // The shoulders come round again over a board that the snow holds.
        s.shifty *= std::exp(-real / 0.15);
        s.shiftyGoes = 0;
        s.arms = s.over = s.leant = {};  // riders who hop by themselves (Riders.h) take off without leaveGround

        standOn(n, ground.bends, real);
        if (fresh) { s.grace = 0; s.used = s.up; }
        if (tune.pumps > 0) {
            if (rode && !fresh) pump(in, n - stood, (s.coil - bent) / dt);
            if (rode) s.touched += real;
            s.stomp = std::max(0.0, s.stomp - real / tune.stompTime);
            s.settled = std::max(0.0, s.settled - real / tune.stompTime);
            if (rode && s.touched < tune.stompLate && in.jump && s.held <= 1.5 * real) s.stomp = std::max(s.stomp, 0.7);
            s.missed = s.missed > 0 ? std::max(0.0, s.missed - real) : std::min(0.0, s.missed + real);
            if (rode && s.beat == 1 && beat != 1 && s.stomp < 0.1 && s.missed == 0 && s.airTime > tune.stompFrom && s.touched < 0.45) s.missed = 1;
        }
        s.vel = onPlane(s.vel, n);
        const Vec3 downhill = onPlane(gravity, n);
        const double load = s.load;
        const double hit = std::fabs(load / tune.gravity - std::max(0.0, -dot(ground.down, n))) - tune.graceHit;
        s.grace = clamp(s.grace + std::max(0.0, hit) * 5 * real - real / tune.graceTime, 0, 1);
        if (s.fall != Fall::None) s.handLeft = s.handRight = s.handDown = 0;
        if (s.fall != Fall::None) { slide(downhill, load, ground, n, dt); return; }
        if (load > tune.legLimit * (1 + tune.stompHolds * s.stomp) * tune.gravity) { s.fall = Fall::Crumpled; return; }

        const Surface& under = ground.surface;
        const Vec3 right = cross(n, s.heading);
        const double vLong = dot(s.vel, s.heading);
        const double vLat = dot(s.vel, right);
        const double speed = length(s.vel);
        // The end of the board that leads decides which way left and right are for the rider.
        // It changes only once the board is clearly running that way, not while it is sideways
        // in a stop, and waits for a neutral lean so a held stick never reverses its meaning.
        // Unless they brought the other end round on purpose, which is as clear as it gets.
        const int leadingEnd = vLong > 0 ? 1 : -1;
        if (std::fabs(vLong) > std::max(1.5, 0.7 * speed) && std::fabs(in.lean) < (s.stood ? 9 : 0.15)) s.travel = leadingEnd;
        if (in.leads) s.travel = in.leads;

        if (std::fabs(s.reared) < 0.05 && std::fabs(s.feet) < 0.5) s.stood = 0;  // one that only dips is still held there by the feet
        else if (!s.stood && std::fabs(s.reared) > 0.12) s.stood = s.travel;

        // Feet.
        moveFeet(in, real);
        moveHands(in, real);
        const double tilt = std::fabs(s.edge);
        const double engaged = smooth(tilt / 0.35);

        // Slip angle. An edge cuts while the board runs along its own length. Turned further
        // across its path it scrapes over the surface instead: less grip, and all of it brakes.
        s.slipAngle = std::atan2(std::fabs(vLat), std::fabs(vLong));
        s.skid = smooth((s.slipAngle - tune.gripAngle) / (tune.skidAngle - tune.gripAngle)) * smooth(speed / 0.6);

        // Sideways force. A tilted board is supported when it slides away from its buried
        // edge, and trips when it slides toward it.
        const bool leading = vLat * s.edge > 0;
        // With the tail off the snow only the front half holds, and it turns on the spot, so no edge of it stays buried long
        // enough to trip over and nothing heaps up. It all comes back as the foot is set down.
        const double stands = 1 - (1 - (leading ? 0 : tune.liftHolds)) * s.lifted;
        s.dug = leading ? std::min(1.0, s.dug + std::fabs(vLat) / tune.catchDigs * dt) * (1 - s.lifted) : 0;
        const double bite = leading ? tune.catchGrip * smooth(tilt / tune.catchAngle) * (tune.catchLight + (1 - tune.catchLight) * smooth(s.dug)) : edgeHolds(tune, tilt, s.skid, speed);
        // Snow heaps up against the side that leads. It arrives as fast as the board slides and
        // spills away in its own time, so a slow slide carries a small heap for ever and a fast
        // one is buried. Shoving the heap along also takes more force the faster it has to move.
        // The raised tips ride over it, so running along the board's length clears it. The flat
        // sides do not, unless they are tilted up, and a bigger heap takes more tilt. A heap on
        // a surface it cannot grip just slides along with the board.
        const double lift = std::max(0.0, -sign(vLat) * s.edge);
        const double facing = 1 - smooth(lift / (0.06 + 0.12 * std::min(1.0, std::fabs(s.pile))));
        const double leaving = 1 / tune.pileSpill + std::fabs(vLong) / tune.pileShed + (1 - facing) * std::fabs(vLat);
        s.pile += under.loose * facing * vLat / tune.pileLength * dt;
        s.pile *= std::exp(-leaving * dt);
        const double shove = tune.pileDrag * under.hold * std::max(0.0, s.pile * vLat) * facing;
        const double heap = tune.catchGrip * (1 - std::exp(-shove / tune.catchGrip));  // it can only trip you so hard

        const double grip = under.scrape + under.hold * bite * stands * (1 - 0.5 * onEnd()) + heap * (1 - s.lifted) * (1 - 0.7 * onEnd());
        const Vec3 tipped = tipsOver(ground.over, load, tilt);
        const double sideAcc = -grip * load * std::tanh(vLat / tune.slipScale) + dot(tipped, right);
        const double wading = sinkIn(under, load, vLong, dt);
        const double baseAcc = -((under.glide * tune.slides * (1 + tune.fastSnow * under.flies * rushing(tune, speed)) + under.hold * tune.edgeDrag * tune.slides * std::sin(tilt)) * load + wading) * std::tanh(vLong / 0.1) + dot(tipped, s.heading);
        const double leans = s.handDown * load / (1 + tune.handSinks * under.depth);  // on the hand, as far as the snow bears it
        const double alongAcc = baseAcc - windDrag(tune, speed, under.flies) * speed * vLong - (tune.handDrag * leans + tune.saveDrag * s.saving * std::min(load, tune.gravity)) * std::tanh(vLong / 0.1);
        s.catching = ((leading && grip > 0.6) || heap > 0.15) && std::fabs(vLat) > 0.25;
        s.catchImpulse *= std::exp(-dt / 0.8);
        if (s.catching) s.catchImpulse -= sideAcc * dt;

        // Steering: sidecut on a cutting edge, drifting toward travel and the fall line when
        // flat. All of it needs a surface that the board can press into.
        const double cut = std::min(1.0, under.hold);
        // A twist into the turn pushes the tail out all the same, and tears the edge loose on purpose. That is how to brake.
        const double pushed = clamp(tune.pushesOut * s.twist * sign(s.edge), 0, 1);
        const double drawn = 1 / (pushed / tune.sidecut + (1 - pushed) / radius(tune, speed, load, dot(downhill, right)));
        double steer = vLong * std::tan(s.edge) / drawn * (1 - s.skid);
        const double drift = (1 - engaged) * (1 - s.skid) * (1 - 0.8 * onEnd());  // a board scraping sideways has no front to follow
        if (speed > 0.05) steer += drift * tune.alignRate * vLat * vLong / (speed * speed) * std::min(1.0, speed);
        // Pressed hard, feet have more to push against and a flat board holds its way.
        const double presses = load / tune.gravity, pressed = !ground.bends ? 1 : 1 + std::max(0.0, presses - 1) * smooth((presses - tune.pressFrom) / 1.0);
        steer += drift * tune.fallLineRate * s.travel * dot(downhill, right) / (tune.gravity * pressed);
        // Twist is one foot pushing while the other pulls. It has to beat the friction under the
        // base, which a flat board feels in full and a tilted one hardly at all, and it is weak
        // without body weight and an edge behind it. An edge that is cutting holds its line.
        const double twist = in.jump || s.coil > 0 ? 0 : s.twist;  // winding up is done above the feet
        const double onEdge = smooth(tilt / 0.15);
        const double frees = tune.railTips > 0 ? tune.railFrees * std::min(1.0, 2 * length(ground.over)) : 0;
        const double own = tune.twistFlat + tune.twistLean * std::min(1.0, std::fabs(s.lean) / 0.2)
                           + (1 - tune.twistFlat - tune.twistLean) * onEdge;
        const double evenly = own + (1 - own) * frees;
        // With the weight over the front foot the back one can be lifted. The tail leaves the
        // snow and the leg swings it round the foot that stands, so neither the base nor the edge
        // holds it there and the leg needs nothing else to push on. A raised nose can't be thrown
        // about like that, and all the weight is on the tail that would have to slide.
        const double front = tune.lightTail * overFoot(1), back = overFoot(-1);
        const double behind = (evenly + (1 - evenly) * std::max(front, onEnd())) * (1 - tune.heavyTail * back * (1 - onEnd())) * (1 + tune.tailFlick * front);
        const double drag = tune.baseDrag * under.scrape * (1 - 0.8 * onEdge) * (1 - front) * (1 - 0.6 * onEnd()) * (1 - frees);
        const double pivot = sign(twist) * std::max(0.0, std::fabs(twist) * behind - drag) * tune.twistRate * tune.quickTwist
                             * (1 - tune.edgeLock * cut * engaged * (1 - s.skid) * (1 - front));
        s.yawRate += std::max(cut, std::fabs(twist)) * (cut * steer + pivot - s.yawRate) * (1 - std::exp(-dt * tune.quickTwist / tune.yawTime));

        // Balance. Where the edge cannot sink in, the board stands on that edge alone, which
        // is off to one side of the rider. Balancing means pushing on the ground, through the
        // flat base or through grip, so with neither there is little effort to be had.
        const double footing = std::min(1.0, std::max(0.0, 1 - tilt / (tune.hardTilt + tune.softTilt * cut)) + grip / tune.balance);
        moveBody(in, footing, real);
        const double perch = tune.halfWidth * clamp(s.edge / 0.06, -1, 1) * (1 - cut);
        // Someone at work gets lower as they speed up. One who does nothing stays as they stand.
        s.low += (lowAt(speed) * s.braced - s.low) * (1 - std::exp(-real / tune.lowTime));
        // Bent legs let the board move under them, so a push that comes suddenly reaches the body a little later.
        // One that stays gets through in full, so lean and edge have to match as much as ever.
        s.sideUsual += (sideAcc - s.sideUsual) * (1 - std::exp(-real / tune.lowFeels));
        const double reach = tune.lowReach * tune.gravity, soaked = s.low * clamp(tune.lowSoaks * (sideAcc - s.sideUsual), -reach, reach);
        const double tipping = (load * (std::sin(s.lean) - perch) - (sideAcc - soaked) * std::cos(s.lean)) / tune.comHeight;
        // Reflexes handle small upsets, but the faster the ride the less they can keep up with.
        // A rider working their lean or feet is braced and has their full strength, which lasts
        // a moment after they ease off. One who does nothing goes slack.
        const double pace = speed / tune.reflexSpeed;
        const double reflex = tune.reflexLeast + (1 - tune.reflexLeast) / (1 + pace * pace);
        const double busy = in.jump || s.coil > 0 ? 1 : std::min(1.0, std::max(std::fabs(clamp(in.lean, -1, 1)), std::fabs(in.right - in.left)) / 0.1);
        s.braced = std::max(busy, s.braced * std::exp(-real / tune.slackTime));
        const double absorbs = std::max(reflex * tune.reflexes, s.braced * tune.balance * (1 - tune.slowLess * (1 - smooth((speed - tune.slowFrom) / (tune.slowTo - tune.slowFrom))))) * (1 + tune.cradle * s.sink);
        const double limit = (1 - 0.25 * onEnd() * (1 - s.grace)) * pressed * (footing + (1 - footing) * 0.5 * cut * eased()) * (1 + tune.graceWide * cut * eased()) * (1 + std::max(tune.stompWide * s.stomp, tune.pumpWide * s.settled)) * absorbs * tune.gravity / tune.comHeight;
        const double pushes = saves(load, real);
        const double props = (tune.handHolds * std::min(leans, tune.gravity) + pushes * smooth((std::fabs(s.lean) - 0.3) / 0.2)) / tune.comHeight;
        const double effort = clamp(tune.balanceP * (s.leanTarget - s.lean) - tune.balanceD * s.leanRate - tipping,
                                    -limit - (s.lean > 0 ? props : 0), limit + (s.lean < 0 ? props : 0));
        // With footing the body swings about planted feet. Without it the feet shoot out and
        // the body spins about its own middle, which has far less inertia.
        const double inertia = tune.bodyInertia + (1 - tune.bodyInertia) * footing;
        s.leanRate += (tipping + effort) / inertia * real;
        s.lean += s.leanRate * real;
        balanceAlong(baseAcc, load, pushes, under, real);

        s.sideForce = sideAcc / tune.gravity;
        s.push += (s.sideForce - s.push) * (1 - std::exp(-real / 0.25));
        s.balancedLean = std::atan2(sideAcc, load) + perch;
        s.strain = std::fabs(tipping) / (limit + (tipping * s.lean > 0 ? props : 0));
        s.slip = vLat;

        // Motion.
        s.vel = s.vel + (downhill + right * sideAcc + s.heading * alongAcc) * dt;
        turn(dt);
        move(ground, n, dt);

        if (std::max(std::fabs(s.lean), std::fabs(s.pitch)) > tune.fallAngle) s.fall = cause();
    }

    // What a board tipped over a box or a rail adds to the push from it, m/s^2: to the side they lean to, and a little against
    // slipping off, as anybody's feet do.
    Vec3 tipsOver(const Vec3& over, double load, double tilt) const {
        const double lies = length(over);
        if (lies <= 0 || tune.railTips <= 0) return {};
        const Vec3 way = over * (1 / lies), side = cross(s.up, s.heading);
        const double leans = clamp(dot(way, side) * s.lean / tune.railLean + dot(way, s.heading) * (s.pitch - s.upright) / tune.railFore, -1, 1);
        const double feels = -tune.railFeels * clamp(2 * lies - 1, 0, 1) * clamp(dot(s.vel, way) / tune.railSlip, -1, 1);
        return way * (tune.railTips * load * clamp(leans + feels * (1 - std::fabs(leans)), -1, 1) * std::max(0.0, 1 - tilt / tune.hardTilt));
    }

    // What the ground pushes back with, m/s^2, against `pressing` and against the speed `closing` at
    // which the rider arrives. Something firm stops them at once and the legs do the rest. Soft
    // snow lets the board go down into it, pushing back harder the more of it is squeezed, and
    // against being thrown aside, so the deeper it is the longer and gentler the stop. Then it
    // lifts the rider back up to where it carries them. With no depth the two are the same.
    double support(const Surface& under, double pressing, double closing, double dt) {
        const double g = tune.gravity, most = under.depth;
        const double down = s.plunge + closing, from = std::min(s.sink, most);
        const double aside = down > 0 ? g * (tune.squeeze + tune.planing * (down + length(s.vel))) : 0;  // it pushes, but does not hold on
        // Solved for where the board is at the end of the step, so that no snow is too stiff for it.
        const double a = down + (pressing - s.lift * g) * dt + from / dt + aside * dt * from / dt;
        const double b = 1 / dt + aside, k = tune.bearing * g * dt;
        double to = 0;
        if (a > 0) { const double q = a + b * most + k; to = 2 * a * most / (q + std::sqrt(q * q - 4 * a * b * most)); }
        const double before = s.plunge;
        s.plunge = (to - from) / dt;
        s.sink = to;
        return pressing + (before + closing - s.plunge) / dt;
    }

    // How much of the weight is on the foot at the leading end (1) or the other one (-1), from none until
    // it is clearly shifted to all of it. The feet decide that, by pressing with one and lifting the other.
    // Leaning the body over one adds to it, or takes from it when the feet do the opposite.
    double overFoot(int which) const { return overFoot(s, tune, which); }

    void moveFeet(const Input& in, double dt) {
        s.twist += follow(s.twistGoes, clamp(in.twist, -1, 1) - s.twist, tune.twistSpeed, tune.twistGoing, dt * tune.quickTwist);
        const double weightRight = std::pow(clamp(in.right, 0, 1), tune.triggerCurve);
        const double weightLeft = std::pow(clamp(in.left, 0, 1), tune.triggerCurve);
        const double roll = dt * tune.quickEdge;
        s.lifted += (clamp(in.lifts, 0, 1) - s.lifted) * (1 - std::exp(-dt * tune.quickTwist / (in.lifts > s.lifted ? tune.liftUp : tune.liftDown)));
        s.edge += clamp(((weightRight - weightLeft) * tune.maxEdge - s.edge) * (1 - std::exp(-roll / tune.edgeTime)), -tune.edgeSpeed * roll, tune.edgeSpeed * roll);
    }

    // One step of a part of the body toward where it should be, `off` from here: what to move it by. `goes` is how fast
    // it is going. It slows down in time to stop there, so it neither jolts nor runs past.
    static double follow(double& goes, double off, double most, double getsGoing, double dt) {
        if (getsGoing <= 0) { goes = 0; return clamp(off, -most * dt, most * dt); }
        const double gain = most / getsGoing, far = std::fabs(off), step = gain * dt;
        // From this speed it can stop in the way that is left, counted in whole steps.
        const double can = std::min(most, std::sqrt(step * step / 4 + 2 * gain * far) - step / 2);
        goes += clamp(sign(off) * can - goes, -step, step);
        if (std::fabs(goes) * dt >= far && std::fabs(goes) <= step) { goes = 0; return off; }
        return goes * dt;
    }

    void moveHands(const Input& in, double dt) {
        const double get = tune.handHolds > 0 ? 1 - std::exp(-dt / tune.handTime) : 0;
        s.handLeft += (in.handLeft - s.handLeft) * get;
        s.handRight += (in.handRight - s.handRight) * get;
        s.handDown = handOn(s, tune);
    }

    void moveBody(const Input& in, double footing, double dt) {
        const double asked = clamp(in.lean, -1, 1) * s.travel * (tune.maxLean + tune.handLean * s.handDown);
        const double off = asked - s.balancedLean, room = tune.graceRoom;
        const double wanted = asked - (off - clamp(off, -room, room)) * tune.graceHelp * tune.assist * eased() - off * tune.rearHelps * onEnd();
        const double across = follow(s.leanGoes, wanted - s.leanTarget, tune.leanSpeed, tune.getsGoing, dt * tune.quickLean);
        const int leads = s.stood ? s.stood : s.travel;
        const double along = follow(s.pitchGoes, clamp(in.fore, -1, 1) * leads * tune.maxFore - s.pitchTarget, tune.foreSpeed, tune.getsGoing, dt * tune.quickFore);
        s.feet += follow(s.feetGoes, clamp(in.feet, -1, 1) * leads * tune.feetShift - s.feet, tune.feetSpeed, tune.getsGoing, dt * tune.quickFore);
        s.leanTarget += across;
        s.pitchTarget += along;
        // The board weighs next to nothing beside the rider, so most of a move is the feet sliding
        // it to where the body will be over it. That takes footing, but none of the strength that
        // keeps them up. The body itself does the rest.
        s.lean += tune.quickFeet * footing * across;
        s.pitch += tune.quickFeet * footing * along;
    }

    // Soft snow under the board. `support` finds how deep the middle of it goes. Here the half that
    // carries more goes deeper than the other. Moving, a board that is tipped up is also
    // lifted, so it planes, and the raised tip that leads is lifted most. Once that tip is under,
    // snow runs over the top of it instead, which holds it back and presses it deeper.
    // Returns the drag of getting through the snow, m/s^2.
    double sinkIn(const Surface& under, double load, double vLong, double dt) {
        const double g = tune.gravity, weight = load / g, fast = vLong * vLong;
        const bool noseLeads = vLong >= 0;
        double& lead = noseLeads ? s.noseSink : s.tailSink;
        double& rear = noseLeads ? s.tailSink : s.noseSink;
        const double most = under.depth;
        const double tipped = lead - rear;
        const double up = (rear - lead) / (2 * tune.padArm);  // tipped up toward where it is going
        s.buried = std::max(0.0, lead - up * tune.padArm / 2 - tune.tipHeight);
        const double over = smooth(s.buried / 0.12);
        s.nosePush = tune.noseDrag * under.heavy * fast * s.buried;
        const double scoop = tune.tipAngle * tune.tipShare * clamp(lead / tune.tipHeight, 0, 1) * (1 - over);
        const double wet = clamp((lead + rear) / 0.04, 0, 1);  // on something firm there is nothing to plane on
        const double liftLead = tune.planing * fast * (0.5 * up + scoop) * wet - tune.noseWeight * s.nosePush;
        const double liftRear = tune.planing * fast * 0.5 * up * wet;
        // Where the feet press, as a share of the way to the leading half.
        const double toLead = clamp((s.press + tune.frontFoot * (s.pitchTarget / tune.maxFore + s.feet)) / tune.padArm, -1, 1) * (noseLeads ? 1 : -1);
        const auto rests = [&](double carries, double lift) {
            const double left = std::max(0.0, carries - lift);
            return most * left / (tune.bearing / 2 + left);
        };
        const double tips = rests(weight * (1 + toLead) / 2, liftLead) - rests(weight * (1 - toLead) / 2, liftRear);
        const double apart = clamp(tipped + (tips - tipped) * (1 - std::exp(-dt / tune.sinkTime)), -2 * s.sink, 2 * s.sink);
        lead = std::min(most, s.sink + apart / 2);
        rear = std::min(most, s.sink - apart / 2);
        s.lift = std::min(liftLead, weight * (1 + toLead) / 2) + std::min(liftRear, weight * (1 - toLead) / 2);  // neither half can lift the other's share
        s.trim = (s.tailSink - s.noseSink) / (2 * tune.padArm);
        // Pressing a trench takes work, what it took to squeeze the snow over one board length, and lift leans back by as much as the board is tipped.
        const double lift = clamp(liftRear + std::max(0.0, liftLead), 0, weight);
        // The snow gives way easily at first, so that is less than the weight times the depth.
        const double left = most - s.sink;
        const double trench = left > 0 ? tune.bearing * (most * std::log(most / left) - s.sink) / (4 * tune.padArm) : 0;
        return (trench + lift * std::max(0.0, up) + s.nosePush) * g;
    }

    // Balance along the board. The feet push back by pressing nearer the nose or the tail, which
    // is also what tips the board in soft snow.
    // No grace here: a nose going under is what teaches them to sit back.
    // How plainly the board stands on one end only, 0 to 1.
    double onEnd() const { return smooth(std::fabs(s.reared) / 0.25); }

    // How hard the hands can push them up from where they are going over, m/s^2. That is all a hand can do: it holds up weight, so
    // it is no help to someone the snow has thrown, by an edge that caught or one that held more than they leant against. It takes
    // the arm's strength, which comes back slowly.
    double saves(double load, double dt) {
        const double side = std::max(s.handDown, 0.0), along = std::max(s.handLeft, s.handRight) * smooth((std::fabs(s.pitch) - tune.handBack) / 0.2) * (1 - smooth(s.nosePush / 0.1));
        const double way = sign(s.lean), thrown = smooth(s.catchImpulse * way / 0.3) + smooth(-s.push * way / 0.12);
        const double puts = tune.handSaves > 0 ? std::max(side * std::max(0.0, 1 - thrown), along) : 0;
        const double over = std::max(std::fabs(s.lean) - std::fabs(s.leanTarget), std::fabs(s.pitch) - std::fabs(s.pitchTarget + s.upright));
        const double needs = std::max(smooth(over / 0.15), smooth((s.strain - 0.9) / 0.3));  // only when they are going over
        s.saving = puts * needs * (1 - smooth((s.arm - 0.7) / 0.3));
        s.arm = clamp(s.arm + (s.saving / tune.armLasts - (s.saving < 0.05 ? 1 / tune.armRests : 0)) * dt, 0, 1);
        return s.saving * tune.handSaves * std::min(load, tune.gravity);
    }

    void balanceAlong(double baseAcc, double load, double pushes, const Surface& under, double dt) {
        const double tipping = (load * std::sin(s.pitch) - baseAcc * std::cos(s.pitch)) / tune.comHeight;
        const double limit = std::max(1e-6, load * tune.stance / (tune.comHeight * tune.comHeight));
        const double balanced = clamp(std::atan2(baseAcc + tune.unready * s.nosePush * tune.gravity * sign(-baseAcc), std::max(load, 1.0)), -0.45, 0.45);
        s.upright += (balanced - s.upright) * (1 - std::exp(-dt / tune.foreEase));
        const double wants = tune.foreP * (s.pitchTarget + s.upright - s.pitch) - tune.foreD * s.pitchRate - tipping;
        double nearest = -tune.stance, furthest = tune.stance;  // where the feet can press, m toward the nose
        if (tune.rears > 0) {
            const double wanted = -wants / limit * tune.stance, firm = tune.rears * (1 - smooth(under.depth / 0.2));
            const auto from = [&](int end) { return tune.rearFrom + (tune.rearPulls - tune.rearFrom) * smooth((s.feet * end - 0.3) / 0.4); };
            const double out = wanted < 0 ? -wanted - from(-1) : wanted - from(1);
            // Only for who asks for it with their feet and their body, or is already past what those can bring back. A bump, a brake or sitting back over
            // the tail takes the feet to the end of their reach too, and there the board stays on the snow as it always has.
            const double asks = smooth((s.feet * sign(wanted) - 0.45) / 0.2) * smooth((s.pitchTarget * sign(wanted) / tune.maxFore - 0.25) / 0.2), goes = smooth((tipping * sign(wanted) / limit - tune.rearLate) / 0.25);
            const double up = -sign(wanted) * firm * std::max({asks, goes, onEnd()}) * clamp((out + 0.5 * tune.rearRoom) / tune.rearOut, 0, tune.rearMost) * (wanted > 0 ? tune.rearNose : 1);
            s.reared += (up - s.reared) * (1 - std::exp(-dt / tune.rearTime));
            const int end = s.reared > 0 ? -1 : 1;
            const double tipped = std::fabs(s.reared), stands = end * (from(end) + tune.rearOut * tipped / (end > 0 ? tune.rearNose : 1)), whole = smooth(tipped / 0.15);
            // Whoever ended up there without asking lets the board drop as soon as the body is back over it, and isn't thrown the other way.
            s.poised += (std::max(asks, std::fabs(s.pitchTarget) > 0.4 * tune.maxFore ? 1.0 : 0.0) - s.poised) * (1 - std::exp(-dt / 0.1));
            const double inner = whole * s.poised;
            // Just landed there is more room for a moment. And outward the feet never reach less far than on a flat board, or leaning that way would be worse for it.
            const double room = tune.rearRoom * (1 + 2 * s.grace);
            nearest += ((end < 0 ? std::min(-tune.stance, stands - room) : stands - room) - nearest) * (end < 0 ? whole : inner);
            furthest += ((end > 0 ? std::max(tune.stance, stands + room) : stands + room) - furthest) * (end < 0 ? inner : whole);
        }
        const double feet = tune.rears > 0 ? clamp(wants, -limit / tune.stance * furthest, -limit / tune.stance * nearest) : clamp(wants, -limit, limit);
        const double hand = -sign(s.pitch) * pushes * smooth((std::fabs(s.pitch) - tune.handBack) / 0.2) / tune.comHeight;
        const double effort = feet + (hand * (wants - feet) > 0 ? sign(hand) * std::min(std::fabs(hand), std::fabs(wants - feet)) : 0);
        s.press = -feet / limit * tune.stance;
        s.pitchRate += (tipping + effort) * dt;
        s.pitch += s.pitchRate * dt;
        s.foreStrain = std::fabs(tipping) / limit;
    }

    void turn(double dt) {
        const double angle = s.yawRate * dt;
        s.heading = s.heading * std::cos(angle) + cross(s.up, s.heading) * std::sin(angle);
    }

    // The body keeps its own angle in the world when the ground under it tilts.
    void standOn(const Vec3& n, bool bends, double dt) {
        // With the weight back, the light nose meets it first and bends, and the foot behind feels less.
        const double felt = 1 - tune.noseGive * overFoot(-1);
        // Snow that keeps on turning, as in a loop, takes the body round with it. Only what comes on top of that is a jolt.
        const Vec3 turned = cross(s.up, n);  // about this axis, rad
        const double quick = length(turned) / dt;
        s.rolling = s.rolling + (turned * (1 / dt * std::min(1.0, tune.carryMost / std::max(quick, 1e-9))) - s.rolling) * (1 - std::exp(-dt / tune.carryTime));
        const double fast = length(s.rolling);
        const Vec3 jolt = bends && fast > tune.carryFrom ? cross(turned - s.rolling * (smooth((fast - tune.carryFrom) / tune.carryFrom) * dt), s.up) : n;
        // Against the slope of a moment ago, and never added up: rolling snow would keep it full for a whole run.
        s.used = s.used + (n - s.used) * (1 - std::exp(-dt / tune.graceOver));
        s.grace = std::max(s.grace, clamp((length(n - s.used) - tune.graceFrom) / (tune.graceTilt - tune.graceFrom), 0, 1));
        const double goes = 1 - std::min(1.0, tune.slopeGoes + tune.graceGoes * tune.assist * eased());
        s.lean -= goes * felt * std::asin(clamp(dot(jolt, cross(s.up, s.heading)), -1, 1));
        // A front foot already pulled up lets the snow come up under the nose, and the body stays where it is.
        const double pulled = 1 - tune.kneeRoom * std::max(0.0, -s.feet * s.travel);
        s.pitch -= (1 - tune.graceGoes * tune.assist * eased()) * std::min(felt, pulled) * (1 - tune.legsGive) * std::asin(clamp(dot(jolt, s.heading), -1, 1));
        s.up = n;
        s.heading = onPlane(s.heading, n);
        s.heading = s.heading * (1.0 / length(s.heading));
    }

    // A jump. Held, the rider gets down and twists the shoulders against the board. Let go, the legs push,
    // which presses the board down that much harder, and the body comes undone, turning against a board that
    // the surface holds. Returns the push, m/s^2. What it is worth is settled where the board leaves the ground.
    double legs(const Input& in, const Surface& under, double dt, double real) {
        if (s.fall != Fall::None) { s.coil = s.spring = s.wind = s.spin = 0; s.bow = s.flip = {}; s.held = s.stomp = s.reach = s.tail = s.owed = 0; s.beat = 0; return 0; }
        if (tapped(in, real)) { letGo(in); return 0; }
        if (in.jump) {
            s.spring = s.spin = 0;
            s.flip = {};
            s.spent = clamp(in.twist, -1, 1);
            getDown(in, real);
            if (tune.pumps > 0 && s.held > tune.tailFrom) s.tail = std::min(1.0, s.tail + real / tune.tailTime);
            s.wind += clamp(clamp(in.twist, -1, 1) * tune.windMost - s.wind, -tune.windSpeed * real, tune.windSpeed * real);
            const Vec3 bends = onPlane(in.flips, s.up) - s.bow;
            s.bow = s.bow + bends * std::min(1.0, tune.windSpeed * real / std::max(1e-9, length(bends)));
            return 0;
        }
        letGo(in);
        if (s.coil <= 0) { s.tail *= std::exp(-real / 0.10); return 0; }
        const double push = (s.small ? tune.hopPush : 1) * tune.jumpPush * tune.gravity + tailSprings();
        s.spring += push * dt;
        const double left = std::max(0.0, 1 - s.spring * dt / (tune.jumpReach * s.coil));
        s.spin -= tune.windBack * tune.windSpin * s.wind * (1 - left) * std::min(1.0, under.hold + 2 * under.scrape);
        s.wind *= left;
        s.flip = s.flip - cross(s.up, s.bow) * (tune.flipBack * tune.flipSpin * (1 - left));
        s.bow = s.bow * left;
        s.coil = left > 0 ? s.coil * left : 0;
        return push;
    }

    // Down for a jump. Until it is a full one they stop part of the way, which is as far as a tap gets.
    void getDown(const Input& in, double real) {
        const double quick = 0.75 * tune.jumpDown;  // the rest of the way down, so that the legs are all the way bent when it starts to count as a full one
        const bool part = tune.pumps > 0 && in.jump && s.held < tune.hopMost - 2 * quick, rest = tune.pumps > 0 && in.jump && !part;
        const double fades = std::exp(-real / (rest ? quick : tune.jumpDown)), now = in.jump ? 1 - (1 - s.coil) * fades : s.coil * fades;
        s.coil = part ? std::min(now, std::max(s.coil, tune.hopBends)) : now;
    }

    // What the bent tail adds to the push, m/s^2: all that went into bending it. It snaps back over the second half of the way the legs
    // have, so that the board leaves the snow about when it would in a full hop, and not further back on a kicker.
    double tailSprings() const {
        if (s.coil > 0.5) return 0;
        const double bent = tune.tailBend * s.tail;
        return tune.tailHard * bent * bent / tune.jumpReach;
    }

    // Whether the legs are busy with a tap. While the button is down nobody knows yet whether it will be one, so they fold the same way.
    bool tapped(const Input& in, double real) {
        if (tune.pumps <= 0) return false;
        if (in.jump) { s.held += real; s.beat = 0; return false; }
        if (s.held > 0) { s.beat = s.held < tapLimit() ? 1 : 0; s.small = s.held < tune.hopMost; s.held = 0; }
        if (s.beat == 0) return false;
        const double fades = std::exp(-real / tune.jumpDown);
        s.wind *= fades; s.bow = s.bow * fades;
        if (s.beat == 1) { s.coil = 1 - (1 - s.coil) * fades; if (s.coil > 0.85) { s.beat = 2; if (!s.airborne) s.settled = 1; } }
        else { s.coil = std::max(0.0, s.coil - real / tune.pumpDown); if (s.coil <= 0) s.beat = 0; }
        return true;
    }

    // Over a crest the snow falls away faster than the body does. Legs that are folded, or still folding, then let the board go down after
    // it, and the body flies on above as it would have. It lasts until they are straight. Returns what that keeps on the snow, m/s^2.
    double follows(const Input& in, double carried, double dt, bool cliff) {
        if (tune.pumps <= 0) return 0;
        const double misses = tune.pumpHolds * tune.gravity - carried;
        if (cliff || misses > tune.pumpPulls * tune.gravity || !taps(in) || s.coil <= 0 || misses <= 0) { s.reach *= std::exp(-dt / tune.absorbTime); return 0; }
        s.reach += misses * dt;
        s.coil = std::max(0.0, s.coil - s.reach * dt / tune.pumpReach);
        if (s.coil <= 0) s.reach = 0;
        return misses;
    }
    bool taps(const Input& in) const { return s.beat != 0 || (in.jump && s.held < tapLimit()); }
    // A press that began in the air has the landing in mind, so a slower tap is still one.
    double tapLimit() const { return s.airborne || s.touched < s.held ? tune.tapAir : tune.tapMost; }

    // Speed from the legs. The body rides above snow that turns, so moving it toward the middle of the curve speeds it up, as
    // on a swing, and moving it away slows it down: up out of a hollow and down over a crest are right, the other way round
    // costs as much, and on an even slope neither does anything. `turns` is by how much the snow has turned in this step.
    Vec3 pumped(const Input& in, const Vec3& turns, double folds) const {
        if (!taps(in)) return {};
        return turns * (tune.pumps * tune.pumpReach * folds);
    }

    // Until a press has lasted longer than a tap it may still be one, and counts as one. Once it has, it was the start of a jump, and
    // what it did to the speed by then is taken back: nobody means to pump by getting down for a jump.
    void pump(const Input& in, const Vec3& turns, double folds) {
        const Vec3 gives = pumped(in, turns, folds);
        const double speed = length(s.vel);
        s.vel = s.vel + gives;
        if (in.jump && s.held < 0.02) s.worked = 0;
        if (speed > 0.1) s.worked += dot(gives, s.vel) / std::max(0.1, length(s.vel));
        if (!in.jump || speed < 0.1) { s.owed = 0; return; }
        const Vec3 way = s.vel * (1 / std::max(0.1, length(s.vel)));
        if (s.held < tapLimit()) { s.owed += dot(gives, way); return; }
        s.vel = s.vel - way * s.owed;
        s.owed = 0;
    }

    // Legs that have just begun to fold at the touchdown give with it, and have all their way still to go. Folded up already they have none left.
    void stompOn(const Input& in, double real) {
        if (tune.pumps <= 0) return;
        s.touched = 0;
        const bool folding = s.beat == 1 || (s.held > 0 && s.held < tune.tapAir + real) || (in.jump && s.held <= 0);  // let go in this very step, it is still to be told from a hop
        s.stomp = folding ? smooth((1 - s.coil) / 0.45) : 0;
        s.missed = s.beat != 0 && s.stomp < 0.25 && s.airTime > tune.stompFrom ? -1 : 0;  // folded up too soon
    }

    // The twist that wound the body up is used up. It only counts again once the stick has been let go or pushed the other way.
    void letGo(const Input& in) {
        const double now = clamp(in.twist, -1, 1);
        s.spent = now * s.spent <= 0 ? 0 : sign(s.spent) * std::min(std::fabs(s.spent), std::fabs(now));
    }

    // The legs are straight. In soft snow the board went down while they pushed, and first has to come up out of it.
    void jumpOff(double pull) {
        const double up = s.spring - s.plunge, left = up > 0 ? up * up - 2 * pull * s.sink : 0;
        if (left <= 0) { s.spring = s.spin = 0; s.flip = {}; return; }
        s.sink = s.plunge = 0;
        s.spring = std::sqrt(left);
        leaveGround();
    }

    // Whatever the legs and the body have put into a jump by then goes along, so one let go too late at a lip is a smaller one.
    void leaveGround() {
        s.airborne = true;
        s.airTime = 0;
        s.load = s.owed = 0;
        s.vel = s.vel + s.up * (s.spring - s.plunge);
        s.yawRate += s.spin;
        s.hopped = s.spring > 0;
        aimAlongWall(std::max(0.0, s.spring - s.plunge));
        // Players let go right at the lip. Half a flip would only drop them on their heads, so what is left of one comes out here.
        if (s.spring > 0) { s.flip = s.flip - cross(s.up, s.bow) * (tune.flipBack * tune.flipSpin); s.bow = {}; }
        s.spun = s.flipped = 0;
        const Vec3 right = cross(s.up, s.heading);
        s.over = right * clamp(tune.lipTip * (s.pitch - s.upright), -tune.lipMost, tune.lipMost)
               - s.heading * clamp(tune.lipRoll * (s.lean - s.balancedLean), -tune.lipMost, tune.lipMost);
        s.leant = right * (s.balancedLean / tune.maxLean);
        s.swung = {};
        if (length(s.flip) < 0.1) s.flip = {};
        s.spring = s.spin = 0;
        s.pos = s.pos - s.up * s.sink;
        s.plunge = s.lift = 0;
        s.strain = s.sideForce = s.slip = s.slipAngle = s.skid = s.pile = s.lifted = s.reared = s.poised = s.saving = 0;
        s.stood = 0;
        s.noseSink = s.tailSink = s.sink = s.trim = s.buried = s.nosePush = s.foreStrain = 0;
        s.catching = false;
    }

    // A jump on the way up a steep wall is meant to come down on it again. The steeper it is, the more they aim it.
    void aimAlongWall(double push) {
        const double flat = std::hypot(s.up.x, s.up.y), steep = std::atan2(flat, s.up.z);
        const double lip = smooth((steep - tune.lipFrom) / (tune.lipAll - tune.lipFrom));
        if ((push <= 0 && lip <= 0) || s.up.z <= 0.05) return;
        const Vec3 out{s.up.x / flat, s.up.y / flat, 0};  // level, away from the wall
        const Vec3 before = s.vel - s.up * push;
        const double aim = (push > 0 ? smooth((steep - tune.wallFrom) / (tune.wallAll - tune.wallFrom)) : lip) * smooth(before.z / 1.5);
        if (aim <= 0) return;
        const double away = clamp(tune.wallClear - dot(before, out), 0, std::max(push, tune.lipPush * lip));
        const double rise = tune.wallRise * std::sqrt(std::max(0.0, push * push - away * away));
        s.vel = s.vel + (before + out * away + Vec3{0, 0, rise} - s.vel) * aim;
        if (s.spin != 0) return;  // they wound up for a turn of their own
        // Down on the slope they left, in this long and going this way. The board can come down nose first or tail first.
        const Vec3 gravity{0, 0, -tune.gravity};
        const double time = 2 * dot(s.vel, s.up) / (tune.gravity * s.up.z);
        const Vec3 landing = onPlane(s.vel + gravity * time, s.up);
        const double nose = std::atan2(dot(cross(s.up, s.heading), landing), dot(s.heading, landing));
        const double tail = nose - sign(nose) * std::acos(-1.0);
        const double most = tune.wallTurn * time;
        const double turn = std::fabs(nose) <= most ? nose : std::fabs(tail) < std::fabs(nose) ? tail : nose;
        s.yawRate += (clamp(turn, -most, most) / time - s.yawRate) * aim;
    }

    // Tips the board and the whole rider with it, toward the nose and to the right.
    void tip(double fore, double side) {
        const Vec3 up = s.up, ahead = s.heading;
        s.up = up * std::cos(fore) + ahead * std::sin(fore);
        s.heading = ahead * std::cos(fore) - up * std::sin(fore);
        const Vec3 right = cross(s.up, s.heading);
        s.up = s.up * std::cos(side) + right * std::sin(side);
    }

    // The same about an axis in the world, by its length in rad.
    void roll(const Vec3& by) {
        const double angle = length(by);
        if (angle < 1e-12) return;
        const Vec3 axis = by * (1 / angle);
        const double c = std::cos(angle), k = std::sin(angle);
        const auto round = [&](const Vec3& v) { return v * c + cross(axis, v) * k + axis * (dot(axis, v) * (1 - c)); };
        s.up = round(s.up);
        s.heading = round(s.heading);
        s.up = s.up * (1 / length(s.up));  // it adds up over a long flight
        s.heading = onPlane(s.heading, s.up);
        s.heading = s.heading * (1 / length(s.heading));
    }

    // Which way over the ground they lean in the air, up to 1 long, without what they were leaning already when they left the
    // snow: holding that takes no arms, only leaning further does.
    Vec3 leansInAir(const Input& in, const Vec3& high) const {
        const Vec3 right = cross(s.up, s.heading);
        Vec3 way = dot(in.toward, in.toward) > 0 ? in.toward : s.heading * (s.pitchTarget / tune.maxFore) + right * (s.leanTarget / tune.maxLean);
        const double held = length(s.leant);
        if (held > 1e-6) {
            const Vec3 that = s.leant * (1 / held);
            way = way - that * clamp(dot(way, that), 0, held);
        }
        return onPlane(way, high);
    }

    // The two halves of the body against each other, see airTwist in Tuning.
    void moveInAir(const Input& in, const Vec3& high, double dt, double real) {
        letGo(in);
        const double was = s.shifty;
        s.shifty += follow(s.shiftyGoes, (clamp(in.twist, -1, 1) - s.spent) * tune.airTwist - s.shifty, tune.airTwistSpeed, tune.getsGoing, real);
        const double turned = s.shifty - was;
        s.heading = s.heading * std::cos(turned) + cross(s.up, s.heading) * std::sin(turned);
        s.spun += turned;
        const double tucks = (tune.levels > 0 ? tune.levels : tune.airFeet) * s.feet - s.tuck;
        s.tuck += tucks;
        s.pitch -= tucks;  // the body stays as it was
        tip(tucks, 0);
        const Vec3 leans = leansInAir(in, high), flat = onPlane(s.vel, high);
        const Vec3 ahead = length(flat) > 0.5 ? flat * (1 / length(flat)) : s.heading;
        const Vec3 tips = leans * tune.armRoll + ahead * (dot(leans, ahead) * (tune.armTip - tune.armRoll));
        s.arms = s.arms + (cross(high, tips) - s.arms) * (1 - std::exp(-real / tune.armTime));
        if (!s.flips()) { roll(s.arms * real + s.over * dt); return; }
        const double fast = length(s.flip), with = tune.armTip > 0 ? clamp(dot(s.arms, s.flip) / (fast * tune.armTip), -1, 1) : 0;
        const Vec3 up = s.up, by = s.flip * (dt * (1 + with * (with > 0 ? tune.flipCurls : tune.flipOpens))) + s.arms * real + s.over * dt;
        roll(by);
        s.flipped += std::max(0.0, dot(by, s.flip) / fast);
        const Vec3 swings = (up - s.up) * tune.flipAbout;  // the middle of the body flies on as it was, and the board goes round it
        s.pos = s.pos + swings;
        s.swung = s.swung + swings;
    }

    // Tipped too far from the snow it meets, the board is not under the rider any more.
    bool comesDownOver(const Vec3& n) {
        if (dot(s.up, n) > std::cos(tune.landsUpTo)) return false;
        const Vec3 off = onPlane(s.up, n);
        s.pitch = tune.fallAngle * dot(off, s.heading); s.lean = tune.fallAngle * dot(off, cross(s.up, s.heading));
        s.fall = cause();
        return true;
    }

    // Nothing to push against: spin and tipping carry on from takeoff.
    void fly(const Input& in, const Vec3& gravity, double dt, double real) {
        s.airTime += real;
        s.vel = s.vel + (gravity - s.vel * (windDrag(tune, length(s.vel)) * length(s.vel))) * dt;
        s.pos = s.pos + s.vel * dt;
        if (s.fall != Fall::None) { s.handLeft = s.handRight = s.handDown = 0; return; }
        // They can get down for the next jump already, but there is nothing to push or to turn against.
        if (!tapped(in, real)) getDown(in, real);
        s.tail *= std::exp(-real / 0.10);
        if (!in.jump) { const double fades = std::exp(-real / tune.jumpDown); s.wind *= fades; s.bow = s.bow * fades; }
        if (s.coil < 0.01 && s.beat == 0) s.coil = 0;
        moveFeet(in, real);
        moveHands(in, real);
        moveBody(in, 0, real);
        s.leanRate += clamp(tune.balanceP * (s.leanTarget - s.lean) - tune.balanceD * s.leanRate, -tune.airControl, tune.airControl) * real;
        s.lean += s.leanRate * real;
        s.pitchRate += clamp(tune.foreP * (s.pitchTarget + s.upright - s.tuck - s.pitch) - tune.foreD * s.pitchRate, -tune.airControl, tune.airControl) * real;
        s.pitch += s.pitchRate * real;
        moveInAir(in, gravity * (-1 / std::max(1e-6, length(gravity))), dt, real);
        const double pulled = s.pulls(tune.airTwist), spins = dt * (1 + pulled * (pulled > 0 ? tune.spinCurls : tune.spinOpens));
        turn(spins);
        s.spun += s.yawRate * spins;
        if (std::max(std::fabs(s.lean), std::fabs(s.pitch)) > tune.fallAngle) s.fall = cause();
    }

    // Into something that doesn't move, at a real speed. At a walk, or when just up or just strapped in, it only stops them.
    void bump(double speed) {
        if (s.fall != Fall::None) return;
        if (speed < 0.5) return;  // leaning on it, which must not take the board out of their hands for good
        if (speed < tune.bumpSpeed) for (double* v : {&s.steady, &s.braced, &s.grace}) *v = std::max(*v, 0.5);  // a hand on the trunk
        else if (s.steady <= 0.5) s.fall = Fall::Collided;
    }

    void collide(double dt) {
        bump(length(s.vel) / tune.pace);
        s.pos = s.pos - s.vel * (4 * dt);  // back out the way it came
        s.vel = s.vel * -0.15;
    }

    // Meets a wall up to `reach` away in one direction. What it was doing toward the wall is stopped, and hurts by how fast
    // that was. What it was doing along the wall carries on.
    template <class Hill> void meet(const Hill& hill, const Ground& g, const Vec3& way, double reach) {
        const double toward = dot(s.vel, way);
        const auto rise = [&](double r) {  // above the board, were the snow to carry on as it is here
            return hill.rise(s.pos + way * r, g.normal) + g.rut - (s.airborne ? g.surface.depth : 0);  // soft snow is no wall for someone who leaves it from below its top
        };
        if (toward <= 0 || rise(reach) < tune.stepHeight) return;
        const double stride = 0.1;
        double before = dot(g.point - s.pos, g.normal);
        for (double r = stride; r < reach + stride; r += stride) {
            const double now = rise(std::min(r, reach));
            if (now > tune.stepHeight && now - before > tune.stepHeight) {
                // Which way its side faces, from where round that spot it is open. Along the side of a rail the board only brushes it.
                const Vec3 at = s.pos + way * std::min(r, reach), aside = cross(g.normal, way);
                Vec3 away = way * -0.01;
                for (int i = 0; i < 16; ++i) {
                    const Vec3 to = way * std::cos(i * 0.3927) + aside * std::sin(i * 0.3927);
                    if (hill.rise(at + to * 0.2, g.normal) + g.rut < tune.stepHeight) away = away + to;
                }
                away = away * (1 / length(away));
                const double into = -dot(s.vel, away), deep = reach - std::max(0.0, r - stride);
                if (into > 0) bump(into);
                s.pos = s.pos + away * (deep * std::max(0.0, -dot(way, away)));
                s.vel = s.vel + away * (1.15 * std::max(0.0, into));
                return;
            }
            before = now;
        }
    }

    // Names the fall after the fact, for feedback only.
    Fall cause() const {
        if (s.pitch * s.travel > std::fabs(s.lean)) return Fall::OverNose;
        const double side = sign(s.lean);
        if (s.catchImpulse * side > 0.3) return Fall::CaughtEdge;
        if (s.push * side < -0.12) return Fall::OverEdged;  // the ground pushed the board out from under them
        return Fall::WashedOut;
    }

    void slide(const Vec3& downhill, double load, const Ground& ground, const Vec3& n, double dt) {
        const double speed = length(s.vel);
        const double drag = (tune.slideFriction + tune.bearing * ground.surface.depth) * load * dt;  // deep snow stops a body sooner
        s.vel = speed > drag ? s.vel * (1 - drag / speed) + downhill * dt : Vec3{};
        s.strain = s.sideForce = s.foreStrain = s.nosePush = 0;
        s.catching = false;
        move(ground, n, dt);
    }

    void move(const Ground& ground, const Vec3& n, double dt) {
        s.pos = s.pos + s.vel * dt;
        s.pos = s.pos - n * dot(s.pos - ground.point, n);
    }
};

// The same moment in the ride's own time, for whoever judges it by what an edge or a slope does at a speed.
inline State unhurried(State s, double by = ridePace) {
    s.vel = s.vel * (1 / by);
    s.yawRate /= by;
    s.plunge /= by;
    s.slip /= by;
    return s;
}

// How plainly the nose can be felt going under, 0 to 1. It comes well before the fall.
inline double noseWarning(const State& s) {
    return s.fall != Fall::None ? 0 : std::min(1.0, s.buried * length(s.vel) / ridePace);
}

// Where a rider who knows this snow keeps their weight, as Input::fore: centred on anything firm,
// further back the deeper it is, and right back once the nose starts to go under. For scripted riders.
inline double foreFor(const State& s, const Surface& under) {
    return -std::min(0.95, 0.5 * std::min(1.0, under.depth / 0.35) + 5 * s.buried);
}

}  // namespace board
