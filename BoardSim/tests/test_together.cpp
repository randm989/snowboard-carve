// Whole machines riding together: they join, change hills, ride the same lines, drop out and come back, over
// a pretend bad connection and then as separate programs with real packets between them. Run from the
// repository root. `test_together udp host|guest <port> <name>` is one of those programs.
#include "Machine.h"
#include "UdpLink.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/wait.h>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static void pretend(const Weather& w, unsigned luck = 0) {
    std::printf("Together over the %s connection, luck %u:\n", w.name, luck);
    Air air;
    air.weather = w;
    air.luck = luck;
    std::vector<std::unique_ptr<AirLink>> links;
    std::vector<std::unique_ptr<Machine>> all;
    static const char* names[] = {"Ada", "Ben", "Cleo", "Dov [x]"};
    for (int i = 0; i < 4; ++i) { links.push_back(std::make_unique<AirLink>(air, uint64_t(i + 1))); all.push_back(std::make_unique<Machine>(0.3 * i - 0.4)); }
    double& now = air.now;
    now = 1000;
    int k = 0;
    const auto run = [&](double seconds) {
        for (const int until = k + int(seconds * 120); k < until; ++k, now += dt) for (auto& a : all) { a->step(now); if (k % 2 == 0) a->frame(now); }
    };
    Machine &host = *all[0], &ben = *all[1], &cleo = *all[2], &dov = *all[3];
    host.go(bunny);
    ben.with.look(*links[1], now);
    run(0.01);
    CHECK(ben.with.nearby().empty(), "nobody is found while nobody hosts");
    host.with.host(*links[0], names[0], bunny, *host.course, now);
    for (int i = 0; i < 6; ++i) { ben.with.look(*links[1], now); run(0.5); }
    ben.with.look(*links[1], now);
    CHECK(ben.with.nearby().size() == 1 && ben.with.nearby()[0].name == "Ada", "a host nearby is found by name");
    ben.with.join(*links[1], ben.with.nearby().empty() ? 1 : ben.with.nearby()[0].address, names[1], now);
    cleo.with.join(*links[2], 1, names[2], now);
    run(8);
    CHECK(ben.with.together() && ben.number == bunny && ben.with.people().size() == 3 && !ben.with.wrongHill(), "two friends join and stand on the host's hill");
    CHECK(ben.with.company.members().size() == 2 && host.with.company.members().size() == 2, "everybody sees the other two");
    run(20);

    // The campaign for two: the host picks a mission, and each tells the other how far they are.
    host.with.choose(bunny, *host.course, 7);
    ben.with.share({9});  // too early, so it belongs to the last hill
    run(4);
    CHECK(ben.with.errand() == 7 && ben.with.course() == bunny && host.with.heard().empty(), "a guest hears of the host's mission, and nothing from the hill before is taken for it");
    for (uint8_t i = 1; i <= 5; ++i) { host.with.share({0, i}); ben.with.share({1, i}); run(0.2); }
    run(6);
    CHECK(ben.with.heard() == Bytes({0, 5}) && host.with.heard() == Bytes({1, 5}), "and both know the last that the other said");

    host.go(mountain);
    host.with.choose(mountain, *host.course);
    run(40);
    CHECK(ben.with.errand() == -1 && ben.with.heard().empty() && ben.number == mountain && cleo.number == mountain, "when the host picks the mountain, all go there");
    dov.with.join(*links[3], 1, names[3], now);
    run(30);
    CHECK(dov.with.together() && dov.with.nameOf(dov.with.me()) == "Dov x" && host.with.people().size() == 4, "one more joins half way");
    const auto colors = [&](const char* when) {
        bool same = true, apart = true;
        for (auto& a : all) for (const Together::Person& p : a->with.people()) {
            for (auto& b : all) for (const Together::Person& q : b->with.people()) same = same && (p.id != q.id || p.color == q.color);
            for (const Together::Person& q : a->with.people()) apart = apart && (p.id == q.id || p.color != q.color);
            const auto drawn = a->with.company.members().find(p.id);
            same = same && (drawn == a->with.company.members().end() || drawn->second.outfit.scarf == p.color);
        }
        CHECK(same && apart, "%s, all have a scarf of their own, the same as everybody sees it", when);
    };
    colors("with four");
    CHECK(host.with.color() == 0 && ben.with.color() > 0, "the host keeps the red one");
    // Ben looks at a menu for a while.
    ben.paused = true;
    run(8);
    CHECK(host.with.company.members().at(ben.with.me()).ride.strength() == 0, "somebody behind a menu fades from the hill");
    ben.paused = false;
    run(1.5);
    const Friend& back = host.with.company.members().at(ben.with.me()).ride;
    if (back.guessing()) run(0.2);  // a lost packet at this very moment is only bad luck
    CHECK(back.strength() > 0.9 && !back.guessing() && length(back.state().pos - ben.sim.s.pos) < 10 + 6 * w.delay * 10, "and is back at once after it, %.1f m behind where they are", length(back.state().pos - ben.sim.s.pos));
    // Cleo's connection is cut for long enough to be given up, in the middle of a ride, and Cleo comes back.
    air.cut[3] = true;
    run(30);
    CHECK(host.with.people().size() == 3 && !cleo.with.together(), "whoever loses the connection is let go on both sides");
    const Vec3 was = host.sim.s.pos;
    air.cut[3] = false;
    cleo.with.join(*links[2], 1, names[2], now);
    run(10);
    CHECK(cleo.with.together() && host.with.people().size() == 4 && length(host.sim.s.pos - was) > 0, "and can come back");
    colors("after somebody has come back");
    for (int i = 0; i < 60; ++i) {
        run(10);
        bool done = true;
        for (auto& a : all) done = done && a->resting && a->with.settled();
        if (done) break;
    }
    run(3);
    long bytes = 0; size_t longest = 0;
    for (auto& l : links) { bytes += l->bytes; longest = std::max(longest, l->longest); }
    std::printf("      %.0f s, %u things pressed, %.1f KB/s sent by the host, longest packet %zu, worst jolt in a step %.1f cm, longest press %.1f ms\n", now - 1000, host.with.pressed(), double(links[0]->bytes) / 1024 / (now - 1000), longest, 100 * std::max({host.jolt, ben.jolt, cleo.jolt, dov.jolt}), std::max({host.pressing, ben.pressing, cleo.pressing, dov.pressing}));
    CHECK(host.with.pressed() > 12, "rides were shared (%u)", host.with.pressed());
    for (int i = 1; i < 4; ++i) CHECK(all[size_t(i)]->with.pressed() == host.with.pressed() && all[size_t(i)]->digest() == host.digest(), "%s has the host's snow to the last bit", names[i]);
    CHECK(longest <= Link::most, "no packet is too long");
    for (int i = 0; i < 4; ++i) CHECK(all[size_t(i)]->jolt < 0.18, "friends never jump as %s sees them (%.1f cm in a step)", names[i], all[size_t(i)]->jolt * 100);
    dov.with.leave();
    run(2);
    CHECK(host.with.people().size() == 3 && ben.with.people().size() == 3 && ben.with.note == "Dov x headed out", "somebody leaves, and the others are told");
    host.with.leave();
    run(2);
    CHECK(ben.with.stage() == Together::Alone && ben.with.note == "The host called it a day", "when the host leaves, all are on their own again");
}

