// Rumble: what a controller's two motors play while riding. Standard C++17, no engine or controller dependency.
// It only reads the simulation.
//
// Shaking that goes on soon says nothing and gets on the nerves, so a thing that happens is one hit:
//   a track    crossing somebody's track is a blip. Tracks close behind one another, and riding along one, are the
//              same blip: there is no other until the snow has been smooth for a moment
//   the land   one knock as it starts to move (Fold.h), and nothing while it goes on
//   a pump     a firm knock when it pays, a faint flutter when it costs speed
//   a stomp    one heavy knock
//   dynamite   the thump that Blasts.h gives, which dies away by itself
// Only danger goes on for as long as it lasts: a lost balance, an edge that catches, a buried nose.
#pragma once
#include "BoardSim.h"

namespace board {

class Rumble {
public:
    double heavy = 0, light = 0;  // the slow motor and the quick one, 0 to 1

    double trackFrom = 0.15;   // Snow::jolt that is worth a blip
    double trackTime = 0.06;   // length of one, s
    double trackMost = 0.5;    // strength of the hardest
    double trackRest = 0.25;   // smooth snow before there can be another, s
    double landFrom = 0.15;    // Ambience::shaking at which the land has let go
    double landTime = 0.16;    // length of its knock, s
    double landMost = 0.7;     // strength of it
    double landRest = 2.0;     // stillness before there can be another, s

    double pumpMost = 0.55;    // strength of a pump that pays
    double stompMost = 0.9;

    void reset() { heavy = light = 0; track_ = land_ = pump_ = miss_ = stomp_ = {}; }

    // `jolt` is Snow::jolt, `shaking` Ambience::shaking and `thump` Blasts::thump. Once a picture.
    void update(const State& s, double jolt, double shaking, double thump, double dt) {
        const bool up = s.fall == Fall::None, caught = up && s.catching;
        const double nose = noseWarning(s), strain = caught ? 1 : up && s.strain > 0.6 ? std::min(1.0, s.strain - 0.4) : 0;
        const double track = track_.play(up ? jolt : 0, trackFrom, trackTime, trackRest, dt) * trackMost;
        const double land = land_.play(up ? shaking : 0, landFrom, landTime, landRest, dt) > 0 ? landMost : 0;
        const double pump = pump_.play(up ? s.timing() : 0, 0.4, 0.09, 0.15, dt) * pumpMost, miss = miss_.play(up ? std::max(-s.timing(), std::fabs(s.missed)) : 0, 0.4, 0.07, 0.15, dt) * 0.3;
        const double stomp = stomp_.play(up ? s.stomp : 0, 0.3, 0.14, 0.1, dt) * stompMost;
        light = std::max({strain, miss, 0.3 * pump, 0.5 * stomp, 0.3 * nose, 0.6 * track, 0.3 * land, 0.8 * thump});
        heavy = caught ? light : std::max({0.7 * nose, track, land, thump, pump, stomp});
    }

private:
    // One hit for something that starts, however long it lasts.
    struct Hit {
        double left = 0, quiet = 0, hardest = 0;
        bool ready = true;
        double play(double level, double from, double time, double rest, double dt) {
            left = std::max(0.0, left - dt);
            quiet = level > 0.5 * from ? 0 : quiet + dt;
            if (quiet >= rest) ready = true;
            if (ready && level > from) left = time, hardest = 0, ready = false;
            hardest = std::max(hardest, std::min(1.0, level));
            return left > 0 ? 0.4 + 0.6 * hardest : 0;  // the least of it is still to be felt
        }
    } track_, land_, pump_, miss_, stomp_;
};

}  // namespace board
