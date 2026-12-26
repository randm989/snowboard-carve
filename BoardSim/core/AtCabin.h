// What happens at the cabin (Gem.h) halfway down a mission that finds it: where everybody stands, how the stone is picked up,
// and what that does to the room, to the snow outside and to how people move. The scene that goes with it says when, with its
// `act` lines. Standard C++17, no engine dependency.
#pragma once
#include "Cabin.h"
#include "missions/Mission.h"

namespace board {

class AtCabin {
public:
    // What a scene can ask for, in the order it happens. One that was skipped is made good by the next.
    enum Act { Outside, In, Lift, Out, Thaw, Acts };
    static constexpr const char* acts[] = {"in", "lift", "out", "thaw"};  // Mission::acts. It can wait for `cues`: "dark" and "falls"

    // A cabin's place, before its hill is there.
    static Cabin of(const Layout& l) {
        Cabin c;
        c.there = l.cabin.x > 0;
        c.at = {l.cabin.x, l.line(l.cabin.x) + l.cabin.y, 0};
        c.yaw = l.cabin.yaw;
        return c;
    }
    // Where the player stands: in front of the door and then before the stone. The second of two has the partner's place.
    static Vec3 before(int seat) { return seat == 1 ? Vec3{7.4, -0.9, 0} : Vec3{7.0, 0.5, 0}; }
    static Vec3 within(int seat) { return seat == 1 ? Vec3{-0.12, -0.86, 0} : Vec3{-0.50, 0.08, 0}; }

    int ones = 2;           // as Mission::ones
    int cue = 0;
    double hush = 1;        // how still the snow hangs outside, 0 to 1
    Vec3 at, faces;         // the player
    rider::Figure manner = rider::Animator::nothing();
    rider::Animator::Offer offer;  // the stone on their open palm

    void begin() { *this = {}; }

    // `act` as in Missions.h, `who` the ids of `cast` in Riders. The hill must be the one with the cabin.
    void update(const std::string& act, const std::vector<int>& who, const std::vector<Cast>& cast, int seat, bool goofy, Riders& riders, const Course& course, double dt) {
        int to = act_;
        for (int i = 0; i < Acts - 1; ++i) if (act == acts[i]) to = std::max(to, i + 1);
        since_ += dt;
        if (!placed_ || to != act_) {
            const bool moves = !placed_ || (to >= In) != (act_ >= In) || (to >= Out) != (act_ >= Out);
            if (to != act_) since_ = 0;
            act_ = to;
            placed_ = true;
            if (moves) stand(who, cast, seat, riders, course);
        }
        Cabin& c = course.cabin;
        Gem& gem = course.gem;
        const bool inside = act_ == In || act_ == Lift;
        c.inside = inside;
        c.boards = true;
        // They reach for it, it comes away, the light in it goes out, and what it had kept from being a drawing becomes one.
        const double t = act_ < Lift ? 0 : act_ > Lift ? 99 : since_;
        const double reach = ease(t / 1.2), taken = ease((t - 1.35) / 0.2), fades = ease((t - 1.9) / 1.3), turns = ease((t - 2.6) / 2.6);
        gem.shown = act_ < Out || seat == 0;
        gem.held = seat == 1 ? 0 : taken;
        gem.at = c.rests();
        if (seat == 1 && t > 2.3) gem.shown = false;  // it is in the other one's hand
        gem.glow = 1 - fades;
        c.real = inside ? 3.0 * (1 - turns) : 0;
        if (turns >= 1) c.real = 0;
        gem.turned = 0.35;
        ones = t > 2.6 ? 1 : 2;
        // Outside it goes on standing still for a while, and then time comes back a little at a time.
        if (act_ == Thaw) hush = 1 - ease(since_ / 9);
        cue = act_ == Thaw && since_ > 6 ? 2 : t > 5.6 ? 1 : 0;

        manner = rider::Animator::nothing();
        manner.headTurn = goofy ? 1.3 : -1.3;  // straight ahead, and not down the hill
        manner.hips.z = 0.05;
        manner.headForward = inside ? 0.28 : act_ >= Out ? 0.32 : 0.02;
        offer = {};
        if (seat != 1) {  // the hand is on it before it leaves the bowl, and carries it from there
            const double lifts = ease((t - 1.6) / 1.5);
            offer.takes = act_ >= Out ? 0 : reach; offer.from = c.rests();
            offer.share = lifts; offer.out = 0.85; offer.up = 1;
            manner.chestForward = act_ >= Out ? 0.12 : 0.42 * reach * (1 - lifts) + 0.12 * lifts;
            if (goofy) manner.chestTurn = 0.5 * reach * (1 - lifts);  // their right shoulder is the far one
        }
        for (size_t i = 0; i < who.size(); ++i) if (Part* p = riders.partOf(who[i])) {
            p->gazes = true;
            p->eyes = act_ < In ? c.out({2.8, 0.2, 1.5}) : inside ? c.rests() : at + Vec3{0, 0, 1.25};
        }
    }

private:
    int act_ = Outside;
    double since_ = 0;
    bool placed_ = false;

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

    // Where the others are, in the order they come: the partner, and the rest. In the room's axes, and what they face.
    void stand(const std::vector<int>& who, const std::vector<Cast>& cast, int seat, Riders& riders, const Course& course) {
        const Cabin& c = course.cabin;
        const bool inside = act_ == In || act_ == Lift;
        static constexpr double yard[][2] = {{8.1, 1.9}, {8.4, -2.2}, {6.7, 2.0}, {6.9, -2.4}}, room[][2] = {{1.05, 0.95}, {1.35, -0.55}, {-0.75, 1.15}, {-0.85, -1.35}}, ring[][2] = {{5.7, 2.0}, {5.4, -1.2}, {6.9, 2.5}, {6.1, -2.3}};
        const auto grounded = [&](const Vec3& p) { Vec3 v = c.out(p); v.z = course.height(v.x, v.y); return v; };
        const Vec3 door = c.out({2.7, 0, 0}), stone = c.out({Cabin::standAt, 0, 0});
        at = grounded(inside ? within(seat) : before(seat));
        const Vec3 mate = grounded(inside ? within(1 - seat) : before(1 - seat));
        // Afterwards they stand round whoever has it.
        const Vec3 holder = seat == 1 ? mate : at, middle = act_ >= Out ? grounded({6.0, 0.1, 0}) : inside ? stone : door;
        faces = middle - at; faces.z = 0;
        size_t n = 0;
        for (size_t i = 0; i < who.size(); ++i) {
            Part* p = riders.partOf(who[i]);
            if (!p) continue;
            const bool partner = cast[i].does == Cast::Learns;
            const double* spot = (inside ? room : act_ >= Out ? ring : yard)[n % 4];
            const Vec3 to = partner ? mate : grounded({spot[0], spot[1], 0});
            n += !partner;
            p->afoot = true;
            riders.put(who[i], to, (act_ >= Out && !partner ? holder : middle) - to);
        }
    }
};

}  // namespace board
