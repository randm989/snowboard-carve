// Friends for the page to be tried with: scripted riders near the player, each on a machine of their own as
// far as anyone can tell, since all that is drawn has gone through Voice, PretendNet and Friend.
#pragma once
#include "../core/Company.h"
#include "../core/PretendNet.h"

class PretendFriends {
public:
    PretendFriends(const board::Course& c, int count, const board::Weather& w) : course(c) {
        for (int i = 0; i < count; ++i) all_.push_back(std::make_unique<One>(w, i));
    }
    // Beside the player, wherever they are.
    void gather(const board::State& me) { for (size_t i = 0; i < all_.size(); ++i) put(*all_[i], me, int(i)); }

    void step(const board::State& me, board::Company& company, double now, double dt) {
        for (size_t i = 0; i < all_.size(); ++i) {
            One& o = *all_[i];
            const bool still = length(o.sim.s.vel) < 0.3;
            o.rest = still ? o.rest + dt : 0;
            if (o.rest > 3 || (o.woods.trail && o.woods.finished()) || length(o.sim.s.pos - me.pos) > 90) put(o, me, int(i));
            const board::Input in = o.woods.trail ? o.woods.ride(o.sim.s, o.sim.tune, dt) : (*o.pilot)(o.sim.s, dt);
            o.sim.step(in, course.sample(o.sim.s.pos.x, o.sim.s.pos.y), dt);
            o.sim.s.board = int(i + 1) % board::Boards::Count;  // to see one of each; they all ride like the first
            if (const auto b = o.voice.step(o.sim.s, in, i == 1); !b.empty()) o.net.send(b, now);
            for (const auto& b : o.net.arrived(now)) company.receive(int(i), b.data(), b.size(), now);
        }
    }

private:
    struct One {
        board::BoardSim sim;
        board::PretendNet net;
        board::Voice voice;
        board::TrailRider woods;
        std::unique_ptr<board::Pilot> pilot;
        double rest = 0;
        One(const board::Weather& w, int i) : net(w, unsigned(i) + 3) {}
    };
    const board::Course& course;
    std::vector<std::unique_ptr<One>> all_;

    void put(One& o, const board::State& me, int i) {
        using namespace board;
        const double ahead = i == 0 ? 9 : i == 1 ? 17 : -9 - 6 * i;
        const double speed = std::max(5.0, length(me.vel));
        double x = std::max(1.0, me.pos.x + ahead), y;
        Vec3 way;
        o.rest = 0;
        o.woods.trail = nullptr;
        const Mountain::Near n = course.mountain ? course.mountain->nearest(me.pos.x, me.pos.y, 8) : Mountain::Near{};
        if (n.trail >= 0) {
            const Trail& t = course.mountain->trails[size_t(n.trail)];
            const size_t at = size_t(std::max(0, std::min(int(t.points.size()) - 20, n.point + int(ahead))));
            o.woods.start(t, double(at));
            o.woods.offset = 0.4 * (i % 3 - 1);
            x = t.points[at].x; y = t.points[at].y;
            way = {t.points[at + 6].x - x, t.points[at + 6].y - y, 0};
        } else {
            const double off = 5.0 * (i % 2 ? -1 : 1);
            PilotOptions p;
            y = course.trackCentre(x) + off;
            way = {1, course.trackCentre(x + 1) - course.trackCentre(x), 0};
            p.lane = [this, off](double at) { return course.trackCentre(at) + off; };
            o.pilot = std::make_unique<Pilot>(course, i == 2 ? skills::intermediate : skills::expert, unsigned(i) + 5, p);
        }
        const Ground g = course.sample(x, y);
        o.sim.reset(g.point, onPlane(way, g.normal), speed);
        o.voice.placed();
    }
};