// Everybody has room of their own where they are put.
static void places() {
    std::printf("Places at the start:\n");
    const auto apart = [](const Course& c, const Vec3& at, const Vec3& way, bool& clear) {
        const Company nobody;
        std::vector<Vec3> all;
        double least = 1e9;
        for (int seat = 0; seat < Together::seats; ++seat) {
            const Vec3 p = nobody.beside(c, at, way, seat);
            if (seat) clear = clear && c.clear(p.x, p.y, 1);
            for (const Vec3& q : all) least = std::min(least, std::hypot(p.x - q.x, p.y - q.y));
            all.push_back(p);
        }
        return least;
    };
    for (int i = 0; i < levelCount; ++i) {
        const Course c(levels[i].id);
        bool clear = true;
        const double least = apart(c, {0, c.startY, 0}, {1, 0, 0}, clear);
        CHECK(least > 2 && clear, "%s: eight start %.1f m apart, clear of everything", levels[i].name, least);
    }
    const Course c(CourseId::Mountain);
    int tried = 0, good = 0;
    for (const Trail& t : c.mountain->trails) for (size_t i = 0; i + 6 < t.points.size(); i += 50) {
        const auto &a = t.points[i], &b = t.points[i + 6];
        const Company nobody;
        const Vec3 way{b.x - a.x, b.y - a.y, 0}, p = nobody.beside(c, {a.x, a.y, 0}, way, 0), q = nobody.beside(c, {a.x, a.y, 0}, way, 1);
        ++tried;
        good += std::hypot(p.x - q.x, p.y - q.y) > 2 && c.clear(q.x, q.y, 1);
    }
    CHECK(good > tried * 0.97, "beside a friend there is a clear place at %d of %d spots along the mountain's lines", good, tried);

    // A friend is seen standing at the start.
    Company one;
    BoardSim sim;
    const Course hill(CourseId::BunnyHill);
    sim.reset(hill.start().point, onPlane({1, 0, 0}, hill.start().normal), 0);
    Riders riders(hill);
    Snow snow;
    Voice voice;
    for (int k = 0; k < 240; ++k) {
        const auto b = voice.step(sim.s, {}, false);
        if (!b.empty()) one.receive(3, b.data(), b.size(), k * dt);
        one.step(k * dt, dt, hill, riders, snow);
    }
    Vec3 at, way;
    double speed = 0;
    const bool found = one.find(3, at, way, speed);
    const Vec3 p = one.beside(hill, at, way, 0);
    CHECK(found && std::hypot(p.x - sim.s.pos.x, p.y - sim.s.pos.y) > 2, "going to a friend who stands still ends beside them, not in them");
}

