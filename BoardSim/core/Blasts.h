// Dynamite: charges in the snow that go off ahead of a rider and change the hill for good. Shared by the browser page and
// Unreal. Standard C++17, no engine dependency.
//
// A level lists its charges (Layout.h). This lights their fuses, sets them off and throws the snow about; the hill
// itself, as it is before and after, is in Courses.h. A blast is always well ahead of the rider, so the ground never
// changes under a board, and what it leaves is ordinary ground: nothing in the ride knows what a crater is.
//
// A charge that `hangs` is not dynamite but the hill itself: nothing stands there, the snow only starts to jump, and what it throws up slows
// to a standstill in the air (Stillness.h) until the rider has gone through it.
//
// How a host runs it:
//     blasts.reset(course, together);          at each start from the top, before anything reads the ground
//     blasts.step(course, state, snow, dt);    before each step of the ride
//     course.blown(i)                          says which of the two pieces from Course::chargePiece to show
//     eye = eye + blasts.shake();              once a picture, and the same for the spot it looks at
// Trees that fold (Snaps.h) are stepped along with it, blasts or none, and a host draws them from blasts.snaps.bent.
// Life.h draws the charges and what flies about, and says when to play the bang.
#pragma once
#include "Snaps.h"
#include "Snow.h"

namespace board {

struct BlastTuning {
    double lead = 1.9;            // s ahead of the rider that a charge goes off,
    double least = 16, most = 36; // but never nearer or further than this, m
    double wallLead = 2.7, wallLeast = 26, wallMost = 46;  // the same for one that opens the way, whose smoke has to clear
    double hangLead = 2.5, hangLeast = 22, hangMost = 46;  // and for one whose snow hangs, to be seen flying and stopping
    double fliesFor = 0.34, stopsIn = 0.5;  // s that such snow flies as any would, and then takes to stop
    double hangsOn = 0.7, letsGo = 1.6;     // s after the rider has gone by that it hangs yet, and then takes to fall as any would
    double hangsMost = 14;        // s in all, for somebody who stops to look
    double lidLead = 76, lidLeast = 46, lidFuse = 46;  // m ahead of the player, or of whoever is first, that the way into a cavern falls in, and that it takes to break up before that
    double fuse = 2.2;            // s that a fuse can be seen burning before that
    double splashes = 14;         // m/s, about how fast the jets of snow that hangs set off
    double throwUp = 13;          // m/s, the fastest snow goes up
    double rush = 0.022;          // and by an avalanche right behind the rider, m
    double quake = 0.11;          // how far the view is thrown about by one 16 m away, m
};

class Blasts {
public:
    BlastTuning tune;
    // A block of snow in the air. It bursts where it lands.
    struct Block { Vec3 pos, vel; double radius = 0, turn = 0, spin = 0; int look = 1; bool hung = false; };
    std::vector<Block> blocks;
    // A ball of smoke. It swells at once and is gone before anybody rides into it.
    struct Puff {
        Vec3 pos, vel;
        double radius = 0, age = 0, lasts = 1;
        int look = 1;
        bool hangs = false;
        double size() const { const double t = age / lasts, in = 1 - std::pow(1 - std::min(1.0, t / 0.35), 3), out = std::max(0.0, (t - 0.45) / 0.55); return radius * in * (1 - out * out); }
    };
    std::vector<Puff> puffs;
    // What lies about round each charge once it has gone off, only to be looked at: snow blocks on the rim, black lumps in the middle.
    struct Lump { Vec3 pos; double radius = 0; bool black = false; int look = 1; };
    const std::vector<Lump>& litter(size_t i) const { static const std::vector<Lump> none; return i < litter_.size() ? litter_[i] : none; }
    Snaps snaps;          // trees that fold, stepped along with the rest
    double bang = 0;      // loudness of one that is heard now, 0 to 1, until somebody takes it
    double thump = 0;     // the push of it through the ground, 0 to 1, dying away: for a controller's rumble
    double burning(size_t i) const { return i < fuse_.size() ? fuse_[i] : 0; }  // 0 unlit, up to 1 as it goes off

    // `spent`: everything has gone off already. Friends get it so, because then they all ride the same ground.
    void reset(Course& course, bool spent = false) {
        course.rearm();
        snaps.reset(course, spent);
        fuse_.assign(course.charges().size(), 0);
        going_.clear();
        hung_.clear();
        blocks.clear();
        puffs.clear();
        bang = thump = slides_ = 0;
        seed_ = 5;
        litter_.assign(fuse_.size(), {});
        if (spent) for (size_t i = 0; i < fuse_.size(); ++i) { course.blow(i); strew(course, i); }
    }

