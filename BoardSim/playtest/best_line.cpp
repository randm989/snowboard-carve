// Can a run be ridden clean by a pro, and does it ask anything of them? A run where staying in the middle without jumping or braking is quickest asks nothing.
// From the repository's root:
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/best_line.cpp -o best && ./best Levels/single-file.json
#include "LevelFile.h"
#include "BestLine.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace board;

int main(int count, char** words) {
    for (int i = 1; i < count; ++i) {
        std::ifstream in(words[i]);
        std::stringstream text;
        text << in.rdbuf();
        const CourseId id = LevelFile::give(words[i], text.str());
        const OwnLevel* own = ownLevel(id);
        if (!own || !own->good()) { std::printf("%s can't be read\n", words[i]); continue; }
        const Course c(id);
        std::printf("%s\n", words[i]);
        const struct { const char* name; BestLine::Rules rules; } riders[] = {
            {"anything goes", {}}, {"always short in the bends", {BestLine::Inside}}, {"always wide in the bends", {BestLine::Outside}},
            {"never jumps", {BestLine::Any, false}}, {"never brakes", {BestLine::Any, true, false}}, {"middle, no jumps, no brakes", {BestLine::Middle, false, false}}};
        for (const auto& r : riders) {
            const BestLine b = BestLine::of(c, r.rules);
            if (b.clean) std::printf("  %-28s %.1f s\n", r.name, b.time); else std::printf("  %-28s falls, %.0f m is as far as it gets\n", r.name, b.reached);
        }
    }
}