// Somebody who falls and starts again on the same line finds their own tracks there.
static void again() {
    SharedSnow snow(1);
    snow.host = true;
    Mountain& m = theMountain();
    Tracks tracks;
    State s;
    s.pos = {100, 0, m.height(100, 0)};
    for (int k = 0; k < 600; ++k) { s.pos.x += 0.05; s.vel = {6, 0, 0}; s.push = 0.5; snow.note(s); }
    snow.finish();
    const Vec3 start{100, 0, 0};
    CHECK(!snow.due(start, true) && snow.due(start, false), "a finished ride waits while somebody rides there, but not when they have just been put there");
    CHECK(snow.press(m, tracks, start, false) && snow.pressed() == 1, "and is in the snow at the new start");
    tracks.clear(m);
}

// Each player's own machine has the last word on their own ride. A guest rides to the last bit as they would alone, whatever
// becomes of the host, and the host's snow never moves the ground close to them.
static void ownRide() {
    std::printf("A guest's own ride:\n");
    struct Case { const char* what; Weather weather; double cut, leaves; bool marks; };
    Weather awful{"awful", 0.4, 0.4, 0.3, 0.01, 1.0};
    for (const Case& c : {Case{"bad connection", weathers[3], 0, 0, false}, Case{"hardly any connection", awful, 0, 0, false},
                          Case{"host unplugged after 8 s", weathers[1], 8, 0, false}, Case{"host leaves after 8 s", weathers[1], 0, 8, false},
                          Case{"host's snow comes late", awful, 0, 0, true}}) {
        Air air;
        air.weather = weathers[0];
        AirLink a(air, 1), b(air, 2);
        Machine host(0), guest(0), alone(0);
        host.most = 0;  // they only watch, so that no fresh track of theirs is there to be felt
        host.go(mountain);
        guest.firstLine = alone.firstLine = 1;
        if (c.marks) {  // somebody has often gone where the guest is about to ride
            std::vector<int> lines;
            for (size_t i = 0; i < host.m.trails.size(); ++i) if (!host.m.trails[i].groomed) lines.push_back(int(i));
            const Trail& t = host.m.trails[size_t(lines[1])];
            std::vector<Pass> old;
            for (size_t i = 0; i + 1 < t.points.size(); ++i) { const auto &p = t.points[i], &q = t.points[i + 1]; old.push_back({p.x, p.y, 4 * (q.x - p.x), 4 * (q.y - p.y), 0.5, 0.1, std::hypot(q.x - p.x, q.y - p.y)}); }
            for (int n = 0; n < 3; ++n) host.tracks.press(host.m, old);
        }
        host.with.host(a, "Ada", mountain, *host.course, 0);
        guest.with.join(b, 1, "Ben", 0);
        if (c.marks) guest.longest = 45;
        long frames = 0, same = 0;
        bool begun = false, came = false;
        double arrived = 0, now = 0;
        for (long k = 0; now < 90; ++k) {
            now = double(k) * dt;
            air.now = now;
            if (begun) air.weather = c.weather;
            if (begun) for (auto& w : air.ways) w.second->weather = c.weather;
            if (c.cut > 0 && now > c.cut) air.cut[1] = true;
            if (c.leaves > 0 && now > c.leaves && host.with.stage() == Together::Hosting) host.with.leave();
            host.step(now);
            guest.step(now);
            if (guest.course && !begun) { begun = true; alone.go(mountain); alone.step(now); }
            else if (begun) alone.step(now);
            if (k % 2) {
                host.frame(now);
                const uint32_t had = guest.with.pressed();
                guest.frame(now);
                if (!came && guest.with.pressed() > had) { came = true; arrived = now; }
            }
            if (begun && guest.rides == 0 && alone.rides == 0) {
                ++frames;
                const State &g = guest.sim.s, &o = alone.sim.s;
                same += g.pos.x == o.pos.x && g.pos.y == o.pos.y && g.pos.z == o.pos.z && g.vel.x == o.vel.x && g.lean == o.lean && g.fall == o.fall;
            }
            if (begun && (guest.rides > 0 || alone.rides > 0) && !(c.marks && !came)) break;
        }
        if (c.marks) CHECK(came && guest.shifted < 0.003, "%s: it was laid down at %.1f s, and the ground near the guest moved %.1f mm at most while they rode", c.what, arrived, guest.shifted * 1000);
        else CHECK(frames > 1200 && same == frames, "%s: the same as alone in %ld of %ld steps (%.0f s)", c.what, same, frames, double(frames) * dt);
    }
}

