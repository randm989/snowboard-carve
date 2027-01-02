// A rider as good as the game allows, for judging what the best ride down a run looks like: a triple black one.
// Pilot only holds on to a lane. This one tries lanes: every 0.4 s it rides several ways on in its head, across the run, braking or not, with and without a jump
// at the next lip, keeps the best few rides that are still standing, and goes on from those. So it knows what lies behind the next bend, as somebody does
// who has ridden a run a hundred times. What it gets is a real ride, made of ordinary inputs; it can't do anything a player couldn't.
#pragma once
#include "Boards.h"
#include "Pilot.h"
#include "Trials.h"
#include <atomic>
#include <memory>
#include <thread>

namespace board::pro {

struct Choice { double x = 0, off = 0, v = 0; bool brakes = false, jumps = false; };  // off: share of half the width, + to the right
struct Ride { bool down = false; double time = 0, to = 0; std::vector<Choice> way; };
struct Options {
    std::function<bool(double x, double off)> may;  // which places across it may aim for, if not all
    bool jumps = true;
    int keep = 18;
    int board = 2;
    std::function<double(double x)> line, half;     // a side way to ride, if not the run
    double from = 0, to = 0, speed = 3;              // where it starts and how fast, and where it ends, if not at the run's end
};
inline constexpr Skill self{"pro", 0.04, 0.0, 8, 1.05, 1.45, 99, 1.1, 2.4, 0};

struct Lane { double x0 = 0, from = 0, to = 0, over = 10; double at(double x) const { const double t = std::max(0.0, std::min(1.0, (x - x0) / over)); return from + (to - from) * t * t * (3 - 2 * t); } };
inline thread_local Lane lane;

struct Mind {
    BoardSim b; std::unique_ptr<Pilot> p; Lane l; double lip = -1; int node = -1; double score = 0;
    Mind copy() const { Mind m; m.b = b; m.p = std::make_unique<Pilot>(*p); m.l = l; m.lip = lip; m.node = node; return m; }
};

inline Ride ride(const Course& c, const Options& o = {}) {
    const auto line = [&](double x) { return o.line ? o.line(x) : c.trackCentre(x); };
    const auto half = [&](double x) { return o.half ? o.half(x) : c.trackHalf(x); };
    const double end = o.to > 0 ? o.to : c.length;
    PilotOptions po;
    po.lane = [&](double x) { return line(x) + lane.at(x) * (half(x) - 0.6); };
    BoardSim first; { Trials t; t.on[Trials::Pump] = true; t.ride(first.tune); } Boards::fit(first.tune, o.board);
    po.sidecut = first.tune.sidecut; po.steady = first.tune.steady;
    const Pilot root(c, self, 1, po);  // the copies look things up in it, so it has to stay
    const Ground g = c.sample(o.from, line(o.from));
    first.reset(g.point, onPlane({1, o.from > 0 ? line(o.from + 1) - line(o.from) : 0, 0}, g.normal), o.speed);
    std::vector<Mind> all; { Mind m; m.b = first; m.p = std::make_unique<Pilot>(root); all.push_back(std::move(m)); }
    std::vector<std::pair<int, Choice>> nodes;
    constexpr double dt = 1 / 120.0; constexpr int steps = 48;
    Ride best;
    for (int k = 0; k < 2200; ++k) {
        struct Plan { int from; double off; bool brakes; double lip; };
        std::vector<Plan> plans;
        for (size_t i = 0; i < all.size(); ++i) {
            const State& s = all[i].b.s; const double v = length(s.vel);
            double lip = -1;
            if (o.jumps && all[i].lip < 0 && !s.airborne) for (const FlowJump& j : c.jumps()) { const double past = j.past(s.pos.x, s.pos.y); if (past < -1 && past > -v * Tuning{}.pace * 0.9 && std::fabs(j.off(s.pos.x, s.pos.y)) < j.half + 1) lip = -past; }
            for (double off : {-0.9, -0.6, -0.3, 0.0, 0.3, 0.6, 0.9}) if (!o.may || o.may(s.pos.x + 15, off)) for (bool brakes : {false, true}) {
                if (brakes && v < 7) continue;
                plans.push_back({int(i), off, brakes, all[i].lip});
                if (lip > 0) plans.push_back({int(i), off, brakes, lip});
            }
        }
        std::vector<Mind> next(plans.size()); std::atomic<size_t> n{0}; std::vector<std::thread> work; std::atomic<int> home{-1}; std::vector<double> took(plans.size(), 1e9);
        for (int w = 0; w < 4; ++w) work.emplace_back([&] { for (size_t i; (i = n++) < plans.size();) {
            const Plan& q = plans[i]; Mind m = all[size_t(q.from)].copy();
            const double x = m.b.s.pos.x, was = m.l.at(x);
            if (std::fabs(q.off - m.l.to) > 1e-6) m.l = {x, was, q.off, std::max(6.0, length(m.b.s.vel) * 0.9)};
            lane = m.l; m.p->skill().skid = q.brakes; m.p->skill().speed = q.brakes ? std::max(6.0, length(m.b.s.vel) - 5) : 99; m.lip = q.lip;
            for (int t = 0; t < steps; ++t) {
                Input in = (*m.p)(m.b.s, dt);
                if (m.lip > 0) { in.jump = m.lip > 0.6; m.lip -= length(m.b.s.vel) * Tuning{}.pace * dt; if (m.lip <= 0.6) m.lip = -1; }
                m.b.step(in, c.beneath(m.b.s.pos), c, dt);
                if (m.b.s.fall != Fall::None) break;
                if (m.b.s.pos.x >= end) { took[i] = (k * steps + t) * dt; break; }
            }
            const State& s = m.b.s;
            m.score = s.fall != Fall::None ? -1e9 : s.pos.x + s.vel.x * 0.8 - 8 * std::max(0.0, std::fabs(s.pos.y - line(s.pos.x)) - half(s.pos.x));
            next[i] = std::move(m);
        } });
        for (auto& w : work) w.join();
        std::vector<size_t> order; for (size_t i = 0; i < next.size(); ++i) if (next[i].score > -1e8) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return took[a] != took[b] ? took[a] < took[b] : next[a].score > next[b].score; });
        for (size_t i = 0; i < next.size(); ++i) best.to = std::max(best.to, next[i].b.s.pos.x);
        const auto tell = [&](size_t i) { const Plan& q = plans[i]; nodes.push_back({all[size_t(q.from)].node, {all[size_t(q.from)].b.s.pos.x, q.off, length(next[i].b.s.vel), q.brakes, q.lip > 0}}); return int(nodes.size()) - 1; };
        if (order.empty()) return best;
        if (took[order[0]] < 1e8) { best.down = true; best.time = took[order[0]]; for (int at = tell(order[0]); at >= 0; at = nodes[size_t(at)].first) best.way.push_back(nodes[size_t(at)].second); std::reverse(best.way.begin(), best.way.end()); return best; }
        std::vector<Mind> kept; std::vector<int> bins;
        for (size_t i : order) {  // not eighteen times the same ride
            const State& s = next[i].b.s; const int bin = int(std::floor((s.pos.y - line(s.pos.x)) / 1.5)) * 1000 + int(length(s.vel) / 2) * 4 + 2 * s.airborne + (std::fabs(s.vel.y / std::max(1.0, s.vel.x) - line(s.pos.x + 1) + line(s.pos.x)) > 0.3);
            if (std::count(bins.begin(), bins.end(), bin) >= 1) continue;
            bins.push_back(bin); next[i].node = tell(i); kept.push_back(std::move(next[i])); if (int(kept.size()) >= o.keep) break;
        }
        all = std::move(kept);
    }
    return best;
}

}  // namespace board::pro
