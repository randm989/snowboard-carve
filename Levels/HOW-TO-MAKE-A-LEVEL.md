# How to make a level for Heelside

A level is one text file in this folder. The game reads it, shows it on the trail map under **Yours**, and you can ride it. There's nothing to build or install, and no editor to learn. This page has everything a person or a language model (an LLM such as Claude) needs to write one.

**The easy way:** give your LLM this page and `sawmill.json`, the example, and say what you want to ride: "a steep, narrow run through trees with a frozen stream across the middle". If your LLM can read and write files on your computer, point it at the folder of the game and it finds its way from `AGENTS.md` there. It can do the whole loop below by itself. If it can't, save what it writes as a file here, and paste the report back to it.

**The loop:**

1. Save the level as `Levels/<name>.json`. The name of the file is the level's own, so keep it once you have best times on it.
2. Start the game, or leave it running. It looks at this folder once a second. If you're riding the level you just saved, pause: it's rebuilt around you, and you ride on from where you are. After a fall you're put a few seconds ahead of it.
3. Scripted riders try it, which takes a few seconds, and the game writes `Levels/<name>.report.md`. That says what's wrong with the file, with line numbers, or who got down, where and how the others fell, and who used what you built.
4. Read the report, change the file, save it again.

`Ride.bat -level=<name>` starts the game right on it. To give a level to a friend, send them the `.json` file for their own `Levels` folder. A level is only numbers and words and can't run anything, so one from a stranger is safe to try. You can't ride your own levels together with friends online yet.

## How to think about a level

- `x` is **metres down the hill** from the start. The finish is at `length`.
- `off` is **metres to the right of the middle of the run** at that `x`, as the rider sees it going down. Left is negative.
- Angles are in **degrees**, sizes in **metres**.
- Lay everything out as if the run went straight down. `winding` then bends the whole of it, with everything on it.
- Wherever this page says *changes down the hill*, give one number, or a list of places `[[x, value], [x, value], ...]` with `x` going up. The game draws a smooth curve through them, and before the first and after the last place the value stays the same.
- The file is JSON. Comments (`// like this`) and a comma after the last thing in a list are fine. Every name has to be one from this page: a slip such as `"wdith"` is reported, not ignored.
- Words that players see can only have plain English letters, numbers and punctuation.

The smallest level there is:

```json
{
  "format": 1,
  "name": "My First Run",
  "length": 500
}
```

That's 10 degrees steep, 26 m wide, groomed, with woods on both sides.

## The game's own runs

Some runs of the game are files here too: `blasting.json`, `boarder-cross.json`, `high-wire.json`, `ricochet.json` and `tree-run.json`. Each says `"replaces"` and the key of its run. It **is** that run: change it and the run on the trail map changes, while you ride it too. Its name, sign, best times and goals stay, because the game goes by the key. A file that can't be read leaves the run as it was before.

Want to build on one without changing it? Copy it under another name and take out the line with `"replaces"`. To get the game's version back, put the file back as it came.

## What makes a good one

