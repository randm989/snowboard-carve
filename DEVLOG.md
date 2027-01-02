# How Heelside was made

Notes for anyone explaining this game on video: what was built, why, and what went wrong on the way. They cover the start of the project on the night of 21 December 2026 up to late evening on 23 December, about 47 hours. Add to them as the work goes on (see the end).

**Who did what.** One person designed the game, rode it and judged how it felt. In these notes that is "the designer". Claude, an AI, wrote the code and ran the tests, for much of the time as several sessions working side by side on different parts. The commit history shows this too, so a video can say it plainly.

Codes such as `7a8c934` are commits in this repository. Put one after `https://github.com/randm989/snowboard-carve/commit/` to see that change.

## The short version

Most snowboarding games are about tricks. Heelside is about standing up. The stick leans your body, the two triggers put weight on your heels and toes, and the skill is matching one to the other. Get it wrong and you catch an edge, as real beginners do all day.

- The first rideable version was a plain slope in a web page, about 15 minutes after the idea was described. The first Unreal version ran about two hours after the start.
- It now has twelve levels in a learning order, a big park, a level that no hill could be, 22 short lessons, one open mountain 6 km wide and 6 km long, other riders, and riding together.
- It runs at roughly 100 frames a second at 1280x720 on a laptop with no separate graphics card.

Three threads run through the story, and any of them could carry a video:

1. **No special cases.** Whenever a rule was faked with a timer or an "if", the designer could feel it. The fix was always to let the physics decide.
2. **Tests find broken things. Only a person finds bad things.** Scripted riders went down every level again and again and never noticed that a warning sounded like rock chimes.
3. **The fix often made the next problem.** Boxes got a rule-free physics model, then riders slipped past the boxes. The hill got other people, then the people ruined good runs.

## 1. The idea: matching two inputs

**What.** Left stick: how far the upper body leans. Left trigger and right trigger: weight on the heels or toes. All of them are graded, not on or off.

**Why.** An early worry was that lean and foot weight would be the same input pressed twice. The designer's answer became the core of the game: it is about matching their *strength*.

- Lean hard with too little edge, and the board washes out from under you.
- Edge hard with too little lean, and you are thrown over the outside of the turn.
- The right match changes with speed, because the same edge pulls harder when you go faster.

**The physics in one line.** The rider is an upside-down pendulum standing on a board. Gravity, the push of the snow and a limited amount of balance act on it, and falls come out of that sum. Nothing in the code compares the two inputs and decides that you fall.

**Why a web page first.** The physics is one C++ file that knows nothing about any game engine. The same code runs in a browser page, in the tests and in Unreal, so a change to the feel could be ridden within minutes. The designer chose to stay in the browser until it felt right.

**A detail worth showing.** There was no gamepad to hand on the first night, and a key is only on or off. So each key press steps a hidden value up from 0 to 1, and tapping can hold an edge at about a quarter (`03765b6`).

## 2. The first night: learning to stop

This is the best single story in the project. Each version was ridden within minutes, and each fix exposed something else.

1. **There was no way to stop.** The designer tried the most basic move on a real hill: turn the board across the slope and sit back on the heels. The board could not be twisted at all. Twist was added, along with slip angle, an idea from race cars: past a certain angle the edge stops cutting and starts to scrape (`04f9a72`).
2. **Then you could slide sideways forever on a flat board.** On ice that is right. On snow it should pile up against the side of the board until the edge catches and throws you. So the snow pile was added (`b0c84e1`).
3. **Then the catch felt like a countdown.** It came about two seconds after the twist, nearly whatever the speed. The designer called it artificially induced rather than physically based. Now snow arrives as fast as the board slides and spills away in its own time. Slowly, you can slide sideways for as long as you like. At 14 km/h you were down in 1.6 seconds, and at 43 km/h in 0.6. No catching speed is written anywhere in the code (`7a8c934`).
4. **Then twist was a cheat.** It had been made easy on a flat board, so it became a steering button and carving was pointless. In reality, friction holds a flat board. Now holding twist alone for three seconds turns you about 5 degrees, and it needs lean or edge behind it to work (`5323156`).
5. **And the game was balancing for you.** With hands off, the rider wobbled all the way down a boarder cross course. Now an idle rider goes down at the first bank or bump (`5323156`).

*To show it:* the versions at `b0c84e1` and `7a8c934` side by side, sliding sideways slowly and then fast.

## 3. One rule for snow, ice, metal and rock

**What.** Every surface is four numbers: how it glides, how it scrapes, how well an edge can bite, and how much loose snow a sideways board can plough up. Ice is snow and metal mixed.

**Why.** The designer was most curious about park boxes. They are metal, so trying to carve on one should put you down almost at once, and that must not be a special case.

**How it came out.** An edge cannot bite into metal, so there is nothing to push against. A carve that held on snow put the rider down in 0.6 seconds on a box. The code never asks whether you are on a box (`9e2df23`).

**What went wrong later.** The Park level could be finished without touching a box or using an edge. When the boxes were made the way through, finish rates looked good, but a film of a run showed riders slipping past beside them. The lesson was to measure whether people *use* the thing, not whether they reach the bottom (`b558266`, `add20ac`).

## 4. Moving to Unreal

**What.** The physics went across unchanged. Ten recorded rides were replayed in both versions, and all ended the same way (first draft `24a8c64`, running well at `115231b`).

**What went wrong.**

- The first version ran at 36 to 38 frames a second, with beige snow and a sky that was too dark. Unreal's bounced light and its newest shadows were too heavy for the laptop. Turning them off and fixing the exposure gave about 75.
- Grooming lines on the snow showed as dots. They followed the true curve of the hill, while the drawn snow is flat between points a metre apart, so half of each line was buried.
- The name `near` broke the build, because Windows quietly erases that word from C++ code. So does `far`.

## 5. The ink look

**What.** Black ink on warm paper, with a red scarf as the player's only color.

**Why.** It began with a short, calm film made with Kling, an AI video generator, inspired by the ink trailers of Street Fighter IV. The first plan was to limit the film to what a game could draw. The designer turned that around: make the film as beautiful as possible, and let the game chase it. The style also leans on light and shape instead of detailed textures.

**What went wrong with the film.** It took eight drafts.

- The first was a set of pretty closeups with no journey. One shot had a board and no rider.
- The rider went right to left, except in one shot. A hand went into the snow twice, once on each side of a cut.
- A dramatic flip to a black screen made no sense in a calm film and was dropped.
- A stitched film loses speed at the joins. After getting up, the rider lost about 40% of their speed across a cut. The joins were retimed, and one soundtrack was laid under the whole film.
- The final version has 7 long shots where an earlier draft had 15. The rider falls early, improves, and lands at the end the same stop that threw them at the start.
- Two of the last shots of draft 6, above all a fast carve on the tail of the board, had lost the watercolor and ink look, and the designer noticed. The cause was in the pictures those clips started from: they were smooth, as if airbrushed, and Kling drifted from the style. The lesson was to check the first picture for brush texture before making a clip from it.
- Draft 7 mended that without making new clips. A script repainted three shots (the one at ground level, the carve on the tail and the ending) with dry brush, ragged edges, deeper black, hard blots and the rust-red scarf. The cut and the sound stayed as they were. The designer found it closer in style to the rest of the film, and it became the game's opening.
- Then the designer wanted every shot in that repainted style. Draft 8, the final one, repaints them all, each as strongly as it needs, again with the same cut and sound. The designer approved it, and it replaced draft 7 as the opening.

**What went wrong in the game.**

- The board left no visible trail when it glided. The trail was there, but its grey sat just above the level where the ink effect starts to draw (`d5b0804`).
- Bears, birds and other riders had flat, painted-on shadows. The ink effect drew outlines round them, so they looked like stickers. Real shadows cost almost nothing (`239aeae`).
- Reading the snow more closely cost about 10 frames a second. Extra look-ups ran on every bit of snow, even where nobody had ridden. Skipping those made the game faster than it had been before (`3547c5a`).
- A paper-colored fade to hide loading never appeared, because the ink effect replaces the step where Unreal draws fades. A plain layer on top of the window fixed it (`cb4c214`).

## 6. Feeling the edge: triggers, spray and sound

**Why.** After the first ride with a controller, the designer said it was fun but hard, and that much of the game is knowing when you are *close* to losing it.

**What.**

- **Triggers.** A PS5 controller pushes back while an edge holds, chatters when it scrubs and goes hard when it catches. Unreal did not see the controller on Windows at first, so the game talks to it directly over USB (`a14d5e5`).
- **Triggers, second try.** Pushing back harder the harder an edge holds was true to the forces and taught nothing. Now a trigger stays loose for as long as the lean can carry the edge, and turns firm where pressing on would throw the rider over. Mistake: the first version was firm the instant that point was passed, and a flat board is close to it on both sides, so every turn began with stiff triggers. It now waits a tenth of a second and then ramps up. In scripted rides an expert almost never meets it and a beginner does for about a tenth of the time they press.
- **Triggers, third try.** The place was right and the strength was wrong. Against a strong push the finger presses harder, and when the push ended all at once, the finger went straight through to a full squeeze and the rider fell. A warning had become the cause. In a test with uneven hands, about nine in ten pushes ended suddenly. Now it is never harder than 2 of the controller's 8 steps, the same at every speed, and it fades out over 0.4 seconds.
- **Snow.** Spray follows the force: off the edge in a carve, wide and low in a skid, both ways from a landing.
- **Sound.** Gliding, holding and scrubbing each have their own loop. Two warnings start before a fall, one for each kind of mistake.

**What went wrong.**

- A warning sound was built from small pitched knocks. It passed every check, and the designer heard rock chimes. The sounds were made by an AI that can measure sound but not hear it (`641b451`).
- In a fall, the sliding noise played on while the rider was upside down in the air. The designer's rule was that you should only hear what is touching the snow, so a flip is now just wind until the landing (`0b3011a`).
- Fast skids gave no warning until the board was already flat, which was too late to act on (`e631c2e`).

The designer then picked seven of the sounds from a set made with ElevenLabs, an AI sound generator. They are not in this repository.

## 7. A body that falls like a person

**What.** There are no recorded animations. The pose is worked out from the physics every frame, so the body always shows what the board is doing.

**What went wrong, in order.**

1. **Impossible joints.** The designer asked for real human limits. Measuring the old version showed that 15 of the 16 joint movements went past what a person can do somewhere, and in some falls an ankle folded all the way round. The limits now come mostly from published medical tables (`eec5ef1`).
2. **Hands in the wrong place.** Falling forward, the rider threw both hands *behind*. The designer described what people really do: hips back, arms windmilling, and then, once it is lost, hands up to protect the face. That is what the rider does now, and the windmilling also works as a warning that needs no meter (`2aefb1c`).
3. **Bodies inside trees.** The ride was treated as a single point in the middle of the board, so the nose went 0.8 m into a trunk before anything stopped (`6c0da6f`). An early check said 3 falls in 402 still sank into a trunk. A wider one found 56 in 1,004. The first test had been too narrow, and that had to be corrected.
4. **Twitching.** About 1 fallen rider in 30 kept twitching, because the snow let go of the body at every tiny shift. It is now about 1 in 500 (`a6a5dd5`).
5. **A fall that began as a film.** The first half second of every fall was a fixed movement, and physics took over after it. Now the body falls from the pose and speed it had on the board, and its muscles only brace, cover up and go loose (`515cac8`).
6. **Getting up closed the game.** A fallen rider gets up from however they lie: the board swings below the head, they roll onto the stomach, push up on all fours and walk the hands back. Someone lying on their back first turned over like a log, so that way up was made again, over the elbows (`03866fb`). Then the whole game closed once while the designer was getting up. On bumpy ground the swinging body had been turned a tiny bit out of square, and Unreal stops the game when a bone does that. The body is now kept square, and the tests get up on bumps with uneven frames, because the older ones had not (`4f33b78`, `c2fa33a`).

**The board bends too.** A stiff board looked lifeless, so it now has the arch of a real one. It flattens under weight, bows in a carve and rings after a landing.

## 8. Powder

**What.** You can lean forward and back. In deep powder the nose dives under the snow unless you sit back, a bit like wakeboarding. In medium powder, landings give a little.

**Why it is neat.** All of it follows from one more number for each surface: how deep the soft snow is. There is no landing rule and no timer (`c949102`, `d3d2ccb`).

## 9. Making it fair without making it easy

The designer wants carving to be hard, because that is what makes it rewarding.

- **The first change was too small to feel.** When carving got too hard, the forgiveness number went from 0.35 to 0.36. Scripted riders fell 7 to 19% less on groomed snow, so it looked like progress. A person could hardly notice it (`0836fbd`).
- **Then 15%, and after another ride 15% more** (`7b31106`, `c60a184`). The browser had been good for finding the rules, but the last tuning needed a controller in the hand and the real game.
- **Lean moved to the camera.** Sideways in a stop, you had to push the stick to the right while the rider on screen leaned *back*. Now the rider leans where the stick points on the screen. The old way is still there, on a button, to compare during a ride (`bb63a32`).

## 10. Levels, lessons and scripted riders

**What.** Each level is built around one movement and is supposed to be impossible without it. Scripted riders check that: an expert has to finish, and one who does nothing has to fail. The Bunny Hill is the only exception.

**What the scripted riders found.**

- Early on, touching nothing got you down four of the levels every time, *faster* than riding properly.
- A simulated beginner who followed the lesson text word for word got stuck on 7 of the first 14 lessons, so the wording was rewritten (`e937382`).
- When other people were added to the hill, the best scripted rider went from always finishing the Bunny Hill to 78%. Now others move out of the way, and a light brush is only a wobble. The rule became that a fall should be your own doing (`73a7247`).
- Other people far away glide along their line instead of riding for real. Their speed was measured down the slope but spent across the map, so every step made them slightly faster. Starting over cleared them away, but going back to a saved spot kept them, so after a few returns they shot past. In a test one reached 436 m/s. The tests had only looked at falls and collisions, never at how fast anybody went. It took the designer to see it: "absolutely breakneck" (`0d62fc2`).
- The other riders talk now: 143 lines for six ways of being, each recorded by two generated voices. Writing them was quick. Deciding when to keep quiet took longer. The first test had everybody asking "you okay?" while sliding past at 9 m/s, because stopping takes about 25 metres. Now whoever is coming down towards you starts to brake the moment you fall.
- Every restart used to make up new people, so the voices seemed to swap bodies. The random numbers ran on where they had stopped, and a voice belonged to an arrival instead of a person. Now each hill has 24 regulars whose clothes, way of riding and voice come from one number, and a restart brings the same ones back.

**What the scripted riders got wrong.** For a while they reported that good riders could not finish several levels. The levels were fine. The test rider was bad at riding.

**The interface.** The first version was all bars and numbers. The designer liked them as a learning tool, but wanted the normal view to keep the calm of riding down a mountain. By default there are no gauges now. Ink creeps in from the side you are about to fall toward, and the body, the sound and the triggers tell you the rest.

**One switch for each new change.** Three changes to the ride arrived within hours of each other: quicker feet, falls that are physics throughout, and tracks that the board feels. When something is off, which one is it? Each now has a switch in the pause menu that puts back how it was before, and the switch goes away once the designer approves the change (`7888abb`). A test proves that "off" really is the old ride: the old reference rides still end where they used to.

**The first comparison paid for itself.** A new script sends the same riders down every level before and after a change (`fe093f5`). Its first runs showed good riders at about half their speed once tracks could be felt. It was no fault in the script: a board following a thin carve, with nobody touching the controls, went from 8 m/s to under 1 in 16 metres. Every test of the tracks had passed, because none of them followed a carve for long.

## 11. The open mountain

**What.** One mountain, 6 km by 6 km, with five groomed runs, 83 lines through the trees and about 560,000 trees. It began with three runs and 22 lines.

**Why.** The designer loves tree runs where the turns seem carved by the people who came before you.

**How the lines were made.** Nobody drew the banks. Scripted riders went down each line, up to 70 of them, using the same controls and physics as the player. Their boards packed the snow and pushed some to the outside of each turn, and the banks formed by themselves (`13abd1b`). Your own rides wear in lines too, and they are still there next time (`a77df51`).

**Research as detail.** Trees in deep snow stand in wells, because the branches keep the snow off the ground around the trunk. Wind fills the wells and leaves drifts. No rule says you are stuck in one. It is simply a hole with soft snow in it (`2649220`).

**The lines were too wide.** After riding them, the designer described real tree runs: small, well carved, one person wide, weaving through the trees a bit like boarder cross, and nearly always ending in a dip and a small kicker back onto the main run. So every line is now a dug track one rider wide, with a bank round each bend, and a dip and a kicker at its end. Eighteen short ones were added beside the groomed runs (`42d71c6`). At the faster speed, scripted riders fell about once in six rides.