// What a stranger might send does no harm.
// A copy of the game from another day: it marks its packets with the version before, and finds ours strange.
struct OlderLink : AirLink {
    using AirLink::AirLink;
    void send(uint64_t to, const Bytes& b) override { Bytes o = b; --o[2]; AirLink::send(to, o); }
    bool receive(uint64_t& from, Bytes& b) override { if (!AirLink::receive(from, b)) return false; ++b[2]; return true; }
};
static void versions() {
    std::printf("Two versions of the game:\n");
    for (bool olderHosts : {false, true}) {
        Air air;
        air.weather = weathers[0];
        AirLink ours(air, 1 + olderHosts);
        OlderLink theirs(air, 2 - olderHosts);
        Machine host(0), guest(0);
        host.go(bunny);
        host.with.host(olderHosts ? theirs : ours, "Ada", bunny, *host.course, 0);
        AirLink& door = olderHosts ? ours : theirs;
        for (int k = 0; k < 120; ++k, air.now += dt) { host.with.step(air.now); guest.with.look(door, air.now); }
        CHECK(guest.with.nearby().size() == 1, "the host can be seen all the same");
        guest.with.join(door, 1, "Ben", air.now);
        for (int k = 0; k < 120 * 3; ++k, air.now += dt) { host.with.step(air.now); guest.with.step(air.now); }
        CHECK(!guest.with.together() && host.with.people().size() == 1, "they do not ride together");
        CHECK(guest.with.note == "You and the host are running different game versions" && host.with.note == "Ben is running a different version of the game", "and both are told why");
    }
}
static void nonsense() {
    Air air;
    air.weather = weathers[0];
    AirLink a(air, 1), b(air, 2), c(air, 3);
    Machine host(0), guest(0);
    host.go(mountain);
    host.with.host(a, "Host", mountain, *host.course, 0);
    guest.with.join(b, 1, "Guest", 0);
    uint32_t luck = 11;
    const auto any = [&] { luck = luck * 1664525u + 1013904223u; return luck >> 16; };
    std::vector<Bytes> heard;  // real packets to spoil
    for (int k = 0; k < 120 * 60; ++k, air.now += dt) {
        host.step(air.now); guest.step(air.now);
        host.frame(air.now); guest.frame(air.now);
        for (int i = 0; i < 3; ++i) {
            Bytes n(any() % 200);
            for (uint8_t& v : n) v = uint8_t(any());
            if (n.size() > 5) { n[0] = 0x53; n[1] = 0x43; n[2] = uint8_t(Together::version); n[3] = 0; n[4] = uint8_t(any() % 10); }
            c.send(any() % 2 + 1, n);
        }
    }
    CHECK(guest.with.together() && host.with.together() && int(host.with.people().size()) <= Together::seats, "nonsense from a stranger does not part two friends");
    // The same from a friend whose memory has gone bad: it may end the visit, never the game.
    Wire w;
    std::vector<Bytes> loose, sure;
    for (int k = 0; k < 200000; ++k) {
        Bytes n(any() % 120);
        for (uint8_t& v : n) v = uint8_t(any() % 7 ? any() % 6 : any());
        w.take(n.data(), n.size(), k * 0.01, loose, sure);
        if (loose.size() + sure.size() > 1000) { loose.clear(); sure.clear(); }
        if (k % 50 == 0) { w.sendSurely(n); w.packets({}, k * 0.01); }
        Bytes out;
        wire::unsqueeze(n, out, 100000);
    }
    CHECK(true, "nonsense inside a packet is put up with");
}

