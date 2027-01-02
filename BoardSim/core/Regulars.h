// The people who ride here, as fixed as characters in a book: how somebody rides, what they wear, how they talk and
// whose voice they have all come from one number, `who`, and nothing else. So they are the same person after every
// restart, on every level and on every machine. What changes from one meeting to the next, how tired or shaken they
// are and what they do, is in Riders.h. Standard C++17, no engine dependency.
//
// Hills of about the same difficulty share their regulars. Changing anything in `make` changes who they all are.
#pragma once
#include "Mountain.h"
#include "RiderFigure.h"
#include "VoiceLines.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace board {

// What stays the same about somebody, each 0 to 1.
struct Nature {
    double skill = 0.5;   // how well they ride
    double nerve = 0.5;   // 0 careful, 1 reckless
    double turns = 0.5;   // 0 points it straight down, 1 carves from side to side
    double air = 0.1;     // how much they like to jump
    double rest = 0.3;    // how often they stop
    double show = 0.2;    // how much it matters who is watching
};

enum class Trait { Beginner, Experienced, Reckless, Cautious, Straightliner, Carver, Jumper, Dawdler, ShowOff, Count };

struct Regular {
    int who = 0;
    Nature nature;
    std::vector<Trait> traits;
    rider::Outfit outfit;
    bool goofy = false;
    Manner manner = Manner::Mellow;
    int voice = 0;       // which of the two people who recorded that manner
    double pitch = 1;    // two people with the same voice are still two people
    bool is(Trait t) const { return std::find(traits.begin(), traits.end(), t) != traits.end(); }
};

class Regulars {
public:
    static constexpr int bands = 6, each = 48;  // by how hard the hill is, and how many know such a hill

    static int band(double hard) { return std::max(0, std::min(bands - 1, int(hard * (bands - 1) + 0.5))); }

    // Everybody who rides hills of that kind. The first ones are those met first.
    static const std::vector<Regular>& of(int band) {
        static const auto all = [] {
            std::array<std::vector<Regular>, bands> made;
            for (int b = 0; b < bands; ++b) {
                int same[int(Manner::Count)] = {};
                for (int i = 0; i < each; ++i) {
                    Regular r = make(b * 100 + i + 1, double(b) / (bands - 1), dealt(b, i));
                    // Voices are dealt out in turn, so that those who sound alike are as few and as far apart as can be.
                    const int nth = same[int(r.manner)]++;
                    static constexpr double pitches[] = {1, 0.94, 1.06, 0.97, 1.03};
                    r.voice = nth % voicesEach;
                    r.pitch = pitches[nth / voicesEach % 5];
                    made[size_t(b)].push_back(std::move(r));
                }
            }
            return made;
        }();
        return all[size_t(band)];
    }

