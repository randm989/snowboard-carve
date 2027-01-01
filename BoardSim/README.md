# BoardSim

The edge and balance physics for the game. `core/BoardSim.h` is one C++17 header with no engine dependency, so the same code runs in Unreal, in the tests and in a browser test page.

## How it works

The rider is an inverted pendulum on the board. Gravity, the sideways force from the snow and a limited balancing effort act on it. Falls come out of that sum:

- **Washed out:** more lean than the edge can hold.
- **Over-edged:** more edge than the lean can match, which throws the rider to the outside of the turn.
- **Caught edge:** the board slides sideways onto its leading edge.

- **Crumpled:** the legs could not absorb a landing or a bump.
- **Collided:** the ground rose faster than the board can ride over: a tree, a big rock or the side of a box.

Give `step` the hill as well as the ground under the board, and the nose and a fallen body meet walls too, not only the middle of the board. The player's ride does. The other riders use the cheaper form without it.

The matching lean depends on speed as well as edge, because the same edge pulls harder when you go faster. `State` reports `balancedLean` and `strain` for animation, camera and rumble. The values in `Tuning` were chosen for feel, not measured.

## Twist and slip angle

`Input::twist` is one foot pushing while the other pulls. It has to beat the friction under the base, so on a flat board on snow it does almost nothing. Lean and an uphill edge put weight behind it and lift the base clear, and then it pivots the board. An edge that is cutting resists it. On slippery metal the same sums let a flat board spin.