- **Say what the level is about in one sentence**, and let everything serve it. One idea, shown gently first, then again, then harder, beats ten ideas.
- **Something every ten seconds.** Riders do 10 to 19 m/s, so about every 100 to 150 m there should be a change: a feature, a bend, a steeper bit, a view.
- **Let people see it coming**, from about 40 m away. Straight-down steepness hardly shows. Trees, banks, a black line painted along a lip and the shadows of trees do.
- **Make it wind.** Real runs rarely go straight. Swing `winding` by 15 to 40 m, hold a direction for 60 to 150 m, then turn. No two swings alike. **On steep, narrow runs swing far less**: at 18 degrees and more, and under 18 m wide, move at most about 20 m across in 120 m down, or nobody makes the turns.
- **Straighten out for jumps, boxes, rails, gaps and arches.** Give `winding` two places with the same value, from 50 m before the lip to 40 m after the landing.
- **Size a jump for somebody who jumps.** Pressing jump at the lip adds about 6 to 10 m to gliding off it. At 55 km/h it comes down some 15 to 20 m past the lip, at 75 km/h 25 to 30 m. Keep the hill easy up to a few metres before that, then make it 30 to 36 degrees steep. If `pitch` turns steep right at the lip, the fall is higher, not softer.
- **Let turns set the speed.** If one can point it straight down, every jump is too short for the speed. Put a wall right before each jump, and no long straight between two features.
- **Land on a slope.** Put the landing where the hill is steep, at least 12 degrees: raise `pitch` just after the lip and ease it off 30 m later.
- **Never trap anyone.** Keep the hill going down by about 3 degrees everywhere, or slow riders get stuck in dips.
- **Steepness by sign:** green 6 to 10 degrees, blue 10 to 16 (real ones up to 22), black 28 to 33 in its steep parts with breathers between them, double black 34 to 40. Black also has to be hard to ride, and a double black dangerous: give it a gap that has to be jumped. Pitch alone only adds speed. What makes a run hard is being narrow, winding, bumpy, tilted or icy.
- **Width:** greens 30 to 50 m, blues 20 to 35, blacks 10 to 20. Under about 8 m riders need to be good.
- **Length:** 400 to 600 m teaches one thing in under a minute. 1000 to 2000 m gives a flow. Over 3000 m takes longer to load.
- **Speed:** about 10 m/s after the first hundred metres, 14 to 16 after a long stretch at 10 to 12 degrees, 17 to 20 at 18 degrees and more. Ease `pitch` off for 40 m before something that has to be hit slowly.
- **Jumps:** start with a `height` of 0.5 to 1 m. At 12 m/s a 1 m jump flies about 10 m.
- **How tight can turns be?** A carved turn needs a radius of about 6 m at 8 m/s, 10 m at 10 m/s, 15 m at 12 m/s, 19 m at 15 m/s and about 28 m at 19 m/s.
- **Read the report as a comparison.** The riders are scripted. A beginner is slower, and so may get over a jump that throws the expert. As a rough aim: the expert gets down 10 or more times of 12, the middling rider most times on a blue and some on a black, the beginner nearly always on a green and about half the time on a blue, and the rider who does nothing should fall on anything but a green.
- **Lots of falls at one place** nearly always mean one thing there is wrong: something solid in a bend, a jump that lands on the flat, a feature in the line.

## Everything a file can hold

Only `format`, `name` and `length` have to be there. Numbers in brackets are what's allowed. "26" after "without it" is what you get if you leave it out.

### About the level

