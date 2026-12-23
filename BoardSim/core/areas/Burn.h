// A forest that burnt long ago. One of the four areas in Areas.h: y from -3000 to -1500.
#pragma once

namespace board::areas {

struct Burn : Plain {
    enum { First = Thing::Own + 0 * ownThings };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Burn", *wayIn = "";
};

}  // namespace board::areas
