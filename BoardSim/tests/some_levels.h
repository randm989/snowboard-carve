#pragma once
// The levels a slow test goes through. All of them, unless LEVELS names a few (LEVELS="gully park"), as BoardSim/check.sh does while
// somebody is still working on a change: one of each kind, and those that were changed. GitHub always goes through all.
// Only for tests that say something about each level by itself. One that counts levels, or checks saves, needs all of them.
#include "../core/Courses.h"
#include <cstdlib>
#include <string>
#include <vector>

inline const std::vector<board::Level>& someLevels() {
    static const std::vector<board::Level> some = [] {
        const char* named = std::getenv("LEVELS");
        const std::string wanted = named && *named ? " " + std::string(named) + " " : "";
        std::vector<board::Level> out;
        for (const board::Level& l : board::levels) if (wanted.empty() || wanted.find(" " + std::string(l.key) + " ") != std::string::npos) out.push_back(l);
        return out;
    }();
    return some;
}
