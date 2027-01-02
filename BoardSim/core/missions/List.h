// The missions, in the order the menu shows them. To add one, write a function and put it in the list at the end. Nothing
// else needs to change. The people and their lines are placeholders until there is a story.
#pragma once
#include "Mission.h"

namespace board {
namespace missions_ {

inline Mission lastChair() {
    Mission m;
    m.key = "last-chair"; m.title = "Last Chair"; m.kind = "Beat the clock"; m.rating = Rating::Green;
    m.who = "Tove, at the lift";
    m.before = "I'm shutting the lift down in three minutes. Make it down the old road before then and you ride. Otherwise, it's a hike.";
    m.goal = "Get to the bottom before the lift stops.";
    m.after = "Cutting it close. Hop on.";
    m.lost = "The chairs stopped. It's a long hike up.";
    m.course = CourseId::MineRoad;
    m.feel = Mission::Feel::Brisk;
    m.speed = 5.5;  // already moving: the hill begins gently, and nobody dawdles here
    m.seconds = 175; m.fine = 145;
    return m;
}

inline Mission wrongBoard() {
    Mission m;
    m.key = "wrong-board"; m.title = "Wrong Board"; m.kind = "Chase"; m.rating = Rating::Blue;
    m.who = "Mika, outside the hut";
    m.before = "That's my board! They just strapped in and rode off on it. Catch them before they hit the lodge.";
    m.goal = "Catch the rider on Mika's board.";
    m.after = "Oh man. This isn't mine, is it? I'm so sorry.";
    m.lost = "They're gone, and so is Mika's board.";
    m.course = CourseId::TopToBottom;
    m.feel = Mission::Feel::Brisk;
    m.speed = 4;  // already moving: the hill begins gently, and nobody dawdles here
    m.cast = {{"Mika's board", Cast::Rides, {60}, 0.85, 7.9, 3, 2, false, Manner::Learner, 0}};
    m.to = {1100};
    m.meet = 0;
    m.tie = {0, 110, 0, 5};
    return m;
}

inline Mission hotSoup() {
    Mission m;
    m.key = "hot-soup"; m.title = "Hot Soup"; m.kind = "Delivery"; m.rating = Rating::Blue;
    m.who = "Ana, in the kitchen";
    m.before = "Patrol's been out since six. Here's their soup, but the lid's broken. Take it easy, and whatever you do, don't fall.";
    m.goal = "Get the soup down without falling.";
    m.after = "Still hot! Tell Ana we owe her.";
    m.lost = "The soup's in the snow.";
    m.course = CourseId::Gully;
    m.feel = Mission::Feel::Calm;
    m.from = {62};  // below the drop in, where nobody spills a drop yet
    m.falls = 0; m.fragile = "soup";
    return m;
}

inline Mission loserBuys() {
    Mission m;
    m.key = "loser-buys"; m.title = "Loser Buys"; m.kind = "Race"; m.rating = Rating::Blue;
    m.who = "Rook, at the gate";
    m.before = "Three of us, one of you. Last one down buys the hot chocolate. Actually, everyone but the winner buys.";
    m.goal = "Be the first one down.";
    m.after = "Fine. Marshmallows too?";
    m.lost = "Rook takes it with whipped cream.";
    m.course = CourseId::BoarderCross;
    m.feel = Mission::Feel::Brisk;
    m.cast = {{"Rook", Cast::Rides, {4, -2.5}, 0.95, 11.2, 0, 1, false, Manner::Keen, 0}, {"Isa", Cast::Rides, {4, 2.5}, 0.85, 10, 0, 3, false, Manner::Showy, 1}, {"Bram", Cast::Rides, {1, 5}, 0.7, 8.5, 0, 4, false, Manner::Worrier, 0}};
    m.first = true;
    return m;
}

inline Mission oldLine() {
    Mission m;
    m.key = "the-old-line"; m.title = "The Old Line"; m.kind = "Follow a local"; m.rating = Rating::Blue;
    m.who = "Juno, by the trees";
    m.before = "My grandpa cut this line. It's not on the map and I'm not explaining it. Stay in my track and watch where I look.";
    m.goal = "Stay close to Juno, right in the same track.";
    m.after = "Now you know it. Keep it quiet.";
    m.lost = "You lost Juno in the trees.";
    m.course = CourseId::Mountain;
    m.feel = Mission::Feel::Calm;
    m.from = {60, 0, "Old Growth"};
    m.speed = 4;
    // Both start where the line falls: further on it crosses the hill, where a slow start comes to a stop.
    m.cast = {{"Juno", Cast::Leads, {88, 0, "Old Growth"}, 0.95, 7.5, 0, 5, false, Manner::Mellow, 1}};
    m.to = {640, 0, "Old Growth"};
    m.tie = {0, 45, 4, 8};
    return m;
}

inline Mission firstDay() {
    Mission m;
    m.key = "first-day"; m.title = "First Day"; m.kind = "Lead a beginner"; m.rating = Rating::Green;
    m.who = "Joey, first day on a board";
    m.before = "I'll just copy you. Can we go slow? And make big turns? I can do big turns, I think.";
    m.goal = "Lead Joey down. Stay close enough for Joey to follow.";
    m.after = "I did it! Did you see? Let's take another lap!";
    m.lost = "Joey lost sight of you and sat down in the snow.";
    m.course = CourseId::BunnyHill;
    m.feel = Mission::Feel::Calm;
    m.from = {12};
    m.cast = {{"Joey", Cast::Follows, {4}, 0.55, 5, 0, 6, false, Manner::Learner, 1}};
    m.to = {330};
    m.tie = {0, 26, 0, 6};
    return m;
}

inline Mission lastSweep() {
    Mission m;
    m.key = "last-sweep"; m.title = "Last Sweep"; m.kind = "Find a lost rider"; m.rating = Rating::Blue;
    m.who = "Patrol, on the radio";
    m.before = "We're one rider short. Someone dipped into the trees above you and hasn't come out. Follow the tracks before we lose the light.";
    m.goal = "Follow the tracks to the lost rider before it gets dark.";
    m.after = "You found me! I ducked into the trees and then couldn't find my way out.";
    m.lost = "It's too dark to see the tracks. Patrol's taking over with headlamps.";
    m.course = CourseId::Mountain;
    m.feel = Mission::Feel::Calm;
    m.from = {1182, 0, "Last Light"};
    m.speed = 2;
    m.cast = {{"Sam", Cast::Waits, {230, 3, "Lamplighter"}, 0.4, 0, 0, 7, true, Manner::Worrier, 1}};
    m.tracks = {{0, "Last Light", 1190, 1492}, {0, "Lamplighter", 8, 226}};
    m.meet = 0; m.within = 9;
    m.seconds = 95; m.fine = 70;
    m.hours = 17.1; m.hoursLate = 18.7;
    return m;
}

// The campaign begins here. Its scene file has what everybody says. The player and the partner are the two it is about:
// no names, and never a word from either.
inline Mission welcome() {
    Mission m;
    m.key = "welcome"; m.title = "Welcome to Heelside"; m.kind = "The campaign begins"; m.rating = Rating::Green;
    m.who = "Walt, instructor";
    m.before = "First time up here? Good. Grab your partner and come find me at the top. We'll start from the beginning.";
    m.goal = "Learn the basics with Walt and ride down with the group.";
    m.after = "That's all of it. The rest is just more mountain.";
    m.lost = "No rush. We'll go again.";
    m.course = CourseId::BunnyHill;
    m.feel = Mission::Feel::Calm;
    m.from = {6};
    m.speed = 2;
    m.school = m.story = true;
    m.lift = 60;
    m.cast = {{"Walt", Cast::Teaches, {13, 2.6}, 0.95, 9, 1, 3, false, Manner::Mellow, 0},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.75, 8.5, 1.5, 5, true, Manner::Keen, 1},
              {"Joey", Cast::Joins, {10.5, 4.6}, 0.55, 4.6, 2, 6, false, Manner::Learner, 1},
              {"Bram", Cast::Joins, {8.5, 6.4}, 0.6, 5.2, 3, 4, false, Manner::Worrier, 0}};
    return m;
}

// The second day. A long run to look around on, and something at the bottom that nobody else sees.
inline Mission sidewinderDay() {
    Mission m;
    m.key = "sidewinder"; m.title = "The Long Way Home"; m.kind = "Ride with the group"; m.rating = Rating::Green;
    m.who = "Walt, instructor";
    m.before = "Today we're going long. Follow me, take your time, and poke around if something looks good. We'll wait.";
    m.goal = "Follow Walt down at your own pace. The group waits for you.";
    m.after = "You two okay? You went down like somebody pulled the rug out.";
    m.lost = "No rush. We'll go again.";
    m.course = CourseId::Sidewinder;
    m.feel = Mission::Feel::Calm;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = true;
    m.cues = {"heave", "down"};
    m.stops = {112, 640, 1338, 2088, 2262};
    // Between the cliffs a jump and the quick turn, and the deep snow wherever they first ride into it.
    m.teaches = {{"crouch", 345, 520}, {"hop", 345, 560}, {"hop-again", 345, 560}, {"front", 575, 740}, {"flick", 575, 800}, {"flick-back", 575, 800}, {"back", 1375, 2740}, {"float", 1375, 2760}};
    m.cast = {{"Walt", Cast::Teaches, {13, 2.6}, 0.97, 17, 2, 3, false, Manner::Mellow, 0, 17},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.9, 17, 1.5, 5, true, Manner::Keen, 1},
              {"Joey", Cast::Joins, {10.5, 4.6}, 0.85, 16, 2, 6, false, Manner::Learner, 1, 7},
              {"Bram", Cast::Joins, {8.5, 6.6}, 0.85, 16, 3, 4, false, Manner::Worrier, 0, 11},
              {"Rook", Cast::Joins, {14.5, -4.4}, 0.97, 18, 4, 1, false, Manner::Keen, 0, 21},
              {"Isa", Cast::Joins, {11.5, -5.6}, 0.95, 17, 4, 3, false, Manner::Showy, 1, 14}};
    return m;
}

