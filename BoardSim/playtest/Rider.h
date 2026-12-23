// Automated riders for finding where a course is hard and why. They hold a controller, not the
// simulation: they see the ride a moment late, choose where to go, and work the stick and triggers
// with a person's errors. `Skill` is those errors, so one number runs from clumsy to good.
// The numbers in Skill are guesses about people, so compare results with each other, not with a
// real player's score.
#pragma once
#include "../core/BoardSim.h"
#include "../core/Courses.h"
#include <random>

namespace playtest {
using namespace board;

struct Skill {
    double delay;       // s between something happening and the hands answering
    double edgeBias;    // how much edge they give the lean they have; 1 matches it
    double edgeSpread;  // how far that varies from turn to turn
    double feedback;    // how much they lean by feel instead of by guess, 0..1
    double tremor;      // unsteadiness of each hand, share of full travel
    double footLag;     // s the feet trail the body in a turn, at most
    double wrongFoot;   // chance of starting a turn on the wrong edge
    double look;        // how far ahead they aim, m
    double hardest;     // the hardest they turn, g
    double comfort;     // speed at which they brake, m/s
    double brakes;      // chance they scrub speed in a turn when too fast

    static constexpr int traits = 6;
    static const char* trait(int i) {
        const char* names[] = {"reacts sooner", "matches lean to edge", "steadier hands", "feet and body together", "never the wrong edge", "looks ahead and brakes"};
        return names[i];
    }
    // 0 is a first day, 1 is a good rider. Each trait can also be learned on its own.
    // Good riders suit their riding to the hill: gentle turns by feel in trees, firmer ones elsewhere.
    static Skill at(double level, CourseId where, int only = -1, double onlyLevel = 0) {
        const bool trees = where == CourseId::TreeRun || where == CourseId::TopToBottom;
        const auto k = [&](int trait) { return trait == only ? onlyLevel : level; };
        const auto lerp = [](double a, double b, double t) { return a + (b - a) * t; };
        return {lerp(0.35, 0.15, k(0)), lerp(1.4, 1.0, k(1)), lerp(0.5, 0.06, k(1)), lerp(0.1, trees ? 0.8 : 0.5, k(1)), lerp(0.13, 0.02, k(2)),
                lerp(0.35, 0.03, k(3)), lerp(0.12, 0.0, k(4)), lerp(5, 13, k(5)), lerp(0.3, trees ? 0.35 : 0.55, k(5)), lerp(7, 10, k(5)), lerp(0.2, 1.0, k(5))};
    }
};

class Rider {
public:
    // `line` is where across the hill they like to ride, such as at the jumps of a park.
    Rider(const Skill& skill, const Course& course, unsigned seed, double line = 0) : skill_(skill), course_(course), random_(seed), line_(line) { newTurn(1); }

