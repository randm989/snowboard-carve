// SoundFeel: what the board would sound like, as a loudness for each looping sound plus a few hits.
// Standard C++17, no engine or audio dependency. It only reads the simulation.
//
// Holding, scrubbing and gliding say what the board is doing. The two warnings say which way the
// ride is about to go wrong, and grow with the strain on the rider's balance, so they are heard
// before a fall and fade if the rider saves it:
//   slipping  leaning further than the edge holds, or the edge starting to break loose
//   biting    the edge or a heap of snow pushing harder than the lean can match, or a fast skid
//             about to lose the edge that keeps it from tripping
// Deep snow has a sound of its own, which takes over from gliding and holding, and from most of a skid. Snow packing down
// under a board that goes deeper is Sinking, and a tail swung round the front foot is Sweeping.
// Ice and metal each have one for a flat board, Skim and Waxed, quiet, and one for an edge cut into them: Slice, and on
// metal Whet, which Grind takes over from the harder the board is stood up on it. Wood and rock are Hard.
// A tap of the legs takes weight off the board, so it goes quieter, and a tap that pays puts it back with a
// moment of extra bass, which is Weight. The warnings never step back for that.
// Wind and Rush are the air going past, low and then higher up, and grow with speed all the way. They
// step back for a warning, and a little for a held edge. A hand dragged through a carve is a quiet Dragging.
// In the air only the wind is left, and it opens up. In a fall the board and the body are heard only while they are
// on the snow: the host says so with touch(). Hands, knees and the ends of the board are each heard
// as they come down on it, in a tumble as well as on the way up again.
#pragma once
#include "BoardSim.h"
#include "Sheets.h"
#include <algorithm>
#include <iterator>

namespace board {

// What of a fallen rider is on the snow. rider::touching (RiderSnow.h) works it out from the pose.
struct Touching {
    double board = 1, body = 0;            // 0 clear of it, 1 on it
    double boardSpeed = 0, bodySpeed = 0;  // along the snow, m/s
    double into = 0;                       // how fast the body is going down into the snow, m/s
    enum Part { HandL, HandR, KneeL, KneeR, Nose, Tail, ElbowL, ElbowR, PartCount };
    double gap[PartCount] = {};            // from each to the snow, m
    bool kneeling = false;                 // on hands and knees, where each gap counts from how that part rests
};

class SoundFeel {
public:
    enum Loop { Glide, Hold, Scrub, Slipping, Biting, Hard, Wind, Powder, Dragging, Sinking, Sweeping, Rush, Skim, Slice, Waxed, Whet, Grind, Weight, LoopCount };
    double level[LoopCount] = {};  // 0..1
    double pitch = 1;              // playback speed for the loops that come from the board

    double windPitch = 1;          // the same for Wind and Rush, which sharpen with speed
    double edgePitch = 1;          // and for Slice, Whet and Grind, which sharpen with the edge
    double pitchOf(int loop) const { return loop == Wind || loop == Rush ? windPitch : loop == Slice || loop == Whet || loop == Grind ? edgePitch : pitch; }

    // Hits, 0..1, set for the one update in which they happen. A landing is shared out by what is
    // under the board: Landed for packed snow, Puffed for deep snow, Clapped for ice and metal.
    // Each kind of fall has its own, heard when the body meets the snow, in the order of Fall. A body
    // that is thrown up and lands again is Puffed.
    // Going over the nose is Puffed and OverEdged together.
    // Crossed is a track in the snow going by underneath. Patted, Knelt and SetDown are a hand, a knee
    // and the board of a fallen rider meeting the snow. Plumped is a landing stomped well, soft on any ground.
    enum Hit { Caught, Landed, Puffed, Clapped, WashedOut, OverEdged, CaughtEdge, Crumpled, Collided, Crossed, Patted, Knelt, SetDown, Plumped, HitCount };
    double hit[HitCount] = {};

    double halfway = 0.3;      // side force at which holding is half as loud as it ever gets, g
    double warnFrom = 0.35;    // strain at which a warning can first be heard
    double warnFull = 1.1;     // strain at which it is as loud as it gets
    double foresee = 0.15;     // how far ahead a thinning edge is judged, s
    double thinFrom = 2.5;     // sideways speed at which a flat board starts to be a danger, m/s
    double settle = 0.04;      // how fast loudness follows the ride, s
    double warnUp = 0.08;      // the same for a warning as it grows, so a twitch passes unheard, s
    double warnDown = 0.3;     // and as it fades, so that a wobble is one warning and not many, s
    double rest = 0.6;         // least time from one Caught to the next, s
    double windFull = 26;      // speed at which the wind is as loud as it gets, m/s
    double gentle = 0.5;       // how loud a hand is while getting up, against the same hand in a tumble
    double ducks = 0.5;        // how much quieter the board gets while its rider pumps
    double weighs = 0.1;       // how long the bass stays once the legs are down again, s
    double close = 0.06;       // how near the snow a part that stops coming down has met it, m

