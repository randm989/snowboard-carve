// The models that are kept out of this repository, in BoardSim/data/private, and what each stands in for. The host reads
// whichever files are there and gives them before the first Scenery is made. Without them everything is as made in code.
// Scenery.h, Skin.h and Person.h say what the files hold. Standard C++17.
#pragma once
#include "Cabin.h"
#include "Life.h"
#include "Person.h"

namespace board {

struct Models {
    static constexpr const char* files[] = {"signpost.shape", "stump.shape", "hollow.shape", "skull.shape", "boat.shape", "plane.shape", "fox.shape", "chair.shape",
        "burnt.shape", "bear.skin", "hare.skin",
        // the people, in the order of Person::Who
        "rook.person", "isa.person", "bram.person", "patrol.person", "sam.person",
        "helmet.person", "beanie.person", "pompom.person", "hood.person", "child.person",
        "cabin.shape"};
    static constexpr int people = 11;  // where they start
    static constexpr int count = int(sizeof files / sizeof files[0]);

    // False if the bytes are not such a model.
    static bool give(int i, const uint8_t* data, size_t size) {
        switch (i) {
            case 0: return Scenery::give(Scenery::Signpost, data, size);
            case 1: return Scenery::give(Scenery::Stump, data, size);
            case 2: return Scenery::give(Scenery::Hollow, data, size);
            case 3: return Scenery::give(Scenery::Skull, data, size);
            case 4: return Scenery::give(Scenery::Boat, data, size);
            case 5: return Scenery::give(Scenery::Plane, data, size);
            case 6: return Scenery::give(Scenery::Fox, data, size);
            case 7: return Scenery::give(Scenery::Chair, data, size) && Scenery::give(Scenery::OldChair, data, size);
            case 8: return Scenery::giveBurnt(data, size);
            case 9: return Life::give(Life::BearSkin, data, size);
            case 10: return Life::give(Life::HareSkin, data, size);
            case people + 10: return glazed(readShape(givenCabin(), data, size));
        }
        return rider::Person::give(i - people, data, size);
    }
};

}  // namespace board
