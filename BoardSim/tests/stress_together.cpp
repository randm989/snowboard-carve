// Eight whole machines on a connection that delays, loses, repeats and shuffles, while people come and go
// as they like: they quit, crash, lose the network, sit in menus, go to each other and change hills, hosts too. Then
// the air clears, everybody comes back, and all must have the same snow. It takes a few minutes, so
// test_together is the quick one. Run from the repository root: `stress_together [first seed] [seeds] [minutes]`.
#include "Machine.h"
#include <cstdio>
#include <cstdlib>
#include <tuple>

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); std::fflush(stdout); } while (0)

static void party(unsigned seed, double minutes) {
    constexpr int count = Together::seats;
    static const Weather airs[] = {{"usual wifi", 0.06, 0.05, 0.02, 0.002, 0.15, 0.01}, {"bad", 0.12, 0.12, 0.10, 0.006, 0.3, 0.05}, {"awful", 0.2, 0.3, 0.25, 0.01, 1.2, 0.15}};
    uint32_t luck = seed * 2654435761u + 1;
    const auto any = [&](int n) { luck = luck * 1664525u + 1013904223u; return int((luck >> 12) % unsigned(n)); };
    Air air;
    air.weather = airs[seed % 3];
    air.luck = seed;
    air.now = 1000;
    double& now = air.now;
    std::vector<std::unique_ptr<AirLink>> links;
    std::vector<std::unique_ptr<Machine>> all;
    std::vector<double> back(count, 0);  // when somebody who is cut off, paused or gone comes back
    for (int i = 0; i < count; ++i) {
        links.push_back(std::make_unique<AirLink>(air, uint64_t(i + 1)));
        all.push_back(std::make_unique<Machine>(0.15 * i - 0.5));
        all.back()->climbs = i % 2;
        all.back()->most = 1 << 30;
        all.back()->longest = 120;
        all.back()->line = size_t(i);
    }
    double jolt = 0;
    int joins = 0, quits = 0, crashes = 0, cuts = 0, menus = 0, visits = 0, hills = 0, checks = 0, differ = 0, clash = 0, crowd = 0, handed = 0, split = 0;
    // Whoever hosts most people now. With nobody left, the first opens the hill again.
    size_t at_ = 0;
    const auto find = [&] {
        size_t best = 0, most = 0;
        for (size_t i = 0; i < size_t(count); ++i) if (all[i]->with.stage() == Together::Hosting && !air.cut[i + 1] && all[i]->with.people().size() > most) { best = i; most = all[i]->with.people().size(); }
        handed += most && best != at_;
        if (most) at_ = best;
        return most > 0;
    };
    // The snow after each number, on each hill, as the first to get there has it.
    std::map<std::tuple<std::string, unsigned, uint32_t>, uint64_t> snows;  // for each host, who has numbers of their own
    std::vector<std::pair<unsigned, uint32_t>> seen(count, {0, 0});
    const auto frame = [&](int i) {
        Machine& a = *all[size_t(i)];
        a.frame(now);
        if (!a.with.together() || a.with.moving() || a.with.people().empty() || a.number != mountain) return;
        const std::pair<unsigned, uint32_t> at{unsigned(a.with.round()), a.with.pressed()};
        if (at == seen[size_t(i)] || at.second == 0) return;
        seen[size_t(i)] = at;
        const uint64_t h = a.digest();
        const auto s = snows.emplace(std::make_tuple(std::to_string(a.with.session()) + "/" + std::to_string(a.with.people()[0].id), at.first, at.second), h);
        ++checks;
        if (s.first->second != h && ++differ < 4) std::printf("      %.0f s: machine %d has other snow after number %u of hill %u\n", now - 1000, i, at.second, at.first);
    };
    int k = 0;
    const auto run = [&](double seconds) {
        for (const int until = k + int(seconds * 120); k < until; ++k, now += dt)
            for (int i = 0; i < count; ++i) { all[size_t(i)]->step(now); if (k % 2 == 0) frame(i); }
    };
    const auto join = [&](int i) { all[size_t(i)]->with.join(*links[size_t(i)], uint64_t(at_ + 1), "Rider " + std::to_string(i), now); ++joins; };
    const auto open = [&](size_t i) { Machine& a = *all[i]; a.go(mountain); a.with.host(*links[i], "Rider " + std::to_string(i), mountain, *a.course, now); at_ = i; };
    open(0);
    for (const double end = now + minutes * 60; now < end;) {
        run(1);
        const bool any_ = find();
        for (int i = 0; i < count; ++i) {
            Machine& a = *all[size_t(i)];
            if (back[size_t(i)] > now) continue;
            air.cut[uint64_t(i + 1)] = false;
            a.paused = false;
            if (a.with.stage() == Together::Alone) { if (any(6) == 0) { if (any_) join(i); else if (!find()) open(size_t(i)); } continue; }
            if (a.with.stage() == Together::Hosting && size_t(i) != at_) { if (a.with.people().size() < 2 && any(6) == 0) { a.with.leave(); ++split; } continue; }  // left with nobody
            const int what = any(300);
            if (what == 0) { a.with.leave(); ++quits; }
            else if (what == 1) {  // the game goes down without a word, and is started again
                const double off = a.offset;
                jolt = std::max(jolt, a.jolt);
                air.cut[uint64_t(i + 1)] = true;
                all[size_t(i)] = std::make_unique<Machine>(off);
                all[size_t(i)]->climbs = i % 2; all[size_t(i)]->most = 1 << 30; all[size_t(i)]->longest = 120; all[size_t(i)]->line = size_t(i);
                back[size_t(i)] = now + 3 + any(40);
                ++crashes;
            } else if (what == 2) { air.cut[uint64_t(i + 1)] = true; back[size_t(i)] = now + 1 + any(40); ++cuts; }
            else if (what < 6) { a.paused = true; back[size_t(i)] = now + 1 + any(30); ++menus; }
            else if (what < 10 && a.with.together() && !a.with.people().empty() && a.course) {
                const auto& people = a.with.people();
                visits += a.visit(people[size_t(any(int(people.size())))].id);
            }
        }
        if (!find()) continue;
        Machine& host = *all[at_];
        if (any(240) == 0) {
            const int to = host.number == mountain && any(2) ? bunny : mountain;
            host.go(to);
            host.with.choose(to, *host.course);
            ++hills;
        }
        crowd = std::max(crowd, int(host.with.people().size()));
        for (auto& a : all) for (const auto& p : a->with.people()) for (const auto& q : a->with.people()) clash += p.id < q.id && p.color == q.color;
    }
    // The air clears. Everybody comes, rides once more and rests.
    for (int i = 0; i < count; ++i) { air.cut[uint64_t(i + 1)] = false; all[size_t(i)]->paused = false; }
    run(60);
    if (!find()) open(0);
    Machine& host = *all[at_];
    if (host.number != mountain) { host.go(mountain); host.with.choose(mountain, *host.course); }
    for (int i = 0; i < 60; ++i) { run(1); for (size_t j = 0; j < size_t(count); ++j) if (j != at_ && all[j]->with.stage() == Together::Hosting) all[j]->with.leave(); /* two groups had come of it, and somebody else may host the other one next */ for (int j = 0; j < count; ++j) if (all[size_t(j)]->with.stage() == Together::Alone) join(j); }
    for (auto& a : all) a->most = 0;
    bool still = false;
    for (int i = 0; i < 40 && !still; ++i) {
        run(10);
        still = true;
        for (auto& a : all) still = still && a->resting && a->with.settled();
    }
    run(3);
    bool same = true;
    double felt = 0, pressing = 0;
    size_t longest = 0;
    int fell = 0, stood = 0;
    for (int i = 0; i < count; ++i) {
        const Machine& a = *all[size_t(i)];
        if (!still || a.with.pressed() != host.with.pressed() || a.digest() != host.digest()) { same = false; std::printf("      machine %d: together %d, %zu people, resting %d, settled %d, pressed %u of %u\n", i, a.with.together(), a.with.people().size(), a.resting, a.with.settled(), a.with.pressed(), host.with.pressed()); }
        jolt = std::max(jolt, a.jolt); felt += a.felt; fell += a.fell; stood += a.stood; pressing = std::max(pressing, a.pressing);
        longest = std::max(longest, links[size_t(i)]->longest);
    }
    std::printf("seed %u, %s, %.0f min: %d joins, %d quits, %d crashes, %d cuts, %d menus, %d visits, %d changes of hill, %d of host, %d left alone as one, up to %d people; %d snows compared, %.0f m on tracks, %d falls, %d got up in place, worst jolt %.1f cm, longest press %.0f ms, %.1f KB/s from the first\n",
                seed, air.weather.name, (now - 1000) / 60, joins, quits, crashes, cuts, menus, visits, hills, handed, split, crowd, checks, felt, fell, stood, jolt * 100, pressing, double(links[0]->bytes) / 1024 / (now - 1000));
    CHECK(still && int(host.with.people().size()) == count, "everybody is back at the end, and all have settled");
    CHECK(same && differ == 0, "the same snow to the last bit, at the end and at every number on the way (%d differ)", differ);
    CHECK(clash == 0, "no two wear the same scarf");
    CHECK(longest <= Link::most, "no packet is too long");
    CHECK(jolt < 0.25, "friends never jump (%.1f cm)", jolt * 100);
}

int main(int argc, char** argv) {
    if (!readMountain()) { std::printf("FAIL  no mountain\n"); return 1; }
    const unsigned first = argc > 1 ? unsigned(std::atoi(argv[1])) : 1, seeds = argc > 2 ? unsigned(std::atoi(argv[2])) : 3;
    for (unsigned s = first; s < first + seeds; ++s) party(s, argc > 3 ? std::atof(argv[3]) : 10);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