Where the weight sits along the board changes that. Over the front foot, the tail comes off the snow and the back leg swings it round, so neither the base nor the edge holds it: a flick turns the board about 60 degrees in 0.3 s, on a flat board too. Let the edge off as the board comes through straight, or it catches. Over the back foot a twist does about half of what it does evenly weighted, but the raised nose meets bumps first and takes about half of them. The feet decide it, by pressing with one and lifting the other (`Input::feet`, the right stick's up and down or I and K), and leaning the body over one adds about a third. `BoardSim::overFoot` says how far the weight has gone, and it moves with the stick, never in a step.

The body and the feet are quick (`leanSpeed`, `edgeTime`, `quickFeet`). The board weighs next to nothing beside the rider, so most of a change of lean is the feet sliding it to the other side: about 0.2 s for the edge and 0.3 to 0.5 s for the body. The stick is where the body should be, not where it is: `leanTarget`, `pitchTarget`, `feet`, `twist` and `shifty` are where it has got to. `follow` moves each one there with a top speed (`leanSpeed`, `foreSpeed`, `feetSpeed`, `twistSpeed`, `airTwistSpeed`) and needs `getsGoing` to reach that speed and to stop, so a stick thrown from side to side turns no one round on the spot. More than about 0.12 s of it makes quick turns and the big park harder. The twist on the snow gets going faster (`twistGoing`), because `Helper` steers with it and starts to swing about when it answers late. What the rider can absorb (`balance`) has nothing to do with it.

The rider absorbs a tenth less on a slow board (`slowLess`), up to `slowFrom` and fading out by `slowTo`: a board that moves can be steered back under you, one that hardly does can't. To see how much room a change leaves, count the leans that stay up at a fixed edge and speed.

An edge that leads a slide trips the board only once it has dug in, over `catchDigs` metres of sliding sideways (`State::dug`). Before that it drags a little (`catchLight`). Every change from one edge to the other sets the new edge while the board still drifts a little, and with the full grip at once that was a near fall in each turn. A board that slides sideways at speed digs in within a tenth of a second, so real catches are as they were.

The slip angle is the angle between where the board points and where it goes. Below `gripAngle` an edge cuts and turns the board. Past it the edge breaks loose, and by `skidAngle` it only scrapes, with less grip and no turning, so all of its force slows the rider. A stop is just that: twist across the hill, then use the uphill edge and lean with it.

`State::travel` says which end of the board leads. It does not change while the board is sideways in a stop, and waits for a neutral lean, so a held stick never reverses its meaning.

## Jumping

`Input::jump` is a button held and let go. Held, the rider gets down (`State::coil`) and a twist turns the shoulders against the board (`State::wind`) instead of turning the board. Let go, the legs push for about 0.12 s, which presses the board down that much harder, and the body comes undone against a board that the surface holds. Where the board leaves the ground, `leaveGround` adds whatever the legs and the body have put in by then, so a jump let go too late at a lip is a smaller one, and one let go in the air is none.

**In the air** there is nothing to push on, so what the rider turns in all stays as it was at the lip. `moveInAir` lets one half of the body turn against the other. The twist stick turns the board up to 66 degrees while the shoulders go the other way (`State::shifty`), and it comes back when the stick does. A lean is held up by circling arms, which slowly tip the board and the rider that way: 37 degrees a second at a full lean along the board, 23 to the side. A body that was already going over at the lip keeps going (`State::overFore`), so leaning just before it does more. The twist that wound up a spin counts again only after the stick is let go (`State::spent`). Off the last jump of the big park, a slight lean forward lands within about 10 degrees of the landing, against 24 without any of this.

On the way up something steep (from `wallFrom`, all of it from `wallAll`) the legs aim the push (`aimAlongWall`). Square to a halfpipe wall it would throw the rider far down into the pipe. Instead it is only as much away from the wall as leaves `wallClear` of drift, `wallRise` of what is left goes up, and the board turns in the air so that it points along the way it comes down, nose or tail first, whichever it has time for. Wound up shoulders spin it their own way instead. Without a jump, a rider who comes over the edge still lands on the flat on top.

A full hop is 0.4 m high and 0.48 s long. All the way wound up it is a 180, landing slide included, and the same turning goes on for longer off a kicker. Winding up right spins left; `Tuning::windBack` turns that round.

**The left stick winds up**, because the right thumb holds the button. While jump is held on the snow, `StickLean` passes the stick's sideways push on as `Input::twist` and keeps the lean and the forward weight where they were at the press. A lean that was already there does not wind anything up; only pushing further, or letting go and pushing again, does. After the jump, a stick still held over does not count as a lean until it comes back, or until the board has been on the snow for a moment. The twist stick, A and D, and Q and E all wind up too. In Beginner nobody winds up.

In all this the physics only sees `Input::twist`. Lean and edge do not change a jump yet, but they still decide the landing. Soft snow swallows some of the push, and metal gives the feet little to turn against. `State::hopped` and `State::spun` say afterwards what the jump was. `tests/test_jump.cpp` checks it.

**Which way is forward in the air** is a way in the world and not on the board: `StickLean` puts it in `Input::toward`, and `State::arms` and `State::over` are turning speeds about axes that a spin does not take along. Before, a lean turned round with the board, and in a full spin leaning forward for a second tipped the rider 0 degrees in all. Now it is about 33, spinning or not. Scripted riders who set only `Input::lean` and `Input::fore` still lean on the board.

**Flips** are wound up like spins, with the same stick pushed up or down (`Input::flips`, `State::bow`), and go the other way: up for a backflip, down for a front flip. `Tuning::flipBack` turns that round. The stick counts from 0.7 of the way up or down (`StickLean::flipFrom`), and a flip widens the dead zone to the side, so only near the corners is it both. The whole rider turns about the middle of the body (`flipAbout`), which flies on as it was, while the board goes round it. `State::swung` is how far that has carried the board, and the camera leaves it out. Wound up all the way it is about 290 degrees a second. Leaning the way the flip goes curls the body up, up to about 450, and leaning against it stretches it out, down to about 105, so a full flip takes from 0.85 s and can be stretched to fill well over 2. However late before the lip the button is let go, the flip is a whole one; only the hop is smaller. Somebody who is still upside down near the snow comes down on their head (`flipHead`).

**A tap pumps** (`Trials::Pump`, a switch under New features, on by default since the Boarder Cross runs have rollers to pump; `Tuning::pumps` is 0 without it). Let go within `tapMost`, 0.1 s, the button is no jump: the legs come up for a beat and go back down (`State::beat`), about 0.6 s in all, without leaving the snow. The speed comes from the curve of the snow alone (`pumped`): a body that moves toward the middle of the curve speeds up, as on a swing, and one that moves away slows down. So the legs have to fold over the crest and straighten into the dip after it. Tapped within about 2 m of each top, three rollers give 2 to 6 km/h; tapped in the dips they cost about as much, and on an even slope a tap does nothing.

**Held longer, the time says which jump it is** (`State::held`), all under the same switch:

| Held | What it is | On the flat |
|---|---|---|
| under 0.1 s | a pump, no jump | 0 |
| to `hopMost`, 0.5 s | a small hop, with `hopPush` of the push | 0.1 to 0.2 m |
| to `tailFrom`, 1 s | the full hop, the same as before | 0.4 m |
| longer | an ollie: they sit back and bend the tail (`State::tail`) | 0.6 m |

What an ollie adds is what it took to bend the tail, half its stiffness times the bend squared, given back over the second half of the push, so that the board leaves the snow about when it would in a full hop (`tailSprings`). A stiff board takes longer to bend and gives more: 0.66 m after 0.4 s, against 0.54 m after 0.16 s on the soft one. Off a lip onto a 27 degree landing the ollie carries only about half a metre further than the full hop, and that about a metre further than the small one. The bend counts only on the snow, and is gone a moment after leaving it. The menu keeps the switch as it was left (`GameUi::save`); the others start afresh each time.

The first 0.1 s of a longer press fold the legs like a tap. Whatever that did to the speed is taken back once it is no tap (`State::owed`), so getting down for a jump in a dip costs nothing.

**A pump also keeps the board down.** At race speed the snow behind a crest falls away faster than the body does, and a rider who does nothing flies off it. Folded legs let the board go down after the snow (`follows`) until they are straight, so a tap from the top to about 4 m before it stays on. Later than the top is too late. Rollers of 0.5 to 0.7 m, 13 to 16 m apart, can be pumped at 50 to 100 km/h; steep ones only 10 m apart give next to nothing at the top of that.

**How well it was timed shows**, so that a rider can find the moment without being told. `State::worked` is the speed the tap has brought so far, and `State::timing()` what that is worth while the legs push, 1 to -1. Nothing of this touches the ride.

| | Body (`tapped` in `RiderPose.h`) | Snow (`Snow::taps`) | Sound | Controller |
|---|---|---|---|---|
| It pays | knees up, then tall over the front foot, arms thrown down | a fan from both edges | a crunch | a knock |
| It costs speed | knees up, then thrown back, arms in the air | none | the board slaps | a faint flutter |
| A stomp | sinks in, then stands wide and low for half a second | a burst all round | landing and slap at once | a heavy knock |
| An ollie | sits back, board curved up off its tail (`pops`, `curls`, `loads` in `BoardFlex.h`), springs straight (`snaps`), nose up for a moment (`hangs`) | as any jump | a knock from the tail | none |

**The same tap at a touchdown is a stomp** (`stompOn`). Legs that have just begun to fold give with the landing and still have all their way to go, so they carry `stompHolds` more, 25 percent, which is a drop 1.6 times as high. Folded up too early they have nothing left to give, and the landing is the usual one. For a second after it the rider can be further off balance (`stompWide`). Up to 0.12 s late it still steadies, but no longer softens the hit. `tests/test_pump.cpp` checks both.

## Pushing along

Out of speed on the flat, the player pushes the lean stick forward (W on the keyboard). The rider reaches back, opens the back binding, puts that foot down in front of the toe edge and pushes like on a scooter. When the hill ahead can carry the board, the foot is stamped back in and the ride goes on. There is no button for it. While `State::walks()` is true, `pushAlong` in `core/BoardSim.h` makes each step in place of the ride: no edges, no balance, no falls, and the stick goes forward and steers as seen from the camera (`Input::toward` and `ahead`, filled in by `StickLean`).

- **It starts** after 0.35 s nearly at rest with the stick forward, on ground that would not start the board by itself. Somebody who stands or side-slips on a real slope is there on purpose, and nothing happens. In a hollow it starts however steep the sides are, because the hill leads nowhere (`hollow`), and beside a trunk or a wall of snow the stick may point any way, since they often face the tree.
- **It tops out** at about 3.4 m/s, and is a slow step by step climb on anything steeper than about 10 degrees, which is what gets them up the side of a tree well. The foot never lets them roll back. In front of a trunk they stop.
- **The foot goes back in** once they go faster than `clipSpeed`, 2 m/s, down a hill whose next 12 m give back what the snow takes and never rise more than 0.3 m, and the way is free for 5 m. So the side of a well is no reason to strap in, however steep. For a moment after that the rider balances alone, as after getting up, and a trunk only stops them. In deep snow they start off sat back, which keeps the nose up. The stick that was held for pushing eases in as a lean to the side, and leans them forward only once it has been let go.
- **The body** is `Animator::push` in `core/RiderPose.h`. The empty binding stays on the board, on bones of its own at the end of `RiderBones.h`. A rider model from before them takes its binding along on the boot.
- **A bump** into something at less than `bumpSpeed`, 3.5 m/s, only stops them, on the board as well as off it (`bump`).
- Dials: `pushAfter` to `footIn` in `Tuning`. Switch: "Push when you're stuck". `tests/test_push.cpp` puts somebody at every spot of every level that holds a board, and checks that they get going, and at the foot of trees all over the open mountain, where they have to get out of the well.

## Hands

`Input::handLeft` and `handRight` are L1 and R1, or V and N. They are the rider's own hands: riders stand turned toward where they go, so the left one is on the left of the way they travel in regular, goofy and switch alike, and the physics needs no stance.

**On the snow** the hand on the low side (`handOn`) reaches down as the lean grows from `handFrom` to `handAll`. With its weight on the snow (`State::handDown`) it pushes back against a lean that is too far for the edge, up to `handHolds`, so with a light edge a rider can hold the stick at about 1.0 before going down instead of 0.8. They also lean up to `handLean` farther, and the hand slows them a little (`handDrag`). It is no help against an edge that throws them the other way, and the hand on the high side does nothing at all. Soft snow gives way under it (`handSinks`).

**In the air** it takes hold of the board. The front hand takes the heel edge and the back hand the toe edge, and both at once is allowed. A grab changes nothing about the jump or the landing.

`reachOut()` in `core/RiderPose.h` moves the body for both, and a fall lets go of both. `Snow::comb` draws the thin trail and the small kickup, called from `rider::tumble`, so other people's hands do it too. The hands travel in a `Moment`, in two spare bits, so ghosts and friends show them and old ghosts have none. `Trials::Hands` switches it all off. `tests/test_hands.cpp` checks it.

## Tryouts: balancing on the tail, levelled landings, a hand that saves

Three experiments, each off until switched on under New features (`Trials::Ends`, `Level`, `Saves`; all their dials are 0 in `Tuning`, so the ride is unchanged without them). `tests/test_tryouts.cpp` checks them.

**On the tail or the nose.** The board can stand up on one end (`State::reared`, rad, positive on the tail). It gets there when a landing leaves it tipped (what is left of the angle to the slope after the knees have given), or when the feet lift one end while the body is over the other. The feet then stand on that end alone and can press only a little either side of it, so the lean does the balancing: a body too far in brings the board down, one too far out goes over. Past `rearMost` it is a fall as before. A board on its end turns freely, has half its edge and heaps up less snow; in soft snow the end sinks instead. `Animator::onOneEnd` draws it: up to about 30 degrees they stand tall with arms wide, and from there it blends into hips out past the end, chest folded over and one hand by the snow.

It stands up only for a rider who asks with both feet and body, or who is already past what the feet can bring back (`rearLate`), and `State::poised` says which. Bumps, brakes, a tail whip and sitting back in powder leave the board on the snow. For somebody who didn't ask, it drops as soon as the body is back over it, without throwing them the other way. The test rides whole runs with and without the tries and compares the falls: ordinary riding must not get harder.

Turned across on one end, the board stands on its edge. The right one holds it there, the wrong one doesn't. `State::stood` keeps forward and back the same way round while the board spins, `rearHelps` lets the body follow the sideways pull, and `Helper` lets the whole twist through for as long as the stick keeps turning. Half a turn on one end rides away switch. A full turn on one end mostly still ends in a fall for Expert on the tail and Medium on the nose.

**Levelled landings.** What the feet have turned the board toward the slope in the air (`levels`) is taken off the change of slope that the knees have to take up on landing. Turned the wrong way, it changes nothing. Without the switch the feet's tilt is undone at touchdown and a pulled-up front foot is even the softer landing downhill, which is backwards.

**A hand that saves.** Going over to the side, the hand there pushes the rider up again, and going over backward either hand does (`saves`), up to `handSaves` and only while the arm lasts (`State::arm`). It slows them. It holds up weight and nothing else, so it fades to nothing for a rider thrown by a caught edge or by more edge than they leant against.

## Snow pile

A board sliding sideways heaps snow against the side that leads. Snow arrives as fast as the board slides and spills away in its own time, and shoving the heap takes more force the faster it has to move. So a slow slide carries a small heap for ever, and a fast one is tripped almost at once. No catching speed is written down: it is wherever the push outgrows what the rider can balance, about 3 m/s on groomed snow for a rider who does nothing.

Running along the board's length clears the heap, because the raised tips ride over it. Tilting the leading side up lifts it clear, so a fast sideways slide needs the trailing edge set. `State::pile` reports the heap, signed by side.

## Balance strength

`Tuning::balance` is the sideways upset a rider can absorb, and the one number to turn for how forgiving riding is. A rider working their lean or feet is `braced` and has all of it. In soft snow they have more, because the snow on both sides of a sunk board steadies it (`cradle`). One who does nothing has only `reflexes`, which fade with speed, so an idle rider glides down an even slope but is knocked over by the first bank.

## Speed

`Tuning::pace` (`ridePace`, 1.25) is how fast the ride runs against its slope. The hill, the snow, the board and flight work in the ride's own time, which passes that much quicker than the clock; the rider's feet, body and balance stay in real time. So every speed is 1.25 times what plain gravity gives, while lines, grip in g, jump arcs and stopping distances stay the same and only take 0.8 as long. Design shapes with 9.81 and pace 1. `State` is in real units outside `step`; `unhurried(state)` gives it in the ride's own time, for anything that reasons about edges and slopes at a speed.

**Top speed.** From `fastFrom` (130 km/h in real speed) on, the wind and the snow hold back more and more (`fastWind`, `fastSnow`, in the air too), so a rider straight down ends up at about 116 km/h on 20 degrees, 138 on 30 and 145 on 40. (Josh asked for 20% more than the first version, which began at 95.) Below that nothing is different, which keeps the jumps of the big park as long as they are. There is no clamp anywhere. `Surface::flies` says how much of that a ground has: all of it on every run, none on paths and pieces that may turn over (`surfaces::pressed`), whose snow is pressed hard, because a loop needs all of a rider's speed.

**No harder past 55 km/h.** The same edge used to turn the board harder with the square of the speed, and from about 55 km/h that was more than the snow can hold: the board swung round, broke loose and caught. `BoardSim::radius` is the turn an edge draws, and past that speed it widens so that the push stays the same. Pilots, helpers and the triggers ask it too, so use it in place of `sidecut`. A twist into the turn (`pushesOut`) still tears the edge loose, which is how to brake. Switch for both: "Steady at speed".

**Legs** give way at `legLimit`, 10.6 g: a drop of about 4.7 m onto flat, firm snow.

## Surfaces

Snow, ice, metal and rock share one set of equations. A `Surface` is four numbers: `glide` (friction along the board), `scrape` (friction sideways), `hold` (how well an edge can sink in and push) and `loose` (how much of it a sideways board can plough up). There is no metal case in the code. With `hold` at 0 a tilted board has only its scrape friction to push against and stands on one edge, so the rider loses their footing and the feet shoot out. Ice is a blend of groomed snow and metal, made with `mix`.

## Levels

`core/Courses.h` lists the levels in the order a rider should meet them, and turns each into height and surface functions that the host samples under the board. A level is only numbers: `core/levels/*.h` fill in a `Layout` (`core/Layout.h`) with pitch, line, banks, tilt, woods, ice and park pieces, all read by one set of equations. To add a level, add a `CourseId` at the end, a file in `levels/`, a line in `levels[]` and its run on the trail map in `TrailMap::site`.

**Runs wind.** Real runs are rarely straight shots (Josh, 2026-12-25), so nearly every level ends with a call to `Layout::wander`. It takes a curve of how far the whole run lies to one side at each height, and moves the run and all that stands on it along that curve. `line` stays what it was: the turns within the run. Where the run crosses the hillside it is made wider and steeper by as much as the way got longer, so it rides like before, and `dig` says how far it is levelled from edge to edge, as a cat leaves it. Jumps, boxes, pipes and lessons need it straight, so keep the curve level there. Finish on the right, where the lift is. `Layout::crossing` adds another trail that parts from the run, crosses it between two bends and joins it again; call it after `wander`. `test_levels` fails a level with a straight line down most of it, except for the first hills, the parks, The Impossible and The Fold. On the open mountain `TrailFinder::winding` lays the groomed runs out in long bends, and the ground has the last word on how far each goes.

**A run that is mostly bends.** `Road` in `Layout.h` lays a run out as legs, each with how many metres along the road it begins, which way it heads (degrees off straight downhill) and how long the bend into it is. It gives `wander` its curve, and `road.x(s)` says how far down the hill a spot `s` metres along the road is, so that things can be placed by how far somebody has ridden. The Mine Road goes up to 66 degrees across the hill, Ricochet up to 43. Give `wander` a last argument of 1 there, or the hairpins get corners. What scripted riders needed: a gentler pitch going into a hairpin, a wider bend, and a wall on its outside.

**Runs that rest.** `resting[]`, below `levels[]`, holds levels that no menu shows: Falling Leaf, Long Carve and Cat Track, the straightest ones, taken out for the two above (Josh, 2026-12-28). They still build, and tests ride them. To bring one back, move its line up into `levels[]` and give it a run in `TrailMap::site`, and mind the limit of fifty runs in `test_mountain`.

**Runs like real ones.** A run drawn from numbers comes out too clean: parallel edges, even bends, snow as flat across as a table. So a new run starts from real ones (Josh, 2026-12-26), except where it is meant to be supernatural:

1. Describe the run in a sentence or two: how steep, how wide, what grows beside it, what it feels like.
2. Search with that description for real runs like it, and take two or three.
3. Look at them: photos, the trail map, the trail's line on OpenStreetMap, aerial pictures (USGS National Map), and the ground itself (USGS 1 m laser scans).
4. Note what isn't regular, and put that in.

Measured that way, as mean pitch, how much the pitch swings along the way, and mean sideways lean of the ground, in degrees:

| Real run | Pitch | Swing | Lean | Used for |
|---|---|---|---|---|
| Riva Ridge, Vail | 15.7 | 2.4 | 4.6 | Top to Bottom, Sidewinder |
| Lodgepole, Vail | 12.7 | 3.0 | 5.1 | Long Carve |
| Lodgepole Gulch, Vail | 11.0 | 2.9 | 3.9 | The Gully |
| Gitalong Road, Vail | 7.1 | 2.9 | 5.4 | Cat Track |
| Goat, Stowe | 21.6 | 3.9 | 9.3 | Goat Path |
| Outhouse, Winter Park | 19.4 | 3.7 | 7.6 | Knuckles |
| See Forever, Telluride | 7.8 | 7.0 | - | High Wire |
| Ridge Run, Heavenly | 9.3 | 3.7 | - | High Wire |
| Toll Road, Stowe | 6.6 | - | - | The Mine Road |
| Switchback, Stowe | 13.2 | - | - | Ricochet |

Ours leaned 1.6 to 3.4 degrees before and lean 1.7 to 3.5 now, still less than half as much as real ones: with more, scripted riders slid off the narrow runs, and the flatter runs got spots to get stuck in. The edges and trees are where the change shows. On real runs each edge goes its own way, a direction holds for 100 to 400 m and then turns by 20 to 50 degrees, and trees are left standing in islands.

`Layout::wild` puts this in: `edge` is how far the woods stand back here and there, on each side by itself, with small firs along their front; `across` and `along` are the ribs and swells of the ground; `clumps` leaves a few trees together out on wide stretches (off where a mission or a rival needs the room); `luck` picks another version. `Layout::islands` leaves an island with a way round it. The ground stays as it was near jumps, boxes, pipes, side trails, the start and the finish, and gets calmer where the hill is nearly flat, so that nobody gets stuck. Small changes of `luck` can decide whether scripted riders get down Goat Path, so run `test_levels`, `test_sideslip`, `test_board`, `test_camera` and the missions after changing one.

`rolls` in `Layout::wild` lays benches along the run, each 34 to 68 m long and ending in a crest with a short steeper drop behind it. From the board the snow then ends at a crest close ahead and the run comes back into view far below, as in photos taken on real groomers. It keeps clear of jumps, side trails, rivers and whatever else was built to be ridden, and of the shelves under open edges.

**Under the chairlift.** `Layout::overhead` puts the top of the lift that far to the right of the start instead of beside the run, so that the lift passes over it; the bottom stays beside the finish, where people get on. Its towers stand on the run but off the line, solid, and its chairs hang higher. Knuckles is built round it: the curve given to `wander` keeps the run under the cable through both fields of moguls. When you move either, look at where the towers land, since one 6 m off the line held up riders who slid into it.

**Goats that show the way.** On Goat Path a `Sight::Goat` stands by every cliff, on the rock at the end where the way round is, so keep one there when you move a cliff. A goat put where a boulder is stands on top of it (`Scenery::climb`), and nobody can bump into it. Where the run goes along under its two walls of rock, `wander` must cut it only a little into the hill (`dig` 0.3): cut in more, riders shoot across it into the wall.

**Something to look at.** The green and blue runs each have something of their own to come across (Josh, 2026-12-27); the black ones are left to their difficulty. `Layout::sights` places them, with `off` as metres to the right of the line; the shapes are in `Scenery::sightShapes()`, and `Course::show()` clears the trees round them and makes solid what a rider could hit. Three things learned by looking:

- The haze takes most of the ink beyond about 200 m, so even a balloon has to hang closer than that.
- A sight belongs where the run points at it some seconds before, usually on the outside of the next bend. Beside the line it is out of the picture by the time it is near.
- `Layout::brinks` opens a long view over a cliff, and the view opens however low the drop is. A high cliff is `lost`: whoever goes over is put back on the run (`Lost.h`). An edge that leads back up by itself stays under about 4 m, or riders who have the beginner's help are thrown (`test_helper`) and slow ones are held against the rock when they steer for the run too soon (`test_levels`).

**Ways beside a run.** "The Long Way Down" (`core/levels/LongWay.h`) is 3.4 km of mellow run with ten other ways down beside it. `Layout::ways` lists them: where each parts from the line and comes back, its middle, half its width, its snow, and whether it is `carved` as a tree run. No trees grow on them, a signpost marks where one parts (leave `sign` off for one to notice), and `Course::wayAt` says which of them a spot is on. `GameUi` shows a way's name the first time and counts them on the level's card. `Layout::treeWay` makes a whole tree run in one call: it winds along a middle line, plants a trunk inside each bend and more on both sides, and adds the small jumps (`hops`). Set `pitch` before calling it, because steeper ground gets longer turns. `Layout::side` makes a level wider than the usual 45 m to each side, and `besides` lays soft snow off the runs. A way leaves best where the run bends away from it: one that has to climb the run's bank stalls everybody. The steepness is the same all the way across, so what a jump needs for its landing the run beside it gets too. `test_levels long-way` sends an expert down every one.

**Ridges, and falling off them.** High Wire (`core/levels/HighWire.h`) runs along a crest. `Layout::brinks` opens a side of a run: `deep` metres down over `face` metres. A narrow face is a cliff with rock on it; a wide one is a slope to ride, and a way beside the run leads back from it. With `lost` nobody comes back from down there, and `Layout::notches` cuts a gap right across the run, to be jumped from a `flowJump`. Whoever goes over such an edge or into a gap is `Course::under` the run. `core/Lost.h` sees that: the host calls `Lost::step` after each step of the ride, `RideCamera::letGo` instead of `update` while `on()` so that the rider drops out of the picture, covers the screen by `fade()`, and puts them at `back()`, a little above where they left the run, with the clock still going. Beside such an edge the camera moves up and back by itself, or the drop could not be seen. `tests/test_lost.cpp` rides off the cliff and into the gaps, measures the speeds that clear them, and checks that whoever is put back can.

**Frozen rivers.** `Layout::rivers` sinks a river into the hill (`core/River.h`, `core/levels/FrozenRiver.h`). Each is a list of places its middle passes, with half the width of the ice, how far the banks reach and how deep the ice lies: a bank of 3 m is a wall, one of 11 or more a ramp to ride. The ice is the same mix of snow and metal as anywhere else, and a `Patch` of snow lies on top of it. The river is cut out after everything else, so a jump simply ends at its bank. Its bed keeps half of the hill's slope from side to side. Let it cross aslant with the ramp at the lower end, or whoever drops in under a kicker has no way out; `test_river` looks for that and rides every ramp.

**What the signs mean.** Josh's rule (2026-12-28):

| Sign | Slope | Riding |
|---|---|---|
| Green | mellow | anything on it is safe to explore |
| Blue | steeper | easy ground, and what stands on it is there for fun |
| Black | 28 to 33 degrees in its steep parts, with a breather between them | steep and hard at once: never groomed, narrow, winding, with rocks, trees, moguls and cliffs that can be ridden round |
| Double black | 34 to 40 degrees | steep, hard and dangerous: a crack across the whole run (`Layout::notches`) that has to be jumped, and chutes or ridges that take real skill |

So a groomed run is never black, however steep, and a mellow line through the trees isn't either, however tight. On The Mountain `TrailMap::grade` goes by the same slopes. The degrees are from what ski magazines call black (28 to 33) and double black (from 34, and 39 to 45 for the hardest).

A crack needs three things to be fair: a run up that eases off to 18 to 20 degrees, a landing of 31 to 37 degrees that starts at the far edge and eases out after 20 m, and firm snow there. With a sharper break in the slope everybody lands leaning too far back and falls 20 m later. `tests/test_lost.cpp` rides each one from a standstill to flat out.

`Layout::pillows` are boulders under more than a metre of powder, for steep ungroomed ground (Bottomless has the stack). Nothing in the ride knows of them: `Surface::depth` is that deep on top, so the nose dives unless the rider sits right back, for the second it takes. The boulder drops off under a round brow, and the next one below is what they land on. `tests/test_pillows.cpp` checks all that. Leave a way round, and keep trunks off them.

`Layout::cliff` stands a band of rock across part of a run with a boulder at each end to show it from above, `Layout::boulder` is one solid rock, `Layout::moguls` a field of bumps, and `Layout::hem` plants trees close along both sides of the line. Scenery draws the rock. The usual scripted rider brakes by swinging wide, for which such runs have no room, so `test_sideslip` rides them instead: carefully, on the uphill edge, and once straight off every cliff.

Each level should need the movement it teaches. `tests/test_levels.cpp` sends scripted riders (`tests/Pilot.h`) down each one and fails if the expert cannot finish or a rider who does nothing can; Bunny Hill is the exception, as a place to glide. Give it a level's key for a closer look. `tests/test_sideslip.cpp` rides Falling Leaf entirely sideways. `test_board` checks that nobody can get stuck on the line.

## Levels from files

Players make their own levels as text files in `Levels/`, and `Levels/HOW-TO-MAKE-A-LEVEL.md` is written for them and for the language model that helps them. That page is the reference for the format.

- `core/LevelFile.h` turns a file into a `Layout`, the same numbers that `core/levels/*.h` fill in, so nothing after it knows the difference. `core/Json.h` reads the text. Neither ever throws or runs anything from the file. All mistakes are said at once, with their lines.
- They live in `ownLevels()` in `Courses.h`, with course numbers from `firstOwn` (1000) on. Those numbers depend on the order of reading, so saves go by the key, `own-` and the file's name. `standing(id)` says whether a level can be ridden.
- `AGENTS.md` at the top of the repository leads a player's AI there, with design tips, and `CLAUDE.md` points to it. `SnowboardCarve.Build.cs` puts both into a packaged game, beside `Levels`. Whoever makes a zip also copies them to its top folder.
- **Whiteboxes** are level files with `"whitebox": true`: only the structure of a run, to be ridden and judged before it gets a theme, scenery and fine tuning. They have a part of the run list for themselves (`Rating::Whitebox` is only that tab), wait for nothing in the story, and count for nothing. As files they can be changed while somebody rides them. One that is fun becomes a header in `core/levels/` and gets its theme there. `test_own_levels Levels/<name>.json` writes the report without the game.
- `core/LevelCheck.h` sends the scripted riders down, also into every side trail on purpose, and writes the report. In Unreal, `LevelFolder` watches the folder, reads a saved file again, and does the check on another thread. `Ride.bat -level=sawmill` starts on one. The browser page has the levels that were in the folder when it was built.
- **A new shape in `Layout`** needs a line in `LevelFile::lay`, with a range that can't break the hill, one in the guide, and one in `tests/levels/everything.json`. A change that gives an old file another hill needs a new `format` number, with the old one still read.
- `tests/test_own_levels.cpp` rides High Wire from a file and compares it with the built-in one, and breaks files at random. `test_own_levels <file.json>` prints a level's report without the game.
- Left out so far: ribbons of snow in the air (`Layout::paths`), the cabin, and snow walls to blast through. With friends elsewhere, nobody can ride these levels, because the others don't have the file. The two halves of a split screen can: the hill goes from one to the other by the level's key (`Together::ownRun`), as each half counts its levels itself.

### Changing a level by talking

For development. `Talk.bat -level=sawmill` starts the game with `-live` and, beside it, `Talk.exe`. Pause anywhere on a level that is a file, hold T (Triangle on a controller), say what to change and let go. The hill changes behind the pause menu, and the ride goes on from the same spot. Built-in runs can't be changed that way.

- A saved level is rebuilt where the rider is, with or without `-live`, for whoever rides alone: `Standing` in `core/Live.h` finds the same place on the new hill, and after a fall a spot 4 s ahead of it. That spot is also saved, so going back to it tries the new bit again. It waits until the game is paused, or the rider is down or finished. In a split screen the ride still starts over.
- `Source/SnowboardCarve/LiveEdit.h` is the game's end, and lists the files in `Saved/Live` that the two share. `LiveRide::tell` puts into words where the rider is and what stands around, in the numbers of the level file.
- `Launch/Talk.cs` is the other end: it records, has whisper.cpp write down the words on the same PC, and hands them with the picture to one Claude Code that stays open. That one can read the game's folder and write `Levels/*.json`, nothing else. What the game says is wrong with a file goes back to it. `Launch/talk.md` is what it is told; change that to change how it works.
- The first start fetches whisper.cpp and its model (490 MB) into `Saved/Live/whisper`, and signs Claude Code in if it isn't. `-model=` and `-effort=` of `Talk.exe` trade care for speed.
- `Saved/Live/before` has every version of a level from before a change, and `log.txt` all that was said. The changed file in `Levels/` still has to be committed.
- Tests: `test_live`; on GitHub, `.github/workflows/talk.yml` speaks a sentence on Windows and checks what is heard.

### Pieces from 3D models

Works, but no page for players mentions it yet: it stays hidden until every mechanic works on such a piece. An entry `"models": [{"file": "loop-tunnel.obj", "x": 60}]` in a level stands a model that lies beside it on the hill. It can also have `off`, `up`, `turn`, `tilt`, `size` and `axes` (`"y up"`, the default, with -z ahead, or `"z up"`, with y ahead).

- `core/Meshes.h` reads the `.obj` (40 MB and 200,000 triangles at most) and answers rays, nearest points and what was cut away. What a face is made of comes from its material's name: snow, powder, medium, deep, chopped, ice, metal, wood or rock.
- Objects whose name begins with `cut` are closed bodies in which there is no hill, for tunnels and ditches. A line in the file (`l`) is a way along the piece. The game's test riders steer by it (`core/Guide.h`), because they have no eyes.
- The board rides the triangles themselves: `Course::beneath(State)` looks along the board's own up, so a loop or a ceiling needs nothing special. `Ground::apart` says that something isn't the hill, and so keeps no tracks.
- Whatever asks for a height by x and y alone still gets the hill. Ask `Course::under(point)`, or `Course::spatial()` for whether that matters.
- `tests/test_meshes.cpp` rides a loop into a tunnel, made by `tests/LoopPiece.h`. `test_meshes write Levels` puts that level and its model where the game finds them: `Ride.bat -level=test-piece`. `tests/stress_meshes.cpp` tries extremes: rails, all surfaces, low roofs, hard landings, broken files, cost.
- Objects whose name begins with `before` are there until the level's nearest dynamite goes off, and `after` ones from then on: a wall that is blown open, or a crater in a deck. `after-cut` takes something out of the hill as well.
- Ground that leans, rolls or folds is only drawn that way (`core/Fold.h`), and the materials do it, so pieces go along. Other riders keep clear of what they can't ride (`Course::walls`), but don't ride loops.

## Something every ten seconds

No groomed run should go on for much longer than ten seconds without something small to ride at, over or round. The pieces are in `core/Bits.h`: a `Bit` is a shape in the snow, with a surface of its own where it is rock or wood.

| Kind | What it is |
|---|---|
| Rock | a boulder the snow has drifted up against, a long slab, or two with a slot between: ride up, drop off the far side |
| Log | to jump: fallen, leaning, a stack of cut trunks, sawn short, two in a row, or snapped in the middle |
| Beam | to ride along: level, rising, twin, bowed, kinked, or a footbridge of planks |
| Lip | a small kicker: straight, skewed, with a step down or a gap behind it |
| Hip | a bank at the edge that throws you back toward the run |
| Knuckle | flat, then a short steep pitch to pick up speed on (`pitchOver`) |
| Hump, Rolls | a mound (round, long, two); three small waves (even, growing, staggered) |
| Ledge | a step of rock: straight, stairs, or a horseshoe |
| Spine | a ridge down the hill, straight or winding |
| Bowl, Pillows, Stump | a round hollow; soft lumps to bounce down; one stump or a row |
| Tunnel | 13 m under a knoll, with a kicker in the open behind it and a way past that on both sides (`tunnel`) |

`arch` stands two bowed birches or a rock arch over the run. `Bit::form` is the sort, and `BitChooser` never picks the same sort of a kind twice running. `Layout::breakUp` spreads the rest: never the same kind twice in a row, always with a way past, never where something was built already or a way parts. Call it last. The Mountain does the same for each groomed run when it is loaded (`Mountain::breakUp`).

- A kick is the slope at the lip, against the horizon. The hill falls away by 8 to 10 degrees and the legs soak up as much again, so what looks like a ramp throws nobody. A lip ends 29 degrees over the hill, the tunnel's kicker 33, a bank 20. The snow against rocks, logs and ledges goes on climbing to its end (`Bit::kicker`).
- At a walking pace (5 m/s) nobody balances over a lip without trying. From 8 m/s it is no trouble.
- A side that falls off steeply throws whoever clips it. All sides fade over a metre or more.
- Scripted riders ride over most of them but go round beams and tunnels (`Pilot::round_`).
- The number after `every` picks the order. When a level's tests fail after a change, try another one first.
- `test_bits` rides over every kind at 5 to 15 m/s and measures the longest quiet stretch of every groomed run.

## The mountain around a run

`core/Scenery.h` reads a course and lists what stands beside it: trees, rocks, fences, marker poles, shrubs and a moving chairlift, plus the land that rises beyond the hill's edges and drops away past the finish. Nothing stands on the run and nothing changes the ride. The shapes are made in code, with a grey for each corner that the ink pass turns to ink or paper. The browser page and Unreal draw the same lists. `casters()` gives the shadow map what throws a long shadow. `tests/test_scenery.cpp` checks it.

## Saving a clip

Create on a PlayStation controller, View on an Xbox one or G saves the last 30 seconds as a video in `Videos\Heelside\Clips`, sound included. Settings, Graphics, Clips makes that 15 or 60 seconds, or turns it off. It works during a ride, after a fall and from the pause menu; menus are not in the video.

- `core/Clips.h` decides which encoded pictures are kept, lines the sound up with them and turns the picture into a video's colours. `core/GameUi.h` has the button and the setting. Tests: `test_clips`.
- `Source/SnowboardCarve/ClipWindows.h` encodes on the graphics chip's own video encoder, through Media Foundation, and writes the .mp4. Without such a chip the processor does it at 30 pictures a second, and in a split screen each half records at 30. GitHub runs it on a real Windows (`.github/clip-check.cpp`) and looks at the file (`clip-look.py`).
- `RideClips.cpp` copies the window's finished picture off the graphics card without waiting for it. `ride.Clips=0` stops that, `Measure.bat` measures what it costs, and `-saveclip=20` presses the button by itself after 20 seconds.
- A clip is the ride as the player saw it. For another camera or slow motion, film the kept ride instead (`Film/README.md`).

## Photographers

People with a camera stand beside a run and take the player's picture, as on a rafting trip. At the end the rider coasts to a stop by themselves and the pictures come up in a row: left and right look through them, Square or F saves one to `Pictures\Heelside`, and every other button at the end still does what it did, so one press skips them.

- A run gets one with a line in its layout, `l.photographers.push_back({x, y, shows, x0, x1, y0, y1, passes, shape})` (`Photographer` in `core/Layout.h`): where they stand, the points that have to be in the picture, the box in which a rider is theirs, where they take whoever goes by without a jump, and the picture's width over its height. Place them clear of landings and trees, where the hill between lets them see what they show. `wander` takes them along. They don't count as a change to the run.
- `core/Photos.h` picks the moment. Once the rider is in the air it works out the rest of the flight and waits for the spot where all of them stands out against the sky, a little way off the lip; with no sky behind it, the highest spot. Then it turns and sets the lens so that the rider and every point fit. A fall there is taken too. At most 8 a run.
- `core/PhotoCrew.h` draws them: camera at the chest, up to the eye as somebody comes, a flash, and a cheer for a jump.
- `GameUi::drawAlbum` shows the pictures, as paintings called `photo0`, `photo1` and so on, which the host makes. In Unreal that is `RidePhotos.cpp`: one more look at the world, `ride.PhotoSize` pixels high, which stays on the graphics card until the finish. The browser page draws one frame for it.
- `RunOut`, also in `core/Photos.h`, has the rider once they are over the line of a run ridden freely. Not on the open mountain, in lessons or missions, or when practicing one spot.
- Tests: `test_photos`.

## Riding the lift

Glide between the ropes at the bottom of a chairlift, at any speed you could stop from, and it takes you up. Nobody has to stop first and nothing on screen says so. Cross or Space skips to the top once you sit; the lean and twist sticks look round. A ride that begins at the top of a lift sets no best time. Lessons leave the lift out.

- `core/Lift.h` is where a lift stands and where each chair, and each passer-by in one, is at a time. Everything follows from one clock, so friends see the same chairs.
- `core/LiftRide.h` takes the rider over: `step()` before each step of the ride, and the host leaves out its own while that says true. It also chooses the chair, shares it with a stranger or a friend, moves the camera (`look()`) and does the skip.
- Each course says where its lift goes in `core/Courses.h`, the open mountain in `core/Mountain.h`. The Impossible's is closed.
- To try it in the page's console: `rig.sim.rideToLift()` sends a scripted rider down a level and in. Tests: `test_lift`.

## Christmas lights

`core/TreeLights.h` picks the trees that wear lights in December: near the start, the finish and the lift, and in groups along a run. The numbers at its top say how many, and `woodsShare` lights the woods as well. `Look/bulbs.hlsl` draws a bulb. `core/BulbSpots.h` says where they hang on each tree model and is made by `tools/hang_lights.py`. To see them in another month, start the game with `-lights` or the page with `#month=12`; `-nolights` or `#month=1` takes them down. Tests: `test_lights`.

## The open mountain

`core/Mountain.h` is one mountain, 6 km long and 6 km wide, with nine groomed runs, 19 lines through the trees and over open snow, 72 places to find and about 560,000 trees. In the upper half the valley is in the middle, a powder bowl on the rider's left and a forest of giant trees on the right, with a pass over the ridge to each. They end on a broad shelf at 3 km. Below it lie four areas side by side. It is the course `CourseId::Mountain`, and everything comes from repeatable noise and one saved file, `data/mountain.bin`. Give that file to `theMountain().load` before choosing the course.

- **Finding the lines:** each one is the cheapest way down between two places, for a rider who wants a steady slope, likes hollows and avoids crossing a hillside. It then weaves in a rhythm that suits the slope. Trees grow close beside it, and one stands inside each sharper turn.
- **Carved runs:** between trees a line is a dug track, about as wide as one rider. It is open snow on the straights, as real tree runs are, and has a bank only on the outside of each bend. The tread is packed and lies 0.25 m below the untouched powder beside it (`surfaces::untouched`), which is how a rider sees the line. The firm snow goes on level under the powder, so straying means sinking in, not climbing a wall. `Look/worn.hlsl` draws the edge. Small jumps stand on the straights between bends, longer lines have more of them, and the line ends in a dip and a small kicker. Steeper stretches are chopped snow (`surfaces::chopped`), which keeps the ride slow enough for the turns. `core/TreeRun.h` holds the shape, which the Tree Run level shares, and `Mountain::carveRuns` works it out from the lines on loading, so it needs no room in the file. In the open bowl and the burnt parts a line stays worn snow, as below. Eighteen short ones (`planSides`) leave a groomed run, go through the trees next to it and come back out. Tests: `test_mountain`, and `test_levels tree-run`.
- **Tree runs lie beside a main run** (Josh, 2026-12-27): two minutes at most, about 30 m into the trees from a groomed run, with a way out to it about every 150 m. `glades` in `Mountain.h` lists 14, of which `kept::lines` keeps 13: which run, which side, about where and how long. `TrailFinder::glade` looks for the thickest wood near there with an even slope and no hidden place in the way. The ways out (`Mountain::cuts`) and the boulders are worked out on loading. Four groomed runs lead through country that had only long tree lines before. A line that moved stays in `former`, so the places beside it stay where they were. In a level, `Layout::treeWay` digs a tree run and `Layout::cutBack` a way out of it. A way out parts where the line turns away from the run (`findCuts`) and widens toward it, and the wood is thin there so that it shows (`openForks`); in a level `Layout::cutBack` does the same. Nothing in a tree run is marked, no sign, pole or paint (Josh, 2026-12-30): riders made it, not the resort.
- **Spindrift, the mountain's black:** a peak on the bowl's outer rim, all in `core/Peak.h`: the ground it adds, the line down it, and what the wind did to its snow. The top is scoured to ice and hard snow, a cornice hangs from its edge, up to 4 m high on the left and broken away on the right, and the blown snow lies in the face below, at about 31 degrees. Two bands of rock and two rows of boulders make a rider cross the hill. `tests/test_peak.cpp` asks that 70% of careful riders (`tests/Slipper.h`) get down, that hardly anybody does who never uses an edge, and that the cornice can be landed along its whole length. The usual scripted rider can't ride it. It is always a start on the map, as it stands over everything.
- **Junctions:** `Mountain::findJunctions` lists the five places where groomed runs part or meet. There the hill eases off and is groomed wider, nothing lies in the way, and each has a landmark of its own to tell friends about (`PlaceMaker::junctions`).
- **What makes a tree run wild:** a `Piece` (`TreeRun.h`) goes up and down in its floor every few seconds: a kicker, a ledge to drop off, a gap, a table top, a step up, three uneven humps, or a hollow in the bends between. Most hide what comes next, as in the films of real tree runs these were taken from. Boulders stand where somebody might cut a corner, but never where a jump comes down. The line rides like a boarder cross for one: every kicker has a sharp lip, and behind it the floor goes down at one slope for 19 m, wider than the kicker, whether somebody comes at 30 km/h and flies 3 m or at 70 and flies 17 (`shapeOf`, `fallsAway`). Only then does it come back up, so slowly that it still goes downhill. Kickers are lower where a run is so gentle that a slow rider would stall on them. On the mountain, `Mountain::roomToLand` straightens a line behind about every second bend, or there would be no room for that. The wood stands back a little from a landing, and that is all that tells of one. A line that leaves another run starts with a drop off it (`startAt`). `Weave::chaos` sets how much of it a level's tree run gets; 0 has small smooth jumps only.
- **A tree run laid by hand:** `Layout::treeTurns` lays a track turn by turn, each with the heading it ends on and its length, as somebody rode it. Tree Run is made like that, after a film of a real one: seven turns in 27 s, about 3 s apart, each held for 2 to 4 s and swinging from 45 degrees on one side of straight down to 45 on the other. `tread` widens the packed floor and gives every held turn a bank along its whole outside (`TreeRunShape::bigTurns`). Keep the seconds of the real ride and scale the metres to our speeds. Because the track runs across the hill, the hill under it has to be steeper than the track.
- **How thick the woods are:** `core/Thicket.h` adds trees between the scattered ones, here and on every level, up to what woods round Lake Tahoe have (340 to 620 trunks a hectare; ours had 100 to 180). It goes by how far a spot is from the edge of the nearest run, full to 55 m and nothing from 90 m on, so it follows when a run is moved or narrowed. Open country stays open, and on a tree run nothing is put between the rider and the track 20 m ahead. On a level it also leaves room beside the side trails, in the wedge where one parts from the run or comes back, and between the finish and the lift (`Course::kept`).
- **The shape of the land** follows real mountains. The bowl is what a glacier leaves behind: a steep round headwall cut by chutes, a cornice on its rim, a lake on its floor and two moraines with a canyon between them. Where its open snow ends, wind and drifts let trees grow only in ribbons. In the forest, avalanches have cleared straight strips that end in a fan. `country(x, y)` says how much of a spot belongs to the new country and leaves the valley as it was.
- **The lower areas** are one file each in `core/areas/`: a burnt forest, birch woods, ravines and old farm land. Each holds its own ground, forest, lines, places and shapes, as `core/Areas.h` explains. Build with `-DONLY_AREA=1` to 4 to work on one alone, and wear in only its lines with `lower 1` to `lower 4`.
- **Wearing them in:** `tools/wear_mountain.cpp` sends scripted riders (`core/TrailRider.h`) down each line, 9 to 70 of them. They use only stick, triggers and twist, through the normal physics. `Wear::press` packs the snow under them, levels it and moves some to the outside of the turn, so banks form by themselves. The fewer riders, the fainter the line.
- **The player's own:** `core/Tracks.h` notes each ride and presses it into the snow when the ride is over, so the ground never changes under a rider. The player counts as four riders, so a line shows after a few runs. Groomed runs stay smooth. The marks are saved apart from `mountain.bin`: in the browser's own storage on the page, and in `Saved/MountainTracks.bin` in Unreal. One ride hardly changes the ground, so `core/OldTracks.h` also keeps the look of the last eight as lines on the snow, each fainter than the next, saved in `Saved/MountainLines.bin`. They are never felt. A noted ride is a plain list, so friends who press the same rides in the same order get the same snow.
- **Signposts:** a sign stands where a line leaves a groomed run. `core/Scenery.h` has a plain one. A better model is kept out of this repository, because it may not be shared here: `BoardSim/data/private/signpost.shape`, made with `tools/pack_prop.py` and read by the page's build and by Unreal when it is there. `core/Models.h` lists the others that are kept there and what each stands in for, among them a bear and a hare (`core/Skin.h`) and ten people (`core/Person.h`): the five who talk in scenes, one for each kind of hat, and a child. They wear the greys of an `Outfit`, so few models make many riders, and `RiderFigure.h` goes on making whoever has no model and everybody past 65 m.
- **Places to find:** `core/MountainPlaces.h` and the lower areas put 72 of them beside the lines, such as a half-pipe, a hut and a frozen fall. They are worked out from the lines on loading, so they need no room in the file. A place may cut the ground, ice it, keep trees away, add things to look at (`Thing`, drawn by `Scenery`) and add things to hit or ride on (`Solid`). Finding one shows its name and marks it on the map.
- **Marks beside the runs** on the trail map: a check for one that was finished, and an ink blot for one whose design has changed since. `core/RunDesign.h` makes a number from what a level's `Layout` says, or from a mountain run's way, heights and bumps, and a finish saves that number as `done.<key>`. Nobody has to set anything: a change to a run's own numbers brings the blot, and riding it to the end again brings the check back. Words, how the ride feels and how trees are planted don't count, but a change to a `Layout` helper marks the runs it moves. A new part of `Layout` or of the structs in it has to be added there too, and the build stops until it is. For a release, set `tellChangedRuns` to false. Finishes from before 2026-12-29 are read from the best times and best rides, and compared with `earlierRuns`. Tests: `test_marks`.
- **The trail map** is the screen of `GameUi` where every run is picked: how hard it is across the top, the runs of that kind down the left, and the painted mountain with the chosen one lit up. The title and the pause menu lead there, and on the mountain Tab or down on the d-pad. `waysDown` lists the levels together with the starts on the mountain. The levels are hills of their own, but `TrailMap::site` gives each a run on the painting, so the game reads as one resort. `Mountain::drops` lists where a ride can start: the top, the groomed runs, the bowl, the lower areas and the lines found so far. The host asks `GameUi::drop` for the start on every restart. `tests/test_map.cpp` checks it. It is drawn like a resort's trail map: `core/TrailMap.h` says where a spot of the mountain lies on the picture and how hard each way down is signed, `tools/paint_map.cpp` paints the picture (`data/menu/map.png`) from the real ground and trees, and `drawMap` puts the runs, lifts, names and riders on it. Lifts are drawn a little further from their run than they stand. The painting holds no lines or places, so it gives nothing away. After changing the ground or the trees, paint it again; the commands are at the top of the tool.
- **What the mountain tells others:** `places` lists every place and line entrance with its position, size, interest and whether it is `found`; call `visit` wherever the rider goes. `terrainAt` says how groomed, steep, wooded, hard and busy a spot is. `treesNear` counts trunks. `quiet` lists clearings away from everybody.
- **What snowfall and wind leave:** `core/SnowShapes.h` shapes the surface round the trees. Where more than 0.21 m of soft snow lies, branches have kept the snow off the ground below them and a tree stands in a well, up to about 1.7 m deep. Where wind reaches (`windAt`), it has filled the well, dug on its own side and left a drift behind. Pillows lie over buried boulders on steep, deep ground. All of it fades out on groomed runs, on worn lines and where riders pack the snow. Nothing in the ride knows about wells: a slow rider stays in one because of its sides and the soft snow in it. The runs get wells round their trees too, where their snow is deep. The trees near the summit carry frost on the windward side, which is only drawn.
- **Riding them:** worn snow is a blend of powder and groomed snow plus a change of height. Nothing in the ride knows what a line is.

After changing the ground, the trees near lines or the wear, make the file again and test it, from the repository root:

    g++ -std=c++17 -O2 -IBoardSim/core BoardSim/tools/wear_mountain.cpp -o wear_mountain && ./wear_mountain BoardSim/data/mountain.bin
    g++ -std=c++17 -O2 -IBoardSim/core BoardSim/tests/test_map.cpp -o test_map && ./test_map
    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_mountain.cpp -o test_mountain && ./test_mountain
    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_tracks.cpp -o test_tracks && ./test_tracks
    g++ -std=c++17 -O2 -IBoardSim/core BoardSim/tests/test_lines.cpp -o test_lines && ./test_lines
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_shapes.cpp -o test_shapes && ./test_shapes
    g++ -std=c++20 -O2 -pthread -IBoardSim/core -IBoardSim/tests BoardSim/tests/test_peak.cpp -o test_peak && ./test_peak

With `peak` after the file's name, `wear_mountain` lays only Spindrift and the end of East Ridge, in seconds. With `glades` after the file's name, `wear_mountain` lays only the tree runs and the four groomed runs they need again, in about 15 seconds. With `lower`, `wear_mountain` keeps the upper half as it is and makes everything below the shelf again, which takes about three minutes. A plain run makes the whole mountain. With `beyond`, it keeps the valley's twelve trails and their snow from a file that holds only those, and makes the rest.

In Unreal, `MountainStream` builds the ground in tiles that get coarser with distance and plants trees around the rider. It is not a Landscape in World Partition, because those are made in the editor and this ground is computed. Nothing may change the mountain while tiles are being built: call `Hide` first and `Show` after.

`Scenery` adds the light, sky, far ridges and what stands at the places here. The shade map is left in full sun, and the trees near the rider cast live shadows instead. On the browser page it is the last level in the menu, or `#course=12`.

## Rider pose

`core/RiderPose.h` turns `State` and the inputs into a position and rotation for every bone, so the body always shows what the physics is doing. It only reads the simulation. There are no clips to disagree with it:

- **Riding:** lean, edge, twist, slip, load, strain, switch and air time blend continuously into hips, spine, head and hand targets. Those trail on springs, the feet are fixed to the board, and the scarf is simulated.
- **Scarf:** two tails of cloth in `hangScarf()`. The wind of the ride grows with speed: they hang when slow, trail at 30 km/h, and stand back and snap flat out, with gusts.
- **Speed:** `lowAt(speed)` in `BoardSim.h` is how far down into a careful crouch people go, none up to 3 m/s and all of it, 27 cm at the hips, at 15. It comes from ankles, knees and hips with the back fairly straight, and the hands go out over nose and tail. A rider at work also gets something out of it (`State::low`): bent legs let the board move under them, so a sudden sideways push reaches the body up to 0.4 s later. A steady one gets through in full, so lean and edge have to match as much as ever, and one who does nothing gets no help. Without it the same unsteady hands fell 3 to 6 times as often at 60 km/h as at 20.
- **The board** has camber at rest and springs back to it in the air. Weight presses it flat, and on edge it bows by the sidecut's depth times how steeply it is tipped, so its whole curved side meets the snow. `Figure::flex` is that bend in metres. The nose and tail bones turn about the middle, and the model is weighted to them in proportion to distance, which makes an even curve. `boardCamber` and `boardContact` must match the model.
- **The board is springy:** `core/BoardFlex.h` moves the nose, the tail and the twist each on their own, on top of `Figure::flex`. A sudden load slaps the ends up and they ring for about half a second, bumps lift the end that is on them, `State::press` bends the end that is stood on and rocks the board onto it, `Input::twist` twists it between the feet, and a skid makes it chatter, most on ice.
- **The body gives:** `core/BodyGive.h` hangs the hips, back, head and arms on springs driven by `State::load` and by the bumps under the board, so a landing goes through the legs, folds the back and then swings the arms. It reads the forces and not the landing, so snow that stops a fall slowly looks soft by itself. Neither file changes the ride. Set `Animator::lively` to false for other riders, which skips both.
- **Joints:** `core/JointLimits.h` is one table of how far a person's joints go, with the source beside each number, used by riding, the body's give and the ragdoll. A joint is free for most of its range, resists more after that and never passes the end. Riding, the feet are bolted down, so it is the hips and knees that move to give an ankle or hip room. Boots limit the ankles, and an arm's reach depends on its direction. `tests/test_joints.cpp` prints the worst angle at every joint over the rides, hard landings and every kind of fall, and fails if one is more than 5 degrees past the table.
- **Losing balance:** as `State::strain` nears 1 and stays there the rider fights for it. Turns and bumps push it past 1 for less than a tenth of a second, which hardly shows. Over the toes the hips go back and the hands and head go forward, over the heels the hands go forward, and the arms circle. It fades again if the ride is saved, so it is also a warning the player can read. When the lean is past the limit, still growing, and less than 0.45 s from a fall, the hands leave the circling for the snow in front of the face, or behind the hips. That takes about 0.3 s, so a quick fall lands before they get there. None of it changes the ride.
- **Falling:** the moment a `Fall` starts, `core/Ragdoll.h` has the body: twelve jointed parts with weight, strapped to the board, that start with the pose and speed of the ride and then hit, slide and tumble on the real ground. So the way balance was lost throws the body by itself. The muscles only try to help, and `protect()` says with what: at walking pace the fall is caught, on hands and knees forward or on the seat with the hands behind going back. The faster it is, the more it is a tumble, with both hands behind the head, the elbows squeezed together in front and the chin tucked, curling to roll, then going loose. They have limited strength and a hard hit stuns them. `instinct()` sets how much of each a fall leaves time for. Once still, the rider breathes, then lifts the head to look about. Riders with `limp` off, such as others far away, play a short keyed sequence instead, which costs next to nothing.
- **Call `holdBack` with the ride after `update`:** the ride follows the fallen body, so the camera does too, and a rider getting up is moved and stood up there. A fallen body goes round trunks, never through them. At rest the snow holds it still.
- **Getting up:** set `State::rising` on a fallen rider. From the back they get onto both elbows, throw one arm across the chest and go over with it. With their head downhill the hands walk round on the snow until the board is below it. Then they push up on all fours, turn the board across the hill, walk the hands back to the feet and stand. A small hop turns the board to point down the hill, nose first, or at a gap when a tree is in the way. All of that takes about 6 seconds. The hop is a real one: the fall is over, `State::airborne` is set and the ride flies and lands it. `State::steady` then keeps the balance for up to 2 seconds, less once the player touches something. `update(..., rising = true)` is only for standing up from sitting, before the first ride.
- **Helped up:** when the player asks to get up, call `Riders::help(state, animator)` and put its answer in `State::helped`, next to `rising`. The nearest rider who may help is put just out of the picture and rides in, and the player turns onto their seat, sits up and holds out both arms. The other one takes the hands and pulls them up. That takes about 3 seconds in place of 5. `Riders::draw` has to come after the player's `update` and `holdBack` in each frame, because the two figures share where the hands meet (`Animator::grip`). It answers false when nobody is within `RidersTuning::helps` metres or no clear way leads there, and then the rider gets up alone. Rivals and people being chased never help: a part in a mission has to set `Part::helps`. Classes, friends online and levels with loops are left out too. `tests/test_help.cpp` checks times, hands and that nobody appears in view.
- **Snow on the clothes:** `core/Caked.h` keeps how much snow sticks to each of 32 places on the body. A place gathers it only while it faces the snow and lies in it, more in deep snow, hardly any on ice. A hop, a landing and the wind of the ride shake it off again as small lumps. `Look/caked.hlsl` draws it for both hosts by where a point is on the rest pose. Call `Caked::update` after `tumble`. `tests/test_caked.cpp` checks it.
- **The ground:** pass the course as the last argument of `update`. Without it the snow is flat under the board. The body stays near `State::pos`, which the camera follows.

**Shape of a carve.** Three films of good riders set what `ride()` aims for. The quick one was measured with a pose reader (MediaPipe) and compared with our rider in turns of the same length, seen from the front; the slow and the deep one were studied by eye. Toe side, their hips go in over the snow and the body is one line from board to head; ours bent at the waist with the hips back over the board. Heel side the legs reach out and the chest stays upright. Between turns they stand tall. Slow, they hardly bend their knees; fast and deep they sit low; in quick turns the legs are longer and the arms swing wide. The trunk and arms go all the way there, but the legs only half way, back towards the deeper bend from before: good riders do so little with their legs that it hardly reads in a game (Josh, 2026-12-26). In `ride()`, `crouch` holds the trunk and `legs` the knees. A fourth film, a big carve in slow motion, showed the order things move in: the chest goes into the turn first (`leading`), the legs follow, and the arms arrive last and stay up as the turn ends (`toeArms_`, `heelArms_`). In big, unhurried turns (`sweeping_`) the back hand rises toward the face toe side and reaches out over the toes heel side, while the front arm hangs by the hip. The targets are our own round numbers, and no recorded motion is in the game. The switch is `Carves` in `Trials.h`, and only the look changes.

`posesPerSecond = 12` holds each pose for a few frames, like the trailer. In Unreal, take a bone's reference rotation in component space and set it to `turn * reference`, going down the list in order. Positions are in metres.

The model itself is not in this repository.

## Camera

`core/RideCamera.h` says where the ride is watched from: eye, target, lens and roll. It reads the ride and the course and never changes them. In open country it sits low and close behind, a little to the side the rider's chest faces, with the board near the bottom of the picture, so most of what shows is still to come (Josh, 2026-12-31: the low view is felt as speed, and should be the usual one). When trees stand close on both sides, it moves in further, so the trunks close in around the rider (Josh, 2026-12-25). There it stands a little to the side the rider's chest faces, right of a regular rider and left of a goofy one, so the way ahead shows past them (`Shot::aside`). It changes sides when they ride switch. When the ground hides the way ahead, it moves back and up instead. `crowd` and `hidden` are those two reasons, so no level is named. It waits some seconds after the last trees or the last hidden stretch before it goes back.

- The faster the ride, the wider the lens (64 to 78 degrees from top to bottom) and the nearer the eye is to the snow. Dials: `wider`, `nearer`, `fastFrom`, `fastBy`.
- It follows where the rider is going and rides over small chop. Snow and huts lift it, and it steps round the rider when a tree would come between.
- Some trees can't be stepped round, in thick woods or when a fallen rider lies under one. `thinned` names the trees the host should draw thinner, up to four at once and each starting a moment before it covers the rider. Thick woods need that many: with one, trees hid all of the rider 8 percent of the time off the lines, with three 1, with four 0.3.
- In a jump the eye stays down by the snow while the rider rises in front of the sky, and in a long flight it then comes over the top and looks down past them at the landing (Josh, 2026-12-31: a sense of height). `leftInAir` works out how long the flight will be, and that decides how much of either there is: a hop has none, about 0.9 s gets all of the low view, and the high one starts at 1.15 s. `soar` is how much of all this, 0 for the camera before it. It holds in every style but `Steady`; `Above` has only the high view.
- A fallen rider stays in the middle.
- `style` picks one of six cameras, each three `Shot`s: `open`, `woods` for between trees and `over` for a way the ground hides. `Shot::foot` says how low in the picture the board stands, and the camera tilts to keep it there. In a jump the board rises to `aloft` at least, so all of it stays in the picture while it turns, and it goes back down after the landing. The player changes it in Settings or while riding, with C or left and right on the d-pad. `Middle` is the framing before this one and `Steady` the first camera, both kept to compare with.

`tests/test_camera.cpp` watches scripted rides through all six, and measures how much of the picture is snow ahead of the board and behind it. Add `report` for a table of what each one shows. Run it from the repository root:

    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_camera.cpp -o test_camera && ./test_camera

## The first look at a run

`core/FirstLook.h` shows a run before it is ridden: the rider from about 16 m off with as much of the way down in the picture as it can find, then a whip round and in to where `RideCamera` has the ride. It tries a couple of hundred places round the rider and takes the one that shows the most, keeps the sky in, and has nothing between the camera and the rider on the whole way in. The ride's time all but stands still for the wide view and the player's hands come in at the end, as after a scene, so best times don't change.

`GameUi` starts one when a run is chosen: from the title, the trail map or the card at the end of a run. Not on a retry, in lessons, missions or practice, or in company, where all set off together. Cross, Circle, Enter, Space or a click cuts the wide view short. Hosts get it through `GameUi::through`, `pace` and `reins`, and pass the trees beside the run in `RideView::trees`. `wideFor` and `whipFor` are how long it takes. How fast it goes is one curve from rest to rest (`gone`), and `pave` measures the way in by how much each piece of it moves the picture, so that the speed one sees follows that curve whatever the angle. Change the timing there and the path stays as it is. `tests/test_first_look.cpp` plays it on every run and every start on The Mountain; add `report` for a table.

## Controller feel

`core/TriggerFeel.h` turns the force on each edge into something an adaptive trigger can play, left trigger for the left edge and right for the right. A trigger is loose for as far as the rider's lean can carry that edge. Pressed past that, where it would throw them over, it waits `wallDelay` and then gives a light push back within `wallRamp`, so going from flat onto an edge is never felt. Leaning further moves the wall down the pull; leaning the other way brings it to the top. The trigger that would save the rider stays loose. It works out the strain that each place along the pull would bring, with the same sums as the balance, and starts at the strain where the biting sound does. So nothing in it is about snow or metal: on a box the wall is right at the top. A slow drumming means a buried nose, a catch pushes back on the side that is digging in, and in the air both go slack. None of it is ever harder than `most`, 2 of the controller's 8 steps, at any speed, and it fades over `wallGone`: a finger that fights a strong push squeezes right through when it ends, and that is a fall of its own. It reads the simulation and never changes it.

`pastLean = false` is the way it was before: holding an edge pushes back harder the more it carries, and scrubbing chatters. It is a switch in `core/Trials.h`.

`core/DualSense.h` packs that into the PS5 controller's USB reports. In Unreal, `DualSensePad` opens the controller directly, because the engine does not see one on Windows. It needs the cable: Bluetooth uses different reports. A PS4 controller on a cable works too, with rumble but no push in the triggers.

`core/Rumble.h` is the two vibration motors. A thing that happens is one hit: a blip for a track, however many lie close together, and one knock when the land starts to move, with nothing while it goes on. Only danger goes on for as long as it lasts: lost balance, a catch, a buried nose.

## Forward and back, and soft snow

`core/StickLean.h` turns the lean stick, or A, D, W and S, into `Input::lean` and `Input::fore`. The rider leans toward where the stick points on the screen, whichever way the board lies, so in a stop with the board across the hill pulling back leans into the hill. Pushing up goes to the front foot for as long as the board points within about 60 degrees of that way, so the tail can be flicked about with the stick held up. The way the ride is going stands for the screen: the camera looks that way too, 4 degrees off on average, but lags in a turn. The triggers stay with the feet. The lessons and the fall advice ask it which way to name. Players can also swap the two sticks in Settings, feet on the left and lean on the right. The host then reads the other stick and sets `StickLean::swapped`. Write every text for the usual sticks: `worded()` swaps the names. The older way, across the board, is a setting. No button changes it during a ride. `tests/test_stick.cpp` checks both.

`core/Helper.h` is the difficulty, under Settings, Riding. Beginner: the player twists the board, and lean and edges look after themselves. Medium: the player twists and leans, side to side and forward and back, and presses either foot (the board comes round faster over the front one). Expert: all of it, untouched. The helper moves the same inputs a player has, so the physics knows nothing of it. In Medium the edge follows the turn and never the lean, so a wrong lean still tips the rider. After a change of slope or a hard landing everybody absorbs more for about two seconds, fading back to normal, and only for a slope that differs from a moment ago, or a rolling run would keep it up for good (`grace` and the numbers under it in `Tuning`), but not on metal, and not for somebody who touches nothing, and half of any change of slope the body follows by itself (`slopeGoes`). `Helper::assistOf` adds help with the lean for that moment on Beginner and Medium; Expert has none. Lessons always run on Expert. Best times are kept apart (`time.<level>@Beginner`), under the most help there was in the run. A course hint that names an edge needs a `steer` version in its `Section`. `tests/test_helper.cpp` rides all three.

At every difficulty a twist held to the side holds the board across, and a stick rolled on from the side to down brings the other end round, so the rider goes switch and stays so until the stick goes round again (`core/SideHold.h`, test `hold`). `Helper` does it by moving the twist, so the board gets no help it wouldn't have had. In Expert the edges are still the player's: a flat board hardly twists, held or not. The end that is followed is the one that led when the stick went to the side.

In Medium and Expert, weight on the front foot, from either stick, makes a twist lift the back foot (`core/TailWhip.h`, test `whip`, switch `Whips`). The stick then says where the tail comes down: 1.1 rad across the path to its side, or straight behind with the stick up. `Helper` asks for the twist that gets it there, at no more than 5 rad/s, and for `Input::lifts`. What follows is in `BoardSim`: with `State::lifted` the edge has only the front half of the board to hold with, and an edge that leads the slide has nothing to dig in with until the foot is down. That is the whole grace for changing edges early or late, and `Tuning::liftDown` sets how long it lasts.

By default the left stick leans and the right one twists, at every difficulty, and in Beginner either one steers. Settings, Controls, Sticks swaps them. Texts are written for the default and swapped on the way out (`StickLean::worded`).

`Input::fore` leans the rider over the end that leads (1) or back from it (-1), with a wide dead zone on a stick. The rider balances along the board as well as across it, but the feet stand apart that way, so on firm snow it takes no attention.

`Input::feet` is separate from that: the lower body against the upper. Dropping into a steep transition, the body leans in while the front foot is pulled up. The snow then comes up under the nose without tipping the body (`Tuning::kneeRoom`). With the feet even the same lean goes over the nose. `StickLean::feet` reads the right stick for both hosts: a corner is a full twist and a full press at once, and a thumb's stray while pushing one way is ignored.

`Surface::depth` is how much soft snow lies over something firm. Everything below follows from it, and with a depth of 0 the ride is exactly what it was without it.

- **Landing:** `support()` lets the board go down into the snow, which pushes back harder the more of it is squeezed and the faster it has to be thrown aside. So a landing in deeper snow is longer and softer, and lifts the rider back up afterwards. A 2 m drop crumples the rider on packed snow and is fine in half a metre of powder. Nothing in the code knows what a landing is.
- **Planing:** each half of the board sinks by the weight on it. A board tipped nose up is lifted by the snow it throws down, more the faster it goes, so slow riding wades and fast riding floats.
- **The nose:** weight forward sinks the leading half. Once snow runs over the raised tip it drags, by speed and by how deep the tip is, and the rider goes over it: `Fall::OverNose`. In 0.2 m (`surfaces::medium`) a centred rider does not lose the nose. The deeper it is past about 0.3 m, the more surely they do unless they sit back, and sitting too far back is a brake.
- **Warnings:** `noseWarning()` is felt well before the fall, as spray over the nose, a dragging sound, slow drumming in both triggers and the arms going back.
- `foreFor()` is where a scripted rider should keep their weight.

A rail (`Layout::rail`, `Feature::Rail`) is a thin strip of the same metal as a box, and rides by the same rules. The whole board rests on metal, not just its middle (`Course::resting`): a rail or a box carries it for as long as any of the base lies over it, from above. With the bar between the feet the board lies level. Further out it tips and slides off, so a board turned across a rail holds on longer than one that points along it. Straight and flat rides it, sideways and flat does too, and an edge washes out. The Park has two up the middle, over its first two rock beds, and the Big Park two between the jumps and the boxes: the first of each is two bars, 0.6 m wide, the second one narrow bar of 0.2 m. `railShape` in `core/FeaturePaint.h` is what both hosts draw.

**Jumps on runs that flow land downhill.** Boarder Cross, tree runs, powder and every way beside a run use `Layout::flowJump`, whose shape is a `Rise` (`core/Rise.h`): one long bump whose far side goes on down at one slope, or two bumps with a `gap` between them, where the back of the second is the landing. The small jumps and kickers of carved runs have the same shape (`core/TreeRun.h`). Flat landings are left to parks, the bunny hill and kickers that lead onto a box or a rail. To place one, keep `pitch` steep for about 10 m past the lip and ease it out slowly: riders who fly far come down where the hill flattens, and that is what lands hard. Making only the far side steeper gives more air and a harder landing. `playtest/landings.cpp` rides whole runs and lists every jump with its air and how hard it lands, given as a drop onto level snow. `tests/test_landings.cpp` fails if a kicker on such a run drops off onto the flat. It also fails if somebody at rest on a jump would stay there: a lip may climb only as much as the hill under it falls, less what the snow holds back. Where a run goes across the hill, give the jump (`FlowJump`) and its rollers (`Rollers`) the run's `yaw`, so that they lie square across it, and lay the run out with `wander(..., 1, 1, 1)`, as `core/levels/BoarderCross.h` does. A landing has to go on for longer than the fastest rider flies: with a short one, everybody at normal speed comes down past its end, on the flatter hill.

"Big Park" (`core/levels/BigPark.h`, now in the `resting` list, because the crossed one took over) has the biggest shapes: three `tables` (a tabletop jump with a sloped landing, in `Layout.h`), two kickers up onto a box, and a `pipes` halfpipe with 4.4 m walls that reach 75 degrees. Sizes follow what the legs could take then, 8.8 g, or a drop of about 3 m onto the flat (10.6 g now). A landing that falls away nearly as steeply as the rider comes down keeps it well under that.

Two more parks go further. "Big Park, Crossed" (`BigParkTwo.h`) sets its jumps to either side, so there is a turn between any two. "Park Avenue" (`ParkAvenue.h`) is 4.4 km long and crosses the mountain and back. What sends a rider far stands where the run goes straight down, the crossings are narrow, and a lane leads round every ravine (`Notch`). Its jumps stand in rows, each another kind (table top, gap, step up, step down), and share one long landing that gets steeper, so somebody much too fast still comes down on it. Its metal bends: `Layout::bent` lays a box or rail along a line that swings aside and goes up and down, banked in its bends (`MetalLine` in `Layout.h`). The test riders never choose a jump or look at metal, so they run into the sides of both, and `test_levels` asks as little of them here as in Park.

Jumps are sized by how long they keep a rider up, in seconds on the clock: small is 0.5 to 1.5 s, medium 1.5 to 2.25 s, big 2.25 to 3.25 s. Only small ones may go without a landing, and between trees none may. `tests/test_board.cpp` rides every one from the top and holds it to that. "Park" has 0.7, 1.1, 1.35 and 1.55 s; "Big Park" has 1.65, 1.95 and 2.4 s, and 2.0, 2.3 and 2.9 s with a hop at the lip. The faster ride makes everything fall 1.56 times as fast as in real life, so a jump here is bigger than a real one with the same time in the air. Scripted riders don't brake on the way to a big jump (`Pilot.h`), since turning across just before one is how to miss it. A flat board is swept back down a pipe wall, so holding the uphill edge is what gets a rider to the top. A jump let go just below it comes down on the same wall (see Jumping).

"The Spines" (`core/levels/Spines.h`) is a face above the trees with ribs of deep snow down it, ridden over one crest and back. Each ridge is a `Rib` in `Layout.h` with its own start, end, height, lean, bends and two widths, narrow at its head and broad at its foot. Where two meet they grow together, so one that starts on another's crest splits it, and a very short one is a lump of snow. The level strews them with a seed. They have to go nearly down the fall line, because nobody stays on one that crosses the hill, and a taller one has to be wider: 5 m and 3 m more for each metre of height, to each side. `Layout::treeless` takes the trees, fences and lift away from any level, and makes the snow shader (`high` in `Look/snow.hlsl`) draw a rib by its dark and its bright side. `tests/test_spines.cpp` has a rider who links turns over the crests, and checks that they get down, and are light on top and heavy in the gullies.

"Kenny's Run" (`core/levels/KennysRun.h`) is one slow shot off a big cliff, then about 20 s of powder, then about 20 s of tree run. It starts just above a ridge across the whole hill, broken into cliffs. Kenny's Cliff is the tallest, 9.5 m of rock with a roll of blown snow on top, and a snow chute goes down on either side of it. Riders reach its edge at a crawl, about 10 mph: the hill above falls by as much as the ridge comes up, plus a tenth, which is just what the snow takes back. So the height makes the air, and not the speed. A backflip has time to come round if the jump is let go right at the edge. A step sooner, and the head comes round onto it. The cliff is a `Ledge` with `crag` set, so `Scenery::buildCliffs` draws it as broken blocks with snow caught on them under a thick cornice, and not as a row of boulders. `ends` says how far it takes to come down at each side, `left` the same for the left end alone, and `turns` how far the edge swings back uphill at the right end, so that the rock goes round the corner. The chutes are `Ledge`s too, with `spill` set: no rock, but snow that takes that many metres to come down. Their height is below 0, so they are cut into the ridge above its edge and filled in below it. That bends the snow over slowly: built as steps, they threw everybody who was turning. A second one with a height above 0 heaps a little snow in the mouth of each, as the short, steep way up to the edge would leave it flat there, and it would kick. Below lies `surfaces::bottomless`, 0.8 m of snow so light that a nose under it isn't held back (`Surface::heavy`), so riders sink in and come out again if they sit back. A `Patch` with `stays` keeps it there, where loose snow would slide off a slope that steep. `Layout::laden` puts snow on every branch of a level's trees (the look's `Rimed` at 2). At the edge of a crag taller than 5 m the camera comes up a little early and then looks down past the rider (`RideCamera`, `cliffUp`). Whoever goes off a crag knocks a cloud of powder off its edge (`Snow::breakRoll`). The snow is almost level at its edge and about 45 degrees below, for longer than the fastest riders fly. That leaves 1.3 to 2.2 s in the air, enough for a backflip. `test_kenny` sends riders off every drop gliding, hopping and with a backflip, and down the whole run both ways; `test_kenny falls` says who fell where. It is the one run on top of the fifty.

