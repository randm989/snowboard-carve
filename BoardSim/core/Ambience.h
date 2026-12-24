// Ambience: the mountain heard around the ride, shared by the browser page and Unreal. Wind that
// changes with height, trees and the lie of the land, the lift, other people from where they are, a few
// far-off sounds, and a little music for whoever wants it. Snow swallows sound: in a tree well, or low in
// deep snow, everything is quieter and duller. It reads the ride and never changes it. Axes and units as in Courses.h. Standard C++17,
// no engine or audio dependency.
//
// The board's own sounds (SoundFeel.h) are how a player hears an edge going, so everything here
// gives way to them, and at once when one of the two warnings rises.
#pragma once
#include "Scenery.h"
#include "SoundFeel.h"
#include "Space.h"
#include <map>

namespace board {

// Somebody else on the hill, as far as they can be heard. Nearby.h makes these.
struct Other {
    int id = 0;
    Vec3 pos, vel;
    double skid = 0;  // 0 running along their board, 1 scraping sideways
    bool down = false, airborne = false;
};

// A snowcat at work, as far as it can be heard. `there` is how much of it there is, 0 to 1.
struct Engine { Vec3 pos; double there = 1; };

struct AmbienceTuning {
    double farEvery = 34;       // s between far-off sounds
    double musicEvery = 38;     // s between phrases
    double siftEvery = 11;      // s between bits of snow sliding off a branch, deep in the woods
    double carries = 45;        // how far off a rider can be heard, m
    double engineCarries = 800; // the same for a snowcat, on a still evening
    double giveWay = 0.8;       // how much of it goes quiet for a warning
};

class Ambience {
public:
    enum Bed { Breeze, Pines, Lift, Quake, BedCount };                // loops that always run
    enum Voice { Rumble, Creak, Peck, Bell, Clack, Pluck, Sift, Tumbled, Thumped, Boom, VoiceCount };  // played once each time
    double level[BedCount] = {};                                      // 0..1
    double liftPan = 0;                                               // -1 left to 1 right; the other beds are all around
    // How much of the top of every sound here is left, as the hertz above which it fades. `cutoff` is for beds and voices.
    static constexpr double clear = 16000;
    double cutoff = clear;
    // The nearest riders, each a loop of its own: a board on snow, from where they are.
    struct Passing { double loud = 0, pan = 0, pitch = 1, cutoff = clear; int id = -1; };
    static constexpr int passers = 3;
    Passing passing[passers];
    static constexpr double passingGain = 0.45;
    // The snowcats at work, all together: their engines, which carry across the hill, and close to, their tracks and tillers.
    Passing engines, treads;
    static constexpr double engineGain = 0.42, treadGain = 0.4;
    struct Heard { Voice what; double loud, pan, pitch; };
    std::vector<Heard> heard;                                         // since the host last cleared it

    Space space;  // how the place around the rider answers all of it

    AmbienceTuning tune;
    double gust = 0, rattle = 0;  // a gust passing over the rider, and trees near them that it shakes, 0 to 1. See Gusts.h
    double music = 0;  // how loud the player wants it, 0 to 1

    // For whoever plays it: how loud each bed and voice is at 1, against the board's sounds.
    static double gain(Bed b) { static const double g[] = {0.42, 0.34, 0.30, 1.20}; return g[b]; }
    static double gain(Voice v) { static const double g[] = {0.50, 0.40, 0.35, 0.40, 0.35, 0.40, 0.45, 0.60, 0.50, 1.15}; return g[v]; }

    Ambience(const Course& c, const Scenery& s) : course(c), scenery(s) {
        for (const TreePlace& t : s.trees) {
            const size_t b = bin(t.x);
            if (trees_.size() <= b) trees_.resize(b + 1);
            trees_[b].push_back({t.x, t.y});
        }
        seed_ += uint32_t(c.id) * 6151u;
        farWait_ = random(9, 24);
        phraseWait_ = random(6, 12);
    }