// The third day, in the trees. They lose Walt, and find something else.
inline Mission lostWalt() {
    Mission m;
    m.key = "clearing"; m.title = "Losing Walt"; m.kind = "Ride with the group"; m.rating = Rating::Blue;
    m.who = "Walt, instructor";
    m.before = "There's a packed track in the trees, one board wide. Stay in it and keep me in sight.";
    m.goal = "Follow the packed track through the trees.";
    m.after = "Stay where I can see you.";
    m.lost = "No rush. We'll go again.";
    m.course = CourseId::LostLine;
    m.feel = Mission::Feel::Calm;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = m.finds = true;
    m.ones = 2;
    m.acts = {"in", "reach", "lift", "out", "thaw"};  // AtCabin.h
    m.cues = {"dark", "falls"};
    m.cast = {{"Walt", Cast::Teaches, {19, 1.6}, 0.99, 15, 0, 3, false, Manner::Mellow, 0, 25},
              {"Partner", Cast::Learns, {5.5, -2.6}, 0.99, 14, 0, 5, true, Manner::Keen, 1},
              {"Joey", Cast::Joins, {10.5, 3.2}, 0.99, 14, 0, 6, false, Manner::Learner, 1, 8},
              {"Bram", Cast::Joins, {12.5, -3.4}, 0.99, 14, 0, 4, false, Manner::Worrier, 0, 12},
              {"Rook", Cast::Joins, {17, -2.4}, 0.99, 15, 0, 1, false, Manner::Keen, 0, 21},
              {"Isa", Cast::Joins, {14.8, 2.8}, 0.99, 15, 0, 3, false, Manner::Showy, 1, 16.5}};
    m.cast[0].twos = true;
    return m;
}

