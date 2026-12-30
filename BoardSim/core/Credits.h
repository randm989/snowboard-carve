// The credits of the campaign: cards in the middle of the picture while its last run is ridden, by how far down it somebody is
// and not by the clock, so that nobody misses one by riding fast. Standard C++17, no engine dependency.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace board {

struct Credit { const char* what; const char* who; };  // a small line, and the names under it. Without the small line the names are the title

struct Credits {
    static const std::vector<Credit>& all() {
        static const std::vector<Credit> cards = {
            {"", "Heelside"},
            {"A game by", "Josh"},
            {"Built with", "Claude"},
            {"Words written with", "Gemini"},
            {"Portraits, brush marks and opening film made with", "Kling"},
            {"Props made with", "Tripo"},
            {"Sounds made with", "ElevenLabs"},
            {"On the mountain", "Isa, Joey, Bram and Rook"},
            {"At the lift", "Walt"},
            {"And", "you two"},
            {"", "Thanks for riding"},
        };
        return cards;
    }
    static constexpr double from = 90, keeps = 170;  // m down the run that they begin, and before its end that they stop

    // Which one shows at x on a run that is `length` m long, or -1, and how clearly, 0 to 1.
    struct Showing { int card = -1; double clear = 0; };
    static Showing at(double x, double length) {
        const double each = (length - keeps - from) / double(all().size()), n = (x - from) / each;
        if (n < 0 || n >= double(all().size())) return {};
        const double in = n - std::floor(n);
        return {int(n), std::max(0.0, std::min({1.0, in / 0.12, (0.86 - in) / 0.12}))};
    }
};

}  // namespace board