    void reset() { *this = SoundFeel{}; }

    // Once a frame, after the pose. Without it a fallen rider is taken to be on the snow throughout.
    void touch(const Touching& t) {
        // A pose may be held for a twelfth of a second, so speeds are taken from one change to the next.
        const bool moved = sinceTouch_ > 0.1 || !std::equal(std::begin(t.gap), std::end(t.gap), std::begin(touching_.gap), [](double a, double b) { return std::fabs(a - b) < 1e-3; });
        if (!wasUp_ && told_ && moved && sinceTouch_ > 0) {
            for (int i = 0; i < Touching::PartCount; ++i) {
                const double fell = watched_ && t.kneeling == touching_.kneeling ? (touching_.gap[i] - t.gap[i]) / sinceTouch_ : 0;
                const bool there = touching_.gap[i] >= 0.02 && t.gap[i] < 0.02;  // set down so gently that it never stops short
                if ((there || fell < 0.4 * coming_[i]) && coming_[i] > 0.3 && std::min(t.gap[i], touching_.gap[i]) < close) met_[i] = std::max(met_[i], coming_[i]), coming_[i] = 0;
                else coming_[i] = std::max(fell, fell > 0 ? 0.7 * coming_[i] : 0.0);
            }
            watched_ = true;
        }
        if (moved) sinceTouch_ = 0;
        const Touching before = touching_;
        touching_ = t;
        if (!moved) std::copy(std::begin(before.gap), std::end(before.gap), touching_.gap);
        told_ = true;
    }