// The way home, by the front of the mountain. They have something to sell, and then the hill begins to do things.
inline Mission easyMoney() {
    Mission m;
    m.key = "easy-money"; m.title = "Easy Money"; m.kind = "Ride with the group"; m.rating = Rating::Blue;
    m.who = "Rook, on the lift";
    m.before = "One lift, one long blue, and then we find out what this thing's worth.";
    m.goal = "Ride home with the group.";
    m.after = "Is everybody okay? Okay. Everybody's okay.";
    m.lost = "Once more, from the top.";
    m.course = CourseId::EasyStreet;
    m.feel = Mission::Feel::Calm;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = true;
    m.lift = 235;
    m.ones = 1;
    m.grabs = true;
    m.omens.trips = {{500, 0}, {630, 2}, {760, 3}, {770, 4}};
    m.odd = {"rook", "isa", "bram", "joey", "light", "trees", "waves", "under", "out"};
    m.acts = {"glow", "moved"}; m.top = "one-more";
    m.cues = {"in", "lit"};
    m.cast = {{"Rook", Cast::Joins, {13, 3.0}, 0.97, 18, 1, 1, false, Manner::Keen, 0, 22},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.95, 17, 0.5, 5, true, Manner::Keen, 1},
              {"Isa", Cast::Joins, {14.5, -4.4}, 0.96, 17, 1.5, 3, false, Manner::Showy, 1, 18},
              {"Bram", Cast::Joins, {10.5, 5.6}, 0.92, 17, 0, 4, false, Manner::Worrier, 0, 14},
              {"Joey", Cast::Joins, {10.0, -6.2}, 0.92, 17, 0, 6, false, Manner::Learner, 1, 9}};
    return m;
}

