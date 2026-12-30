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
    enum Act { Outside, In, Reach, Lift, Out, Thaw, Acts };
    static constexpr const char* acts[] = {"in", "reach", "lift", "out", "thaw"};  // Mission::acts. It can wait for `cues`: "dark" and "falls"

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
    Vec3 at, faces, eyes;   // the player, and what they look at
    rider::Figure manner = rider::Animator::nothing();
    rider::Animator::Offer offer;  // the stone on their open palm

    bool returns = false;   // they bring it back, see below

    // What a scene can ask for when they do: everybody is in the room and it is in the player's hand, it lies where it was, it is turned as it was, and outside again.
    enum Back { Yard, Inside, Put, Right, Leave, Backs };
    static constexpr const char* backs[] = {"in", "put", "right", "leave"};  // and the one cue is "lit": its light has filled the room

    void begin() { *this = {}; }

    // `act` as in Missions.h, `who` the ids of `cast` in Riders. The hill must be the one with the cabin.
    void update(const std::string& act, const std::vector<int>& who, const std::vector<Cast>& cast, int seat, bool goofy, Riders& riders, const Course& course, double dt) {
        int to = act_;
        if (returns) { for (int i = 0; i < Backs - 1; ++i) if (act == backs[i]) to = std::max(to, i + 1); } else
        for (int i = 0; i < Acts - 1; ++i) if (act == acts[i]) to = std::max(to, i + 1);
        since_ += dt;
        if (lies_ >= 0) lies_ += dt;
        if (!placed_ || to != act_) {
            const int leaves = returns ? int(Leave) : int(Out);
            const bool moves = !placed_ || (to >= In) != (act_ >= In) || (to >= leaves) != (act_ >= leaves);
            if (to != act_) since_ = 0;
            if (to >= Put && act_ < Put) lies_ = 0;
            act_ = to;
            placed_ = true;
            if (moves) stand(who, cast, seat, riders, course);
        }
        Cabin& c = course.cabin;
        Gem& gem = course.gem;
        if (returns) { giveBack(who, seat, goofy, riders, course); return; }
        const bool inside = act_ >= In && act_ <= Lift;
        c.inside = inside;
        c.boards = true;
        // The hand is on it in one picture, and has it in the next (Missions::hold). Then, in real time, the light in it goes out, and
        // what it had kept from being a drawing becomes one.
        const double t = act_ < Lift ? 0 : act_ > Lift ? 99 : since_;
        const double fades = ease((t - 0.5) / 1.3), turns = ease((t - 1.2) / 2.6);
        gem.shown = act_ < Out || seat == 0;
        gem.held = seat != 1 && act_ >= Lift;
        gem.at = c.rests();
        if (seat == 1 && act_ >= Lift) gem.shown = false;  // it is in the other one's hand
        gem.glow = 1 - fades;
        c.real = inside ? 3.0 * (1 - turns) : 0;
        if (turns >= 1) c.real = 0;
        gem.turned = 0.35;
        ones = t > 1.2 ? 1 : 2;  // and that is when their scarves begin to move
        // Outside it goes on standing still for a while, and then time comes back a little at a time.
        if (act_ == Thaw) hush = 1 - ease(since_ / 9);
        cue = act_ == Thaw && since_ > 6 ? 2 : t > 4.2 ? 1 : 0;

        manner = rider::Animator::nothing();
        manner.headTurn = goofy ? 1.3 : -1.3;  // straight ahead, and not down the hill
        manner.hips.z = 0.05;
        manner.headForward = inside ? 0.28 : act_ >= Out ? 0.32 : 0.02;
        offer = {};
        if (seat != 1) {
            offer.takes = act_ == Reach; offer.from = c.rests();
            offer.share = act_ >= Lift; offer.out = act_ == Lift ? 0.85 : 0.6; offer.up = 1;
        }
        const Vec3 toes = faces * (1 / std::max(1e-6, length(faces)));
        eyes = act_ < In ? c.out({2.8, 0.2, 1.5}) : act_ < Lift ? c.rests() : seat == 1 ? at + faces + Vec3{0, 0, 1.2} : at + toes * 0.45 + Vec3{0, 0, 1.2};
        for (size_t i = 0; i < who.size(); ++i) if (Part* p = riders.partOf(who[i])) {
            p->gazes = true;
            p->eyes = act_ < In ? c.out({2.8, 0.2, 1.5}) : inside ? c.rests() : at + Vec3{0, 0, 1.25};
        }
    }

