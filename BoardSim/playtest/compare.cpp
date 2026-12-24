// Rides every level twice with the same riders and the same luck, and says what moved. compare.sh runs it;
// see there for how. The riders are playtest/Rider.h, so trust the difference and not the numbers.
//   compare --rows [rides] [without a switch, by its key]   one line for each ride, for the other form
//   compare before.txt after.txt                            what moved, and whether that is more than luck
// It also builds against older versions of the game, which may have no switches and no felt tracks.
#include "Rider.h"
#include "Snow.h"
#include "Trails.h"
#include "Daylight.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#if __has_include("Trials.h")
#include "Trials.h"
#define HAS_TRIALS 1
#endif
using namespace playtest;

constexpr double dt = 1.0 / 120, limit = 150;  // s of riding in all, falls and all
static const double skill[] = {0.3, 0.6, 0.9};
static const char* const kinds[] = {"none", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
constexpr int kindCount = 7;

struct Setup {
    bool felt = true;
    Tuning tune;
    PilotOptions options;
};
template <class S> auto groundUnder(S& snow, const Ground& g, const State& s, const Tuning& t, int) -> decltype(snow.under(g, s, t, dt)) { return snow.under(g, s, t, dt); }
template <class S> Ground groundUnder(S&, const Ground& g, const State&, const Tuning&, long) { return g; }
template <class S> auto feels(int) -> decltype(&S::under, true) { return true; }
template <class S> bool feels(long) { return false; }

// Versions before the faster ride have no pace.
template <class T> auto paceOf(const T& t, int) -> decltype(double(t.pace)) { return t.pace; }
template <class T> double paceOf(const T&, long) { return 1; }
template <class O> auto tell(O& o, double pace, int) -> decltype(void(o.pace)) { o.pace = pace; }
template <class O> void tell(O&, double, long) {}

struct Route { std::string name; CourseId course; double line; };
static std::vector<Route> everyRoute() {
    std::vector<Route> all;
    for (const Level& l : levels) {
        if (l.id == CourseId::Mountain) continue;  // tests/test_mountain.cpp rides its trails
        if (l.id != CourseId::Park) { all.push_back({l.name, l.id, 0}); continue; }
        all.push_back({"Park, the boxes", l.id, -6});
        all.push_back({"Park, the jumps", l.id, 6});
    }
    return all;
}
struct Tally { double metres = 0, seconds = 0; int finished = 0, by[kindCount] = {}; };

static void put(BoardSim& b, const Course& c, double x, double y, double speed) {
    const Ground g = c.sample(x, y);
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * paceOf(b.tune, 0));
}
// Who went before, twice: they leave the tracks that the rest ride over.
static Trails earlier(const Course& c, const Setup& setup, double line) {
    Trails tracks;
    for (int who = 0; who < 2; ++who) {
        BoardSim b;
        b.tune = setup.tune;
        PilotOptions o = setup.options;
        if (line != 0) o.lane = [line](double) { return line; };
        Pilot pilot(c, skills::expert, unsigned(900 + who), o);
        put(b, c, 0, c.startY + line, 2);
        for (double t = 0; t < limit && b.s.pos.x < c.length; t += dt) {
            const Ground g = c.sample(b.s.pos.x, b.s.pos.y);
            b.step(pilot(b.s, dt), g, c, dt);
            if (b.s.fall != Fall::None) put(b, c, b.s.pos.x + 6, line != 0 ? line : c.trackCentre(b.s.pos.x + 6), 3);
            tracks.note(who, b.s, b.tune, g, false);
        }
    }
    return tracks;
}
static Tally ride(const Course& c, const Setup& setup, const Trails& before, double level, unsigned seed, double line, Snow& snow) {
    Tally r;
    BoardSim b;
    b.tune = setup.tune;
    PilotOptions o = setup.options;
    if (line != 0) o.lane = [line](double) { return line; };
    Rider rider(Learner::at(level), c, seed, o);
    Trails tracks = before;
    const Daylight day{};
    put(b, c, 0, c.startY + line, 2);
    snow.reset(b.s.pos);
    bool clean = true;
    const bool felt = setup.felt && feels<Snow>(0);
    int step = 0;
    for (; r.seconds < limit && b.s.pos.x < c.length; r.seconds += dt, ++step) {
        const Input in = rider.ride(b.s, dt);
        Ground g = c.sample(b.s.pos.x, b.s.pos.y);
        if (felt) {
            if (step % 12 == 0) {
                // Brings the snow along and lays the tracks that have come into reach. The rider's own is left
                // out, which they hardly ever meet, because working it out takes longer than the ride.
                State above = b.s;
                above.airborne = true;
                snow.step(above, b.tune, g, c, dt);
                tracks.update(b.s.pos, snow, day, nullptr, 0.11);
            }
            g = groundUnder(snow, g, b.s, b.tune, 0);
        }
        const double x = b.s.pos.x, y = b.s.pos.y;
        b.step(in, g, c, dt);
        r.metres += std::hypot(b.s.pos.x - x, b.s.pos.y - y);
        if (b.s.fall != Fall::None) {  // counted, and on they go a little further down
            ++r.by[int(b.s.fall)];
            clean = false;
            r.seconds += 5;
            const double on = b.s.pos.x + 6;
            put(b, c, on, line != 0 ? line : c.trackCentre(on), 3);
        }
    }
    r.finished = clean && b.s.pos.x >= c.length;
    return r;
}