    void step(Course& course, const State& s, Snow& snow, double dt) {
        snaps.step(course, s, snow, dt);
        thump = std::max(thump, snaps.thump);
        snaps.thump = 0;
        const auto& all = course.charges();
        clock_ += dt;
        slides_ = course.slide.felt(s.pos.x);
        if (all.empty()) { thump *= std::exp(-dt / 0.22); return; }
        fuse_.resize(all.size(), 0);
        thump *= std::exp(-dt / 0.22);
        const double speed = std::hypot(s.vel.x, s.vel.y);
        for (size_t i = 0; i < all.size(); ++i) {
            const Charge& c = all[i];
            if (course.blown(i)) continue;
            const bool wall = c.through > 0;
            const double off = c.lid > 0 ? std::min(c.x - s.pos.x, c.x - course.ahead + tune.lidLead - tune.lidLeast) : c.x - s.pos.x, at = c.lid > 0 ? tune.lidLead : c.hangs ? std::min(tune.hangMost, std::max(tune.hangLeast, speed * tune.hangLead))
                : std::min(wall ? tune.wallMost : tune.most, std::max(wall ? tune.wallLeast : tune.least, speed * (wall ? tune.wallLead : tune.lead)));
            if (off < at) { blow(course, i, s); continue; }
            const double long_ = c.lid > 0 ? tune.lidFuse : std::max(8.0, speed * tune.fuse);
            fuse_[i] = std::max(fuse_[i], std::min(0.99, 1 - (off - at) / long_));
            if (c.hangs) {  // the snow jumps, more and more of it
                if (random() < 260 * fuse_[i] * fuse_[i] * dt) {
                    const double turn = random(0, 6.2832), out = c.radius * std::sqrt(random()), x = c.x + out * std::cos(turn), y = c.y + c.across * out * std::sin(turn);
                    snow.crumb({x, y, course.bare(x, y) + 0.03}, {0, 0, random(0.6, 2.6) * fuse_[i]}, random(0.2e-4, 5e-4));
                }
            } else if (c.lid > 0) {  // it sifts away through the holes
                if (random() < 90 * fuse_[i] * dt) {
                    const Vec3 from = onLid(course, c, random(), random());
                    snow.crumb(from + Vec3{0, 0, 0.05}, {random(-0.4, 0.4), random(-0.4, 0.4), random(0.3, 1.6)}, random(0.4e-4, 6e-4));
                }
            } else if (fuse_[i] > 0 && random() < 45 * dt) {
                const Vec3 tip = tipOf(course, i);
                snow.crumb(tip, {random(-1.2, 1.2), random(-1.2, 1.2), random(0.5, 2.5)}, random(0.4e-6, 3e-6));
            }
        }
        hang(s, snow, dt);
        for (size_t i = 0; i < going_.size();) {
            Going& g = going_[i];
            const double before = g.age;
            g.age += dt;
            if (!g.lid) erupt(g, before, snow);
            if (before < g.late && g.age >= g.late) { bang = std::max(bang, g.loud); thump = std::max(thump, g.loud); }
            if (g.age > 1) going_.erase(going_.begin() + long(i)); else ++i;
        }
        for (size_t i = 0; i < puffs.size();) {
            Puff& p = puffs[i];
            const double t = dt * snow.still.pace(p.pos, true);
            p.age += t + (p.hangs ? dt * snow.still.stirred(p.pos) : 0);  // ridden through, it is blown away
            p.vel = p.vel * std::exp(-3.2 * t) + Vec3{0, 0, 0.8 * t};
            p.pos = p.pos + p.vel * t;
            if (p.age < p.lasts) { ++i; continue; }
            puffs[i] = puffs.back();
            puffs.pop_back();
        }
        for (size_t i = 0; i < blocks.size();) {
            Block& b = blocks[i];
            const double pace = snow.still.pace(b.pos, true), t = dt * pace;
            b.hung |= pace < 0.02;
            if (const double by = b.hung ? snow.still.stirred(b.pos) : 0; by > 0) {
                const Vec3 out = b.pos - snow.still.mover;
                b.vel = b.vel + (s.vel * 0.4 + out * (2 / std::max(0.2, length(out))) - b.vel) * (by * (1 - std::exp(-dt / 0.08)));
            }
            b.vel = b.vel * std::exp(-0.15 * t) + Vec3{0, 0, -9.81 * t};
            b.pos = b.pos + b.vel * t;
            b.turn += b.spin * t;
            const double ground = course.bare(b.pos.x, b.pos.y);
            if (b.pos.z - 0.4 * b.radius > ground) { ++i; continue; }
            snow.land({b.pos.x, b.pos.y, ground}, b.radius * 0.6, b.vel, 0.6 * b.radius * b.radius * b.radius, course);
            blocks[i] = blocks.back();
            blocks.pop_back();
        }
    }

