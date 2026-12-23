#include "learner.h"
#include <cstdio>
#include <functional>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static const double DT = 1.0 / 120;
using Player = std::function<Input(const Coach&, const State&)>;

struct Try { Coach coach; State last; double seconds = 0; };
static Try attempt(LessonId id, bool goofy, const Player& player) {
    Try t;
    BoardSim sim;
    const Course course(CourseId::BunnyHill, lessons[size_t(id)].steepness);
    t.coach.goofy = goofy;
    t.coach.begin(id);
    t.coach.place(sim, course);
    t.coach.go();
    while (t.coach.phase == Coach::Phase::Riding) {
        const Input in = player(t.coach, sim.s);
        sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), DT);
        t.coach.update(sim, in, course, DT);
        t.seconds += DT;
    }
    t.last = sim.s;
    return t;
}
static Try learn(LessonId id, bool goofy, double clumsy, unsigned seed) {
    Learner learner;
    learner.goofy = goofy;
    learner.clumsy = clumsy;
    learner.random.seed(seed);
    return attempt(id, goofy, [&](const Coach& c, const State& s) { return learner.ride(c, s, DT); });
}
// Foot weight and lean toward the heels, held still.
static Player hold(bool goofy, double feet, double lean) {
    return [=](const Coach&, const State& s) {
        const double h = goofy ? 1 : -1;
        return Input{lean * h * s.travel, std::max(0.0, -feet * h), std::max(0.0, feet * h), 0};
    };
}

int main() {
    std::printf("%-18s steady   shaky   clumsy   passes of 40\n", "");
    for (int i = 0; i < int(LessonId::Count); ++i) {
        const LessonId id = LessonId(i);
        int passes[3] = {};
        const double clumsy[] = {0, 0.05, 0.1};
        for (int c = 0; c < 3; ++c)
            for (unsigned n = 0; n < 40; ++n) passes[c] += learn(id, n % 2, clumsy[c], n + 1).coach.phase == Coach::Phase::Passed;
        CHECK(passes[0] == 40 && passes[1] >= 15 && passes[2] >= 4, "%-18s %d %d %d", lessons[i].title, passes[0], passes[1], passes[2]);
    }

    std::printf("\nNobody passes by accident\n");
    for (int i = 0; i < int(LessonId::Count); ++i) {
        const Try t = attempt(LessonId(i), false, hold(false, 0, 0));
        CHECK((t.coach.phase == Coach::Phase::Passed) == (i == 0), "%s, hands off: %s", lessons[i].title,
              t.coach.phase == Coach::Phase::Passed ? "passed" : (std::string(t.coach.why) + " " + t.coach.fix).c_str());
    }
    { const Try t = attempt(LessonId::HeelHold, false, hold(false, -0.35, -0.2)); CHECK(t.coach.phase == Coach::Phase::Missed, "holding the toe edge does not pass the heel lesson"); }

    std::printf("\nAdvice after a fall\n");
    const auto says = [](const Try& t, const char* a, const char* b) { return t.coach.fix.find(a) != std::string::npos || t.coach.fix.find(b) != std::string::npos; };
    for (bool goofy : {false, true}) {
        const char* stance = goofy ? "goofy" : "regular";
        auto a = attempt(LessonId::HeelHold, goofy, hold(goofy, 0.2, 0.6)), b = attempt(LessonId::HeelHold, goofy, hold(goofy, 0.7, 0)), c = attempt(LessonId::ToeHold, goofy, hold(goofy, -0.2, -0.6));
        CHECK(says(a, "less lean toward your heels", "more weight on your {heels}"), "%s, heels, too much lean: %s", stance, a.coach.fix.c_str());
        CHECK(says(b, "less weight on your {heels}", "more lean toward your heels"), "%s, heels, too much edge: %s", stance, b.coach.fix.c_str());
        CHECK(says(c, "less lean toward your toes", "more weight on your {toes}"), "%s, toes, too much lean: %s", stance, c.coach.fix.c_str());
    }
    int falls = 0, advised = 0;
    for (int i = 1; i < int(LessonId::Count); ++i)
        for (unsigned n = 0; n < 40; ++n) {
            const Try t = learn(LessonId(i), n % 2, 0.2, n + 1);
            if (t.last.fall == Fall::None) continue;
            ++falls;
            advised += !t.coach.fix.empty();
        }
    CHECK(falls > 100 && advised > 0.85 * falls, "%d of %d clumsy falls got advice that would have saved them", advised, falls);

    std::printf("\nWords\n");
    const auto same = [](const std::string& got, const char* want) { CHECK(got == want, "%s", got.c_str()); };
    same(words("Press your {heels} and {lean heels}", Device::Keyboard, false), "Press your heels (J) and lean left (A)");
    same(words("Press your {heels} and {lean heels}", Device::Pad, true), "Press your heels (R2) and lean right (left stick)");
    same(words("{toes}, {twist toes}", Device::Keyboard, true, -1), "toes (J), twist right (E)");
    bool balanced = true;
    for (const Lesson& l : lessons) for (const char* text : {l.goal, l.prompt, l.praise}) balanced &= words(text, Device::Pad, false).find_first_of("{}") == std::string::npos;
    CHECK(balanced, "every brace is filled in");

    std::printf("\nProgress\n");
    { Coach c; c.passed = 0b1011; CHECK(c.next() == LessonId::ToeSlip, "picks up at the first lesson not passed"); }
    { Coach c; c.begin(LessonId::Stop); c.begin(LessonId::Stop); CHECK(c.tries == 2, "counts tries"); c.begin(LessonId::Scrub); CHECK(c.tries == 1, "a new lesson starts the count again"); }

    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