What went wrong with them:

- Only 38 of the 83 lines end back on a groomed run. The others have none near, so their kicker lands in a clearing.
- The same narrow walls made the Tree Run level far too hard, so it has softer ones.
- The mountain froze for about 3.5 seconds when it started. It is now made in half the time and in the background, and started from the menu its longest pause is about 0.1 seconds (`0cab355`).
- Black blots appeared on shaded snow. The grey of packed snow and the grey of shade added up until the ink look took them for ink (`cf9d7b8`). A few are still there.

**Trees that shrank.** The designer noticed that trees seemed to shrink when you got near. They did. A tree between the camera and the rider pulled its branches in by up to 80 percent, so that the rider stayed visible. We first blamed a different change, the new blending between far and near trees. Now the tree in the way keeps its size and is drawn in broken brush strokes that you can see through (`e7777a0`).

There are places to find on the mountain. **Please don't show or list them in a video:** finding them is the point, and the designer hasn't been told what they are.
- **The map became a trail map.** It used to be a plan of lines on paper, and the designer called it awful next to any real resort's. Four real ones showed what they share: the mountain seen from the front like a painting, taller than it is, every tree drawn, white runs cut through dark forest, straight red lifts, names written along the runs and green, blue and black signs. Ours is painted by a script from the game's own ground and trees, so it matches the mountain. The first try looked like a flat wall of forest until each tree was lit by the slope it stands on. The peaks along the top are taller than in the game, as mapmakers do. Lines and places still appear only once they are found.
- **Then it became the menu.** The designer could not find the new map from the main menu, because it only opened during a ride on the mountain. Their plan replaced the level list too: difficulty across the top, runs down the left, and the rest of the screen for the map, with the chosen run lit up. Every level, though a separate hill, now has a run cut into the same painted forest, so a menu of levels turned into one resort. The two levels that could not be on any mountain hang in the sky.

**The boarder cross wasn't one.** It was a 400 m wiggle with small bumps, tuned until it taught an edge, and nobody had compared it with a real course. Race courses are about 1,000 m long, fall 8 to 12 degrees, take about a minute and hold some twenty features. The new one is 960 m: a straight start over rollers of mixed size, eight turns against walls of snow, and three jumps, the last one square to the finish. Two mistakes on the way. The walls first stood beside the riding line, so good riders carved round on the flat and never touched them; now the line climbs them. And the rollers were steeper than the hill, so anyone who stopped between two was stuck there; the hill is steeper under them now.

**And it still wasn't one.** The designer rode it and called it terrible: the flow, the angle of the turns, jumps without landings for the speed. All three could be measured. The turns were an S that never went straight, while the ski federation asks for turns of about 100 degrees and long straights, and a builders' manual says that every corner should be a whole arc, not a slight bend. And each landing ended after about ten metres, so a rider at normal speed flew past it and came down as from 1 to 1.8 m. The course is now laid out like a road across the hill and back: five whole turns, with rollers and jumps on the straights between them, and landings longer than anybody flies, at 0.3 to 0.9 m. The first shape was so round at the lip that nobody left the snow at all.

## 12. Riding together

**What.** One player hosts and others join. Everybody ends up with exactly the same tracks in the snow, because finished rides are pressed in the same order on every computer.

**Why it is simple.** It is not a competitive game, so each computer decides how its own rider rides. Your board never waits for the network, and cheating does not matter.

**What went wrong.** The first try on the laptop failed because Windows had already reserved the network port that was chosen. It now tries several. When two riders did meet, they started inside each other (`3077330`).

Riding together then got a scarf color for each person, a name over each head, and a choice of whom to restart next to. The first build had two faults that no automatic test caught, only pictures of the running game. The guest's scarf stayed red on their own screen, because the dye went on the first of the rider's eight material slots, which is the board (`0db0efd`). And letting that material show color turned the rocks bright green, because green had been a hidden marker in the rocks' own mesh all along (`575f91a`).

Split screen came from the same code. Showing two views in one game would have meant taking apart everything that exists once per game: the snow near the board, the mountain being built, the materials, the menus. So the second half of the screen is a second copy of the game, joined to the first like a friend online, but through shared memory. That way each player has their own pace and menus, and two people on one computer can ride with others elsewhere. The price is loading and keeping everything twice. The first player must have a controller, since one keyboard has too few keys for two.

## 13. Snow with depth

**What.** The board now rides on the tracks that others left (`bd8e0fc`). Crossing a carve bumps the rider's weight and tips the board, and in deep snow a trench is quicker to follow. Tracks look like dents too, with a shaded wall, a lit wall and torn lumps along the edge.

**Why.** The designer saw that the snow had no depth: a carve by the rider in front was a grey stripe, and riding over it did nothing. The snow had been written to read the ride and never change it.

**How it works.** No rule says "bump here". The board settles wherever the snow under it pushes back as hard as fresh snow would, so it bridges a narrow cut and drops into a wide one by itself.

**What went wrong.** The first version felt its own track, right after riding over a rock. Then a deep trench counted as a wall, because its sides stood higher than the board could climb, and following a friend in powder ended in a crash. In the first drawing the whole floor of a track was in shadow, which made it a stripe again. The worst one got through the first checks, which only crossed tracks: riding along somebody's narrow carve brought the board almost to a stop. It rested a little higher on one step and a little lower on the next, sixty times a second, and each turn of the ground took some speed. The snow's firmness and the rider's load both depended on where the board had just been. They now come from the snow itself and from the load over the last moment, and scripted riders are as quick on tracks as beside them (`758853b`). Riding on fresh packed snow had to stay exactly the same, and a test compares it to the last bit.

**Then it was too much.** After playing it, the designer found every trail one level too rough: the rider bounced and twitched over them, where a real one glides across, more so on the back foot, with the knees working like a car's springs. The trails stayed as deep, but the rider now meets the snow smoothed along the way, further where the walls are soft. Crossed straight on, a deep trail tips the board by about 1 degree where it was almost 7, and one crossed at a slant shakes the rider about as much as a trail in light snow used to. Steep walls, such as a halfpipe's, keep no loose snow any more, so there are no trails in them.

## 14. Snow painted with a brush

**What.** Flying snow is now splashes of white paint and black ink, and tracks are dry brush strokes that run along them (`0a6e1a2`). The brush marks themselves are not in this repository, which has plainer ones in their place.

**Why.** The snow flew the right way in the right amounts, but it was drawn as soft blobs that faded out. In an ink world that looks like smoke.

**How it works.** Real-looking brush marks were painted with Kling, an AI tool, and cut into two small pictures. Every clump of snow that the physics throws picks one and lays it along its flight. A mark never fades: it dries away from its thin ends, redrawn twelve times a second like the film. In a track, each spot looks at the snow round it to find which way the track runs, so the strokes follow a curve without being told about it.

**What went wrong.** The first strokes in a skid pointed every way, like straw, because small lumps on the floor fooled that search. It now looks in two rings, near and further out. The first splashes were also so large that a hard stop hid the rider's legs.

## 15. The name

It was nearly called "Carved", but there were already games with very similar names. "Heelside" is the edge you sit back on to stop, which is the first thing the game could not do (`329c213`).

## 16. A park with somewhere to land

The first park's jumps landed on the flat, and the rider rightly folded. The big park answers that with three tabletops of 5, 9 and 12 m, two jumps up onto a box, and a halfpipe with 4.4 m walls (`1ae48fb`). The legs give way at 6.5 g, which works out as a drop of about 1.5 m onto packed flat snow. A Swiss safety body recommends the same limit for easy park jumps, and we had not aimed for it. So each landing slopes away about as steeply as the rider comes down.

- Shapes alone were not enough. On an early version of the longest jump, a good fast run ended in a fall after a soft landing: the lip threw the body back so far that it could not catch up with the slope. A longer, gentler run-up fixed it.
- The first landing was too short once a jump button existed, because a hop at the lip flew past it.
- The walls first sank back into the snow just before the finish. Their edge got low there but stayed sharp, and fast riders were thrown out sideways. Now they run on past the line (`42584d6`).
- Nobody wrote a rule for the pipe. A rider who stands flat on the wall is swept off it, one who holds the uphill edge reaches the top, and a jump just below the top pushes away from the wall and so drops them back into the pipe.

**Bigger air.** After riding both parks the designer said the big one felt like a small park and the small one like a bunny hill, and gave a measure in time: under 0.75 s in the air is a small jump, up to 1.5 s medium, 1.5 to 2 s grand. Measured that way, the small park gave 0.4 to 0.5 s and the big one 0.5 to 0.85 s. Part of the reason is the ride that was sped up by 25%: everything also falls 1.56 times as fast as in real life, so a jump with real measurements feels half its size. Now the small park goes from 0.55 to 1.1 s, and the big one from 1.1 to 1.8 s, or 2.2 s with a hop at the lip.

- Bigger lips alone folded the legs. The biggest landing had to be 30 degrees steep and 58 m long.
- A higher lip on the biggest jump was worse for whoever hopped off it. A lower one gave a little less time but can be landed with the hop.
- After that landing riders reached the halfpipe too fast and fell in its entrance, so there is now a long, nearly level stretch between them.
- The scripted riders kept braking by turning across the hill just before a jump and missed it. They had to learn to let it run.
- Then the designer rode it: the legs buckled under loads a rider should take, and the jump button was good for staying off the flat on top. Two changes came of it. The legs now hold 35% more, 8.8 g. That sounds small, but it doubles the drop they survive on packed flat snow, from 1.6 m to 3.2 m.
- Measuring small halfpipe jumps showed the jump was less useful than it felt. The push went square to the wall, so it threw the rider too far down into the pipe, with the board still pointing up the wall. Of 288 scripted jumps 232 landed on the wall, but only 8 with the board pointing where it was going, and 89 rode away. Now the legs push only as far out as the wall needs, and the board turns over to point down it: all 288 land on the wall, 280 of them straight, and 272 ride away.

- Both parks later got rails. A rail is the same metal as a box, only narrow, with one more thing taken from how a board sits: it stays up while any of its base is over the bar, and tips off past that. Nobody wrote "boardslide" anywhere, but sideways with a flat base slides the whole rail, and any edge washes out.

## 17. A jump button

Hold it and the rider gets down, let go and they hop, about 40 cm high (`7e5c456`, `8b770cb`). Twist while it is held and the shoulders wind up against the board; let go and the body comes undone and spins. There is no trick code: the legs push on the snow, the body turns against a board that the snow holds, and whatever they have put in when the board leaves the ground is the jump. So one let go too late at a lip is small, deep snow swallows it, and on a metal box the feet have nothing to turn against and it hardly spins. All the way wound up it is a 180, and half way wound up lands sideways and catches an edge, without either being written down.

What went wrong: an unfinished crouch carried through the air pushed off again by itself on landing.

## 18. A quarter faster, and just as hard

**What.** Every speed went up by 25 percent (`2579134`). The camera sits about 18 percent lower in the open, and its lens widens from 60 to 74 degrees as the ride speeds up (`333c5e2`).

**Why.** The difficulty was right, but the ride did not feel fast.

**How it works.** Raising speed alone would have changed everything else: the push in a turn grows with the square of speed, and jumps fly past their landings. So the hill, the snow and the board run on a clock that is a quarter quicker, and the rider's body stays on the real one. The lines and jumps are the old ones, ridden faster. Over 936 scripted rides, falls per km went from 0.93 to 0.99, and as many riders got down clean.

**What went wrong.** One mistake stopped being a mistake: a skid stop without leaning was over before the rider had time to fall. The balance had to become about 2 percent stricter to bring that fall back (`1ee402e`). And the average hides one level: Cat Track, a narrow road, went from 0.34 falls per km to 0.93.

**What came of it.** The designer called it a good change on the bunny hill. Next to published speeds of real riders, the scripted experts are about right and the scripted beginners are too fast.

## 19. A level that no hill could be

- What: The Impossible, a playground for the physics (`fcb2ba9`).
- Why: to see how far the physics goes when the ground stops being reasonable. Snow through the air, a tunnel, walls on end, a loop.
- The board never knew about hills, only a point and a direction to stand on, so it rode walls and ceilings with no new physics. Everything around it did assume a hill: the camera, the stick, the falls, the drawing.
- Mistake: the first loop was round. A round loop drops the rider at the top or crushes them at the bottom. The one that works is tight at the top, like a real rollercoaster's, and even that one only held between about 92 and 108 km/h.
- Surprise: a loop has to slip sideways to miss its own start, and that twists the snow about 70 degrees under the rider. Scripted riders fell off the side until they leaned against the twist.
- Mistake: that loop passed every test because the scripted rider reacts at once. With a person's reaction time added, it never got round. The loop now runs through its own snow instead of slipping sideways, and going in straight with the board flat and the stick held all the way back is enough (`6a045e2`). It holds from about 86 to 105 km/h. A test rider needs a human's delay before it can say that something is rideable.
- Fix: riding through your own snow means that snow comes between you and the camera. The short piece you go through is not drawn while you pass (`d0fb8ee`).
- Mistake: the loop could be ridden, but only by holding the stick all the way back, within a narrow window of speed. The first real player couldn't, and said the nose dug in at the top. It did: the snow turned with a radius of 2.2 m under a 1.5 m board. The new loop is wider on top and comes after a longer plunge, and it works with hands off.
- Lesson: test with riders who don't know the trick. Ones that lean the wrong way, wobble and react late found two more stunts that threw most people off.
- Scripted riders finished 0 of 60 for a long time. Most of that was the rider and the shapes, not the physics.

## 20. Snowcats at dusk

**What.** At dusk, teams of three snowcats climb the groomed runs and comb the day's tracks away. In the morning there is fresh corduroy, and it wears off again through the day.

**Why.** It was picked from a list of small things that make a mountain feel alive. It also gives tracks an end: they pile up all day, and then somebody cleans up.

**One number runs it all.** Where every cat is follows from the time on the mountain and nothing else. Friends riding together see the same cats in the same place without a message between them, and nothing has to be saved.

**What went wrong.** The first cats were so black that they read as holes in the picture, and their lamps hardly showed on pale paper. Both only came out in pictures, not in tests. Real corduroy is also too fine to draw: the ridges are about a hand wide here, and further off they are turned into broad brush strokes, or they would flicker.

## 21. Taking the lift back up

**What.** Ride past the finish, glide between two ropes, and a chair scoops you up. It carries you back beside the run, over the tracks you have just made, and sets you down at the top. A button skips the trip. Nothing on screen tells you any of this.

**Why.** The chairlift had been scenery since the first levels. The designer wanted moments where a player thinks "how nice that somebody thought of this", and this was the example.

**The hard part was stopping.** The game has no clean way to stand still yet, so asking people to stop at a lift would have made the surprise a chore. Instead the lift works out, among the chairs on their way, which one you can meet by braking like a person would, and does the last few metres for you.

**What went wrong.** The chairs on the open mountain hung so low that riders dragged their boards through the snow. One tower too close to a station put a kink in the cable that jolted everybody. The big park's halfpipe ran so close to the finish that nobody could get out of it to the lift, so it is 54 m shorter now.

**A detail worth showing.** Some chairs already have somebody in them. They shuffle in, ride up beside you, look over now and then, and slide off their own way at the top.

## 22. Two sticks, two halves of a body

**What.** The left stick leans the upper body and the right stick is the feet: sideways twists the board, up presses the front foot down and lifts the back one, down does the reverse. On a keyboard the feet are I and K.

**Why.** Until then one stick moved the weight for both, so a quick flick of the tail took both thumbs. The designer's example was somebody dropping into a quarter pipe: the upper body leans in while the front foot is pulled up. One stick cannot ask for that.

**A detail worth showing.** Dropping in was never given a rule. Lean in with the feet even and the steep wall pitches you over the nose. Pull the front foot up as well and the snow comes up under it, so you ride out. Press key 8 to feel the old way.

## 23. Missions made of parts

**What.** Seven missions: lead a beginner down, catch the last chair, carry soup, chase a stolen board, race three others, follow a local through the trees, and find a lost rider by their tracks at dusk.

**Why.** The designer wanted a set of missions first, to tell a story with later. So a mission is only a list of facts: a place, some people, what it takes, and the words before and after. A story can change all of that without touching the code.

**No kinds of mission.** The code has no "race" and no "delivery". A delivery is something that spills and a limit on falls. A chase is somebody ahead who has to be met. One mission can ask for several of these at once.

**What went wrong.** The lost rider's tracks were not there. The mission starts at sunset, and that jump in time made the snowcats comb a whole evening's work in one go, tracks included. Every scripted test had passed, because the scripted rider already knew the way. One look at a picture showed it.

## 24. Fifteen seconds of nothing

**What.** Clicking the game now shows its title on paper at once, with a red line that carves along while it loads. The window, the taskbar and the file have an icon of their own instead of Unreal's.