"The Impossible" (`core/levels/Impossible.h`) is a sandbox for the physics: a spiral that passes under itself, walls that stand on end, a tunnel under the hill, a loop and a pipe with a roof. A hill has one height for each x and y, so this snow is a list of `Path`s (`Layout.h`) instead: a line through space with a floor and curved walls carried along it. `core/Paths.h` finds the nearest snow to a spot and draws it. `BoardSim` has no code for any of this: it gets a point and a normal, as ever. Hosts ask `course.beneath(pos)` for the ground of the ride. Functions of x and y, such as `height`, then answer for the snow near the ride, not for whatever passes over it. The other levels have no paths and get the ground they always did.

Every stunt on it is a choice. At the top there is a way along the ground under the ribbon ("Solid Ground"). The ribbon breaks off, and beyond the gap lie two landings side by side: two bends round tall walls on the right, a beam 2.4 m wide on the left. Then a tunnel leads to the loop, and two walls beside it lead around the loop ("Right Side Up"). The first four paths in the list are one way down, because `PathRider` takes them in order. `tests/test_impossible_ways.cpp` picks others, and `lookOn` in the page puts a rider on any of them for a picture.

"The Fold" (`core/levels/Folding.h`) is a mountain that stands on end, then folds back over the rider until it hangs about 18 m overhead with people riding on it. The run goes up round the fold and carries on along that ceiling, rolls right side up again, and at last its sides close over it. Any level can have this: fill `Layout::folds`, and its land goes on for more than a kilometre past the run on every side, with real mountains and woods on it (`Scenery::range` and `clothe`) that bend along. Beyond `FOLD_FADES` metres `Look/ink.hlsl` lets it go over into the painted country, so no edge ever shows. Mountains stay low where the land will bend tightly (`Folding::tight`). Each `Fold` is one slow move from one lasting shape to the next. It begins when the rider passes `from` and has settled when they reach `to`, and its shape must start after `to`, so nobody has snow moved from under them. `turn`, `rise`, `bank` and `curl` say how the land then lies at each metre. Down is toward the snow, so a wall or a ceiling rides like a slope. With `heavy` it stays toward the ground far below, and then the shape has to be one a person can ride with real gravity. A curl is always felt, so the sides of a canyon pull a rider back to its floor. A curl rolls up the middle 124 m, and past that the land goes straight on. `view` raises the picture where something hangs overhead, `rights` turns the painted sky so that the land ends upright in it, and `Riders::crowdAbove` keeps people on whatever hangs over the way ahead. Land that folds right over needs a way out, because the run would sooner or later go through the land it came from. So give it half a turn of `bank` once it has levelled out, while its `rise` bends it further away, by about twice the hill's own pitch. That puts the old land under the rider's own snow, where nobody sees `Layout::straight` lay it out flat behind them. How far a move has come depends only on where the rider is, so it stops when they stop and needs no saving or sending. The hill underneath never moves: the ride, tracks, trees, shadows and other riders all stay on it, `core/Fold.h` works out the bend, and `Look/fold.hlsl` draws it. `Ambience` plays one deep blow as a move begins (`Boom`) and shakes for as long as it lasts (`Quake`). `tests/test_fold.cpp` checks that nothing tears, that no other land comes within 14 m of the ride, that no move is quick, and that all of it is still when it is ridden. Every fold brings a choice: the slope on end shows three ways up it at once, the ceiling has a hole with a way around, and the canyon has two gaps in its floor that can be passed up on its wall (`tests/test_fold_ways.cpp`).

