// Places where time runs slowly for loose snow, down to a standstill: what flies there slows, hangs in the air and later goes on as if
// nothing had been. A place can also turn it round, and then loose snow leaves the ground and rises. Only the snow's own time is touched, never its speed. The ride knows nothing of it.
//
// Snow.h asks `pace` for every grain, and whoever else throws snow about asks the same. Each owner has a list of its own and
// changes it when it likes, so that several can overlap. Snow::reset empties all of them.
#pragma once
#include "BoardSim.h"
#include <algorithm>
#include <array>
#include <vector>

namespace board {

class Stillness {
public:
    struct Spot {
        Vec3 at;
        double inner = 5, outer = 9;  // m: as still as it gets up to `inner`, and nothing of it past `outer`
        double strength = 1;          // 0 leaves time alone, 1 stops it
        bool own = false;             // only for the snow it threw up itself (Grain::blown). What boards throw there falls as ever
        double back = 0;              // where it is stillest, how fast time runs backwards instead of standing still: 1 is as fast as ever
    };
    enum Owner { Blasting, Place, Owners };  // Blasts.h, and whatever a place on the hill does by itself
    std::array<std::vector<Spot>, Owners> of;

    // Somebody who moves through it takes time with them: snow round them flies as ever, so what a board throws up slows only
    // once they have gone by, and they leave a hole in snow that hangs.
    Vec3 mover;
    double stirs = 0;                 // m round `mover`

    void reset() { for (auto& all : of) all.clear(); stirs = 0; }
    bool any() const { for (const auto& all : of) if (!all.empty()) return true; return false; }

    bool rises() const { for (const auto& all : of) for (const Spot& s : all) if (s.strength * (1 + s.back) > 1) return true; return false; }

    // How fast time runs there, 0 to 1, for whatever can't go backwards.
    double pace(const Vec3& p, bool blown = false) const { return std::max(0.0, flow(p, blown)); }
    // The same for loose snow, which rises where it is below 0. `alone`: whatever the mover does to it, as for falling snow, which is asked for at the eye
    // and must not change with how near a camera comes.
    double flow(const Vec3& p, bool blown = false, bool alone = false) const {
        double least = 1;
        for (const auto& all : of) for (const Spot& s : all) {
            if (s.own && !blown) continue;
            const double t = 1 - ease((length(p - s.at) - s.inner) / std::max(0.01, s.outer - s.inner));
            least = std::min(least, 1 - t * std::max(0.0, std::min(1.0, s.strength)) * (1 + s.back));
        }
        if (least >= 1 || stirs <= 0 || alone) return least;
        const double by = stirred(p);
        return least < 0 ? by + (1 - by) * least : std::max(least, by);
    }
    // How much of it whoever moves has taken along, 0 to 1.
    double stirred(const Vec3& p) const { return stirs <= 0 ? 0 : 1 - ease((length(p - mover) / stirs - 0.6) / 0.4); }

private:
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};

}  // namespace board
