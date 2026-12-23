// Checks which place draws the eye, and that it comes and goes gently.
//   g++ -std=c++17 -O2 -IBoardSim/core BoardSim/tests/test_beckon.cpp -o test_beckon && ./test_beckon
#include "Beckon.h"
#include <cstdio>
using namespace board;

static int failures = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "pass" : "FAIL", what); failures += !ok; }

static Place at(double x, double y) {
    Place p{};
    p.x = x; p.y = y; p.near = 8; p.radius = 8; p.pull = 1;
    return p;
}

int main() {
    const double dt = 1 / 60.0;
    std::vector<Place> places = {at(300, 20), at(420, -20)};
    Beckon b;
    double most = 0, step = 0, last = 0, before = 0;
    bool swapped = false, one = true;
    int was = -1;
    for (double x = 0; x < 600; x += 12 * dt) {
        if (x > 292) places[0].found = true;
        b.update(places, {x, 0, 0}, {12, 0, 0}, dt);
        if (x < 170) before = std::max(before, b.strength);
        if (b.current() != was) { one = one && last < 0.03; swapped = swapped || (was == 0 && b.current() == 1); }
        was = b.current();
        most = std::max(most, b.strength);
        step = std::max(step, std::fabs(b.strength - last));
        last = b.strength;
    }
    check(before == 0, "a place 130 m away or more does not call");
    check(most > 0.8, "a near one calls strongly");
    check(step < 0.03, "it comes and goes without a jump");
    check(swapped && one, "the next one starts only once the last has gone");
    check(last == 0, "one that has been passed lets go");

    for (Place& p : places) p.found = true;
    b.reset();
    most = 0;
    for (double x = 200; x < 500; x += 12 * dt) { b.update(places, {x, 0, 0}, {12, 0, 0}, dt); most = std::max(most, b.strength); }
    check(most == 0, "found places never call again");

    places[0].found = false;
    for (int i = 0; i < 600; ++i) b.update(places, {250, 0, 0}, {i < 60 ? 5.0 : 0.0, 0, 0}, dt);
    check(b.strength > 0.8, "it stays for a rider who stops to look");
    b.update(places, {0, 0, 0}, {2, 0, 0}, dt);
    check(b.strength == 0, "a new start clears it");
    b.update({}, {0, 0, 0}, {2, 0, 0}, dt);
    check(b.strength == 0, "a course without places is left alone");
    std::printf("%d failed\n", failures);
    return failures != 0;
}
