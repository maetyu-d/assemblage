# Totems II

Totems II is a live-coding language that you build instead of type. A program is a sculpture: drums, gears, cams and blocks of code, stacked on a foot that turns. As it turns, it plays, and you can change any part of it while it does. The sound comes from SuperCollider.

![Clockwork, one of the pieces that come with it](docs/img/clockwork.png)

## The one rule

**A part is moved by what holds it up.**

The foot turns once every four beats. That motion climbs the stack, and each part hands it on, changed, to whatever stands on it. Pitch, loudness and tone climb the same way.

So where a part stands is what it means. A drum on a gear goes at the gear's speed. A drum under that gear does not. To read a sculpture, start at the foot and go up.

The wire down the middle of a stack is *now*. A drum has holes round its rim, and a peg in a hole is a note, heard as it passes the wire. Everything is drawn flat, with each rim rolled out, so every hole and step can always be seen.

## A first stack

1. Open the app and press **Space**. The drum on the foot turns, and its four pegs play four notes a turn.
2. Drag the gear marked 3 : 2 under the drum. The drum now goes round three times for every two turns of the foot, so it plays six notes a turn.
3. Drag the cam with red steps in between the gear and the drum. Each step is a pitch, and the drum rides up and down on them as it plays.

Nothing stops or starts again when you change something. A part takes up where it would have been had it always stood there.

## Drums

A drum's shape is its sound: a wider one is lower, a taller one rings longer, and a longer peg is louder. Its colour says which instrument it is.

| Instrument | Sound | It also has |
|---|---|---|
| `kick` | a bass drum | punch |
| `clap` | a clap or a snare | |
| `hat` | a hi-hat | |
| `noise` | a burst of noise | |
| `sine` | a plain tone | |
| `pulse` | a hollow, buzzing tone | cutoff, width |
| `pad` | a slow swell | cutoff |
| `acid` | a squelching bass line | cutoff, resonance, sweep, wave, glide |

All of them have a level and a fine tuning. A drum has up to 64 holes.

## Gears bend time

| Gear | What stands on it |
|---|---|
| **gear** 3 : 2 | goes round 3 times for every 2 below |
| **back** | turns the other way |
| **turn** 1/4 | is set a quarter of a turn ahead |
| **slip** | creeps ahead a little every few turns, so two copies drift apart and meet again |
| **swing** | has the second of every pair come late |
| **ratchet** | moves in clicks, not smoothly |
| **index** | moves one click for each whole turn below |
| **striker** | is knocked round one notch by each peg of the drum below |
| **clutch** | stops and goes, and carries on from where it stopped |
| **dice** | is thrown from place to place |
| **once** | waits, goes for a while, and then stops for good |

Gears multiply as they are stacked: a 1 : 2 under a 2 : 1 is no change.

A striker lets notes move things. Put one on a drum, and a lift and a second drum on that. The first drum now decides when, and the lift decides which note.

## Cams bend notes

A cam has steps round its rim. The step at the wire bends every note above it.

| Cam | What it does to the notes above |
|---|---|
| **lift** | raises or lowers them, in semitones or another division of the octave |
| **reach** | makes them louder or quieter, down to silence |
| **shine** | makes them brighter or duller |
| **glide** | slides into them from above or below, for `acid` |
| **lean** | moves them left or right |
| **tone** | moves one control of the instrument, such as resonance |
| **chance** | lets them sound, or not, at the odds you set |
| **climb** | chooses which storeys of the stack are heard |

A cam has a speed of its own. One marked 1 : 4 turns once for every four turns below it, without slowing what it holds up. It can go through its steps over and over, once only, or at random.

Lifts add up. A tune on one lift, standing on another lift that holds the chords, follows the chords.

Chance is the same at every Run, so a piece can be played again exactly. Change the number after **throw** for other luck.

## Building bigger

- A **yoke** has two arms, each with a stack of its own. What happens on an arm stays on that arm.
- A **landing** starts a new storey. What stands on it turns with the foot again, free of the gears and cams just below, so one stack can hold several lines.
- A **casting** is a frame with a letter. Every frame with that letter holds the same parts, and changing one changes them all. Stand each on a different gear or cam to make them differ.
- A **belt** runs from any part to the foot of another sculpture, which then moves as if it stood on that part. One sculpture can carry the harmony or the time for many others.
- A **gate** listens to other drums. It lets the notes above it through only *when* one of them has just sounded, or *unless* one has.

Where a sculpture stands on the floor, left to right, is where it is heard.

## Totems: code in the stack

A totem is a block of code that stands in a stack like any other part. What holds it up moves it, and it can move what it holds up.

![A tune written as a totem, riding a lift cam](docs/img/carved-and-turned.png)

The code is made of nested blocks, written with brackets: the word first, then what it works on. You can drag the blocks about, drag numbers up and down, or type. Everything in a totem is done once every tick.

~~~lisp
(when (zmod clock 4)
  (play sine :freq 220 :amp 0.2 :dur 0.3))
~~~

