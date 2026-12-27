// Standing up, gliding, a first edge. Even and gentle, so everything that happens is the rider's doing.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout bunnyHill() {
    Layout l;
    l.wild = {8, 0, 0, 1};
    l.pitch = 8.0;
    l.sections = {{0, "Glide", "Stand tall on a flat base and let it run.", "Leave it alone and let it run."},
                  {80, "First edge", "Press one edge gently and lean the same way.", "Steer a little to one side and let it come around."},
                  {240, "Stop", "Turn across the hill, then sink onto the uphill edge.", "Steer all the way to one side and hold it there."}};
    // Balloons. Beyond about 200 m the haze would have them.
    l.sights = {{Sight::Balloon, 185, -62, 0, 1, 7}, {Sight::Balloon, 325, -48, 0.6, 1, 13}, {Sight::Balloon, 440, -14, 1.1, 1.1, 20}};
    return l;
}

}  // namespace board::levels_
