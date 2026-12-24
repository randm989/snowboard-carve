// The missions, in the order the menu shows them. To add one, write a function and put it in the list at the end. Nothing
// else needs to change. The people and their lines are placeholders until there is a story.
#pragma once
#include "Mission.h"

namespace board {
namespace missions_ {

inline Mission lastChair() {
    Mission m;
    m.key = "last-chair"; m.title = "Last Chair"; m.kind = "Against the clock"; m.rating = Rating::Green;
    m.who = "Tove, at the lift";
    m.before = "I'm closing the lift in a minute. If you're down here before then, you ride up. If not, you walk.";
    m.goal = "Reach the bottom before the lift stops.";
    m.after = "Cutting it fine. On you get.";
    m.lost = "The chairs have stopped. It is a long walk up.";
    m.course = CourseId::LongCarve;
    m.seconds = 66; m.fine = 52;
    return m;
}

inline Mission wrongBoard() {
    Mission m;
    m.key = "wrong-board"; m.title = "Wrong Board"; m.kind = "Chase"; m.rating = Rating::Blue;
    m.who = "Mika, outside the hut";
    m.before = "That's my board! They've just walked out and ridden off on it. They have no idea. Catch them before the lodge!";
    m.goal = "Catch up with the rider on Mika's board.";
    m.after = "Oh no. This isn't mine, is it? I am so sorry.";
    m.lost = "They're gone, and so is Mika's board.";
    m.course = CourseId::TopToBottom;
    m.cast = {{"Mika's board", Cast::Rides, {50}, 0.85, 7.9, 3, 2, false, Manner::Learner, 0}};
    m.to = {1100};
    m.meet = 0;
    m.tie = {0, 110, 0, 5};
    return m;
}

inline Mission hotSoup() {
    Mission m;
    m.key = "hot-soup"; m.title = "Hot Soup"; m.kind = "Delivery"; m.rating = Rating::Blue;
    m.who = "Ana, in the kitchen";
    m.before = "Patrol have been out since six. This is their soup, and the lid doesn't close. Don't rush, and don't you dare fall.";
    m.goal = "Bring the soup down without falling.";
    m.after = "Still hot! Tell Ana we love her.";
    m.lost = "The soup is in the snow.";
    m.course = CourseId::CatTrack;
    m.falls = 0; m.fragile = "soup";
    return m;
}

inline Mission loserBuys() {
    Mission m;
    m.key = "loser-buys"; m.title = "Loser Buys"; m.kind = "Race"; m.rating = Rating::Blue;
    m.who = "Rook, at the gate";
    m.before = "Three of us, one of you. Last one down buys the cocoa. Actually, everyone but the first one down buys the cocoa.";
    m.goal = "Be the first one down.";
    m.after = "Fine. Marshmallows too?";
    m.lost = "Rook takes it with cream.";
    m.course = CourseId::BoarderCross;
    m.cast = {{"Rook", Cast::Rides, {4, -2.5}, 0.95, 11.2, 0, 1, false, Manner::Keen, 0}, {"Isa", Cast::Rides, {4, 2.5}, 0.85, 10, 0, 3, false, Manner::Showy, 1}, {"Bram", Cast::Rides, {1, 5}, 0.7, 8.5, 0, 4, false, Manner::Worrier, 0}};
    m.first = true;
    return m;
}

inline Mission oldLine() {
    Mission m;
    m.key = "the-old-line"; m.title = "The Old Line"; m.kind = "Follow a local"; m.rating = Rating::Black;
    m.who = "Juno, by the trees";
    m.before = "My grandfather cut this line. It isn't on the map and I'm not going to explain it. Stay in my track and look where I look.";
    m.goal = "Stay close to Juno, in the same track.";
    m.after = "Now you know it. Don't tell everyone.";
    m.lost = "Juno is gone between the trees.";
    m.course = CourseId::Mountain;
    m.from = {30, 0, "Old Growth"};
    m.speed = 4;
    m.cast = {{"Juno", Cast::Leads, {44, 0, "Old Growth"}, 0.95, 7.5, 0, 5, false, Manner::Mellow, 1}};
    m.to = {640, 0, "Old Growth"};
    m.tie = {0, 45, 4, 8};
    return m;
}

inline Mission firstDay() {
    Mission m;
    m.key = "first-day"; m.title = "First Day"; m.kind = "Lead a beginner"; m.rating = Rating::Green;
    m.who = "Pip, first day on a board";
    m.before = "I'll just do what you do. Can you go slowly? And do big turns? I can do big turns. I think.";
    m.goal = "Lead Pip down. Stay close enough to be followed.";
    m.after = "I did it! Did you see? Again!";
    m.lost = "Pip lost sight of you and sat down in the snow.";
    m.course = CourseId::BunnyHill;
    m.from = {12};
    m.cast = {{"Pip", Cast::Follows, {4}, 0.55, 5, 0, 6, false, Manner::Learner, 1}};
    m.to = {330};
    m.tie = {0, 26, 0, 6};
    return m;
}

inline Mission lastSweep() {
    Mission m;
    m.key = "last-sweep"; m.title = "Last Sweep"; m.kind = "Find somebody"; m.rating = Rating::Black;
    m.who = "Patrol, on the radio";
    m.before = "We're one short. Somebody left the run above you and hasn't come out. There is one set of tracks. Follow it before the light goes.";
    m.goal = "Follow the tracks to the lost rider before dark.";
    m.after = "You came! I took a turn into the trees and then it was all trees.";
    m.lost = "It is too dark to see the tracks. Patrol take over with lamps.";
    m.course = CourseId::Mountain;
    m.from = {330, 0, "Last Light"};
    m.speed = 4;
    m.cast = {{"Sam", Cast::Waits, {330, 3, "Lamplighter"}, 0.4, 0, 0, 7, true, Manner::Worrier, 1}};
    m.tracks = {{0, "Last Light", 338, 640}, {0, "Lamplighter", 8, 326}};
    m.meet = 0; m.within = 9;
    m.seconds = 95; m.fine = 70;
    m.hours = 17.1; m.hoursLate = 18.7;
    return m;
}

}  // namespace missions_

inline const std::vector<Mission>& missions() {
    using namespace missions_;
    static const std::vector<Mission> all = {firstDay(), lastChair(), hotSoup(), wrongBoard(), loserBuys(), oldLine(), lastSweep()};
    return all;
}

}  // namespace board
