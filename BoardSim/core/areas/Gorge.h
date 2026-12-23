// Streams have cut deep into this side. One of the four areas in Areas.h: y from 0 to 1500.
#pragma once

namespace board::areas {

struct Gorge : Plain {
    enum { First = Thing::Own + 2 * ownThings };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Gorge", *wayIn = "";
};

}  // namespace board::areas
