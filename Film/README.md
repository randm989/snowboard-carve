# Filming the game

Turns a ride into a video from the real Unreal game: any camera, any speed, and nothing written on the picture unless the script asks for it. It also films the game being played: menus, scenes and missions (4). It is made to be driven by a script, not by a person with a controller. Every picture is worked out in turn, however long it takes, so the video is smooth even where the game would not be.

    Film.bat my.film --look     # a contact sheet, to see whether it is worth filming
    Film.bat my.film            # Saved/Films/<clip>_<level>_<commit>.mp4

The video is H.264, bt709, silent. `<same name>.times.csv` says which moment of the ride each picture shows, for adding sound. It needs ffmpeg (`winget install Gyan.FFmpeg`).

## 1. A ride

- **One that was played.** The game keeps the last 200 rides of 8 s or more in `Saved/Rides`, named by time and level, about 2 MB a minute. `ride=latest` is the newest. After going back to a saved spot a new one begins.
- **One by a scripted rider**, made without Unreal in under a second:

      g++ -std=c++20 -O2 -IBoardSim/core Film/film.cpp -o BoardSim/build/film
      BoardSim/build/film ride level=big-park seed=2 to=big-park.ride

  `level=` (leave it out for the list), `skill=beginner|intermediate|expert`, `seed=`, `line=` metres right of the middle, `speed=` m/s, `x=` where to start, `seconds=`, `after=` seconds to go on for after a fall, `goofy=1`, `hours=`. `control=beginner|medium|expert` rides through the help that a player has at that difficulty, `weave=` and `wave=` make it swing that many metres to each side, once in so many metres, and `hands=FILE` writes what was on the sticks and what came of it, for drawing the controls. On the mountain also `trail=` and `bold=`.

`BoardSim/build/film list big-park.ride` says when the rider jumps, lands, falls and is deepest in each turn.

## 2. A script

One thing a line, `#` for remarks. `example.film` slows down a landing. Times are seconds: `at=` is a time of the **ride**, `clip=` a time in the finished **video**.

    film ride=big-park.ride clip=landing size=1080x1920 fps=60 from=10 to=17

| word | what it sets |
|---|---|
| `film` | `ride=` a file beside the script or in `Saved/Rides`, `clip=` name, `size=`, `fps=`, `from=` `to=` of the ride, `hours=` time of day (16.5 is late afternoon), `others=0` for nobody else on the hill, `gusts=0` for no wind drawn over the snow (its black curls can cross the rider), `light=` 0 to 2, `sharp=` percent drawn larger and shrunk (200), `twos=1` for choppy poses, `every=` keep one picture in so many, `hud=calm` or `learning` to have written over it what a player sees, `scarf=` the rider's own colour |
| `friend` | somebody who rides along, as in riding with friends: `ride=` of their own, `name=` (`_` is a space), `scarf=` (0 to 7, from Scarves.h), `late=` seconds that they set off after. With one, set `others=0` |
| `speed` | `at=` `x=`: 1 is real, 0.1 a tenth. It changes evenly from one to the next |
| `hold` | `at=` `for=`: time stands still, and the camera may go on. Slow down before it, or it is a dead stop |
| `shot` | a new camera from `at=` or `clip=` on, `kind=follow`, `stand` or `game` |
| `key` | changes that camera by `at=` or `clip=`. Whatever is left out stays. Between keys it glides |

Cameras:

- **follow** goes along with the rider. `around=` degrees: 0 behind, 90 on their right, 180 ahead looking back. `up=` degrees above, `away=` metres.
- **stand** stays in one place: `ahead=` and `side=` (right) metres from where the rider is at `spot=` (the start of the shot if left out), `high=` above the snow. Keys can move it.
- **game** is the player's own camera.

Both of the first two take `fov=` (from top to bottom, degrees), `aim=` `board`, `hips`, `head` or metres above the board, `x=` `y=` where in the picture that is (-1 to 1, right and up), `roll=`, `soft=` seconds over which it evens out the ride, `low=` the least height above the snow, `bank=1` to tip with the rider in loops and on walls.

Good ones to start from: low by the board `around=150 up=8 away=2.8 fov=50 aim=0.75 y=-0.05`; wide from behind `around=0 up=17 away=16.8 fov=40 soft=0.8`; high behind for flicks `around=0 up=38 away=3.9`. In a held edge stand on the inside of the turn, because the spray hides the rider from outside.

## 3. Check it first

    BoardSim/build/film check landing.film

Shows where board and head are in the picture through the whole clip, and warns when the rider leaves it, is cut off or is behind a tree, a pole or a rise, when the camera is too fast, and when one of the mountain's hidden places can be seen. It sees neither other people nor flying snow. That is what `--look` is for.

## 4. The game being played

    film clip=first-mission size=1080x1920 fps=60 from=20 to=40
    play mission=welcome level=beginner
    press at=12.5 key=cross

Starts the game as for somebody new, and has a scripted player (`BoardSim/core/StandIn.h`) and the script's buttons play it. All times are seconds since it began. The camera is the game's own, and time goes at its usual pace.

| word | what it sets |
|---|---|
| `play` | `mission=` or `course=` by its key, or neither for the title; `level=beginner`, `medium` or `expert`; `hud=calm`, `learning` or `nothing`; `seed=`, `speed=`, `weave=`, `wave=`, `goofy=` for the player |
| `press` | `at=`, `key=` `cross`, `circle`, `square`, `triangle`, `up`, `down`, `left`, `right`, `options`, or a key such as `R`; `for=` seconds it is held |
| `fall` | `at=`: the player catches an edge. `press key=circle` gets them up, with help if somebody is near |

`times.csv` then also names the ride (`part0.ride`, beside the pictures) and the recorded words that each picture goes with.

For a split screen film each half by itself, at half the size, with the other's ride as `friend`, and put the two together.

## How it works

`BoardSim/core/RideLog.h` keeps every step of the ride (120 a second) with all of the rider's state. `core/Film.h` reads the script and works out the time and the camera of each picture. In `Source/SnowboardCarve/RideFilm.cpp` the game goes through the ride from its start, unseen, so that tracks and spray are there when the clip begins, waits for shaders, and then takes the pictures. The rider's place comes from the kept ride; pose, board flex, snow and the other people are worked out again at the clip's own pace, so slow motion shows what really happens in between.

Falls: the body is worked out again too and is held near where it fell on the day, so a limb may land a little differently. Mission people and whoever shared a chairlift are not in the film of a ride, only in that of a game being played. Nothing of the player's is written while filming.