// Bytes that must arrive, and how fast a big mountain of them does.
static void loads() {
    for (const Weather& weather : weathers) {
        PretendNet ab(weather, 3), ba(weather, 4);
        Wire a, b;
        std::vector<Bytes> sent, got, loose;
        for (int i = 0; i < 40; ++i) { Bytes m(size_t(i == 20 ? 300000 : i * 37)); for (size_t j = 0; j < m.size(); ++j) m[j] = uint8_t(j * 7 + size_t(i)); sent.push_back(m); a.sendSurely(m); }
        double now = 0;
        for (; now < 120 && got.size() < sent.size(); now += 1.0 / 60) {
            for (const Bytes& p : a.packets({}, now)) ab.send(p, now);
            for (const Bytes& p : ab.arrived(now)) b.take(p.data(), p.size(), now, loose, got);
            for (const Bytes& p : b.packets({}, now)) ba.send(p, now);
            for (const Bytes& p : ba.arrived(now)) a.take(p.data(), p.size(), now, loose, loose);
        }
        CHECK(got == sent, "325 KB arrive whole and in order over the %s connection, in %.1f s (%.0f%% sent twice)", weather.name, now, 100.0 * double(ab.bytes) / 330000 - 100);
    }
    Bytes m(100000), out;
    for (size_t i = 0; i < m.size(); ++i) m[i] = (i / 300) % 4 ? 0 : uint8_t(i % 5 ? i : 0);
    const Bytes tight = wire::squeeze(m);
    CHECK(wire::unsqueeze(tight, out, 1 << 20) && out == m && tight.size() < 40000, "snow is squeezed and comes out the same (%zu of %zu)", tight.size(), m.size());
}

static double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// One program of several. The host prints its snow and so does each guest, once all is still.
static int program(bool hosting, int port, const char* name) {
    UdpLink link(hosting ? port : 0);
    link.loss = 0.05;
    if (!link.good) return 3;
    Machine me(hosting ? -0.3 : 0.1 * double(name[0] % 5));
    me.most = 1;
    me.longest = 40;
    const double begun = clockNow();
    if (hosting) { me.go(mountain); me.with.host(link, name, mountain, *me.course, begun); }
    else me.with.join(link, UdpLink::local(port), name, begun);
    double done = begun, still = 0;
    while (true) {
        if (clockNow() - begun > 180) return 5;  // stopping half way would only look like different snow
        const double now = clockNow();
        for (; done < now; done += dt) me.step(done);
        me.frame(now);
        if (me.with.stage() == Together::Alone) return 4;
        // All three have ridden once: three rides and two welcomes.
        const bool over = me.resting && me.with.settled() && me.with.pressed() >= 5;
        still = over ? still + 1.0 / 60 : 0;
        if (still > (hosting ? 6 : 3)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::printf("%016llx %u %zu\n", static_cast<unsigned long long>(me.digest()), me.with.pressed(), me.with.company.members().size());
    std::fflush(stdout);
    return 0;
}
static void programs(const char* self) {
    std::printf("Three programs with real packets, 5%% of them thrown away:\n");
    const std::string base = std::string(self) + " udp ", port = " " + std::to_string(20000 + int(::getpid() % 30000)) + " ";  // so that tests at the same time do not meet
    FILE* p[3] = {::popen((base + "host" + port + "Ada").c_str(), "r"), nullptr, nullptr};
    std::this_thread::sleep_for(std::chrono::milliseconds(800));
    p[1] = ::popen((base + "guest" + port + "Ben").c_str(), "r");
    p[2] = ::popen((base + "guest" + port + "Cleo").c_str(), "r");
    std::string said[3];
    for (int i = 0; i < 3; ++i) {
        char line[200] = "";
        if (std::fgets(line, sizeof line, p[i])) said[i] = line;
        const int code = ::pclose(p[i]);
        std::printf("      %s", said[i].empty() ? ("nothing, ended with " + std::to_string(WEXITSTATUS(code)) + "\n").c_str() : said[i].c_str());
    }
    CHECK(said[0].size() > 16 && said[0].substr(0, 18) == said[1].substr(0, 18) && said[0].substr(0, 18) == said[2].substr(0, 18), "all three have the same snow to the last bit");
}

int main(int argc, char** argv) {
    readMountain();
    if (argc > 4 && !std::strcmp(argv[1], "udp")) return program(!std::strcmp(argv[2], "host"), std::atoi(argv[3]), argv[4]);
    places();
    again();
    ownRide();
    if (argc > 1 && !std::strcmp(argv[1], "own")) return failed != 0;
    loads();
    versions();
    nonsense();
    pretend(weathers[1]);
    for (unsigned luck : {0u, 2u, 5u, 8u}) pretend(weathers[3], luck);  // the last three once made friends jump
    if (argc < 2) programs(argv[0]);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