**Why.** The designer clicked, nothing happened for a long while, and then a box asked about waiting for something called ZenServer. Unreal cannot draw anything until it has loaded most of itself, so a tiny separate program (`Launch/Heelside.cs`) shows the picture and leaves when the game has drawn.

**What went wrong.** The log of that start showed 54 seconds, not 15. 24 of them went to a storage server that Unreal starts for big teams. The game now keeps those files in a plain folder. Every earlier check had been a second start in a row, when the server took 2 seconds, so nobody had noticed.

## 25. A mountain that folds

- What: The Fold, a run where the mountain ahead slowly stands on end, comes over the top, twists and rolls into a tube, and you ride all of it.
- Why: the designer wanted the world to bend as you travel through it: big moves far off, small ones near, with time to adjust while you look.
- The trick is that the hill never moves. The ride, the tracks and the trees stay on an ordinary slope, and only the drawing is bent, like a strip of paper held still under the board. So nothing in the physics had to learn about moving ground, and nobody can fall through it.
- **What went wrong.** The first version had the valley fold and unfold all the time, and lie flat again before you reached it. We had read "small changes near the rider" as "nothing left of it near the rider". The verdict: awesome far off, but too quick, so it looked like a cartoon, and fake, because it undid itself. What was meant was that the *speed* of the change dies down near you, so you can see what is coming.
- The second version has three moves in the whole run. Each takes about 20 seconds, starts with one deep blow and rumbles until it settles. Then it stays, and it is the next thing you ride. For every metre you ride the far end now moves 2 metres, not 18.
- A dead end on the way: great waves and a downhill coil, all with true gravity. Fine to ride and dull to look at, because a slope that goes down is below the edge of the hill in front of you. What fills the picture has to go up, and nobody can snowboard up a wall. So on this mountain down is wherever the snow is, and the sky turns instead.
- The tube is honest, though: ride up its side and it pulls you back.
- Surprise: in the first pictures the land overhead was there and could hardly be seen, because the ink fades to mist with distance. Clear air and a shadow on whatever hangs upside down made it read.
- **Third version: no edges, and people on the ceiling.** The verdict on the second was that it would impress more if you couldn't see where the land stops. So the strip became a whole country, more than a kilometre to every side, with mountains and thousands of small far trees that bend with it. Where even that ends, it dissolves into the painted mountains.
- The experiment in it: the mountain folds so far that it hangs 18 metres over your head, with other riders on it, upside down to you and perfectly fine with it. Then you ride up round the fold and look up at the slope you just came from.
- How to make the join was the open question: a bend, or a break and a strange merge? Both turned up by themselves. The bend is smooth enough to ride, and to the sides the trees of the two mountains grow into each other like the teeth of a zipper.
- What went wrong: at first nobody could be seen up there. They were there, but 1.8 metres of person at 90 metres is a speck. The ceiling came down in three steps, from 87 to 35 to 27 to 18 metres, the picture reaches higher under it, and everybody up there trails a cloud of snow. They also needed to be invited: people used to appear only close to you along the run, and the ceiling is 800 metres further down it.

- **The way out of a fold.** Ride a ceiling back over the slope you came from for long enough and you go straight through the mountain: the designer clipped through it. The fix was theirs too, half a corkscrew after the flip. It puts the old slope under your own snow, and there it is quietly laid out flat behind you where nobody can see it.
- What went wrong: the roll alone wasn't enough. A ceiling runs parallel to the ground below it, but once it is right side up its own downhill points into that ground, so it has to bend away as it rolls. And a slope that ends right side up needs its sky the right way up, so the sky turns while the two slopes hide it.

## 26. Teaching the game to talk

- What: about 460 pieces of text reworded, from the menus to what other riders shout at you, and 58 of the riders' lines recorded again.
- Why: the designer read it and found it robotic next to how snowboarders and players talk. Claude had written nearly all of it, in tidy little pairs such as "The edge pulls, your lean answers."
- How: another AI, Google's Gemini, reworded every line, with a brief to sound like the friend who taught you to ride. It kept nearly half as they were. Then each change was read again, because a lesson that sounds good and teaches the wrong foot is worse than a stiff one.
- What went wrong: "the other edge" came back as "the other foot", which is a different movement. Some lines were smoother and no longer true.
- Surprise: one lesson suddenly got harder for the scripted beginners, who do what the words say. The words were fine. The beginners heard "more weight on your back foot" and pressed an edge.

## 27. Fire in the hole

**What.** A level where dynamite goes off ahead of you. Seven charges leave craters you can ride through or around. The last one blows open a nine metre wall of snow, and behind it a tunnel dives under the hill, turns twice and throws you back into daylight for a bit over a second.

**Why.** The designer asked what the game could do with ground that changes, and named a crater and a tunnel that ends in a jump.

**No crater rule.** The ride does not know what a crater is. A blast changes the shape of the hill, always well ahead of the board, and from then on it is ordinary snow. With friends every charge has gone off before anybody starts, because everybody has to stand on the same ground.

**What went wrong.**

- The first craters were a metre deep and nine metres wide. Not one scripted expert crossed them. Twice as gentle a slope, wider and shallower, and nearly all of them do.
- The tunnel had a roof for the rider but none in the picture. Only a look in Unreal showed the strip of sky. The camera also took the trees on the hill above for trees beside the rider, and stood back for them underground.
- The first jump out of the tunnel started nearly six metres above the landing. Every scripted rider crumpled on it. Changing how steep the landing was did not save them. A lower lip did.
- In the first pictures the wall already had its hole before the charge went off. A row of squares sat exactly on the edge of the piece that gets swapped, so the unbroken wall was made of nothing. Every scripted ride had passed, because the ride never looks at the drawing. A test now checks that the pieces cover the hill once.

## 28. What a body can do with nothing to push on

**What.** In the air the right stick turns the board under you, and a lean slowly tips you that way. Lean forward a little off a kicker and you come down flat on the landing instead of on your tail.

**Why.** The designer twisted the stick in mid air, and only the knees moved. The guess was that a board should turn there but gather no momentum, and that is what physics says too.

**A detail worth showing.** Nothing turns for free up there. While the board goes one way the shoulders go the other, and when you let go both come back. A forward lean by itself would lift the nose. What tips a rider forward is arms circling the other way, so the rider's arms circle.

**What went wrong.** At first the shoulders turned along with the board. It looked fine until the pictures were laid side by side: a rider turning with no reason to turn.

## 29. Filming a ride after it happened

**What.** The game quietly keeps every ride, step by step. A short text file then says where the camera goes, when time slows down and when it stops, and the game rides it again and paints each picture for as long as it needs. A landing at an eighth of full speed shows the board bending, because board, body and snow are worked out again for every picture and no frame is repeated (`a8b16e1` to `f588ea7`).

**Why.** Trailers need footage that looks its best, and nobody can ride well and hold a camera. There is no menu for it: it is made for the AI that helps build the game, which writes the text file, and a check without the game says whether the rider stays in the picture.

**What went wrong.** Slow motion shows what a hundredth of a second hides. The rider dropped into the snow in a single picture. The snow closed over the board just behind its nose, so the tip looked snapped off and floating, and had done so on hard landings all along without anyone seeing it. Vertical pictures were zoomed in three times too far, because two conversions of the same camera angle only cancel out in a wide one.

**A detail worth showing.** The wide and the vertical clip of the same jump: one ride, two cameras.

## 30. A long run with other ways down

**What.** A level 3.4 km long: one wide, easy run that swings from side to side of a valley, with ten other ways down beside it, among them tree runs, deep snow, a small park and a road to jump over. Scripted riders take between 4 and 6.5 minutes down the main run. Most of the other ways have a signpost, a few you have to notice yourself.

**Why.** The designer's split: short runs teach one thing, long runs are for finding a flow. The hard parts are therefore never on the main run.

**What went wrong.**

- The deep snow took a scripted expert almost three minutes. The snow was only part of it. Getting there meant riding across the hill and up the bank of the main run, at less than walking pace. Now the main run bends away and the other way simply goes straight on.
- Ten of twelve experts fell after the road jump, while beginners were fine. The bank of the run next to it tilted the kicker by three degrees, and only fast riders flew far enough for that to matter.

## 31. Carving like the riders on film

**What.** The rider now holds the body the way good riders do: hips in over the snow on a toe turn, chest upright on a heel turn, tall for a moment between the two, and arms that swing with quick turns. Slow turns are relaxed and nearly straight-legged.

**Why.** The designer asked whether an AI tool could make better animations. The body is worked out live from the physics, so a ready-made clip would come loose from the stick. What helped was an AI that reads poses from video. It followed a rider in 78 of 80 moments of a short clip, and its angles could be laid beside our own rider's in the same turns.

**What went wrong.**

- The numbers showed a beginner's mistake nobody had noticed in our rider: on toe turns it bent at the waist and left the hips over the board. The legs leaned 11 degrees where the real rider's leaned about 50. Now it is around 30, because our rider also bends the knees more and the boots only let the shins go so far.
- The taller stance broke a test for saving a fall over the toes. Standing that tall, the boots kept the hips from shooting back, so now they drop as well.

**Too true to life.** The designer liked the new arms and chest but missed the old legs. The better a rider is, the straighter they stand, and in a game that looks like nothing is happening. So the legs now go only half way to the real ones: the knees bend about 12 degrees more in fast turns, and the rest of the body is as it was filmed.

**Everything at once.** A later film showed a big carve in slow motion, and there it was plain that a body doesn't turn all at once. The chest goes in, the legs follow, and the arms come last and are still up when the turn is over. Our rider moved every part in step with the lean, which is part of what makes a figure look like a machine. Now the chest is a little early and the arms a little late, and the back hand swings up on a big toe turn.

No motion from the films is in the game, only what they taught us.

## 32. People who talk

**What.** Scenes before, during and after a mission: text boxes with ink portraits, a mouth that moves while the letters appear, and a camera that cuts between the people on the hill. Two missions have one, with placeholder words.

**Why.** The designer wants to tell a story later, the way Mega Man X did it, and it isn't written yet. So the system came first, and a scene is a plain text file: who speaks, in what mood, where the camera stands. Writing one takes no code and no build.

**What went wrong.** The first close-ups cut the tops off heads, because the camera had been set without the text box and the bar at the top in mind. The words on the result card repeated the last line of the scene. Neither broke a test; both were plain in the first pictures. And a painted face can't be asked to only open its mouth: each came back a few pixels off, so a script lines them up by hair and shoulders, or the head would shake with every word.

**Letting go of the camera.** The first version slid the camera straight back when a scene ended, sometimes through somebody's jacket. The designer wanted one smooth move: the camera swings round behind the rider, who is already rolling when the player takes over. The missions start at speed, so letting time run at once looked like a shove. For those two seconds the hill's time starts slow and catches up.

**Sources.** The portraits were generated with Kling and cut out by our own script. The letter sound is made by our own code.

## 33. A body that weighs something

**What.** The stick now says where the rider's body should be, and the body goes there. It has a top speed and needs a moment to get to it and to slow down again. That goes for leaning, for twisting on the snow and for turning the board in the air, which takes 0.36 s instead of 0.17.

**Why.** Two days earlier the body had been made quicker, because real riders are quick between trees. After playing it the designer found it had gone a little too far: throw the stick from side to side and the rider snapped over, exactly as fast as the thumb.

**What went wrong.** The first try gave each move 0.15 s to get going. The scripted riders fell more in the big park and could no longer flick the tail twice a second. It was not the lower top speed that did it but the time to turn round. With 0.10 s both came back, and the jolt was still gone.

**The warning that came with every turn.** Watching a scripted rider carve calmly down the bunny hill, the designer saw the warning for a fall come up again and again. The obvious fix was to forgive more. The measurements said something else: the ride was calm except for one short spike in each change of edge, when the new edge met a board that was still drifting and gripped at once. Now an edge has to dig in before it can trip you. After that a bit more forgiveness (18%) was enough: from about 40 warnings a minute to one. Without looking at the spikes it would have taken far more, and leaning much too far would have gone unpunished.

## 34. The film goes first

**What.** The opening film now starts about a second and a half after the click, and the game loads behind it. A level is built when it is picked, behind its painting, and the menu stands in front of the smallest hill.

**Why.** The designer had just waited 67 seconds and asked for loading to be spread out: something to watch first, then the menu, then a level.

**What we found.** Our own loading before the menu is only about one second. Nearly all the rest is Unreal's editor starting, which a finished game does not have: an older packaged copy showed the film after about two and a half seconds. So the little program that showed the loading picture now plays the film itself.

**What went wrong.** The game's window takes the keyboard seconds before the game can listen, so a key pressed to skip the film was lost. The little program now listens for it.

## Say this carefully

- **Riding together** has only been tried with two copies on one laptop. It has not been tried between two real computers or over the internet.
- **Scripted riders are not people.** Their skill levels are guesses. Use their numbers to compare two versions, never as "so many percent of players".
- **No real beginner** has tried the lessons yet.
- **The newest parts are hardly ridden.** The big park, the jump, the narrow tree runs, the loop and the dynamite were checked by scripted riders and in pictures. The designer has not given a verdict on them yet, or on the new speed on steep runs.
- **The physics numbers were chosen for feel**, not measured on a mountain.
- **Not everything is made from scratch.** The rider, the living trees and the boulders come from our own scripts. The bear, the hare, the lift chairs, the burnt trunks, the signposts and some of the things to find on the mountain are models made with Tripo (`db134ad`). The opening film and the brush marks for snow were made with Kling, and the picked board sounds with ElevenLabs. All three are AI tools. The Tripo models, the brush marks and those sounds are not in this repository, so a copy built from it shows and plays simpler ones made in code. Until the evening of 23 December only the signpost was from Tripo, so older footage shows our own versions. Label the film as generated and not as gameplay.
- **Speeds in frames per second** are from one laptop at 1280x720 and change from version to version.

## Three difficulties

The full controls ask for three things at once: twist, lean and edge. The designer wanted friends to enjoy the mountain without that, so a level of difficulty is now how much of the rider is yours. Beginners only twist the board. Medium riders also balance the body. Experts do everything, as before.

- The physics did not change. A helper moves the same stick and triggers a player would, so trees, big drops and bad landings still count.
- The first idea for Medium was an edge that follows the lean. That would have made it impossible to fall, since the edge would forgive every lean. It follows the turn instead, so leaning the wrong way still throws you.
- Turning the board quickly threw the automatic rider at first. A person's body goes into the turn before the board comes round, and the helper had to learn that too.
- The first day of riding showed what the scripted riders had missed: on Beginner and Medium any change of slope wiped people out. The tests had steered sensibly down smooth runs. A new bench rides over drop-offs, runouts, kickers and bumps at up to 20 m/s while turning or braking. The snow tilted under the rider faster than the body followed, and the automatic edge then kept pushing the body the way it was already falling.
- Now the edge looks ahead of the falling body, and after a change of slope or a hard landing there is a moment of grace: wider balance at every difficulty, and on the easier two a pull toward a balanced lean, like aim assist, fading over about two seconds. The body also follows half of any change of slope by itself, as people do without thinking about it. Leaning the wrong way in Medium still throws you.
- The first version of that grace never faded on a rolling run: every small change of slope topped it up, for up to a minute at a time. Now the slope is held against the one from a moment before instead of being added up, and as many scripted riders stay up as before.
- After two days with the twist on the left stick, the lean went back there: it is the hand that balances, and balance is what the game is about. Beginner takes either stick, and Medium now has forward and back too, for the body and the feet.

## Music

The first music was a few plucked notes and then a long rest. The designer preferred the laid-back synthwave in a trailer cut for the game and asked for music like it. That track was measured, not copied: its tempo, its chords, how long it waits before the drums, how dark it is. Then five new tunes were written as code, notes and instruments both (`Sound/Music`). Claude can't hear them. It could only check the notes against the chords and the balance of low and high against the trailer's track. The designer liked them, two most of all, and "couldn't tell you why". Those two now play about 60% of the time.

- A tune plays on through falls and restarts. In a game where you fall this often, music that began again each time would wear thin.
- It drops by two thirds when you are about to lose an edge, so the board can be heard.

## The campaign's first mission

The designer wants a story about two snowboarders learning the mysteries of the mountain. They have no names and never talk. It starts with both of them on a chairlift, and an old instructor waiting at the top to teach the controls.

- While he explains something, time slows to a fifth for that player only. The part he's talking about, such as the edge under the toes, still moves at its real speed, and the camera comes down to it. Everybody else rides on as usual and sees one rider in slow motion.
- Easier difficulties have fewer controls, so there is less to learn: seven moves on Expert, five on Beginner. The group rides the bunny hill again until everybody knows it all.
- All the lines so far are placeholders. The first cameras in the welcome scene filmed everybody's back, because the people waiting face up the hill. No test can see that. Pictures did.
- The first version asked for a turn the moment the last one was done, always to the same side. A real player could be standing still, turned as far right as possible, and still be told to turn right. The scripted pupils never found it, because they all rode well. Now a move waits for some speed and goes to the other side from where you're heading, and there are scripted pupils who wander off and stop.