    void setLight(const Daylight& d) { day_ = d; }

    // Everybody else on the hill. Before each update.
    void hear(std::vector<Other> all) { others_ = std::move(all); }

    // The snowcats at work, the same.
    void hearEngines(std::vector<Engine> all) { cats_ = std::move(all); }

    // Once a frame. liftSeconds is the clock the chairs are drawn by. In a menu the wind and any
    // music go on, softly, and nothing else is heard.
    void update(const State& s, const SoundFeel& board, double liftSeconds, bool menu, double dt) {
        if (dt <= 0) return;
        clock_ += dt;
        const Vec3 flat{s.vel.x, s.vel.y, 0};
        if (s.fall == Fall::None && length(flat) > 1.5) {
            way_ = way_ + (flat * (1 / length(flat)) - way_) * (1 - std::exp(-dt / 0.45));
            way_ = way_ * (1 / std::max(0.01, length(way_)));
        }
        if ((look_ -= dt) <= 0) { look_ = 0.25; around_ = treesAround(s.pos.x, s.pos.y); lie(s.pos.x, s.pos.y); }
        const double soon = 1 - std::exp(-dt / 0.7);
        woods += (around_ - woods) * soon;
        open += (openAt_ - open) * soon;
        // Loose snow takes some of the sound, and most of it with walls of snow all round. Lying in it, more.
        const double lying = s.fall != Fall::None && !s.airborne ? 1 : 0;
        muffled += (1 - (1 - (0.35 + 0.25 * lying) * softAt_) * (1 - 0.75 * wellAt_) - muffled) * soon;
        cutoff = clear * std::pow(0.06, muffled);

        // Give way to the board, quickly, and come back slowly.
        const double warning = menu ? 0 : std::max(board.level[SoundFeel::Slipping], board.level[SoundFeel::Biting]);
        const double busy = menu ? 0 : std::max(board.level[SoundFeel::Hold], board.level[SoundFeel::Scrub]);
        const double room = (1 - tune.giveWay * rise(warning, 0.1, 0.5)) * (1 - 0.3 * busy) * (menu ? 0.6 : 1);
        room_ += (room - room_) * (1 - std::exp(-dt / (room < room_ ? 0.08 : 1.6)));
        space.update(course, s.pos, way_, woods, room_, dt);
        const double out = 1 - 0.8 * space.inside;  // little of the mountain gets in under a roof
        // How long the ride has been calm. After a fall the mountain is what is left to hear.
        calm_ = warning > 0.2 || (s.airborne && !menu) ? 0 : calm_ + dt;

        // A low sun is a still hour, and falling snow swallows sound.
        const double air = (0.5 + 0.4 * rise(day_.elevation, 8, 40)) * (1 - 0.4 * day_.snowfall);
        const double high = 1 - rise(s.pos.x / course.length, 0, 1);
        const double swell = 0.5 + 0.5 * std::sin(clock_ * 0.37 + 1.7 * std::sin(clock_ * 0.113)) * std::sin(clock_ * 0.071 + 1);
        double want[BedCount];
        want[Breeze] = air * (0.25 + 0.75 * high) * (0.55 + 0.45 * swell) * (1 - 0.75 * woods) * (1 + (open > 0 ? 0.7 : 0.5) * open);
        want[Breeze] = std::min(1.0, want[Breeze] + 0.2 * std::max(0.0, open) * rise(length(s.vel), 5, 20));  // riding along a ridge, into it
        want[Pines] = air * woods * (0.3 + 0.7 * swell * swell) * (1 - 0.4 * rise(woods, 0.6, 1));  // deep in, the wind stays up in the tops
        want[Breeze] = std::min(1.0, want[Breeze] + 0.7 * gust);
        want[Pines] = std::min(1.0, want[Pines] + 0.8 * rattle);
        want[Bed::Lift] = 0;
        if (scenery.chairCount() > 0) {
            const board::Lift& lift = nearestLift(s.pos);
            const double up = std::max(0.0, std::min(lift.length, lift.upOf(s.pos.x, s.pos.y)));
            const Vec3 to{lift.xAt(up, 0) - s.pos.x, lift.yAt(up, 0) - s.pos.y, 0};
            want[Bed::Lift] = near(std::hypot(to.x, to.y), 110) * hush() * (1 - 0.5 * woods);
            liftPan = panOf(to);
            if (!menu) passTowers(s.pos, liftSeconds);
        }
        liftWas_ = liftSeconds;
        // Land on the move (Fold.h): one deep blow as it lets go, then the ground shakes for as long as it lasts, as hard as
        // it moves. It stops when the rider does.
        shaking = 0;
        if (!course.fold.empty()) {
            const int begun = course.fold.begun(s.pos.x);
            if (!menu && begun > begun_ && begun_ >= 0 && s.pos.x - pastX_ < 5) say(Boom, 1, 0);
            begun_ = begun;
            pastX_ = s.pos.x;
            if (!menu) shaking = std::pow(course.fold.moving(s.pos.x), 0.6) * rise(length(s.vel), 0.5, 7);
        }
        want[Quake] = shaking;
        for (int i = 0; i < BedCount; ++i) level[i] += (want[i] * (i == Quake ? 0.5 + 0.5 * room_ : room_ * out * (1 - 0.6 * muffled)) - level[i]) * (1 - std::exp(-dt / (i == Quake ? 0.5 : 0.06)));

        pass(s, menu, dt);
        drone(s, menu, dt);
        if (!menu) sift(s, dt);
        if (!menu) farOff(high, dt);
        play(dt);
    }

