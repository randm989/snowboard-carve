// Sends scripted riders down a level and says in words how it went, for whoever made the level and the language model that
// helps them: whether it can be ridden, where people fall and how, and what of it nobody would notice.
// It takes about a second and touches nothing but its own copy, so a host can run it away from the main thread.
// The riders know lines, banks, jumps and trees. How a level feels, they don't know. Standard C++17, no engine dependency.
#pragma once
#include "Guide.h"
#include "PathRider.h"
#include "Pilot.h"
#include <map>

namespace board {

class LevelCheck {
public:
    std::string verdict;  // a few words, for the menu
    std::string report;   // all of it

    // `stop` is asked now and then, for a host that is closing.
    static LevelCheck of(const OwnLevel& own, const std::function<bool()>& stop = {}) {
        LevelCheck c;
        asked() = &own;
        c.report = "# " + (own.title.empty() ? own.key : own.title) + "\n\n";
        if (!own.wrong.empty()) {
            c.verdict = "Can't be ridden yet";
            c.report += "The game can't read this level yet. Put these right:\n\n";
            for (const std::string& w : own.wrong) c.report += "- " + w + "\n";
            return c;
        }
        Course course(own.level.id, own.layout, 1);
        for (size_t i = 0; i < own.layout.charges.size(); ++i) if (own.layout.charges[i].pit > 0) course.blow(i);  // a hole is there by the time a player gets to it
        c.ride(own, course, stop);
        return c;
    }

private:
    static constexpr double dt = 1.0 / 120;
    static constexpr int rides = 12;
    struct Passed { double x, y; bool up; };  // ten times a second
    struct Run { std::vector<char> took; bool done = false, stuck = false; Fall fall = Fall::None; double t = 0, x = 0, off = 0, speed = 0, top = 0, air = 0, longest = 0; std::string hit; std::vector<Passed> way; };
    struct Who { const char* name; Skill skill; bool handsOff; int down = 0; std::vector<Run> runs; };

    static const char* fell(Fall f) {
        switch (f) {
        case Fall::WashedOut: return "leaned too far and slid out";
        case Fall::OverEdged: return "were thrown to the outside of a turn";
        case Fall::CaughtEdge: return "caught an edge";
        case Fall::Crumpled: return "landed or hit a bump too hard for their legs";
        case Fall::Collided: return "ran into something";
        case Fall::OverNose: return "went over the nose";
        default: return "stopped and couldn't get going again";
        }
    }
    static const OwnLevel*& asked() { static thread_local const OwnLevel* own = nullptr; return own; }
    static std::string at_(double x) { return whole(asked() ? asked()->told(x) : x); }  // a place down the hill, as the file counts it
    static std::string whole(double v) { return std::to_string(int(std::lround(v))); }
    static std::string tenth(double v) { char t[32]; std::snprintf(t, sizeof t, "%.1f", v); return t; }