| Name | What it is |
|---|---|
| `format` | Always `1` |
| `name` | Up to 28 letters |
| `author` | Up to 28 letters |
| `about` | A few words under the name, up to 30 letters |
| `note` | One or two sentences for the trail map, up to 110 letters |
| `rating` | `green`, `blue`, `black`, `double black`, `park` or `freeride`. Without it: blue |
| `light` | `morning`, `midday`, `evening`, `snowfall` or `low sun`. Without it the game picks |
| `people` | Other riders on the hill (0 to 40). Without it: 30 on a green, 11 on a blue, 8 in a park, 2 or 3 on a black, 1 on a double black, 5 on freeride |
| `replaces` | Only in files of the game's own runs, such as `ricochet.json`: the key of the run whose shape this file is. See [The game's own runs](#the-games-own-runs). Leave it out of a level of your own |
| `whitebox` | `true` for a run that is only its structure so far, to find out if it's fun before it gets a theme. It's then under **Whitebox** in the list, not under **Yours** |
| `race` | A timed race: `{"start": 5}`. The clock waits at 0 until the rider crosses a line painted that many metres below the top, 1 to 60, and stops at the finish, even if they fall in between. Make the drop-in begin at that line. A race with `whitebox` is listed under **Boarder cross**. With a `route`, `"raceDay": true` sets up the day: an arch over the start, black edges, flags inside every bend and beside every lip, lines on the jumps and rollers, a crowd and the judges. They go by the route and the jumps, so they move with them. Give those jumps `"poles": false` |
| `skills` | `true` for an obstacle course on one narrow lane, with open edges or walls beside it. With `whitebox` it's listed under **Skills**. Give it `drops` with `"lost": true` along the lane, `gaps` about every 46 m, 2 to 3 m wide, and `restarts`. Make the lane weave, 5.5 m to each side, with each gap halfway across, or it can be ridden dead straight. In the bends, put a log, a rock or soft snow on the inside, so that the short way has its price. Keep `pitch` at 3 or 4 degrees between the breaks, so that nobody gets faster than about 55 km/h. See `single-file.json` A bend is best with a bank outside it: make the run about 1.5 m wider there, `flat` small, and `bankLeft` or `bankRight` 34 or so. See `thirty-tries.json` for rails over gaps and walls to ride over, and `block-by-block.json` for hollows to pump: made of `mounds` with a `height` below 0, a tap of jump on the roll between two, a hop over each gap |
| `restarts` | Where whoever goes over an edge or into a gap starts again: `[{"x": 120, "speed": 8}]`, `speed` in m/s. The last one they came past counts. Without any, the game picks a place, which is 78 m above a gap where there is room. On a run with `restarts`, whoever stops in a dip or right before a gap is put back too |
| `luck` | A whole number. Another one puts the trees in other places |

### The shape of the hill

| Name | What it is |
|---|---|
| `length` | Metres from the start to the finish (100 to 5000) |
| `pitch` | How steep, in degrees (-15 to 50). *Changes down the hill.* Without it: 10 |
| `width` | How wide the run is, from edge to edge (4 to 320). *Changes down the hill.* Without it: 26 |
| `winding` | `{"path": [[x, off], ...]}`: how far the whole run swings to the right (up to 120 either way). It can't go further across than down: 100 m of swing needs well over 100 m of hill. Also `dig` (0 to 1, how deep the run is cut into the hillside where it crosses it; without it 0.7) and `hold` (0 to 1, how much the ground leans to hold you in the turns; without it 1) |
| `route` | For a run that really winds: draw the way down first and hang everything else on it. `{"legs": [[metres along the run, degrees off straight down, metres the bend takes], ...], "start": 0, "banks": 28, "dig": 0.9}`. Each bend says where its middle is, which way the run heads after it (-65 to 65, right is above 0) and how long it takes. **With a route, every `x` in the file is metres along the run**, `off` is square to it, and `length` is measured along it too. `banks` (0 to 50 degrees) raises the outside of the bends by itself. A corner sharper than 14 m round is refused. Gaps, cliffs, tabletops, kickers, boxes and rails point straight down the hill, so they need a place where the run does too. See `the-gully-route.json` For a race course, `"bankShare"` (0 to 0.9) makes each bend a berm: that share of the width is wall, 0.8 is most of it. `"pinch"` (0.5 to 1) is how wide the run is in a bend, against its width elsewhere. `"steady": true` lets a bend be equally tight all along, which suits berms. Leave 6 m or so between a drop and the wall below it, or whoever comes down there falls A bend may have a fourth number, the share of it in which it gets tight (0.06 to 0.5). With 0.1, bends of 36 m that follow each other at once and swing between -33 and 33 go from bank to bank with no straight between. `"walls"` (0 to 50 degrees) is the other way to do it: a plain wall outside each bend on top of the banks there are, for which `banks` has to be 0. `"wallsLeft"` and `"wallsRight"` are how much of it is left on that side (0 to 1, *changes down the hill*), so that a trail can go over it. `"wider"` (0 to 20 m) gives the run more room in each bend, `"easier"` (0 to 12 degrees) takes that much off `pitch` on the way into it, and `"shelf"` (0 to 60 m) is how far beside the run the ground stays level. See `ricochet.json` |
| `line` | Bends only the run, not what lies beside it (-100 to 100). *Changes down the hill.* `winding` is nearly always the one you want |
| `startOff` | Where the rider starts, metres to the right of the middle |
| `side` | How far the hill goes on beyond the middle, each way (20 to 150). Without it, enough for the run and its woods. Set it to 60 to 100 when a river or a trail goes further out |

### The sides, and how the ground lies

| Name | What it is |
|---|---|
| `flat` | How much of the width in the middle has no bank (0 to 320). *Changes down the hill.* Without it, half the width when there are banks |
| `bankLeft`, `bankRight` | How steeply the ground rises beyond `flat` on that side, in degrees (-20 to 65). Below 0 it falls away. *Changes down the hill.* 5 to 10 looks natural, 30 and more is a wall to ride |
| `shoulder` | How many metres a bank goes on rising (1 to 60). Without it: 12 |
| `tilt` | The whole run leans, in degrees (-15 to 15). Above 0 the right side is higher. *Changes down the hill.* 2 is already felt, 6 is hard |
| `heap` | Raises or lowers the middle, in metres (-20 to 20). *Changes down the hill.* |
| `chop` | Small lumps everywhere, metres high (0 to 0.3). *Changes down the hill.* |
| `ground` | `{"woodsEdge": 8, "across": 0.3, "along": 0.3, "luck": 1, "clumps": true, "benches": 0}`: how ragged the edge of the woods is (0 to 20 m), how uneven the ground is across and along (0 to 1.5), whether trees stand in clumps, and flatter and steeper steps down the hill (`benches`, 0 to 1) |

### Snow and trees

| Name | What it is |
|---|---|
| `snow` | What lies on the run: `groomed`, `powder`, `medium`, `deep`, `chopped`, `ice`, `untouched` (a tree run's snow) or `churned` |
| `snowBeside` | The same for beyond the run's edges. `snowBesideShare` (0 to 1) is how much of it lies there. Without it: 1 |
| `snowPatches` | `[{"from": 100, "to": 140, "left": -8, "right": 8, "snow": "ice", "amount": 1, "blend": 8}]`. `left` and `right` are places across the run, measured like `off`. `amount` 0 to 1. With `"follows": true` a patch swings with the bends instead of lying straight down the hill. On a groomed run, soft or cut-up snow that covers only part of the way is drawn with short ink strokes, so that riders see it from about 40 m and can choose |
| `woods` | How thick the trees beside the run are (0 to 1). *Changes down the hill.* Without it: 0.7 |
| `glades` | Trees on the run itself (0 to 0.6). *Changes down the hill.* 0.1 is already a lot |
| `rocks` | Boulders beside the run (0 to 0.3). *Changes down the hill.* |
| `treeless` | `true` for a place above the trees |
| `remote` | `true` for no lift, no huts and nobody's fences |
| `poles` | `true` for a black line painted on the snow along both edges of the run |
| `trees` | Single trees: `[[x, off], ...]` |
| `oldTrees` | The same, but old firs, half as tall again, to be seen from far off |
| `planks` | `true` puts old planks along the top of the wall outside each bend of a `route` |
| `boulders` | `[{"x": 200, "off": 12, "size": 1.2}]` (0.4 to 5) |
| `lines` | Black lines painted on the snow, as the crews of real courses do, to show a lip or an edge: `[{"points": [[x, off], [x, off]], "width": 0.3}]`. Between its points a line follows the bends of the run. One across the run needs a `width` of about 0.6 to be seen. Nobody feels it |
| `markers` | Short dabs of black paint on the snow, to show where something is: `[[x, off], ...]` |
| `gates` | Short painted lines at both edges of the run: `[x, x, ...]` |
| `islands` | A stand of trees that splits the run: `[{"x": 170, "side": "left", "length": 60, "width": 14, "gap": 9}]`. `gap` is the way left open on its far side |
| `hedges` | Rows of trees right along both edges: `[{"from": 100, "to": 200, "apart": 3.6}]` |

### Bumps in the snow

| Name | What it is |
|---|---|
| `rollers` | Waves across the whole run: `[{"x": 200, "count": 3, "spacing": 14, "height": 0.6}]`. `height` at most an eighth of `spacing` |
| `mounds` | One smooth lump, or a hollow with a `height` below 0: `[{"x": 200, "off": 0, "length": 14, "width": 9, "height": 0.8}]` |
| `moguls` | Bumps in rows, each row half a bump to the side of the one above: `[{"from": 200, "to": 300, "left": -8, "right": 8, "along": 8, "across": 4.4, "height": 0.45}]`. `across` is to the next bump in the row, `along` to the next one straight below, two rows down. `along` 4 to 30, `across` 2.5 to 18. `height` 0.1 to 2.5: over 0.5 is hard on a steep slope with small bumps, while bumps of 20 by 11 m can be 1.5 to 2 m tall. `powder`, 0 to 0.5, puts that much soft snow on their tops and scrapes the troughs firm |
| `pillows` | A boulder under deep powder, for slopes of 28 degrees and more: `[{"x": 300, "off": -6, "height": 1.9, "length": 5.5, "width": 5.6, "snow": 1.3}]`. `x` is its brow, where it drops off. `length` is how far above that it begins, and `snow` how deep the powder on it is: from about 1 m a rider has to sit right back or goes over the nose. Stack them with each brow about `length` + `height` above the next one, no two alike, and leave a way round at least 6 m wide |
| `spines` | Sharp ridges running downhill: `[{"from": 200, "to": 320, "off": -6, "height": 2, "left": 8, "right": 8, "lean": 0, "bow": 0, "luck": 0}]`. `left` and `right` are how wide each side is, `lean` how far it runs across per metre down (-0.5 to 0.5) |
| `cliffs` | A step to drop off: `[{"x": 300, "left": -10, "right": 6, "height": 1.2, "runUp": 13}]` (`height` 0.3 to 4). Leave a way round for the careful, at least 6 m wide, and don't let an edge of the cliff end in the middle of the run, where everybody rides: its sides are solid |
| `drops` | An open edge beside the run: `[{"from": 300, "to": 500, "side": "right", "off": 2.5, "depth": 40}]`. `off` is metres beyond the run's edge. It's at its deepest from `fullFrom` to `fullTo`. `face` (3 to 80) is how many metres across it takes to go down. Whoever goes over one deeper than 6 m is put back on the run; `"lost": true` or `false` says so yourself. It's at least 60 m long, or 24 m with `"lost": true`. It works with a `route` too: one on the low side of every stretch that goes across the hill leaves no easy way down, as in `hang-time.json` |
| `gaps` | A break right across the run that has to be jumped: `[{"x": 400, "gap": 2.5, "depth": 14, "past": 22}]`. `gap` is 0.5 to 14 m: riders at 55 km/h clear 7 or 8, and 11 takes 60. **Needs a jump with the same `x`**, as wide as the run, a rail or box from edge to edge, or with `"bridge": -10.5, "bridgeWidth": 6` a bridge of snow beside it, that far to the right of the middle. Whoever falls in is put back above it, and the clock runs on |
| `fatal` | `true`: whoever falls into one of the `gaps` starts again at the top. Black ink comes in from the edges of the picture before each. Make the first one small and easy to see, with 60 m to build up speed for every one. See `cross-mind-the-gap.json` |
| `pitchOvers` | Short steep rolls across the run: `[x, x, ...]` |

### Jumps, boxes and rails

For all of them `x` is the lip, or where the box or rail begins. The run up is above it. Give each about 40 m of straight run before it.

| Name | What it is |
|---|---|
| `jumps` | A jump that lands on a slope: `[{"x": 356, "off": 0, "width": 8, "runUp": 8, "height": 0.8, "landing": 15}]`. `height` 0.1 to 4 and at most a quarter of `runUp`, `landing` in degrees (4 to 80). Also `crest` (how round the top is, 0.1 to 30, more is sharper), `foot` (how round the bottom is), `gap` (a hole behind the lip, 0 to 20), `second` (with a `gap`: the far side stands this many metres high and the landing begins there, 0 to 5. As high as `height` it's a table top, higher a step up, lower a step down), `notch` (how deep the snow drops right behind the lip then, 0 to 1), `scoop` (a dip before the run up, 0 to 2), `poles` (`false` leaves out the black line along the lip), `sides` (how many metres its sides take to come down, 1 to 15. Without it 3; a tall jump needs 7 or more), `turn` (degrees to the right of the way the run goes there, -60 to 60). `drop` shapes the hill under the jump, so that whoever jumps off the lip lands on a slope and not on the flat: `{"from": 13, "full": 25, "steep": 30, "to": 42, "base": 8, "after": 20}` holds `base` degrees until `from` m past the lip, is `steep` from `full` to `to`, and then takes the speed out again for `after` m. Those numbers suit 50 to 80 km/h For a **hard drop** instead of a jump, where shallow snow ends at an edge, make the landing nearly upright: `{"x": 300, "width": 20, "runUp": 13, "height": 1.6, "crest": 20, "landing": 78, "foot": 0.2, "sides": 8}`, on 11 degrees of `pitch` that turn into 10 right behind the edge and 31 from 16 to 31 m past it |
| `tabletops` | A park jump with a flat deck: `[{"x": 300, "off": 0, "runUp": 12, "height": 2, "deck": 7, "landing": 18, "width": 7}]`. Here `landing` is its length in metres. `sideLeft` and `sideRight` (2 to 25, without them 6) are how far its sides take to come down: make one 12 or so and you have a hip, to land on sideways. Where the sides of two meet they are one pile of snow, so tabletops of different sizes can stand close beside each other: end their decks at the same place and let them share one steep stretch of hill as the landing. See `pick-a-lane.json` |
| `kickers` | A small ramp with nothing behind it: `[{"x": 200, "off": 0, "runUp": 5, "height": 0.6, "width": 4}]` |
| `boxes` | Metal, so ride it flat: `[{"x": 200, "off": 0, "length": 9, "width": 3, "height": 0.2}]`. With `"jumpGap": 2` there is a kicker that far in front of it. It can bend: `"swings": [0, 1.1, -1.1, 0]` is how many metres it goes aside, from its near end to its far end, evenly spread, and it banks by itself in the bends, for a rider at `speed` (m/s, 17 without it). `"heights": [1.5, 1.1, 0.6, 0.15]` is its height in the same way, so it can hump, step up, or slope down as a landing for the kicker before it. Up to 60 m long. Give a bend about 10 m for each metre it goes aside, and more where riders come fast |
| `rails` | `[{"x": 200, "off": 0, "length": 10, "height": 0.35, "bar": 0.4}]`. `bar` is its width (0.1 to 1). Hard. Over one of the `gaps`, from before its edge to past the other, it's the bridge. `aims` (-4 to 4) is how many metres further to the right it ends than it begins, and whoever gets on it has to come in at that angle. `jumpGap`, `swings`, `heights` and `speed` as for boxes |
| `quarterPipes` | One curved wall running down the hill, to ride up, turn on and come down again: `[{"from": 300, "to": 366, "off": 13, "side": "right", "height": 3.4, "steep": 52}]`. `side` is the side of the run it stands on, `off` its lip, `steep` its angle there. Also `deck` (how wide it is on top), `lean` (how far it runs across per metre down, -1 to 1), `grow` and `sink` (the metres it takes to rise and to end, 14 and 16). It follows a winding run. Put the next one on the other side, about 90 m on |
| `spineJumps` | The same with a face on both sides: ride up one, fly over the top and land on the other. `[{"from": 300, "to": 380, "off": -5, "height": 1.8, "steep": 38}]`. Steeper than about 40 degrees, most riders fall on the landing. Leave 8 m of run on both sides |
| `rockBeds` | Bare rock across the snow, at most 40 m long: `[{"from": 200, "to": 212, "left": -10, "right": 10}]` |
| `pipes` | A halfpipe: `[{"from": 300, "to": 420, "off": 0, "floor": 3.2, "radius": 5, "steep": 84}]`. `radius` is how high the walls curve, `steep` their angle at the top: from about 78 on a jump off the edge comes down in the pipe again, and at 70 or less it lands on the flat on top. `grow` and `sink` are the metres it takes to rise and to end, 25 and 30. All of it is snow packed almost as hard as ice, whatever snow the level has |

### Small things to ride

| Name | What it is |
|---|---|
| `features` | `[{"kind": "log", "x": 200, "off": -4, "height": 0.5, "width": 4, "turn": 0}]`. `height` 0.1 to 1.5, `turn` in degrees. The kinds: `rock` (ride up it and off), `log` (lies across), `beam` (a log to ride along), `lip` (a small kicker), `knuckle`, `bank` (a side hit, at the run's edge), `hump`, `rolls`, `ledge` (a step of rock to drop off), `spine` (a ridge down the hill), `bowl` (a round hollow), `pillows` (soft lumps to bounce down), `stump`. Most come in several sorts, see below |
| `scatter` | `{"every": 60, "luck": 1}`: the game puts such things on the run by itself, about that far apart (25 to 400), clear of everything else. `from` and `to` if not everywhere |
| `tunnels` | A snow tunnel over the run: `[{"x": 300, "off": 0}]`, at least 40 m from the start. Give it 60 m of straight run first |

Say which one you mean with `"sort"`. Without it you get the first. Mix them, and turn logs and beams a little, or the run looks stamped out.

| Kind | Sorts |
|---|---|
| `rock` | `boulder`, `slab` (a long tilted plate), `twin` (two with a slot between) |
| `log` | `fallen`, `leaning` (one end higher), `stack` (cut trunks), `sawn` (short and thick), `pair` (two, one after the other), `snapped` (a gap in the middle) |
| `lip` | `straight`, `skewed` (throws you to one side), `step down` (the snow behind it is lower), `gap` (a hollow behind it) |
| `beam` | `level`, `rising`, `twin`, `bowed`, `kinked`, `planks` (a footbridge) |
| `ledge` | `straight`, `stairs`, `horseshoe` |
| `hump` | `round`, `long`, `pair` |
| `rolls` | `even`, `growing`, `staggered` |
| `spine` | `straight`, `winding` |
| `stump` | `single`, `row` |

`"taller": "left"` or `"right"` picks the higher side of `leaning`, `skewed`, `staggered`, `pair` and `pillows`. Beams only work where the run goes straight and is level across.

### How big a jump should be

Count the seconds in the air. The report says how long riders were up.

| Jump | In the air | Landing |
|---|---|---|
| Small | 0.5 to 1.5 s | not needed |
| Medium | 1.5 to 2.25 s | a slope as steep as riders come down, about 30 degrees |
| Big | 2.25 to 3.25 s | the same, and longer |

A `lip` needs a `height` of 1.05 to 1.25 for 0.6 to 0.8 s of air at the usual 10 to 13 m/s. A medium jump that works: `{"x": 288, "off": 8, "runUp": 15, "height": 2.7, "deck": 15, "landing": 46, "width": 8}` with the hill at 29 degrees from 10 to 42 m past the lip, and riders arriving at 18 m/s.

### Other ways down

| Name | What it is |
|---|---|
| `sideTrails` | A second way that leaves the run and comes back: `[{"name": "The Log Road", "hint": "Soft snow, and nobody in it.", "from": 180, "to": 420, "path": [[180, -6], [240, -34], [420, -8]], "width": 12, "snow": "medium", "sign": true}]`. `path` is where it goes, as places `[x, off]`. Take it at least 25 m out, or there are no trees between the two. With `"fromHill": true` its `off` is measured from the middle of the hill and not of the run, for one beside a run that swings a lot |
| `sideTrails` with a `route` | A short cut: `{"name": "Straight On", "from": 318, "to": 652, "through": [398, 520], "width": 12}` goes from one place on the route to another. `through` lists places it passes on the way, `[]` for none, or `[x, off]` for one beside the run. It works best when it leaves and comes back in the middle of a bend, where the run itself points straight down |
| `treeTrails` | A tight, winding way through the trees beside the run: `[{"name": "The Needle", "hint": "Quick feet.", "from": 200, "to": 460, "path": [[200, 8], [250, 40], [400, 40], [460, 6]], "woodsFrom": 240, "woodsTo": 400, "kicker": 430, "every": 14, "sharp": 0.1, "chaos": 0.6, "exits": [320]}]`. The other names are those of `treeRun`. The order down the hill is `from`, `woodsFrom`, `woodsTo`, `kicker`, `to`. `exits` are ways back to the run |
| `treeRun` | The run itself becomes such a way: `{"from": 120, "to": 420, "kicker": 440, "every": 14, "sharp": 0.1, "hops": 34, "room": 2.4, "chaos": 0.6, "luck": 1}`. A turn about `every` that many metres (9 to 40), `sharp` 0.02 to 0.14, a small jump every `hops` metres (0 for none), `room` is half the width of the way (1.8 to 6), `chaos` 0 to 1. `kicker` can be left out. `room` takes the place of `width` there, and `winding` bends it like everything else. For riders who are only okay, `"every": 24, "sharp": 0.045, "room": 3.4, "chaos": 0.4` is a kind one. **It has to be ridden slowly**: ease `pitch` to about 4 or 5 degrees from 60 m before it until it ends, or nobody gets down.<br>**Or say every turn yourself**: `{"from": 34, "room": 2.2, "floor": 2, "luck": 5, "turns": [[38, 30], [-46, 32], [4, 24, {"kind": "kicker", "at": 5, "size": 0.7}]]}`. Each turn is which way the track heads after it, in degrees off straight down (right is above 0), and how many metres of track it takes, and in a third place a jump on it: `hop`, `kicker`, `drop`, `gap`, `table`, `step up`, `dip` or `humps`, `at` metres into the turn, `size` 0.2 to 1.5. `floor` is how wide the flat of the track is. The track ends in a kicker, if `"kicker": false` doesn't say otherwise. `"exits": [78, 196], "exitsTo": "The Easy Way"` are short ways out to the side trail of that name. See `tree-run.json` |
| `crossings` | A trail that comes in on one side, crosses the run and leaves on the other: `[{"name": "Lee Side", "hint": "", "from": 200, "to": 400, "path": [[260, -30], [340, 30]], "width": 14}]`. Also with a `route`. `"bigTrees": true` stands old firs at its mouth, so that it's seen from above |

### Things to see, and words

| Name | What it is |
|---|---|
| `sights` | `[{"kind": "mine", "x": 262, "off": 27, "turn": 0, "size": 1, "up": 0}]`. The kinds: `balloon`, `paraglider`, `icefall`, `gondola`, `mine`, `trestle`, `rock arch`, `elk`, `water wheel`, `bent birches`, `parking lot`, `snow gun` (it blows the way it is turned), `plank wall` (5 m long, for the outside of a bend), `bobsled`, `street lamp` (its lantern hangs to the left at `turn` 0, so that suits the right side; 180 for the left), `traffic lights` (on a wire 29 m wide, right over the run at `off` 0), `snowed-in car`, `row house` (its front looks left at `turn` 0), `goat` (put it where a boulder is, and it stands on top), `black ice` (a dark patch, flat on the snow), `cottage`, `snowman`, `flag`, `judges`, `crowd`, `start arch`. `turn` in degrees, `size` 0.4 to 3, `tilt` in degrees (-45 to 45), `up` is metres above the snow (for the balloon and the paraglider). `rock arch` and `bent birches` can stand over the run (`off` 0). Put the others where the run points a few seconds earlier, not right beside the rider. Nothing over 200 m away shows |
| `rivers` | A frozen river: `[{"path": [{"x": 200, "off": -40, "width": 9, "bank": 2.4, "depth": 1.4}, {"x": 250, "off": 0}, {"x": 290, "off": 40}]}]`, at least 3 places. `x` and `off` are its middle, `width` is the ice from bank to bank (2 to 40), `bank` how many metres each bank takes to go down (1 to 30), `depth` how deep the ice lies (0.3 to 4). Each place on the path can have its own; without them it is 9, 2.4 and 1.4. **To jump it**, make it narrow and shallow, let it cross almost straight, and put a jump nearly as wide as the run 5 m above its middle, on about 10 degrees: a river with `"width": 4, "bank": 1.5, "depth": 0.8` at each place, through `x` 502 and `"jumps": [{"x": 497, "width": 16, "runUp": 10, "height": 1.1, "landing": 18}]`. Falls just past it mean that riders came up short on the far bank. **To ride along it**, let it run down the middle for a while, with a `depth` under 1, gentle bends and 8 degrees at most. Ice hardly holds an edge, so dust it with snow: a `snowPatches` entry over it, `"snow": "medium", "amount": 0.5`. Where the river leaves the run it takes riders along, so end that stretch on a straight bit and say so in a hint |
| `hints` | Words that show as the rider gets there: `[{"x": 310, "name": "One jump", "hint": "Straighten out, flat base."}]`. Up to about 60 letters reads well. Talk like a friend who rides. `steer` can hold other words for a player who only steers, and whose edges look after themselves |

### Ground that no hill could have

| Name | What it is |
|---|---|
| `dynamite` | Goes off as you get near and leaves a crater: `[{"x": 300, "off": 0, "radius": 5.5, "depth": 0.6}]` (`depth` 0 to 2.5). `wave`, `hole` and `width` as for `bursts`. `"through": 890` blows a hole through a wall of snow, made with `heap`, that comes out there, 2 to 30 m further down. See `blasting.json` |
| `tubes` | A path of snow, round as a pipe, through the hill or the air: `[{"x": 890, "off": 0, "up": 0, "length": 77, "pitch": [[0, 8], [50, 21], [77, -16]], "turn": 0, "floor": 4, "radius": 3, "left": 180, "right": 180}]`, 20 to 400 m long. The lists here go by metres along the tube. `left` and `right` are how far its sides come up and over, in degrees: 180 closes it. Hard to get right: change one number at a time |
| `bursts` | (Also with a `route`, where the run points straight down.) The same, but the snow hangs in the air: `[{"x": 300, "off": 0, "radius": 5.5, "wave": 0.6}]`. `wave` (0 to 2) is how high the snow stands up in front of it, to ride off. `hole` (0 to 10 m) makes it a hole nobody rides out of, and `width` (4 to 40 m) makes it that wide from side to side. Then it needs a `wave` to fly it from or room to go past, and `markers` beside it, because it isn't there until the rider is about 40 m away |
| `fallingTrees` | A tree that comes down across the run: `[{"x": 300, "off": 14, "shake": 0.9, "falls": 0.35}]` (seconds) |
| `leans` | The whole hill leans over: `[{"from": 200, "to": 320, "degrees": 8}]` (-14 to 14, from 140 m on) |
| `walls` | One side of the run rises ahead of you like a quarter pipe, into a steep wall: `[{"from": 200, "to": 300, "side": "left"}]` (from 140 m on, at least 60 m long). Its lip is 16 m from the middle, so keep the run at least 9 m wide to each side |
| `waves` | The hill rolls like the sea: `[{"x": 200, "length": 38, "count": 3, "height": 2}]` (from 140 m on, `height` at most a tenth of `length`) |
| `corkscrews` | The land turns right over: `[{"from": 400, "to": 640, "turns": 1}]` (from 340 m on, at least 200 m a turn) |
| `folds` | The land bends ahead of you, as in The Fold: `[{"begins": 100, "settles": 300, "rise": [[320, 0], [420, 60], [600, 60]]}]`. `turn`, `rise`, `bank` and `curl` are degrees, each *changes down the hill* and begins with 0 at a place after `settles`. `view` (0 to 30) widens the picture, `"skyUpright": true` keeps the sky level, `"heavy": true` keeps gravity pointing down |

Moving ground needs room: two of these can't be at work at the same place.

## If you're the LLM

- Ask what the run should feel like and who it's for if that isn't said. Then write the whole file, not pieces of it.
- Plan it first as a list of places down the hill, about one every 100 to 150 m, and check that each solid thing (rock, log, beam, box, arch, tree, boulder) stands on a straight bit and leaves at least 4 m of open run beside it.
- After each change read `Levels/<name>.report.md` if you can, or ask for it. Fix everything it says is wrong at once. If riders keep falling at one `x`, look at what your file has there and in the 40 m before it.
- Change one or two things at a time once it works, or you won't know what helped.
- The report can't say if it's fun. Ask the person who rode it.
