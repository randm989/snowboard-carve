// Lets the other people on the hill speak: "you okay?" after a fall, a cheer for a landed spin, "on your
// left" before they come past. Standard C++17, no engine dependency.
//
// It reads Riders and the player's state and picks from VoiceLines.h. Whose voice somebody has is part of who they are
// (Regulars.h), so it is never chosen here. Most of what happens passes without a
// word: people are heard only when near, one at a time, with long pauses between, and nobody starts while the
// player is fighting for balance, so the board's own warnings are never covered.
//
// How a host runs it, once a frame:
//     voices.update(riders, state, dt);      after Riders::draw, before riders.events is cleared
//     voices.giveWay();                      while somebody in a scene talks aloud
//     voices.reset();                        after Riders::reset and Riders::restored
//     for each of voices.slots: a new `serial` means play that clip from its start; loud, pan, pitch and
//     cutoff hold for the clip while it plays. A clip that has no recording is simply not heard.
#pragma once
#include "Riders.h"
#include "VoiceLines.h"
#include <map>

namespace board {

struct VoiceTuning {
    double between = 8;    // s of quiet after a line, before somebody has something to say about nothing much
    double soon = 2.5;     // s before somebody says something that matters: a bump, a close shave, a pass
    double now = 0.7;      // s before an answer, a cheer or a word to somebody who fell
    double each = 25;      // s before the same person says something about nothing much again
    double near = 9;       // m at which a voice has lost a good part of its loudness
    double far = 38;       // m at which nobody can be made out
    double busy = 0.55;    // strain above which nobody starts talking
    double spun = 5.2;     // rad turned in the air that earns a cheer, and how much earns a nod
    double half = 2.6;
    double high = 0.95;    // s in the air that somebody remarks on
    double chatty = 1;     // times as talkative
    double aloud = 13;     // m within which people let slip what is on their mind
};

class Voices {
public:
    VoiceTuning tune;

    // The same seed says the same things.
    explicit Voices(uint32_t seed = 77) : luck_(seed) { lesson_ = random(3, 16); }

    struct Slot {
        int serial = 0;                 // goes up when a new line starts here
        int line = -1, voice = 0;       // which of voiceLines, and which of the people who recorded it
        int who = -1;
        double loud = 0, pan = 0, pitch = 1, cutoff = 16000;
        double away = 0;                // m from the player
        double own = 1;                 // the pitch of their voice, when nobody moves
        double carries = 1;             // times as far as somebody talking: a shout, and what it takes to be heard across a run
        double busy = 0;                // s until it is probably over
        double left = 0;                // s until even a long one is over
    };
    static constexpr double longest = 6;  // s, a little more than any recording
    static constexpr double gain = 0.9;  // against the other sounds
    static constexpr int slotCount = 2;  // an answer may start before the question has quite died away
    Slot slots[slotCount];
    int stopped = 0;  // goes up when everybody has to stop at once: the player was put somewhere else

    static std::string clip(int line, int voice) {
        const VoiceLine& l = voiceLines[line];
        return std::string(nameOf(l.manner)) + "_" + char('a' + voice) + "_" + nameOf(l.say) + "_" + std::to_string(numberOf(line));
    }

    void reset() {
        for (Slot& s : slots) s.left = s.busy = s.loud = 0;
        ++stopped;
        quiet_ = 3;
        fell_ = -1;
        turned_ = air_ = 0;
        landed_ = -1;
        asked_ = helper_ = answering_ = -1;
        spoke_.clear();
        mused_.clear();
        fresh_ = true;
    }

    // Once a frame while somebody in a scene is heard: nobody starts now, nor right after.
    void giveWay() { quiet_ = std::max(quiet_, tune.between); }

    void update(Riders& riders, const State& me, double dt) {
        if (dt <= 0) return;
        if (!fresh_ && length(me.pos - me_.pos) > 4 + 3 * dt * (length(me.vel) + length(me_.vel))) reset();  // put somewhere else
        quiet_ -= dt;
        clock_ += dt;
        const State before = me_;
        me_ = me;
        if (!fresh_) {
            tricks(riders, before, dt);
            falls(riders, before, dt);
        }
        fresh_ = false;
        passing(riders);
        musing(riders);
        for (const Riders::Event& e : riders.events) heard(riders, e);
        if (answering_ >= 0 && (answerIn_ -= dt) <= 0) {
            if (const auto* p = find(riders, answering_)) speak(*p, Say::Reply, true);
            answering_ = -1;
        }
        if ((lesson_ -= dt) <= 0) {
            lesson_ = random(8, 16);
            for (const auto& p : riders.people()) if (p->teacher && p->doing == Riders::Doing::Ride && away(*p) < 25) maybe(*p, Say::Lesson, 0.7);
        }
        place(riders, dt);
    }

private:
    State me_;
    bool fresh_ = true;
    double quiet_ = 3, clock_ = 0;
    double fell_ = -1;               // s since the player went down
    bool pointed_ = false;           // somebody has said something about it
    double turned_ = 0, air_ = 0;    // in the jump the player is in
    double landed_ = -1, spun_ = 0, flown_ = 0;  // s since a landing, and what it was
    int asked_ = -1, helper_ = -1, answering_ = -1;
    double answerIn_ = 0, lesson_;
    std::map<int, double> spoke_, warned_, mused_;  // when each person last did
    std::map<int, double> used_;                 // when each line was last heard
    uint32_t luck_;