Only the shapes are impossible: every stunt has to be rideable by somebody who doesn't know it. The loop follows a long plunge and holds from about 119 to 148 km/h at its foot, which is what the plunge gives, with hands off, leaning forward or leaning back. Stray edges are what throws people off. Its curve is gentler below, where a rider is fast, and tighter over the top, but nowhere tighter than about 4.5 m: an earlier one had 2.2 m there, and the nose of a 1.5 m board dug in. On paths (`Ground::bends`), snow that keeps on turning takes the rider's body round with it, and feet that are pressed hard hold more (`carryTime` to `pressFrom` in `Tuning`). Other levels ride without this, to the last bit. The loop lies in one plane and passes through its own snow (`Path::loopFrom` to `loopTo`): whoever rides one part does not meet the other. The piece they go through is not drawn while they pass (`Paths::passing`), as it would hide them. Tracks are not kept around the loop, because their map is seen from above. `core/PathRider.h` is a scripted rider for paths, and `tests/test_paths.cpp` holds all of this in place. On this level tracks are only drawn, not cut, and nobody else rides.

The hill of the two powder lessons (`core/levels/Powder.h`, which rests) has lips to drop off into medium snow and then gets deep. On the mountain, `gatherSnow()` lays medium snow off the groomed runs and the worn lines, with deep pockets away from them.

