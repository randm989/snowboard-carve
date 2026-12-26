// The part of filming that needs no Unreal: makes scripted rides, says what happens in a ride, and checks a film script.
// See README.md beside this. From the repository root:
//   g++ -std=c++20 -O2 -IBoardSim/core Film/film.cpp -o BoardSim/build/film
#include "Film.h"
#include "Pilot.h"
#include "RideCamera.h"
#include "RiderPose.h"
#include "StandIn.h"
#include "TrailRider.h"
#include <cstdio>
using namespace board;

constexpr double dt = 1.0 / RideLog::perSecond;

static std::vector<uint8_t> bytes(const std::string& path) {
    std::vector<uint8_t> all;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        uint8_t part[65536];
        for (size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) all.insert(all.end(), part, part + n);
        std::fclose(f);
    }
    return all;
}
[[noreturn]] static void stop(const std::string& why) { std::fprintf(stderr, "%s\n", why.c_str()); std::exit(1); }

static RideLog open(const std::string& path) {
    RideLog log;
    const auto data = bytes(path);
    if (data.empty()) stop("Can't read " + path);
    if (!log.load(data.data(), data.size())) stop(path + " is not a whole ride");
    return log;
}
static void needMountain(int course) {
    if (course != int(CourseId::Mountain)) return;
    const auto data = bytes("BoardSim/data/mountain.bin");
    if (!theMountain().load(data.data(), data.size())) stop("Run this from the repository root: no BoardSim/data/mountain.bin");
}

// ---------- a ride by a scripted rider ----------
static int make(const std::map<std::string, std::string>& with) {
    const auto text = [&](const char* name, const char* otherwise) { const auto f = with.find(name); return f == with.end() ? std::string(otherwise) : f->second; };
    const auto value = [&](const char* name, double otherwise) { return std::atof(text(name, std::to_string(otherwise).c_str()).c_str()); };
    const Level* level = nullptr;
    for (const Level& l : levels) if (text("level", "") == l.key) level = &l;
    if (!level) {
        std::string keys;
        for (const Level& l : levels) keys += std::string(" ") + l.key;
        stop("level= is one of:" + keys);
    }
    needMountain(int(level->id));
    const Course c(level->id);
    const std::string skill = text("skill", "expert");
    if (skill != "beginner" && skill != "intermediate" && skill != "expert") stop("skill is beginner, intermediate or expert");
    PilotOptions options;
    const double line = value("line", 0);
    if (line != 0) options.lane = [line, &c](double x) { return c.trackCentre(x) + line; };
    options.speed = value("speed", 0);
    const std::string control = text("control", "");
    std::unique_ptr<StandIn> player;
    if (!control.empty() || value("weave", 0) != 0) {
        StandIn::Way w;
        for (int i = 0; i < Helper::LevelCount; ++i) {
            std::string name = Helper::nameOf(i);
            name[0] = char(std::tolower(name[0]));
            if (control == name) { w.level = i; break; }
            if (i + 1 == Helper::LevelCount && !control.empty()) stop("control is beginner, medium or expert");
        }
        w.seed = unsigned(value("seed", 1)); w.speed = value("speed", 0); w.weave = value("weave", 0); w.wave = value("wave", 60); w.line = line; w.goofy = value("goofy", 0) != 0;
        if (c.mountain) stop("control= and weave= are for the runs, not the mountain");
        player = std::make_unique<StandIn>(c, w);
    }
    Pilot pilot(c, skill == "beginner" ? skills::beginner : skill == "expert" ? skills::expert : skills::intermediate, unsigned(value("seed", 1)), options);
    TrailRider guide;
    double x = value("x", 0), y = c.startY + line;
    Vec3 way{1, 0, 0};
    if (c.mountain) {
        const Trail* trail = nullptr;
        std::string names;
        for (const Trail& t : c.mountain->trails) { names += "\n  " + t.name; if (t.name == text("trail", "")) trail = &t; }
        if (!trail) stop("On the mountain trail= is one of:" + names);
        guide.boldness = value("bold", 1);
        guide.start(*trail);
        x = trail->points[0].x; y = trail->points[0].y;
        way = {trail->points[6].x - x, trail->points[6].y - y, 0};
    } else if (x > 0) y = c.trackCentre(x) + line;
    const Ground from = c.sample(x, y);
    BoardSim sim;
    sim.reset(from.point, onPlane(way, from.normal), value("start", 2 * ridePace));
    RideLog log;
    RideLog::Start start;
    start.course = int(level->id);
    start.goofy = value("goofy", 0);
    start.hours = value("hours", -1);
    log.begin(start);
    rider::Animator body(start.goofy != 0);
    const double longest = value("seconds", 90), after = value("after", 4);
    double down = 0, over = 0;
    if (player) sim.tune.assist = Helper::assistOf(player->level());
    FILE* hands = with.count("hands") ? std::fopen(with.at("hands").c_str(), "w") : nullptr;
    if (hands) std::fprintf(hands, "seconds,lean,fore,twist,feet,left,right,all_lean,all_fore,all_twist,all_feet,all_left,all_right\n");
    while (log.seconds() < longest && down < after && over < 2) {
        const Input in = c.mountain ? guide.ride(sim.s, sim.tune, dt) : player ? player->ride(sim.s, c.beneath(sim.s.pos), sim.tune, dt) : pilot(sim.s, dt);
        if (hands) {
            const Input& own = player ? player->hands : in;
            std::fprintf(hands, "%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n", log.seconds(), own.lean, own.fore, own.twist, own.feet, own.left, own.right, in.lean, in.fore, in.twist, in.feet, in.left, in.right);
        }
        sim.step(in, c.beneath(sim.s.pos), c, dt);
        log.note(sim.s, in, c.height(sim.s.pos.x, sim.s.pos.y));
        body.update(sim.s, in, sim.tune, dt, false, &c);
        body.holdBack(sim.s, dt);
        if (sim.s.fall != Fall::None) down += dt;
        if (c.mountain ? guide.finished() : sim.s.pos.x > c.length) over += dt;
    }
    if (hands) std::fclose(hands);
    const std::string to = text("to", "scripted.ride");
    const auto data = log.save();
    FILE* f = std::fopen(to.c_str(), "wb");
    if (!f || std::fwrite(data.data(), 1, data.size(), f) != data.size() || std::fclose(f)) stop("Can't write " + to);
    std::printf("%s: %.1f s, %s\n", to.c_str(), log.seconds(), down > 0 ? "ends in a fall" : over > 0 ? "to the end" : "stopped by seconds=");
    return 0;
}

