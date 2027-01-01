// The best run a practiced pro can put together. It rides 23 m at a time, tries many lines through each piece, with and without jumping or braking,
// and goes on from the few that came out best. So it finds out if a run can be ridden clean at all, and how fast, however hard the run is.
#pragma once
#include "Boards.h"
#include "Pilot.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

namespace board {

struct BestLine {
    enum Habit { Any, Inside, Outside, Middle };  // in the bends
    struct Rules {
        Habit habit = Any;
        bool jumps = true, brakes = true;
        int keep = 8;  // how many runs it goes on from
    };
    bool clean = false;
    double time = 0, reached = 0;  // s; m down the hill
    std::vector<double> through;   // for each piece, the share of tries that got through it

    static BestLine of(const Course& c, Rules rules) {
        constexpr double piece = 23;
        const int pieces = int(c.length / piece);
        struct Run { BoardSim b; Pilot p; Places line; double time; };
        PilotOptions o;
        o.lane = [&c](double x) {
            const double along = std::max(0.0, x / piece);
            const size_t i = std::min(line_->size() - 2, size_t(along));
            const double u = std::min(1.0, along - double(i));
            return c.trackCentre(x) + ((*line_)[i] + ((*line_)[i + 1] - (*line_)[i]) * u * u * (3 - 2 * u)) * (c.trackHalf(x) - 0.45);
        };
        BoardSim first;
        Boards::fit(first.tune, 0);
        o.sidecut = first.tune.sidecut;
        o.steady = first.tune.steady;
        const Skill pro{"pro", 0.06, 0.003, 8, 1, 1.3, 99, 1.05, 2.6, 0};
        const Ground top = c.sample(0, c.trackCentre(0));
        first.reset(top.point, onPlane({1, 0, 0}, top.normal), 3);
        std::vector<std::shared_ptr<Run>> kept{std::shared_ptr<Run>(new Run{first, Pilot(c, pro, 1, o), Places(size_t(pieces) + 4), 0})};
        BestLine best;
        for (int i = 0; i < pieces && !kept.empty(); ++i) {
            struct Try { size_t from; double off; bool jumps; double speed; };
            std::vector<Try> tries;
            const double at = (i + 2) * piece, mid = c.trackCentre(at), above = c.trackCentre(at - 14), below = c.trackCentre(at + 14);
            const int inside = mid > above && mid > below ? -1 : mid < above && mid < below ? 1 : 0;
            for (size_t from = 0; from < kept.size(); ++from) for (double off : {-0.9, -0.6, -0.3, 0.0, 0.3, 0.6, 0.9}) {
                if (rules.habit == Middle && off != 0) continue;
                if (rules.habit == Inside && inside && off * inside < 0.5) continue;
                if (rules.habit == Outside && inside && off * inside > -0.2) continue;
                for (bool jumps : {false, true}) for (double speed : {11.5, 14.0, 99.0}) if ((rules.jumps || !jumps) && (rules.brakes || speed > 50)) tries.push_back({from, off, jumps, speed});
            }
            const double end = i + 1 == pieces ? c.length : (i + 1) * piece;
            std::vector<std::shared_ptr<Run>> runs(tries.size());
            std::atomic<size_t> next{0};
            std::vector<std::thread> all;
            for (unsigned w = 0; w < std::max(2u, std::thread::hardware_concurrency()); ++w) all.emplace_back([&] {
                for (size_t j; (j = next++) < tries.size();) {
                    auto r = std::make_shared<Run>(*kept[tries[j].from]);
                    r->line[size_t(i) + 2] = tries[j].off;
                    r->p.skill().speed = tries[j].speed;
                    line_ = &r->line;
                    if (ride(c, *r, end, tries[j].jumps)) runs[j] = r;
                }
            });
            for (std::thread& t : all) t.join();
            std::vector<std::pair<double, size_t>> order;  // a little speed is worth a little time
            for (size_t j = 0; j < runs.size(); ++j) if (runs[j]) order.push_back({runs[j]->time - 0.06 * length(runs[j]->b.s.vel), j});
            std::sort(order.begin(), order.end());
            best.through.push_back(double(order.size()) / double(tries.size()));
            kept.clear();
            for (const auto& [cost, j] : order) {
                const State& s = runs[j]->b.s;
                const bool same = std::any_of(kept.begin(), kept.end(), [&](const auto& k) { return std::fabs(k->b.s.pos.y - s.pos.y) < 0.35 && std::fabs(length(k->b.s.vel) - length(s.vel)) < 0.6; });
                if (!same && int(kept.size()) < rules.keep) kept.push_back(runs[j]);
            }
            if (!kept.empty()) best.reached = end, best.time = kept[0]->time;
        }
        best.clean = !kept.empty();
        return best;
    }

private:
    using Places = std::vector<double>;  // how far to the side of the middle it rides, for every 23 m, as a share of the room there is
    static inline thread_local const Places* line_ = nullptr;

    // On to `end`, without falling and without leaving the run.
    template <class Run> static bool ride(const Course& c, Run& r, double end, bool jumps) {
        const State& s = r.b.s;
        for (const double from = r.time; r.time - from < 8 && s.fall == Fall::None && s.pos.x < end; r.time += 1 / 120.0) {
            Input in = r.p(s, 1 / 120.0);
            const double v = std::max(3.0, s.vel.x);
            double left = 1e9;  // s to the next thing to jump
            if (jumps) {
                for (const Notch& n : c.notches()) if (s.pos.x < n.x) left = std::min(left, (n.x - 0.3 - s.pos.x) / v);
                for (const Bit& b : c.bits()) if (b.kind == Bit::Log && s.pos.x < b.x && std::fabs(b.y - s.pos.y - (b.x - s.pos.x) * s.vel.y / v) < b.half + 0.3) left = std::min(left, (b.x - 1.2 - s.pos.x) / v);
            }
            if (left < 0.45 && left > 0.07) { in.jump = true; in.lean = 0; }
            r.b.step(in, c.beneath(s.pos), c, 1 / 120.0);
        }
        return s.fall == Fall::None && s.pos.x >= end && std::fabs(s.pos.y - c.trackCentre(s.pos.x)) < c.trackHalf(s.pos.x) + 0.3;
    }
};

}  // namespace board