    Input ride(const State& now, double dt) {
        seen_.push_back(now);
        const size_t late = size_t(skill_.delay / dt);
        const State& s = seen_[seen_.size() > late ? seen_.size() - 1 - late : 0];
        time_ += dt;
        // Their own body is felt sooner than the ride is seen.
        const size_t soon = size_t(skill_.delay / 3 / dt);
        const State& body = seen_[seen_.size() > soon ? seen_.size() - 1 - soon : 0];
        const double speed = length(s.vel), v2 = std::max(1.0, speed * speed);
        if (time_ >= nextLook_) { nextLook_ = time_ + 0.1; aim(s); }
        // Turn on the circle that passes through the spot they are looking at.
        const double tx = std::max(skill_.look, 0.75 * speed), ty = target_ - s.pos.y;
        const double vx = speed > 0.5 ? s.vel.x / speed : s.heading.x, vy = speed > 0.5 ? s.vel.y / speed : s.heading.y;
        double turn = 2 * (vx * ty - vy * tx) / (tx * tx + ty * ty);
        turn = limit(turn, skill_.hardest * 9.81 / v2);
        // The lean that turn needs is known from speed and slope. The feet then give the edge
        // the body is ready for, however right or wrong their idea of that is.
        const Vec3 right = cross(s.up, s.vel * (1 / std::max(0.1, speed)));
        const double pull = -9.81 * right.z, down = std::max(3.0, s.load);
        const double need = limit(std::atan((speed * speed * turn - pull) / down), 0.95);
        const double ready = (down * std::tan(limit(body.lean * body.travel, 1.1)) + pull) / v2, slack = 1.2 / v2;
        turn = std::max(ready - slack, std::min(ready + slack, turn));
        const double want = std::fabs(turn) * v2 / 9.81;
        const int side = want < 0.04 ? side_ : turn > 0 ? 1 : -1;
        if (side != side_) newTurn(side);
        const double angle = std::min(0.85, std::fabs(std::atan(9 * turn)) * guess_);
        double feet = std::pow(angle / 1.05, 1 / 1.3) * (turn < 0 ? -1 : 1), twist = 0;
        // Too fast: twist the tail out in the turn and scrub.
        if (brakes_ && speed > skill_.comfort && std::fabs(turn) > 0.02) {
            const double over = std::min(1.0, (speed - skill_.comfort) / 2.5);
            twist = side * over; feet += side * 0.1 * over;
        }
        double lean = (need + (s.balancedLean * s.travel - need) * skill_.feedback) / 0.9;
        // The feet follow the body late, and settle on where they should be.
        footHold_ += (feet - footHold_) * (1 - std::exp(-dt / std::max(0.05, footLag_)));
        double foot = footHold_ * (wrongFor_ > 0 ? -1 : 1) * s.travel;
        wrongFor_ -= dt;
        shake(leanShake_, dt); shake(footShake_, dt);
        const bool idle = std::fabs(feet) < 0.03 && std::fabs(lean) < 0.03;  // nobody trembles on a stick they are not holding
        leanHand_ += (lean - leanHand_) * (1 - std::exp(-dt / 0.05));
        lean = limit(leanHand_ + (idle ? 0 : leanShake_), 1);
        foot = limit(foot + (idle ? 0 : footShake_), 1);
        return {lean, std::max(0.0, -foot), std::max(0.0, foot), twist};
    }

private:
    Skill skill_;
    const Course& course_;
    std::mt19937 random_;
    double line_;
    std::vector<State> seen_;
    double time_ = 0, nextLook_ = 0, target_ = 0, guess_ = 1, footLag_ = 0, footHold_ = 0, wrongFor_ = 0, leanShake_ = 0, footShake_ = 0, leanHand_ = 0;
    int side_ = 1;
    bool brakes_ = false;

    static double limit(double v, double most) { return std::max(-most, std::min(most, v)); }
    double normal() { return std::normal_distribution<double>()(random_); }
    bool chance(double p) { return std::uniform_real_distribution<double>()(random_) < p; }
    void shake(double& v, double dt) { v += -v * dt / 0.4 + skill_.tremor * std::sqrt(2 * dt / 0.4) * normal(); }
    void newTurn(int side) {
        side_ = side;
        guess_ = std::max(0.0, skill_.edgeBias + skill_.edgeSpread * normal());
        footLag_ = skill_.footLag * std::uniform_real_distribution<double>()(random_);
        brakes_ = chance(skill_.brakes);
        if (chance(skill_.wrongFoot)) wrongFor_ = skill_.delay + 0.25;  // until they notice
    }

    // Down the middle of the line, swinging about where there is room, and around what is solid.
    void aim(const State& s) {
        const double x = s.pos.x, y = s.pos.y;
        if (course_.id == CourseId::Park) { target_ = line_; return; }
        const double middle = course_.trackCentre(x + skill_.look) + line_;
        if (course_.id != CourseId::TreeRun && course_.id != CourseId::TopToBottom) {
            const bool open = course_.id == CourseId::BunnyHill || course_.id == CourseId::LongCarve || course_.id == CourseId::Wall || course_.id == CourseId::FallingLeaf || course_.id == CourseId::Frost;
            target_ = middle + (open ? int(x / 25) % 2 ? 3 : -3 : 0);
            return;
        }
        // The clearest way through: each choice is a smooth swing across to a new line. Too fast,
        // and they would rather go across the hill than down it.
        const double way = s.vel.y / std::max(1.0, s.vel.x), far = 4 * skill_.look, reach = std::max(skill_.look, 1.2 * length(s.vel));
        double best = 1e9;
        for (double to = y - 14; to <= y + 14; to += 0.5) {
            double cost = 0.6 * std::fabs(to - y - 0.5 * reach * way) + 0.4 * std::fabs(to - target_) + 0.05 * std::fabs(to - middle);
            for (const Feature& f : course_.features) {
                const double ahead = (f.x0 + f.x1) / 2 - x;
                if (f.kind != Feature::Trunk || ahead < 0 || ahead > far) continue;
                const double t = std::min(1.0, ahead / reach), at = y + way * ahead * (1 - t) * (1 - t) + (to - y) * t * t * (3 - 2 * t);
                const double gap = std::fabs(at - (f.y0 + f.y1) / 2);
                if (gap < 2.2) cost += (gap < 1.0 ? 60 : 12 * (2.2 - gap)) / (1 + ahead * 0.08);
            }
            if (cost < best) { best = cost; target_ = to; }
        }
    }
};
}  // namespace playtest
