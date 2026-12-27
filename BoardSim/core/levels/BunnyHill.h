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
    l.sights = {{Sight::Balloon, 170, -75, 0, 1, 19}, {Sight::Balloon, 285, -50, 0.6, 0.9, 36}, {Sight::Balloon, 330, 115, 1.1, 1.1, 34}};
    return l;
}

}  // namespace board::levels_
