# What a frame's time goes to

    Measure.bat 19 18 11

runs the game by itself on those levels (19 is Sidewinder, 18 The Long Way Down, 11 Top to Bottom; the window is as large as in a usual ride; a level's number is its place in `CourseId`, counted from 1) and writes a table for each to `Saved/Measure`. It keeps no rides, best times or settings.

1. A scripted rider rides to four spots down the run. The first part of the table is about those rides: frames per second, the time of the game's own work, and what was going on in the slowest pictures. The Mountain has no such part, because the scripted rider can't ride it. There the log of any real ride has a line for each long picture, `Long frame of`, with what the streaming did in it.
2. At each spot the world stands still. One thing is taken out of the picture and put back, five times over, and compared with the whole picture just before and just after. A graphics chip that speeds up and slows down does so for both. What a line saves is what that thing costs.

How to read it:

- The savings don't add up to the whole. Without trees the snow behind them has to be painted, so hiding something can even cost time.
- `past 120 m` is the most that a simpler far shape, such as a flat picture of a tree, could ever save. `fine ground past 100 m` starts the rough ground sooner, as `ATestCourse::RoughFrom` would.
- `snow painted plain` keeps the ground's shape and leaves out only the brushwork of `Look/snow.hlsl`. `grain of packed snow` and `shade at the feet` are two parts of that brushwork, switched off in the shader. Weigh a new part of the paint like this, in one run: the chip's speed drifts too much to compare with a table from another day.
- `r.ScreenPercentage=50` draws a quarter of the pixels. If that saves a lot, the time goes to painting pixels, and fewer triangles won't help much.
- The engine's own list of its passes is in the log, once for each spot, after `Measure: spot`.
- Some of the engine's settings can only be set as it starts. Compare those with two short runs each way, in turn, with `set "MEASURE_MORE=-measurequick -dpcvars=r.VelocityOutputPass=0"` before `Measure.bat`, and without the last part for the usual picture. `-fulltrees` in the same place draws every tree with its model, as before the plain far ones (`AScenery::AddTrees`). `-measurequick` takes only the ink out. The ink always costs the same, so if its time differs between two runs, the graphics chip was running at another speed and the rest has to be scaled by it.
- `-measuresettings=r.One=0,r.Two=1` adds more of the engine's settings to try. Put it after `-measure` when starting `Ride.bat` by hand.

`Source/SnowboardCarve/RideMeasure.cpp` is all of it. A new kind of mesh needs a tag where it is made (`ComponentTags.Add`) and a line in `AddParts`.