## Real black diamonds

The designer, who rides, pointed out that nearly every run signed black was a blue square in real life: steep, but smooth and groomed. So the groomed ones got blue signs, and three new runs were built to earn a black one: a narrow path that winds between rocks and thick trees, a mogul run, and a double black with a chute and one cliff that has no way around.

- The scripted riders that test every level failed all three. The obvious reading was that the runs were too hard. The real reason was how they brake: they swing wide across the hill, and here there is no room. A second scripted rider, who side-slips carefully on the uphill edge as a cautious person would, got down in most tries.
- That one kept hitting the same few rocks, in the same places. Moving those was better than making the runs easier.
- The first version rode like a black but looked like a blue: thin trees and moguls you could hardly see. Trees now stand close along the edges, the troughs between moguls are scraped darker, and every cliff has a rock at each end, because from above a cliff is invisible.

**Second round.** After riding them, the designer said the blacks were still not nearly steep enough, and gave a rule for all four signs: green is mellow and safe, blue is steep but easy ground, black is steep and difficult at once, double black is also dangerous, with gaps that must be jumped.

- Measuring settled it. One "black" tree run lay at 5 degrees, and the rest averaged 16 to 23. Ski magazines call 28 to 33 degrees a classic black and 34 and up double black. The steep parts now are that steep. Runs that were only narrow became blue, among them every tree line on the open mountain.
- Both double blacks got a crack across the whole run. Every scripted rider cleared the first version and then fell 20 m further down. The run up was much flatter than the landing, so they came down leaning too far back. A smaller change of slope at the lip fixed it.
- The scripted riders had to get better too. They braked sideways right in front of the crack, as nobody would.
- Deep snow hides a well around each tree. With trees seven metres apart, the wells were what caught people, not the trunks.

## The campaign's second mission

The instructor takes everybody down a long green run and tells the two riders to go at their own pace. The others chat on the way, about odd things on the mountain and a blue glow that nobody else has seen. At the very end the snow rises under the two of them, throws them both, and lies down again before anybody turns round.

- A group that follows you sounds simple and wasn't. The first version kept to the pace of the slower of the two riders, as asked. But one of the two is played by the computer, and each time that one fell, everybody waited while the player rode off alone and listened to voices from nowhere. Now they only wait for somebody who is well behind, and quietly ride a little faster than physics allows when they should be in front.
- Sixteen trees on the last slope made the scripted riders take the whole three kilometres for a forest, where they don't brake. They shot past every meeting point until that was found.
- In the last scene the two lay flat on their backs, and a look between them couldn't be read. They now sit up while the camera is on the people teasing them.
- The picture stays black behind the result. The first time it also hid the result.

## Tree runs like real ones

The designer rode the tree runs and said real ones only have banks at the turns, not walls all the way down. They have quick turns at low speed, and longer ones have small jumps, almost like a little boardercross. The camera also had to come down: it used to pull back among trees for a better view, and that killed the tension.

- Measuring the old runs showed why. Nearly every straight stretch was walled in, and the bends were 26 to 33 metres apart. Now there is a turn about every 15 metres, with a bank on its outside and open snow between.
- Tighter turns at the old speed threw every scripted rider into the trees. Real tree runs are slow because the snow is chopped up, so these got chopped snow, and the turns could be ridden again.
- The designer finds a real tree run by its depth: the line is packed down by everybody who rode it, and the snow beside it is untouched. The line now lies 25 cm below the powder, with a drawn edge. The firm snow goes on level under the powder, so leaving the line means sinking in, not climbing a wall. Lowering the ground alone hardly showed in the ink look; a dark stroke at the cut edge and a white rim above it did. One mistake: the powder was now deep enough for wells to form round the trees, and those dug dents into the packed line where a slow rider got stuck.
- The camera now sits low and close behind the rider while there are trees on both sides. Its first version also dropped down on open runs with trees along one edge, which felt wrong at speed.

## Fifty runs and no more

The mountain had 83 lines through the trees, most of them grown by the same recipe, and nobody could tell them apart. The designer asked for at most fifty runs in the whole game. Every level stayed, because each teaches something else. On the mountain 58 lines were closed, and 25 lines and the five groomed runs stayed.

- Every line was ridden six times by a scripted rider before choosing. The ones that stay differ in length, steepness and the kind of forest around them.
- Things to find on the mountain are placed beside lines, so deleting a line would have deleted them too. The closed lines are still in the file. Trees grow over them, their tracks are gone, and what stood beside them is still there for whoever wanders off.
- The file with the mountain's tracks went from 4.8 to 2.8 MB, and the painted trail map finally has some calm in it.

## Runs that wind

**What.** The designer said most runs were straight shots downhill, while real ones wind, cross the hillside and cross each other. Measured, 12 of 20 levels had a straight line from top to bottom that never left the run, and one groomed run on the mountain pointed within 15 degrees of straight down for 92% of its way.

**How.** The trail maps of three real resorts gave the gist and nothing was copied: easy runs go back and forth in long diagonals, steep ones stay near the fall line, and one cuts across another. One curve now bends a whole level, with everything on it. Four levels got a second trail that crosses the run, and the mountain's five groomed runs were laid out again and all its lines worn in anew.

**What went wrong.**

- A run across a hillside leans sideways, so it has to be levelled, as a snowcat does. Bends also make a run longer and so less steep. The first try ignored that, and the steepest level could no longer be ridden: the scripted expert got down 3 times out of 20.
- The narrow black runs could take only gentle bends. With wide ones, careful riders slid into the trees on the outside. One of them keeps its many small turns and gets just two long bends near the end.
- Bending one level's finish away from the lift left nobody able to reach the lift without walking. Runs now finish on its side.
- Two missions broke without a word of their text changing: one looked for a lost rider beside a trail that had moved.

## A hand on the snow

**What.** The designer liked the jumps and wanted some flair, on the two shoulder buttons that did nothing yet. On the ground the button for the hand nearer the snow drags it through a carve, which steadies the rider and leaves a thin trail. In the air the same button grabs the board.

**How.** The hand is a small push back against leaning too far, so it only helps where a real one would. The other hand does nothing. The body has to fold a good way down before an arm reaches the snow, so the stoop adjusts itself until the fingers touch.

**What went wrong.** At first the hand only got down at the very deepest lean, so a normal carve showed an arm hanging over the snow. A computer search for a good grab folded the body in half over straight legs, which reached the board and looked like nobody on a snowboard, so the knees got a say. And the first trail threw up as much snow as the board did.

## A hand up

**What.** Fall near somebody friendly and ask to get up, and they ride in, stop below you and pull you to your feet by both hands. It takes about 3 seconds in place of 5.

**How.** The helper is moved to just outside the picture and rides the last metres for real. Both figures are drawn toward the same two points in the air, halfway between their shoulders, so the hands meet on any slope.

**What went wrong.** On gentle slopes the helper stood too far away and grabbed at air with one hand, because people stand sideways on a board. Now the shoulders come round until both arms are the same length. Chest to chest at the end, the elbows had nowhere to go and flipped, so the hands now sink between the two and the elbows point outward.

## Winding up with the free thumb

**What.** Spins were wound up on the right stick while the jump button was held. The designer pointed out that the same thumb does both, so on a controller it could not be done. The left stick now winds up while the button is down, and the lean freezes where it was.

**What went wrong.** The scripted tests had passed for days, because a script has no thumbs. And simply reading the left stick was not enough: a rider jumping out of a carve would have spun every time, and a stick still held over after takeoff would have thrown them sideways on landing. So the lean that was already there is left out, and the stick has to come back before it leans again.

## Jumps that land downhill

**What.** The designer said flat landings only belong on the bunny hill and on kickers that lead to a box or a rail. In real trees the bumps are long enough that their far side is the landing, or a second bump behind a gap catches you. Ours mostly dropped the rider off a lip onto the hill as it was.

**How.** A scripted rider now lists every jump on every run: how long the air was, and how far you would have to drop onto level snow to land as hard. That gave a number to bring down for each jump while keeping the air. The jumps on these runs then got one new shape, a long bump with a landing slope, and two of them a gap with a second bump.

**What went wrong.**

- The first shapes followed a rider's flight so well that nobody left the ground. The legs soak up a rounded crest, so the lip has to break off sharply and the slope begins just behind it.
- Making the landing steeper made it harder. Riders flew further and came down past it, where the hill flattens. A gentler slope that goes on for longer is what lands softly.
- One kicker for all tree lines was right for most and three times too hard on the fastest ones. It got lower and its landing longer.
- The landings were soft and a rider who stopped on the way up to one was stuck there. A lip can only climb as much as the hill under it falls, less what the snow holds back, so the hill now gets steeper before a jump and the lips got lower. A test looks along every jump for a spot where somebody at rest would stay.

## Spines above the trees (2026-12-26)

The designer asked for the powder spines that riders look for near mountain tops: ribs of deep snow with a gully between each two, ridden from one side to the other in a bouncy groove. "The Spines" took the place of The Wall, which was steep and little else.

- Spines are one shape in the layout: how far apart, how high, the snow on top and the snow in the gullies. The physics didn't change. A scripted rider going over them is at about half its weight on each top and a bit over full weight in each gully, once every three seconds or so.
- The first ones ran across the hill at an angle, as many real ones do. Everybody slid off their sides. Now they go straight down.
- Taller and closer looked better and rode worse. At 13 m apart riders washed out off the sides, at 15 nearly all of them stay on.
- A few rocks in the middle gullies ended half of all rides. They now stand only at the sides.
- The spines could hardly be seen. The snow shader made shaded banks paler, so that they don't outweigh the picture, and with that both sides of a rib had the same grey. Above the trees the side away from the sun now takes a broad ink wash, and the sun stands to the side of the run.
- The designer found them too uniform and perfect, and sent a photo of real ones. Ours were one wave repeated across the hill. Now each ridge is its own: they start and end anywhere, taper, lean, fork and fade out, some with small ribs on their sides, and rock shows at the heads of those beside the run.
- The first try at that looked right from above and like stripes beside the photo. Shorter, more tapered ridges that fan out fixed it, with ragged edges to the shade and fine grooves where loose snow has slid.
- Irregular ridges are easy to make and hard to ride. Of 40 random arrangements most threw half the riders. The one in the game is the best of them, and rides better than the even ones did.
- From far away the ridges still looked like flat grey strips on paper, because the paper was already as bright as the sunny side. Moving the sun lower and square to the ridges made their shadows reach into the gullies, the sunny sides became white paint, and the snow between them turned a shade darker. The shadows were already worked out before the ride, so none of it costs drawing time. The faint tracks of other riders went, because nobody has been up there.

## A river to cross

A run with a frozen river winding across it, sunk below the snow. Some crossings go down a ramp and over the ice, some fly over it from a kicker with a ramp beside it, and for a while the run is the river. It replaced the old ice run, because the number of runs is capped and each should be unlike the others.

- The first version was unrideable. Its line turned right where it met the ice, and nobody can turn on ice: the best scripted rider finished 1 time in 24. Now every crossing is straight and square to the river, and the turns lie between.
- The river ran dead level under the kickers, so whoever dropped in stayed there. It now crosses at a slant, with the ramp at its lower end, and a sled let go anywhere on the ice slides out by itself.
- Making a landing steeper helped up to 28 degrees. At 31 the best rider went from finishing 94 times in 100 to 52, from the extra speed alone.

## Runs that look like real ones (2026-12-26)

The runs looked too clean. The designer's rule from now on: describe the run you want, find real runs that fit the description, and work from pictures and maps of those.

- We measured eight real runs from aerial pictures and laser scans of the ground. Their edges never run parallel, trees are left standing in islands, and the snow leans sideways by 4 to 10 degrees on average. Ours leaned about 2.
- Seventeen runs now have ragged woods, small firs along the edge, and ground that leans and swells. Some also got islands of trees and less even bends.
- From above the first version looked right. From behind the rider the wide runs looked emptier than before, because the woods had only moved back. Small trees at the front helped.
- Leaning ground as strong as the real thing put every scripted rider off the narrow runs, so ours stays far gentler, and the change shows mostly in the edges and the trees.
- The checks found what the eye didn't: folds in the snow at every whole metre, spots too flat to start from again, a chase that could no longer be won.

## Something to see on the easy runs (2026-12-27)

The designer asked for long views over cliffs, shortcuts and odd sights on the greens and blues, like the crashed plane people already liked. The black runs stay as they are.

- First the ground: slope photos show the snow ending at a crest close ahead, with the run reappearing far below. So the wide runs now go down in benches and short drops. The first try had drops of 58 degrees and threw everybody off; they are at most about 25 now.
- Two more runs got a cliff edge with an open view, one got a shortcut, and most got a sight of their own.
- The first balloons hung 450 m away and couldn't be seen at all, because the haze that gives the mountains their depth swallows ink beyond about 200 m. A herd of elk stood beside the line, where the camera never looks. Both had to move to where the run points.
- With a cliff of 14 m, beginners who steered at random were thrown half the time. At 3 m none are, and the view is the same.
- Riders who went over the new cliffs got stuck below: the shelf that climbs back to the run was climbing as fast as the hill fell, and trees stood in its way. The scripted riders found it. Lower cliffs, longer ways back and fewer trees fixed it. Not for everyone: anybody slow who steered straight for the run was held against the rock. Now the high cliffs put you back on the run, and only a low edge can be ridden over.

## Stuck on the flat

**What.** Stop on flat snow and the only way on was a restart. Now the rider does what everyone does on a cat track: opens the back binding, puts that foot down beside the board and pushes, then stamps it back in when the hill takes over. Pushing the stick forward is all it takes.

**Why no button.** The game can see that the board has stopped and that the hill won't start it again. That is a different place from a slope where somebody has stopped on purpose, so it never has to ask.

**What went wrong.**

- A test left a rider at every spot on every level that holds a board. Some clipped in and rode straight into a tree within a second, so now they look five metres ahead first. One got wedged against a trunk for good and had to learn to shuffle sideways.
- The binding was part of the boot in the model, so it walked off with the foot. It has its own bones now.
- With one leg in the air the code that keeps joints honest found two answers and jumped between them, folding the rider in half for a few frames. It now takes the nearest one and moves there slowly.
- Tree wells broke it. The side of a well is steep, so the rider strapped in halfway up, slid back down and fell over from a walking-pace bump into the trunk. Steepness alone was the wrong question. Now they strap in only when they are moving and nothing rises in front of them, they can climb a steep side step by step, and a slow bump only stops them. The test is hundreds of riders dropped next to trees, facing the trunk.

## A run along a ridge (2026-12-27)

A blue run on top of a ridge: easy turns, a cliff on one side, open mountain on the other, and two gaps to jump. Over the cliff you fall out of the picture and are back on the run a moment later. Down the other side you just ride on, and join the run again at the bottom. It replaced a 22 second line through the trees, the shortest and least interesting run there was.

- It follows two real blue ridge runs, See Forever at Telluride and Ridge Run at Heavenly, measured from maps and aerial pictures: the crest turns 40 to 70 degrees every 100 to 200 m, and short steep pitches part long, almost flat ones.
- The first version had an 85 m cliff that nobody could see. From behind the rider it was flat white snow up to a line. Making the ridge a third narrower and lifting the camera wherever a deadly edge is close brought the drop into view.
- Rocks along the cliff looked great on the inside of the bends and stopped 18 of 20 scripted experts, who cut the corners there. They now stand on the outside.
- The gaps began at up to 4.6 m, too wide for beginners. They are now 2.4 and 3 m, and whoever falls in starts again far enough back to clear them.

## Something every ten seconds (2026-12-27)

**What.** Groomed runs were smooth from top to bottom. Now something small comes along about every ten seconds: a snowed-in boulder to ride up and drop off, a fallen tree to jump or ride along, a kicker the wind made, a bank at the edge, a short steep pitch, an arch of bowed birches, and five short tunnels that end in a kicker.

**How.** Side hit videos, fun slopes and resort trail reports gave the list. Then a script timed riders down every run and wrote down each stretch longer than ten seconds with nothing in it. There were 43, the longest 59 seconds. A test now fails when one comes back.

**What went wrong.**

- The first boulders had steep sides, and clipping one with the edge of the board threw the rider. Every side now fades out into the snow.
- From behind the rider the boulders couldn't be seen at all, only white on white. They got bare patches and a second stone beside them.
- A tunnel needs two grounds at one spot, its floor and its roof. The hill only knew one, so riding over the knoll dropped you inside.
- The camera rose to look over every small bump and never came to rest. It now ignores them.

