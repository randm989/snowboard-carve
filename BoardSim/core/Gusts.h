// Gusts: wind that crosses the hill in patches of its own, shared by the browser page and Unreal. A gust
// gathers over open snow, lifts loose powder into a glittering haze and carries it along the ground. Every
// tree it meets takes some of its strength, so it dies at the edge of a wood, and hardly starts inside one:
// nothing here knows what a groomed run is. It never pushes the rider. Units and axes as in Courses.h.
// Standard C++17.
#pragma once
#include "Snow.h"
#include <algorithm>
#include <array>

namespace board {

struct GustTuning {
    double every = 13;       // s between places where one tries to start
    int most = 2;            // at once
    double gather = 0.45;    // strength won over open snow, 1/s
    double tree = 0.65;      // share of its strength that a full-grown tree takes from the wind that meets it
    double wood = 0.5;       // and that it loses among trees, 1/s
    double slow = 4.5, fast = 7.5;  // m/s, and as much more at full strength
};

class Gusts {
public:
    static constexpr int lanes = 9;     // a gust is a row of these, side by side, so a tree shelters what is behind it
    static constexpr int mostHaze = 480;
    static constexpr int shakes = 8;    // trees that sway at a time
    GustTuning tune;

    struct Gust {
        Vec3 at, way;                   // the middle of its front, and where it blows
        double half = 7, life = 8, peak = 1, age = 0;
        std::array<double, lanes> power{};
        double strongest() const { return *std::max_element(power.begin(), power.end()); }
        double mean() const { double v = 0; for (double p : power) v += p; return v / lanes; }
        double kept = 0, look = 0;      // the share of it that the trees round here keep off, and s until it is worked out again
        double born = 0, run = 0;       // how strong it has been at most, and how far it has come, m
        std::array<double, lanes> due{};
    };
    std::vector<Gust> gusts;
    // Powder in the air, for whoever paints Snow::grains. Its volume is below 0: that is what tells it from
    // clumps, and as big a number as it is wide, in metres. Its age goes from 0 to 1.
    std::vector<Grain> haze;
    // Trees it has hit: where they stand, and how far they are pushed, m for each square metre of height: a point
    // h above the foot moves by lean * h * h.
    struct Shaken { double x = 0, y = 0, leanX = 0, leanY = 0; };
    std::array<Shaken, shakes> shaken{};
    int started = 0;                    // for tests: how many ever grew to something

    void clear() { gusts.clear(); haze.clear(); floats_.clear(); shaken = {}; swings_ = {}; wait_ = random(2, 6); }
    void now() { wait_ = 0; sure_ = true; }

    // Once a frame. shelter(x, y) is the share of the wind that trees round a spot keep off, 0 to 1.
    // trees(x, y, within, use) calls use(t) for each tree, with its x, y, tall and wide. hit(t, power, way)
    // is told of each one that a gust reaches.
    template <class Shelter, class Trees, class Hit>
    void update(const Course& course, const Vec3& rider, const Vec3& way, double dt, Shelter shelter, Trees trees, Hit hit) {
        clock_ += dt;
        if ((wait_ -= dt) <= 0) {
            wait_ = tune.every * random(0.6, 1.4);
            if (int(gusts.size()) < tune.most) start(course, rider, way, shelter);
        }
        for (size_t i = 0; i < gusts.size();) {
            blow(gusts[i], course, dt, shelter, trees, hit);
            const Gust& g = gusts[i];
            if (g.strongest() > 0.05 && std::hypot(g.at.x - rider.x, g.at.y - rider.y) < 130) { ++i; continue; }
            gusts[i] = gusts.back();
            gusts.pop_back();
        }
        drift(course, dt);
        sway(dt);
    }

    // The wind of the gusts at a spot, m/s.
    Vec3 wind(double x, double y) const {
        Vec3 all;
        for (const Gust& g : gusts) {
            const double dx = x - g.at.x, dy = y - g.at.y, behind = -(dx * g.way.x + dy * g.way.y), across = (dy * g.way.x - dx * g.way.y) / g.half;
            if (behind < -1.5 || behind > length_ || std::fabs(across) > 1.1) continue;
            const double at = clamp((across + 1) / 2 * (lanes - 1), 0, lanes - 1);
            const int i = std::min(lanes - 2, int(at));
            const double power = g.power[size_t(i)] + (g.power[size_t(i + 1)] - g.power[size_t(i)]) * (at - i);
            const double envelope = ease((behind + 1.5) / 2.5) * (1 - ease((behind - 0.4 * length_) / (0.6 * length_))) * (1 - ease((std::fabs(across) - 0.75) / 0.35));
            all = all + g.way * (power * envelope * (tune.slow + tune.fast * power));
        }
        return all;
    }

private:
    static constexpr double length_ = 13;  // m, from its front to where the air is still again
    struct Float { double high, up, spin; Vec3 vel; };  // beside each haze grain: height over the snow, how fast it rises, and its flight
    struct Swing { double x = 0, y = 0, power = 0, since = 1e9, reach = 0; Vec3 way; };
    std::vector<Float> floats_;
    std::array<Swing, shakes> swings_{};
    double wait_ = 4, clock_ = 0;
    bool sure_ = false;
    uint32_t seed_ = 71, nextId_ = 0;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double ease(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }

