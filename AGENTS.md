# Heelside: for an AI that helps a player

Heelside is a snowboarding game, and this is its folder. Players can make their own levels, and you can write one for them: a level is one text file. No code, no build, no editor.

**Were you asked to change the game itself, its code, its tests or its built-in runs?** Then this page isn't for you. Start with `BoardSim/README.md`, and leave the files in `Levels/` alone unless the task is about them.

## Where things are

The folder is `Levels/`, beside this page. In a copy of the game that runs without Unreal it is `SnowboardCarve/Levels/`, and some files that this page names, such as `Ride.bat`, aren't there: the game is started with its own program.

| File | What it is |
|---|---|
| `Levels/HOW-TO-MAKE-A-LEVEL.md` | **Read this first, all of it.** Every name a level can hold, with its range, and how to think about a run |
| `Levels/sawmill.json` | A small example with comments. Copy its form |
| `Levels/every-feature.json` | One of everything small that can be ridden |
| `Levels/top-to-bottom-packed.json` | A long, dense run |
| `Levels/ricochet.json` and others with `"replaces"` in them | The game's own runs. Changing one changes that run for the player. Do that if they ask for it. Otherwise copy it, and take that line out |
| `Levels/<name>.report.md` | Written by the game: what is wrong with a level, or how test riders did on it |

## Making a level

1. If the player told you what they want, start. If they only said "make me a level", choose one clear idea yourself, say it in a sentence, and make that. Don't hold them up with a list of questions.
2. Write the whole level to a new file, `Levels/<short-name>.json`. Don't change the examples or a level the player already has, unless they ask.
3. The game has to be running for the report. It sees the new file within a second, sends test riders down, and writes `Levels/<short-name>.report.md`. That takes a few seconds, up to a minute for a long level. If no report comes, the game isn't running: ask the player to start it, or offer to. `Ride.bat -level=<short-name>` starts it right on the level.
4. Read the report, fix the file, save, and read the new report. Check that it is newer than your file. Two to six rounds are normal.
5. Tell the player its name, that it's under **Yours** on the trail map, what to look out for on the way down, and how the test riders did. Then ask what they'd change once they've ridden it. The report can't say if it's fun.

If you can't write files here, give the player the whole file to save, and ask them to paste the report back.

**Try not to spoil the game.** `BoardSim/` also holds the story's scenes and the places hidden on the mountain. A level needs none of it, so there's no reason to look, and if you do come across something, keep it to yourself unless the player asks.

## Design tips, if you want them

None of this is a rule. What the player asks for comes first.

**Before you write**

- **Say the run in one sentence.** "The ridge with the cliff" is a run. "A blue with some logs" isn't. The theme comes before steep or dense.
- **Place one to three landmarks first**, then the run between them, then the small features. Every bend should have a reason: it goes round a cliff, a stand of trees, a stream.
- **Draw the big shape from above.** Straight, across the hill, straight, back again. A run that only wiggles down one line feels like all the others.
- **Copy something real** if it isn't meant to be impossible: how long, how steep and how wide is a run like that?

**Pacing**

- Put features in groups of 20 to 30 seconds that build to a peak, then give 10 to 15 seconds of rest with a view or an easy bend. Ten seconds is 100 to 150 m.
- Show a new demand gently, change it, then push it. Don't show it once and drop it.
- Chain features, so that the end of one sets up the next.
- Vary the sort, the angle and the side of what you place. Copies in a row look stamped.

**Fair and hard**

- Whatever a rider has to react to should show from about 40 m away. Surprise them with sights and bold lines, not with sudden hard spots.
- Design backwards from speed: choose how fast they should be at the lip, then shape the hill above it. Ease the slope before a tight bend.
- How far ahead one can see is a dial too. Open and steep feels easier than hidden.
- Keep one difficulty from top to bottom. A blue shouldn't have a single black moment.
- Give a better rider a bolder line and a careful one a way round, two or three clear choices at once. The easy way should be the obvious one.
- Narrow with turns is usually more fun than wide and straight.

**Impossible runs**

- One impossible idea per run. Start normal, teach it, build on it, then twist it.