// A plain run at dawn that winds through old woods, with nothing built on it. The mountain puts up a kicker and what to land on wherever they are about to need
// one, and before long there are holes that nobody would get over without. Whoever doesn't make it starts over.
inline Mission oneMore() {
    Mission m;
    m.key = "one-more"; m.title = "Perfect Transitions"; m.kind = "Ride with the group"; m.rating = Rating::Black;
    m.who = "Isa, at the top";
    m.before = "Nobody's built a thing on this one. It's just trees, snow and turns.";
    m.goal = "Get down to the lift. Carve the bends, straighten out for whatever rises, and keep enough speed to clear the holes.";
    m.after = "That's the bottom. That's the lift.";
    m.lost = "Once more, from the top.";
    m.course = CourseId::OnceMore;
    m.feel = Mission::Feel::Calm;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = m.deadly = true;
    m.ones = 1;
    m.omens.glows = true;
    m.odd = {"light", "rises", "hole", "joey", "tests", "last", "end"};
    m.omens.marks = {342, 695, 885, 1065, 1540, 1900};
    m.acts = {"moved"}; m.cues = {"in"};
    m.top = "off-the-mountain";
    m.cast = {{"Rook", Cast::Joins, {13, 3.0}, 0.99, 18, 0.5, 1, false, Manner::Keen, 0, 24},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.97, 17, 0.5, 5, true, Manner::Keen, 1},
              {"Isa", Cast::Joins, {14.5, -4.4}, 0.98, 17, 0.5, 3, false, Manner::Showy, 1, 18},
              {"Bram", Cast::Joins, {10.5, 5.6}, 0.96, 17, 0, 4, false, Manner::Worrier, 0, 34},
              {"Joey", Cast::Joins, {10.0, -6.2}, 0.96, 17, 0, 6, false, Manner::Learner, 1, 29}};
    return m;
}

// Set aside: oneMore() rides in its place. To bring it back, put it in missions() below, and its level from resting[] into levels[] in Courses.h.
// First chair the next morning, after a night of snow. Nobody has been down yet, and there is a track. They follow it, and the ones
// that come to join it, down a run that is steeper and tighter than anything before, to where all of them end.
inline Mission somebody() {
    Mission m;
    m.key = "somebody"; m.title = "Somebody Was Here"; m.kind = "Follow the tracks"; m.rating = Rating::Black;
    m.who = "Isa, at the top";
    m.before = "First chair, fresh snow, nobody's been down yet. So who made that?";
    m.goal = "Follow the tracks down.";
    m.after = "Leave it. Let's get breakfast.";
    m.lost = "Once more, from the top.";
    m.course = CourseId::OldTracks;
    m.feel = Mission::Feel::Calm;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = true;
    m.ones = 1;
    m.omens.glows = true;
    m.follow.wide = 8; m.follow.around = "the-long-way-round";
    m.odd = {"light", "trees", "leans", "strayed", "strayed-again", "back"};
    m.cues = {"in"};
    m.cast = {{"Rook", Cast::Joins, {10.5, 3.4}, 0.97, 18, 0.5, 1, false, Manner::Keen, 0, -13},
              {"Partner", Cast::Learns, {5.5, -2.6}, 0.95, 17, 0.5, 5, true, Manner::Keen, 1, -7},
              {"Isa", Cast::Joins, {12.0, -3.6}, 0.98, 18, 0.5, 3, false, Manner::Showy, 1, -19},
              {"Bram", Cast::Joins, {8.5, 5.8}, 0.95, 17, 0, 4, false, Manner::Worrier, 0, -25},
              {"Joey", Cast::Joins, {8.5, -6.0}, 0.95, 17, 0, 6, false, Manner::Learner, 1, -31}};
    return m;
}

