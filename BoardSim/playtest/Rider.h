// Riders for finding where a level is hard and which skill it asks for. The riding is core/Pilot.h;
// this adds a scale from clumsy to good and the mistakes a learner makes, each of which can be
// learned on its own. The numbers are guesses about people, so compare results with each other,
// not with a real player's score.
#pragma once
#include "../core/Pilot.h"
#include <random>

namespace playtest {
using namespace board;

struct Learner {
    Skill hands;        // what Pilot rides with
    double edgeBias;    // how much edge they give the lean they have; 1 matches it
    double edgeSpread;  // how far that varies from turn to turn
    double footLag;     // s the feet trail the body in a turn, at most
    double wrongFoot;   // chance of starting a turn on the wrong edge

    static constexpr int traits = 6;
    static const char* trait(int i) {
        const char* names[] = {"reacts sooner", "matches lean to edge", "steadier hands", "feet and body together", "never the wrong edge", "looks ahead"};
        return names[i];
    }
    // 0 is a first day, 1 is a good rider.
    static Learner at(double level, int only = -1, double onlyLevel = 0) {
        const auto k = [&](int trait) { return trait == only ? onlyLevel : level; };
        const auto lerp = [](double a, double b, double t) { return a + (b - a) * t; };
        const Skill hands{"learner", lerp(0.30, 0.12, k(0)), lerp(0.10, 0.012, k(2)), lerp(2.5, 6, k(2)), lerp(0.45, 0.85, level), lerp(0.30, 0.80, level),
                          lerp(5, 12, level), lerp(1.3, 1.1, k(5)), lerp(1.0, 2.0, level), lerp(2, 5, level), true, true};
        return {hands, lerp(1.4, 1.0, k(1)), lerp(0.5, 0.05, k(1)), lerp(0.35, 0.02, k(3)), lerp(0.12, 0.0, k(4))};
    }
};

class Rider {
public:
    Rider(const Learner& learner, const Course& course, unsigned seed, PilotOptions options = {})
        : learner_(learner), pilot_(course, learner.hands, seed, std::move(options)), random_(seed) { newTurn(1); }

    std::vector<Mover>& others() { return pilot_.others; }  // whoever they can see

    Input ride(const State& now, double dt) {
        Input in = pilot_(now, dt);
        const double feet = in.right - in.left;
        const int side = feet > 0.05 ? 1 : feet < -0.05 ? -1 : side_;
        if (side != side_) newTurn(side);
        held_ += (feet - held_) * (1 - std::exp(-dt / std::max(0.001, lag_)));
        const double foot = std::max(-1.0, std::min(1.0, held_ * guess_ * (wrongFor_ > 0 ? -1 : 1)));
        wrongFor_ -= dt;
        in.left = std::max(0.0, -foot);
        in.right = std::max(0.0, foot);
        return in;
    }

private:
    Learner learner_;
    Pilot pilot_;
    std::mt19937 random_;
    double guess_ = 1, lag_ = 0, held_ = 0, wrongFor_ = 0;
    int side_ = 1;

    bool chance(double p) { return std::uniform_real_distribution<double>()(random_) < p; }
    void newTurn(int side) {
        side_ = side;
        guess_ = std::max(0.0, learner_.edgeBias + learner_.edgeSpread * std::normal_distribution<double>()(random_));
        lag_ = learner_.footLag * std::uniform_real_distribution<double>()(random_);
        if (chance(learner_.wrongFoot)) wrongFor_ = learner_.hands.delay + 0.25;  // until they notice
    }
};
}  // namespace playtest
