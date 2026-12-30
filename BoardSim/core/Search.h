// One of the group is under the snow of an avalanche, and the others look for them on foot and dig them out: where everybody is in
// each picture of that, how deep the lost one lies, and what they do when the scene doesn't say (Poses.h). The scene that goes with
// it says when, with its `act` lines. Standard C++17, no engine dependency.
#pragma once
#include "Riders.h"
#include "missions/Mission.h"
#include <cstring>

namespace board {

class Search {
public:
    // What a scene can ask for, in the order it happens. One that was skipped is made good by the next.
    enum Act { Looks, Finds, Digs, Bares, Pulls, Free };
    static constexpr const char* acts[] = {"found", "dig", "bare", "pull", "free"};  // Mission::acts

    static constexpr double back = 34;  // m before the end of the run, where the lost one lies: past the line it is out of the snow's reach
    static constexpr double beside = 3;

    Vec3 at, faces, eyes;  // the player, and what they look at
    Vec3 there;            // where the lost one is, on the snow
    rider::Animator::Grip grip;  // nobody's but the helper's and the lost one's

    void begin() { *this = {}; }
    int act() const { return act_; }
    static Vec3 from(double length) { return {length - back + looks[Me][0], beside + looks[Me][1], 0}; }

    // The pose of one of them where the scene names none.
    const char* poseOf(const std::string& name) const {
        for (const Held& h : held_) if (h.name == name) return h.pose;
        return nullptr;
    }

    // `asked` counts like Act. `who` are the ids of the cast in Riders.
    void update(int asked, const std::vector<int>& who, const Mission& mission, int seat, Riders& riders, const Course& course) {
        if (placed_ && asked <= act_) return;
        act_ = std::max(act_, asked);
        placed_ = true;
        const Mission::Avalanche& a = mission.avalanche;
        const double x = course.length - back;
        there = ground(course, x, course.trackCentre(x) + beside);
        course.burial.on = true; course.burial.at = there;
        course.burial.open = act_ < Digs ? 0 : act_ < Bares ? 0.35 : act_ < Free ? 0.8 : 1;
        held_.clear();
        int n = Others;
        for (size_t i = 0; i < who.size(); ++i) {
            const bool lost = int(i) == a.lost, partner = mission.cast[i].does == Cast::Learns;
            const int role = lost ? Lost : int(i) == a.finder ? Finder : int(i) == a.helper ? Helper : partner ? (seat == 1 ? Me : Mate) : n++;
            put(role, mission.cast[i].name, who[i], riders, course);
        }
        put(seat == 1 ? Mate : Me, "rider", -1, riders, course);
    }

private:
    enum Role { Lost, Finder, Helper, Mate, Me, Others, Roles };
    struct Held { std::string name; const char* pose; };
    std::vector<Held> held_;
    int act_ = Looks;
    bool placed_ = false;

    struct Place { double x, y; const char* pose; double deep; };
    static constexpr double looks[Roles][2] = {{0, 0}, {6.5, -5.5}, {-4.5, 6.5}, {10, 3}, {8.5, -0.5}, {-6.5, -5}};  // down the hill and to the right, from where they will be found
    // A step of the act for each of them. Everybody kneels round the hole, with room on the downhill side for the camera to look in.
    Place place(int role) const {
        static constexpr double ring[Roles][2] = {{0, 0}, {0.62, -0.72}, {-0.62, 0.74}, {0.70, 0.72}, {-0.05, 1.0}, {-0.72, -0.62}};
        switch (act_) {
            case Looks: { static constexpr const char* poses[Roles] = {"buried", "peers", "calls", "shades", "peers", "digs"}; return {looks[role][0], looks[role][1], poses[role], role == Lost ? 9.0 : 0.0}; }
            case Finds: if (role == Lost) return {0, 0, "buried", 1.86}; if (role == Finder) return {-0.55, -0.75, "kneels", 0};
                return {0.72 * looks[role][0], 0.72 * looks[role][1], "stands", 0};
            case Digs: case Bares: { static constexpr const char* poses[Roles] = {"buried", "digs", "scoops", "digs", "scoops", "digs"};
                return {1.1 * ring[role][0], 1.1 * ring[role][1], poses[role], role != Lost ? 0 : act_ == Digs ? 1.86 : 0.98}; }
            case Pulls: if (role == Lost) return {0, 0, "pulled", 0.50}; if (role == Helper) return {1.02, 0, "pulls", 0};
                return {1.6 * (role == Finder ? 0.3 : ring[role][0]), role == Finder ? -1.2 : 1.6 * ring[role][1], role == Finder ? "kneels" : "stands", 0};
            default: break;
        }
        // Out, and sitting in the snow, with whoever pulled still holding on to them.
        static constexpr double about[Roles][2] = {{0.35, 0}, {0.25, -1.15}, {1.42, 0}, {6.0, 3.8}, {4.7, 2.5}, {0.7, -2.5}};
        const char* poses[Roles] = {"sits", "kneels", "comforts", "stands", "stands", "clasps"};
        return {about[role][0], about[role][1], poses[role], 0};
    }
    static Vec3 ground(const Course& course, double x, double y) { return {x, y, course.height(x, y)}; }

    void put(int role, const char* name, int id, Riders& riders, const Course& course) {
        const Place p = place(role);
        held_.push_back({name, p.pose});
        const Vec3 spot = ground(course, there.x + p.x, there.y + p.y), up{0, 0, 1};
        const bool holding = act_ == Pulls || act_ >= Free, pair = holding && (role == Lost || role == Helper);
        // Both look at each other. In front of the lost one is down the hill, where the camera has room.
        Vec3 way = role == Lost ? Vec3{1, 0, 0} : there - spot, sees = there + up * (act_ < Bares ? 0.1 : act_ == Bares ? 0.7 : act_ == Pulls ? 1.0 : 0.75);
        if (act_ == Looks) { static constexpr double to[Roles][2] = {{1, 0}, {-0.5, 1}, {1, -0.4}, {-1, 0.5}, {-0.6, -1}, {0.6, 0.8}}; way = {to[role][0], to[role][1], 0}; sees = spot + way * 3 + up * (role == Helper || role == Mate ? 1.5 : 0.2); }
        if (role == Lost) sees = spot + Vec3{2, 0, 0} + up * 1.1;
        if (pair) sees = ground(course, there.x + (role == Lost ? place(Helper) : place(Lost)).x, there.y) + up * (role == Lost ? act_ == Pulls ? 1.6 : 1.0 : act_ == Pulls ? 1.1 : 0.75);
        rider::Animator::Grip hold;
        if (pair) {
            const double x = there.x + (act_ == Pulls ? 0.50 : 0.86), z = course.height(x, there.y) + (act_ == Pulls ? 0.95 : 0.52);
            const double left = role == Lost ? -0.06 : 0.06;
            hold.share = 1;
            hold.at = {Vec3{x, there.y + left, z}, Vec3{x, there.y - left, z}};
        }
        if (id < 0) { at = spot; faces = way; eyes = sees; return; }
        Part* part = riders.partOf(id);
        if (!part) return;
        part->afoot = true; part->gazes = true; part->eyes = sees; part->buried = p.deep; part->grip = hold;
        riders.put(id, spot, way);
    }
};

}  // namespace board