    double random() { luck_ = luck_ * 1664525u + 1013904223u; return double(luck_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static const Riders::Person* find(const Riders& r, int id) { for (const auto& p : r.people()) if (p->id == id) return p.get(); return nullptr; }
    double away(const Riders::Person& p) const { return length(p.sim.s.pos - me_.pos); }
    static double level(const Vec3& v) { return std::hypot(v.x, v.y); }
    // To the player's right, in metres, as they travel.
    double beside(const Vec3& at) const {
        const Vec3 way = level(me_.vel) > 0.5 ? me_.vel : me_.heading, to = at - me_.pos;
        return (to.y * way.x - to.x * way.y) / std::max(1e-6, level(way));
    }

    // The nearest person who could have seen it and is in a state to say so.
    const Riders::Person* witness(const Riders& riders, double within) const {
        const Riders::Person* best = nullptr;
        for (const auto& p : riders.people()) {
            if (p->doing == Riders::Doing::Fallen || p->sim.s.airborne) continue;
            const bool below = p->doing == Riders::Doing::Ride && p->sim.s.pos.x > me_.pos.x + 9;  // on their way, with their back to it
            const double d = away(*p);
            if (!below && d < within) { best = p.get(); within = d; }
        }
        return best;
    }

    void tricks(Riders& riders, const State& before, double dt) {
        if (me_.airborne) {
            if (!before.airborne) turned_ = air_ = 0;
            air_ += dt;
            turned_ += std::atan2(before.heading.x * me_.heading.y - before.heading.y * me_.heading.x, before.heading.x * me_.heading.x + before.heading.y * me_.heading.y);
        } else if (before.airborne) { landed_ = 0; spun_ = std::fabs(turned_); flown_ = air_; }
        if (landed_ < 0) return;
        if (me_.fall != Fall::None) { landed_ = -1; return; }
        // Only once it has clearly been ridden away from.
        if (me_.airborne || (landed_ += dt) < 0.35) return;
        const Say what = spun_ > tune.spun ? Say::Spin : spun_ > tune.half ? Say::Half : flown_ > tune.high ? Say::Air : Say::Count;
        const auto* p = what == Say::Count ? nullptr : witness(riders, what == Say::Spin ? 34 : 24);
        // A spin deserves its cheer even if somebody was in the middle of a word.
        if (!p || (what != Say::Spin && random() > 0.6 * tune.chatty) || speak(*p, what, true) || what != Say::Spin || landed_ > 1.5) landed_ = -1;
    }

    void falls(Riders& riders, const State& before, double dt) {
        if (me_.fall != Fall::None) {
            if (before.fall == Fall::None) {
                fell_ = 0;
                pointed_ = false;
                asked_ = -1;
                // Whoever is coming down towards it starts to brake there and then. It takes them about 25 m.
                const Riders::Person* first = nullptr;
                const auto off = [&](const Riders::Person& p) { return std::fabs(me_.pos.x - p.sim.s.pos.x - 27); };
                for (const auto& p : riders.people()) {
                    const double above = me_.pos.x - p->sim.s.pos.x;
                    if (p->doing == Riders::Doing::Ride && above > 10 && above < 50 && std::fabs(p->sim.s.pos.y - me_.pos.y) < 15 && (!first || off(*p) - (p->manner == Manner::Nice ? 20 : 0) < off(*first) - (first->manner == Manner::Nice ? 20 : 0))) first = p.get();
                }
                helper_ = first ? first->id : -1;
                riders.stopFor(helper_);
            }
            if (fell_ < 0) return;
            fell_ += dt;
            // After the tumbling, and not if nobody comes by.
            if (pointed_ || fell_ < 1.1 || fell_ > 9 || (length(me_.vel) > 2.5 && fell_ < 3)) return;
            // Best from somebody who stops. Others only call out as they go by.
            const auto* p = find(riders, helper_);
            if (p && fell_ < 5 && p->doing != Riders::Doing::Fallen) { if (away(*p) > 14) return; } else p = witness(riders, 20);
            if (!p) return;
            if ((pointed_ = speak(*p, Say::Fell, true))) { asked_ = p->id; riders.stopFor(p->id); }
        } else if (fell_ >= 0) {
            fell_ = -1;
            const auto* p = find(riders, asked_);
            if (p && away(*p) > 25) p = witness(riders, 14);
            if (p) speak(*p, Say::Up, true);
            asked_ = -1;
        }
    }

    // Somebody faster, coming from behind, says which side. It is what people do, and it helps.
    void passing(const Riders& riders) {
        if (me_.fall != Fall::None || level(me_.vel) < 2) return;
        const double v = level(me_.vel);
        for (const auto& p : riders.people()) {
            const State& s = p->sim.s;
            if (p->doing != Riders::Doing::Ride || p->pupil || p->teacher) continue;
            const Vec3 to = me_.pos - s.pos;
            const double behind = (to.x * me_.vel.x + to.y * me_.vel.y) / v, closing = (s.vel.x * me_.vel.x + s.vel.y * me_.vel.y) / v - v, side = beside(s.pos);
            if (behind < 3 || behind > 16 || closing < 1.2 || std::fabs(side) < 0.7 || std::fabs(side) > 5) continue;
            const double in = behind / closing;
            if (in < 0.7 || in > 2.6) continue;
            double& last = warned_.emplace(p->id, -1e9).first->second;
            if (clock_ - last < 30) continue;
            last = clock_;
            if (random() < 0.75 * tune.chatty) speak(*p, side < 0 ? Say::OnLeft : Say::OnRight, true);
        }
    }

    // What people say to nobody in particular, just as the player comes by. Those with the most on their mind go first.
    void musing(const Riders& riders) {
        if (quiet_ > 0 || me_.fall != Fall::None) return;
        const Riders::Person* best = nullptr;
        double most = 0;
        for (const auto& p : riders.people()) {
            if (p->part || p->pupil || p->teacher || p->doing == Riders::Doing::Fallen || p->doing == Riders::Doing::Help) continue;
            const double d = away(*p);
            if (d > tune.aloud) continue;
            const auto last = mused_.find(p->id);
            if (last != mused_.end() && clock_ - last->second < 45) continue;
            const double score = (loud(p->manner) ? 2 : 1) * (1.2 - d / tune.aloud);
            if (score > most) { most = score; best = p.get(); }
        }
        if (!best) return;
        mused_[best->id] = clock_;
        if (loud(best->manner) || random() < 0.4) maybe(*best, Say::Mutter, 0.9);
    }
    static bool loud(Manner m) { return m >= Manner::Angry && m < Manner::Teacher; }

    void heard(Riders& riders, const Riders::Event& e) {
        const auto* p = find(riders, e.who);
        if (!p || e.away > (e.what >= Riders::Event::FellOut ? 110 : e.what >= Riders::Event::Lends ? 45 : 30)) return;
        using E = Riders::Event;
        switch (e.what) {
        case E::Bumped: speak(*p, Say::Bumped, true); break;
        case E::Startled: if (random() < 0.8 * tune.chatty) speak(*p, Say::Startled, true); break;
        case E::Fell: if (p->sim.s.fall != Fall::Collided) maybe(*p, Say::Tumble, 0.7); break;
        case E::Waved: maybe(*p, Say::Hello, 0.8); break;
        case E::WaitsForFriend: maybe(*p, Say::Waiting, 0.5); break;
        case E::FriendArrived:
            if (!maybe(*p, Say::Arrived, 0.8) || p->teacher) break;
            for (const auto& q : riders.people()) if (q->leader == p->id) { answering_ = q->id; answerIn_ = 2; break; }
            break;
        case E::SetOff: maybe(*p, Say::SetOff, 0.45); break;
        case E::Landed: maybe(*p, Say::Landed, 0.35); break;
        case E::Lends: speak(*p, Say::Fell, true); break;
        case E::Thanks: speak(*p, Say::Thanks, true); break;
        case E::Snaps: speak(*p, Say::Snap, true); break;
        case E::Cheered: speak(*p, Say::Air, true); break;
        case E::FellOut: shout(*p, Say::Drop); break;
        case E::IsOkay: shout(*p, Say::Okay); break;
        case E::Pizza: shout(*p, Say::Pizza); break;
        case E::Giraffe: shout(*p, Say::Giraffe); break;
        case E::TooFast: shout(*p, Say::TooFast); break;
        case E::Earl: shout(*p, Say::Earl); break;
        case E::Hype: shout(*p, Say::Hype); break;
        case E::Stuck: shout(*p, Say::Stuck); break;
        case E::Groan: shout(*p, Say::Groan); break;
        case E::Meh: shout(*p, Say::Meh); break;
        default: break;
        }
    }
    // At the top of their lungs, whatever anybody else is saying: these are heard from far off, and the joke is in when they come.
    void shout(const Riders::Person& p, Say what) {
        for (Slot& s : slots) if (s.who == p.id) s.busy = 0;
        if (slots[0].left > 0 && slots[1].left > 0) (slots[0].left < slots[1].left ? slots[0] : slots[1]).left = 0;
        speak(p, what, true, 3);
    }

    // About nothing much, so it can go unsaid.
    bool maybe(const Riders::Person& p, Say what, double chance) {
        const auto last = spoke_.find(p.id);
        if (quiet_ > 0 || (last != spoke_.end() && clock_ - last->second < tune.each) || me_.fall != Fall::None) return false;
        return random() < chance * tune.chatty && speak(p, what, false);
    }

    bool speak(const Riders::Person& p, Say what, bool matters, double carries = 1) {
        const bool shouts = carries > 1;
        if (tune.chatty <= 0 || away(p) > tune.far * carries || (!shouts && me_.fall == Fall::None && me_.strain > tune.busy)) return false;
        const bool atOnce = what == Say::Fell || what == Say::Up || what == Say::Reply || what == Say::Spin;
        if (matters && !shouts && quiet_ > tune.between - (atOnce ? tune.now : tune.soon)) return false;
        // An answer or a cheer may come over the end of something else, but nobody talks over themselves.
        Slot* slot = nullptr;
        for (Slot& s : slots) { if (s.busy > 0 && s.who == p.id) return false; if (s.left <= 0 && !slot) slot = &s; }
        if (!slot) return false;
        const Mood mood = p.mood();
        const Feel feel = mood == Mood::Tired ? Feel::Tired : mood == Mood::Nervous ? Feel::Nervous : mood == Mood::Settled ? Feel::Any : Feel::High;
        // The one not heard for longest, and what fits the mood before what anybody could say.
        int best = -1;
        double age = 0;
        for (int i = 0; i < voiceLineCount; ++i) {
            const VoiceLine& l = voiceLines[i];
            if (l.manner != p.manner || l.say != what || (l.feel != Feel::Any && l.feel != feel)) continue;
            const auto last = used_.find(i);
            const double a = (last == used_.end() ? 1e6 : clock_ - last->second) * (l.feel == Feel::Any ? 1 : 1.5) * random(0.8, 1);
            if (a > age) { age = a; best = i; }
        }
        // Better nothing than the same words again so soon, unless they are of use.
        const bool useful = shouts || what == Say::OnLeft || what == Say::OnRight || what == Say::Fell;
        if (best < 0 || (age < (shouts ? 2 : useful ? 20 : 90))) return false;
        used_[best] = spoke_[p.id] = clock_;
        ++slot->serial;
        slot->line = best;
        slot->voice = p.voice;
        slot->who = p.id;
        slot->pitch = p.pitch;
        slot->carries = carries;
        slot->own = p.pitch;
        slot->left = longest;
        slot->busy = 1 + 0.09 * double(std::string(voiceLines[best].words).size());
        slot->loud = 0;
        slot->away = away(p);
        quiet_ = tune.between;
        return true;
    }

    // Voices come from wherever the speaker is by now.
    void place(const Riders& riders, double dt) {
        for (Slot& s : slots) {
            if (s.left <= 0) { s.loud = 0; continue; }
            s.left -= dt;
            s.busy -= dt;
            const auto* p = find(riders, s.who);
            if (!p) { s.loud *= std::exp(-dt / 0.2); continue; }
            const double d = away(*p), k = d / (tune.near * s.carries), edge = std::max(0.0, std::min(1.0, (tune.far * s.carries + 8 - d) / 12));
            const double calm = me_.fall == Fall::None ? 1 - 0.6 * std::max(0.0, std::min(1.0, (me_.strain - 0.4) / 0.4)) : 1;
            s.away = d;
            s.loud = edge * calm / (1 + 0.8 * k * k);
            s.pan = 0.8 * beside(p->sim.s.pos) / std::max(2.0, d);
            s.cutoff = 16000 / (1 + d / (14 * s.carries));
            if (s.carries > 1) {  // somebody who shoots past while they shout: higher on the way in, lower on the way out, twice as much as it really is
                const Vec3 to = p->sim.s.pos - me_.pos, by = p->sim.s.vel - me_.vel;
                const double leaves = (to.x * by.x + to.y * by.y + to.z * by.z) / std::max(1.0, d);
                s.pitch = s.own * (1 - 2 * std::max(-40.0, std::min(40.0, leaves)) / 340);
            }
        }
    }
};

}  // namespace board
