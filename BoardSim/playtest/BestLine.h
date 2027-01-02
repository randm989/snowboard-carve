// The best run a practiced pro can put together. It rides 23 m at a time, tries many lines through each piece, with and without jumping or braking,
// and goes on from the few that came out best. So it finds out if a run can be ridden clean at all, and how fast, however hard the run is.
#pragma once
#include "Boards.h"
#include "Lessons.h"
#include "Pilot.h"
#include "Trials.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

namespace board {

struct BestLine {
    enum Legs { Still, Hop, Pump, Both };  // hops where the run has a lip, pumps where it has a roll
    enum Habit { Any, Inside, Outside, Middle };  // in the bends
    struct Rules {
        Habit habit = Any;
        bool jumps = true, brakes = true;
        int keep = 8;  // how many runs it goes on from
        bool pumps = true;
    };
    bool clean = false;
    double time = 0, reached = 0;  // s; m down the hill
    std::vector<double> through;   // for each piece, the share of tries that got through it

    static BestLine of(const Course& c, Rules rules) {
        constexpr double piece = 23;
        const int pieces = int(c.length / piece);
        struct Run { BoardSim b; Pilot p; Places line; double time; Rails rails; };
        PilotOptions o;
        o.lane = [&c](double x) {
            const double along = std::max(0.0, x / piece);
            const size_t i = std::min(line_->size() - 2, size_t(along));
            const double u = std::min(1.0, along - double(i));
            const double y = c.trackCentre(x) + ((*line_)[i] + ((*line_)[i + 1] - (*line_)[i]) * u * u * (3 - 2 * u)) * (c.trackHalf(x) - 0.45);
            return onto(c, x, y);
        };
        BoardSim first;
        Boards::fit(first.tune, 0);
        const std::vector<double> tops = crests(c);
        if (!tops.empty()) { Trials t; t.on[Trials::Pump] = true; t.ride(first.tune); }
        o.sidecut = first.tune.sidecut;
        o.steady = first.tune.steady;
        const bool built = std::any_of(c.features.begin(), c.features.end(), [](const Feature& f) { return f.kind == Feature::Rail; });
        o.precise = built || !tops.empty();
        const Skill pro{"pro", 0.06, 0.003, 8, 1, 1.3, 99, 1.05, 2.6, 0};
        const Ground top = c.sample(0, c.trackCentre(0));
        first.reset(top.point, onPlane({1, 0, 0}, top.normal), 3);
        std::vector<std::shared_ptr<Run>> kept{std::shared_ptr<Run>(new Run{first, Pilot(c, pro, 1, o), Places(size_t(pieces) + 4), 0, Rails(size_t(pieces) + 4, 1)})};
        BestLine best;
        for (int i = 0; i < pieces && !kept.empty(); ++i) {
            struct Try { size_t from; double off; Legs legs; double speed; bool rails; };
            std::vector<Try> tries;
            const double at = (i + 2) * piece, mid = c.trackCentre(at), above = c.trackCentre(at - 14), below = c.trackCentre(at + 14);
            const int inside = mid > above && mid > below ? -1 : mid < above && mid < below ? 1 : 0;
            const bool metal = std::any_of(c.features.begin(), c.features.end(), [&](const Feature& f) { return f.kind == Feature::Rail && int(f.x0 / piece) == i + 1; });
            for (size_t from = 0; from < kept.size(); ++from) for (double off : {-0.9, -0.6, -0.3, 0.0, 0.3, 0.6, 0.9}) {
                if (rules.habit == Middle && off != 0) continue;
                if (rules.habit == Inside && inside && off * inside < 0.5) continue;
                if (rules.habit == Outside && inside && off * inside > -0.2) continue;
                for (Legs legs : {Still, Hop, Pump, Both}) for (double speed : {9.5, 11.5, 14.0, 99.0}) for (bool rails : {true, false}) {
                    if ((!rules.jumps && (legs & Hop)) || ((legs & Pump) && (tops.empty() || !rules.pumps)) || (!rules.brakes && speed < 50) || (speed < 11 && !built) || (rails ? rules.habit == Middle : !metal && rules.habit != Middle)) continue;
                    tries.push_back({from, off, legs, speed, rails});
                }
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
                    r->rails[size_t(i) + 1] = tries[j].rails;
                    line_ = &r->line;
                    rails_ = &r->rails;
                    if (ride(c, *r, end, tries[j].legs, tops)) runs[j] = r;
                }
            });
            for (std::thread& t : all) t.join();
            std::vector<std::pair<double, size_t>> order;  // a little speed is worth a little time, and where there is hardly any hill a lot
            for (size_t j = 0; j < runs.size(); ++j) if (runs[j]) order.push_back({runs[j]->time - (tops.empty() ? 0.06 : 0.3) * length(runs[j]->b.s.vel), j});
            std::sort(order.begin(), order.end());
            best.through.push_back(double(order.size()) / double(tries.size()));
            kept.clear();
            for (const auto& [cost, j] : order) {
                const State& s = runs[j]->b.s;
                // Where it looks less far ahead than a piece is long, two that go on to different places look the same so far.
                const bool same = std::any_of(kept.begin(), kept.end(), [&](const auto& k) { return (k->line[size_t(i) + 2] == runs[j]->line[size_t(i) + 2] || tops.empty()) && k->rails[size_t(i) + 1] == runs[j]->rails[size_t(i) + 1] && std::fabs(k->b.s.pos.y - s.pos.y) < (built ? 0.9 : 0.35) && std::fabs(length(k->b.s.vel) - length(s.vel)) < 0.6; });
                if (!same && int(kept.size()) < rules.keep * (tops.empty() && !metal ? 1 : 2)) kept.push_back(runs[j]);
            }
            if (!kept.empty()) best.reached = end, best.time = kept[0]->time;
        }
        best.clean = !kept.empty();
        return best;
    }

    // Whether a pro who starts there gets to `to`, along the middle and over the rails, with the jump button or without.
    static bool from(const Course& c, const LessonStart& at, double to) {
        struct Run { BoardSim b; Pilot p; Places line; double time; Rails rails; };
        const Places middle(size_t(c.length / 23) + 4, 0.0);
        const Rails all(middle.size(), 1);
        const std::vector<double> tops = crests(c);
        for (Legs legs : {Still, Hop, Pump, Both}) {
            PilotOptions o;
            o.lane = [&c](double x) { return onto(c, x, c.trackCentre(x)); };
            BoardSim b;
            Boards::fit(b.tune, 0);
            if (!tops.empty()) { Trials t; t.on[Trials::Pump] = true; t.ride(b.tune); }
            o.sidecut = b.tune.sidecut;
            o.steady = b.tune.steady;
            o.precise = true;
            line_ = &middle;
            rails_ = &all;
            const Ground g = c.sample(at.x, at.y);
            b.reset(g.point, onPlane(at.heading, g.normal), at.speed);
            Run r{b, Pilot(c, {"pro", 0.06, 0.003, 8, 1, 1.3, 99, 0.5, 2.6, 0}, 1, o), middle, 0, all};
            bool on = true;
            for (double x = at.x + 30; on && r.b.s.pos.x < to; x += 30) on = ride(c, r, std::min(x, to), legs, tops);
            if (on) return true;
        }
        return false;
    }