    static Run once(const Course& c, const Guide& guide, const Who& who, unsigned seed) {
        auto luck = [n = seed * 2654435761u + 5u]() mutable { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; };
        luck();
        const Ground at = c.sample(0, c.startY + luck() * std::min(2.0, c.trackHalf(0) * 0.3));
        const double aim = 0.1 * luck(), push = luck();
        BoardSim b;
        b.reset(at.point, onPlane({1, aim, 0}, at.normal), 2 + push);
        PilotOptions o;
        o.handsOff = who.handsOff;
        Pilot pilot(c, who.skill, seed, o);
        Run r;
        const State& s = b.s;
        double still = 0, up = 0, before = 0;
        // Along the line that a 3D model says it is ridden by, somebody else steers, who doesn't mind which way is up.
        PathRider climber;
        climber.habits.aside = 0.8 * luck();
        size_t next = 0;
        r.took.assign(guide.count(), 0);
        const auto hands = [&]() -> Input {
            const Input usual = pilot(s, dt);
            for (; !who.handsOff && next < guide.count(); ++next) {
                const Vec3 in = guide.pointAt(next, 0, 0), out = guide.pointAt(next, guide.lengthOf(next), 0);
                const Paths::Spot on = guide.nearest(s.pos, next);
                const bool there = on.path == int(next) && on.high < 3;
                if (!r.took[next]) {
                    if (s.pos.x < in.x - 45 || std::fabs(in.y - c.trackCentre(in.x)) > c.trackHalf(in.x)) return usual;
                    if (!there && s.pos.x > in.x + 4) continue;  // missed it
                    if (there && on.along > 3) r.took[next] = 1;
                } else if ((there && on.along > guide.lengthOf(next) - 2) || (!there && !s.airborne && length(s.pos - out) < 25 && s.pos.x > out.x)) { r.took[next] = 2; continue; }
                if (size_t(climber.path) != next) { climber.path = int(next); climber.along = 0; }
                return climber.ride(s, b.tune, c, guide, dt);
            }
            return usual;
        };
        for (; r.t < std::max(240.0, c.length / 4) && s.pos.x < c.length && s.fall == Fall::None && still < 12; r.t += dt) {
            before = length(s.vel);
            { const Input in = hands(); b.step(in, c.beneath(s), c, dt); }
            r.top = std::max(r.top, length(s.vel));
            still = length(s.vel) < 0.4 ? still + dt : 0;
            up = s.airborne ? up + dt : 0;
            if (int(r.t * 10) != int((r.t + dt) * 10)) r.way.push_back({s.pos.x, s.pos.y, s.airborne});
            r.air += s.airborne ? dt : 0;
            r.longest = std::max(r.longest, up);
            if (c.under(s.pos.x, s.pos.y, s.pos.z) > 2) { r.fall = Fall::Collided; break; }  // over an edge that nobody comes back from
        }
        if (s.fall != Fall::None) r.fall = s.fall;
        r.done = r.fall == Fall::None && s.pos.x >= c.length;
        r.stuck = r.fall == Fall::None && !r.done;
        r.x = s.pos.x;
        r.off = s.pos.y - c.trackCentre(s.pos.x);
        r.speed = before;
        if (r.fall == Fall::Collided) r.hit = struck(c, s.pos.x, s.pos.y);
        return r;
    }

    // What stands closest to where somebody ran into something.
    static std::string struck(const Course& c, double x, double y) {
        double least = 3;
        std::string what;
        const auto try_ = [&](double x0, double x1, double y0, double y1, const std::string& name) {
            const double d = std::hypot(std::max({x0 - x, x - x1, 0.0}), std::max({y0 - y, y - y1, 0.0}));
            if (d < least) { least = d; what = name; }
        };
        for (const Feature& f : c.features) {
            static const char* const names[] = {"the side of a kicker", "the side of a kicker", "the side of a box", "bare rock", "a tree", "the side of a rail", "a boulder", "a fallen tree"};
            try_(f.x0, f.x1, f.y0, f.y1, names[f.kind]);
        }
        if (!what.empty() && least < 1.2) return what;
        for (const FlowJump& j : c.jumps()) try_(j.lip - j.shape.run, j.lip + j.shape.back(), j.y - j.half - j.side, j.y + j.half + j.side, "the side of the jump at " + at_(j.lip));
        for (const Table& t : c.tables()) try_(t.x0, t.foot, t.y - t.half - t.side, t.y + t.half + t.side, "the side of the tabletop at " + at_(t.lip));
        for (const Ledge& e : c.ledges()) try_(e.x - e.run, e.x + 3, e.y0 - 1, e.y1 + 1, "the side or the foot of the cliff at " + at_(e.x));
        return what;
    }

