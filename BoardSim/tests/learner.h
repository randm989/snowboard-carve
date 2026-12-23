// A pretend player for testing lessons. It sees the ride late and presses inexactly, like a person.
#pragma once
#include "Lessons.h"
#include <deque>
#include <random>

namespace board {

struct Learner {
    double delay = 0.2;    // s between seeing and doing
    double clumsy = 0.1;   // how far each input wanders from what was meant
    bool goofy = false;
    std::mt19937 random{1};

    // What an informed rider would do, from what they saw a moment ago.
    Input ride(const Coach& coach, const State& now, double dt) {
        seen.push_back(now);
        while (seen.size() > size_t(delay / dt) + 1) seen.pop_front();
        const State& s = seen.front();
        clock += dt;
        wander(dt);
        double feet = 0, lean = 0, twist = 0;  // toward the heels, whichever side they are on
        const double h = goofy ? 1 : -1;
        const double speed = length(s.vel), turned = std::atan2(s.heading.y * h, s.heading.x);  // heels uphill when positive
        const double matched = s.balancedLean * h / 0.9;
        const auto skid = [&](double way, double edge) {
            const double round = turned * way;  // how far across the hill the board already is
            feet = way * (round > 1.0 ? edge : 0.25);
            lean = 0.3 * way;
            twist = way * std::max(-1.0, std::min(1.0, (1.4 - round) * 3));
        };
        switch (coach.id) {
        case LessonId::Glide: case LessonId::Count: break;
        case LessonId::HeelSlip: case LessonId::ToeSlip: {
            const double way = coach.id == LessonId::HeelSlip ? 1 : -1;
            if (speed > 1) braking = true;
            if (speed < 0.3) braking = false;
            feet = way * (braking ? 0.5 : 0.12);
            lean = 0.2 * way;
            twist = std::max(-1.0, std::min(1.0, (1.5 * way - turned) * 3));
            break;
        }
        case LessonId::Stop:
            if (coach.time > 1) skid(1, 0.45);
            break;
        case LessonId::HeelHold: feet = 0.35; lean = matched; break;
        case LessonId::ToeHold: feet = -0.35; lean = matched; break;
        case LessonId::Limit: {
            if (s.strain > 0.75) saving = 1.2;
            saving -= dt;
            testing = saving > 0 ? 0 : testing + 0.2 * dt;  // leans in slowly until it starts to go
            feet = saving > 0 ? 0.65 : 0.4;  // more edge catches it sooner than less lean
            lean = saving > 0 ? 0.3 : matched + testing;
            break;
        }
        case LessonId::LinkTurns: {
            const double phase = std::fmod(clock, 5) / 2.5, way = phase < 1 ? 1 : -1;
            const double into = std::min(1.0, std::max(0.0, (std::fmod(phase, 1) * 2.5 - 0.2) / 0.5));
            feet = way * 0.4 * into; lean = 0.15 * way + 0.5 * matched;
            break;
        }
        case LessonId::Scrub:
            if (speed > 6.5) braking = true;
            if (speed < 2.9) braking = false;
            if (braking) skid(1, 0.45);
            break;
        case LessonId::Steep:
            feet = std::max(0.2, std::min(0.6, 0.33 + 0.12 * (speed - 2.5)));
            lean = 0.25;
            twist = std::max(-1.0, std::min(1.0, (1.5 - turned) * 3));
            break;
        }
        Input in;
        const double travel = now.travel;
        in.lean = std::max(-1.0, std::min(1.0, (lean + off[0]) * h * travel));
        const double right = std::max(-1.0, std::min(1.0, (feet == 0 ? 0 : feet + off[1]) * h));
        in.right = std::max(0.0, right); in.left = std::max(0.0, -right);
        in.twist = std::max(-1.0, std::min(1.0, twist * h));
        if (coach.id == LessonId::Glide) in = Input{};
        return in;
    }

private:
    std::deque<State> seen;
    double clock = 0, saving = 0, testing = 0, off[2] = {};
    bool braking = false;
    void wander(double dt) {
        std::normal_distribution<double> kick(0, 1);
        for (double& o : off) o += -o * dt / 0.4 + clumsy * std::sqrt(2 * dt / 0.4) * kick(random);
    }
};

}  // namespace board
