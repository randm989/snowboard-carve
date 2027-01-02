# Scenes

People talking in text boxes, with their faces beside them, while a camera shows the hill. A scene is only text: writing one takes no code and no build. Both hosts read this folder when they start.

`<mission key>.scene` holds the scenes of one mission. The keys are in `core/missions/List.h`. Everybody who can speak is in `cast.txt`. What is here now is a placeholder, not the story.

    scene before
    shot on=Rook around=155 up=2 away=3.6 y=0.05
    title Loser Buys
    wait 1.6
    Rook (grin): Last one down buys the hot chocolate.
    move over=5 up=20 away=9
    Isa: You said that yesterday.

## When

| Line | Plays |
| --- | --- |
| `scene before` | instead of the sheet with the mission's words, before the start |
| `scene during after=9` | 9 s into the ride, in a small box that needs no button |
| `scene during at=300` | the same, 300 m from the start |
| `scene during waiting=2` | the second time the group has pulled over to wait for the player, on a run they take together |
| `scene during fell=3` | at the player's third fall |
| `scene during odd=waves` | after something the hill does there. The words are in the mission's `odd` in `core/missions/List.h` |
| `scene amid` | in the middle of the ride, where the mission stops for it, as `clearing.scene` does. The mission goes on after it |
| `scene after` | when the mission is passed, before the result |
| `scene lost` | when it isn't, once a fall has come to rest |

A mission may have several `during` scenes and one of each other kind. They play once each time the mission is picked, and not again on a retry. On a run taken together (`sidewinder.scene`) and on one with an avalanche the `during` ones are told again from the top.

In a mission with a class, such as `welcome.scene`, `scene during lesson=toes` is said when that move comes up. The names of the moves are in `core/School.h`, and there are three more: `chair` on the way up, `again` when another run starts, and `learned` once the player knows it all. The player goes on with Cross, Enter or a click, and skips with Circle or Escape.

`sidewinder.scene` has such lines too, for the moves Walt teaches on the way down: `crouch`, `hop-again`, `front`, `flick-back`, `back`, and `hopped`, `flicked` and `floated` once each is learned. Where on the run they come up is in `teaches` in `core/missions/List.h`. The group's other lines wait while a move is on.

A mission that starts on the chairlift can have `scene during lesson=chair` too, for the talk on the way up.

A `before` scene hands over to the ride by itself, at its end or when it is skipped. For 2 s the camera comes round behind the rider to its normal place, clear of everybody, while the rider sets off alone, and then the player gets control over the next second. It shows best when the last shot sees the rider from the front, such as `shot around=150 up=6 away=4.2`. The other kinds don't lead into riding, so they go back quicker, or cut.

`live=yes`, behind `scene before`, `scene amid` or `scene after`, lets the hill go on moving under the scene. The mission has the ride then, and the two talk to each other. `wait <word>` holds until the mission has got that far, 12 s at the most, and `act <word>` tells it to do something. Lines can still be hurried, but not the waits. Which words a mission knows is in its `cues` and `acts` in `core/missions/List.h`:

| Mission | `wait` | `act` |
| --- | --- | --- |
| `sidewinder`, after | `heave`: the snow moves. `down`: both have fallen and it lies still again | |
| `clearing`, amid | `dark`: the light has gone out. `falls`: the snow falls as ever again | `in`: everybody is in the room. `reach`: the player's hand is on what is there. `lift`: it is in the hand. `out`: outside again. `thaw`: the snow starts to move |
| `somebody`, after | `in`: everybody has stopped. `on=spot` is what they stopped at | |
| `off-the-mountain`, after | `in`: everybody stands there. `on=spot` is where the tracks stop | |
| `good-riddance`, before | `landed`: what Rook threw is in the trees. `loose`: the avalanche comes | `throw`: Rook throws it. `break`: the snow above them breaks loose. `run`: everybody but the player sets off |
| `good-riddance`, after | `in`: at once. `lit`: the light is on. `out`: the gem is out of the jacket | everybody is on foot. Before the first `act` they search, and one of them digs in the wrong place. `found`: Joey kneels at the end of a scarf in the snow. `dig`: all of them dig round it. `bare`: her head and shoulders are out. `pull`: Bram has her by both hands. `free`: she sits in the snow and he still holds her hands. `glow`: the light comes on in player 1's jacket. `take`: the hand is in the pocket. `show`: the gem is on the open palm |
| `put-it-back`, amid | `lit`: the light has filled the room | `in`: everybody is in the room. `put`: it is set down. `right`: it is turned. `leave`: outside again. Nothing thaws |
| `the-way-down`, after | `in`: everybody has stopped. `on=spot` is the lift | |

## What a scene is made of