    // Somewhere round the way ahead, wood or not. What stands there decides what comes of it.
    template <class Shelter> void start(const Course& course, const Vec3& rider, const Vec3& way, Shelter shelter) {
        Gust g;
        // Down and across the hill, as the drifts of SnowShapes.h lie, with a turn of its own; on some hills from the other side.
        const double turn = (int(course.id) % 2 ? 1 : -1) * (std::atan2(0.835, 0.55) + random(-0.8, 0.4));
        g.way = {std::cos(turn), std::sin(turn), 0};
        g.half = random(5.5, 9);
        g.life = random(9, 15);
        g.peak = random(0.6, 1);
        // It should come past where the rider will be, some way ahead of them.
        const Vec3 meet = rider + way * random(24, 60) + Vec3{-way.y, way.x, 0} * random(-14, 14);
        // Wind gathers where nothing is in its way, so of a few spots it takes the most open one.
        double least = 2;
        for (int i = 0; i < 4; ++i) {
            const Vec3 at = meet - g.way * random(6, 45);
            const double kept = shelter(at.x, at.y);
            if (kept < least) { least = kept; g.at = at; }
        }
        if (g.at.x < 0 || g.at.x > course.length) return;
        for (double& p : g.power) p = 0.12 * random(0.6, 1) * (1 - 0.9 * least);
        if (sure_) { sure_ = false; g.life = 15; g.peak = 1; }
        gusts.push_back(g);
    }

    template <class Shelter, class Trees, class Hit> void blow(Gust& g, const Course& course, double dt, Shelter shelter, Trees trees, Hit hit) {
        g.age += dt;
        const double going = tune.slow + tune.fast * g.mean(), step = going * dt;
        // Trees between where its front was and where it is now. Each takes strength from its own lane and those beside it.
        const Vec3 side{-g.way.y, g.way.x, 0};
        const double wide = 2 * g.half / (lanes - 1);
        trees(g.at.x + g.way.x * step / 2, g.at.y + g.way.y * step / 2, g.half + step + 1, [&](const auto& t) {
            const double dx = t.x - g.at.x, dy = t.y - g.at.y, on = dx * g.way.x + dy * g.way.y, across = dx * side.x + dy * side.y;
            if (on < 0 || on >= step || std::fabs(across) > g.half + t.wide) return;
            const double at = clamp((across + g.half) / wide, 0, lanes - 1), power = g.power[size_t(at + 0.5)];
            const double big = std::min(1.0, t.tall / 7), reach = std::max(0.8, t.wide) / wide;
            for (int i = 0; i < lanes; ++i) {
                const double off = std::max(0.0, std::fabs(i - at) - reach);
                g.power[size_t(i)] *= 1 - tune.tree * big * std::exp(-off * off);
            }
            if (power < 0.12) return;
            shake(t.x, t.y, t.tall, power, g.way);
            burst(t, power, g.way, course);
            hit(t, power, g.way);
        });
        g.at = g.at + g.way * step;
        g.run += step;
        // Open snow feeds it, up to a point, and then it blows itself out.
        if ((g.look -= dt) <= 0) { g.look = 0.3; g.kept = shelter(g.at.x, g.at.y); }
        const std::array<double, lanes> was = g.power;
        for (int i = 0; i < lanes; ++i) {
            const double l = was[size_t(std::max(0, i - 1))], r = was[size_t(std::min(lanes - 1, i + 1))], here = was[size_t(i)];
            const double edge = std::fabs(i - (lanes - 1) / 2.0) / ((lanes - 1) / 2.0), most = g.peak * (1 - 0.55 * edge * edge);
            double p = here + 0.6 * dt * ((l + r) / 2 - here);
            if (g.age > g.life || here < 0.04) p -= 0.38 * dt;  // what a tree has stopped does not start again
            else p += (tune.gather * (1 - g.kept) * (1 - p / most) - tune.wood * g.kept * p) * dt;
            g.power[size_t(i)] = std::max(0.0, p);
        }
        if (g.born < 0.4 && g.strongest() >= 0.4) ++started;
        g.born = std::max(g.born, g.strongest());
        // Loose snow comes up where it blows hardest, just behind the front.
        for (int i = 0; i < lanes; ++i) {
            const double p = g.power[size_t(i)];
            g.due[size_t(i)] += dt * 24 * std::max(0.0, p - 0.12) * p * wide / 1.7;
            while (g.due[size_t(i)] >= 1) {
                g.due[size_t(i)] -= 1;
                const double across = (i - (lanes - 1) / 2.0 + random(-0.6, 0.6)) * wide, back = length_ * 0.55 * random() * random();
                const Vec3 at = g.at + side * across - g.way * back;
                if (course.surfaceAt(at.x, at.y).loose < 0.2) continue;  // ice and rock have nothing to give
                const double veer = random(-0.45, 0.45);  // or all of its marks would lie alike
                puff(at, (g.way * std::cos(veer) + side * std::sin(veer)) * (going * random(0.65, 1.0)), 0.05 + 0.35 * random(), random(0.4, 1.7) * p, random(1.7, 3.4), random(1.7, 3.0), course);
                glint(at + Vec3{random(-1.2, 1.2), random(-1.2, 1.2), 0}, g.way * (going * random(0.6, 1.0)), random(0.1, 1.0), random(0.4, 1.7) * p, course);
            }
        }
    }