    double woods = 0;    // how deep in the trees the rider is, 0 to 1
    double open = 0;     // from -1 in a hollow to 1 on a ridge
    double shaking = 0;  // of the ground, while the land moves, 0 to 1
    double muffled = 0;  // by the snow around them, 0 to 1

private:
    static constexpr double reach = 20;  // trees further off than this shelter nobody, m
    const Course& course;
    const Scenery& scenery;
    struct Spot { double x, y; };
    std::vector<std::vector<Spot>> trees_;  // by where they stand down the hill; the mountain keeps its own
    Daylight day_ = daylights[0];
    Vec3 way_{1, 0, 0};
    double clock_ = 0, look_ = 0, around_ = 0, room_ = 1, calm_ = 0, liftWas_ = 0, farWait_ = 0, phraseWait_ = 0, noteWait_ = 0;
    double openAt_ = 0, softAt_ = 0, wellAt_ = 0, siftWait_ = 6;
    Spot branch_{0, 0};  // one of the trees nearby
    std::vector<Other> others_;
    std::vector<Engine> cats_;
    struct Known { bool down, airborne, here; double airTime; };
    std::map<int, Known> known_;
    double pastX_ = 0;
    int begun_ = -1, notesLeft_ = 0, step_ = 0, lastFar_ = -1;
    uint32_t seed_ = 23;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static double rise(double v, double from, double to) {
        const double t = std::max(0.0, std::min(1.0, (v - from) / (to - from)));
        return t * t * (3 - 2 * t);
    }
    static double near(double off, double carries) { const double t = std::max(0.0, 1 - off / carries); return t * t; }
    double hush() const { return 1 - 0.6 * day_.snowfall; }
    double panOf(const Vec3& to) const {
        const double off = std::max(1.0, std::hypot(to.x, to.y));
        return 0.8 * (to.y * way_.x - to.x * way_.y) / off;
    }
    static size_t bin(double x) { return size_t(std::max(0.0, x + 80) / reach); }

    // The lie of the land: against what is 80 m off, against what is a step away, and how soft it is.
    void lie(double x, double y) {
        double wide = 0, close = 0;
        for (int i = 0; i < 8; ++i) {
            const double c = std::cos(i * 0.785398), s = std::sin(i * 0.785398);
            wide += course.hill(x + 80 * c, y + 80 * s) / 8;
            close += course.hill(x + 2 * c, y + 2 * s) / 8;
        }
        const double here = course.hill(x, y);
        openAt_ = course.mountain ? rise(here - wide, 0.5, 4.5) - rise(wide - here, 1, 6) : 0;  // the banks beside the other runs are only there to look at
        wellAt_ = rise(close - here, 0.12, 0.6);
        softAt_ = rise(course.snowAt(x, y).depth, 0.08, 0.4);
    }