    // `rut` is Snow::jolt, how hard a track in the snow is knocking the board, 0 to 1.
    void update(const State& now, const Surface& under, double dt, double rut = 0) {
        const State s = unhurried(now);  // a skid sounds as it did; only the wind goes by the real speed
        std::fill(std::begin(hit), std::end(hit), 0.0);
        const bool up = s.fall == Fall::None;
        const double speed = length(s.vel), force = std::fabs(s.sideForce);
        // Partly icy ground is drawn as sheets of black ice with snow between them, so a board on a sheet sounds like one on ice. The warnings go by how the ground really holds.
        sheet_ += ((Sheets::at(s.pos.x, s.pos.y, under.icy) ? 1 - rise(under.loose, 0.9, 1.4) : 0.0) - sheet_) * (1 - std::exp(-dt / 0.06));
        const double glazed = sheet_ * (1 - surfaces::ice().hold);
        const double holds = std::min(1.0, under.hold), snow = std::min(holds, 1 - glazed), moving = rise(speed, 0.2, 3);
        const double solid = std::max(glazed, (1 - std::min(1.0, std::max(under.hold, under.loose))) * (1 - rise(under.icy, 0, 0.06)));  // ice and metal: deep snow holds an edge badly too, but is loose
        const double metal = solid * rise(solid, 0.9, 1) * (1 - under.icy) * (1 - rise(under.scrape, 0.08, 0.11));  // smoother than wood or rock
        const double rough = solid * rise(solid, 0.9, 1) * (1 - under.icy) - metal, ice = solid - metal - rough;
        double want[LoopCount] = {};

        // Close to how the push of air grows, but fuller at the speeds most runs are ridden at. Out of step swells keep a steady run from droning.
        const double blown = std::min(1.0, std::max(0.0, length(now.vel) - 2) / (windFull - 2)), clear = s.airborne && up ? 1.35 : 1;
        blow_ += dt;
        const double swell = 1 + 0.16 * blown * (std::sin(2.1 * blow_) * std::sin(0.83 * blow_ + 1) + 0.6 * std::sin(5.3 * blow_ + 2 * std::sin(0.7 * blow_)));
        const double warned = std::max(level[Slipping], level[Biting]);
        const double aside = (1 - 0.65 * rise(warned, 0.05, 0.3)) * (1 - 0.25 * std::max(level[Hold], level[Powder]));
        want[Wind] = std::min(1.0, std::pow(blown, 1.5) * clear * swell) * aside;
        want[Rush] = std::min(1.0, std::pow(std::max(0.0, blown - 0.2) / 0.8, 1.6) * clear * swell) * aside;
        windPitch += (0.85 + 0.4 * blown - windPitch) * (1 - std::exp(-dt / 0.3));
        if (!s.airborne && up) {
            const double held = force / (force + halfway) * (1 - s.skid);
            const double across = std::pow(std::min(1.0, std::fabs(s.slip) / 6), 0.6);
            want[Glide] = snow * moving * (0.25 + 0.45 * rise(speed, 1, 12)) * (1 - 0.8 * std::min(1.0, 2 * held)) * (1 - s.skid);
            want[Hold] = snow * moving * std::min(1.0, 1.4 * held);
            want[Scrub] = snow * s.skid * across * std::min(1.0, 0.35 + 1.3 * force);
            const double deep = rise(under.loose, 1.0, 1.4);
            want[Powder] = deep * std::min(1.0, 0.7 * want[Glide] + want[Hold] + 0.7 * want[Scrub]);
            want[Glide] *= 1 - deep; want[Hold] *= 1 - deep; want[Scrub] *= 1 - 0.75 * deep;
            want[Sinking] = snow * rise(under.loose, 0.9, 1.4) * rise(s.plunge, 0.02, 0.45);
            // Turning faster than the ride is curving: that is the leg swinging the tail over the snow.
            const double swung = std::fabs(s.yawRate - s.sideForce * 9.81 / std::max(2.0, speed));
            want[Sweeping] = snow * rise(swung, 1.4, 4.5);
            // A glove trailing through the snow, or over something hard.
            want[Dragging] = 0.45 * s.handDown * rise(speed, 1, 12);
            want[Hard] = rough * moving * (0.35 + 0.65 * std::max(s.skid, rise(std::fabs(s.edge), 0, 0.3)));
            // How far the board is stood up on its edge, which is what cuts. Lying flat across a rail is only a slide.
            const double stood = std::min(1.0, std::fabs(s.edge) / 0.9), cut = rise(std::fabs(s.edge), 0.04, 0.35), fast = rise(speed, 1, 12);
            want[Skim] = ice * moving * (0.16 + 0.14 * fast) * (1 - 0.8 * cut);
            want[Slice] = ice * moving * cut * (0.45 + 0.35 * stood + 0.2 * fast);
            want[Waxed] = metal * moving * (0.45 + 0.3 * fast) * (1 - 0.75 * cut);
            const double pressed = rise(stood, 0.35, 0.95);
            want[Whet] = metal * moving * cut * (0.5 + 0.5 * stood) * (1 - 0.6 * pressed);
            want[Grind] = metal * moving * pressed * (0.75 + 0.25 * fast);
            edgePitch += (0.88 + 0.3 * stood - edgePitch) * (1 - std::exp(-dt / 0.06));

            // Which way the rider is out of balance: past the lean the ground supports, or short of it.
            const double way = s.balancedLean < 0 ? -1 : 1;
            const double over = 0.5 + 0.5 * std::tanh((s.lean - s.balancedLean) * way / 0.05);
            const double warning = moving * rise(s.strain, warnFrom, warnFull);
            const double loosening = moving * rise(std::fabs(s.edge), 0.03, 0.1) * rise(s.slipAngle, 0.10, 0.35) * (1 - s.skid);
            const double heap = rise(std::fabs(s.pile * s.slip), 0.1, 0.6);
            // Skidding across fast, only the raised side keeps the snow from tripping the board. Hear
            // it as that edge thins, judged by where the feet are heading, because once the board
            // is flat it is too late to act.
            const double soon = s.edge + limit((s.edge - edge_) / dt * foresee, 0.3);
            const double raised = std::max(0.0, -(s.slip < 0 ? -1 : 1) * soon);
            const double thin = holds * rise(std::fabs(s.slip), thinFrom, thinFrom + 3) * (1 - rise(raised, 0.04, 0.16));
            want[Slipping] = std::max(warning * over, 0.8 * loosening);
            // Snow running over a buried nose drags like a catch does, and louder as it goes under.
            want[Biting] = std::max(std::max(s.catching ? 1.0 : 0.0, 0.9 * rise(noseWarning(s), 0.1, 0.8)), std::max(warning * (1 - over), std::max(heap, 0.8 * thin)));
        } else if (!up && told_) {
            // Clothes over snow, soft, and the hard board. Rolling over is slow, but not silent.
            want[Dragging] = 0.9 * touching_.body * std::pow(std::min(1.0, std::max(0.0, touching_.bodySpeed - 0.15) / 6), 0.6);
            want[Scrub] = 0.6 * touching_.board * rise(touching_.boardSpeed, 0.2, 7);
        } else if (!s.airborne) {
            want[Dragging] = 0.8 * rise(speed, 0.2, 7);  // the body sliding to a stop
        }
        // The legs take the weight off, and a little more of it while the tap pays. Once they are down it all comes back at once.
        const bool taps = up && !s.airborne && s.beat > 0;
        if (taps) paid_ = std::max(s.beat == 1 ? 0.0 : paid_, s.timing());
        else if (beat_ == 2 && up && !s.airborne && paid_ > 0.45) weight_ = weighs, heavy_ = paid_;
        if (!taps) paid_ = 0;
        beat_ = taps ? s.beat : 0;
        if (taps) for (int i = 0; i < LoopCount; ++i) if (i != Slipping && i != Biting) want[i] *= 1 - ducks * (0.6 + 0.4 * rise(paid_, 0.15, 0.45)) * (i == Wind || i == Rush ? 0.5 : 1);
        weight_ -= dt;
        if (weight_ > 0 && up && !s.airborne) want[Weight] = heavy_ * moving * (0.6 + 0.4 * rise(speed, 3, 14));
        edge_ = s.edge;
        const auto toward = [&](double time) { return 1 - std::exp(-dt / time); };
        const double follow = toward(settle);
        for (int i = 0; i < LoopCount; ++i) {
            const bool warns = (i == Slipping || i == Biting) && up && !s.catching;  // a catch or a fall is no time to be gentle
            const bool blows = i == Wind || i == Rush;  // it swells into a jump, but is out of a warning's way at once
            const double time = i == Weight ? (want[i] > level[i] ? 0.01 : 0.05) : blows ? (want[i] > level[i] ? 0.35 : 0.1) : !warns ? settle : want[i] > level[i] ? warnUp : s.airborne ? warnUp : warnDown;
            level[i] += (want[i] - level[i]) * toward(time);
        }
        pitch += (0.75 + 0.5 * rise(speed, 1, 16) - pitch) * follow;

        sinceCaught_ += dt;
        if (up && s.catching && !wasCatching_ && speed > 1 && sinceCaught_ > rest) hit[Caught] = std::min(1.0, 0.3 + speed / 12), sinceCaught_ = 0;
        if (up && !s.airborne && wasAirborne_ && airTime_ > 0.08) {
            const double hard = std::min(1.0, 0.25 * rise(airTime_, 0.1, 0.4) + std::max(0.0, falling_) / 12), deep = snow * rise(under.loose, 0.9, 1.4);
            hit[Puffed] = hard * deep;
            hit[Landed] = hard * std::max(0.0, snow - deep);
            hit[Clapped] = hard * solid;
            sinceCrossed_ = 0;  // a landing covers the track it lands on
        }
        // Pushing off for a jump squeezes the snow, or slaps something hard, but more quietly than coming down.
        if (up && s.airborne && !wasAirborne_ && s.hopped) hit[solid > 0.5 ? Clapped : Puffed] = 0.12 * rise(dot(s.vel, s.up), 0.5, 3.5);
        // An ollie knocks as the tail lets go.
        if (up && s.airborne && !wasAirborne_ && s.hopped && s.tail > 0.3) hit[Clapped] = std::max(hit[Clapped], 0.45 * s.tail);
        // A tap that pays is told by Weight. One that costs speed is only the board slapping. A stomped landing is a pillow under whatever else it is.
        const double pushes = up ? s.timing() : 0;
        if (s.beat != 2) pushTold_ = false;
        if (!pushTold_ && pushes < -0.45) pushTold_ = true, hit[Clapped] = std::max(hit[Clapped], 0.22);
        if (up && s.stomp > stomp_ + 0.25) hit[Plumped] = 0.4 + 0.6 * s.stomp, hit[Clapped] *= 0.5;
        stomp_ = s.stomp;
        if (up && std::fabs(s.missed) > missed_ + 0.5) hit[Clapped] = std::max(hit[Clapped], 0.45);  // mistimed, the board only slaps down
        missed_ = std::fabs(s.missed);
        // Pushing along: a click as the binding opens, a boot in the snow at every push, and the stamp back in.
        if (up && s.foot > 0 && foot_ <= 0) hit[SetDown] = 0.18;
        if (up && s.foot >= 1 && (foot_ < 1 || std::floor(s.strides) > std::floor(strides_))) hit[Patted] = 0.35;
        if (up && s.foot <= 0 && foot_ > 0) hit[SetDown] = 0.6;
        foot_ = up ? s.foot : 0; strides_ = s.strides;
        // A track knocks once with the nose and once with the tail. It is heard at the top of each knock.
        sinceCrossed_ += dt;
        if (rut < rut_ && rising_ && rut_ > 0.07 && up && !s.airborne && sinceCrossed_ > 0.07) hit[Crossed] = std::min(0.7, 0.1 + 1.2 * (rut_ - 0.07)), sinceCrossed_ = 0;
        rising_ = rut > rut_ || (rut == rut_ && rising_);
        rut_ = rut;
        if (!up && wasUp_) awaited_ = true, clear_ = 0, thrownAt_ = speed;
        if (!up) {
            // A trunk is hit there and then. Anything else is heard as the body comes down.
            if (awaited_ && (!told_ || s.fall == Fall::Collided || touching_.body > 0.5)) awaited_ = false, fallen(s.fall, thrownAt_);
            else if (!awaited_ && told_ && touching_.body > 0.5 && clear_ > 0.12) hit[Puffed] = std::min(1.0, falling_ / 5);
            if (touching_.body < 0.2) clear_ += dt, falling_ = std::max(0.0, touching_.into);
            else if (touching_.body > 0.5) clear_ = 0;
            for (int i = 0; i < Touching::PartCount; ++i) {
                const bool elbow = i >= Touching::ElbowL;  // propping up from the back; in a tumble the hand speaks for the arm
                const int kind = i <= Touching::HandR || elbow ? Patted : i <= Touching::KneeR ? Knelt : SetDown;
                since_[i] += dt;
                if (met_[i] > 0 && since_[i] > 0.15 && (!elbow || (s.rising && *std::min_element(since_, since_ + 2) > 0.12))) hit[kind] = std::max(hit[kind], kind == Patted && s.rising ? std::min(0.24, (0.12 + met_[i] / 7) * gentle) : std::min(1.0, 0.12 + met_[i] / 7)), since_[i] = 0;
                met_[i] = 0;
            }
        } else {
            awaited_ = watched_ = false;
            std::fill(std::begin(coming_), std::end(coming_), 0.0);
            std::fill(std::begin(met_), std::end(met_), 0.0);
        }
        sinceTouch_ += dt;
        if (up && s.airborne) falling_ = -dot(s.vel, s.up), airTime_ = s.airTime;
        wasUp_ = up; wasCatching_ = s.catching; wasAirborne_ = s.airborne;
    }

private:
    void fallen(Fall kind, double speed) {
        const double hard = std::min(1.0, 0.4 + speed / 12);
        if (kind == Fall::OverNose) hit[OverEdged] = 0.6 * hard, hit[Puffed] = hard;  // thrown, but into something soft
        else hit[WashedOut + int(kind) - 1] = hard;
    }
    Touching touching_;
    double clear_ = 0, thrownAt_ = 0;  // how long the body has been off the snow, s, and the speed it fell at
    bool told_ = false, awaited_ = false;
    double sinceTouch_ = 0, coming_[Touching::PartCount] = {}, met_[Touching::PartCount] = {}, since_[Touching::PartCount] = {};  // each part: how fast it is coming down, and how fast it just met the snow, m/s
    bool watched_ = false, rising_ = false;
    double blow_ = 0, rut_ = 0, sinceCrossed_ = 1e9, foot_ = 0, strides_ = 0;
    bool pushTold_ = false;  // this tap has been heard
    int beat_ = 0;
    double paid_ = 0, weight_ = 0, heavy_ = 0;  // the best of this tap, how much longer the bass lasts, s, and how strong it is
    double stomp_ = 0, missed_ = 0;
    double falling_ = 0, airTime_ = 0, edge_ = 0, sheet_ = 0, sinceCaught_ = 1e9;
    static double limit(double v, double most) { return std::max(-most, std::min(most, v)); }
    bool wasUp_ = true, wasCatching_ = false, wasAirborne_ = false;
    static double rise(double v, double from, double to) {
        const double t = std::max(0.0, std::min(1.0, (v - from) / (to - from)));
        return t * t * (3 - 2 * t);
    }
};

}  // namespace board
