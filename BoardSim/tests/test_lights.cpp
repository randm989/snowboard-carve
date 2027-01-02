// Checks which trees get Christmas lights. See ../README.md for how to run it.
#include "../core/TreeLights.h"
#include "some_levels.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
using namespace board;

static int failures = 0;
static void check(bool ok, const char* where, const char* what) {
    if (!ok) { std::printf("FAIL %s: %s\n", where, what); ++failures; }
}

int main() {
    check(TreeLights::season(12) && !TreeLights::season(11) && !TreeLights::season(1), "season", "the lights are not up in December alone");
    for (int k = 0; k < TreeLights::kinds; ++k) check(TreeLights::count(k) > 30 && TreeLights::count(k) < 100, "bulbs", "a tree has too few or too many");
    std::ifstream file("BoardSim/data/mountain.bin", std::ios::binary);
    const std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    check(theMountain().load(reinterpret_cast<const uint8_t*>(data.data()), data.size()), "mountain", "it does not load");
    for (const Level& level : someLevels()) {
        const int id = int(level.id);
        const Course course{CourseId(id)};
        const Scenery around(course);
        const std::vector<TreePlace> lit = TreeLights::hang(course, around), again = TreeLights::hang(course, around);
        size_t bulbs = 0, near = 0;
        bool standing = true;
        std::set<std::pair<double, double>> seen, trees;
        for (const TreePlace& t : around.trees) trees.insert({t.x, t.y});
        for (const TreePlace& t : lit) {
            bulbs += size_t(TreeLights::count(t.kind));
            near += t.x < 130;
            seen.insert({t.x, t.y});
            if (!course.mountain) { standing = standing && trees.count({t.x, t.y}); continue; }
            bool found = false;
            for (const Tree& m : course.mountain->treesIn(Mountain::treeSquare(t.x), Mountain::treeSquare(t.y))) found = found || (m.x == t.x && m.y == t.y && m.kind == t.kind);
            standing = standing && found;
        }
        std::printf("%-14s %5zu of %6zu trees lit, %3zu near the start, %6zu bulbs\n", levelOf(CourseId(id)).name, lit.size(), around.trees.size(), near, bulbs);
        check(lit.size() == again.size(), levelOf(CourseId(id)).name, "other trees are lit the second time");
        check(seen.size() == lit.size(), levelOf(CourseId(id)).name, "a tree is lit twice");
        check(standing, levelOf(CourseId(id)).name, "lights hang where no tree stands");
        check(bulbs < 200000, levelOf(CourseId(id)).name, "there are too many to draw");
        if (course.remote()) check(lit.empty(), levelOf(CourseId(id)).name, "somebody hung lights deep in the woods");
        else if (around.trees.size() > 200) check(near >= 5, levelOf(CourseId(id)).name, "the start is dark");
    }
    std::printf(failures ? "%d failed\n" : "Good\n", failures);
    return failures != 0;
}