// ---------- what happens in a ride ----------
static int list(const RideLog& log) {
    static const char* const falls[] = {"", "washes out", "goes over the edge", "catches an edge", "crumples", "hits something", "goes over the nose"};
    std::printf("Level %s (%s), %.1f s, %s%s", levelOf(CourseId(int(log.start.course))).key, levelOf(CourseId(int(log.start.course))).name, log.seconds(), log.start.goofy != 0 ? "goofy" : "regular", log.start.alone != 0 ? ", nobody else about" : "");
    if (log.start.hours >= 0) std::printf(", time of day %.1f", std::fmod(log.start.hours, 24));
    std::printf("\n\nTimes to film at:\n");
    const auto s = [&](size_t i) { return log.at(double(i) / RideLog::perSecond).s; };
    struct Event { double at; std::string what; };
    std::vector<Event> events;
    char text[160];
    const auto say = [&](size_t i, auto... with) { std::snprintf(text, sizeof text, with...); events.push_back({double(i) / RideLog::perSecond, text}); };
    size_t turnFrom = 0, sharpest = 0, skids = 0;  // skids: how many steps of the turn
    int side = 0;
    State was = s(0);
    double lengthways = 0;
    const auto turnOver = [&](size_t now) {
        const State top = s(sharpest);
        if (side && std::fabs(top.edge) > 0.35 && now - turnFrom > 60)
            say(sharpest, "deepest of a %.1f s %s-side turn: board tilted %.0f degrees, %.1f g sideways, %.0f km/h%s", double(now - turnFrom) / RideLog::perSecond, side > 0 ? "right" : "left", std::fabs(top.edge) * 57.3, std::fabs(top.sideForce), length(top.vel) * 3.6, skids > now - turnFrom - skids ? ", skidding" : skids > 24 ? ", skidding for part of it" : ", carving");
    };
    size_t left = 0;
    for (size_t i = 1; i < log.size(); ++i) {
        const State now = s(i);
        lengthways += length(now.vel) / RideLog::perSecond;
        if (now.airborne && !was.airborne) left = i;
        if (!now.airborne && was.airborne && i - left > 36) {
            double hard = 0;
            for (size_t k = i; k < std::min(log.size(), i + 24); ++k) hard = std::max(hard, s(k).load / 9.81);
            say(left, "leaves the snow, for %.1f s, turning %.0f degrees", double(i - left) / RideLog::perSecond, was.spun * 57.3);
            say(i, "lands, up to %.1f g through the legs%s", hard, now.fall != Fall::None ? " and falls" : "");
        }
        if (now.fall != Fall::None && was.fall == Fall::None) say(i, "falls: %s, at %.0f km/h", falls[int(now.fall)], length(was.vel) * 3.6);
        if (now.fall == Fall::None && was.fall != Fall::None) say(i, "%s", "is up again");
        const int leans = now.airborne || now.fall != Fall::None || std::fabs(now.edge) < 0.12 ? 0 : now.edge > 0 ? 1 : -1;
        if (leans != side) { turnOver(i); side = leans; turnFrom = sharpest = i; skids = 0; }
        else if (std::fabs(now.edge) > std::fabs(s(sharpest).edge)) sharpest = i;
        skids += side && now.skid > 0.5;
        was = now;
    }
    turnOver(log.size());
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.at < b.at; });
    for (const Event& e : events) std::printf("%8.2f  %s\n", e.at, e.what.c_str());
    std::printf("\n%.0f m ridden\n", lengthways);
    return 0;
}