## Not modelled yet

Rock that pitches you forward when the board stops dead on it, board flex, the length of the board (the ground is sampled at one point), and grinding a rail sideways on purpose.

## Tests

    BoardSim/check.sh              # the few that touch your change: run this, then hand over
    BoardSim/check.sh board pose   # only these; levels:gully is that one run
    BoardSim/check.sh --must       # a player's saves, best times and settings
    BoardSim/check.sh --all        # every one, about 40 minutes on four cores

- **A thread runs only the first.** GitHub runs every test, the slow ones too, on each combined version (`claude/next-clean`), and doesn't stop half way when the next merge comes. Don't wait for it, and don't run `--all` before handing over. To have all of them for a branch, put `[all tests]` in the message of the last commit.
- **How the few are picked:** `tests/which.py`, by what includes what, the closest and quickest first, up to about two minutes. It names what it leaves for the combined version. `tests/seconds.txt` says how long each takes.
- **What stops a version:** it doesn't compile or start, or a `--must` test fails. Anything else goes on the list and is mended after.
- **Known failures** are in `tests/known-failures.txt`. The check "Nothing new broke" is red only for new ones, and "No known failures left" stays red until the list is empty, so nothing is hidden. Add a line only for something already in the combined version, never to get your own change through, and take it out with the change that mends it.

Or one by one:

    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_board.cpp -o test_board && ./test_board
    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_levels.cpp -o test_levels && ./test_levels
    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_sideslip.cpp -o test_sideslip && ./test_sideslip
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_pose.cpp -o test_pose && ./test_pose
    g++ -std=c++20 -O2 -IBoardSim/core -IBoardSim/tests BoardSim/tests/test_joints.cpp -o test_joints && ./test_joints
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_triggers.cpp -o test_triggers && ./test_triggers
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_sound.cpp -o test_sound && ./test_sound
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_ambience.cpp -o test_ambience && ./test_ambience
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_space.cpp -o test_space && ./test_space
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_lessons.cpp -o test_lessons && ./test_lessons
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_spots.cpp -o test_spots && ./test_spots
    g++ -std=c++20 -O2 -IBoardSim/core -IBoardSim/tests BoardSim/tests/test_practice.cpp -o test_practice && ./test_practice
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_coach.cpp -o test_coach && ./test_coach
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_scenery.cpp -o test_scenery && ./test_scenery

## Scripted riders

`playtest/` sends riders of rising skill down every course and reports where and why they fall, which single skill would help a beginner most, and how many falls sounded a warning too late to act on.

    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/playtest.cpp -o playtest && ./playtest 100