// The fourth day, around noon. They have a buyer, and he waits where the road begins.
inline Mission offTheMountain() {
    Mission m;
    m.key = "off-the-mountain"; m.title = "Off the Mountain"; m.kind = "Ride with the group"; m.rating = Rating::Black;
    m.who = "Rook, at the top";
    m.before = "The guy's parked where the road starts. One black run, straight down, and we're done with this.";
    m.goal = "Get down to the valley road. Clear every hole and stay on the wall.";
    m.after = "It never rang. It never even rang.";
    m.lost = "Once more, from the top.";
    m.course = CourseId::ValleyRoad;
    m.feel = Mission::Feel::Brisk;
    m.speed = 5;  // already moving: the hill begins gently, and nobody dawdles here
    m.from = {6};
    m.outing = m.story = m.deadly = true;
    m.ones = 1;
    m.omens.glows = true;
    m.overAt = 1790; m.overTo = 2062; m.over = {4, 3};
    m.odd = {"light"};
    m.acts = {"moved"}; m.cues = {"in"};
    m.top = "good-riddance";
    m.cast = {{"Rook", Cast::Joins, {13, 3.0}, 0.99, 18, 0.5, 1, false, Manner::Keen, 0, 24},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.97, 17, 0.5, 5, true, Manner::Keen, 1},
              {"Isa", Cast::Joins, {14.5, -4.4}, 0.98, 17, 0.5, 3, false, Manner::Showy, 1, 18},
              {"Bram", Cast::Joins, {10.5, 5.6}, 0.96, 17, 0, 4, false, Manner::Worrier, 0, 34},
              {"Joey", Cast::Joins, {10.0, -6.2}, 0.96, 17, 0, 6, false, Manner::Learner, 1, 29}};
    return m;
}

// Late in the story. Rook has had enough of what they found and throws it into the trees, and the mountain answers.
inline Mission goodRiddance() {
    Mission m;
    m.key = "good-riddance"; m.title = "Good Riddance"; m.kind = "Outrun it"; m.rating = Rating::Black;
    m.who = "Rook, at the edge of the trees";
    m.before = "I'm done with this thing. I throw it, we ride, and nobody ever talks about it again.";
    m.goal = "Stay ahead of the avalanche.";
    m.after = "Everybody's here.";
    m.lost = "Once more, from the top.";
    m.course = CourseId::Runout;
    m.feel = Mission::Feel::Urgent;
    m.from = {188};  // the clearing's edge: it drops away right in front of them
    m.speed = 0;
    m.ones = 1;
    m.story = true;
    m.acts = {"hold", "throw", "break", "run", "found", "dig", "bare", "pull", "free", "glow", "take", "show", "moved"};
    m.top = "put-it-back";
    m.cues = {"landed", "loose", "in", "lit", "out"};
    m.avalanche.head = 46; m.avalanche.pace = 10.2; m.avalanche.middling = 0.97; m.avalanche.soft = 0.72;
    m.avalanche.breaks = 14; m.avalanche.thrower = 0; m.avalanche.into = {5, 40, 5};
    m.avalanche.lost = 2; m.avalanche.loses = 1304; m.avalanche.finder = 4; m.avalanche.helper = 3;
    m.cast = {{"Rook", Cast::Joins, {192, 4.6}, 0.97, 17, 0, 1, false, Manner::Keen, 0, 24},
              {"Partner", Cast::Learns, {188.5, -2.6}, 0.95, 17, 0, 5, true, Manner::Keen, 1, 7},
              {"Isa", Cast::Joins, {193, -4.8}, 0.96, 17, 0, 3, false, Manner::Showy, 1, 30},
              {"Bram", Cast::Joins, {191, 7}, 0.88, 17, 0, 4, false, Manner::Worrier, 0, 17},
              {"Joey", Cast::Joins, {190.5, -7}, 0.88, 17, 0, 6, false, Manner::Learner, 1, 12}};
    return m;
}