private:
    // The other way round: it leaves the hand, and in real time its light comes back, and round it the picture stops being ink. From then on people move
    // as they did on the first day. The snow outside never moves in all of this.
    double lies_ = -1;      // s since it was set down, or -1
    void giveBack(const std::vector<int>& who, int seat, bool goofy, Riders& riders, const Course& course) {
        Cabin& c = course.cabin;
        Gem& gem = course.gem;
        const bool inside = act_ == Inside || act_ == Put || act_ == Right, lies = act_ >= Put;
        const double grows = ease((lies_ - 0.5) / 2.4), rights = act_ < Right ? 0 : act_ > Right ? 1 : ease((since_ - 0.4) / 0.9);
        c.inside = inside;
        c.boards = true;
        c.real = inside ? 3.0 * grows : 0;
        gem.shown = act_ != Yard && (lies || seat != 1);
        gem.held = lies || seat == 1 ? 0 : 1;
        gem.at = c.rests();
        gem.glow = lies ? 0.35 + 0.65 * grows : 0.35;
        gem.turned = 1.15 - 0.8 * rights;
        ones = grows > 0.5 ? 2 : 1;
        hush = 1;
        cue = lies_ > 3.4 ? 1 : 0;
        manner = rider::Animator::nothing();
        manner.headTurn = goofy ? 1.3 : -1.3;
        manner.hips.z = 0.05;
        manner.headForward = inside ? 0.28 : 0.02;
        offer = {};
        if (seat != 1 && act_ == Inside) { offer.share = 1; offer.out = 0.85; offer.up = 1; }
        const Vec3 door = c.out({2.8, 0.2, 1.5}), toes = faces * (1 / std::max(1e-6, length(faces))), palm = seat == 1 ? at + faces + Vec3{0, 0, 1.2} : at + toes * 0.45 + Vec3{0, 0, 1.2};
        eyes = !inside ? door : lies ? c.rests() : palm;
        for (int id : who) if (Part* p = riders.partOf(id)) { p->gazes = true; p->eyes = !inside ? door : lies ? c.rests() : at + Vec3{0, 0, 1.25}; }
    }
    int act_ = Outside;
    double since_ = 0;
    bool placed_ = false;

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

    // Where the others are, in the order they come: the partner, and the rest. In the room's axes, and what they face.
    void stand(const std::vector<int>& who, const std::vector<Cast>& cast, int seat, Riders& riders, const Course& course) {
        const Cabin& c = course.cabin;
        const bool inside = act_ >= In && act_ <= Lift, after = !returns && act_ >= Out;
        static constexpr double yard[][2] = {{7.6, 3.3}, {7.8, -3.9}, {6.6, 1.9}, {6.9, -2.3}}, room[][2] = {{1.05, 0.95}, {1.35, -0.55}, {-0.75, 1.15}, {-0.85, -1.35}}, ring[][2] = {{5.7, 2.0}, {5.4, -1.2}, {6.9, 2.5}, {6.1, -2.3}};
        const auto grounded = [&](const Vec3& p) { Vec3 v = c.out(p); v.z = course.height(v.x, v.y); return v; };
        const Vec3 door = c.out({2.7, 0, 0}), stone = c.out({Cabin::standAt, 0, 0});
        at = grounded(inside ? within(seat) : before(seat));
        const Vec3 mate = grounded(inside ? within(1 - seat) : before(1 - seat));
        // Afterwards they stand round whoever has it.
        const Vec3 holder = seat == 1 ? mate : at, middle = after ? grounded({6.0, 0.1, 0}) : inside ? stone : door;
        faces = middle - at; faces.z = 0;
        size_t n = 0;
        for (size_t i = 0; i < who.size(); ++i) {
            Part* p = riders.partOf(who[i]);
            if (!p) continue;
            const bool partner = cast[i].does == Cast::Learns;
            const double* spot = (inside ? room : after ? ring : yard)[n % 4];
            const Vec3 to = partner ? mate : grounded({spot[0], spot[1], 0});
            n += !partner;
            p->afoot = true;
            riders.put(who[i], to, (after && !partner ? holder : middle) - to);
        }
    }
};

}  // namespace board
