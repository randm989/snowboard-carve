// What the animals, the lift and the other riders have to tell each other, so that somebody can stop to photograph a
// bear, or fall out of a chair (Scenes in Riders.h). It hangs on the Course, which both Life.h and Riders.h know, so no host
// has to pass anything on. Nothing here changes the player's ride. Standard C++17, no engine dependency.
#pragma once
#include "BoardSim.h"
#include <vector>

namespace board {

struct Moments {
    // Written by Life, once a frame: what is out near the player and worth a picture.
    struct Animal { enum Kind { Bear, Hare, Elk, Bird } kind; Vec3 pos; bool moves; };
    std::vector<Animal> animals;
    double liftSeconds = -1;  // the clock that the chairs are drawn by, or less than 0 before the first picture
    // Written by Riders: a stranger in a chair who rocks about, and then isn't in it any more.
    struct Lifted { int chair = -1, seat = 0; double wild = 0; bool off = false; } lifted;  // chair counts through all lifts, as Life::emptyChair does
    // A body that has landed in deep snow: Life plays the sound of it and clears this.
    struct Flump { Vec3 at; double loud; };
    std::vector<Flump> flumps;
    void clear() { lifted = {}; flumps.clear(); }
};

}  // namespace board
