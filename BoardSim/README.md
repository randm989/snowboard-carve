# BoardSim

The edge and balance physics for the game. `core/BoardSim.h` is one C++17 header with no engine dependency, so the same code runs in Unreal, in the tests and in a browser test page.

## How it works

The rider is an inverted pendulum on the board. Gravity, the sideways force from the snow and a limited balancing effort act on it. Falls come out of that sum:

- **Washed out:** more lean than the edge can hold.
- **Over-edged:** more edge than the lean can match, which throws the rider to the outside of the turn.
- **Caught edge:** the board slides sideways onto its leading edge.

The matching lean depends on speed as well as edge, because the same edge pulls harder when you go faster. `State` reports `balancedLean` and `strain` for animation, camera and rumble. The values in `Tuning` were chosen for feel, not measured.

## Not modelled yet

Jumps and airtime, bumps, fore and aft weight, board flex, and different kinds of snow.

## Tests

    g++ -std=c++17 -O2 BoardSim/tests/test_board.cpp -o test_board && ./test_board

## Browser test page

    npm install --no-save three@0.188.0 esbuild
    pip install ziglang==0.17.1
    python -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O2 -s BoardSim/rig/bindings.cpp -o board.wasm
    node BoardSim/rig/build.mjs board.wasm board-feel.html

## Using it in Unreal

Axes match Unreal, but units are metres and radians, so convert at the boundary. Call `step` at a fixed 120 Hz, passing the ground normal and a surface point from a trace under the board.