    double treesAround(double x, double y) {
        double sum = 0;
        int beside = 0;
        const auto add = [&](double tx, double ty) {
            const double off = std::hypot(tx - x, ty - y);
            sum += std::max(0.0, 1 - off / reach);
            if (off < 14 && random() * ++beside < 1) branch_ = {tx, ty};
        };
        if (const Mountain* m = course.mountain) {
            for (int i = Mountain::treeSquare(x - reach); i <= Mountain::treeSquare(x + reach); ++i)
                for (int j = Mountain::treeSquare(y - reach); j <= Mountain::treeSquare(y + reach); ++j)
                    for (const Tree& t : m->treesIn(i, j)) add(double(t.x), double(t.y));
        } else {
            for (size_t b = bin(x - reach); b <= bin(x + reach) && b < trees_.size(); ++b) for (const Spot& t : trees_[b]) add(t.x, t.y);
        }
        return rise(sum, 0.5, 6);
    }

    void say(Voice what, double loud, double pan, double pitch = 1) {
        if (loud > 0.01 && heard.size() < 16) heard.push_back({what, loud, pan, pitch});
    }

    // Each chair on its way up rattles over the wheels of the tower it passes.
    void passTowers(const Vec3& from, double liftSeconds) {
        const double gone = liftSeconds - liftWas_;
        if (gone <= 0 || gone > 0.2) return;
        const board::Lift& lift = nearestLift(from);
        const board::Lift::Tower* tower = nullptr;
        for (const board::Lift::Tower& t : lift.towers) if (!tower || std::hypot(t.x - from.x, t.y - from.y) < std::hypot(tower->x - from.x, tower->y - from.y)) tower = &t;
        const Vec3 to{tower->x - from.x, tower->y - from.y, 0};
        const double loud = near(std::hypot(to.x, to.y), 130) * 1.4 * hush() * room_;
        if (loud < 0.02) return;
        const double at = lift.boards(0) + board::Lift::apart * 3.14159265 / 2 + lift.upOf(tower->x, tower->y);  // along the loop, on the way up
        for (int i = 0; i < lift.chairs; ++i) {
            const double a = lift.alongAt(i, liftWas_) - at, b = lift.alongAt(i, liftSeconds) - at;
            if (a < 0 && b >= 0 && b - a < 3) say(Clack, std::min(1.0, loud), panOf(to), random(0.93, 1.07));
        }
    }
    const board::Lift& nearestLift(const Vec3& from) const {
        const std::vector<board::Lift>& all = course.lifts();
        const auto off = [&](const board::Lift& l) { const double up = std::max(0.0, std::min(l.length, l.upOf(from.x, from.y))); return std::hypot(l.xAt(up, 0) - from.x, l.yAt(up, 0) - from.y); };
        return *std::min_element(all.begin(), all.end(), [&](const board::Lift& a, const board::Lift& b) { return off(a) < off(b); });
    }

    // A little snow slides off a branch close by, now and then, for somebody quiet enough to hear it.
    void sift(const State& s, double dt) {
        siftWait_ -= dt * woods;
        if (siftWait_ > 0 || woods < 0.3 || calm_ < 1 || length(s.vel) > 6) return;
        siftWait_ = tune.siftEvery * random(0.5, 1.6);
        const Vec3 to{branch_.x - s.pos.x, branch_.y - s.pos.y, 0};
        say(Sift, near(std::hypot(to.x, to.y), 24) * random(0.6, 1) * room_, panOf(to), random(0.85, 1.15));
    }