    // Whether those who take a side trail get back from it, and where the others fall.
    static std::string beside(const Course& c) {
        std::string s;
        for (const Way& w : c.ways()) {
            const auto on = [&](double x) { return x > w.x0 && x < w.x1; };
            const double from = std::max(0.0, w.x0 - 40), to = std::min(w.x1 + 30, c.length);
            s += std::string("- ") + w.name + ":";
            std::map<int, int> fell;
            for (const auto& [name, skill] : {std::pair<const char*, Skill>{"middling rider", skills::intermediate}, {"expert", skills::expert}}) {
                int back = 0;
                double took = 0;
                for (int seed = 1; seed <= rides; ++seed) {
                    PilotOptions o;
                    o.lane = o.middle = [&](double x) { return on(x) ? w.line(x) : c.trackCentre(x); };
                    o.wide = [&](double x) { return on(x) ? w.half(x) : c.trackHalf(x); };
                    const double y = c.trackCentre(from) + 0.3 * (seed % 5 - 2);
                    const Ground at = c.sample(from, y);
                    BoardSim b;
                    b.reset(at.point, onPlane({1, 0, 0}, at.normal), 8);
                    Pilot pilot(c, skill, unsigned(seed), o);
                    double t = 0;
                    for (; t < 200 && b.s.fall == Fall::None && b.s.pos.x < to; t += dt) b.step(pilot(b.s, dt), c.beneath(b.s), c, dt);
                    if (b.s.fall == Fall::None && b.s.pos.x >= to) { ++back; took += t; } else ++fell[int(b.s.pos.x / 25)];
                }
                s += std::string(" ") + std::to_string(back) + " of " + std::to_string(rides) + " " + name + "s got back" + (back ? " in about " + whole(took / back) + " s" : "") + ",";
            }
            s.back() = '.';
            const auto most = std::max_element(fell.begin(), fell.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            if (most != fell.end() && most->second > 2) s += " Most falls were at about x " + at_(most->first * 25 + 12) + ".";
            s += "\n";
        }
        return s;
    }

    // Which of the things that were built got used, and by how many of the riders who came that far.
    static std::string used(const Course& c, const std::vector<Who>& all) {
        std::string s;
        int said = 0;
        const auto count = [&](const std::string& what, double x0, double x1, const auto& line, const auto& half) {
            int came = 0, on = 0;
            for (const Who& w : all) if (!w.handsOff) for (const Run& r : w.runs) {
                bool here = false, over = false;
                for (const Passed& p : r.way) if (p.x > x0 && p.x < x1) { here = true; over = over || std::fabs(p.y - line(p.x)) < half(p.x); }
                came += here; on += over;
            }
            if (++said <= 20) s += "- " + what + ": " + (came ? std::to_string(on) + " of the " + std::to_string(came) + " who came that far" : "nobody came that far") + "\n";
        };
        const auto flat = [](double v) { return [v](double) { return v; }; };
        for (const FlowJump& j : c.jumps()) count("the jump at " + at_(j.lip), j.lip - 2, j.lip + 1, flat(j.y), flat(j.half));
        for (const Table& t : c.tables()) count("the tabletop at " + at_(t.lip), t.lip - 2, t.lip + 1, flat(t.y), flat(t.half));
        for (const Quarter& q : c.quarters()) count((q.faces ? "the quarter pipe at " : "the spine jump at ") + at_(q.x0), q.x0 + q.grow, q.x1 - q.sink, [&](double x) { return q.y + c.route(x) + q.lean * (x - (q.x0 + q.x1) / 2) + q.faces * 1.5; }, flat(q.faces ? 2.5 : 1.0));
        for (const Ledge& e : c.ledges()) count("the cliff at " + at_(e.x), e.x - 1, e.x + 2, flat((e.y0 + e.y1) / 2), flat((e.y1 - e.y0) / 2 - 1));
        for (const Feature& f : c.features) if (f.kind == Feature::Box || f.kind == Feature::Rail) count(std::string(f.kind == Feature::Box ? "the box at " : "the rail at ") + at_(f.x0), f.x0, f.x1, [&f](double x) { return f.middle(x); }, flat(f.bend ? f.metalHalf() : (f.y1 - f.y0) / 2));
        for (const Way& w : c.ways()) count(std::string(w.name), (w.x0 + w.x1) / 2 - 5, (w.x0 + w.x1) / 2 + 5, w.line, w.half);
        return s;
    }

    void ride(const OwnLevel& own, const Course& c, const std::function<bool()>& stop) {
        std::vector<Who> all = {{"beginner", skills::beginner, false, 0, {}}, {"middling rider", skills::intermediate, false, 0, {}}, {"expert", skills::expert, false, 0, {}}, {"rider who does nothing", skills::expert, true, 0, {}}};
        const Guide guide(c);
        for (Who& w : all) for (int i = 0; i < rides; ++i) {
            if (stop && stop()) return;
            w.runs.push_back(once(c, guide, w, unsigned(i + 1)));
            w.down += w.runs.back().done;
        }
        double drop = c.bare(0, c.trackCentre(0)) - c.bare(c.length, c.trackCentre(c.length)), steepest = -90, where = 0;
        for (double x = 0; x < c.length; x += 2) if (c.pitchAt(x) > steepest) { steepest = c.pitchAt(x); where = x; }
        const bool moves = !c.fold.empty();
        const Who &middling = all[1], &expert = all[2], &idle = all[3];
        verdict = expert.down * 4 >= 3 * rides ? "Test riders get down it" : expert.down + middling.down > 0 ? "Hard: test riders often fall" : "No test rider got down it";

        report += verdict + ".\n\n" + at_(c.length) + " m long, " + whole(drop) + " m down, " + tenth(std::atan2(drop, c.length) * 57.29578) + " degrees steep on average and " + tenth(steepest) + " at the steepest (" + at_(where) + " m).\n\n";
        report += "## How the riders did\n\nEach kind of rider went " + std::to_string(rides) + " times. They are scripted: compare one version of your level with the next, and don't read these as how people will do.\n\n";
        for (const Who& w : all) {
            std::vector<double> times;
            double top = 0, longest = 0;
            for (const Run& r : w.runs) { if (r.done) times.push_back(r.t); top = std::max(top, r.top); longest = std::max(longest, r.longest); }
            std::sort(times.begin(), times.end());
            report += std::string("- ") + w.name + ": " + std::to_string(w.down) + " of " + std::to_string(rides) + " got down";
            if (!times.empty()) report += ", in about " + whole(times[times.size() / 2]) + " s";
            report += ", " + whole(top * 3.6) + " km/h at most";
            if (longest > 0.35) report += ", up to " + tenth(longest) + " s in the air";
            report += "\n";
        }
        report += "\n## Where they fell\n\n";
        struct Trouble { int count = 0; double x = 0, off = 0, speed = 0; std::map<int, int> how; std::map<std::string, int> into; std::map<std::string, int> who; };
        std::map<int, Trouble> spots;
        for (const Who& w : all) if (!w.handsOff) for (const Run& r : w.runs) if (!r.done) {
            Trouble& s = spots[int(r.x / 20)];
            ++s.count; s.x += r.x; s.off += r.off; s.speed += r.speed;
            ++s.how[int(r.fall)]; if (!r.hit.empty()) ++s.into[r.hit]; ++s.who[w.name];
        }
        std::vector<const Trouble*> worst;
        for (const auto& [at, s] : spots) if (s.count > 1) worst.push_back(&s);
        std::sort(worst.begin(), worst.end(), [](const Trouble* a, const Trouble* b) { return a->count > b->count; });
        if (worst.size() > 8) worst.resize(8);
        if (worst.empty()) report += spots.empty() ? "Nobody fell.\n" : "Nowhere more than once.\n";
        for (const Trouble* s : worst) {
            const double x = s->x / s->count, off = s->off / s->count;
            const auto most = std::max_element(s->how.begin(), s->how.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            report += "- " + std::to_string(s->count) + " at about x " + at_(x) + ", " + place(c, x, off) + ", at " + whole(s->speed / s->count * 3.6) + " km/h. Most " + fell(Fall(most->first)) + ".";
            if (!s->into.empty()) { const auto thing = std::max_element(s->into.begin(), s->into.end(), [](const auto& a, const auto& b) { return a.second < b.second; }); report += " Most often it was " + thing->first + "."; }
            for (const auto& [name, n] : s->who) report += " " + std::string(name) + ": " + std::to_string(n) + ".";
            const std::string by = beside(c, x);
            if (!by.empty()) report += " Around there: " + by + ".";
            report += "\n";
        }

        if (const std::string what = used(c, all); !what.empty()) report += "\n## Who used what\n\nThe riders follow the middle of the run and don't go looking for things, so a low number only means that it lies off their way.\n\n" + what;

        if (const std::string what = beside(c); !what.empty()) report += "\n## Down the side trails\n\nOther riders were sent into each of these on purpose, from just above it, and had to be back on the run at its end.\n\n" + what;

        if (!own.layout.models.empty()) report += "\n## Pieces from 3D models\n\n" + pieces(own, c, guide, all);

        std::vector<std::string> notes;
        const auto note = [&](const std::string& s) { notes.push_back(s); };
        if (idle.down > rides / 3 && own.level.rating != Rating::Green && own.level.rating != Rating::Park) note("A rider who touches nothing gets down " + std::to_string(idle.down) + " of " + std::to_string(rides) + " times. Give them a reason to turn: bends with \"line\" or \"winding\", trees, or a \"tilt\".");
        if (expert.down == 0) note("Not even an expert gets down. Start with the first spot above, or take things out until somebody does.");
        if (own.level.rating == Rating::Green && all[0].down * 2 < rides) note("It is signed green, and most beginners don't get down.");
        double flat = 0, from = 0;
        for (double x = 20; x < c.length - 30; x += 2) if (c.pitchAt(x) < 3.5) { if (flat == 0) from = x; flat += 2; } else { if (flat >= 30) note("It is nearly flat from " + at_(from) + " to " + at_(x) + " m, so whoever is slow gets stuck. Boards stop below about 4 degrees."); flat = 0; }
        for (double x = 20; x < c.length - 20; x += 5) if (c.trackHalf(x) < 2.2) { note("At " + at_(x) + " m the run is less than 4.5 m wide."); break; }
        if (c.sections.empty()) note("There are no \"hints\", so nobody is told anything on the way.");
        double straight = 0, at = 0;
        for (double x0 = 0; x0 < c.length; x0 += 10) for (double side : {-0.9, 0.0, 0.9}) {
            const double y = c.trackCentre(x0) + side * c.trackHalf(x0);
            double least = -9, most = 9, x = x0 + 2;
            for (; x < c.length; x += 2) { least = std::max(least, (c.trackCentre(x) - c.trackHalf(x) - y) / (x - x0)); most = std::min(most, (c.trackCentre(x) + c.trackHalf(x) - y) / (x - x0)); if (least > most) break; }
            if (x - x0 > straight) { straight = x - x0; at = x0; }
        }
        if (straight > 0.85 * c.length && own.level.rating != Rating::Park && !moves) note("One straight line from " + at_(at) + " m stays on the run for " + whole(straight) + " m. Real runs wind: see \"winding\".");
        if (moves) note("The ground moves here. The riders ride where it ends up and can't judge what it looks like.");
        report += "\n## Worth a look\n\n";
        if (notes.empty()) report += "Nothing else stood out.\n";
        for (const std::string& n : notes) report += "- " + n + "\n";
    }

    // Where the faces along a line turn most at once, and by how many degrees.
    static std::pair<double, double> kink(const Course& c, const Guide& guide, size_t i) {
        std::pair<double, double> worst{0, 0};
        Vec3 was{};
        for (double at = 0; at < guide.lengthOf(i); at += 0.1) {
            Vec3 on, along, right, up;
            guide.frameAt(i, at, on, along, right, up);
            const Meshes::Hit h = c.models.ray(on + up * 0.5, up * -1.0, 1);
            const Vec3 n = h.tri >= 0 ? c.models.skin()[size_t(h.tri)].n : Vec3{};
            if (dot(n, up) < 0.5) continue;  // the edge it starts at
            if (length(n) > 0.5 && length(was) > 0.5) if (const double turn = std::acos(std::min(1.0, dot(n, was))) * 57.29578; turn > worst.second) worst = {at, turn};
            was = n;
        }
        return worst;
    }

    // What to know about the pieces, and who rode the lines in them.
    static std::string pieces(const OwnLevel& own, const Course& c, const Guide& guide, const std::vector<Who>& all) {
        std::string s;
        std::map<std::string, bool> said;
        for (const PlacedModel& m : own.layout.models) if (!said[m.file]) {
            said[m.file] = true;
            s += "- " + m.file + ": " + std::to_string(m.shape->skin.size()) + " triangles" + (m.shape->closed ? "" : ". It has open edges, so its faces can only be ridden from the side they face") + ".\n";
            for (const std::string& n : m.shape->notes) s += "- " + m.file + ": " + n + ".\n";
        }
        if (guide.count() == 0) s += "- None of them has a line in it, so the riders only steer round them. Draw the way through as a line of edges in the model, and they follow it.\n";
        for (size_t i = 0; i < guide.count(); ++i) {
            const Vec3 from = guide.pointAt(i, 0, 0);
            int came = 0, over = 0;
            for (const Who& w : all) for (const Run& r : w.runs) if (r.took[i]) { ++came; over += r.took[i] == 2; }
            s += "- The line that starts at x " + whole(from.x) + ", " + whole(guide.lengthOf(i)) + " m long: " + std::to_string(over) + " of the " + std::to_string(came) + " who took it got to its end.\n";
            if (guide.loose(i) >= 0) s += "- That line hangs in the air from " + whole(guide.loose(i)) + " m on. It has to lie on what is ridden.\n";
            if (const auto [at, turn] = kink(c, guide, i); turn > 30) s += "- " + whole(at) + " m along it the surface turns by " + whole(turn) + " degrees from one face to the next, which can throw a rider. Shorter faces make a curve smooth.\n";
            for (double at = 0; at < guide.lengthOf(i); at += 0.5) {
                Vec3 on, along, right, up;
                guide.frameAt(i, at, on, along, right, up);
                const Meshes::Hit roof = c.models.ray(on + up * 0.3, up, 1.5);
                if (roof.tri >= 0 && roof.front) { s += "- " + whole(at) + " m along it there is only " + tenth(roof.away + 0.3) + " m of room over the snow. A rider needs 1.8 to stand up in.\n"; break; }
                if (c.bare(on.x, on.y) > on.z + 1.5 && !c.undug(on + Vec3{0, 0, 0.5})) { s += "- " + whole(at) + " m along it the line goes under the hill, where nothing was taken out. It needs a closed body named \"cut\" around that part.\n"; break; }
            }
        }
        return s;
    }

    static double bend(const Course& c, double x) { return (c.trackCentre(x + 8) - 2 * c.trackCentre(x) + c.trackCentre(x - 8)) / 64; }
    static std::string place(const Course& c, double x, double off) {
        const double out = std::fabs(off) - c.trackHalf(x);
        const char* const side = off < 0 ? "left" : "right";
        if (out > 0.5) return whole(std::max(1.0, out)) + " m outside the " + side + " edge of the run";
        return whole(std::fabs(off)) + " m " + side + " of the middle";
    }

    // What was built near there, so that nobody has to look it up.
    static std::string beside(const Course& c, double x) {
        std::string s;
        const auto add = [&](const std::string& what) { if (s.size() < 160) s += (s.empty() ? "" : ", ") + what; };
        for (const FlowJump& j : c.jumps()) if (x > j.lip - j.shape.run && x < j.lip + j.shape.back() + 15) add("a jump at " + at_(j.lip));
        for (const Table& t : c.tables()) if (x > t.x0 && x < t.foot + 20) add("a tabletop at " + at_(t.lip));
        for (const Quarter& q : c.quarters()) if (x > q.x0 && x < q.x1 + 10) add((q.faces ? "a quarter pipe at " : "a spine jump at ") + at_(q.x0));
        for (const Ledge& e : c.ledges()) if (x > e.x - 5 && x < e.x + 15) add("a cliff at " + at_(e.x));
        for (const Notch& n : c.notches()) if (x > n.x - 5 && x < n.x + n.gap + 15) add("a gap at " + at_(n.x));
        for (const Brink& b : c.brinks()) if (x > b.x0 && x < b.x1) add(std::string("an open edge on the ") + (b.side > 0 ? "right" : "left"));
        for (const Bit& b : c.bits()) if (x > b.x - 5 && x < b.x + b.after() + 10) { add(std::string("a small feature (") + Bit::called(b.kind) + ") at " + at_(b.x)); }
        for (const Feature& f : c.features) if (f.kind == Feature::Box || f.kind == Feature::Rail) if (x > f.x0 - 8 && x < f.x1 + 10) add(std::string(f.kind == Feature::Box ? "a box" : "a rail") + " at " + at_(f.x0));
        for (const Charge& q : c.charges()) if (std::fabs(x - q.x) < q.reach() + 5) add("a blast at " + at_(q.x));
        // The bend that they came out of is as likely to blame as the one they are in.
        double sharpest = 0.012, where = 0;
        for (double at = std::max(8.0, x - 40); at <= x + 4; at += 2) { const double turn = std::fabs(bend(c, at)); if (turn > sharpest) { sharpest = turn; where = at; } }
        if (where > 0) add(std::string("a bend at ") + at_(where) + " where the run turns to the rider's " + (bend(c, where) > 0 ? "right" : "left"));
        add("the run is " + whole(2 * c.trackHalf(x)) + " m wide and " + whole(c.pitchAt(x)) + " degrees steep");
        return s;
    }
};

}  // namespace board