## Tree runs, taken from films

Our tree runs were long quiet rides through the woods, up to five minutes and hundreds of metres from any other run. Real ones are the opposite: a minute or two beside the main run, in and out as you like, with something under the board all the time.

- We went through four films of real tree runs frame by frame. A hump, dip, drop or log came every two to three seconds, and the snow nearly always rose to a crest a few metres ahead that hid what was behind it.
- 14 tree runs now lie about 30 m beside a main run, last one to two minutes and have three to five ways back out.
- The first drops had a steep face and a flat bottom, and every scripted rider dug the nose in and went over. A drop has to land on a slope, however small it is.
- The ways out worked, and nobody could see them: from behind the rider a fork looked like more of the same track. Now they part where the tree run turns away, with a wide mouth, felled trees and an arrow sign in the wedge.
- Boulders 1.5 m from the line looked right and stopped nearly everybody. Half a metre further out, riders brush past them.

## Levels that players make

**What.** A level is now one text file in a folder. The game shows it on the trail map, and a saved change is on the hill about a second later. There is no level editor: a guide written for a language model does that job. You say what you want to ride, it writes the file.

**Why not normal mods.** Unreal's own way needs its editor, a download of many gigabytes, and a mod can hold code. Our levels had been nothing but numbers from the first day, so a file of numbers is enough, and one from a stranger can't do anything to your computer.

**How it knows.** A language model can't ride. So scripted riders go down 48 times and write a report: who got down, where the others fell and what they ran into. The model reads that and tries again.

**What went wrong.**

- We gave the guide to a fresh model that had never seen the game, and asked for a steep, narrow run through trees. Its first version got no expert down, because our own advice on how far a run should swing was wrong for steep ones.
- The report said that riders "ran into something". The model had to guess what. Now it names the thing.
- To prove the format, one of our own runs was written again as a file and compared with the original at 1,233 spots. The first try was off by up to 41 cm: the file had forgotten a trail that crosses it.

## One run, five times as full

**What.** A copy of Top to Bottom with 100 things to ride on it in place of 20, to find out how dense a groomed run may get. It is a level file, `Levels/top-to-bottom-packed.json`, so the original is untouched.

**What went wrong.**

- The first version had all 100 and looked almost empty. A kicker made of snow can't be seen from above. A low sun from the side, poles beside each kicker and bigger pieces fixed that, not more pieces.
- Boxes and logs to ride along were put near the edges, out of everybody's way. There the ground leans, and a straight rider slid off nearly all of them. The boxes went, and the few logs to ride along now lie only where the ground is level.
- Two of those logs then lay in a bend, and most of the crashes were there. With two kickers in their place, scripted riders fall no more often than on the original.

## More kinds, and jumps by the second (2026-12-27)

**What.** Five new kinds of small features (ledge, spine, bowl, pillows, stump), and up to six sorts of each kind: a log can be fallen, leaning, stacked, sawn, doubled or snapped, and lies at an angle. 35 in all, one after the other in `Levels/every-feature.json`. Every jump in the game was resized to a rule in seconds of air: small 0.5 to 1.5, medium 1.5 to 2.25, big 2.25 to 3.25. Only small ones may go without a landing.

**What went wrong**

- "Make the small kickers 35% bigger" and "at least half a second of air" turned out to be different asks. They gave 0.13 to 0.36 s, and because the ride is quicker than life, everything also falls faster. Half a second took kickers more than half as tall again, and steeper.
- Taller lips stop a slow board. In deep snow riders came to rest on the ramp. Those lips stayed short, and the snow below them was scooped out for a longer drop instead.
- The first new version of the packed run had 30 stumps among 98 pieces, because a stump fits anywhere. Placing the big pieces first, with a number for each kind, brought back the mix.
- Slow spots in the tree runs still give only about 0.3 s.

## Two players, one cutscene (28 December)

The split screen is two copies of the game side by side, which was quick to build and gives each player their own menus and pace. In the campaign that backfired: both copies played the same voices a moment apart, showed the same text box twice, and one player could skip a cutscene that the other was still watching. Now the copies tell each other where they are in a scene. The first one grows over the whole screen while both only watch, both have to hold the button to skip, and talk during a ride sits in one box across the seam. Each copy draws the whole box and the edge of its window cuts off the rest. Sounds of the mountain and of other people come from whichever player is closer to them.

## Boards that ride differently (28 December)

**What.** Three boards beside the one everybody has been riding: soft, stiff and wide. Each is only what you could measure on a real one (edge curve, width, two kinds of stiffness, base area), and one set of sums turns that into how it rides.

**Why.** Swapping boards is a cheap way to feel what an edge does. The designer had already approved the first board, so a test compares it with the ride from before to the last bit.

**What went wrong.**

- Real wide boards differ by a centimetre or two. Put in as it is, nobody would feel that. The time from edge to edge was made to grow much faster than the width.
- The soft board was meant to forgive a wrong edge, and the first measurement said it hardly did. What helps is how far the edge slides before it digs in, so that and the bite now both follow from how easily the board twists. It is still only about a tenth more forgiving.
- All four looked exactly the same. The designer tried them and could feel the difference but not see it. We had listed that as unfinished and shipped it anyway, and it was the first thing noticed.

**Telling them apart.** The soft board is pale with drops of ink, the stiff one black with a stripe from end to end, and the wide one has bare ends with a dark band. The wide one is also longer and wider, by exactly as much as its ride says. All of it is painted in the shader, so there is still one model. Friends see which board you're on.

**A race board (31 December).** The designer asked for a board for pure speed, not meant to be ridden backwards. It is modelled on snowboard cross boards: a little longer, stiff all over, a wide curve, feet set back and a flat tail. Nothing in the code says "slow when backwards". The flat tail ploughs and catches, and the longer nose makes the board want to turn round. It is only about 7% faster down a slope, because most of what holds a rider back at speed is air, which no board changes. In the scripted races it took about 4 seconds off a 71 second run, and fell more often. It is black, with arrows on the nose and a chequered tail.

## Practicing one spot (28 December)

**What.** Put a start anywhere on a run, pick a speed, and try the same few seconds again and again, with one press to go back. After a fall the game offers the spot three seconds before it, at the speed the rider had there.

**Why.** Learning a movement takes many tries at the same place, and riding down to it each time costs most of them. Other physics-first snow games let you place a start too. Rewinding was left out on purpose, because it takes the weight out of a fall.

**How.** It is mostly older parts: the start is placed by moving the real rider about while the real ride waits, and then it becomes a saved spot. So every try begins the same to the last bit, snow included.

## A button that saves what just happened (28 December)

**What.** One press saves the last 30 seconds of the ride as a video, with sound. A good fall or a lucky landing is over before anybody thinks of recording it, so the game always keeps the last half minute in memory, already encoded by the part of the graphics chip that exists for video.

**Why not the ride recorder.** The game already keeps every ride as numbers and can film it again from any camera. That looks better, but takes minutes, has no sound and leaves out friends. A clip to send around has to be there at once and show what the player saw.

**What to watch for**

- A clip saved from the pause menu must not be half a minute of pause menu. So clips have a clock of their own, which stands still in menus.
- Sound arrives in blocks whose times wobble by some milliseconds. Placed by those times they crackle, so they are laid end to end and only moved when they are clearly off.
- Riding alone it costs next to nothing. In a split screen two recorders share one graphics chip, and both halves lost about a tenth of their speed. So there each records 30 pictures a second in place of 60.

## A park where you have to turn (28 December)

**What.** A second Big Park, `core/levels/BigParkTwo.h` (a level file at first), to ride beside the first. A look at how parks in other games are laid out showed what ours lacked: every jump stood on one straight line, and a scripted rider who never uses an edge got down the old Big Park 20 times out of 20. In the new one no jump lies straight below one in the stage above. A ridge after the first two landings splits the way between a medium and a big jump, three banked turns fill what was an empty stretch before the pipe, and a straight lane of small jumps runs down the left. In 40 rides on each line, the rider without edges never hit all three jumps, and the expert always did.

**What went wrong**

- Taller big jumps gave less air, not more: the climb ate the speed. The air comes from the hill dropping away under you, so the big ones now stand further down, where it starts to fall.
- With a faster run-in, everybody flew past the landings. A script then tried many versions to find sizes that work for both the medium and the big jump on one shared landing slope.
- The ridges could hardly be seen: white snow, low light. Making them taller showed them, but it also steered the rider without edges onto all three jumps and tripped riders crossing over. They went back to their old shape, with an arrow of poles where each begins and more along the top.
- Riding all three big ones in a row costs speed on the long crossings, so the last two give about 1.9 s in place of 2.3.

## Rails that hold the whole board (28 December)

**What.** The designer liked the rails but fell off a bit early, and saw the nose of the board pass straight through one. The guess was that only the feet were touching it. It was less than that: a single point under the middle of the board. Turned across a rail, the board has most of its length to either side of that point, and none of it counted.

**How.** Metal now carries the board for as long as any of its base lies over it. With the rail between the feet the board lies level. Further out it tips and slides off. The same rule holds for boxes. Snow still works as before, because snow gives way under the ends of a board and metal doesn't. A scripted rider turned across a rail now rides 40 to 75% of it, up from 25 to 55%, and no part of the board goes through.

**What went wrong.** The scripted riders fell more at first. They looked only at what was under the middle of the board, so they set an edge while the nose was still on metal, and an edge on metal slides out at once.

The first try in the real game found another one. A rider who slipped off a rail with the stick still held brought the nose back against its side, and that counted as a crash at full speed. Of 5,760 scripted slips, 675 ended that way. Now a touch hurts by how fast the board moves toward the side, not by how fast it runs along it, and 24 are left.

## The crossed park grows (28 December, evening)

**What.** The designer called the new park great and wanted it longer and more winding, with quarter pipes, spine jumps and transfers. It went from 1.2 to 2.8 km, about two and a half minutes. The three stages stayed, and after them the run winds past three quarter pipes, two rows of rails and boxes, two spine jumps to cross from side to side, and a fourth stage whose medium jump has a long left side to land on. Quarter pipes, spine jumps and long-sided jumps are new shapes that any level file can use.

**What went wrong**

- A spine jump looks right at 50 degrees, as steep as a quarter pipe. But a wall you only turn on and a wall you land on are different things: at 50 most scripted riders fell on the far side, at 38 nearly none.
- The banked turns after the last jump put half the riders into the trees, because they arrived too fast. The same turns 135 m further down were fine.
- Scripted riders cut the corner of a line, so they seemed to climb the quarter pipes when they only reached 0.8 m of 3.4. Aimed past the lip they ride right up to it.

## A park that crosses the mountain (28 December, night)

**What.** The designer rode the crossed park, called it a mega park and wanted it among the main ones, plus one more: really long, with wild features. The crossed park moved over from the players' own levels. The new one is Park Avenue (`core/levels/ParkAvenue.h`), 4.4 km and a little over five minutes for a good rider.

**Why it looks the way it does.** On a map drawn to scale, the crossed park still ran straight down the hill. It swung 26 m to a side over 2.8 km, which feels like turning but goes nowhere. So this time the line from above came first: straight, 210 m over to the left, straight, all the way back to the right, and again. Everything that needs a straight run-up stands on the straight parts. The crossings are narrow, with walls on the outside of the turns and small jumps on the uphill side.

**What's on it.** Three jumps in a row, a tunnel into a kicker, three walls to fly over that get wider, three jumps over ravines, long rails and boxes to hop between, two pipes side by side with a ridge to swap over, and one last ravine that is 16 m across. A lane leads round every ravine. In 32 scripted rides down two lines, the expert got to the bottom 30 times.

**What went wrong**

- The first ravine jumps gave 0.8 seconds of air where the same jump elsewhere gave 1.6. The narrow crossing above them takes speed away, and the riders landed on the flat top. A steeper run-up of 75 m fixed it.
- Then they were too fast after landing, about 110 km/h, and swung wide into the trees while braking. The run now opens up under every landing and closes again before the next jump.
- The tunnel stood in the middle and half the riders hit its side. It's off to the left now, where you have to want it.
- The way round the ravines came back to the run just where the run turns away, and riders went straight on into the woods.
- Trees kept turning up on the landings. That was an old rule that leaves a few standing on wide runs, for looks.

## Straight runs out, winding runs in (28 December, night)

**What.** The designer likes groomed runs best when they are narrow, turn a lot and are full of small obstacles, and asked to cull the straightest ones. Three went: Falling Leaf, Long Carve and Cat Track. Two came. The Mine Road is a green run laid out like a mountain road, shallow, with eight hairpins and little kickers all along its uphill side. Ricochet is a narrow blue run that never keeps one direction for more than about 180 metres. Both borrow their steepness and shape from real runs, measured from open maps and elevation data. Two wide old runs got narrower, and the straightest groomed run on the big mountain now swings back and forth.

**How it was chosen.** For every run we measured the longest straight line that never leaves it, as a share of the run. The old ones came to 93, 43 and 38%, the new ones to 13 and 12%.

**What went wrong**

- The first hairpins threw most scripted riders into the trees. Real mountain roads ease off before a hairpin, so ours do now, with a wider bend and a wall of snow on the outside.
- Deleting the straight run on the big mountain looked easy, until a test said that four hidden places were then up to 770 metres from any run. It had to stay and learn to wind instead.
- The first winding version of it crossed the hillside so flat that riders stopped, 11 times in one ride. The path finder now pays a lot more for flat stretches.
- Ricochet first came out at 9 degrees, no steeper than an easy run, because every steeper version threw riders into the trees. Softer bends, a steep stretch between each and easing off before the next made 11.5 work. Then half the crashes turned out to be into the legs of two wooden arches put there for looks.

## Kickers that kick (28 December, night)

**What.** The designer wanted lips that throw you up more, above all the one behind the short snow tunnels. Those now give about 0.75 to 1 second of air and send you up at about 20 degrees. The dynamite tunnel sends you up at 20 degrees instead of 5. Small lips, side banks and the snow against logs, rocks and ledges got steeper ends, too.

**What went wrong**

- The tunnel's kicker had never thrown anybody. Its top was rounded off, so at the very end it was level, and measured rides showed no air at all. Every test passed, because the tests only asked whether people got through.
- A hill that falls 9 degrees swallows most of a small ramp, and the rider's legs swallow the rest. A lip has to be far steeper than it looks right on paper.
- On the dynamite tunnel a steeper end also came out higher, and everybody crashed on landing. Letting the tunnel dive deeper first solved it.
- It solved it only for scripted riders who ride well. In the real game two of five hit something at the end of the dynamite tunnel. Two causes: riders high on the tunnel's wall ran into the cliff outside, which the game took for the nearest ground, and a bend near the end threw them up that wall. The last part is straight now, the kick is 15 degrees, and a new test sends 720 clumsy riders through on all four boards.

## Leaning in a spin, and flips (28 December, night)

**What.** The designer said it was too hard to correct the pitch while spinning, and wanted to wind up front flips and backflips like spins, without a flat spin turning into a rodeo by accident.

**How.** Leaning in the air now tips the rider the way the stick points on the screen. A flip is wound up by pushing the stick all the way up or down while the jump button is held. In the air, leaning with the flip curls the body up and speeds it along, and leaning against it stretches the body out and slows it down. That is how a flip gets landed.

**What went wrong.** The complaint was more right than it sounded. A lean used to turn round with the board, so in a full spin, leaning forward for a whole second tipped the rider by exactly 0 degrees: every bit of it was undone half a turn later. And a flip has to go round the middle of the body. Turned about the board, as small corrections were until now, the rider would have been swung through the air on the end of it. Doing it right moves the board up and down by a metre and a half, so the camera has to be told to follow the rider.

## A run with holes in it

A steep run that only the campaign uses has three holes, each from one side of the run to the other, so there is no way round. What was thrown out of each has set as a wave in front of it, and that wave is the way over.

- With a low wave only riders at 12 m/s got across. With a high one people cleared the hole at walking pace, and fast riders were thrown so far that they crashed. The useful range between those two was narrow.
- The trees that fold in at the sides cost more riders than the holes did, though they left more than half of the run open. Five metres further out and on the straights instead of the bends, they became something to steer round.
- The better scripted riders do no better there than the average ones: they carry more speed into the same bends. No test says whether that is true of people.

## A hill that opens up

Another run only the campaign uses has a hollow under it. Near its end the snow ahead goes full of holes, falls in, and the only way on is down there.

- At first nobody saw it happen: it fell in too far away, on a slope that lay flat to the eye. It now comes at 76 m instead of 88, just below a brow, so the holes and the fall fill the picture.
- Every change on that run comes with a warning of at least three seconds. Metres didn't work for that, because a slow rider got ten seconds and a fast one two. It is worked out from speed.
- The first gap jump slows time until you have hold of the board, so the game can teach that move in the air.

