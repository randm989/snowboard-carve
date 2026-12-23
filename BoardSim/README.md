# BoardSim

The edge and balance physics for the game. `core/BoardSim.h` is one C++17 header with no engine dependency, so the same code runs in Unreal, in the tests and in a browser test page.

## How it works

The rider is an inverted pendulum on the board. Gravity, the sideways force from the snow and a limited balancing effort act on it. Falls come out of that sum:

- **Washed out:** more lean than the edge can hold.
- **Over-edged:** more edge than the lean can match, which throws the rider to the outside of the turn.
- **Caught edge:** the board slides sideways onto its leading edge.

- **Crumpled:** the legs could not absorb a landing or a bump.
- **Collided:** the ground rose faster than the board can ride over: a tree, a big rock or the side of a box.

The matching lean depends on speed as well as edge, because the same edge pulls harder when you go faster. `State` reports `balancedLean` and `strain` for animation, camera and rumble. The values in `Tuning` were chosen for feel, not measured.

## Twist and slip angle

`Input::twist` is one foot pushing while the other pulls. It has to beat the friction under the base, so on a flat board on snow it does almost nothing. Lean and an uphill edge put weight behind it and lift the base clear, and then it pivots the board. An edge that is cutting resists it. On slippery metal the same sums let a flat board spin.

The slip angle is the angle between where the board points and where it goes. Below `gripAngle` an edge cuts and turns the board. Past it the edge breaks loose, and by `skidAngle` it only scrapes, with less grip and no turning, so all of its force slows the rider. A stop is just that: twist across the hill, then use the uphill edge and lean with it.

`State::travel` says which end of the board leads. It does not change while the board is sideways in a stop, and waits for a neutral lean, so a held stick never reverses its meaning.

## Snow pile

A board sliding sideways heaps snow against the side that leads. Snow arrives as fast as the board slides and spills away in its own time, and shoving the heap takes more force the faster it has to move. So a slow slide carries a small heap for ever, and a fast one is tripped almost at once. No catching speed is written down: it is wherever the push outgrows what the rider can balance, about 3 m/s on groomed snow for a rider who does nothing.

Running along the board's length clears the heap, because the raised tips ride over it. Tilting the leading side up lifts it clear, so a fast sideways slide needs the trailing edge set. `State::pile` reports the heap, signed by side.

## Balance strength

`Tuning::balance` is the sideways upset a rider can absorb. A rider working their lean or feet is `braced` and has all of it. One who does nothing has only reflexes, which fade with speed, so an idle rider glides down an even slope but is knocked over by the first bank. Bumps that are square to the board do not upset anyone yet, because there is no fore and aft balance.

## Surfaces

Snow, ice, metal and rock share one set of equations. A `Surface` is four numbers: `glide` (friction along the board), `scrape` (friction sideways), `hold` (how well an edge can sink in and push) and `loose` (how much of it a sideways board can plough up). There is no metal case in the code. With `hold` at 0 a tilted board has only its scrape friction to push against and stands on one edge, so the rider loses their footing and the feet shoot out. Ice is a blend of groomed snow and metal, made with `mix`.

## Courses

`core/Courses.h` describes four test courses as height and surface functions: bunny hill, park, tree run and boarder cross. The host samples the ground under the board and passes it to `step`.

## Rider pose

`core/RiderPose.h` turns `State` and the inputs into a position and rotation for every bone, so the body always shows what the physics is doing. It only reads the simulation. There are no clips to disagree with it:

- **Riding:** lean, edge, twist, slip, load, strain, switch and air time blend continuously into hips, spine, head and hand targets. Those trail on springs, the feet are fixed to the board, and the scarf is simulated.
- **Falling:** each `Fall` has its own sequence for each side, and starts from the pose the rider was in. Washed out slides down onto a hip or forearms. Over-edged throws the rider right over. A caught edge slaps them flat and whips the board up behind. Crumpled folds them straight down onto the board. Collided carries them over the end of it.
- **Getting up:** `update(..., rising = true)` for `riseSeconds` after a fall, or before the first ride to stand up from sitting.

`posesPerSecond = 12` holds each pose for a few frames, like the trailer. In Unreal, take a bone's reference rotation in component space and set it to `turn * reference`, going down the list in order. Positions are in metres.

The model itself is not in this repository.

## Controller feel

`core/TriggerFeel.h` turns the force on each edge into something an adaptive trigger can play, left trigger for the left edge and right for the right. Holding an edge pushes back, scrubbing chatters at the rate the board slides, and a catch goes hard on the side that is digging in. Nothing to push on means a slack trigger, so air and metal feel empty. It reads the simulation and never changes it.

`core/DualSense.h` packs that into the PS5 controller's USB reports. In Unreal, `DualSensePad` opens the controller directly, because the engine does not see one on Windows. It needs the cable: Bluetooth uses different reports.

