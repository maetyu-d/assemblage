# Building Totems II

The app was called Turnings until the end of 2026. Pieces saved then end in `.turnings`, and still open. The first time it opens, `carryOver` in `src/ui/window.cpp` moves the settings and unsaved pieces that were kept under the old name.

Pieces end in `.totems`, as those of the first Totems do, but the two are not the same inside. `fromJson` refuses one without a list of sculptures, and Totems refuses one of these.

Status on 2026-12-30: a first playable build. See [DESIGN.md](DESIGN.md) for what is and is not built.

## What you need

| | Used here | Needed for |
|---|---|---|
| CMake 3.25+, Ninja, C++20 compiler | Apple clang 21 | everything |
| Qt 6.5+ | 6.8.3 | everything |
| SuperCollider | 3.14.1 | sound, the sound tests, rebuilding SynthDefs |

The compiled SynthDefs are included, so building does not need sclang.

## Build and run

`build.sh` looks for Qt in `~/Qt` and for ctest beside cmake, then builds and runs the fast tests:

~~~sh
./build.sh dev
~~~

~~~sh
open "build/dev/Totems II.app"
~~~

The sound tests boot a real scsynth. `TOTEMS_TEST_DEVICE` names the output they use, for example `"BlackHole 2ch"`, which keeps them silent. Unset, they play quietly through the default output.

~~~sh
TOTEMS_TEST_DEVICE="BlackHole 2ch" ctest --preset dev -L integration
~~~

On this Mac ctest is not on the PATH. It is in `~/.local/opt/cmake/CMake.app/Contents/bin`.

## Where things are

| Path | Contents |
|---|---|
| `src/core` | Parts and sculptures as data, the mechanism, shape read as sound, the pieces. `totem.cpp` is the Totems language for totem parts: reading, checking, running, and laying out the carved face. `blocks.cpp` is moving pieces of it about |
| `src/run` | The player: turns the floor and sends each pluck ahead of time |
| `src/sc` | OSC, the scsynth connection and child process, the instrument registry. Taken from Totems |
| `src/ui` | Drawing, the floor, the bench, the window. `view.cpp` is what is seen from near and far: names, words, belts in the ground, what sounds. `navigator.cpp` is the map and the zoom buttons, `transport.cpp` the tempo and the count of beats |
| `synthdefs` | Source, manifests and compiled instruments, taken from Totems, and the recorder |
| `examples` | The twenty-nine pieces as files, written by `make_examples` |
| `tests` | Mechanism, window and sound tests, and four tools |

## Tools

~~~sh
build/dev/tests/render clockwork 8 out.wav
~~~

plays a piece offline through scsynth for that many turns and prints its levels.

~~~sh
QT_QPA_PLATFORM=offscreen build/dev/tests/shot out.png clockwork 2.66 select 12
~~~

draws the window to a picture with the floor turned that far. `shot out.png PIECE TURNS block FROM TO DY` draws one with a block of a totem in the hand, and `menu X Y` or `new X Y` one with the menu of that place or the list for a new totem open. `keys tdde` presses keys first: `d`, `u`, `l` and `r` for the arrows, `t` for Tab, `e` for Enter and `x` to pick up. With `GALLERY=1` in the environment, `shot` and `frames` use the white gallery.

~~~sh
build/dev/tests/make_examples examples
~~~

writes the pieces again after a change to `src/core/examples.cpp` or `src/core/ported.cpp`, which has the six from Totems.

~~~sh
build/dev/tests/frames clockwork 5
~~~

opens the window for five seconds, runs the piece silently and prints how often it was drawn, how even the gaps were and what each drawing cost.

~~~sh
QT_QPA_PLATFORM=offscreen build/dev/tests/backdrop clockwork
~~~

measures what lies behind the parts by itself, on the land and in the gallery (macOS only). With a folder after the piece, it leaves pictures there to compare with those of another build.

## How it runs

The window keeps the document and its history. Every edit publishes a whole new copy to the player thread, which is the only thing that talks to scsynth. A part's position is a plain function of how far the floor has turned, so a new copy takes over mid-turn without anything starting again. The player looks 80 ms ahead, a millisecond at a time, finds every peg that passes the front in that millisecond, and sends each as its own timed bundle. The drawing asks the same clock where the floor is now. While anything moves, each refresh of the display asks for the next, so it draws at whatever rate the display runs, 60 or 120 times a second, and the moments it draws are spaced as evenly as the refreshes.