    // The teacher of the class on the easy hills, and the children in it.
    static Regular teacher() {
        Regular r;
        r.who = 901;
        r.nature = {0.95, 0.35, 0.8, 0, 0.1, 0.1};
        mark(r, Trait::Experienced);
        r.outfit = {1.0, 1.0, 0.07, 0.56, 0.55, 0.1, rider::Outfit::Beanie, rider::Outfit::Plain, 1, true};
        r.manner = Manner::Teacher;
        return r;
    }
    static Regular pupil(int nth) {
        Regular r = make(902 + nth, 0);
        r.traits.clear();
        r.nature = {0.42, 0.4, 0.5, 0, 0.1, 0.5};
        mark(r, Trait::Cautious);
        static constexpr double tall[] = {0.7, 0.75, 0.66};
        r.outfit.tall = tall[nth % 3];
        r.outfit.broad = 1.12;
        r.outfit.hat = rider::Outfit::Helmet;
        r.outfit.cut = rider::Outfit::Puffy;
        r.outfit.pack = false;
        r.manner = Manner::Learner;
        r.voice = nth % voicesEach;
        r.pitch = nth < voicesEach ? 1.06 : 1.1;
        return r;
    }
    // Who can't stop, on skis, and who comes after them.
    static Regular child() {
        Regular r = pupil(1);
        r.who = 921;
        r.outfit.tall = 0.68;
        r.outfit.jacket = 0.5;
        r.outfit.trousers = 0.1;
        r.outfit.skis = rider::Outfit::OnSkis;
        r.goofy = false;
        return r;
    }
    static Regular parent() {
        Regular r = named("the parent of that kid", Manner::Worrier, 0);
        r.who = 922;
        r.nature = {0.9, 0.5, 0, 0, 0, 0};
        r.outfit.skis = rider::Outfit::WithPoles;
        r.goofy = false;
        return r;
    }
    // Faster than anybody else on the mountain, and with something to say.
    static Regular giraffe() {
        Regular r = named("the giraffe", Manner::Stoked, 0);
        r.who = 923;
        r.nature = {1, 1, 0, 0, 0, 1};
        r.goofy = false;
        return r;
    }
    // The two who stand beside a big kicker.
    static Regular bro(int nth) {
        Regular r = named(nth ? "the other bro" : "the bro", Manner::Bro, nth);
        r.who = 926 + nth;
        r.nature = {0.8, 0.9, 0.3, 0.9, 0.5, 1};
        r.outfit.cut = nth ? rider::Outfit::Long : rider::Outfit::Baggy;
        r.outfit.hat = nth ? rider::Outfit::Hood : rider::Outfit::Beanie;
        return r;
    }
    // Two friends, one of whom can't slow down.
    static Regular earl() {
        Regular r = named("Earl", Manner::Angry, 0);
        r.who = 924;
        r.nature = {0.3, 1, 0, 0, 0, 0};
        r.goofy = false;
        return r;
    }
    static Regular earlsFriend() {
        Regular r = named("the friend of Earl", Manner::Keen, 0);
        r.who = 925;
        r.nature = {0.9, 1, 0, 0, 0, 0};
        r.goofy = false;
        return r;
    }
    // Somebody with a name, as in a mission: the same name is the same person, wherever they turn up.
    static Regular named(const char* name, Manner manner, int voice) {
        uint32_t h = 2166136261u;
        for (const char* c = name; *c; ++c) h = (h ^ uint8_t(*c)) * 16777619u;
        Regular r = make(1000 + int(h % 1000000u), 0.5);
        r.manner = manner;
        r.voice = voice;
        r.pitch = 0.97 + 0.06 * double(h >> 24) / 255;
        // Joey is a child: the small model, and a higher voice.
        if (std::strcmp(name, "Joey") == 0) {
            r.outfit = {0.74, 1.0, 0.10, 0.46, 0.52, 0.08, rider::Outfit::Helmet, rider::Outfit::Puffy};
            r.pitch = 1.1;
            return r;
        }
        // Those who talk in the scenes look like their painted faces.
        using rider::Outfit;
        struct Known { const char* name; int self; Outfit wears; };
        static const Known known[] = {
            {"Rook", rider::Person::Rook, {1.00, 0.97, 0.10, 0.50, 0.08, 0.30, Outfit::Beanie, Outfit::Plain}},
            {"Isa", rider::Person::Isa, {0.95, 0.96, 0.56, 0.12, 0.30, 0.08, Outfit::Helmet, Outfit::Plain}},
            {"Bram", rider::Person::Bram, {1.05, 1.07, 0.20, 0.10, 0.50, 0.20, Outfit::Pompom, Outfit::Puffy}},
            {"Patrol", rider::Person::Patrol, {1.02, 1.02, 0.08, 0.20, 0.10, 0.06, Outfit::Beanie, Outfit::Plain}},
            {"Sam", rider::Person::Sam, {0.96, 0.95, 0.46, 0.14, 0.24, 0.12, Outfit::Beanie, Outfit::Plain}}};
        for (const Known& k : known) if (std::strcmp(name, k.name) == 0) { r.outfit = k.wears; r.outfit.self = k.self; }
        return r;
    }

private:
    static double part(double v) { return std::max(0.0, std::min(1.0, v)); }