`crowded.cpp` rides the same levels with and without the other people on them, to see whether they spoil a run.

    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/crowded.cpp -o crowded && ./crowded 40

`tracked.cpp` rides them on fresh snow and on snow carved up by earlier tries and by other people: `g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/tracked.cpp -o tracked && ./tracked 40 bunny-hill`.

`getup.cpp` lets riders get up where they fell and go on, and drops fallen riders at spots all over each run: `g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/getup.cpp -o getup && ./getup 16 160`.

They ride with `core/Pilot.h`, the rider `test_levels` uses, plus a learner's mistakes in matching the feet to the body. How clumsy each level is was guessed, so compare courses and versions with each other and do not read the percentages as real pass rates. They cannot say whether riding feels good.

`compare.sh` says what a change did to the ride: the same riders go down every level before and after it, over the tracks of two earlier riders, and whatever moved by more than luck is named. It needs about a minute for each side.

    BoardSim/compare.sh origin/claude/next-clean    # that against the files as they are now
    BoardSim/compare.sh --switch weight       # a new change switched off against on

## Filming

`core/RideLog.h` keeps a ride step by step and `core/Film.h` plays it for a camera. How to film with them is in `Film/README.md`.

## Opening film

A normal start plays a film before the title. Any key, click, button or trigger skips it, and its last moments fade into the title. `core/GameUi.h` decides when it ends; the host plays it. The film stays out of this public repository. In Unreal it is `Content/Movies/Opening.mp4` (H.264): replace that file to change it, and without it the game starts at the title. `-nofilm`, `-ride`, `-course=N`, `-lesson=N`, `-unattended` and playing in the editor all go past it. For the browser page, give the film to `rig/build.mjs` as a fourth argument.

## Switches for new changes

`core/Trials.h` has a switch for each change to the ride that is not settled yet. All on is the game as it should be. Off puts back how it was before, so a player who feels something wrong can find out which change it is without a new build: "New features" in Settings, which the pause menu leads to. No key or button switches them during a ride, or changes any other setting but the camera, so that none is hit by accident (Josh, 2026-12-24). They are not saved, and riding with friends they are always on.

- **A new change to the feel** gets a switch: an entry in `Which` and in `list`, and one line in `apply` that undoes it. The menu and `tests/test_trials.cpp` pick it up. Before merging, `test_trials` rides, falls and gets up with every mix of them.
- **Once it is approved, take the switch out**, with whatever only the old way needed. For the quick weight shift that is `Tuning::lightTail`, `StickLean::keepsFront`, `PilotOptions::quickFeet`, the slower keys in `KeyAxis.h` and `rig/main.js`, and `tests/rides_slow_feet.inc`. For the falls it is `Animator::looseAtOnce`, for the tracks `Snow::felt`, for the low stance nothing but its line in `apply`, for the faster ride the same (`ridePace` stays), and for the triggers `TriggerFeel::pastLean` with `edges()`.

## Boards

`core/Boards.h` holds the boards a player can pick, each as things one could measure on it: the curve of its edge, its width, how stiff it is from nose to tail and against being twisted, and the area of its base. The race board adds four that are neutral on the others: how fast its base slides, how far back the feet stand, how much wider the nose is than the tail, and how far the tail turns up. `Boards::fit` turns those into the numbers in `Tuning` with the same sums for every board. The all-mountain board is what the rest are measured against, so it comes out exactly as the ride was before there were any others. `tests/test_boards.cpp` checks that to the last bit, and how the others differ. A stiff board passes bumps on harder, but not landings: its legs hold as big a drop as on the first (`legLimit`). On any board a landing counts by the speed into the slope, so falling along a steep one costs nothing.

- **Riding backwards** is no case of its own. `fit` is told which end leads (`State::travel`). A flat tail ploughs and digs in sooner, and with more board behind the feet than ahead it wants to swap ends. On a twin both ways come out the same, which is tested. The race board is about 7% faster nose first and no faster than the first one tail first.
- **To add one**, add it to `Which` and to the list in `at`. The menu ("Board" in the pause menu, and under Riding in Settings) finds it, and works out its dots from what `fit` makes of it.
- **Lessons and the campaign's classes** always use the all-mountain, since what they ask for was tried out on it.
- **How each looks:** `State::board` says which one it is, set by `Trials::apply`. It goes along in films, in the moments of `core/Replay.h` (three bits, so eight boards; the third is the highest bit of the time) and so to friends and ghosts. `Look/decks.hlsl` paints the top and the base for both hosts, by where a point is on the rest pose, and leaves the all-mountain as the model is painted. `Boards::size` makes the model as wide and long as its base says, by stretching its three bones (`Animator::stretch`). `core/BoardFlex.h` bends a soft one more. Riders seen from afar get a simpler version of the same paint in `core/RiderFigure.h`, and so does the picture in the menu.
- `Trials::apply` calls `fit` after the switches, before each step. A scripted rider has to be told the board's edge in `PilotOptions::sidecut`.

## Browser page

    npm install --no-save three@0.188.0 esbuild
    pip install ziglang==0.17.1
    python -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O2 -s -fno-exceptions BoardSim/rig/bindings.cpp -o board.wasm
    node BoardSim/rig/build.mjs board.wasm models.json board-feel.html

`models.json` is the packed rider and trees. Like the models themselves, it is not in this repository.

Open the page with `#tune` on the end of its address for the light, the tuning sliders and the sound panel. `#course=3`, `#lesson=2` or `#mission=4`, counted from 1, goes straight to a ride. `tests/ui_page.mjs` plays it with a manual clock (`#manual`) through the menus and a set of rides, checks each one, and saves a picture of it:

    NODE_PATH=$(npm root -g) node BoardSim/tests/ui_page.mjs board-feel.html pictures

## Menus and HUD

`core/GameUi.h` is every menu and the riding HUD, and `core/Ui.h` turns it into triangles from one picture, `Look/ui.png`. It reads the ride and never changes it. The host passes it keys, pad and mouse, draws the triangles and carries out its `Commands`. In the page that is `rig/bindings.cpp` and `rig/ui.js`.

## Snow

`core/Snow.h` works out what the ride does to the ground. The board sinks until the snow carries the load, and what it presses out is packed, pushed aside or thrown as grains that land and stay. No snow is made or lost. It keeps a 41 m square of 4 cm cells around the rider. A carve sprays out of the turn, a skid sprays the way it slides, and a landing squeezes snow out on both sides, each by how fast it is pushed. After a fall, `core/RiderSnow.h` lets each part of the body dig in and throw snow where it lands, and in deep snow the whole rider settles into it (`lying`). Every fifth grain is fine snow that hangs in the air. `tests/test_snow.cpp` checks it.

**Tracks are part of the ground.** `Snow::under` takes the ground that the course gives and returns it as the board meets it, with everybody's tracks in it. Call it before each step and pass the result to `BoardSim::step` and `Snow::step`. The board settles where what it touches pushes back as hard as fresh snow would, so it bridges a narrow cut it crosses, drops into one it runs along, tips when one side is on a bank, and is knocked harder the faster it goes. In deep snow a trench has less soft snow left in it, so it is quicker to follow. None of that is a rule about tracks. It settles by the load over the last moment and by how the snow was before, never by where it rested a step ago, or it would shake itself to a stop. The board notes the snow just before it gets there, so it never feels the track it is making, and fresh snow gives back exactly the same ground: rides on it are identical to the last bit. `Snow::jolt` is for a controller's rumble. Other riders do not feel tracks, to stay cheap. When riding with friends each computer works out its own rider, on the snow that it shows. `tests/test_ruts.cpp` checks it.

**Gliding over them.** What the rider meets is the snow smoothed along the way, as a board spans a trail and the knees take up the rest, so a trail crossed straight on is hardly felt and one ridden along still leads the board. `SnowTuning::gives` is how far that reaches; `crumbles` and `loosens` stretch it where the walls are soft, and `skims` with the weight on the back foot. Shorter is a harder bump. It changes nothing about how deep a trail is or looks.

**Steep walls keep none.** `surfaces::lying` takes the loose snow off ground steeper than about 40 degrees, all of it at 50, and leaves it packed. An edge holds there as on groomed snow, but there is nothing to plough or leave a track in.

**How deep it looks.** `SnowTuning::strength` sets how deep groomed snow gives way, `settled` how far a rider is drawn into soft snow, and `slump` and `lumps` how wide and torn a deep track is. `snow.hlsl` draws a track by the light in it: the wall toward the sun shades the floor, and the far wall and the bank are lit. `Trails.h` draws the far-off ribbon from the same cross-section (`Snow::section`) and the same tones, so a track does not change as you ride up to it. Change both together.

**Paintings in the menus.** `Canvas::painting(name, ...)` in `core/Ui.h` hangs a whole picture among the menus' ink, in its own colours, with anything drawn after it on top. The files are `<name>.png` in `data/menu`, for ones we made ourselves, or in `data/private/menu`, for ones that may not be in this repository. The page's build and Unreal both look there and tell the menus what they found. Without a file the menus draw what they always did. `title` takes the place of the lettering on the title screen, and a level's key, such as `gully`, stands small beside the trail map while that level is chosen. The same painting covers the screen while its level is built: `GameUi::update` puts it up and tells the host to build two frames later. `Look/make_menu_art.py` has them painted and `Look/fit_menu_art.py` takes the paper out.

**Brush marks.** Flying snow and tracks are painted with two pictures, `splats.png` (sixteen marks flying to the right) and `bristles.png` (dry strokes that tile). `spray.hlsl` picks a mark, a size and white, ink or wash for each clump, by its number, volume and age. It never changes where the snow goes or how much there is. Marks dry away from their thin ends and never fade, because faded marks look like smoke. In `snow.hlsl` a track near the rider is laid on in strokes that run along it, as many as give the tone it would have as a plain wash, so it still matches the ribbon in `Trails.h` further off. The marks in `Look` are plain stand-ins made from random numbers. The game's own are painted and stay out of this repository: `tools/paint_brushes.py` makes them from scans, into `BoardSim/data/private` for the page and `SourceArt/brush` for Unreal.

**What they say.** `core/Voices.h` listens to `Riders::events` and to the player, and lets somebody speak: "you okay?" after a fall (whoever is coming down towards it stops), a word when the player is up again, a cheer for a landed spin, "on your left" before they come past, and remarks of their own. `Say::Mutter` is what people say to nobody in particular as the player goes by (`musing`), the loud ones first. The words are in `core/VoiceLines.h`, by manner (from their traits), moment and mood. Whose voice it is belongs to the person (`Regulars.h`). `VoiceTuning` has the pauses; on an ordinary run it is two or three lines a minute, and nobody starts while the player fights for balance. `Sound/make_voices.py` records the lines and says what it would cost first. The recordings are not in this repository, and without them the game is the same but silent. In Unreal they go to `SourceArt/Sound/Voices` and through `Sound/import_sounds.py`; for the page, `VOICES=<folder>`. Test: `BoardSim/check.sh voices`.

## Sound

`core/SoundFeel.h` turns the ride into a loudness for each looping sound and never changes the ride. Gliding, holding and scrubbing say what the board is doing. Two warnings say which way it is about to go wrong: *slipping* when the rider leans further than the edge holds, *biting* when the edge pushes harder than the lean can match. Both follow the strain on the rider's balance, so they start before a fall and fade after a save. They grow quickly and fade slowly, so shaky hands make one warning and not a string of chirps. A fast sideways skid also bites as its edge thins, before the board is flat enough to trip. `tests/test_sound.cpp` checks it. The browser page plays it, and with `#tune` its Swap buttons try any audio file in place of a loop.

In a fall, only what is on the snow is heard. `rider::touching` in `RiderSnow.h` measures the gap under the board and the body each frame, and the host passes it to `SoundFeel::touch`. The blow of a fall waits until the body lands. A sliding or rolling body is *dragging*. It also gives the gap under each hand, each knee and the two ends of the board, and one that was coming down and stops at the snow is heard, louder the faster it came. So a tumble and getting up need no script: hands and knees sound when the pose puts them down.

The wind of the ride is two loops, *wind* and, from about 7 m/s, the higher *rush*. They grow with speed all the way up to `windFull`, both sharpen (`windPitch`) and swell a little out of step, and they open up in the air. A warning turns them down by two thirds within a quarter of a second, and a held edge by up to a quarter, so they never cover the board.

Deep snow has a loop of its own, *powder*, and *sinking* while the board goes deeper (`State::plunge`). *Sweeping* is the tail swung round the front foot: turning faster than the ride is curving. *Crossed* is a track going by underneath, once for each knock. For that, pass `Snow::jolt` as the last argument of `update`.

Hits are single sounds. A landing sounds packed, deep or hard by the snow under it, a small hop is quiet, and each kind of fall has its own.

`core/Ambience.h` is the mountain around the ride: wind that grows with height and with the time of day, a hush and creaking among trees, the lift, and now and then something far off. It gives way to the board. When a warning starts it drops within a third of a second, and far-off sounds wait until the ride is calm. Behind a menu only the wind goes on. On the open mountain the wind is stronger on ridges and weaker in hollows. Deep in the trees it stays up in the tops, and now and then a little snow slides off a branch close by. Snow swallows sound: in deep snow, and most of all down in a tree well, everything is quieter and `cutoff` drops, the frequency for a low-pass filter over the beds and voices. Other riders and friends are heard from where they are: call `hear(nearby(riders, friends))` (`Nearby.h`) before each `update` and play the three loops in `passing`, each with its own side, speed and cutoff. Their falls and landings are voices. The snowcats go the same way: `hearEngines(engines(groomer, position))`, then two more loops, `engines`, which carries 800 m on a still evening and comes from their side, and `treads` within 60 m. `tests/test_ambience.cpp` checks it. A host plays `level` as loops, plays what is in `heard` once and clears it.

`core/Music.h` picks the music: five synthwave tunes, two of them about two thirds of the time, a short rest after each, and none twice running. The hour, falling snow and fast riding tip the choice. A tune plays on through falls, restarts and menus, and drops by two thirds under a warning. The Music setting is its loudness, and at zero there is none. A host plays `piece(tune).file` from the start whenever `serial` changes, at `level * gain`. `Sound/Music/make_music.py` writes the tunes from nothing, so nobody else holds rights in them. They are too large to keep here: put the .wav files in `SourceArt/Sound`, and `Sound/import_sounds.py` brings them into Unreal. For the page, `MUSIC=<folder>` takes .ogg or .mp3. Without the files the game is only quiet. `tests/test_music.cpp` checks it.

`core/Space.h` is how the place answers all of that. A tunnel rings, the barn sounds like a wooden box, and the walls of a ravine send a sound back from the left and the right, as late as they are far. Trees take the echo away. Tunnels are read from `Paths.h` and ravines from the shape of the ground, so new ones need no mark; a roof on the open mountain that can be ridden under goes in `Mountain::sheds`. The warnings are never sent in, and all of it drops with `Ambience`'s other sounds when one starts. `SpaceEffect` in the same file makes the sound. Unreal runs it in `SpaceSound`, and the page plays through the answer it gives to one click. To put any other sound through it, such as a voice, call `URideSoundPlayer::SendToSpace` in Unreal, or connect it to `space` as well as `master` in `rig/sound.js`. `tests/test_space.cpp` checks it.

The `Sound/*.wav` files are synthesised by `Sound/make_sounds.py`, so nobody else holds rights in them. Keep bought or generated sounds out of this repository: their licences allow them inside a game, not as loose files. In Unreal, `RideSound` plays the same sounds. `Sound/import_sounds.py` imports them, and Project Settings > Game > Ride Sound swaps any of them for another; whatever is picked is looped. Sounds that may not be shared go in `SourceArt/Sound` under the name of the one they replace. The importer puts them in `Content/SoundPicked`, both folders are ignored by git, and the game uses them where they exist. `SOUNDS=<folder>` does the same for the browser page.

## Small living things

`core/Life.h` puts small things beside the ride for whoever looks closely: birds that leave a tree or the snow and settle elsewhere, lumps of snow that slide down a tree and dent the powder, crumbs that roll ahead of a hard skid, hare and fox trails, a hare that bolts, breath in the cold, a circling bird of prey, gusts that lift snow off the trees, snowballs that start by themselves on steep, sunny snow, grow and leave dotted trails, people on the lift who sometimes wave, and a snowman that scatters if you ride into it. Bears sit, dig, roll, walk and run on the wilder levels, never where people learn. They keep off the way ahead, and on the mountain they wait in half of its `quiet` clearings. It reads the ride and never changes it. `Snow::land`, `Snow::print` and `Snow::sift` mark the same snow that the board does. Everything drawn is one short list of triangles, made afresh each frame, so it costs one draw call and one more into the live shadow map, where it is cast like the rider. `LifeTuning` says how often things happen: keep them rare. `tests/test_life.cpp` checks it, and prints how busy each level is.

    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_life.cpp -o test_life && ./test_life

**Gusts** are in `core/Gusts.h`. One gathers over open snow, carries powder along the ground as a glittering haze, and every tree it meets takes some of its strength. Nothing in it knows what a run is, so open runs get many and woods almost none. They start ahead, by the rider's speed, or the rider would leave them behind unseen. Where the land is wide open all round (`wide()`, as on The Big Empty and The Spines) up to six larger ones roam at once, and they bend round humps and along gullies. One more slants over to cross the rider's line just as they come by, then rests (`past`). `GustTuning` holds how often they come and how strong they are. The scarf and the wind sound feel them; the ride does not. The black swirls inside are drawn afresh twelve times a second, at any frame rate. After a change to `Look/spray.hlsl`, Unreal needs `Look/make_look.py`.