private:
    using Places = std::vector<double>;  // how far to the side of the middle it rides, for every 23 m, as a share of the room there is
    using Rails = std::vector<char>;      // whether it takes the rails that begin in each piece, or keeps to its line
    static inline thread_local const Places* line_ = nullptr;
    static inline thread_local const Rails* rails_ = nullptr;

    // On a run built for pumping, its rolls: where one hollow ends and the next begins.
    static std::vector<double> crests(const Course& c) {
        std::vector<double> all;
        if (std::count_if(c.mounds().begin(), c.mounds().end(), [](const Mound& m) { return m.height < -0.5; }) < 6) return all;
        for (const Mound& m : c.mounds()) if (m.height < -0.5) if (std::none_of(c.notches().begin(), c.notches().end(), [&](const Notch& n) { return std::fabs(m.x + m.length - n.x) < 4; })) all.push_back(m.x + m.length);
        return all;
    }
    static bool railOver(const Course& c, const Notch& n) {  // and it takes it
        return std::any_of(c.features.begin(), c.features.end(), [&](const Feature& f) { return f.kind == Feature::Rail && f.x0 < n.x && f.x1 > n.x + n.gap && (*rails_)[size_t(f.x0 / 23)]; });
    }
    // The way at x, which leads onto a rail it takes, along it, and back to `y` behind it.
    static double onto(const Course& c, double x, double y) {
        double left = -1e9;  // where the rail before ends, which it stays on till then
        for (const Feature& f : c.features) {
            if (f.kind != Feature::Rail || x < f.x0 - 20 || !(*rails_)[size_t(f.x0 / 23)]) continue;
            if (x <= f.x1 + 8) {
                const double from = std::max(f.x0 - 20, left), w = std::min(1.0, std::max(0.0, std::min((x - from) / (0.7 * (f.x0 - from)), (f.x1 + 8 - x) / 7)));
                const double on = std::max(f.x0, std::min(f.x1, x)), goes = x < f.x0 ? (f.middle(f.x0 + 1) - f.middle(f.x0)) * std::max(-9.0, x - f.x0) : 0;  // it comes the way the rail goes
                y += w * w * (3 - 2 * w) * (f.middle(on) + goes - y);
            }
            left = f.x1;
        }
        return y;
    }

    // On to `end`, without falling and without leaving the run.
    template <class Run> static bool ride(const Course& c, Run& r, double end, Legs legs, const std::vector<double>& tops) {
        const State& s = r.b.s;
        for (const double from = r.time; r.time - from < 8 && s.fall == Fall::None && s.pos.x < end; r.time += 1 / 120.0) {
            r.p.skill().look = std::any_of(c.features.begin(), c.features.end(), [&](const Feature& f) { return f.kind == Feature::Rail && s.pos.x > f.x0 - 26 && s.pos.x < f.x1 && (*rails_)[size_t(f.x0 / 23)]; }) ? 0.5 : tops.empty() ? 1.05 : 0.6;  // onto a rail it aims from close by, and on blocks
            Input in = r.p(s, 1 / 120.0);
            const double v = std::max(3.0, s.vel.x);
            double left = 1e9;  // s to the next thing to jump
            if (legs & Hop) {
                for (const Notch& n : c.notches()) if (s.pos.x < n.x && !railOver(c, n)) left = std::min(left, (n.x - 0.3 - s.pos.x) / v);
                for (const FlowJump& j : c.jumps()) if (s.pos.x < j.lip) left = std::min(left, (j.lip - 0.3 - s.pos.x) / v);
                for (const Table& t : c.tables()) if (s.pos.x < t.lip) left = std::min(left, (t.lip - 0.3 - s.pos.x) / v);
                for (const Bit& b : c.bits()) if (b.kind == Bit::Log && s.pos.x < b.x && std::fabs(b.y - s.pos.y - (b.x - s.pos.x) * s.vel.y / v) < b.half + 0.3) left = std::min(left, (b.x - 1.2 - s.pos.x) / v);
            }
            if (left < 0.45 && left > 0.07) { in.jump = true; in.lean = 0; }
            if (legs & Pump) for (double top : tops) if (const double to = top - s.pos.x; to > 0 && to / v < 0.22 && to / v > 0.14) in.jump = true;  // a tap a little before the top
            r.b.step(in, c.beneath(s.pos), c, 1 / 120.0);
        }
        return s.fall == Fall::None && s.pos.x >= end && std::fabs(s.pos.y - c.trackCentre(s.pos.x)) < c.trackHalf(s.pos.x) + 0.3
            && (c.trackHalf(s.pos.x) > 2 || std::fabs(s.pos.y + 0.25 * s.vel.y - c.trackCentre(s.pos.x + 0.25 * s.vel.x)) < c.trackHalf(s.pos.x) + 0.3);  // on a very narrow one, not about to leave it either
    }
};

}  // namespace board
