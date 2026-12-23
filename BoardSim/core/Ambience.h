// Ambience: the mountain heard around the ride, shared by the browser page and Unreal. Wind that
// changes with height and trees, the lift, a few far-off sounds, and a little music for whoever
// wants it. It reads the ride and never changes it. Axes and units as in Courses.h. Standard C++17,
// no engine or audio dependency.
//
// The board's own sounds (SoundFeel.h) are how a player hears an edge going, so everything here
// gives way to them, and at once when one of the two warnings rises.
#pragma once
#include "Scenery.h"
#include "SoundFeel.h"

namespace board {

struct AmbienceTuning {
    double farEvery = 34;       // s between far-off sounds
    double musicEvery = 38;     // s between phrases
    double giveWay = 0.8;       // how much of it goes quiet for a warning
};

class Ambience {
public:
    enum Bed { Breeze, Pines, Lift, BedCount };                       // loops that always run
    enum Voice { Rumble, Creak, Peck, Bell, Clack, Pluck, VoiceCount };  // played once each time
    double level[BedCount] = {};                                      // 0..1
    double liftPan = 0;                                               // -1 left to 1 right; the other beds are all around
    struct Heard { Voice what; double loud, pan, pitch; };
    std::vector<Heard> heard;                                         // since the host last cleared it

    AmbienceTuning tune;
    double music = 0;  // how loud the player wants it, 0 to 1

    // For whoever plays it: how loud each bed and voice is at 1, against the board's sounds.
    static double gain(Bed b) { static const double g[] = {0.42, 0.34, 0.30}; return g[b]; }
    static double gain(Voice v) { static const double g[] = {0.50, 0.40, 0.35, 0.40, 0.35, 0.40}; return g[v]; }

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
        if ((look_ -= dt) <= 0) { look_ = 0.25; around_ = treesAround(s.pos.x, s.pos.y); }
        woods += (around_ - woods) * (1 - std::exp(-dt / 0.7));

        // Give way to the board, quickly, and come back slowly.
        const double warning = menu ? 0 : std::max(board.level[SoundFeel::Slipping], board.level[SoundFeel::Biting]);
        const double busy = menu ? 0 : std::max(board.level[SoundFeel::Hold], board.level[SoundFeel::Scrub]);
        const double room = (1 - tune.giveWay * rise(warning, 0.1, 0.5)) * (1 - 0.3 * busy) * (menu ? 0.6 : 1);
        room_ += (room - room_) * (1 - std::exp(-dt / (room < room_ ? 0.08 : 1.6)));
        // How long the ride has been calm. After a fall the mountain is what is left to hear.
        calm_ = warning > 0.2 || (s.airborne && !menu) ? 0 : calm_ + dt;

        // A low sun is a still hour, and falling snow swallows sound.
        const double air = (0.5 + 0.4 * rise(day_.elevation, 8, 40)) * (1 - 0.4 * day_.snowfall);
        const double high = 1 - rise(s.pos.x / course.length, 0, 1);
        const double gust = 0.5 + 0.5 * std::sin(clock_ * 0.37 + 1.7 * std::sin(clock_ * 0.113)) * std::sin(clock_ * 0.071 + 1);
        double want[BedCount];
        want[Breeze] = air * (0.25 + 0.75 * high) * (0.55 + 0.45 * gust) * (1 - 0.75 * woods);
        want[Pines] = air * woods * (0.3 + 0.7 * gust * gust);
        want[Lift] = 0;
        if (scenery.chairCount() > 0) {
            const std::vector<Placement>& towers = scenery.placements[Scenery::Tower];
            const double along = std::max(0.0, std::max(towers.front().x - s.pos.x, s.pos.x - towers.back().x)), across = Scenery::liftY() - s.pos.y;
            const double off = std::hypot(along, across);
            want[Lift] = near(off, 110) * hush() * (1 - 0.5 * woods);
            liftPan = panOf(Vec3{along, across, 0});
            if (!menu) passTowers(s.pos, liftSeconds);
        }
        liftWas_ = liftSeconds;
        for (int i = 0; i < BedCount; ++i) level[i] += (want[i] * room_ - level[i]) * (1 - std::exp(-dt / 0.06));

        if (!menu) farOff(high, dt);
        play(dt);
    }

    double woods = 0;  // how deep in the trees the rider is, 0 to 1

private:
    static constexpr double reach = 20;  // trees further off than this shelter nobody, m
    const Course& course;
    const Scenery& scenery;
    struct Spot { double x, y; };
    std::vector<std::vector<Spot>> trees_;  // by where they stand down the hill; the mountain keeps its own
    Daylight day_ = daylights[0];
    Vec3 way_{1, 0, 0};
    double clock_ = 0, look_ = 0, around_ = 0, room_ = 1, calm_ = 0, liftWas_ = 0, farWait_ = 0, phraseWait_ = 0, noteWait_ = 0;
    int notesLeft_ = 0, step_ = 0, lastFar_ = -1;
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

    double treesAround(double x, double y) const {
        double sum = 0;
        const auto add = [&](double tx, double ty) { sum += std::max(0.0, 1 - std::hypot(tx - x, ty - y) / reach); };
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
        const Placement* tower = nullptr;
        for (const Placement& t : scenery.placements[Scenery::Tower]) if (!tower || std::fabs(t.x - from.x) < std::fabs(tower->x - from.x)) tower = &t;
        const Vec3 to{tower->x - from.x, tower->y - from.y, 0};
        const double loud = near(std::hypot(to.x, to.y), 130) * 1.4 * hush() * room_;
        if (loud < 0.02) return;
        for (int i = 0; i < scenery.chairCount(); ++i) {
            const Placement chair = scenery.chairAt(i, liftSeconds);
            if (chair.yaw == 0) continue;
            const double a = scenery.chairAt(i, liftWas_).x - tower->x, b = chair.x - tower->x;
            if (a * b <= 0 && a != b && std::fabs(a - b) < 1) say(Clack, std::min(1.0, loud), panOf(to), random(0.93, 1.07));
        }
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
        say(Voice(found), random(0.5, 1) * hush() * room_, random(-0.8, 0.8), found == Bell ? 1 : random(0.92, 1.08));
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