    static void mark(Regular& r, Trait t) {
        Nature& n = r.nature;
        switch (t) {
        case Trait::Beginner: n.skill *= 0.35; n.turns += 0.1; n.rest += 0.3; n.air = 0; break;
        case Trait::Experienced: n.skill = 0.75 + 0.25 * n.skill; break;
        case Trait::Reckless: n.nerve = 0.8 + 0.2 * n.nerve; n.rest *= 0.4; break;
        case Trait::Cautious: n.nerve *= 0.3; n.air *= 0.3; break;
        case Trait::Straightliner: n.turns *= 0.1; n.nerve += 0.2; break;
        case Trait::Carver: n.turns = 0.9; n.skill += 0.15; break;
        case Trait::Jumper: n.air = 0.9; n.skill += 0.1; break;
        case Trait::Dawdler: n.rest = 0.9; n.nerve *= 0.7; break;
        case Trait::ShowOff: n.show = 0.95; n.air += 0.3; break;
        case Trait::Count: break;
        }
        for (double* v : {&n.skill, &n.nerve, &n.turns, &n.air, &n.rest, &n.show}) *v = part(*v);
        r.traits.push_back(t);
    }

    // Who turns up: two in three are larger than life, and no kind comes twice before every other has been. Those who
    // can't ride leave the hard hills to the rest.
    static Manner dealt(int band, int nth) {
        using M = Manner;
        static constexpr int deck = 12;
        static constexpr M easy[deck] = {M::Panicked, M::Stoked, M::Angry, M::Learner, M::Drunk, M::Nice, M::Impatient, M::Frustrated, M::Keen, M::Hungry, M::Mellow, M::Worrier};
        static constexpr M middling[deck] = {M::Stoked, M::Panicked, M::Impatient, M::Showy, M::Angry, M::Nice, M::Drunk, M::Keen, M::Hungry, M::Frustrated, M::Mellow, M::Showy};
        static constexpr M hard[deck] = {M::Stoked, M::Angry, M::Mellow, M::Impatient, M::Showy, M::Nice, M::Hungry, M::Keen, M::Stoked, M::Angry, M::Mellow, M::Impatient};
        const M* from = band <= 1 ? easy : band <= 3 ? middling : hard;
        return from[(nth + 5 * band + 7 * (nth / deck)) % deck];
    }
    // How somebody of that manner rides, whatever they would have been otherwise.
    static void suit(Regular& r, Manner manner, double hard) {
        const auto within = [&](int k, double lo, double hi) { return lo + (hi - lo) * grow::chance(r.who, 40 + k, 333); };
        const auto ride = [&](double skill, double nerve, double turns, double air, double rest, double show, Trait first, Trait then) {
            r.nature = {part(skill + within(0, -0.08, 0.08) + 0.1 * hard), part(nerve + within(1, -0.06, 0.06)), part(turns + within(2, -0.05, 0.05)), air, rest, show};
            r.traits = {first};
            if (then != Trait::Count) r.traits.push_back(then);
        };
        using T = Trait;
        switch (manner) {
        case Manner::Angry: ride(0.72, 0.88, 0.22, 0.1, 0.05, 0.2, T::Experienced, T::Reckless); break;       // barges down the hill
        case Manner::Panicked: ride(0.26, 1.0, 0.02, 0, 0, 0, T::Beginner, T::Straightliner); break;          // straight down, and no idea how to stop
        case Manner::Frustrated: ride(0.24, 0.5, 0.5, 0, 0.8, 0.1, T::Beginner, T::Dawdler); break;           // down again, and sits there
        case Manner::Stoked: ride(0.78, 0.7, 0.55, 0.95, 0.12, 0.9, T::Jumper, T::ShowOff); break;            // jumps off everything
        case Manner::Impatient: ride(0.84, 0.92, 0.08, 0.05, 0, 0.1, T::Experienced, T::Straightliner); break;  // past everybody
        case Manner::Hungry: ride(0.6, 0.72, 0.1, 0, 0.12, 0, T::Straightliner, T::Count); break;             // the shortest way to lunch
        case Manner::Drunk: ride(0.46, 0.85, 0.95, 0.1, 0.35, 0.4, T::Reckless, T::Dawdler); break;           // all over the run
        case Manner::Nice: ride(0.64, 0.3, 0.75, 0.1, 0.4, 0.1, T::Cautious, T::Carver); break;               // slow and tidy, and stops for others
        default:
            if (mannerOf(r) == manner) break;  // rides like it already
            r.traits.clear();
            r.nature = {part(0.45 + 0.4 * hard + within(0, -0.1, 0.1)), within(1, 0.35, 0.65), within(2, 0.35, 0.7), within(3, 0, 0.2), within(4, 0.1, 0.4), within(5, 0, 0.4)};
            mark(r, manner == Manner::Learner ? T::Beginner : manner == Manner::Showy ? T::ShowOff : manner == Manner::Keen ? T::Reckless : manner == Manner::Worrier ? T::Cautious : T::Carver);
        }
    }

