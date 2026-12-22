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

## Surfaces

Snow, ice, metal and rock share one set of equations. A `Surface` is three numbers: `glide` (friction along the board), `scrape` (friction sideways) and `hold` (how well an edge can sink in and push). There is no metal case in the code. With `hold` at 0 a tilted board has only its scrape friction to push against and stands on one edge, so the rider loses their footing and the feet shoot out. Ice is a blend of groomed snow and metal, made with `mix`.

## Courses

`core/Courses.h` describes four test courses as height and surface functions: bunny hill, park, tree run and boarder cross. The host samples the ground under the board and passes it to `step`.

## Not modelled yet

Fore and aft balance (so rock slows you but cannot pitch you forward), board flex, the length of the board (the ground is sampled at one point), and grinding a rail sideways on purpose.

## Tests

    g++ -std=c++20 -O2 BoardSim/tests/test_board.cpp -o test_board && ./test_board

## Browser test page

    npm install --no-save three@0.188.0 esbuild
    pip install ziglang==0.17.1
    python -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O2 -s -fno-exceptions BoardSim/rig/bindings.cpp -o board.wasm
    node BoardSim/rig/build.mjs board.wasm board-feel.html

## Using it in Unreal

Axes match Unreal, but units are metres and radians, so convert at the boundary. Call `step` at a fixed 120 Hz, passing the ground normal and a surface point from a trace under the board.