    // Where the fuse burns: down the cord, from its end to the sticks.
    Vec3 tipOf(const Course& course, size_t i) const {
        const double left = 1 - fuse_[i];
        return footOf(course, i) + Vec3{-0.12 - 0.35 * left, 0.10 * std::sin(4 * left), 0.62 + 0.25 * left};
    }
    static Vec3 footOf(const Course& course, size_t i) {
        const Charge& c = course.charges()[i];
        const double x = c.through > 0 ? c.x - 2 : c.x;  // at the foot of its wall
        return {x, c.y, course.bare(x, c.y)};
    }
    // A spot on the snow over the way into a cavern: `along` and `aside` from 0 to 1.
    static Vec3 onLid(const Course& course, const Charge& c, double along, double aside) {
        const double x = c.x - 0.72 * c.lid + 1.6 * c.lid * along, y = course.trackCentre(x) + (2 * aside - 1) * (course.trackHalf(x) + 0.8);
        return {x, y, course.bare(x, y) + course.sunk(x, y)};  // where the snow was, once it has gone
    }
    Vec3 shake() const {
        const double k = tune.quake * thump * thump + tune.rush * slides_ * slides_;
        return {k * std::sin(71 * clock_), k * std::sin(83 * clock_ + 1), 1.3 * k * std::sin(97 * clock_ + 2)};
    }

private:
    struct Going { Vec3 at; double size = 1, age = 0, late = 0, loud = 0; bool wall = false, hangs = false, lid = false; };
    std::vector<Going> going_;
    struct Hung { Vec3 at; double size, age = 0, by = -1; };  // by: s since the rider went by, or below 0
    std::vector<Hung> hung_;
    std::vector<double> fuse_;
    std::vector<std::vector<Lump>> litter_;
    double clock_ = 0, slides_ = 0;
    uint32_t seed_ = 5;
    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }

    // The snow over each charge that hangs: how still it is by now.
    void hang(const State& s, Snow& snow, double dt) {
        auto& spots = snow.still.of[Stillness::Blasting];
        spots.clear();
        for (size_t i = 0; i < hung_.size();) {
            Hung& h = hung_[i];
            h.age += dt;
            if (h.by >= 0 || s.pos.x > h.at.x + 4 * h.size || h.age > tune.hangsMost) h.by = std::max(0.0, h.by) + dt;
            const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
            const double strength = ease((h.age - tune.fliesFor) / tune.stopsIn) * (1 - ease((h.by - tune.hangsOn) / tune.letsGo));
            if (h.by > tune.hangsOn + tune.letsGo) { hung_[i] = hung_.back(); hung_.pop_back(); continue; }
            spots.push_back({h.at + Vec3{0, 0, 2}, 10 * h.size, 15 * h.size, strength, true});
            ++i;
        }
    }

    void blow(Course& course, size_t i, const State& s) {
        const Charge& c = course.charges()[i];
        Going g;
        g.at = footOf(course, i);
        g.wall = c.through > 0;
        g.size = g.wall ? 1.35 : c.radius / 4.4;
        const double away = length(g.at - s.pos);
        g.late = away / 343;
        g.loud = std::min(1.0, 18 / std::max(10.0, away));
        course.blow(i);
        fuse_[i] = 1;
        g.hangs = c.hangs;
        g.lid = c.lid > 0;
        if (g.lid) { g.loud = std::min(1.0, 45 / std::max(10.0, away)); going_.push_back(g); strew(course, i); cave(course, c); return; }
        going_.push_back(g);
        if (c.hangs) hung_.push_back({g.at, g.size});
        strew(course, i);
        if (c.hangs) { splash(g, course); return; }
        for (int k = 0; k < (g.wall ? 30 : 20); ++k) {  // a column, and a skirt that runs out along the snow
            const bool skirt = k % 5 > 2;
            const double turn = random(0, 6.2832), high = skirt ? 0.1 : random(0.2, 1), out = skirt ? random(7, 13) : random(0, 5) * high;
            Puff p;
            p.pos = g.at + Vec3{0, g.wall ? random(-4, 4) : 0, g.wall ? random(0.5, 7) : 0.3};
            p.vel = {std::cos(turn) * out, std::sin(turn) * out, skirt ? 0.6 : 19 * high * std::sqrt(g.size)};
            p.radius = (skirt ? random(0.4, 0.8) : random(0.7, 1.5)) * g.size;
            p.lasts = random(0.8, g.wall ? 1.9 : 1.45);
            p.look = 1 + int(random(0, 90));
            puffs.push_back(p);
        }
        for (int k = 0; k < (g.wall ? 26 : 14); ++k) {
            const double turn = random(0, 6.2832), out = random(1.5, 6.5);
            Block b;
            b.pos = g.at + Vec3{0, 0, random(0.2, g.wall ? 5.0 : 0.8)};
            b.vel = {std::cos(turn) * out - (g.wall ? 3 : 0), std::sin(turn) * out, random(0.45, 1.0) * tune.throwUp * std::sqrt(g.size)};
            b.radius = random(0.10, 0.34) * g.size;
            b.spin = random(-9, 9);
            b.look = 1 + int(random(0, 90));
            blocks.push_back(b);
        }
    }