## Other riders

`core/Riders.h` puts other people on the hill. Each rides the same board physics as the player, steered by `core/Pilot.h`, or by `TrailRider` on the mountain's lines through the trees. `Riders::wanted` says how many, by the run's sign (`busyAt`): about 30 on a green, 11 on a blue, 8 in a park, 2 or 3 on a black, 1 on a double black, and by the sign of the groomed run one is on for the mountain. On a wide packed run they are also closer together (`thick_`), so about ten are within 60 m ahead. There is nobody else in a lesson.

**Everybody is somebody.** `core/Regulars.h` has the people themselves, 48 for each kind of hill, and `Regulars::of` lists them. Two in three are larger than life: angry, panicked, frustrated, stoked, impatient, hungry, drunk or nice (`dealt`). For those the manner comes first and says how they ride (`suit`), how they hold themselves (`Riders::temper`) and how often they go down on their own (`clumsy`). How they ride, their clothes, stance, manner of speaking, voice and pitch all come from one number, `who`, so nobody ever changes, on any level or computer. `Riders::reset` starts again from the top of the list, so the same people are about after a restart, in other places and other moods. After that whoever has been away longest turns up next, and nobody is in two places. `Person::id` is new with every arrival; for anything that belongs to the person use `who`. Characters in missions come from their name (`Regulars::named`), with `manner` and `voice` in their `Cast`. Changing `make`, or the seed in it, changes who they all are. `tests/test_riders.cpp` checks that they stay the same.

A person is a `Nature` (skill, nerve, how much they turn, jump, rest and show off), up to three `Trait`s that push it one way or another, and a `Mood` that comes from energy and confidence, which change as they ride, fall and rest. So a tired beginner sits down often, and a reckless one falls and is nervous for a while. Friends wait for each other, beginners on easy hills may follow a teacher in a line, and people look up, wave or flinch when the player comes close.

The hill is shared, but a fall should be the player's own doing. People below hear a board coming and leave its way, keep to the other part of the run, and stop only at the sides. A brush tips the player a little (`nudge`). Whoever sits or lies in the player's way scrambles aside (`scramble`), and nobody drops at the player's feet. Only riding squarely into somebody, faster than `RidersTuning::firm`, sets `struck`, and the host makes that a fall. Somebody who runs into the player falls alone. After changing any of this, compare finishing with and without people.

They are made to be cheap, so that there can be many. At most `RidersTuning::real` of them, those nearest the player, ride the real physics. The rest glide along the line they mean to ride, with the lean it takes, and now and then fall. Beyond 12 m a figure is made again only with each new pose, twelve times a second. Only somebody who goes down close by gets the loose ragdoll body, and nobody but the player and friends has a hanging scarf.

`Riders::events` lists what just happened and to whom (fell, passed you, sat down, waits for a friend...). The voices read it.

`core/RiderFigure.h` draws them, in ink and greys only, because colour is for the scarves of the player and friends. The figures are one list of triangles, with three levels of detail by distance. It casts no shadow. Within `RidersTuning::live` metres of the camera a plainer body in the same pose, in `Riders::cast`, casts a live one and is never seen itself. Further off, a flat shadow is laid in the first list, which costs no shadow map.

`core/Trails.h` keeps everybody's tracks, the player's too, for the whole ride. Near the player they are pressed into `Snow`; further off they are a thin ribbon on the ground.

    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_riders.cpp -o test_riders && ./test_riders

With a level, seconds and a seed (`./test_riders bunny-hill 60 3`) it prints what everybody did.

**Rivals.** On a course with a start line three people line up beside the player, and nobody else is about (`Riders::lineUp`): Dot the beginner, Cal in between, Vee the expert. Each rides with one `Skill` from `racers`, on the player's physics from top to bottom. Nothing speeds them up or holds them back for the player's sake. On a course with gaps Dot and Cal have calmer hands, and Dot takes the bridge where there is one; so does anybody who has fallen in. A gap treats them as it treats the player: back above it, or out of the race where it is fatal. Bumping shoulders in a race makes both wobble, and only a square hit above `RidersTuning::rough` is a fall. `race()` has their times on the player's clock, `place()` the player's place. `restored(s, true)` is for a player put back after a gap, so the race goes on; back to a saved spot ends it. The host sets `rivals` before `reset`, from Settings, Riding. After a change to them or to a race course, run `tests/test_rivals.cpp` and send test riders among them.

## Snowcats

`core/Groomer.h` combs the mountain's groomed runs every evening. Between about 17:05 and 18:50, thirty snowcats climb them in teams of three, side by side, each team its own stretch of about 1,450 m. Whatever lay on the run is gone behind them: old tracks, the lines the player has worn in the fine snow, everybody's marks. Trees, lines between them and open snow are left alone.

- **Everything follows from the hour.** Where each cat is, what has been combed and how fresh it looks are worked out from `hours` (24 for each day, plus the hour), so friends see the same without a message, and nothing is saved. The host gives `Riders::hours` once a frame, before drawing. Below zero, or on a level without the mountain, there are no cats.
- **Tracks** remember when they were made (`TrackMark::born`). One that is older than the cat's passing is wiped.
- **Meeting one:** a cat steers round a rider within 20 m. Riding into it is a fall. The other people keep clear of them, and there are fewer people late in the day.
- **The corduroy** is painted by `Look/groom.hlsl`, from `Groomer::bed` for each corner of the snow and `done()` and `fresh()` for the hour. It is a look, not a shape: the ride does not feel it. It wears off through the day, and wherever a board has gone over it.
- **Their lamps** are light painted on the snow by the same file, for the three nearest cats (`lamps`). It is tinted pale yellow, which is how `ink.hlsl` knows it and keeps it bright after dark; a shape with the tone `scarf::lamp` glows in the same way.

The hour comes from `core/DayClock.h`; `#hours=17.8` in the browser page and `-hours=17.8` in Unreal hold it. The test:

    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_groomer.cpp -o test_groomer && ./test_groomer

## Your best ride, and riding with friends

`core/Replay.h` keeps a ride as moments of 36 bytes, ten a second, about 20 KB a minute. Between two of them the ride is a curve through both places at both speeds, which stays within a centimetre or so of what was ridden.

`core/Ghosts.h` keeps the player's best ride down each level and along each line on the mountain, and rides it again as a pale figure. It comes out a moment ahead wherever the player crosses its path, is drawn a little to one side while the player would hide it, waits for nobody and thins away when close or far off. The furthest ride is the best, then the quickest. There is no clock and no score, and "Your best ride" in Settings turns it off. A ride is dropped when its course has changed shape since. The host keeps `save()` whenever `changed` is set.

`core/Friends.h` is what a network has to carry. `Voice` sends the player's moments 15 times a second, about 1 KB a second. `Friend` receives them and draws a little late, by as much as the connection needs. `SharedSnow` sends rides in pieces, which must all arrive in order; the host numbers each finished ride, and everybody presses them with `Tracks::press` in that order, once their own rider is out of the way or has just been put somewhere. The snow comes out the same to the last bit, also for somebody who joins late, who is sent the host's snow. `core/Company.h` draws friends with the other riders, and `beside` finds each a clear place of their own at the start or next to a friend. Friends pass through each other.

In company everybody wears a scarf of a different colour, the same on every machine. The host hands them out and keeps the red one that everybody wears alone. `core/Scarves.h` lists the eight. A friend's corners carry the dye in their tone, the player's own scarf is dyed by its material, and `Look/ink.hlsl` lets those strong colours through. `GameUi::drawNames` writes a small name over each friend, also behind trees, and at the edge of the picture with an arrow for somebody outside it. The map shows friends too. The reset goes through `GameUi::askWhere`: with a friend on the hill it asks whether to go next to one of them, to the last spot or to the top, and alone it goes straight back.

`core/Together.h` is the session. One player hosts and everybody else talks only to the host, who picks the hill. Each machine is believed about its own rider, so nobody waits for anybody. Nothing that comes in moves a player's own rider or the ground close to them: other people's rides, and the host's snow for somebody who has just joined, wait until the player is 40 m clear of them, starts again or sits in the chairlift. `tests/test_own_ride.cpp` holds a guest's ride against the same ride alone, with a bad host, a cut line and none at all. `core/Wire.h` sends again whatever has to arrive. Packets go through a `Link`; Unreal has one for Steam (`SteamLink`) and one for the home network (`NearbyLink`), and `RideTogether` ties them to the Friends menu. Raise `Together::version` when the messages or the riding change, so that old and new copies do not meet.

**Another hill** needs everybody's word. The host's pick is only a `propose()`: it shows on every screen, Triangle or Enter says "ready" (`agree()`), and once all are, `agreed()` tells the host to build the hill and `choose()` it. Until then everybody rides on, the host too. After 15 s the host can go without waiting, or stay. Whoever sits beside the host in a split screen is not asked.

**When the host goes**, by leaving or by 15 s of silence, the one who has been there longest hosts. `Together::pass` runs through the same list of people on every machine, so they agree without talking, and `Took`, `Back` and `Still` put right whoever noticed late or was the only one to lose the host. Rides, scarves and names stay. The new host's snow counts from then on, and rides it has not heard of yet are sent to it once more (`SharedSnow::inherit` and `resume`). Somebody who asks a guest to be let in is sent on to the host. With only one player left there is no session any more. `tests/test_handover.cpp` tries all of it.

Steam is not touched until the Friends menu is opened. Until the game has its own Steam ID it uses 480, Valve's example game, so friends see "Spacewar". Joining is by invitation: both players open Friends, the host picks "Ride with friends" and then the friend's name, and the friend picks "Join". `Ride.bat -nearby` uses the home network instead, where whoever hosts shows up by name; `-nearby=192.168.1.20` also looks at that address, and `-name=` sets the name. `RideTwo.bat` starts two copies on one computer that find each other.

    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_together.cpp -o test_together && ./test_together
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_ghosts.cpp -o test_ghosts && ./test_ghosts
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_friends.cpp -o test_friends && ./test_friends
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_names.cpp -o test_names && ./test_names

`test_friends` runs pretend machines over `core/PretendNet.h`, which delays, shuffles and loses what it carries. On the page, `#course=12&friends=3` brings three scripted friends through the same connection, and `&net=0` to `&net=3` sets how bad it is; `&scarf=1` to `&scarf=7` gives the player another colour. `stress_together` rides eight whole machines for as long as you like while they quit, crash, lose the network and change hills, and compares the snow after every ride; it takes minutes, so it is not among the quick tests. `test_together` rides four whole machines through joining, a change of hill, a lost connection and a return, and then runs three separate programs with real packets between them (Linux and macOS).

**Split screen** is a second copy of the game, joined to the first as a friend is. Unreal keeps one camera's worth of snow, streaming, sound and materials per world, so two views in one world would have meant splitting all of those; two copies need none of it, use other cores, and let one player be in a menu or in slow motion while the other rides on. It costs the memory twice. `core/Pair.h` is what both see: two rings of packets, who has which controller, and where each half goes. `PairLink` is the way between them, and `Junction` puts the partner and the far friends behind one link, so a split screen can also host or join others. `Together::close` is the partner's address: they get each other's moments every 2 steps and are drawn about 0.03 s late instead of 0.14 s. In Unreal, `SplitScreen` starts, places and ends the second copy, and `PairWindows.h` has the calls to Windows.

The first player always has a controller, because a keyboard has too few keys for two. The second gets the other controller, or the keyboard when there is none (Josh, 2026-12-25). Each has a difficulty of their own (Josh, 2026-12-27): the first is asked as they split the screen and the second as their half appears, and "Difficulty" in either half's pause menu changes it. Settings are kept per half. `RideCamera::lens` widens a narrow half and tightens a flat one. The page shows either half's menus with `#friends=1&half=1` or `half=2`. `tests/test_pair.cpp` checks the link, alone and with friends far off.

**Scenes and talk for two** (Josh, 2026-12-28). What the two copies tell each other about scenes is a `Duet` (`core/Duet.h`), sent behind the mission's own bytes. Far apart or on one screen, a scene waits for both, a line goes on when both have pressed, and only both together, holding the button, skip it or the way up in the chair. After 15 s without the other one it goes on alone. On a split screen the first half takes the whole screen whenever both only watch (`Missions::idle`, `Pair::whole`), with the second hidden behind it. Talk over the ride has one box across the seam, told by one half at a time; what is only for one of them says so.

**Sounds for two.** Both halves play through the same speakers, so what belongs to the mountain or to somebody else on it is played only by the half that hears it louder, and of two voices only the nearer one is heard (`core/Ears.h`, in the shared memory). Each player's own board, snow and falls play from both. `tests/test_duet.cpp` tries all of this with two sets of menus.

## The fall coach

`core/Coach.h` says what would have saved a fall, in free riding or a lesson. It keeps the last 1.8 seconds and, after a fall, rides them again with a little more or less lean or foot weight, trying bigger changes until one holds. `advice().line` names that change, and `before` is how late it would still have worked. It stays quiet when no change helps, or when the rider hit something. A fall takes 1 to 3 ms to work out, and `think` spreads that over several frames.

`glimpse` looks back at the lean the rider had, the lean the ground was asking for, and the lean they would have had with the advice. `tests/test_coach.cpp` takes the advice from hundreds of falls and rides each one again without the coach's help to check that it holds. The line shows after every fall. On the browser page V (Square on a PS5 controller) draws the look back, which stays off until asked for.

## Lessons

`core/Lessons.h` is a set of short lessons in the order a snowboard school teaches them: ride flat, slide on each edge, steer the slide, stop, hold an edge, link turns, scrub speed, feel for the limit, sit back in deep snow, then shift the weight between the feet: flick the tail off the front foot, ride smoothly off the back one, and flick between trees. After a fall, getting up in place starts the same step again from there. One lesson is about just that: fall, get up and ride off, on a steep slope with the head downhill. The last one is about the jump button: hop, hop over a painted line, then wind up and land half a turn. It reads the simulation and never the inputs, so it cannot tell a key from a trigger. `view()` is everything a screen needs, and controls in its text stand in square brackets so they can be drawn as buttons.

After a fall it goes back to the last moment the rider could still have held it and names the movement that was off, such as too much edge for the lean. After every third miss it asks for a little less.

`tests/test_lessons.cpp` rides each lesson with simulated players on a controller and on keys, in both stances, and checks that every typical mistake gets its own name. It also has a simulated beginner do literally what the words say. `TRACE=1 ./test_lessons 8` prints one ride.

## Missions

Every mission says how its first seconds should feel, `Mission::feel`: calm, brisk or urgent. `tests/test_openings.cpp` measures the hill from where the ride starts and fails when it doesn't match, or when nothing is said.

`core/missions/List.h` holds the missions and `core/missions/Mission.h` says what one is made of: a place, a start, the people in it, what it takes, and the words before and after. There are no kinds of mission in the code. A chase is somebody who rides ahead and has to be met, a delivery is something that spills and a limit on falls, and one mission may ask for both. Whatever is set has to be done:

- `to`, `seconds`, `falls`, `first`, `fragile`: get there, in time, on your feet, ahead of the others, with most of it left.
- `meet` and `within`: get this close to somebody. Riding close is enough, because nothing here needs a stop.
- `tie`: stay near somebody, or in their track. It can go wrong for a few seconds and come back.

To add one, write a function in `List.h` and put it in the list. Its `key` is what stars are saved under, so never change that. `who`, `before`, `after` and `lost` are where a story goes.

The people in it are `Riders` with a `Part`: the same physics as everybody else, but they keep to their own speed, don't rest and don't make way. `core/Missions.h` runs whatever is on, and never touches the player's ride. Its first lines say how a host uses it. `core/GameUi.h` draws the list, the words, the names over heads and the result. There are no saved spots, ghosts or lifts in a mission, and a mission on the mountain can bring its own time of day.

**The campaign's first mission** has `school` set. It starts in the chairlift (`lift` metres from the top), and `core/School.h` holds what is taught at each difficulty: seven moves on Expert, six on Medium, five on Beginner. While a move is shown, `School::slow` gives the player a fifth of everybody else's time, except for the part that is explained, which `Tuning::quickEdge`, `quickLean` and `quickTwist` keep at its real speed, and `School::closeUp` brings the camera to it. A host steps only the player's ride and body by `Missions::slow()`, calls `Missions::prepare` before each step, and starts the ride again whenever `Missions::moves()` says so. The group goes back to the top until everybody knows it all. The second rider learns by themselves, or is another player: set `duo` and `seat`, and pass each copy's `packed()` to the other's `hear()`. `Together::share` carries it, and `Together::errand` is the mission that the host picked, for friends online and for the other half of a split screen alike. With more than two on the hill there is no campaign. `core/Pupil.h` is a scripted player for all of it, and `tests/test_school.cpp` puts it through every difficulty, slow learners and pairs included.

`tests/test_missions.cpp` gives each one to four scripted players, from careful to one who does nothing, and tries the same rules on other hills. `./test_missions last-sweep 6` tries one, six times each. They ride well but judge nothing: whether a mission is fun, or its tracks can be read, takes a person.

### An avalanche behind

`Mission::avalanche` puts one behind the player: `good-riddance` on the run The Runout, which is only ridden in that mission (`Level::story`). `core/Slide.h` is a line across the hill with a front in the middle and two arms in the woods, which run ahead so that a rider who looks down the hill sees it on both sides. `Missions.h` moves it, `Life.h` draws it as billows, and `Ambience.h` and `Blasts.h` let it be heard and felt.

It keeps close to whoever it is after: faster while it is far off, slower when it is near or they have fallen, and slower on Beginner and Medium. So one fall is not the end, but standing about is. Being caught starts the run again from the top by itself after about 3 s, without the scene there; with friends it waits for the button. The rest of the group ride ahead by their own `lead`, and whoever drops out of sight is brought back close behind the player.

