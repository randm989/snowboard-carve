// Where the photographers stand on the runs of the game, but for those that a run's own file places (Layout::photographers).
// tools/find_photos.cpp finds such spots and prints these lines. Run it again for a run that has changed: test_photos says when somebody
// stands in the way, or sees nothing any more. Standard C++17, no engine dependency.
//
// Nobody waits on green runs, where there is nothing worth a picture, nor on the open mountain or the land that folds.
#pragma once
#include "Layout.h"

namespace board {

struct PhotoSpot {
    int run;                          // a CourseId
    Photographer::Wants wants;
    double x, y, x0, x1, y0, y1, passes;  // as in Photographer
    double lucky = 0, wildX = 0, wildY = 0, denX = 0, denY = 0;  // and these, for the special ones
    Photographer stands() const {
        const bool air = wants == Photographer::Air;
        Photographer p{x, y, {}, wants == Photographer::Carve ? std::max(x0, passes - 40) : x0, x1, y0, y1, air ? x1 + 1 : passes, 1};  // a turn higher up isn't the one
        p.wants = wants;
        p.lucky = lucky; p.wildX = wildX; p.wildY = wildY; p.denX = denX; p.denY = denY;
        p.high = air ? 9.5 : wants == Photographer::Trail ? 8.5 : 5;
        return p;
    }
};

namespace photo_spots {
constexpr auto Air = Photographer::Air;
constexpr auto Carve = Photographer::Carve;
constexpr auto Trail = Photographer::Trail;
inline constexpr PhotoSpot all[] = {
    // Tree Run
    {2, Carve, 236.1, 9.7, 207, 248, -7, 24, 233},
    // Ricochet
    {32, Carve, 1241.4, -91.8, 1227, 1277, -96, -70, 1262},  // the sun behind them
    {32, Air, 160.1, 37.1, 111, 145, 37, 56, 136},
    {32, Air, 303.3, -37.0, 282, 319, -26, -3, 307},
    {32, Carve, 590.0, -31.0, 569, 629, -31, -5, 608},
    {32, Carve, 928.7, -1.3, 881, 942, -9, 20, 915},
    {32, Air, 1086.9, -129.7, 1049, 1090, -133, -112, 1076, 0.3, 1066, -117},
    {32, Carve, 1497.0, -36.5, 1477, 1522, -59, -34, 1509},
    // High Wire
    {28, Air, 88.9, -2.8, 51, 88, -11, 7, 77},
    {28, Air, 456.0, 45.9, 450, 486, 17, 35, 476, 0.35, 465, 21},  // the sun behind them
    {28, Air, 636.9, -5.1, 596, 634, -26, -2, 620},
    {28, Air, 1053.3, -0.1, 1014, 1054, -5, 20, 1036},
    {28, Carve, 1342.7, 32.7, 1333, 1366, 7, 25, 1357},  // the sun behind them
    // Bottomless
    {36, Carve, 335.8, -8.8, 297, 346, -32, -7, 331},
    {36, Carve, 450.1, 19.5, 417, 475, -3, 21, 455},
    // Big Park, Crossed
    {29, Air, 125.7, 11.9, 91, 142, 9, 27, 124},
    {29, Air, 532.3, -37.2, 506, 562, -12, 6, 535},
    {29, Air, 2118.7, 19.7, 2070, 2115, 7, 25, 2101},
    // Park Avenue
    {30, Air, 1394.7, -71.1, 1355, 1395, -97, -78, 1382},
    {30, Air, 1961.4, 112.2, 1932, 1982, 75, 100, 1958},
    {30, Air, 2461.9, 99.4, 2429, 2478, 73, 99, 2455},
    // Goat Path
    {19, Carve, 117.3, 6.0, 76, 134, -15, 10, 115},
    {19, Carve, 359.6, -40.4, 341, 380, -63, -35, 369},
    {19, Carve, 722.1, 2.1, 686, 774, -24, 8, 728},
    // Knuckles
    {20, Carve, 219.8, -37.5, 190, 259, -41, -15, 225},
    {20, Carve, 535.6, 40.0, 498, 549, 26, 54, 537},
    {20, Air, 650.2, 22.6, 601, 649, 11, 33, 632},
    {20, Carve, 759.2, 4.5, 715, 756, -18, 1, 749},
    {20, Carve, 851.2, 1.8, 819, 873, -13, 7, 856},
    // The Keyhole
    {21, Carve, 430.3, 26.8, 391, 438, 1, 23, 422},
    {21, Trail, 318.0, -3.5, 262, 330, -12, 16, 291},  // out of the chute, straight at the camera
    {21, Air, 547.0, 41.3, 505, 554, 5, 32, 532},
    {21, Air, 784.6, 20.5, 736, 787, -6, 20, 762},
    {21, Carve, 856.7, -13.3, 806, 907, -12, 15, 877},  // the sun behind them
    // The Spines
    {27, Air, 1045.3, -54.3, 997, 1046, -80, -54, 1023},
    // Fire in the Hole
    {15, Carve, 121.6, 38.8, 101, 154, 17, 41, 135},  // the sun behind them
    {15, Carve, 762.2, 12.1, 734, 787, -7, 17, 767},
    {15, Carve, 1050.5, -19.5, 1012, 1062, -16, 13, 1044},
};
}  // namespace photo_spots

}  // namespace board
