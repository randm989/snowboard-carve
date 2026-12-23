// Birch woods. One of the four areas in Areas.h: y from -1500 to 0.
#pragma once

namespace board::areas {

struct Birches : Plain {
    enum { First = Thing::Own + 1 * ownThings };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Birches", *wayIn = "";
};

}  // namespace board::areas