## Halfpipes that are hard, not soft (29 December)

The designer rode the halfpipes and said the bottom felt like deep snow, with other riders' trails knocking the balance about on the way across. In fact the pipes had no snow of their own. They were dug out of whatever the hill had, so a hard carve left a rut 6 cm deep right where you line up the next wall.

Now every pipe brings its own snow. The bottom is packed so hard that the same carve leaves 2 mm, and the walls are half ice. We tried five amounts of ice with the same scripted riders. Up to about half they crossed from wall to wall and stayed up. At 80 percent they finished barely more than a third of the runs down the twin pipes, and on the hardest ice about one in five.

## A black for the big mountain (29 December)

**What.** The open mountain had no black run, so it got a new peak with one down its face, Spindrift. The idea in one sentence: the wind has been at it all winter. The top is scoured to ice, a cornice hangs over an edge you can't see past, and all the snow that blew off lies on the steep face below. The five places where groomed runs meet became real junctions as well: the hill eases off, there is room to stop, and each has a landmark so that friends can say "meet at the clock".

**What went wrong.** The first version was too steep and came out as a double black. The next one had a bowl of soft snow down its middle, which steered everybody: scripted riders who never touched an edge all slid into it and arrived at the bottom, 13 of 14, at 130 km/h. The run was steep but not difficult. A row of boulders across that hollow fixed it, with a gate a careful rider can aim for. Now 34 of 40 careful riders get down, and nobody who only points the board straight.

## Snow that turns into a sea (29 December)

A new run starts as a quiet blue through the woods. Below the trees the snow starts to roll: low swells, then waves tall enough to throw you, a calm, and then a sea that comes from both sides at once.

- The waves roll up the hill toward you, but only as a picture. The snow you ride is always the shape it ends up as, so every wave is still by the time you reach it, and the riding didn't have to change.
- The waves rode well long before they looked like anything. On white snow a wave straight ahead is one thin line. Taller waves, tilted waves and ice in the troughs hardly helped, and the ice made riders fall. What worked was painting: the near side of each wave gets a gray wash, laid on along the wave with a dry brush.
- One of our tests found a sharp crease right across the run, everywhere the waves change sides. It didn't show in the pictures.
- A wave needs a steep hill under it, about 15 degrees. On less, whoever stops in a trough stays there.

## A mountain that isn't level (29 December)

"Restless Ground" was a sampler: every trick the ground can do, one after another. It showed what was possible, but nobody could say what the run was about. "Lopsided" takes its place with a single idea. The mountain tips to one side, then the other, further every time, and then it goes all the way.

- The leans were climbs at first. One side of the run rose, the middle came up with it, and whoever was slow stopped there. Now the run tips about its middle, one side down as far as the other goes up.
- The steeper leans come where the run bends, so the high side is a bank to turn on.
- With all of that fixed, every scripted rider who used their edges got down, beginners too. So the second half got steeper and leans more.
- Then the designer said about other runs that ground rising on one side barely shows, and the pictures agreed: from the board, the first leans looked like any other slope. Leaning harder wasn't the way out. At 13 degrees nearly everybody got down, at 18 only one good rider in four. So each side now curls up into a wall like a quarter pipe, lower at first, with a floor that stays flat. It's far easier to see, and no harder to ride.

## Moguls under the chairlift (29 December)

**What.** Knuckles, a steep run with two fields of moguls, got a theme: it's the run everybody can see from the lift. The cable now goes right over the bumps, the towers stand among them, and the run bends in an S underneath. The steepness and the moguls didn't change.

**What went wrong.** A tower 6 m from the line sounds like plenty, but riders on moguls use the whole width and kept getting stuck behind it, so each tower now looks for a spot at least 7.5 m away. The chairs first hung low enough to hit a rider's head. And the bend had two jobs: with a gentle one, a rider who just pointed the board straight still got nearly all the way down.

## Follow the goat (29 December)

**What.** Goat Path was a narrow black with rocks, cliffs and trees, and nothing to remember it by. Now it's the way wild goats would take down a crag. It drops, runs along under a wall of rock, drops again and comes back under a second wall. The longest stretch without a real bend went from 626 m to 358 m.

There's a goat by every cliff, standing at the end where the way round is. You can't see a cliff from above, so until now a sign had to say "drop on the left". The goat says it without words.

**What went wrong.** The first version sent 38 of 40 careful test riders into the wall. The path was cut flat into the hill, so they shot across it. Letting it lean outward, as a real goat track does, got the usual 35 down.

The moguls under the chairlift also turned out to lift the camera to a different height at 30 and at 120 frames a second, because one bump in view for a single frame was enough. Now it has to stay in view a little longer, which made the camera steadier on several other runs too.

## Snow you can see the grain of (29 December)

**What.** Packed snow now has a fine grain, a few centimetres wide, with a lit side and a shaded side that turn with the sun. Powder stays smooth, so you can tell the two apart by eye. Trees and rocks have a soft shade where they meet the snow. None of it changes the ride.

**What went wrong.** The first grain was twice the size and twice as strong, and a groomed run looked like orange peel. The usual way to get shade in corners, ambient occlusion, was tried next to our own: it also darkened the rider and left specks under the board. So the shade is painted into the snow instead, from a map that was already there. Shadows that go soft with distance looked good in the browser version, but in Unreal they took half a millisecond a picture for a difference nobody could see, so they are off.

## Rocks with a metre of powder on them (29 December)

**What.** Bottomless, the deep powder run, got a stack of powder pillows: boulders buried so deep that only round white loaves show, one below the other. You have to sit right back over each one, for about a second, or the nose goes under. The open snow on the left is the way round.

**How.** The ride has no rule for pillows. Each is a boulder with 1.3 m of soft snow on top, and the rule for deep powder that was already there does the rest. Standing in the middle of the board, none of 20 test riders got over one. Sitting back, all 20 did. On the same boulder with no extra snow, nobody had to.

**What went wrong.**

- Riders who left a pillow "hit something" in thin air. They took off from as low as they had sunk into the snow, and the snow beside them counted as a wall.
- The first stack stood in even rows and looked like an egg box. Then it stood on the line most riders take, and no careful rider got down at all.
- White loaves on white snow showed no shape in flat light, so their steep fronts are now drawn a little darker.
- The last check, with a stick in the real game, said that nobody could get over them. The test had never moved the stick.

## Where a frame's time goes

**What.** The game ran at about 80 frames a second on a laptop, with drops to 36. The designer suspected trees, trails in the snow and the other riders, and asked for measurements before fixing anything by feel. Afterwards two long runs went from 86 and 78 frames a second to 110 and 109, and the slowest hundredth from about 40 to 86.

**How.** `Measure.bat` rides to four spots and stands still there. It takes one thing at a time out of the picture and puts it back, always compared with the whole picture just before and after, because a laptop's graphics chip changes its speed all the time (`MEASURE.md`). Trees did cost the most, nearly all of it far away, where each still had 300 triangles or more: beyond 300 m they are now cones with about 40. Painting the snow came next. The other riders cost almost nothing. The fine snow under the board was worked out afresh for every metre ridden, and now only its new edge is. One setting of the engine stopped it drawing snow and trees twice.

**What went wrong.**

- The first suspect, the many small squares of the ground, turned out to cost next to nothing. That was a guess from reading the code.
- The far trees first stood in groups that changed over together. Unreal counts a group's distance from its edge, so cones and real trees were drawn on top of each other for hundreds of metres. Now each tree changes by itself.
- The tool reported 9 frames a second on the big mountain. It had counted its own jumps from spot to spot as riding. The logs of real rides showed nothing of the kind.

## Quick turns on the front foot (30 December)

**What.** Braking with quick s-turns: weight on the front foot, lift the back one and set it down on the other side. Rolling the stick over the top now does that.

**Why.** The tail had always swung faster with weight on the front foot, but the stick set how hard, so a flick threw the board all the way round.

- Scripted hands doing that roll fell on the second turn nearly every time, whatever the timing. The new edge caught while the board was still coming through.
- Now the stick only picks the side. The leg carries the tail there at its own speed, and an edge can't catch while its half of the board is in the air. No timer: the tail takes a moment to come down, and that is the time there is for changing edges.
- The first version lost all its grip in the air and hardly braked. The front foot is still on the snow, so half the grip stays.

## Landings that last as long as the flight (30 December)

**What.** The small jumps on Ricochet and on the easy lane of Big Park, Crossed got landings that fall away for as long as a rider flies.

**Why.** Every one of the lane's jumps landed on nearly level snow, like a drop of 1.3 to 1.7 m. About 1.5 m is the most legs take.

- Longer jumps landed softly at once, and then more than half the test riders fell on the lane. The mounds had steep sides, and whoever drifted off one was thrown at the trees. Wide, gentle sides mended it, and on Ricochet more riders get down than before.
- Three jumps stood just after a steep pitch, on snow too level to help. Two moved to where the hill falls away again. The third has a lower lip.

## A start that fits the story (30 December)

- The mission that should feel the most urgent began on 2 degrees, flatter than the bunny hill. The player noticed at once. Our tests never could: they count who gets down, and scripted riders don't feel hurried.
- So every mission now says how its first seconds should feel, calm, brisk or urgent, and a test measures the hill from where the ride really starts. A mission that says nothing fails.
- The same measurement found a chase, a race against the clock and a rush to get off the mountain that set off as slowly as a lesson. They now begin already moving. The chase then ended in 19 seconds instead of 50, so the one being chased got a longer lead.

## Whitebox first (30 December)

- New runs now start as plain structure: slope, width, gaps, branches. No theme and no scenery until it is fun to ride. They are ordinary level files, so they reload while the game runs, and they have their own part of the run list.
- The first one splits in three, three times. Its first version had a flat above each split, to give time to choose. From the rider's eyes the splits were hidden behind the edge of that flat. Test riders got down all the same and noticed nothing. Now the hill is steep above a split and flat at it, and all three ways lie open from above.
- The report on a level file now also sends test riders into every side trail. Before, they only ever followed the middle.

## A fall that ends the run has to look like one

Most falls cost nothing here: get up and ride on. A few places in the missions send you back to the top, and the game never said so. A note from a playtest: teach it, and give it one look that means nothing else.

- Black ink now creeps in from the edges of the picture about three seconds before such a place, and closes over it if you fall there. The first one is free, so the lesson costs nothing.
- The first version of the hole looked like a dent. It was 18 m deep, but pale snow lit from above has no depth. Black walls with a small island of snow at the bottom fixed it.
- Falling off land that hangs upside down should drop you into the sky, and there was no sky: the folded valley filled the view. So clouds close in. The first ones looked like boulders. Flat washes of paper with an ink outline look like clouds.
- The ink worked so well that it now stands for every way to fail. It creeps in as the avalanche gains on you, as the clock runs out, as you lose sight of whoever you follow. The failure cards are gone.

## Structure before looks

- The hardest run of the campaign was built once as one line to follow, with everything on it, and it was dull: the player had nothing to decide. The second time only the plain shape came first. A track glows in the snow, and four times it splits: round a stand of trees, along the short side of a gap beside the drop or straight over its wide part, up a wall or low under a falling tree.
- Gaps had been the same width from side to side. Making them shorter at one side (`Notch::less`) turned each one into a question.
- Scripted riders ride any of the ways on request, so each is measured by itself. Crossing from one side to the other between two gaps looked easy on paper. At 80 km/h nobody made it until the ways moved closer to the middle.
- Pieces of land that hang in the air were first 13 m up, and nobody could see it: the hill falls away, so they were still below the eye. At 56 m they tower. Two heaves that cancel each other, one of them long done, let land sink into place and leave the hill exactly as it was.
- They must be the same curve upside down, key by key. Sampling one of them every metre left a hidden step of a metre, and every rider fell on it.

## Looking from the board

- Five long-finished runs were ridden again from the rider's eyes, by taking pictures 50 to 70 m above every fork and crossing. A run about a frozen river hardly ever showed its river, and most forks of the longest run lay behind an edge of the hill. Test riders had never complained: they know the numbers and don't look.
- The fix was nearly the same everywhere: steep above, flat at the spot itself. One then looks down on it. With tall firs in the forks, average test riders got down the long run 95% of the time instead of 75.
- A log lay exactly where people landed from a jump. It took an hour of reshaping the landing before anybody listed what stood there.
- A second look at nine runs found the other half of it: white on white. Piles of snow, a frozen river and glazed straights were all there and nobody could see them. Bamboo along the piles, dark ice, and huts or arches where something begins did more than any change of the hill.
- Two lanes side by side in the race course, a tall jump beside a low one, looked good on paper and threw most test riders off the step between them. Taken out again.

## Landings between the trees (30 December)

- The tree runs had kickers and nothing to come down on. A rider's note: a landing should be as big as the kicker, or bigger. Measured, every jump on Tree Run landed as hard as a drop of 0.65 to 0.9 m, and there were only three in 400 m.
- Now the track falls away behind every lip, further than the kicker rose, and comes back up over about 20 m. Jumps give 0.25 to 0.5 s in the air and most land like a drop of 0.1 to 0.35 m.
- The first landings were steeper and looked right, and half the test riders went over the nose. A short hop leaves no time to tip the board down to a steep slope. 21 degrees works, 27 doesn't.
- The second ones were deep enough but only one board wide, a slot. Riders came down on its walls. Widening the floor softened everything at once.
- Then somebody looked from the board: the new landings were big, and nobody could see one before the lip. The note had said "I'm still *seeing* a lack of landings", and only the hardness had been measured. Raised snow and thin poles along both sides turned each into a chute that shows on the way up.
- The designer took all of that out again. Nobody official made a tree run, so nothing in one is marked: no poles, no raised snow, no arrow at a way out. A jump may be a surprise. What is left is natural, a gap in the wood where a landing or a way out is.

## Moguls you can lose somebody in

- Knuckles had moguls half a metre tall, and they felt like gravel. The designer wanted them two and a half times as long and wide, and four times as deep: now they are 20 by 11 m and up to 1.85 m tall, scraped firm in the troughs and loose on top.
- At that size careful riders didn't get down at all: 2 of 24, every other one was carried out of the side of the field. A bare lane that snakes through the bumps got all 24 down. The hard way stayed hard, because nobody has to take the lane.
- The farm country on the big mountain got half again as steep without changing one bend, by tilting the ground under the finished trails. Then riders fell twice a run, always at the same two bends, both right below a bank. Banking the bends didn't help. Cutting up the snow just above them, as braking boards do on a real hill, took it from 2.3 falls a ride to under one.

## Side trails like a rope (30 December)

- The designer rode the runs with side trails and called them what they were: straight lines next to each other. Each had been checked on its own (does a rider get back from it?) and none against the run beside it. A new check measures how much of a side trail only goes along beside the run, how straight it is, and how often it crosses.
- Now they swing over the run and back, and the run swings out the other way. The first tries were too sharp: test riders slid wide and hit the trees in the wedge between the two. About 120 m or more from one crossing to the next works.
- A trail that leaves over the wall of a banked bend needs that wall lowered, and then the wall no longer holds whoever stays on the run. Better to leave where the run is straight.
- Runs start with a steep first 25 m, small kickers have a landing that is higher and longer than they are, and groomed runs have about twice as much to ride. Doubling had to put things side by side: one after another there was no room left to land.

## The path first (31 December)

- Runs used to be laid out straight down the hill and bent afterwards. They wiggled, and none of them went anywhere. Now a run's path is drawn first, as a list of bends (where, which way after it, how long it takes), and the snow, the banks, the jumps and the short cuts hang on it. A corner that is too sharp is refused.
- How winding is a run? Turning alone misleads: a wiggle down one line scores high. So three numbers are measured: how much longer than a straight line, how far across the hill, and the longest straight. The old Gully turned 71 degrees every 100 m and was only 6% longer than a straight line. Its new route is 20% longer and goes 125 m across.
- Four runs have new routes, first as plain versions without a theme, to be ridden before anybody dresses them.
- Then somebody measured the jumps. A lip that rises 11 degrees on a 13 degree hill still points down. Research for real snow parks asks for a take-off above the horizon and a landing three times as wide as the lip, so the lips are steeper now and the hill falls away under the landing.
- Mistake: the last round was handed over without the test that looks for steps and flat spots in the snow. Two other sessions found six failures.

## Halfpipes that take you back (2 January)

The designer could not land a single jump in the halfpipes. Every one went over the edge and came down on the flat on top. The saved rides agreed: no flight longer than a second ended inside.

The walls were to blame. They leaned outward by 15 to 24 degrees at the top, so riding off the edge always carried a rider outward as well as up. Only a jump timed just right made up for it, and our test riders had only ever tried jumps like that. The walls now stand 84 degrees at the top, as good as upright, and the rider's legs push off the last bit of wall. In 58 test rides straight up and off the edge, all 58 came down inside.

