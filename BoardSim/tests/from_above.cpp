// The lines of runs seen from above, for a picture: "run <name>", then x, y and half the width every 4 m down the hill, and the same for each "way" beside it.
// Build and call it like route.cpp.
#include "LevelFile.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
using namespace board;

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        CourseId id = CourseId::BunnyHill;
        const std::string file = argv[i];
        if (file.size() > 5 && file.substr(file.size() - 5) == ".json") { std::ifstream in(file); std::stringstream text; text << in.rdbuf(); id = LevelFile::give(file, text.str()); }
        else for (const Level& l : levels) if (file == l.key) id = l.id;
        const Course c(id);
        std::printf("run %s\n", levelOf(id).name);
        for (double x = 0; x <= c.length; x += 4) std::printf("%.1f %.1f %.1f\n", x, c.trackCentre(x), c.trackHalf(x));
        for (const Way& w : c.ways()) if (w.sign) { std::printf("way %s\n", w.name); for (double x = w.x0; x <= w.x1; x += 4) std::printf("%.1f %.1f %.1f\n", x, w.line(x), w.half(x)); }
    }
}