## Lessons

`core/Lessons.h` holds ten short challenges, each teaching one movement: let it run, brake on the heels, brake on the toes, stop, hold a heel edge, hold a toe edge, find the limit of balance and save it, link turns, get down something steep, and scrub speed. A `Coach` watches the ride and never changes it.

- A lesson is passed by what the board does, such as cutting without skidding or going from fast to slow, and never by which buttons are down.
- After a fall the coach rides the last 1.5 seconds again with a little more or less lean or foot weight. `fix` names the smallest change that would have kept the rider up, so the advice is known to work.
- `prompt`, `cue` and `fix` have words in braces. `words` fills them in for a keyboard or a PS5 controller, for either stance, and for riding switch.

The host builds `Course(CourseId::BunnyHill, lesson.steepness)`, calls `begin` and `place`, holds the ride still until `go`, and calls `update` after every step. `passed` is one bit for each lesson, to save.

`tests/learner.h` is a pretend player who sees the ride 0.2 s late and presses inexactly. `tests/test_lessons.cpp` uses it to check that every lesson can be passed in both stances and by a shaky player, that doing nothing does not pass, and that the advice after a fall really would have saved it.

## Not modelled yet

Fore and aft balance (so rock slows you but cannot pitch you forward), board flex, the length of the board (the ground is sampled at one point), and grinding a rail sideways on purpose.

## Tests

    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_board.cpp -o test_board && ./test_board
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_pose.cpp -o test_pose && ./test_pose
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_triggers.cpp -o test_triggers && ./test_triggers
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_sound.cpp -o test_sound && ./test_sound
    g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_lessons.cpp -o test_lessons && ./test_lessons

## Browser test page

    npm install --no-save three@0.188.0 esbuild
    pip install ziglang==0.17.1
    python -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O2 -s -fno-exceptions BoardSim/rig/bindings.cpp -o board.wasm
    node BoardSim/rig/build.mjs board.wasm models.json board-feel.html

`models.json` is the packed rider and trees. Like the models themselves, it is not in this repository.

## Snow

`core/Snow.h` works out what the ride does to the ground, and never changes the ride. The board sinks until the snow carries the load, and what it presses out is packed, pushed aside or thrown as grains that land and stay. No snow is made or lost. It keeps a 41 m square of 4 cm cells around the rider. A carve sprays out of the turn, a skid sprays the way it slides, and a landing squeezes snow out on both sides, each by how fast it is pushed. After a fall, `core/RiderSnow.h` lets each part of the body dig in and throw snow where it lands. Every fifth grain is fine snow that hangs in the air. `tests/test_snow.cpp` checks it.

## Sound

`core/SoundFeel.h` turns the ride into a loudness for each looping sound and never changes the ride. Gliding, holding and scrubbing say what the board is doing. Two warnings say which way it is about to go wrong: *slipping* when the rider leans further than the edge holds, *biting* when the edge pushes harder than the lean can match. Both follow the strain on the rider's balance, so they start before a fall and fade after a save. `tests/test_sound.cpp` checks it. The browser page plays it, and its Swap buttons try any audio file in place of a loop.

The `Sound/*.wav` files are synthesised by `Sound/make_sounds.py`, so nobody else holds rights in them. Keep bought or generated sounds out of this repository: their licences allow them inside a game, not as loose files. In Unreal, `RideSound` plays the same sounds. `Sound/import_sounds.py` imports them, and Project Settings > Game > Ride Sound swaps any of them for another; whatever is picked is looped.

## The ink look

`Look/*.hlsl` is compiled by both the browser page and Unreal, so tune it in the page and it carries over. `ink.hlsl` turns the finished picture into ink on paper: dark becomes ink, pale snow is bare paper, white is paint, and a strong red keeps its colour. `snow.hlsl` tones the snow and the track, and `spray.hlsl` paints flying snow. After a change, rebuild the Unreal materials with `Look/make_look.py`; the command is at its top. `Look/make_textures.py` makes the textures.

## Using it in Unreal

The project in the repository root (Unreal 5.9) runs this physics and these courses directly. The rider reads the ground from `Course::sample`, not from a trace, so it feels the same shapes as the browser page. Axes match Unreal, but units are metres and radians, so convert at the boundary, and call `step` at a fixed 120 Hz.

`tests/rides.h` lists scripted rides and where each one ends. The command-line tests and the Unreal automation tests (`SnowboardCarve`) both replay them, so any drift between the two shows up.

Materials, models and the ink pass are set in Project Settings > Game > Ride Look. The models are not in this repository: put them in `SourceArt/rider` and `SourceArt/trees`, then run `Look/make_look.py` to import them. The `RiderModelMatchesPose` test checks that the import is the right way round and the right size. `-course=1` to `-course=4` picks the first course.