The black ice on the walls is gone too. It is snow now, packed one step short of ice, and boards hardly mark it.

## Being worked on

- Trying riding together between two real computers.
- The last dark blots on shaded snow.

## The races, once somebody had raced them (31 December)

The four races were built from guides for real courses: long straights, rollers to pump, table tops. The designer rode them, and only the one with tight turns was any good. On the other three one could point it straight down the whole course, arrive at every jump far too fast and land on the flat.

Our test riders hadn't noticed, because they glide off a lip. A player presses jump. So we made two new ones: a racer who carves the course at the limit, and a diver who never brakes, each with and without the jump button. They showed it at once: every jump on every race came down about ten metres past its landing, as hard as a drop of five to ten metres.

- **Turns set the speed.** Every straight that isn't a jump is gone, and so are the rollers, as nobody can pump them. Walls run into each other, and racer and diver now reach most lips within a few km/h of each other.
- **A landing has to follow the flight.** A hill that falls away right behind the lip is worse than a flat one close to it: one drops onto it from high up. Now the ground stays up for ten to twenty metres and then turns steep, where the board comes down. A small search moves those points about in the game's own physics and keeps what lands softer. Most landings are now like stepping off something one metre high.
- **A wall that lets go into a steep face** is on every race. The designer had looked for it and not found it.

## Three harder races (31 December)

The boarder cross that follows the real guides got three harder ones after it, each with one idea. *Elbow Room* is nine tight walls that run into each other. *Double or Nothing* is cut right across three times: jump the gap, or pump over a bridge of soft snow beside it and lose half a second to a second. *Mind the Gap* has five gaps, up to 11.5 m, with no way round, and whoever falls in starts the race again. They are whiteboxes, only structure so far.

- The second one was first meant to be rows of big rollers to clear two at a time. A small program sent riders over them at four speeds, and nobody ever could: they took off from every single one, whatever they did. So the choice wasn't real, and it became a gap with a bridge.
- The bridge was as fast as the jump until its snow was left uncombed. Now the clock has a reason to like the jump.
- With the jump off to one side, riders who stayed in the middle hit the side of it. It has to reach past the middle, so that whoever doesn't choose gets the jump.
- Every gap can be cleared from a standstill 60 m above it. The one that couldn't lay 45 m below another, so it was made narrower.
- The first try in the real game cleared the first gap at 86 km/h, landed past the end of the slope and crumpled. The landings were measured for the speed of test riders, not for somebody who never brakes. They are half as long again now, steepest where the fast ones come down, and stand up to 94 km/h on Mind the Gap.
- The painted edges of the course hung down into the gaps like string. They stop at the edge now.

## Three tries at staying up (31 December)

Three experiments, off until switched on in the settings: landing on the tail or nose becomes a balance instead of a crash, the feet can level the board to the slope before a landing, and a hand can push off the snow when the rider is already going over.

- The first version was a trick: hold a foot down and the nose comes up. The point was something else, that far back on the tail is still balanced and not yet a fall. So it was built again as an angle that a landing can leave the board at, and the trick now falls out of the same balance.
- The body has a stance for it, studied from a video and made by hand: tall with wide arms when the board is a little up, and folded over past the end with a hand by the snow when it is nearly upright.
- Checking landings turned up something backwards. Pulling the front foot up made a downhill landing softer than pushing it down. With the new switch on it is the right way round.
- The hand was the easy one to overdo. It only ever carries weight, so it can't undo a caught edge, it costs speed, and the arm tires.

The second round came from a video of somebody riding slowly with remarkable balance, sideways on the nose for a whole second.

- What stopped our rider from doing that wasn't balance. Forward and back changed places halfway through a spin, so the hands that held the board up suddenly pushed it down. And two helpers that keep the board across, or whip the tail, took over in the middle.
- Measuring ordinary riding with the experiments on was the useful part. They had made it worse: the board stood up on bumps nobody asked for, and riders who sit back fell more than twice as often, or four times with levelling on. Now it takes feet and body together to stand up, and a test compares whole runs with and without.
- The board bends about twice as much when it is nearly upright.

## A tap that pumps (31 December)

The boardercross runs had rollers, but no way to pump them for speed. The designer's idea was to use the jump button: a tap lifts the legs for a beat and sets them down again, and only a longer hold is a jump. The same tap right at the touchdown stomps the landing. Under a tenth of a second it is a pump, up to three eighths of a second a small hop, up to a second a full one, and past that the rider sits back, bends the tail and pops off it.

- There is no speed bonus for a tap. A body moving up and down over snow that curves speeds up or slows down like someone on a swing, and that alone rewards a tap at the top of a roller and punishes one in the dip.
- The stomp came out of the same legs. If they have just begun to fold as the board touches down they can give with it, and if they folded too early there is nothing left.
- At race speed the first version threw riders into the air. The snow behind a bump drops away faster than a body falls. Folded legs now let the board follow it down until they are straight, and a tap a few metres before the top never leaves the snow.
- The ollie gets back just what it took to bend the tail, so a stiff board pops higher but needs longer to load.
- It worked, but nobody could have found the timing without being told. Now a good pump stands the rider up tall with a fan of snow and a crunch, and a bad one throws them back with their arms in the air and only a slap of the board.

## A busy day at the resort

**What.** Green runs now have about 30 people on them, and it thins out to two or three on a black. Two in three are larger than life: angry, panicked, frustrated, stoked, impatient, hungry, drunk or nice, and each rides the way they talk.

**Why.** The designer's favorite moment on the hill was a stranger flying past, yelling that they couldn't stop. It did more for the place than everybody being polite.

- Thirty people spread over a run still feel like five. They had to be packed closer around the player: about ten within 60 m ahead.
- The first packed runs were unfair, mostly because of people sitting in the snow after a fall. Now they scramble out of the way when somebody comes down at them.
- Mood reads from posture long before it reads from words. Arms in the air, a hanging head or a hand on the belly show from 30 m away.
## No more pointing it straight down (31 December)

The designer rode the seven whitebox runs. The winding ones were fun, but almost every jump sailed past its landing, and three runs could be ridden straight from top to bottom without a single turn.

- **The jumps had one cause.** They were sized for a rider who glides off the lip. The jump button adds six to ten metres, and by then the hill was flat again: a landing like a drop of 6 to 12 m. A jump in a level file can now shape the hill under itself (`drop`): gentle until just before a jumper comes down, then steep for long enough. The same riders now land like a 1 to 4 m drop on nearly all of them, gliding or jumping, at 45 to 90 km/h.
- **They aren't all rollers now.** Table tops, gaps, step ups and step downs, and a small one beside most of the big ones.
- **Everything is narrower**, about three quarters of what it was.
- **Crossroads, Hang Time and No Take-Backs are new from top to bottom.** Bends run into each other the whole way, and the second way down is the first one mirrored: where the run swings right, it swings left, so the two keep crossing. A scripted rider who does nothing used to get down. Now none of twelve does, on any of them.
- **The ride logs settled what speed to build for.** The designer's own rides cross a lip at 65 to 85 km/h, faster than the scripted riders that jumps were sized by, and lose 4 to 7 km/h in the last second before it.
- **Squeezing an old run only goes so far.** One got a quarter narrower without trouble. In the others even the best scripted riders started to fall, because their bends and landings were drawn for the old width. They stay until new routes replace them.
- **The longest run got a new route**: six stretches that each ride to their own beat, and eight ways off it that come back somewhere else. It is a fifth longer than a straight line down; the old one was a twelfth.
- A mistake on the way: one bracket too many kept a reworked run from loading for a whole version. Our riders had been sent down a simple slope in its place, and passed. Riding the real one showed that its way beside the river hardly worked either. Now a test reads every level file and rides every way on every new run.
- Side ways that swing far inside a wide bend can't work: the hill follows the run, so there it folds up into something much steeper. Within about 50 m they ride well.
- A mistake on the way: the first try at the second ways had corners in them, and hardly any test rider got through. Letting a small script try different swings and widths fixed all sixteen in a few minutes.
## Woods as thick as at Lake Tahoe (31 December)

The designer grew up riding among the trees at Tahoe and found ours sparse. Counting said the same: 100 to 180 trunks a hectare beside our runs, against 340 to 620 in surveys of the woods round Lake Tahoe. Now it is about 435 beside the big mountain's groomed runs.

- The trees go by the distance to the nearest run, not by fixed places, so the woods close up again by themselves when a run is moved or narrowed. From 90 m out nothing was added.
- A tree run has no marks, so its line is the gap in the trees. Nothing is planted between a rider and the track 20 m ahead, and the track is in sight as often as before.
- The cost is light: on some runs a tenth or more of the snow that used to lie in the sun is now in shade.

**Park Avenue again: jumps that aren't rollers, and metal that bends.** The designer liked its street and disliked its jumps: all alike, and every one overcleared without the jump button. Two reasons. The sizes came from scripted riders at 10 to 14 m/s, while a real good rider arrives at about 20, and a landing of 5 m can't catch that. Now table tops, gaps, step ups and step downs stand side by side and share one landing of 42 m or more that gets steeper as it goes. Boxes and rails can swing, hump and slope down as a landing.

- The first curvy boxes had black holes in them. In a hard bend they lean almost 30 degrees, and their low side had sunk into the snow. Now a bend lifts itself.
- A log that lies down the hill, scattered by chance, had landed where the street and the alley cross. A third of the test riders ended there, and it looked like the new jumps' fault.
- Thicker woods from another branch arrived the same night and closed in on the side lanes, so those got wider.

## Jumps between trees that nobody could land on

**What.** The jumps in the tree runs got sharp lips, five kinds (kicker, ledge, gap, table top, step up) and landings 19 m long.

**Why.** The designer said they were all rollers and flew far past every one, without using the jump button. The test riders had called the same jumps fine.

- The test riders came at 27 to 34 km/h, the designer at up to 52. At 50 km/h a rider flew 7 to 9 m, and the landings were over after 5 to 10. Every jump is now flown at 30 to 70 km/h, and the landing test asks for 18 m that go on downhill.
- Making a landing longer was easy. Finding room for it wasn't: the lines bend every 15 m or so, and a straight landing ran into the trees outside the next bend. The lines are now straightened behind some of their bends.
- Higher lips stopped slow riders dead on gentle ground: on one line 22 of 24 test riders stalled below a step up. Jumps are lower there now.

## Race courses that are turns all the way down

**What.** All four Boarder Cross runs were laid out again. Turns follow each other with nothing between them, each one a berm that takes up four fifths of the run, on a track that is narrower there. Between some of them lies a shelf: level snow, then a drop. Each has one row of rollers to pump.

**Why.** The designer rode the first three and liked them, but hit the knuckle on every jump, and found the turns too far apart and the banks only at the edge.

- The knuckle had a surprising reason. In 15 of 16 jumps the button was let go 0.15 to 0.5 s before the lip, so the hop was half over by the time the snow ended. The test riders had always timed it perfectly. Now they let go early too, half of them with a small hop, and a script moved each landing until all of them came down softly.
- The first version of those landings was still too long. Replaying a stiffer board at the designer's real speeds showed that most hops came down short. The far side of most jumps stood higher than the lip, so a short hop landed on top of it. It's lower and closer now, and the script counts metres short of the steep part, not only how hard the landing is.
- With the first try at the new berms, not one test rider in 24 got down the three tight courses. Two changes fixed most of it: turns that swing 12% less far across, and 6 m of snow below each shelf before the next wall begins. Making the walls longer or steeper hadn't helped.
- On every level drawn along a winding path, the lines meant for the jumps had been painted somewhere else, some of them up the wall of a turn. They were the one thing that wasn't moved along when the path was laid. Seen only once the game itself showed it.
- Lower lips made the turns behind the jumps easier, not harder: the first softer landings were longer, which gave riders too much speed for the next wall. Riders who missed one flew over its top into the trees.
- Black teeth stood on the lip of the first gap. A painted line that lies too close to a sharp edge hangs over it, and the part that should clear the snow gets lifted by metres. It lies 70 cm back now.
- Pumping now pays by itself. Four rollers, half a metre high and 13 m apart: tapped near each top, a rider comes out 4 km/h faster than one who does nothing, and never leaves the snow. Tapped in the dips, they come out 6 km/h slower. There is no bonus in the code, only the rider's weight.
- A never-braking rider still gets down Elbow Room only every second time. That is on purpose.
## Hard drops, and bank to bank to bank

**What.** All four Boarder Cross runs have hard drops now, where nearly level snow ends at a sheer edge 1.6 m high. Each has one stretch of six or seven walls in a row, a new one about every 36 m, with no straight between them.

**Why.** The designer liked the jumps, the landings and the steep drops, but saw no real edge anywhere, and no place where one goes from bank to bank.

- The turns already touched each other. What felt like a straight was the time in which one wall faded out and the next one grew, about 30 m of it. Letting both happen within half the distance did more than moving the turns.
- Tight turns had thrown nearly everybody before. This time they swing less far to each side, 33 degrees and not 44, and the wall above the first one is longer. Nearly all the good test riders get through.
- A drop onto an even slope lands harder the faster one comes. So the hill behind the edge starts shallow and steepens the way a rider falls.
- On two runs a rider who never brakes fell 30 m below the drop, each time. The landing wasn't the fault. Two slightly flatter turns above it cured it.
- The small shelves, liked as they were, turned out to be the hardest landings of all. Their steep part was 7 m long, and every rider flew over it onto flatter snow. Now it starts gently behind the edge and goes on for 27 m, and a landing that felt like a jump off a 5 m wall feels like one off a chair. The price: riders leave a shelf faster, so the turns behind them had to grow.

## Somebody to race

- The race courses had a clock but nobody to beat. Now a beginner, a middling rider and an expert start beside the player, on the same physics, with no help when they fall behind.
- At first nearly all of them fell into the first gap. It looked like bad riding. The real reason: four boards side by side at the start, and every bump between two of them counted as a crash. Now a shoulder bump in a race is only a wobble, and nearly everybody gets down.
- They also set off pointing at the middle of the track, which is where the player stands. Only a test that compared their direction with the player's showed it.

**Kenny's Cliff.** A 9.5 m cliff with a cornice, built so that a backflip has time to come round. The first version was a lone boulder. Now it is one of five cliffs along a ridge, with a chute on either side and waist-deep powder below. That much snow threw every test rider over the nose, until the game learned that light powder doesn't hold a buried nose back. The chutes, meant as the easy way, first threw every rider who was still turning at the top. The test riders had missed it, because they always leveled out in the air.

**Snow off the board.** Jump out of deep powder and a cloud of snow now streams off the board through the whole flip. The deeper the snow at the takeoff, the bigger the cloud, so a groomed jump throws almost nothing. Kenny's Cliff got knee-deep powder right up to its edge for it. Waist deep looked like the obvious choice, but then a backflip let go a meter early sank back into the snow before it ever left the cliff.

The first cloud looked like an explosion. The board wasn't to blame: the lip of the cliff broke off under the rider and threw a plume up at 24 m/s. Now that is only a thin veil. What the board sheds is painted as mist instead of brush marks. It starts narrow at the back of the board, then widens and thins out along the path. The first version hid the rider completely from the player's own camera, so the mist between the two now thins out.

- The size of the cliff mattered less than the snow around it. The first run-up rose toward the edge and ate the speed. The first landing was too shallow and too hard. Now it is about 45 degrees, for longer than the fastest rider flies.
- At first the cliff came last, after half a minute of steep riding, and people sailed off it at 80 km/h, far past the soft snow. But the jump it is meant to be is a slow one: roll up at about 10 mph, clear the rocks, drop. So now it comes first, right after the start. At that speed a backflip left a tenth of a second to let go of the jump. Half of that was our mistake: past the edge the game drew the cliff's face on upward, and heads hit it in empty air. Now a flip let go anywhere in the last meter and a half comes round.
- Then it got a kicker on its edge, 30 cm high, as if a few amateurs had dug it with a shovel. That little heap took a good metre per second from riders who had only five, so the hill above had to give them more.
- In the first tests everybody who simply rolled off the edge fell on landing. The hill was fine. The scripted riders did nothing in the air, so the board came down level on a steep slope. Real riders lean forward to match the hill, and once the test riders did too, they rode away.

## Skills runs: one lane and no way around

**What.** A new kind of run with much less freedom: one lane a few meters wide, with an edge or a wall beside it and a break to jump every couple of seconds. The first is "Single File": a shelf along a wall, a slot with walls on both sides, a row of blocks, rocks to weave through, and a narrow snow bridge beside one of the jumps. The model was a film of a rider on a built course of that sort, read frame by frame.