    void add(const Vec3& at, const Vec3& vel, double high, double up, double wide, double life, bool shines, const Course& course) {
        if (haze.size() >= size_t(mostHaze)) return;
        Grain h;
        h.pos = {at.x, at.y, course.hill(at.x, at.y) + high};
        h.vel = h.thrown = vel * -1;  // painted from its front backwards, so that it trails
        h.volume = -wide;
        h.id = nextId_ = (nextId_ + (shines == (nextId_ % 2 == 1) ? 2 : 1)) % 4094;  // odd ones are the glints
        haze.push_back(h);
        floats_.push_back({high, up, 1 / life, vel});
    }
    void puff(const Vec3& at, const Vec3& vel, double high, double up, double wide, double life, const Course& course) { add(at, vel, high, up, wide, life, false, course); }
    void glint(const Vec3& at, const Vec3& vel, double high, double up, const Course& course) { add(at, vel, high, up, random(0.05, 0.11), random(0.9, 2.2), true, course); }

    // Where a tree stops it, the haze is thrown up against the branches.
    template <class Tree> void burst(const Tree& t, double power, const Vec3& way, const Course& course) {
        for (int i = 0; i < int(2 + 5 * power); ++i) {
            const double up = random(0.05, 0.7), out = t.wide * (1 - up);
            const Vec3 at{t.x - way.x * out * 0.7 + random(-out, out) * 0.6, t.y - way.y * out * 0.7 + random(-out, out) * 0.6, 0};
            puff(at, way * random(1, 3.5) + Vec3{random(-0.8, 0.8), random(-0.8, 0.8), 0}, t.tall * up, random(-0.3, 0.9), random(0.8, 1.6), random(1.2, 2.4), course);
            glint(at, way * random(1, 4), t.tall * up, random(-0.6, 0.4), course);
        }
    }

    void drift(const Course& course, double dt) {
        const double slower = std::exp(-0.55 * dt), settling = std::exp(-0.7 * dt);
        for (size_t i = 0; i < haze.size();) {
            Grain& h = haze[i];
            Float& f = floats_[i];
            h.age += f.spin * dt;
            if (h.age >= 1) {
                h = haze.back(); f = floats_.back();
                haze.pop_back(); floats_.pop_back();
                continue;
            }
            f.vel = f.vel * slower;
            h.vel = h.thrown = f.vel * -1;
            f.up = f.up * settling - 0.12 * dt;
            f.high = std::max(0.03, f.high + f.up * dt);
            h.pos = h.pos + f.vel * dt;
            h.pos.z = course.hill(h.pos.x, h.pos.y) + f.high;
            ++i;
        }
    }

    void shake(double x, double y, double tall, double power, const Vec3& way) {
        Swing* s = &swings_[0];
        for (Swing& o : swings_) {
            if (o.x == x && o.y == y) { s = &o; break; }
            if (left(o) < left(*s)) s = &o;
        }
        *s = {x, y, power, 0, 0.075 * power / std::max(2.0, tall), way};
    }
    static double left(const Swing& s) { return s.power * std::exp(-0.9 * s.since); }
    void sway(double dt) {
        for (int i = 0; i < shakes; ++i) {
            Swing& s = swings_[size_t(i)];
            s.since += dt;
            const double t = s.since, k = t > 7 ? 0 : (1 - std::exp(-6 * t)) * std::exp(-0.75 * t) * (1 - t / 7), own = std::fmod(s.x * 7.3 + s.y * 3.1, 6.28);
            const double along = s.reach * k * (0.45 + 0.75 * std::cos(5.2 * t) + 0.12 * std::sin(17 * t + own)), across = s.reach * k * 0.35 * std::sin(6.7 * t + own);
            shaken[size_t(i)] = {s.x, s.y, s.way.x * along - s.way.y * across, s.way.y * along + s.way.x * across};
        }
    }
};

}  // namespace board