`clock` is how far the totem has been turned, at sixteen ticks to the turn unless you set another number. `(zmod clock 4)` is true at every fourth tick, so this plays on every beat. Stand it on a 2 : 1 gear and it plays twice as fast. Stand it on a lift and its notes are raised. The code does not change.

After `play` comes an instrument and any of its controls: `:freq` in hertz, `:amp` for loudness, `:dur` in seconds, `:pan` from -1 to 1, and whatever else that instrument has, such as `:cutoff`. Any you leave out are as the instrument comes.

### Tunes from lists

~~~lisp
(let ((notes (list 220 262 330 392)))
  (when (zmod clock 2)
    (play pulse :freq (at notes (/ clock 2)) :dur 0.14)))
~~~

`let` gives a value a name. `at` takes one item from a list, counted from 0, and goes round again at the end. `(cycle notes)` takes the next item at every tick.

### Moving what it holds up

| Write | And everything above is |
|---|---|
| `(lift 7)` | raised by that many semitones |
| `(reach 0.5)` | that loud, from 0 to 1 |
| `(shine 0.8)` | that bright, from 0 to 1 |
| `(lean -0.5)` | that far left or right, from -1 to 1 |

With its ticks set to 4 a turn, this one moves the drums above it through four notes, one a beat:

~~~lisp
(lift (cycle (list 0 3 7 12)))
~~~

`share` gives names to every totem above, along arms and belts too, as far as the next landing:

~~~lisp
(share ((root 110) (steps (list 1 1.5 2))))
~~~

### Listening

A totem that listens has a ring, which you drag to a drum or to another totem. This one answers each note it hears, six ticks later:

~~~lisp
(when (= (since) 6)
  (play sine :freq 440 :amp 0.12))
~~~

`(since)` is how many ticks ago the other last sounded. `(heard)` is true if it sounded in the tick before. `(below)` needs no ring: it is true when the drum or totem right underneath sounds at this moment.

### Rewriting

A totem can change the piece as it plays: itself, or whatever its ring is dragged to. Here the list goes round by one place at the end of each turn, so the tune starts one note further on every time:

~~~lisp
(let ((notes (list 220 262 330 392)))
  (when (zmod clock 4)
    (play pulse :freq (at notes (/ clock 4))))
  (when (= (mod clock 16) 15)
    (rotate notes 1)))
~~~

| Write | And |
|---|---|
| `(rotate notes 1)` | the list goes round by one |
| `(swap low high)` | two named numbers change places |
| `(trade notes (of 1))` | the list changes places with the steps of the cam, or the pegs of the drum, that the ring is on |
| `(handover notes (of 1) 16)` | the same, sixteen ticks from now, in full view |
| `(wake 1)` and `(park 1)` | what the ring is on sounds, or falls silent |

If the ring is on several things, the number says which. Press Stop and the piece is as you made it. To have it stay as it has become, choose **Edit > Keep What It Has Become**.

### All the words

| For | Words |
|---|---|
| Structure | `when` `if` `do` `let` `lambda` `call` |
| Numbers | `+` `-` `*` `/` `pow` `mod` `rand` |
| Tests | `zmod` `=` `<` `>` `and` `or` `not` |
| Lists | `list` `at` `cycle` `len` `map` |
| Time | `clock` `beat` `time` `bpm` `tpb` (ticks per beat) |
| Sound | `play` |
| Moving what is above | `lift` `reach` `shine` `lean` `share` |
| Listening | `heard` `since` `below` |
| Rewriting | `rotate` `swap` `trade` `handover` `wake` `park` `of` |

## Playing it

| To | Do this |
|---|---|
| Run or stop | **Space** |
| Add a part | Drag it from the rack on the left, or right-click where it should go |
| Move a part and all it holds up | Drag it. With **Shift**, that part alone |
| Copy | Drag with **Alt** |
| Take a part away | Drag it back to the rack, or select it and press **Backspace** |
| Put a peg in, or change it | Click the hole |
| Set everything else | Select the part and use the bench along the bottom |
| See a drum, cam or gear as a circle | Select it and press **R** |
| Make a cast copy | Select the part and press **Cmd+K**, then Alt-drag the frame by its letter |
| Start a belt | Select a part and drag the ring at its left to another sculpture |
| Undo | **Cmd+Z** |
| Record to a WAV file | **Shift+Cmd+R** |
| Silence everything | **Escape**, twice |

The sky follows the music, from dawn when it is quiet to night when it is loudest.

Twenty-nine pieces come with it, under **File > Open Example**. *First turn* is the place to start. *Small hours* is a longer one that mixes drums, gears and cams with code.

## Build and run

You need Qt 6.5 or later, CMake 3.25 or later, Ninja and a C++20 compiler. For sound, install SuperCollider. Without it, everything runs in silence. It has been built and tested on a Mac with Apple silicon.

This finds Qt in `~/Qt`, builds the app and runs the quick tests:

~~~sh
./build.sh
~~~

If Qt is somewhere else, put its place first: `CMAKE_PREFIX_PATH=/path/to/qt ./build.sh`. Then open the app:

~~~sh
open "build/dev/Totems II.app"
~~~