- Speed is what makes a narrow lane fair. At 70 km/h nobody got down the first version. Nearly flat decks with the steepness kept for the landings hold it at about 50, and then the same lane works.
- Scripted riders who start at the top never found the worst fault. Put back after a drop, they were too slow for the next break: from 4 of the 16 places nobody ever made it. A test now drops somebody off every few meters of it and checks that they can ride on.
- The designer then sailed through the rocks without turning once. We had only asked whether riders got down, never how little they had to do for it. Measured, one dead straight line ran 406 m, over seven breaks, to the finish, and a pro who never turned, jumped or braked had the best time of all.
- Rocks didn't fix it, because there was always a line past them. Bending the lane did: every break is now halfway through a swing from one side to the other. The longest anybody can go without touching anything fell from 21.6 to 4.1 seconds.
- In each bend the short way has a price: a log to hop, a rock, or slow snow. Our pro can't win by always going short, and always going wide costs a second or two. The best run mixes them.

## A tree run copied from a film, second by second

**What.** Tree Run is now seven big banked turns with trunks at arm's length, and a kicker back onto the open run.

**Why.** The designer sent a 33 second film of a real tree run: this, from beginning to end. We had been adding more and tighter bends for weeks.

- We measured how far the picture pans between frames. The real run has 7 turns in 28 seconds, each held for 2 to 4. Ours had a bend every second or two that swung about 11 degrees to a side. The real ones swing about 50.
- Bigger turns were not harder. The track runs across the hill, so riders go slower. A wider packed floor and a gentler hill helped the test riders most, and standing trees further back helped less than we thought.
- The banks looked fine in the pictures. Measured, most were a few centimetres high.
- Then all the other tree runs got the same turns. On the big mountain half the riders simply stopped at first: a line that crosses a gentle hill is nearly flat. Now the turns are smaller where the hill is gentle, and more test riders get down than before.
- Laying the lines again had quietly moved three groomed runs by up to 177 m. Comparing the old map with the new one showed it.

## Photographers beside the run

**What.** Somebody with a camera stands below the big cliff of Kenny's Run and takes your picture as you jump. At the finish the game rides the last meters for you and lays the pictures out to look through and save.

**Why.** The designer remembered white water rafting trips, where photographers wait at the good spots and sell you the picture at the end. It also gives people something to share, and there was never anything to do after the finish line anyway.

- A photographer needs two things: a list of what has to be in the picture, and a sense of timing. The game works out where the jump will go the moment the board leaves the snow, and waits for the point where all of the rider stands out against the sky.
- The first spot was right at the edge of the landing, as close as possible. It was also in the way of everybody who took the easy way round. Further off with a longer lens the angle is the same and nobody has to ride around them.
- The first pictures were upright, like a phone's. The cliff is wide, so to fit all of it the rider became a speck. Square ones show the rider a quarter larger.
- In Unreal the first picture had a black sky and none of the ink. The engine leaves the whole look out of a picture that is taken only once, unless the camera is told to remember what it saw.
- With the whole cliff in it, the rider is still only about 70 of 1,440 pixels tall. So the photographer presses twice: the wide one, and a moment later a close one of the rider alone.
- The close one showed what nobody had seen in the wide one: after a slow jump the rider was half behind the snow that hangs over the edge. That snow is only painted, so the photographer didn't know about it. Now they do, and wait a little longer.
- Then eleven more runs got them, one to six each: at jumps, at the hardest point of a banked turn, and below a chute as the rider shoots out with the snow they threw up behind them. Green runs have none, because nothing there is worth a picture. A tool looks for the spots with test riders, and somebody still has to look at every picture.
- About one in three of the first pictures had a black band across it. It was the photographer's own gloves, held up in front of the lens.
- Three photographers stood exactly where riders come through. They were clear of the riders the tool had sent, but not of the next ones. A test now rides past every one of them.
- In the real game another rider filled the front of two pictures. Photographers now wait until nobody is between them and you, and if that takes too long they don't press at all.
- The designer's verdict on the first close pictures: a good jump, but it could be anywhere. It can't be just the rider, it has to be the rider in relation to something else. So the close ones are gone. Every picture of a jump now takes in where you left the snow and where you'll land, and every carve the line you cut and a tree, a rock or a lift beside it. With nothing of that in view they don't press. Most of them had to move further down the hill, to where both ends of a jump can be seen at once.
- The first pictures from the real game showed what the tests had missed. Dropping off the cliff slowly, the rider brushed the rock, so the photographer took that for the landing and cut off the snow below. And nobody ever got the sun, because all of them stood downhill, looking up, with their backs to it. A few now wait uphill and look into it. The designer's next rule of thumb: would the picture be good with nobody in it? Spots that were only bare snow are gone.
- In one of those pictures a few birds happened to fly past the cliff, and the designer loved it. So three jumps are lucky places now: in about a third to a half of the rides, ravens go up off the edge as you jump, an eagle glides by behind you, or a bear sits in the snow below and watches. They aren't painted into the picture. They're on the hill, and the photographer only makes room for them. At two more jumps we took them out again, because a cliff hid them from the camera.
- A ride shows five pictures at most, the best ones. And the game asks where to save them instead of choosing a folder itself.

**Pulling in, stretching out**

- A skater pulls their arms in to spin faster, and that is conservation of angular momentum: the closer the weight is to the axis, the faster it has to go round. Flips in the game already followed it, but the body hardly showed it, and in a flat spin the speed never changed. Now a rider who hurries a spin or a flip folds up, and one who holds it back stretches out.

## Two people on a couch

**What.** Split screen on a TV with wireless controllers. PS5, PS4 and Switch Pro controllers can be read over Bluetooth now, not only on a cable, and two different kinds can play together. `TV.bat` starts the game over the whole screen.

**Why.** A laptop on a table is a poor way to show somebody a game.

- Over Bluetooth a PS5 controller starts out sending a short version of what it knows, until somebody reads a certain setting from it. Everything sent to it needs a checksum, or it is ignored without a word.
- Controllers used to be counted: the first was Player 1's and the second Player 2's. When the first ran flat, the second became the first, and both players lost theirs at once. Each is known by its own address now and goes back to whoever had it.
- A Switch Pro trigger is a button, and this game is all about pressing a little or a lot. It borrows what the keyboard does: tap to add a little, hold to add more.

## Going straight was the best way down

**What.** The four Boarder Cross courses have narrower tracks, bigger swings, and slow snow inside some of the turns. The test riders got harder too: a run is now judged by a rider two levels better than its sign.

**Why.** The designer noticed that on a course full of banked turns the quickest way was to aim straight and ignore them. If one answer is always right, there is nothing to decide.

- We measured every run with a rider who touches nothing, one who takes the shortest line, and one who follows the turns. The shortest line won on nearly all of them. On one course a rider who hardly leaned got down 12 times of 12, and faster than everybody who turned.
- The reason was plain geometry: the track was almost as wide as its swings, so a nearly straight line fitted inside it. Obstacles and slow snow alone didn't change that. Narrower and wider swings did.
- Then the slow snow became useful. It lies inside some turns and not others, so the short way is right in one and wrong in the next. For the best rider we can build, inside, middle and outside now come out within a few percent.
- That rider tries about a dozen ways on every 0.4 seconds, rides each of them in its head, and keeps the best. It is the first of our test riders who knows what lies behind the next bend.
- Then seven groomed runs got the same. Making a run narrower closed the doors of its side ways: the wall of the run stood across them, and on one of them nobody of 48 got through. Now a run keeps its width where a side way leaves and comes back.
- Ricochet got swings a third bigger. A rider who never brakes used to get down it 24 times of 24 and now never does, while the average one still manages 16.
- For weeks we had eased runs until an average scripted rider got down. That was the wrong goal. A run should be possible and hard, and something to get better for.
- The slow snow inside some turns was a choice nobody could see: white on white. Grey patches looked like tree shadows, and plain black dashes like confetti. Short brush strokes, thin at both ends like the cuts boards leave, show from about 40 m.
- The black runs, Easy Street, Sidewinder and the big mountain's groomed runs went through the same. Their lesson: a slow patch has to swing with the run. As a straight box on the map it slowed the riders who followed the bend more than those who cut it. And slow snow on a flat stretch is a trap, where whoever stops can't start again, so how slow it may be now goes by the flattest spot under it.
- It didn't last. The designer rode it and asked what that chopped snow beside the banks was supposed to be. A bad line has to look like one, so now rocks lie there. Black ice would read as well, but inside a bend nobody could hold an edge on it, not even our best riders.
- Rocks put at the tightest spot of each turn threw every rival. So now a script sends sixty to a hundred riders down without any, looks where each turn is ridden, and puts the rocks just inside of that. Two smaller traps: three rocks with room between them made a pocket that whoever fell in couldn't leave, and a rival who got up above a rock rode straight into it again.
- Then a harder rule: on a hard run nothing may be the easy way down. A small tool sends careful riders down every lane and counts who arrives. No Take-Backs had let nearly all of them through. Steeper and narrower wasn't enough. What did it were open pits beside the turns, and then every shortcut needed its own difficulty as well. The first version hid the pits: on ungroomed snow the game paints no lines, so nobody saw the edge that ends the ride. Hard is fine, unseen isn't.
- The big mountain's runs follow the fall line, and narrower bends would have moved every tree and sign. Instead they lie a little aslant, now to the left and now to the right, as real ones do across a hillside. It helped the clock more than the hands: the shortest way gains 1 to 5% now on most of them, not 5 to 10%, but on the greens a board still glides for 7 to 19 seconds before anybody has to steer.

## An installer that is also the updater (1 January 2027)

- Friends got the game as a zip, and every new version meant another zip and another folder. Now one file installs it, and the same file run over an older version replaces that one.
- The hard part is what not to touch. The game keeps saves and players' own levels in its own folder, so "delete the old version" would take them too. Each version therefore leaves a list of its files behind, and the next one deletes only what is on that list. A level of ours that the player has changed is kept beside the new one.
- Before the game was ever packed this way, a pretend game went through it all on a Windows machine at GitHub: install, play, update while it is running, go back to an older one, uninstall, install again.
- Riding together needed both to be Steam friends. Now the host gets five digits, and whoever types them is on the same hill.

## Opening the mountain bit by bit (2 January 2027)

**What.** A new player used to get forty runs, every lesson, every mission and five boards in the first minute. Now there are three easy runs, and the map says what opens the next three. Each run has two goals, Fast and Clean, and after every ride there are three ways on. Whoever can ride already takes one hard run, and if they get down it most of the mountain opens.

**Why.** Too many options end in picking none. And a list of things to tick off is a chore, while a heap of things to do is only a sandbox. The fun is in between.

- The first plan had three goals for each run, the third for style. Nobody could say how to measure it or explain it in a line, so it went. Fast and Clean already pull against each other.
- "Three ways to progress" was first read as three ways to open each run. It was meant for the whole game: one clear condition per run, and always about three things worth doing.
- The goal times are measured, not guessed: a careful test rider has to miss them, and a good one has to make them.
- Before boards became a reward we sent 16 test riders down the runs on each of the five. No board wins everywhere. The race board is 5 to 15% faster, and on one narrow ridge run only 4 of 16 stayed up on it, against all 16 on the first one. But a board that is quicker nearly everywhere still makes the pick dull, so it comes last: it goes to whoever wins the hardest Boarder Cross, and its best times are a list of their own.
- A pretend player who takes a different kind of thing each time got stuck after about 20 rides. After a lesson the game only ever offered the next lesson, and a run on the big mountain ridden a second time had no end. Both only showed because the test played 90 rides in a row.

## Two courses from two videos (1 January 2027)

- The designer sent films of a very narrow slopestyle course and of a pump track cut from blocks of snow. We went through both a picture at a time and kept their order and their spacing.
- Rails had to cross holes, and ours couldn't: metal stood on the snow under it, so it sank into every gap. Now it stands on the snow as it was before the gap was cut. A rail can also lie at an angle, and then it has to be met at that angle.
- Our best test rider failed at those two rails for an hour, and we nearly made them easier. The rider was at fault: it stopped steering six meters before every gap, to come in calm. Steering right up to the metal, it got over both eight times of eight.
- Two walls in a row turned out to have three answers: crawl over, lean forward over the top, or fly the lot. Too slow rolls back, too fast hits the second wall. Nobody planned the lean. It comes from the physics.
- On the pump track a tap right before a gap was the worst thing to do, because a pump keeps the board on the snow. So the taps go on the rolls and the hops over the gaps. The slope was then set to where a rider who never pumps runs out of speed halfway.
- Whoever stood still between the two walls could never get out. On these courses somebody who stops in a dip is now put back.

## Story runs that can't be pointed straight down (2 January 2027)

- The designer won one of the story's runs without a single turn. Our test riders had never shown it, because they follow the middle of a run and turn where it turns. So there is a new one that looks for the laziest way down. On that run it went 700 m and 30 seconds without touching the stick.
- Bends on open snow don't help, since a player cuts straight across them. What helped was trees on the inside, and swings clearly wider than the run itself.
- A wall to ride up stood beside easy, flat snow, so nobody rode it. Now the floor beside it breaks away. The first test riders all fell in: they braked on the wall and slid off it. They had to be told what a wall is before they could show whether it can be ridden.
- Ten new trees made one run look far easier in our numbers, 75 to 100%. There were now enough of them for the test rider to take the whole run for a forest and ride it in its careful style. The run hadn't become easier at all.

## The copies were straight (2 January 2027)

- Single File got "a fantastic fantastic run". The two courses copied from videos didn't: they went straight down all the way, because the real ones do. What makes a real course hard to ride isn't always what makes it good to play.
- So both kept their features and got a new lane. Each bend has its outside raised into a bank, and the lane heads the other way after it. On the pump track the rolls now lie in the bends.
- Our test rider said the new lane couldn't be ridden. It was wrong again: when two ways down looked alike it kept the one that missed the rail, and threw the other away.
- On the first new version the rider who did nothing but follow the middle got nearly to the end, because every rail lay exactly in the middle. Moving them 80 cm aside ended that.

**A stomp that nobody could see**

- A well-timed tap at a landing already had its own pose: the rider sank in and stood low. But every big landing folds the legs, and deeper than that, so the two looked the same. An animation has to be compared with what the player sees without it, not with standing still.
- Now a stomp shows in how the rider comes out of the landing: straight up, arms out level, steady. Too early or too late look wrong in their own ways, so the timing can be learned by watching.
- The ride logs also showed a bug: a button let go in the very step the board touched down counted as no tap at all.

**A rail where leaning did nothing**

- "We slide off way too easily." Measured, it was worse than that: full left, full right or hands off, the rider left the rail at exactly the same spot. No edge works on metal, and the lean had never been wired to anything else there.
- Real riders lean the other way, which tips the board over the rail and brings it back. The ride now does that with a small push, and with nothing that holds anyone in the middle.
- The first version also let the feet steady themselves too well: a rider with no hands on the pad stayed on bent rails they used to slide off. Most of that came out again, so that the lean is what saves you. The wavy boxes, loved for making you lean, were left exactly as they were.

**Barrel rolls, and a pump as big as the racers do it**

- Spins and flips were already wound up with the stick while jump is held. Now the triggers, which set the edges, wind up a roll. Riders nearly always leave a lip on an edge, so that edge doesn't count, only what is squeezed on top of it.
- No new code was needed in the air. A roll is a flip about another axis, so leaning to hurry it or hold it back worked at once. Landing didn't: a few degrees too far over the nose can be ridden out, a few degrees over the edge can't, unless the rider catches it with a lean.
- Pumping a roller now folds the rider right up and then stands them tall in the dip, where they would otherwise be at their lowest. On flat ground a tap looks like what it is: a low, wide stance that steadies them a little.

## You aren't always the most interesting person here (2 January 2027)

- A mountain full of people can still feel empty if they only ride. So now things happen between them: a stranger pulls another one up, friends pose for a picture with a flash, a teacher leads five small children, somebody fools about on the lift, drops into deep snow and shouts that they're okay a second later. And a few jokes every skier knows from the internet, all acted again with our own voices.
- Each is rare, and none comes twice before the others had their turn. A surprise that happens on every run is scenery.
- The best one depends on sound alone: somebody far too fast shouts from behind you and finishes the sentence far ahead. Real physics made that shift too polite, so these voices bend more than they should.
- Two people beside the big jumps yell at you to send it, and they watch how it ends: wild for a landing, a groan for a crash.
- What went wrong: the camera flash was counted by every test and seen by nobody, because its triangles faced away. The friends rode apart as soon as the player came near, because that is where people switch to the full ride physics. And once a second class arrived while two pupils of the first still sat in the snow, so the same children were on the hill twice.

## Adding to these notes

When something notable is finished, add a few lines to the chapter it belongs to, or start a new one: what, why, what went wrong, and the commit. Mistakes are the most useful part. This repository is public, so leave out names, accounts, prices, folders on anyone's computer and the places hidden on the mountain.