    // Other riders: the sound of their boards, their landings and their falls.
    void pass(const State& s, bool menu, double dt) {
        struct Near { const Other* who; double loud, off; };
        std::vector<Near> all;
        for (auto& k : known_) k.second.here = false;
        for (const Other& o : others_) {
            const Vec3 to = o.pos - s.pos;
            const double off = length(to), speed = length(o.vel), quiet = (1 - 0.4 * woods) * (1 - 0.6 * muffled) * hush() * room_;
            const auto seen = known_.find(o.id);
            Known now{o.down, o.airborne, true, o.airborne ? dt : 0};
            if (seen != known_.end()) {
                const Known& was = seen->second;
                if (o.airborne) now.airTime = was.airTime + dt;
                if (!menu && o.down && !was.down) say(Tumbled, near(off, 1.4 * tune.carries) * std::min(1.0, 0.4 + speed / 14) * quiet, panOf(to), random(0.92, 1.08));
                else if (!menu && !o.down && !o.airborne && was.airborne && was.airTime > 0.35) say(Thumped, near(off, tune.carries) * std::min(1.0, 0.3 + was.airTime / 2) * quiet, panOf(to), random(0.92, 1.08));
            }
            known_[o.id] = now;
            const double loud = menu || o.airborne ? 0 : near(off, tune.carries) * rise(speed, 0.5, 9) * (0.4 + 0.6 * std::min(1.0, o.skid)) * quiet;
            if (off < tune.carries) all.push_back({&o, loud, off});
        }
        for (auto k = known_.begin(); k != known_.end();) k = k->second.here ? std::next(k) : known_.erase(k);
        std::sort(all.begin(), all.end(), [](const Near& a, const Near& b) { return a.off < b.off; });
        if (all.size() > size_t(passers)) all.resize(size_t(passers));
        double sum = 0;
        for (const Near& n : all) sum += n.loud;
        if (sum > 0.8) for (Near& n : all) n.loud *= 0.8 / sum;  // a pack of riders is no louder than one close by
        // Whoever has a loop keeps it while they are among the nearest. It fades before somebody else gets it.
        const auto has = [&](int id) { return std::any_of(std::begin(passing), std::end(passing), [&](const Passing& p) { return p.id == id; }); };
        for (Passing& p : passing) {
            const auto of = [&] { return std::find_if(all.begin(), all.end(), [&](const Near& n) { return n.who->id == p.id; }); };
            auto mine = of();
            if (mine == all.end() && p.loud < 0.004) {
                p = {};
                for (const Near& n : all) if (!has(n.who->id)) { p.id = n.who->id; break; }
                mine = of();
            }
            const bool there = mine != all.end();
            p.loud += ((there ? mine->loud : 0) - p.loud) * (1 - std::exp(-dt / 0.12));
            if (!there) continue;
            p.pan = panOf(mine->who->pos - s.pos) * rise(mine->off, 0.5, 4);
            p.pitch = 0.8 + 0.35 * rise(length(mine->who->vel), 1, 16);
            p.cutoff = std::min(cutoff, clear * std::pow(0.12, mine->off / tune.carries));  // the high part of a sound does not carry
        }
    }