// ---------- does a script show what it should? ----------
static int check(const std::string& path) {
    const auto text = bytes(path);
    if (text.empty()) stop("Can't read " + path);
    FilmScript film;
    std::string wrong = film.read(std::string(text.begin(), text.end()));
    if (!wrong.empty()) stop(path + ", " + wrong);
    const RideLog log = open(film.rideFile);
    needMountain(int(log.start.course));
    const Course c(CourseId(int(log.start.course)), log.start.steepness);
    wrong = film.plan(log, c);
    if (!wrong.empty()) stop(path + ", " + wrong);
    std::printf("%s: %.2f s of film (%zu pictures of %dx%d at %d a second) from %.2f to %.2f s of the ride\n\n", film.title.c_str(), film.seconds(), film.frames.size(), film.width, film.height, film.fps, film.begins, film.ends);
    std::printf("  clip   ride speed shot  camera to   over  board at      head at       hidden  notes\n");
    std::printf("     s      s     x           m      snow  across  up    across  up    by trees\n");
    RideCamera trees;
    trees.restart(log.at(film.begins).s, {1, 0, 0}, c);
    trees.thin = 0;
    std::map<std::string, std::vector<double>> notes;
    const int step = std::max(1, film.fps / 60);  // a pole can flash past in three pictures
    int lastShot = -1, row = 0;
    Vec3 eyeWas;
    for (size_t f = 0; f < film.frames.size(); f += size_t(step), ++row) {
        const double t = film.frames[f].ride, clip = double(f) / film.fps;
        const State s = film.rideAt(t).s;
        const FilmScript::View v = film.view(f);
        const int shot = film.shotAt(f);
        std::string note;
        const auto say = [&](const char* what) { notes[what].push_back(clip); note += note.empty() ? what : std::string(", ") + what; };
        const bool print = row % 30 == 0 || shot != lastShot;
        if (v.game) {
            if (print) std::printf("%6.2f %6.2f %5.2f %4d  the game's own camera\n", clip, t, film.frames[f].held ? 0 : film.speedAt(t), shot + 1);
            lastShot = shot;
            continue;
        }
        double bx = 9, by = 9, hx = 9, hy = 9;
        const Vec3 head = s.pos + (s.fall == Fall::None ? s.up * 1.55 : Vec3{0, 0, 0.3});
        const bool front = film.seen(v, s.pos, bx, by) && film.seen(v, head, hx, hy);
        const auto out = [](double x, double y) { return std::fabs(x) > 1 || std::fabs(y) > 1; };
        if (!front) say("rider behind the camera");
        else if (out(bx, by) && out(hx, hy)) say("rider out of the picture");
        else if (out(hx, hy)) say("head cut off");
        else if (out(bx, by)) say("board cut off");
        const double far = length(v.eye - s.pos), high = v.eye.z - c.height(v.eye.x, v.eye.y);
        trees.eye = v.eye;
        const double covered = trees.covered(s.pos, c);
        if (covered >= 0.6) say("rider behind a tree");
        for (const Pole& p : c.poles) {
            double x, y;
            const double ground = c.height(p.x, p.y);
            const Vec3 there{p.x, p.y, std::max(ground, std::min(ground + 2, v.eye.z))};
            const double away = length(there - v.eye);
            if (away < 0.15) say("camera goes through a pole");
            else if (away < far + 0.4 && film.seen(v, there, x, y)) {
                const double wide = 0.07 / away / std::tan(v.fov / 2 / 57.2958) * film.height / film.width;  // close up it fills a good part of the picture
                if (std::fabs(x) - wide < 1) say(std::fabs(x - bx) - wide < 0.45 ? "pole across the rider" : "pole in front of the rider, to the side");
            }
        }
        if (c.paths.empty()) {
            const Vec3 to = s.pos + Vec3{0, 0, 0.7};
            for (int i = 1; i < 40; ++i) {
                const Vec3 p = v.eye + (to - v.eye) * (i / 40.0);
                if (c.height(p.x, p.y) > p.z) { say("rider behind a rise or a thing"); break; }
            }
        }
        if (shot == lastShot && length(v.eye - eyeWas) * film.fps / step > 45) say("camera faster than 160 km/h");
        eyeWas = v.eye;
        if (c.mountain)
            for (const Place& p : c.mountain->places) {
                if (p.kind == Place::Line) continue;
                double x, y;
                const Vec3 there{p.x, p.y, c.height(p.x, p.y) + 1};
                if (length(there - v.eye) < 90 && film.seen(v, there, x, y) && !out(x, y)) say("a hidden place is in view");
            }
        if (print || (!note.empty() && row % 30 == 0))
            std::printf("%6.2f %6.2f %5.2f %4d   %8.1f %8.2f  %6.2f %5.2f  %6.2f %5.2f  %5.0f%%   %s\n", clip, t, film.frames[f].held ? 0 : film.speedAt(t), shot + 1, far, high, bx, by, hx, hy, covered * 100, note.c_str());
        lastShot = shot;
    }
    std::printf("\n");
    for (const auto& n : notes) {
        std::printf("%s:", n.first.c_str());
        double begin = n.second[0], last = begin;
        const double gap = 1.5 * step / film.fps;
        for (size_t i = 1; i <= n.second.size(); ++i) {
            if (i < n.second.size() && n.second[i] - last < gap) { last = n.second[i]; continue; }
            std::printf(" %.1f-%.1f s", begin, last + double(step) / film.fps);
            if (i < n.second.size()) begin = last = n.second[i];
        }
        std::printf("\n");
    }
    if (notes.empty()) std::printf("Nothing in the way. Other people are not checked.\n");
    return notes.empty() ? 0 : 2;
}

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "list" && argc == 3) return list(open(argv[2]));
    if (what == "check" && argc == 3) return check(argv[2]);
    if (what == "ride") {
        static const char* const known[] = {"level", "skill", "line", "speed", "seed", "x", "trail", "bold", "start", "goofy", "hours", "seconds", "after", "to", "control", "weave", "wave", "hands"};
        std::map<std::string, std::string> with;
        for (int i = 2; i < argc; ++i) {
            const std::string a = argv[i];
            const size_t is = a.find('=');
            if (is == std::string::npos || std::find(std::begin(known), std::end(known), a.substr(0, is)) == std::end(known)) stop("Not known: " + a);
            with[a.substr(0, is)] = a.substr(is + 1);
        }
        return make(with);
    }
    std::fprintf(stderr, "film ride level=KEY [skill= seed= line= speed= x= trail= seconds= after= hours= goofy= control= weave= wave= hands=FILE to=FILE]\nfilm list FILE.ride\nfilm check FILE.film\n");
    return 1;
}
