// Boards to choose from. Standard C++17, no engine dependency.
//
// A board is only what one could measure on it: how wide and stiff it is, and the curve of its edge. `fit` works out
// from those what the ride's own numbers become, by the same sums for every board, so none has a rule of its own.
// What is painted on each is in Look/decks.hlsl, and for riders seen from afar in RiderFigure.h.
// The first is the board that everything was tuned on. It is what the others are measured against, so it comes out of
// `fit` exactly as it went in (Josh, 2026-12-28: that one stays as it is).
//
//     trials.ride(sim.tune);  Boards::fit(sim.tune, board);      in this order, before each step
//
// Which way each thing goes is what makers and testers of real boards say: a soft one starts turns easily and forgives,
// a stiff one holds and stays calm at speed, a wide one floats and is slow from edge to edge. How much is chosen for feel.
#pragma once
#include "BoardSim.h"

namespace board {

struct Deck {  // not Board: that is a bone of the rider
    const char* name;
    const char* about;     // how it rides, for the menu
    double sidecut;        // radius of the edge's curve, m
    double halfWidth;      // middle to edge, m
    double bend;           // stiffness from nose to tail, against the first board's
    double torsion;        // and against being twisted along its length
    double base;           // area of the base, against the first board's
    double slides = 1;     // friction of the base and of a clean edge, against the first board's: what stone grinding and wax are for
    double setback = 0;    // how far the feet stand behind the middle, m, which leaves more nose in front of them than tail behind
    double taper = 0;      // how much wider the nose is than the tail, m
    double tail = 1;       // how far the tail turns up, against the nose
};

struct Boards {
    enum Which { AllMountain, Soft, Stiff, Wide, Race, Count };  // saved by number: add new ones at the end

    static const Deck& at(int i) {
        static const Tuning first;
        static const Deck all[] = {
            {"All-mountain", "A bit of everything. It's the board you've been riding.", first.sidecut, first.halfWidth, 1, 1, 1},
            {"Soft", "Turns tight, twists easily, and forgives a sloppy edge. Go fast and it gets nervous and washes out sooner.", 7.6, first.halfWidth, 0.65, 0.6, 1},
            {"Stiff", "Holds a hard carve and stays calm at speed. It wants big, fast turns, and it bites if you get an edge wrong.", 10.4, first.halfWidth, 1.5, 1.8, 1},
            {"Wide", "Floats in powder and feels solid underfoot. It takes longer to roll from edge to edge, so start your turns early.", first.sidecut, 0.145, 1, 1, 1.2},
            // Like a snowboard cross board: some 6 cm longer, a wide curve, stiff all over, more nose than tail and a flat tail.
            {"Race", "Fast and steady, for riding nose first. It turns late, hates a wrong edge, and is hard work backwards.", 11.5, 0.127, 1.9, 2.2, 1.035, 0.4, 0.04, 0.012, 0.3},
        };
        return all[i < 0 || i >= Count ? 0 : i];
    }

    // How long and wide it is drawn, against the first, and how far turned up. What a base has more than its width accounts
    // for is length. `end` is 1 for the nose, -1 for the tail and 0 for what is between them.
    struct Size { double along = 1, across = 1, up = 1; };
    static Size size(int which, int end = 0) {
        constexpr double half = 0.785, widest = 0.15;  // of the first, m
        const Deck& b = at(which);
        const double wide = b.halfWidth / at(AllMountain).halfWidth;
        return {b.base / wide + end * b.setback / half, wide + end * b.taper / (4 * widest), end < 0 ? b.tail : 1};
    }

    static void fit(Tuning& t, int which, int leads = 1) { fit(t, at(which), leads); }
    // Trials::ride has to come first: what it sets is taken on from there, and the rest from the tuning as it was made.
    // `leads` is the end that goes first, 1 for the nose and -1 for the tail, as in State::travel. On a twin it makes no difference.
    static void fit(Tuning& t, const Deck& b, int leads = 1) {
        static const Tuning now;
        const double wide = b.halfWidth / now.halfWidth;
        t.sidecut = b.sidecut;
        t.halfWidth = b.halfWidth;

        // A board that twists lets go of the snow toward its ends, so less of the edge holds. The same give takes the
        // sting out of an edge that digs in on the wrong side, and lets the front foot start a turn before the back one.
        t.edgeGrip = now.edgeGrip * std::pow(b.torsion, 0.15);
        t.catchGrip = now.catchGrip * std::pow(b.torsion, 0.6);
        t.catchDigs = now.catchDigs * std::pow(b.torsion, -1.0);
        t.yawTime = now.yawTime * std::pow(b.torsion, 0.35);
        t.twistFlat = now.twistFlat * std::pow(b.torsion, -0.4);

        // Turned on the spot, what counts is its weight and above all how far out that lies. A stiff one has more in it, too.
        // The boots are the same on every board, and weigh the more on a light one, so the real difference is smaller.
        const double along = b.base / wide;
        const double swings = std::pow(along * along * wide * std::pow(b.bend, 0.45), -0.8 * t.swings);
        t.twistRate = now.twistRate * swings;
        t.airTwistSpeed *= swings;

        // One that bends goes over bumps like a spring, and its ends give way when the rider leans on them. At speed it
        // shakes, and an edge that shakes is only on the snow for part of the time.
        t.absorbTime = now.absorbTime * std::pow(b.bend, -0.35);
        t.legLimit *= std::max(1.0, now.absorbTime / t.absorbTime);  // a stiff one rattles more, but the legs land as big a drop as on any other
        t.noseGive *= std::pow(b.bend, -0.5);
        t.noseSoaks *= std::pow(b.bend, -0.5);
        t.stance = now.stance * std::pow(b.bend, 0.4);
        // For an ollie a stiff tail takes longer to bend, and gives more back.
        t.tailHard = now.tailHard * b.bend;
        t.tailTime = now.tailTime * b.bend;
        t.calm = now.calm + 0.25 * std::log(b.bend);

        // The edge of a wide one is further out past the foot, which has to lift the rider over it. Boots only reach so
        // far, so the few millimetres that are left count for much more than their share. Flat, it is more to stand on.
        const double lever = std::pow(wide, 4);
        t.edgeTime *= lever;
        t.edgeSpeed /= lever;
        t.balance *= std::sqrt(wide);
        t.baseDrag = now.baseDrag * wide;

        // Soft snow carries by the area that presses on it.
        t.bearing = now.bearing * b.base;
        t.planing = now.planing * b.base;

        // An end that turns up rides over the snow it meets. A flat one ploughs: it holds the board back, digs an edge in
        // sooner, and leaves less time to catch the balance.
        const double lifts = leads < 0 ? b.tail : 1;
        t.slides = b.slides * std::pow(lifts, -0.75);
        t.catchDigs *= std::pow(lifts, 0.3);
        t.balance *= std::pow(lifts, 0.12);
        // With more board ahead of the feet than behind them it follows its nose like an arrow. The other way round it wants to swap ends.
        t.alignRate = now.alignRate * (1 + 20 * leads * b.setback);
    }
};

}  // namespace board