- `Name (mood): words` is a line. The mood is one of theirs in `cast.txt`, or left out. Three lines of text fit in the box, two during a ride, and the test says when it is too much. Plain ASCII only.
- People don't animate in a scene. They hold a pose and jump to the next one when a line comes, like the panels of a comic, while snow, light and camera go on. Whoever speaks gets a pose that suits the mood, and the others look at them, so a scene works without a word about it. `pose` and `people` below change it.
- `shot` cuts to a camera and `move over=5` glides to one. A move keeps whatever it doesn't name, and the talk goes on meanwhile.
- `wait 1.6` holds the picture, `title Words` writes them large at the top, `fade in over=1.5` and `fade out over=1` bring the paper off or over it. `fade black over=3` goes to black, and it stays dark behind the result.
- `person Sam ahead=6 side=2 does=sits` puts somebody by the start who isn't in the mission. Only in `before`.
- A line that starts with `#` is a remark.
- `voices off`, above the first scene, makes all of a mission's talk text only, with the sound of its letters. Its recordings are kept, and `Sound/make_voices.py` makes no new ones. Take the line out and they are heard again.

## What people say

Whatever is strange, the player sees it first. Show it, hold the picture a few seconds without a box (`wait 4`), and don't let anybody name it afterwards. People react late, sideways, or only with a pose: "Can we go outside now?" says more than "The light went out!". A line may still say what can't be seen, or what to do on a ride ("Ride up the walls!").

## Poses

`pose Rook is=points look=Bram` puts somebody in a pose at that moment, and they stay in it until their next `pose` line. `pose Rook` alone gives them back to the automatic choice. Everything behind the name can be left out:

| Word | Means |
| --- | --- |
| `is` | the pose, from the list below |
| `look` | who they look at, `rider` included. `self` is straight ahead of them, `spot` the place a live scene is about |
| `turn` | degrees the whole body is turned |

The poses are in `core/Poses.h`: `stands`, `waits`, `hips`, `crossed`, `huddles`, `clasps`, `explains`, `offers`, `shrugs`, `points`, `thumbs`, `counts`, `cheers`, `whoops`, `fist`, `laughs`, `thinks`, `scratches`, `holds-back`, `despairs`, `scolds`, `peers`, `shades`, `hand`, `reaches`, `carries`, `flings`, `calls` (hands round the mouth). For people out of their boards there are `kneels`, `digs`, `scoops`, `comforts` (kneels and holds on to somebody), `sits`, `pulls`, and for whoever is in the snow `buried` and `pulled`.

In `good-riddance`, after, everybody already has the pose that goes with the last `act`, also while they talk, so only the exceptions need a line (`core/Search.h`).

`people move` lets everybody move as in a ride, and `people held` goes back to poses. In a live scene, whoever is really riding moves anyway. In parts of the story where people move on ones, scarves go on blowing about while somebody holds a pose, and nothing else of them moves.

Look at every line in a picture. A pose that reads well from the front can be a blot from the side, so turn the camera first and the person second.

## The camera

| Word | Means | Usually |
| --- | --- | --- |
| `on` | who it looks at: `rider`, somebody in the scene, or `spot`, the place in the snow that a live scene is about, or `holder`, whoever has the gem on them. For the holder, `around` goes by how they stand, so 180 is their face however they stopped, and it goes round a little further if somebody is in the way. In `good-riddance`, after, that is so for everybody but `rider` | `rider` |
| `around` | degrees round from behind them. 180 looks them in the face | 0 |
| `up` | degrees above them | 12 |
| `away` | metres | 5 |
| `ahead`, `side` | look at a spot this far down their way and to their right instead | 0 |
| `aim` | how far above the snow it looks, in metres. For Joey, a child, it is lowered by itself, so write it as for a grown-up | 1.2 |
| `x`, `y` | where in the picture that is, from -1 to 1, right and up. The box covers the bottom third | 0, 0.2 |
| `fov`, `roll` | degrees | 40, 0 |

The close-ups here use `up=2 away=3.6 y=0.05` with `around` between 150 and 210. That shows a head and shoulders above the box.

`during` scenes have no camera, because the player is riding.

## Faces

`face-<name>.png`, `face-<name>-<mood>.png`, and the same with `-open` for the mouth, 400 px square, in `data/private/menu`, which stays off GitHub. Without a picture there is only the name, and it still plays. `Look/fit_faces.py` cuts them from one painted sheet per person, and the words that ask for a sheet are at its end. An `-open` face is the closed one with only its mouth changed, so the eyes hold still while somebody talks.

## Trying one

    BoardSim/check.sh scenes                         every scene: mistakes by line, text that doesn't fit, a camera under the snow or in a tree
    BoardSim/build/check/scenes loser-buys           one mission's scenes, line by line
    the page with #mission=5&scene=after             any of them at once, also before, during and lost
    the game with -mission=5 -scene=after            the same in Unreal
