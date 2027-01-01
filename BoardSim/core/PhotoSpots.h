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
    Photographer stands() const {
        const bool air = wants == Photographer::Air;
        Photographer p{x, y, {}, wants == Photographer::Carve ? std::max(x0, passes - 40) : x0, x1, y0, y1, air ? x1 + 1 : passes, 1};  // a turn higher up isn't the one
        p.wants = wants;
        p.high = air ? 9.5 : wants == Photographer::Trail ? 8.5 : 6;
        return p;
    }
};

namespace photo_spots {
constexpr auto Air = Photographer::Air;
constexpr auto Carve = Photographer::Carve;
constexpr auto Trail = Photographer::Trail;
inline constexpr PhotoSpot all[] = {
    // Tree Run
    {2, Carve, 236.1, 9.7, 207, 248, -7, 13, 233},
    // Ricochet
    {32, Air, 141.5, 26.1, 112, 150, 26, 48, 139},
    {32, Carve, 535.6, 1.1, 500, 552, -22, 6, 537},
    {32, Carve, 789.1, -1.7, 771, 814, -27, 3, 798},
    {32, Air, 1180.3, -98.4, 1153, 1192, -102, -80, 1180},
    {32, Air, 1401.6, -35.3, 1389, 1424, -59, -38, 1414},
    {32, Carve, 1637.0, -24.9, 1610, 1664, -53, -17, 1646},
    // High Wire
    {28, Air, 616.7, 2.2, 596, 634, -25, -2, 620},
    {28, Air, 1027.2, 21.4, 1014, 1054, -5, 20, 1036},
    {28, Carve, 1314.9, 22.1, 1277, 1328, 16, 39, 1311},
    // Bottomless
    {36, Carve, 116.0, -15.8, 47, 128, -16, 12, 107},
    {36, Carve, 199.5, -17.5, 142, 214, -26, 0, 191},
    {36, Carve, 450.1, 19.5, 417, 475, -3, 21, 455},
    {36, Carve, 533.0, 27.8, 496, 549, -3, 27, 526},
    {36, Carve, 690.2, 0.6, 662, 706, -15, 7, 693},
    // Big Park, Crossed
    {29, Air, 125.7, 11.9, 91, 142, 9, 27, 124},
    {29, Air, 534.2, -11.9, 506, 562, -12, 6, 535},
    {29, Air, 2102.8, 21.3, 2070, 2115, 7, 25, 2101},
    // Park Avenue
    {30, Air, 280.7, 120.1, 247, 295, 85, 113, 275},
    {30, Air, 1395.3, -71.2, 1355, 1396, -96, -76, 1382},
    {30, Air, 1957.2, 91.2, 1932, 1982, 88, 112, 1958},
    {30, Air, 2457.3, 112.3, 2429, 2482, 87, 116, 2455},
    {30, Air, 4017.8, 60.0, 3975, 4035, 33, 57, 4012},
    // Goat Path
    {19, Carve, 77.3, -0.8, 40, 88, -13, 19, 74},
    {19, Carve, 371.6, -57.9, 341, 380, -63, -35, 369},
    {19, Carve, 536.3, -42.9, 502, 558, -71, -40, 538},
    {19, Carve, 746.6, 5.2, 695, 776, -15, 5, 746},
    // Knuckles
    {20, Carve, 103.0, -14.7, 0, 124, -37, -8, 96},
    {20, Carve, 388.9, 29.6, 348, 407, 24, 44, 391},
    {20, Carve, 451.9, 48.5, 420, 464, 20, 48, 450},
    {20, Carve, 636.3, 27.3, 604, 667, 4, 34, 635},
    {20, Carve, 759.2, 4.5, 715, 756, -18, 1, 749},
    {20, Carve, 851.2, 1.8, 819, 873, -13, 7, 856},
    // The Keyhole
    {21, Carve, 108.8, -19.3, 31, 139, -20, 5, 104},
    {21, Trail, 318.0, -3.5, 262, 330, -12, 16, 291},  // out of the chute, straight at the camera
    {21, Air, 532.2, 37.1, 507, 554, 4, 30, 533},
    {21, Air, 760.0, 17.1, 736, 787, -8, 20, 762},
    {21, Carve, 870.6, 3.2, 805, 887, -2, 16, 875},
    // The Spines
    {27, Carve, 149.1, -21.9, 116, 162, -19, -1, 145},
    {27, Carve, 556.2, -62.4, 459, 587, -66, -47, 556},
    {27, Carve, 683.0, -71.6, 608, 711, -73, -55, 681},
    {27, Carve, 881.6, -24.4, 844, 891, -29, -11, 884},
    {27, Air, 1021.6, -58.0, 997, 1047, -78, -57, 1023},
    // Fire in the Hole
    {15, Carve, 762.2, 12.1, 734, 787, -7, 17, 767},
    {15, Carve, 886.3, 9.4, 867, 906, -18, 12, 896},
    {15, Carve, 1050.5, -19.5, 1012, 1062, -16, 13, 1044},
};
}  // namespace photo_spots

}  // namespace board