    // The snow over a cavern goes down in slabs, the lowest first, and a cloud comes up out of the hole.
    void cave(const Course& course, const Charge& c) {
        for (int k = 0; k < 90; ++k) {
            const double along = random();
            Block b;
            b.pos = onLid(course, c, along, random()) - Vec3{0, 0, 0.3};
            b.vel = {random(-0.6, 0.6), random(-0.6, 0.6), 2.4 * (1 - along) + random(0, 0.8)};
            b.radius = 0.25 + 0.75 * random() * random();
            b.spin = random(-3, 3);
            b.look = 1 + int(random(0, 90));
            blocks.push_back(b);
        }
        for (int k = 0; k < 34; ++k) {
            Puff p;
            p.pos = onLid(course, c, random(), random()) - Vec3{0, 0, random(1, 4)};
            p.vel = {random(-2, 2), random(-2, 2), random(3, 10)};
            p.radius = random(0.8, 2.0);
            p.lasts = random(1.5, 3.2);
            p.look = 1 + int(random(0, 90));
            puffs.push_back(p);
        }
    }

    // What hangs has to be a shape worth looking at once it has stopped: a crown of snow, torn into jets that lean out all round.
    static constexpr int jets = 11;
    Vec3 jet(const Going& g, int k) const {
        const auto luck = [&](int what) { return sameChance(int(g.at.x * 10) + k, what); };
        const double turn = 6.2832 * (k + 0.7 * luck(41)) / jets, lean = k == 0 ? 0.08 : 0.42 + 0.5 * luck(42);
        return Vec3{std::sin(lean) * std::cos(turn), std::sin(lean) * std::sin(turn), std::cos(lean)} * ((0.75 + 0.5 * luck(43)) * tune.splashes * std::sqrt(g.size));
    }
    Vec3 inJet(const Going& g, int k, double share, double wide) {
        const Vec3 v = jet(g, k) * share;
        return v + Vec3{random(-1, 1), random(-1, 1), random(-1, 1)} * (wide * length(v));
    }
    void splash(const Going& g, const Course& course) {
        for (int k = 0; k < jets * 4; ++k) {
            Block b;
            b.pos = g.at + Vec3{random(-1, 1), random(-1, 1), 0.2} * g.size;
            const double share = 0.25 + 0.85 * std::sqrt(random());
            b.vel = inJet(g, k % jets, share, 0.10);
            b.radius = (0.30 - 0.20 * share) * random(0.5, 1.3) * g.size;  // the small ones go furthest
            b.spin = random(-9, 9);
            b.look = 1 + int(random(0, 90));
            blocks.push_back(b);
        }
        for (int k = 0; k < 16; ++k) {  // low smoke round its foot
            const double turn = random(0, 6.2832), x = g.at.x + 1.5 * g.size * std::cos(turn), y = g.at.y + 1.5 * g.size * std::sin(turn);
            Puff p;
            p.pos = {x, y, course.bare(x, y) + 0.1};
            p.vel = {std::cos(turn) * random(4, 9), std::sin(turn) * random(4, 9), random(0.3, 1.5)};
            p.radius = random(0.2, 0.55) * g.size;
            p.lasts = random(1.4, 2.4);  // so that it hangs at its fullest
            p.look = 1 + int(random(0, 90));
            p.hangs = true;
            puffs.push_back(p);
        }
    }

