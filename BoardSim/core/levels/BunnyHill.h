// Standing up, gliding, a first edge. Even and gentle, so everything that happens is the rider's doing.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout bunnyHill() {
    Layout l;
    l.pitch = 8.0;
    l.sections = {{0, "Glide", "Stand still on a flat board and let it run."},
                  {80, "First edge", "Press one edge gently and lean the same way."},
                  {240, "Stop", "Turn across the hill, then sit onto the uphill edge."}};
    return l;
}

}  // namespace board::levels_
