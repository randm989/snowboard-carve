// Which player has which controller. Each is known by a number that stays its own while it comes and goes, so one that runs
// flat or drops its connection comes back to the same player. Standard C++17.
//
// Josh, 2026-12-25: the first player always has a controller, as a keyboard has too few keys for two. The second gets the
// next one, or the keyboard while there is none.
#pragma once
#include "Pair.h"
#include <algorithm>
#include <vector>

namespace board {

class PadSeats {
public:
    // The one the first player already rides with.
    void begin(int64_t mine) { own_[0] = std::max<int64_t>(0, mine); own_[1] = 0; there_.clear(); }
    // All that are connected now.
    void see(const std::vector<int64_t>& there) {
        there_ = there;
        // A new one goes to whoever is without, the first player first. That also puts a spare in the place of a flat one.
        for (int i = 0; i < 2; ++i) if (!has(i)) for (const int64_t pad : there_) if (pad != own_[1 - i]) { own_[i] = pad; break; }
    }
    // Also lets the first player have the second's when their own is gone.
    void swap() { if (has(1)) std::swap(own_[0], own_[1]); }
    bool has(int half) const { return own_[half] > 0 && std::find(there_.begin(), there_.end(), own_[half]) != there_.end(); }
    // A controller, Pair::Keys or Pair::Nothing. Whoever lost theirs can use the keyboard, unless the other one needs it.
    int64_t of(int half) const {
        if (has(half)) return own_[half];
        return half == 1 || has(1) ? int64_t(Pair::Keys) : int64_t(Pair::Nothing);
    }

private:
    int64_t own_[2] = {};  // 0 for never had one
    std::vector<int64_t> there_;
};

}  // namespace board