`tests/test_slide.cpp` rides it with every skill, with a fall, and doing nothing.

An outing can also be one that has to be ridden well: with `deadly` a hole across the run that isn't cleared (a `Notch`, or a `Charge` with `across` above 1 and its walls `pit` metres straight down), or a fall while the land stands on end, starts it over.

**Falls that nobody gets up from.** `core/Gone.h` shows them: down a hole while the camera swings round over it, or off the land and away into clouds (`Life::bank`), and then black ink closes over the picture. The same ink creeps in from the edges about 3 s ahead of any place where that can happen (`MissionView::deadly`). Any other way to fail a mission closes in that ink too, and it creeps in as the end comes near: the clock running out, somebody getting away, the tracks getting lost (`Missions::nearing`). Something that chases the player sets `behind_`, how far back it is in meters, and calls `fail(Setback::Caught)` when it arrives. The ink always means that this run is about to end, so use it for nothing else. The first fall of each kind is free, once per player (`gone.1` and `gone.2` in the settings), except with an avalanche behind them. So keep the first such place in the campaign small, in plain view and by itself. The top of `Gone.h` says what a host has to do. A run without a mission can be like that as well: with `Layout::fatal` (`"fatal": true` in a level file) every gap in it ends the run, `Missions::watch` takes the place of `update`, and after the free one they start again at the top, with the race clock at zero. Practicing, they are only put back above the gap. `tests/test_fatal.cpp` checks it.

 `over`, `overAt` and `overTo` put some of an outing's group on the land overhead of a fold. With `loops` it ends at the top again, above tracks that stop there. `tests/test_valley.cpp` rides all of it.

`Mission::omens` puts odd things on an outing: `easy-money` on the run Easy Street, also only ridden there. `trips` says where the snow swells up under one of the cast, and it takes whoever of them the player can see. With `glows`, or any trips, a light on player 1 comes on at least 3 s before everything in the level that changes, and `lightUp` in `Missions.h` finds those in the `Layout` by itself. `grabs` slows time over the level's first gap until the player has hold of the board. `tests/test_omens.cpp` rides it at six paces.

## Scenes

Missions can have people talking before, during and after, in text boxes with their faces, while a camera shows the hill. Each is a text file in `data/scenes`, and its `README.md` says how to write one. `core/Scenes.h` reads and plays them and says what the camera sees, and `core/GameUi.h` draws the boxes, so the page and Unreal show the same. A host reads the files at the start (`SceneBook::readCast`, then `read` for each), passes its camera through `Menu::through`, and plays the letter sound when `blip` says so. While a scene hands over to the ride, a host multiplies what the player does by `reins` and the time it steps the ride by `pace`. Lines that `Sound/make_voices.py` has recorded are heard: it leaves their lengths and mouths in `data/private/spoken.txt`, which a host gives to `SceneBook::readSpoken`, and then plays `voiceClip` whenever `voiceSerial` changes. The words keep up with the voice, and nobody else on the hill starts talking meanwhile. A line whose words, mood or speaker changed has no recording until that script is run again, and is only written, with the letter sound. `tests/test_scenes.cpp` checks every file there.

## Dynamite

"Fire in the Hole" (`core/levels/Blasting.h`) has charges in the snow that go off ahead of the rider. A level lists them in `Layout::charges`: where, how wide, how deep. One with `through` above 0 stands against a wall of snow (`Layout::heaped`) and opens it. `Course::bare` is the hill as the blasts so far have left it, so the ride, the snow and the camera need to know nothing about craters. `core/Blasts.h` lights the fuses, sets the charges off, throws the snow about and says how loud, how shaky and how much rumble. Hosts call `Blasts::reset` at each start and `Blasts::step` before each step of the ride. They draw `Course::chargePiece` for each charge twice, before and after, when the level is built, and show one of the two, so a blast costs no time.

- A blast is never nearer than 16 m, so the ground does not change under a board (`BlastTuning::lead`, `least`, `most`).
- Riding with friends, everything has gone off already. The hill has to be the same for everybody. There is no ghost of the best ride here for the same reason.
- The run gives three ways through its crater field and two past the road that is blown out. A charge with `across` and `pit` takes the road from edge to edge. `seed` is chosen so that no tree stands where people go around a crater: after moving a charge or a way, run `test_blasts`.
- Craters stay when the rider goes back to a saved spot. A start from the top puts the charges back.
- Steepness is what throws people, not depth: 5.5 m from middle to rim takes 0.65 m of depth, and 0.8 m in the same width stops scripted experts.
- A path whose walls both reach 180 degrees has a roof between them, in the ride and in the picture. Under the hill the camera takes no notice of what stands on it, and in the air it looks at where the rider will land.
- After the tunnel, the drop from its lip to the hill decides whether anybody can land. About 3 m works, and the 5.6 m of the first version broke everybody. So for a steeper lip (15 degrees up) the tunnel dives deeper first. 20 degrees up broke half of the clumsy riders.
- The tunnel runs straight for its last 21 m. A bend there throws riders up the wall, and from the wall nobody leaves the lip upright.
- Inside a tunnel only its walls count (`Paths::inside`). The cliff over the way out is a metre from the wall in a straight line, and riders high on the wall ran into it.
- `Layout::cavern` is a hollow under the run, with a charge whose `lid` is its roof at the way in. Holes spread over the lid, then it falls in while the first rider is still 46 m away and the player 76 m. A brow just above it lets the player see that. What stands in there (`Boulder` with `drawn` false, `Scenery::buildCavern`) wants a clear way past.

`tests/test_blasts.cpp` checks all of that and sends scripted riders through the craters, round them, and through the tunnel.

## Ground that won't lie still

Pieces that any level can place in its `Layout`. "Restless Ground" (`core/levels/Restless.h`, now in the `resting` list) has each of them, to copy from. "Groundswell" (`core/levels/Groundswell.h`) is a whole run made of one of them, and "Lopsided" (`core/levels/Lopsided.h`) of two, the walls and the corkscrew. Both are runs for after the story (`isZany` in `Courses.h`): the trail map leaves them out until the last mission is done, or until Settings > Riding > "Zany runs" says "Open now". The rule behind all of them: the hill under a rider never changes. What is ridden is the ground as it will be once a move is over, and until then it is only drawn differently, by where the rider is and nothing else. So other riders, tracks, the camera and scripted riders need to know nothing about it, and a move is always over before anybody gets there.

| Call | What it does |
|---|---|
| `leans(x0, x1, degrees)` | One side of the run comes up, and the ground leans down to the right, or to the left below 0. 9 to 11 degrees is plenty. The middle comes up too, so a steep one is a climb at first |
| `walls(x0, x1, which)` | One side of the run (1 the right, -1 the left) curls up from a flat floor like a quarter pipe and ends in a face of 72 degrees, 8 to 11 m high. `heaveHalf` is where its lip stands, so about 4 m past the edge of the run leaves room to ride. This is what to use when the rider should see that the ground did something: a lean of 10 degrees was hardly noticed |
| `waves(x0, count, long, high)` | Waves rise across the run ahead. 38 m long and 2.7 m high throws a fast rider and lets a slow one soak it up. It takes a slope of 15 degrees, or a rider who stops in a trough stays there |
| `corkscrew(x0, x1, turns)` | The land rolls right over about the way the rider goes. Down stays toward the snow. 300 m for one turn |
| `charges`, with `hangs` | A burst with no dynamite to see: the snow jumps, then flies up in jets that slow and stop in the air until the rider has gone through. `ramp` builds a wave in front of the hole, to fly over it |
| `snaps` | A tree that shakes, then folds at the trunk. The stump stays upright, and the crown lies level across the run |
| `swell(x0, count, long, high, tip)` | The same with sharper crests, and they come rolling up the hill from further down. Each leans `tip` degrees to one side and the next to the other. A crest of 2.4 m every 38 m still throws a fast rider |
| `swells(x0, up, lean)` | One sea given by its height and its lean, for crests that stand on the left and the right in turn. "Groundswell" has both kinds |
| `seaFrom`, `seaTo` | Between them the near side of every wave gets a brushed wash (`FoldSea` in `Look/fold.hlsl`, `Swell` in `Look/snow.hlsl`). Without it a wave straight ahead is only one thin line |
| `seaWash` | How strong that wash is, 0 to 1 |
| `carries(lip, high, run, gap, hole, lands, back)` | A kicker and its landing that come up in front of the rider, `wide` m to each side of the line. With `hole` there is a cut across the run between them that nobody gets round |
| `folds`, `heaves` | What the first three are made of, for other shapes |

- A heave with `sharp` set has an edge, such as a lip. While it rises it is drawn from a profile of its own with 28 points (`Folding::Strip`), for the next 16 of them, and it has its own `half` and `soft` in place of `heaveHalf`. `core/levels/OnceMore.h` is made of these and `tests/test_once_more.cpp` checks and rides it.
- Heaves reach `heaveHalf` to each side of the line and come down to nothing over the next 14 m. Two of them may not overlap. `core/Fold.h` works both out, and `Look/fold.hlsl` draws them.
- `core/Stillness.h` holds the places where loose snow slows to a stop. Anybody can own a list of them. A spot with `own` stops only the snow that the hill threw up, so that what boards throw doesn't fill the air and use up all the grains.
- A tree's `shake` and `folds` say how long the warning lasts and how fast it goes. The shake looks the same in every level, so that it can be learned. It is down 1.7 s before a rider who keeps their speed gets there (`core/Snaps.h`), and only then is the crown solid. It never comes down on a rider: until they have moved away it is only a picture.
- The crown is about 6 m long. Leave a way past its tip that doesn't start inside a turn: right after the corkscrew half the scripted riders hit it.
- A tree that folds is always a full-grown fir, with no lights on. `Look/snap.hlsl` bends it, and takes off the boughs next to the hinge so that the bare trunk shows. Its shadow stays as it was.
- With friends, everything has gone off and every tree lies already, as with dynamite.

`tests/test_restless.cpp` checks all of that and rides the run.

## Old tracks to follow

`Layout::traces` lists tracks that were there before anybody came down today: how far each keeps to the side of the run's middle, where it comes in from the woods and ends, and whether skis or a board left it. They are real dents, laid when a mission starts, so a board feels them. "First Chair" (`core/levels/OldTracks.h`) has five.

A trace with `glows` is a ribbon of light too (`TreeLights::ribbons`, drawn by `Look/bulbs.hlsl`), and several of them make a track that splits: `Following.h` asks for the nearest. `Notch::less` makes a gap shorter at one side, so that there is a side to choose. `Snap::folds` at 0 is a tree that only stands in the way.

Land that hangs in the air until the rider comes needs two heaves with the same curve, one of them upside down: the first moves, and the second is long done (`from` far behind the start), so that together they leave the hill as it was. `NightTrail.h` has a function for it.

`Fold::zips` is a curl that closes from behind, like an avalanche made of the hill itself. The mission moves its front (`Missions::zip`), and the ink follows how close it is.

A mission with `returns` ends its ride in the cabin (`AtCabin.h`), `flows` goes straight on with the next one, and `credits` shows the cards in `core/Credits.h`, by how far down the run the player is.

`Mission::top` names another mission. When the live scene at the end says `act moved`, everybody stands at the start of that one from one frame to the next, on its hill and in its light. `topHours` sets another time of day. The hosts need nothing for it: it goes through `Missions::moves()` and `start()`. `omens.marks` says how far down each word of `odd` after the light happens.

Set aside: `somebody()` in `missions/List.h` says how to bring it back, and its scene is in `data/scenes/aside`. A mission with `follow.wide` above 0 asks the player to stay that close to one of them (`core/Following.h`). Away from all of them for `calls` seconds somebody says so, and after `loses` it starts again. `follow.around` names a way that is fine to take instead. The group rides behind the player there, so that the only tracks ahead are the old ones. `Gem::hum`, from 0 to 1, is how well the player follows, and the sound bed `hum` goes by it.

The first version of the run was as narrow on its steep pitches as between them, and hardly a scripted rider got down. Pitches are 20 m wide now, stay wide for 70 m after they end, and only the benches between them are tight.

## Saved spots

`core/SavedSpot.h` lets the player save a spot while balanced and go back to it after a fall. Everything returns as it was: the ride, the snow, the pose, the clock and any lesson. Without a spot of the player's own, the ride keeps up to three by itself, each from a calm moment that the rider then stayed up for. After three returns to one of those it gives an earlier one, in case the spot was the problem. Lessons keep none by themselves, because they are short.

For the first moments after a return the saved hands ride on and then give way to the player's, so a stick still held from the fall is not a second fall. `stuck()` is true when the rider has come to rest where the hill pulls less than the snow holds. `tests/test_spots.cpp` checks all of this and sends scripted learners down every level.

## Practicing one spot

`core/Practice.h` places a start anywhere on a run, with a speed and a direction, to be ridden again and again. It opens from the pause menu, or with d-pad down or Tab after a fall, and first offers the spot three seconds before the fall, at the speed and direction the rider had there. The left stick or W, A, S and D move it, and up, down, left and right set speed and aim. Moved along a line that was just ridden, it takes over the speed from there until the player chooses one. A spot in a tree, over a gap or on a cliff is refused.

The rider is drawn at the start while it is placed, and the real ride waits in `SavedSpots::hold`. Once they drop in, the start is a saved spot (`plant`), so every try has the same snow, clock and first moment. In practice one press of Circle, B or R goes back at once, standing or down. Nobody else is on the hill, dynamite is set again for each try, and no best time counts. Restarting from the top, or picking another ride, ends it.

It is offered when riding alone, outside lessons and missions, and not on hills with tunnels or paths in the air, where a spot on the map has no one height. `Commands::practice` tells the host what to do; the top of `Practice.h` lists it. `tests/test_practice.cpp` moves a start down every hill and goes through the menus.

## The ink look

`Look/*.hlsl` is compiled by both the browser page and Unreal, so tune it in the page and it carries over. `ink.hlsl` turns the finished picture into ink on paper: dark becomes ink, pale snow is bare paper, white is paint, and a strong red keeps its colour. `snow.hlsl` tones the snow and the track, `spray.hlsl` paints flying snow, `sky.hlsl` paints the ridges, valley, cloud and sun behind everything, and `flakes.hlsl` places falling snow, and `grow.hlsl` lets a tree's branches grow out of its next simpler shape as you come near, so that no swap shows (the models must carry the way there; `make_look.py` says so if they do not). `core/Daylight.h` lists the times of day that set them. After a change, rebuild the Unreal materials with `Look/make_look.py`; the command is at its top. `Look/make_textures.py` makes the textures.

## Light and shadow

`core/Daylight.h` lists the times of day, and `lightFor` in `core/Scenery.h` picks one for each course. `core/ShadeMap.h` works out every shadow that never moves, from the land, trees, towers and rocks, once per course and light. At the first light level it takes about a tenth of a second and costs the graphics card one texture lookup, so only the rider and the park features need live shadows. The same map keeps, in `open`, how much of the sky a tree or a rock hides from the snow round its foot (`Scenery::feet`), and `Footed` in `Look/snow.hlsl` paints that as a soft wash. It stands in for ambient occlusion, which blackens the rider too. The open mountain has no such map, so it has none of this shade yet. Live shadows soften with distance in the browser (`SUN_WIDE` in `rig/main.js`); in Unreal `r.Shadow.FilterMethod=1` does the same, but it is off, because it cost 0.5 ms and hardly showed. `Course::firmAt` says where the snow is packed, and there `Crust` in `Look/snow.hlsl` gives it a fine grain that catches the light; it is only drawn, and the ride knows nothing of it. In Unreal, `SceneryActor` holds the sun, the sky, the ink pass and everything beside the run, and `-light=0` to `-light=3` shows one light everywhere.

`core/LightLevel.h` lists three light levels, from what a laptop with built-in graphics gets to what a strong card can do: finer standing shadows, live ones that reach further, long low shadows across the snow. The player picks one in Settings, or leaves it to `LightChooser`, which goes by how long the graphics take over a picture. A change stops the game for a moment, so it waits for a restart, a new course or a menu. In Unreal `-lightlevel=1` to `3` forces one, and the log says when it changes. The page cannot time its graphics, so automatic is always the first level there. What each level costs is a guess until it has been measured on a strong card.

    g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_light.cpp -o test_light && ./test_light

## Using it in Unreal

The project in the repository root (Unreal 5.9) runs this physics and these courses directly. The rider reads the ground from `Course::sample`, not from a trace, so it feels the same shapes as the browser page. Axes match Unreal, but units are metres and radians, so convert at the boundary, and call `step` at a fixed 120 Hz.

`tests/rides.h` lists scripted rides and where each one ends. The command-line tests and the Unreal automation tests (`SnowboardCarve`) both replay them, so any drift between the two shows up.

Materials, models and the ink pass are set in Project Settings > Game > Ride Look. The models are not in this repository: put them in `SourceArt/rider`, `SourceArt/trees` and `SourceArt/brush`, then run `Look/make_look.py` to import them. The `RiderModelMatchesPose` test checks that the import is the right way round and the right size. `-course=1` to `-course=4` picks the first course.

## The time of day

Every level keeps one light of `core/Daylight.h`, but on the open mountain the day goes by. `core/DayClock.h` reads the hour off the computer's own clock, so friends share it without sending it: a day takes 20 minutes, 17:00 to 19:00 five of them, and the night two. Downhill is south there, so the sun crosses the sky ahead of the rider. It is painted lower than its light comes from, or it would seldom be in the picture. `#hours=17.5` on the page and `-hours=17.5` in Unreal hold the time.
