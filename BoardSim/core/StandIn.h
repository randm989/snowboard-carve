// Somebody at the controls for films and tests, at any difficulty and through the same help as a player: down a run, or
// through the campaign's class. What it does with the sticks is kept apart from what comes of it, so both can be shown.
#pragma once
#include "Helper.h"
#include "Missions.h"
#include "Pilot.h"
#include "Pupil.h"
#include <memory>

namespace board {

class StandIn {
public:
    struct Way {
        int level = Helper::Expert;
        unsigned seed = 1;
        double speed = 0;          // m/s it is comfortable with, 0 for the skill's own
        double weave = 0;          // m to each side of the line that it swings, below 0 the other way first; 0 for the pilot's own swing
        double wave = 60;          // m from one swing to the next
        double line = 0;           // m to the right of the middle
        bool goofy = false;
    };
    Input hands;  // on the sticks and triggers, before any help

    StandIn(const Course& c, const Way& way) : c_(c), way_(way), pupil_{way.level, way.goofy, std::mt19937(way.seed), 0.02} {
        PilotOptions o;
        o.speed = way.speed;
        if (way.weave != 0 || way.line != 0) o.lane = [this](double x) { return lane(x); };
        pilot_ = std::make_unique<Pilot>(c, skills::expert, way.seed, o);
        helper_.level = way.level;
    }
    StandIn(const StandIn&) = delete;
    int level() const { return way_.level; }
    void halt(bool on) { pilot_->halt = halt_ = on; }

    // Set State's tune.assist to Helper::assistOf(level) as for a player.
    Input ride(const State& s, const Ground& ground, const Tuning& tune, double dt, const Missions* mission = nullptr) {
        if (mission && mission->chosen() && mission->mission().school) {
            seen_[tick_ % late] = s;
            const State& then = tick_ < late ? s : seen_[(tick_ + 1) % late];
            ++tick_;
            hands = pupil_.play(then, mission->view().chair ? "" : mission->school.key(), mission->school.way());
        } else if (way_.level == Helper::Expert) hands = (*pilot_)(s, dt);
        else hands = steer(s, tune, dt);
        if (mission && mission->chosen() && !mission->mission().teaches.empty()) hands = pupil_.along(hands, s, mission->school.key(), mission->school.way());
        return helper_.help(hands, hands, s, ground, tune, dt);
    }

private:
    static constexpr size_t late = 19;  // steps that it sees things late, 0.15 s
    const Course& c_;
    Way way_;
    Pupil pupil_;
    Helper helper_;
    std::unique_ptr<Pilot> pilot_;
    State seen_[late];
    size_t tick_ = 0;
    bool halt_ = false, braking_ = false;
    double stick_ = 0, lean_ = 0;

    double lane(double x) const { return c_.trackCentre(x) + way_.line + way_.weave * std::min(1.0, std::max(0.0, x / 30)) * std::sin(x * 6.2831853 / way_.wave); }
    // With less to look after: the board is steered at the line, turned across it to slow down, and in Medium the body goes with it.
    Input steer(const State& s, const Tuning& tune, double dt) {
        const double v = length(s.vel), look = std::max(6.0, v * 0.9), fast = halt_ ? 0 : way_.speed > 0 ? way_.speed : 12;
        const double going = v < 1 ? std::atan2(s.heading.y * s.travel, s.heading.x * s.travel) : std::atan2(s.vel.y, s.vel.x);
        const double off = std::remainder(std::atan2(lane(s.pos.x + look) - s.pos.y, look) - going, 6.2831853);
        braking_ = v > fast * 1.1 || (braking_ && v > 0.8 * fast);
        const double want = braking_ ? (off >= 0 ? 0.85 : -0.85) : std::max(-0.6, std::min(0.6, off * 2.2));
        const auto toward = [&](double& at, double to) { at += std::max(-4 * dt, std::min(4 * dt, to - at)); };
        toward(stick_, want);
        toward(lean_, way_.level == Helper::Medium ? std::max(-1.0, std::min(1.0, 0.25 * stick_ + 0.55 * s.balancedLean * s.travel / tune.maxLean)) : 0);
        Input in;
        in.twist = stick_;
        in.lean = lean_;
        return in;
    }
};

}  // namespace board
