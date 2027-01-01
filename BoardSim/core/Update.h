// Whether a newer version of the game is out. What is asked for lies at download.joshrutz.com, see Release/README.md.
#pragma once
#include "Json.h"
#include <cmath>
#include <string>

namespace board {

struct Update {
    static constexpr const char* where = "https://download.joshrutz.com/";

    enum Stage { None, Offered, Fetching, Fetched, Failed };
    Stage stage = None;
    int version = 0;      // the newest
    std::string file;     // its installer, below `where`
    double size = 0;      // of that, bytes
    double got = 0;       // of them so far

    // Takes what latest.json says. Anything odd counts as nothing new, so that a broken file never troubles a player.
    bool read(const std::string& words, int ours) {
        Json all;
        if (!Json::read(words, all).empty()) return false;
        const Json *v = all.find("version"), *f = all.find("file"), *s = all.find("size");
        if (!v || !f || !s || v->kind != Json::Number || f->kind != Json::Text || s->kind != Json::Number) return false;
        if (!(v->number > ours && v->number < 1e6 && s->number > 0 && s->number < 1e11)) return false;
        const std::string name = "Heelside-Setup-" + std::to_string(int(v->number)) + ".exe";
        if (f->text != name) return false;  // nothing else is ever fetched and run
        stage = Offered; version = int(v->number); file = name; size = s->number; got = 0;
        return true;
    }
    int percent() const { return size > 0 ? int(std::floor(100 * std::min(1.0, got / size))) : 0; }
};

}