    // Low sounds go far, round trees and over banks, and lose what top they have on the way.
    void drone(const State& s, bool menu, double dt) {
        double sum = 0, side = 0, rushing = 0, close = 0, closeSide = 0;
        for (const Engine& c : cats_) {
            const Vec3 to = c.pos - s.pos;
            const double off = std::max(1.0, length(to)), loud = c.there * rise(tune.engineCarries - off, 0, 0.6 * tune.engineCarries) / (1 + off / 110), near = c.there * Ambience::near(off, 60);
            const double pan = panOf(to) * rise(off, 1, 12);
            sum += loud * loud; side += loud * loud * pan; rushing += loud * loud * dot(s.vel, to) / off;
            close += near * near; closeSide += near * near * pan;
        }
        const double quiet = menu ? 0 : (1 - 0.35 * woods) * (1 - 0.6 * muffled) * (1 - 0.8 * space.inside) * hush() * room_, soon = 1 - std::exp(-dt / 0.15), slow = 1 - std::exp(-dt / 0.4);
        engines.loud += (std::min(1.0, std::sqrt(sum)) * quiet - engines.loud) * soon;
        treads.loud += (std::min(1.0, std::sqrt(close)) * quiet - treads.loud) * soon;
        if (sum > 1e-9) {
            engines.pan += (side / sum - engines.pan) * slow;
            engines.pitch += (1 + rushing / sum / 343 - engines.pitch) * slow;  // higher on the way to them, lower on the way away
            engines.cutoff = std::min(cutoff, std::max(220.0, 5000 * std::sqrt(sum)));
        }
        if (close > 1e-9) treads.pan += (closeSide / close - treads.pan) * slow;
        treads.pitch = engines.pitch;
        treads.cutoff = cutoff;
    }

    // Now and then something from across the valley or deeper in the woods, whichever suits the place.
    void farOff(double high, double dt) {
        if ((farWait_ -= dt) > 0 || calm_ < 1.5) return;
        farWait_ = tune.farEvery * random(0.5, 1.6);
        const bool evening = day_.elevation < 12, snowing = day_.snowfall > 0.5;
        const bool fits[] = {high > 0.15 && !snowing, woods > 0.3, woods > 0.15 && !evening && !snowing, evening && high < 0.8};
        int found = -1, n = 0;
        for (int i = 0; i < 4; ++i) if (fits[i] && i != lastFar_ && random() * ++n < 1) found = i;
        lastFar_ = found;
        if (found < 0) return;
        say(Voice(found), random(0.5, 1) * hush() * room_ * (1 - 0.8 * space.inside) * (1 - 0.6 * muffled), random(-0.8, 0.8), found == Bell ? 1 : random(0.92, 1.08));
    }

    // A few plucked notes and then a long rest. The scale goes with the light.
    void play(double dt) {
        phraseWait_ -= dt;
        noteWait_ -= dt;
        if (music <= 0) { notesLeft_ = 0; phraseWait_ = std::max(phraseWait_, 2.0); return; }
        if (calm_ < 1.2) {  // the player needs their ears; a phrase that was cut off is not taken up again
            notesLeft_ = 0;
            phraseWait_ = std::max(phraseWait_, 5.0);
            return;
        }
        if (notesLeft_ == 0) {
            if (phraseWait_ > 0) return;
            notesLeft_ = 3 + int(random(0, 3.99));
            step_ = int(random(2, 7.99));
            noteWait_ = 0;
            say(Pluck, 0.55 * music, -0.15, pitchOf(-5));  // the root, low, under the first note
        }
        if (noteWait_ > 0) return;
        const bool last = --notesLeft_ == 0;
        if (last) step_ = step_ >= 5 ? 5 : step_ >= 2 ? 3 : 0;  // home, or the fifth
        say(Pluck, music * random(0.55, 0.9), 0.3 * std::sin(clock_), pitchOf(step_));
        noteWait_ = random() < 0.3 ? random(0.45, 0.6) : random(0.9, 1.7);
        const int hop = random() < 0.7 ? 1 : 2;
        step_ = std::max(0, std::min(8, step_ + (random() < 0.55 ? -hop : hop)));
        if (last) phraseWait_ = tune.musicEvery * random(0.6, 1.5);
    }
    // Steps of a five note scale as playback speed. Step 3 of each is a fifth above the root.
    double pitchOf(int step) const {
        static const int bright[] = {0, 2, 4, 7, 9}, dusk[] = {0, 2, 3, 7, 8}, snow[] = {0, 2, 5, 7, 10};
        const int* scale = day_.snowfall > 0.5 ? snow : day_.elevation < 12 ? dusk : bright;
        const int octave = step < 0 ? (step - 4) / 5 : step / 5;
        return std::pow(2.0, octave + scale[step - octave * 5] / 12.0);
    }
};

}  // namespace board
