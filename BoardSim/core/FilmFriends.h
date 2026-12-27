// The others in a filmed ride with friends: each from a kept ride of their own, seen as a player sees a friend, since all that is
// drawn has gone through Voice and Friend. Standard C++17, no engine dependency.
#pragma once
#include "Company.h"
#include "RideLog.h"
#include <memory>

namespace board {

class FilmFriends {
public:
    Company company;
    void add(RideLog log, int scarf, double late) {
        const int id = int(all_.size());
        all_.push_back(std::make_unique<One>());
        all_.back()->log = std::move(log);
        all_.back()->late = late;
        company.dye(id, scarf);
    }
    int count() const { return int(all_.size()); }
    // Before Company::step, for each step of the ride that is filmed. `time` is how far into that one it is, s.
    void step(double time, const Course& course) {
        for (size_t i = 0; i < all_.size(); ++i) {
            One& o = *all_[i];
            RideLog::Now n = o.log.at(time - o.late);
            const double off = course.height(n.s.pos.x, n.s.pos.y) - n.ground;
            if (course.paths.empty() && !n.s.airborne && std::fabs(off) < 0.3) n.s.pos.z += off;
            const auto bytes = o.voice.step(n.s, n.in, o.log.start.goofy != 0, time);
            if (!bytes.empty()) company.receive(int(i), bytes.data(), bytes.size(), time, true);
        }
    }

private:
    struct One { RideLog log; Voice voice{Voice::often}; double late = 0; };
    std::vector<std::unique_ptr<One>> all_;
};

}  // namespace board