    static Manner mannerOf(const Regular& r) {
        if (r.is(Trait::Beginner)) return Manner::Learner;
        if (r.is(Trait::ShowOff) || r.is(Trait::Jumper)) return Manner::Showy;
        if (r.is(Trait::Reckless) || r.is(Trait::Straightliner)) return Manner::Keen;
        if (r.is(Trait::Cautious)) return Manner::Worrier;
        if (r.is(Trait::Experienced) || r.is(Trait::Carver)) return Manner::Mellow;
        if (r.is(Trait::Dawdler)) return Manner::Learner;
        static constexpr Manner others[] = {Manner::Keen, Manner::Mellow, Manner::Worrier};
        return others[r.who % 3];
    }

    // hard: 0 to 1, the hill they know. Beginners keep to the easy ones. Without a manner it follows from how they ride.
    static Regular make(int who, double hard, Manner manner = Manner::Count) {
        int draw = 0;
        const auto any = [&] { return grow::chance(who, ++draw, 333); };
        const auto within = [&](double lo, double hi) { return lo + (hi - lo) * any(); };
        Regular r;
        r.who = who;
        Nature& n = r.nature;
        n.skill = part(0.35 + 0.45 * hard + within(-0.2, 0.2));
        n.nerve = within(0.25, 0.75);
        n.turns = within(0.3, 0.75);
        n.air = within(0, 0.25);
        n.rest = within(0.1, 0.5);
        n.show = within(0, 0.4);
        // One trait for how good they are, perhaps, one for how they ride, and now and then an odd one.
        const double skill = any();
        if (skill < 0.55 - 0.9 * hard) mark(r, Trait::Beginner); else if (skill > 0.85 - 0.45 * hard) mark(r, Trait::Experienced);
        const double heart = any();
        if (heart < 0.25) mark(r, Trait::Reckless); else if (heart < 0.5 - 0.2 * hard) mark(r, Trait::Cautious);
        const bool new_ = r.is(Trait::Beginner);
        const double way = any();
        if (way < 0.2) mark(r, Trait::Straightliner); else if (way < 0.45 && !new_) mark(r, Trait::Carver);
        const double odd = any();
        if (odd < 0.25 && !new_) mark(r, Trait::Jumper); else if (odd < 0.4) mark(r, Trait::Dawdler); else if (odd < 0.52) mark(r, Trait::ShowOff);
        if (manner != Manner::Count) suit(r, manner, hard);
        // Clothes say a little about who is in them.
        using rider::Outfit;
        Outfit& o = r.outfit;
        const double pale = within(0.48, 0.6), dark = within(0.05, 0.16);
        const bool light = any() < 0.45;
        o.jacket = light ? pale : dark;
        o.trousers = any() < 0.8 ? (light ? dark : pale) : (light ? 0.42 : 0.2);
        o.hatTone = any() < 0.5 ? 0.06 : 0.55;
        o.boardTone = within(0.04, 0.3);
        o.tall = within(0.92, 1.05);
        o.broad = within(0.93, 1.1);
        o.hat = n.skill < 0.3 || n.nerve < 0.3 ? Outfit::Helmet : Outfit::Hat(int(within(0, 3.99)));
        o.cut = n.air > 0.5 ? (any() < 0.5 ? Outfit::Baggy : Outfit::Long) : Outfit::Cut(int(within(0, 3.99)));
        o.pattern = int(within(0, 3.99));
        o.pack = any() < 0.18;
        r.goofy = any() < 0.35;
        r.manner = manner != Manner::Count ? manner : mannerOf(r);
        return r;
    }
};

}  // namespace board