static int rows(int rides, const char* without) {
    Setup setup;
    if (without) {
#ifdef HAS_TRIALS
        const int i = Trials::find(without);
        if (i < 0) { std::fprintf(stderr, "no switch called %s\n", without); return 2; }
        Trials t;
        t.on[i] = false;
        t.ride(setup.tune);
        setup.options.quickFeet = setup.tune.quickFeet;
        tell(setup.options, paceOf(setup.tune, 0), 0);
        setup.felt = t.on[Trials::Tracks];
#else
        std::fprintf(stderr, "this version has no switches\n");
        return 2;
#endif
    }
    const std::vector<Route> routes = everyRoute();
    std::vector<Course> courses;
    std::vector<Trails> tracks(routes.size());
    for (const Route& r : routes) courses.emplace_back(r.course);
    const int skills_ = int(std::size(skill)), all = int(routes.size()) * skills_ * rides;
    std::vector<Tally> out(size_t(all), Tally{});
    const auto share = [](int count, const auto& work) {
        std::atomic<int> next{0};
        std::vector<std::thread> crew;
        for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); ++k) crew.emplace_back([&] { work(next, count); });
        for (auto& t : crew) t.join();
    };
    share(int(routes.size()), [&](std::atomic<int>& next, int count) { for (int i; (i = next++) < count;) tracks[size_t(i)] = earlier(courses[size_t(i)], setup, routes[size_t(i)].line); });
    share(all, [&](std::atomic<int>& next, int count) {
        auto snow = std::make_unique<Snow>();
        for (int i; (i = next++) < count;) {
            const size_t r = size_t(i / rides / skills_);
            out[size_t(i)] = ride(courses[r], setup, tracks[r], skill[i / rides % skills_], unsigned(i % rides), routes[r].line, *snow);
        }
    });
    for (int i = 0; i < all; ++i) {
        const Tally& t = out[size_t(i)];
        std::printf("%s|%.1f|%d|%d|%.1f|%.2f", routes[size_t(i / rides / skills_)].name.c_str(), skill[i / rides % skills_], i % rides, t.finished, t.metres, t.seconds);
        for (int k = 1; k < kindCount; ++k) std::printf("|%d", t.by[k]);
        std::printf("\n");
    }
    return 0;
}

