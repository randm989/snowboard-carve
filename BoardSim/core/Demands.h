// What a run asks of a board, in a few words, read off the run itself so that they stay true when it changes: for picking a
// board before dropping in. It says what is there and not which board to take, because working that out is the fun of it.
// Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace board {

inline std::string demandsOf(const Course& c) {
    if (c.mountain) return "A bit of everything, and deep snow off the runs";
    double ice = 0, deep = 0, steep = 0, tight = 0, slim = 0, woods = 0, all = 0, was = 0;
    double steepest[2] = {};  // the hill under two stretches of 30 m after each other, for the steepest 60 m
    for (double x = 15; x < c.length - 5; x += 5, ++all) {
        const double y = c.trackCentre(x), half = std::max(1.0, c.trackHalf(x) * 0.6);
        double icy = 0, soft = 0;
        for (const double off : {-half, 0.0, half}) { const Surface snow = c.snowAt(x, y + off); icy = std::max({icy, c.iceAt(x, y + off), snow.depth <= 0 && snow.hold < 0.72 ? 1.0 : 0.0}); soft += std::min(1.0, snow.depth / 0.25) / 3; }
        ice += icy > 0.3; deep += soft > 0.5;
        const double down = std::atan((c.sample(x - 5, c.trackCentre(x - 5)).point.z - c.sample(x + 5, c.trackCentre(x + 5)).point.z) / std::hypot(10.0, c.trackCentre(x + 5) - c.trackCentre(x - 5))) * 57.3;
        steepest[0] = steepest[0] * 0.85 + down * 0.15;
        steepest[1] = std::max(steepest[1], steepest[0]);
        steep += down;
        const double head = std::atan2(c.trackCentre(x + 5) - c.trackCentre(x - 5), 10);  // of the line
        if (x > 15) tight += std::fabs(head - was) * 57.3;
        was = head;
        slim += c.trackHalf(x) < 7;
        woods += c.layout().carved(x) > 0.5 || c.layout().glades(x) > 0.15;
    }
    if (all < 1) return "";
    if (!c.layout().charges.empty() || !c.layout().heaves.empty() || !c.layout().folds.empty() || !c.layout().paths.empty()) return "Hard to say. Things move around on this one";
    const size_t gaps = c.layout().notches.size(), jumps = c.jumps().size() + c.layout().tables.size();
    std::vector<std::pair<double, std::string>> found;  // how much of it there is, against what is usual
    const auto add = [&](double much, const std::string& words) { if (much > 1) found.push_back({much, words}); };
    add(c.layout().rivers.empty() ? ice / all / 0.05 : 9, ice / all > 0.3 ? "lots of ice" : "some ice");
    add(deep / all / 0.15, deep / all > 0.6 ? "deep snow all the way" : "deep snow in places");
    add(steepest[1] / 25, steepest[1] > 34 ? "very steep" : "steep");
    add(tight / (5 * all) / 0.75, "tight turns");
    add(c.layout().moguls.empty() ? 0 : 8, "moguls");
    add(slim / all / 0.4, "narrow");
    add(woods / all / 0.2, "trees");
    add(double(gaps) * 1.2, gaps == 1 ? "a gap to jump" : "gaps to jump");
    add(gaps ? 0 : double(jumps) / 2, "jumps");
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    if (found.empty()) return steep / all < 9 ? "Gentle, smooth and wide" : "Smooth and wide, good for speed";
    if (found.size() > 3) found.resize(3);
    std::string said;
    for (size_t i = 0; i < found.size(); ++i) said += (i ? i + 1 == found.size() ? " and " : ", " : "") + found[i].second;
    said[0] = char(std::toupper(static_cast<unsigned char>(said[0])));
    return said;
}

}  // namespace board
