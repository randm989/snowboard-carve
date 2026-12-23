// People farmed here once. One of the four areas in Areas.h: y from 1500 to 3000.
#pragma once

namespace board::areas {

struct Terraces : Plain {
    enum { First = Thing::Own + 3 * ownThings };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Terraces", *wayIn = "";
};

}  // namespace board::areas