struct Row { double metres = 0, seconds = 0, falls = 0; int finished = 0, by[kindCount] = {}; };
struct RideTable { std::vector<std::string> order; std::map<std::string, std::map<int, Row>> of; };  // by level and skill, then by ride
static RideTable read(const char* file) {
    RideTable t;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        std::stringstream s(line);
        std::vector<std::string> f;
        for (std::string v; std::getline(s, v, '|');) f.push_back(v);
        if (f.size() != 6 + kindCount - 1) continue;
        const std::string key = f[0] + "|" + f[1];
        if (!t.of.count(key)) t.order.push_back(key);
        Row& r = t.of[key][std::atoi(f[2].c_str())];
        r.finished = std::atoi(f[3].c_str()); r.metres = std::atof(f[4].c_str()); r.seconds = std::atof(f[5].c_str());
        for (int k = 1; k < kindCount; ++k) r.falls += r.by[k] = std::atoi(f[size_t(5 + k)].c_str());
    }
    return t;
}
// Falls per km over all the rides, and what each ride adds to the doubt about the difference.
struct Moved { double before = 0, after = 0, doubt = 0, speed[2] = {}, clean[2] = {}; double by[2][kindCount] = {}; int rides = 0; };
static Moved between(const std::vector<std::pair<const Row*, const Row*>>& pairs) {
    Moved m;
    double falls[2] = {}, km[2] = {}, time[2] = {};
    for (const auto& p : pairs) for (int k = 0; k < 2; ++k) {
        const Row& r = k ? *p.second : *p.first;
        falls[k] += r.falls; km[k] += r.metres / 1000; time[k] += r.seconds - 5 * r.falls; m.clean[k] += r.finished;
        for (int i = 1; i < kindCount; ++i) m.by[k][i] += r.by[i];
    }
    m.rides = int(pairs.size());
    m.before = falls[0] / km[0]; m.after = falls[1] / km[1];
    double sum = 0;
    for (const auto& p : pairs) {  // the same rider with the same luck in both, so they are taken together
        const double d = (p.second->falls - m.after * p.second->metres / 1000) / km[1] - (p.first->falls - m.before * p.first->metres / 1000) / km[0];
        sum += d * d;
    }
    m.doubt = std::sqrt(sum);
    for (int k = 0; k < 2; ++k) { m.speed[k] = km[k] * 1000 / time[k]; m.clean[k] *= 100.0 / m.rides; for (double& v : m.by[k]) v /= km[k]; }
    return m;
}
static int compare(const char* a, const char* b) {
    const RideTable was = read(a), is = read(b);
    if (was.of.empty() || is.of.empty()) { std::fprintf(stderr, "nothing to compare\n"); return 2; }
    std::map<std::string, std::vector<std::pair<const Row*, const Row*>>> levels_, skills_;
    std::vector<std::pair<const Row*, const Row*>> all;
    std::vector<std::string> order;
    int same = 0;
    for (const std::string& key : is.order) {
        const auto old = was.of.find(key);
        if (old == was.of.end()) continue;
        const size_t cut = key.find('|');
        const std::string level = key.substr(0, cut);
        if (order.empty() || order.back() != level) order.push_back(level);
        for (const auto& r : is.of.at(key)) {
            const auto o = old->second.find(r.first);
            if (o == old->second.end()) continue;
            const std::pair<const Row*, const Row*> p{&o->second, &r.second};
            all.push_back(p); levels_[level].push_back(p); skills_["skill " + key.substr(cut + 1)].push_back(p);
            same += p.first->metres == p.second->metres && p.first->falls == p.second->falls && p.first->seconds == p.second->seconds;
        }
    }
    if (all.empty()) { std::fprintf(stderr, "no level is in both\n"); return 2; }
    if (same == int(all.size())) { std::printf("Nothing moved: all %d rides are the same.\n", same); return 0; }
    std::printf("%-20s  falls per km       clean runs     m/s\n", "");
    int flagged = 0;
    const auto line = [&](const std::string& name, const Moved& m) {
        const double d = m.after - m.before;
        // Many levels are looked at together, so one has to stand out clearly. Small steps are not worth a look either.
        const bool falls = std::fabs(d) > 3 * m.doubt && std::fabs(d) > 0.15 * std::max(m.before, 0.5), pace = std::fabs(m.speed[1] / m.speed[0] - 1) > 0.08;
        std::printf("%-20s %5.2f -> %5.2f    %3.0f -> %3.0f%%    %4.1f -> %4.1f  ", name.c_str(), m.before, m.after, m.clean[0], m.clean[1], m.speed[0], m.speed[1]);
        if (falls) {
            int most = 1;
            for (int k = 1; k < kindCount; ++k) if ((m.by[1][k] - m.by[0][k]) * d > (m.by[1][most] - m.by[0][most]) * d) most = k;
            std::printf("  %s FALLS, mostly %s", d > 0 ? "MORE" : "FEWER", kinds[most]);
        }
        if (pace) std::printf("  %s", m.speed[1] > m.speed[0] ? "FASTER" : "SLOWER");
        std::printf("\n");
        flagged += falls || pace;
    };
    for (const std::string& l : order) line(l, between(levels_[l]));
    std::printf("\n");
    for (const auto& s : skills_) line(s.first, between(s.second));
    line("all", between(all));
    std::printf("\n%d of %d rides are exactly the same. %s\n", same, int(all.size()), flagged ? "Words in capitals moved by more than luck explains." : "Nothing moved by more than luck explains.");
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "--rows")) return rows(argc > 2 ? std::max(1, std::atoi(argv[2])) : 24, argc > 3 ? argv[3] : nullptr);
    if (argc == 3) return compare(argv[1], argv[2]);
    std::fprintf(stderr, "see compare.sh\n");
    return 2;
}