// The same night. One track glows, and they follow it back to where all of it began, down everything the mountain has.
inline Mission putItBack() {
    Mission m;
    m.feel = Mission::Feel::Calm;
    m.key = "put-it-back"; m.title = "Put It Back"; m.kind = "Follow the track"; m.rating = Rating::DoubleBlack;
    m.who = "Bram, at the edge of the trees";
    m.before = "We put it back.";
    m.goal = "Follow the glowing track. Don't lose it, and don't stop.";
    m.after = "There.";
    m.lost = "Once more, from the top.";
    m.course = CourseId::NightTrail;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = m.deadly = m.finds = m.returns = m.flows = true;
    m.ones = 1;
    m.omens.glows = true;
    m.omens.marks = {120, 880, 1130, 1385, 1640, 1836, 2165};
    m.odd = {"light", "track", "folds", "over", "again", "steep", "closing", "clear", "strayed", "strayed-again", "back"};
    m.follow.wide = 4.2; m.follow.calls = 1.4; m.follow.loses = 5;
    m.acts = {"in", "put", "right", "leave"};  // AtCabin.h
    m.cues = {"lit"};
    m.cast = {{"Rook", Cast::Joins, {13, 3.0}, 0.99, 18, 0.5, 1, false, Manner::Keen, 0, -15},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.98, 17, 0.5, 5, true, Manner::Keen, 1, -8},
              {"Isa", Cast::Joins, {14.5, -4.4}, 0.99, 17, 0.5, 3, false, Manner::Showy, 1, -36},
              {"Bram", Cast::Joins, {10.5, 5.6}, 0.98, 17, 0, 4, false, Manner::Worrier, 0, -22},
              {"Joey", Cast::Joins, {13.6, -6.0}, 0.98, 17, 0, 6, false, Manner::Learner, 1, -29}};
    return m;
}

// And then a morning like any other. Everybody is as they were on the first day, and it goes all the way to the bottom.
inline Mission theWayDown() {
    Mission m;
    m.feel = Mission::Feel::Calm;
    m.key = "the-way-down"; m.title = "The Way Down"; m.kind = "Ride with the group"; m.rating = Rating::Green;
    m.who = "Isa, at the top";
    m.before = "Joey, do you want to go first?";
    m.goal = "Ride down with the group.";
    m.after = "Can we go again?";
    m.lost = "No rush. We'll go again.";
    m.course = CourseId::HomeRun;
    m.from = {6};
    m.speed = 2;
    m.outing = m.story = m.credits = true;
    m.ones = 2;
    m.omens.glows = true;  // nothing here does. It only has them end up standing together
    m.cues = {"in"};
    m.cast = {{"Joey", Cast::Joins, {15, -1.6}, 0.95, 15, 2, 6, false, Manner::Learner, 1, 27},
              {"Partner", Cast::Learns, {6.5, -2.6}, 0.95, 15, 1.5, 5, true, Manner::Keen, 1},
              {"Isa", Cast::Joins, {12.6, -5.0}, 0.97, 15, 3, 3, false, Manner::Showy, 1, 14},
              {"Bram", Cast::Joins, {10.5, 5.6}, 0.95, 15, 3, 4, false, Manner::Worrier, 0, 18},
              {"Rook", Cast::Joins, {13.5, 3.4}, 0.97, 15, 4, 1, false, Manner::Keen, 0, 22},
              {"Walt", Cast::Meets, {0, 0}, 0.99, 15, 0, 3, false, Manner::Mellow}};
    return m;
}

}  // namespace missions_

inline const std::vector<Mission>& missions() {
    using namespace missions_;
    static const std::vector<Mission> all = {firstDay(), lastChair(), hotSoup(), wrongBoard(), loserBuys(), oldLine(), lastSweep(), welcome(), sidewinderDay(), lostWalt(), easyMoney(), oneMore(), offTheMountain(), goodRiddance(), putItBack(), theWayDown()};
    return all;
}

}  // namespace board