    // Off a course of its own numbers, so that it lies the same however the ride went.
    void strew(const Course& course, size_t i) {
        const Charge& c = course.charges()[i];
        const bool wall = c.through > 0;
        const auto chance = [&](int k, int what) { return sameChance(int(i) * 100 + k, what); };
        litter_[i].clear();
        if (c.lid > 0) {  // what fell in lies along both sides of the way down, clear of where people ride
            for (int k = 0; k < 40; ++k) {
                Lump l;
                l.look = 1 + int(90 * chance(k, 1));
                l.radius = 0.15 + 0.5 * chance(k, 5) * chance(k, 6);
                const double x = c.x - 6 + 34 * chance(k, 2), y = course.trackCentre(x) + (k % 2 ? 1 : -1) * (course.trackHalf(x) + 0.2 + 1.1 * chance(k, 3));
                l.pos = {x, y, course.bare(x, y) + 0.25 * l.radius};
                litter_[i].push_back(l);
            }
            return;
        }
        for (int k = 0; k < (wall ? 26 : 34); ++k) {
            Lump l;
            l.look = 1 + int(90 * chance(k, 1));
            double x, y;
            if (wall) {  // heaps on both sides of the way in
                x = c.x - 6 + 6.5 * chance(k, 2);
                y = c.y + (k % 2 ? 1 : -1) * (c.radius + 0.8 + 3.5 * chance(k, 3) * chance(k, 4));
                l.radius = 0.15 + 0.5 * chance(k, 5) * chance(k, 6);
            } else {
                l.black = !c.hangs && k % 3 == 0;
                const double turn = 6.2832 * chance(k, 2), out = c.radius * (l.black ? 0.75 * chance(k, 3) : 0.95 + 0.8 * chance(k, 3));
                x = c.x + out * std::cos(turn);
                y = c.y + out * std::sin(turn);
                l.radius = l.black ? 0.05 + 0.07 * chance(k, 5) : 0.07 + 0.20 * chance(k, 5) * chance(k, 6);
            }
            l.pos = {x, y, course.bare(x, y) + 0.25 * l.radius};
            litter_[i].push_back(l);
        }
    }

    // The snow comes up in one push, a tight column first and then wider and slower.
    void erupt(const Going& g, double before, Snow& snow) {
        constexpr double lasts = 0.30;
        const double wide = g.wall ? 3.6 : 0.5;
        const auto due = [&](double all) { return int(all * std::min(1.0, g.age / lasts)) - int(all * std::min(1.0, before / lasts)); };
        const double t = std::min(1.0, before / lasts), fast = tune.throwUp * std::sqrt(g.size) * (1 - 0.55 * t);
        if (g.hangs) {
            for (int k = due(430 * g.size); k > 0; --k) {
                const double share = 0.12 + 0.98 * std::sqrt(random());
                const Vec3 from = g.at + Vec3{random(-1, 1), random(-1, 1), 0.2} * g.size, v = inJet(g, int(random(0, jets)), share, 0.09);
                if (k % 4) snow.crumb(from, v, g.size * (random() < 0.3 ? random(2e-3, 9e-3) : random(1e-4, 2e-3)), true);
                else snow.sift(from, v * 2.6, g.size * random(2e-3, 10e-3), true);  // the air stops it sooner
            }
            return;
        }
        for (int k = due(130 * g.size); k > 0; --k) {  // clumps, that fall back
            const double turn = random(0, 6.2832), out = random(0.05, 0.25 + 0.5 * t) * fast, up = random(0.5, 1.0) * fast;
            snow.crumb(g.at + Vec3{std::cos(turn) * wide * random(), std::sin(turn) * wide * random(), random(0.1, g.wall ? 4.5 : 0.5)}, Vec3{std::cos(turn) * out - (g.wall ? 2.5 : 0), std::sin(turn) * out, up}, g.size * (random() < 0.2 ? random(2e-3, 9e-3) : random(1e-4, 1.6e-3)));
        }
        for (int k = due(80 * g.size); k > 0; --k) {  // powder and smoke, that hang
            const double turn = random(0, 6.2832), high = random(), out = (0.3 + 0.9 * high) * random(1.5, 7) * (0.6 + t);
            snow.sift(g.at + Vec3{std::cos(turn) * (wide + 1.2 * high) * random(), std::sin(turn) * (wide + 1.2 * high) * random(), 0.3 + high * (g.wall ? 7 : 4.2) * g.size}, Vec3{std::cos(turn) * out, std::sin(turn) * out, random(5, 22)}, g.size * random(2e-3, 14e-3));
        }
    }
};

}  // namespace board
