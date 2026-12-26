// What the other people on the hill can say. Voices.h picks from here, tests/voice_lines.cpp prints it for
// the recordings. Changing a line's words changes no file name; adding one in the middle does, so add at the
// end of its moment.
#pragma once

namespace board {

// The way somebody talks, from their traits.
enum class Manner { Keen, Mellow, Worrier, Learner, Showy, Teacher, Count };
// What the line is for.
enum class Say { Fell, Up, Spin, Half, Air, Startled, Bumped, Tumble, OnLeft, OnRight, Hello, Waiting, Arrived, Reply, SetOff, Landed, Lesson, Count };
// Only said by somebody who feels that way. Any is for everybody.
enum class Feel { Any, Tired, Nervous, High };

struct VoiceLine { Manner manner; Say say; Feel feel; const char* how; const char* words; };

inline const char* nameOf(Manner m) { static const char* const n[] = {"keen", "mellow", "worrier", "learner", "showy", "teacher"}; return n[int(m)]; }
inline const char* nameOf(Say s) {
    static const char* const n[] = {"fell", "up", "spin", "half", "air", "startled", "bumped", "tumble", "onleft", "onright", "hello", "waiting", "arrived", "reply", "setoff", "landed", "lesson"};
    return n[int(s)];
}

inline const VoiceLine voiceLines[] = {
    // Reckless people and straightliners: everything is great.
    {Manner::Keen, Say::Fell, Feel::Any, "calling out, concerned but cheerful", "Whoa! You okay?"},
    {Manner::Keen, Say::Fell, Feel::Any, "impressed, laughing a little", "Oh, that was a big one! You good?"},
    {Manner::Keen, Say::Fell, Feel::Any, "calling out", "You alive down there?"},
    {Manner::Keen, Say::Up, Feel::Any, "cheerful", "Yeah! Shake it off!"},
    {Manner::Keen, Say::Spin, Feel::Any, "shouting, thrilled", "Yeah! So good!"},
    {Manner::Keen, Say::Spin, Feel::Any, "shouting, thrilled", "No way! Do that again!"},
    {Manner::Keen, Say::Half, Feel::Any, "calling out", "Nice one!"},
    {Manner::Keen, Say::Air, Feel::Any, "shouting", "Send it!"},
    {Manner::Keen, Say::Startled, Feel::Any, "laughing", "Whoa! Close one!"},
    {Manner::Keen, Say::Startled, Feel::Any, "shouting, amused", "Hey! I'm right here!"},
    {Manner::Keen, Say::Bumped, Feel::Any, "winded, amused", "Oof! Okay, that hurt."},
    {Manner::Keen, Say::Bumped, Feel::Any, "groaning, then laughing", "Ow! Nice tackle."},
    {Manner::Keen, Say::Tumble, Feel::Any, "laughing at themselves", "Ha! Totally worth it."},
    {Manner::Keen, Say::Tumble, Feel::Any, "calling out", "I'm good! I'm good!"},
    {Manner::Keen, Say::Tumble, Feel::Tired, "exhausted, laughing", "Okay. My legs are gone."},
    {Manner::Keen, Say::OnLeft, Feel::Any, "shouting ahead", "Coming through on your left!"},
    {Manner::Keen, Say::OnRight, Feel::Any, "shouting ahead", "Coming through on your right!"},
    {Manner::Keen, Say::Hello, Feel::Any, "excited", "How good is this snow?"},
    {Manner::Keen, Say::Hello, Feel::Any, "friendly", "Hey! Race you down!"},
    {Manner::Keen, Say::Waiting, Feel::Any, "calling up the hill, impatient but fond", "Hurry up! Snow's getting tracked out!"},
    {Manner::Keen, Say::Arrived, Feel::Any, "eager", "Finally! Let's go, let's go!"},
    {Manner::Keen, Say::Reply, Feel::Any, "out of breath, happy", "I took the scenic route!"},
    {Manner::Keen, Say::SetOff, Feel::Any, "eager", "Okay, dropping in!"},
    {Manner::Keen, Say::SetOff, Feel::High, "thrilled", "Best day ever. Here we go!"},
    {Manner::Keen, Say::Landed, Feel::Any, "shouting for joy", "Woo!"},

    // Experienced people and carvers: calm, seen it all.
    {Manner::Mellow, Say::Fell, Feel::Any, "calm, kind", "You okay there?"},
    {Manner::Mellow, Say::Fell, Feel::Any, "calm, kind", "Take your time. No rush."},
    {Manner::Mellow, Say::Fell, Feel::Any, "sympathetic", "Ooh. Caught an edge, huh?"},
    {Manner::Mellow, Say::Up, Feel::Any, "warm", "There you go."},
    {Manner::Mellow, Say::Spin, Feel::Any, "impressed, calling out", "Now that was clean!"},
    {Manner::Mellow, Say::Spin, Feel::Any, "impressed", "Smooth as butter."},
    {Manner::Mellow, Say::Half, Feel::Any, "approving", "Nice and easy."},
    {Manner::Mellow, Say::Air, Feel::Any, "approving, calling out", "Good air!"},
    {Manner::Mellow, Say::Startled, Feel::Any, "calling out, even", "Easy there."},
    {Manner::Mellow, Say::Startled, Feel::Any, "calling out, even", "Little more room, friend!"},
    {Manner::Mellow, Say::Bumped, Feel::Any, "winded, patient", "Oof. It happens."},
    {Manner::Mellow, Say::Bumped, Feel::Any, "groaning, patient", "All right. Eyes downhill, yeah?"},
    {Manner::Mellow, Say::Tumble, Feel::Any, "amused at themselves", "Well. That's what I get."},
    {Manner::Mellow, Say::Tumble, Feel::Any, "sighing, amused", "All these years, and I still do that."},
    {Manner::Mellow, Say::Tumble, Feel::Tired, "tired, amused", "That's the knees telling me it's lunch."},
    {Manner::Mellow, Say::OnLeft, Feel::Any, "calling ahead, relaxed", "On your left!"},
    {Manner::Mellow, Say::OnRight, Feel::Any, "calling ahead, relaxed", "On your right!"},
    {Manner::Mellow, Say::Hello, Feel::Any, "relaxed", "Morning. Good snow today."},
    {Manner::Mellow, Say::Hello, Feel::Any, "quiet, content", "Not a bad view, is it?"},
    {Manner::Mellow, Say::Waiting, Feel::Any, "to themselves, content", "No hurry. I'll be right here."},
    {Manner::Mellow, Say::Arrived, Feel::Any, "warm", "There you are."},
    {Manner::Mellow, Say::Reply, Feel::Any, "relaxed", "Just taking it in."},
    {Manner::Mellow, Say::SetOff, Feel::Any, "relaxed", "All right. Nice and smooth."},
    {Manner::Mellow, Say::SetOff, Feel::Tired, "tired, content", "One more lap. Then soup."},
    {Manner::Mellow, Say::Landed, Feel::Any, "pleased, quiet", "Still got it."},

    // Careful people, and anybody who has lost their nerve.
    {Manner::Worrier, Say::Fell, Feel::Any, "alarmed, calling out", "Oh no! Are you all right?"},
    {Manner::Worrier, Say::Fell, Feel::Any, "worried", "Don't move! Wait, can you move?"},
    {Manner::Worrier, Say::Fell, Feel::Any, "worried, calling out", "Are you hurt?"},
    {Manner::Worrier, Say::Up, Feel::Any, "relieved", "Oh, thank goodness."},
    {Manner::Worrier, Say::Spin, Feel::Any, "gasping, then amazed", "Oh! Oh, you landed it!"},
    {Manner::Worrier, Say::Spin, Feel::Any, "amazed", "I could never do that!"},
    {Manner::Worrier, Say::Half, Feel::Any, "impressed", "Ooh, careful! That was good, though."},
    {Manner::Worrier, Say::Air, Feel::Any, "alarmed", "Oh, that's high!"},
    {Manner::Worrier, Say::Startled, Feel::Any, "startled, shouting", "Watch out!"},
    {Manner::Worrier, Say::Startled, Feel::Any, "gasping, startled", "Ah! Please don't do that!"},
    {Manner::Worrier, Say::Bumped, Feel::Any, "shaken", "Ow! I knew that would happen."},
    {Manner::Worrier, Say::Bumped, Feel::Any, "shaken", "Ow, ow. Did you not see me?"},
    {Manner::Worrier, Say::Tumble, Feel::Any, "shaken, relieved", "I'm fine. I think I'm fine."},
    {Manner::Worrier, Say::Tumble, Feel::Any, "resigned", "I said this was too steep."},
    {Manner::Worrier, Say::Tumble, Feel::Nervous, "shaken", "Okay. I'm just going to sit here."},
    {Manner::Worrier, Say::OnLeft, Feel::Any, "calling ahead, apologetic", "Sorry! Squeezing by on your left!"},
    {Manner::Worrier, Say::OnRight, Feel::Any, "calling ahead, apologetic", "Sorry! Squeezing by on your right!"},
    {Manner::Worrier, Say::Hello, Feel::Any, "friendly, uneasy", "Is it icy further down?"},
    {Manner::Worrier, Say::Hello, Feel::Any, "friendly, uneasy", "Hi. I'm just working up the nerve."},
    {Manner::Worrier, Say::Waiting, Feel::Any, "calling up the hill, worried", "Are you still up there?"},
    {Manner::Worrier, Say::Arrived, Feel::Any, "relieved", "There you are! I was getting worried."},
    {Manner::Worrier, Say::Reply, Feel::Any, "out of breath", "I was just taking it slow."},
    {Manner::Worrier, Say::SetOff, Feel::Any, "to themselves, steadying", "Okay. Slow turns. Slow turns."},
    {Manner::Worrier, Say::SetOff, Feel::Nervous, "to themselves, afraid", "Don't look down. Don't look down."},
    {Manner::Worrier, Say::Landed, Feel::Any, "astonished", "I didn't mean to do that!"},

    // Beginners and dawdlers: everybody's first day.
    {Manner::Learner, Say::Fell, Feel::Any, "sympathetic", "Ouch! I did that ten minutes ago."},
    {Manner::Learner, Say::Fell, Feel::Any, "friendly, concerned", "You okay? It's softer than it looks, right?"},
    {Manner::Learner, Say::Fell, Feel::Any, "relieved, friendly", "Oh good, it's not just me!"},
    {Manner::Learner, Say::Up, Feel::Any, "impressed", "How did you get up so fast?"},
    {Manner::Learner, Say::Spin, Feel::Any, "amazed, calling out", "Whoa! How do you do that?"},
    {Manner::Learner, Say::Spin, Feel::Any, "amazed", "Did you see that? Did anyone see that?"},
    {Manner::Learner, Say::Half, Feel::Any, "impressed", "Wait, you're riding backwards!"},
    {Manner::Learner, Say::Air, Feel::Any, "awed, calling out", "Whoa!"},
    {Manner::Learner, Say::Startled, Feel::Any, "panicking, shouting", "I don't know how to stop!"},
    {Manner::Learner, Say::Startled, Feel::Any, "startled", "Whoa, whoa, whoa!"},
    {Manner::Learner, Say::Bumped, Feel::Any, "winded, apologetic", "Sorry! Wait, was that me?"},
    {Manner::Learner, Say::Bumped, Feel::Any, "winded", "Ow. Do I get up now?"},
    {Manner::Learner, Say::Tumble, Feel::Any, "resigned, amused", "Yep. That's number twelve."},
    {Manner::Learner, Say::Tumble, Feel::Any, "wailing, amused", "Why is it so slippery?"},
    {Manner::Learner, Say::Tumble, Feel::Tired, "exhausted", "I live here now."},
    {Manner::Learner, Say::OnLeft, Feel::Any, "panicking, shouting ahead", "Left! I'm on your left! I can't stop!"},
    {Manner::Learner, Say::OnRight, Feel::Any, "panicking, shouting ahead", "Right! I'm on your right! I can't stop!"},
    {Manner::Learner, Say::Hello, Feel::Any, "friendly", "Hi! First day. Can you tell?"},
    {Manner::Learner, Say::Hello, Feel::Any, "friendly", "I'm just having a little rest."},
    {Manner::Learner, Say::Waiting, Feel::Any, "calling up the hill, proud", "I made it! Did you see?"},
    {Manner::Learner, Say::Arrived, Feel::Any, "happy", "You're here! I only fell twice!"},
    {Manner::Learner, Say::Reply, Feel::Any, "out of breath", "Coming! Still figuring out my toe edge!"},
    {Manner::Learner, Say::SetOff, Feel::Any, "to themselves, determined", "Okay. I can do this."},
    {Manner::Learner, Say::SetOff, Feel::High, "proud, excited", "I think I'm actually getting it!"},
    {Manner::Learner, Say::Landed, Feel::Any, "amazed at themselves", "I did it! I stayed on my feet!"},

    // Show-offs and jumpers: mostly about themselves.
    {Manner::Showy, Say::Fell, Feel::Any, "teasing, friendly", "Hey, seven out of ten. You okay?"},
    {Manner::Showy, Say::Fell, Feel::Any, "teasing, friendly", "Way to send it! You good?"},
    {Manner::Showy, Say::Fell, Feel::Any, "wincing", "Oh, I felt that from here!"},
    {Manner::Showy, Say::Up, Feel::Any, "friendly", "And they're back!"},
    {Manner::Showy, Say::Spin, Feel::Any, "shouting, impressed", "Okay! Okay, I see you!"},
    {Manner::Showy, Say::Spin, Feel::Any, "impressed, grudging", "Not bad! I taught you that."},
    {Manner::Showy, Say::Half, Feel::Any, "teasing", "Cute! Now do a full three!"},
    {Manner::Showy, Say::Air, Feel::Any, "shouting", "Bigger!"},
    {Manner::Showy, Say::Startled, Feel::Any, "indignant", "Hey! Watch the jacket!"},
    {Manner::Showy, Say::Startled, Feel::Any, "indignant, amused", "Get your own line!"},
    {Manner::Showy, Say::Bumped, Feel::Any, "groaning, dramatic", "Ow! Not in front of everyone!"},
    {Manner::Showy, Say::Bumped, Feel::Any, "groaning, indignant", "I was about to do something amazing!"},
    {Manner::Showy, Say::Tumble, Feel::Any, "breezy", "I meant to do that."},
    {Manner::Showy, Say::Tumble, Feel::Any, "embarrassed, calling out", "Nobody saw that, right?"},
    {Manner::Showy, Say::Tumble, Feel::Tired, "tired, dramatic", "Leave me. Tell my story."},
    {Manner::Showy, Say::OnLeft, Feel::Any, "shouting ahead, cheerful", "On your left! Try to keep up!"},
    {Manner::Showy, Say::OnRight, Feel::Any, "shouting ahead, cheerful", "On your right! Try to keep up!"},
    {Manner::Showy, Say::Hello, Feel::Any, "confident", "Hey. Did you see my last hit?"},
    {Manner::Showy, Say::Hello, Feel::Any, "confident", "Stick around. This'll be good."},
    {Manner::Showy, Say::Waiting, Feel::Any, "calling up the hill, teasing", "Any day now!"},
    {Manner::Showy, Say::Arrived, Feel::Any, "teasing", "Look who finally made it!"},
    {Manner::Showy, Say::Reply, Feel::Any, "breezy", "You can't rush style."},
    {Manner::Showy, Say::SetOff, Feel::Any, "confident", "Okay, everybody watch this."},
    {Manner::Showy, Say::SetOff, Feel::High, "thrilled, confident", "I'm feeling it today!"},
    {Manner::Showy, Say::Landed, Feel::Any, "shouting, triumphant", "Stomped it!"},

    // Whoever is taking the class down.
    {Manner::Teacher, Say::Fell, Feel::Any, "kind, practised", "You all right? Roll to your knees first."},
    {Manner::Teacher, Say::Fell, Feel::Any, "kind, practised", "Good fall! Tucked the arms, perfect."},
    {Manner::Teacher, Say::Up, Feel::Any, "encouraging", "Perfect. Up you get."},
    {Manner::Teacher, Say::Spin, Feel::Any, "impressed, to the class", "See that, everyone? That's lesson forty."},
    {Manner::Teacher, Say::Half, Feel::Any, "approving", "Lovely. Look where you want to go!"},
    {Manner::Teacher, Say::Air, Feel::Any, "calling out", "Bend those knees!"},
    {Manner::Teacher, Say::Startled, Feel::Any, "firm, calling out", "Class here! Slow down, please!"},
    {Manner::Teacher, Say::Startled, Feel::Any, "firm, calling out", "Give the learners some space, please!"},
    {Manner::Teacher, Say::Bumped, Feel::Any, "winded, dry", "And that, class, is why we look."},
    {Manner::Teacher, Say::Tumble, Feel::Any, "dry, amused", "I was demonstrating what not to do."},
    {Manner::Teacher, Say::Hello, Feel::Any, "friendly", "Hello! You're welcome to tag along."},
    {Manner::Teacher, Say::Waiting, Feel::Any, "calling up the hill, encouraging", "One at a time! You're doing great!"},
    {Manner::Teacher, Say::Arrived, Feel::Any, "encouraging", "Everybody here? Well done, all of you."},
    {Manner::Teacher, Say::SetOff, Feel::Any, "calling out, cheerful", "Follow my line, nice and slow!"},
    {Manner::Teacher, Say::Lesson, Feel::Any, "calling back, encouraging", "Look downhill, not at your feet!"},
    {Manner::Teacher, Say::Lesson, Feel::Any, "calling back, encouraging", "Heelside, and now toeside!"},
    {Manner::Teacher, Say::Lesson, Feel::Any, "calling back, encouraging", "Lean with the edge, not before it!"},
    {Manner::Teacher, Say::Lesson, Feel::Any, "calling back, encouraging", "If you feel it slipping, just sit down!"},
};
inline constexpr int voiceLineCount = int(sizeof(voiceLines) / sizeof(voiceLines[0]));
inline constexpr int voicesEach = 2;  // every line is recorded by two people

// Its place among the lines of the same manner and moment, from 1.
inline int numberOf(int line) {
    int n = 1;
    for (int i = 0; i < line; ++i) n += voiceLines[i].manner == voiceLines[line].manner && voiceLines[i].say == voiceLines[line].say;
    return n;
}

}  // namespace board
