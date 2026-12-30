# Turnings: code as a kinetic sculpture

Turnings is a second answer to the question Totems asked. It keeps two things from Totems: you build by stacking parts and plugging parts in, and the sound is the same SuperCollider server playing the same instruments. Everything else is thought about differently.

![The piece Clockwork, with its brass drum selected](docs/img/clockwork.png)

## The different thought

A totem is an inscription. The program is a text, a nest of expressions, carved into a pole that stands still. A clock reads it eight times a second and asks each `when` whether its turn has come. Where a totem stands and how big it is mean nothing to the sound.

A turning is a mechanism. Nothing is written on it. The program is the machine, and running it is the machine turning, so you watch the program run by watching the sculpture move.

| | Totems | Turnings |
|---|---|---|
| The sculpture is | a carved pole, read | a machine, run |
| Code is | nested expressions | a train of parts |
| Time is | a number, `clock`, that you test | a motion that enters at the foot and climbs |
| Now is | the current tick | a place: the wire down the middle of every stack |
| Stacking means | one totem can hear the one below | the part below drives the part above |
| Plugging means | a block fills a slot as an argument | a peg in a hole is a note; a stack in an arm is a branch |
| Scope is | which block encloses which | which part holds up which |
| Shape | is free, and silent | is the sound |
| Time moves | in ticks | continuously |

## The one rule

**A part is moved by what holds it up.**

Motion enters at the foot, one turn for every four beats, and climbs the stack. A belt can bring it in from another sculpture instead. Each part passes on what it receives, changed, to whatever stands on it. So does pitch, loudness and tone. That is the whole language. There are no names, no arguments and no clock to consult, because a part never needs to ask for anything: what it needs arrives from below.

This rule does the work that nesting does in Totems. To make a gear affect a drum, put the drum on the gear. To keep it from affecting another drum, put that drum somewhere the gear does not hold up: below it, or out on an arm.

## The parts

Six kinds of part, a foot, a belt, and a frame to cast copies in.

| Part | What it does to what it holds up | Looks like |
|---|---|---|
| **Drum** | Nothing. It sounds. It has holes round its rim, and a peg plugged into a hole plucks the wire as it passes | A block in the colour of the sound's material: basalt for `kick`, brass for `acid`, and so on, as in Totems |
| **Gear** | Bends time | Teal bands with teeth |
| **Cam** | Bends a value: pitch, loudness or tone | A navy band with steps in red or light blue |
| **Gate** | Lets notes through, or not, by what other drums have just done | A green frame with bars that go up and down, and a dotted olive line to each drum it hears |
| **Landing** | Starts a new storey, free of what is below | A wide orange slab with the storey's number on it |
| **Yoke** | Passes everything on three ways: up, and out along two arms | An orange hub with two arms, each ending in a cup |
| **Foot** | Turns. A brake stops it | A block with a step, in the material of the first drum it turns |
| **Belt** | Turns another sculpture's foot, as if that sculpture stood on the part the belt comes from | An olive strap with stitches |

### Gears bend time

| Gear | Everything it holds up… |
|---|---|
| **gear** *a* : *b* | goes round *a* times for every *b* below. Two bands: a wide one under a narrow one speeds things up |
| **back** | turns the other way, so plays backwards |
| **turn** *a*/*b* | is set that far ahead. A canon is one of these |
| **slip** | creeps ahead smoothly: *a*/*b* of a turn every *c* turns. Two bands with a dark one between that slips |
| **swing** | has the second of every pair come late. An eccentric wheel |
| **ratchet** *n* | moves in *n* clicks a turn rather than smoothly |
| **index** *n* | moves one click of 1/*n* for each whole turn below. A slow counter |
| **striker** *n* | moves one notch of 1/*n* for each peg of the nearest drum below that passes the wire. A wheel with a finger under it that the pegs push |
| **dice** | is thrown to one of so many places, so many times a turn, and stands there until the next throw. A pink band with two dice on it |
| **once** | stands still for so many turns, goes for so many, and then stops for good. Under the wheel is the whole of its way, with a mark where it is now |
| **clutch** | turns only while the clutch is in. While it is out, it stands still, and when it takes up again it goes on from where it stopped |

Gears compose by stacking, and the arithmetic is the arithmetic of real gear trains. A 1 : 2 under a 2 : 1 is no change. A slip under a drum and its tune moves both together.

A clutch has steps round its rim like a cam, each in or out, and its own *a* : *b*. It is not the same as a reach cam at 0. Reach silences pegs that go on turning, so a tune comes back where it would have been. A clutch stops the tune itself, so it comes back where it left off, and slides against whatever kept going.

It is decided by its own steps and nothing else. A clutch worked by a cam in another sculpture would need to know how long that cam had been in since the start, and positions here are worked out afresh from how far the floor has turned, with nothing remembered but what gates hear. That is what lets an edit take over mid-turn. A belt from above a clutch does pass its stopping on to other sculptures.

### Strikers let notes move things

Every other gear is moved by turning. A striker is moved by notes: each peg of the nearest drum below knocks it round one notch, and everything on it. So one drum can hold a rhythm and what stands on it the tune, each as long as it likes. A rhythm of six under a tune of seven is six knocks against seven notes, and comes round after seven turns.

- **What it stands on still moves it.** The drum is below, or at the other end of a belt, or further down the trunk that an arm grows from. A landing starts afresh, so a drum on the storey below does not reach it.
- **It listens to pegs and nothing else.** Gears between the drum and the striker make no difference, and pegs knock even while a reach cam has drawn them in or their storey is closed. A silent drum is a good hammer.
- **The first knock is hole 0.** Until it comes, what stands on the striker waits, and does not sound. A drum going backwards knocks backwards.
- **Knocks pass on.** A knocked drum can knock another striker, all in the same instant: every third note of the tune rings a bell.
- **Nothing is counted as it happens.** How many pegs a drum has had pass is known from how far it has turned, so a striker is where it is by the same rule as everything else, and an edit still takes over mid-turn. The other side of that is that putting a peg in the drum moves the striker to where it would be had the peg always been there.

### Cams bend values

A cam has steps round its rim, and the step at the wire is the one that counts. Each kind is cut differently, so that its shape is its meaning.

| Cam | Cut | Everything it holds up… |
|---|---|---|
| **lift** | Columns of different heights, with a pin riding on the one at the wire | is raised by that many semitones, or by steps of any other division of the octave. The part standing on the pin really is raised: it goes up and down its pole, between a lowest and a highest place that are marked. Nothing else moves. The next part up sits still at the highest place, so a tune is seen as one part rising and falling in its own room. It eases from one height to the next and is in place when its note sounds |
| **reach** | Blocks of different heights; none at all is 0 | has its pegs pushed out or drawn in. At 0 they are out of reach of the wire, and silent. An arrangement is a slow reach cam |
| **glide** | Blocks standing above a line, or hanging below it. The line is the note | slides in from that many semitones above or below. The note it lands on is not moved |
| **lean** | Arrows pointing left or right, larger for further, and a bead on a track that shows where the notes lean now | sounds that far to the left or right of where it stands |
| **tone** | Blocks above or below a yellow line, which is the drum's own setting, with the name of a control beside them | has that one control of its instrument moved up or down |
| **chance** | A pink band with blocks of different heights; none at all is never | sounds or not, note by note, at those odds |
| **shine** | Tiles from dull to polished | is brightened or dulled, in sound and in surface |

Lifts add up the stack, so a riff stood on a chord progression is transposed by it. Reaches multiply. The nearest shine below wins. Leans add up too, starting from where the drum stands, on the floor or on an arm, and go no further than the edge. A note keeps the place it starts in: it does not travel while it rings. Glides add up like lifts, and on top of the glide the drum itself is set to. Only the 303 has a glide, so only `acid` drums follow one.

A **tone** cam moves whichever control it is set to: cutoff, resonance, sweep, wave, pulse width, the kick's punch, or a drum's level, its fine tuning, or how long its notes last. An imported instrument's own controls join the list. The controls have nothing in common, one being a fraction and another thousands of hertz, so a step is not a value. It is how far to go from where the drum has the control: 8 is as far up as the instrument allows, -8 as far down, and 0 leaves it. So a cam can be moved to another control, or stood under two different instruments, and still make sense, and it can never ask for too much. Tone cams for one control add up, and those for different controls pass each other by. Glide is not on the list, because it has a cam of its own that counts in semitones.

It differs from shine, which is one plain gesture for everything above it, moves the filter of whatever has one, and shows on the surface. A drum follows a tone cam only if its instrument has that control. If none above does, the cam says so.

An eighth cam, **climb**, bends no value. It chooses which storeys sound.

Any cam can go through its steps in one of three ways: **over and over**, as a wheel does; **once**, stopping on its last step for good; or **at random**, picking each step. This is a choice for the cam and not only a gear, because a cam that picks its notes should not upset the time of the drum above it. A tune can be random and its rhythm steady.

### Chance is the same every time

Totems' `rand` is repeatable, and so is chance here. Each throw is worked out from its number and nothing else, so a piece runs the same way each time it is run, an edit takes over in the middle of a turn, and a sculpture that plays another's part a turn late drops the same notes. Another **throw** number is another run of luck.

- **Again after** *n* turns brings the same throws round. Chance makes the material, and repeating it makes it a riff.
- **Odds multiply.** Each chance cam throws for itself, so a half standing on a half is a quarter. Two sounds on one cam are thrown for apart.
- **Dice move the drum itself.** It sounds the peg it lands on, if there is one, and none of those on the way. On a striker, each knock can be a throw.

### Gates listen

Everything else here is moved by what holds it up. A gate is not moved at all. It hears drums, anywhere on the floor, and lets the notes above it through **when** one of them has sounded, or **unless** one has: in the last so many parts of a turn, or at the same moment.

- **Two gates are "and", two drums on one gate are "or", and "unless" is "not".** That is all of logic, made by stacking.
- **"Unless" hears silence.** A voice that comes in when another has been quiet for half a turn is one gate.
- **They can hear each other.** Belts cannot run in a ring, because a machine cannot turn itself. Listening can, because what is heard is already past: one asks, the other answers. The one case that cannot be settled is a ring of gates that all ask about the same moment. In that, none of them hears the others.
- **Only what sounds is heard.** A note stopped by chance or by another gate is not. A striker is different: it is pushed by pegs, whether or not they sound.

This is the one thing that is remembered here and not worked out, since whether a voice sounded can hang on what another did, and that on the first, all the way back. The memory is only when each drum last sounded, and it is empty at every start, so a piece still goes the same way every time.

### Once is a beginning and an end

Everything that turns comes round again, which is good for a loop and no help with a song. A **once** gear comes in after so many turns, or goes away after so many, and never repeats. A climb cam that goes round once is a whole arrangement: voices enter, and at 0 they have all left and it stays that way.

### Storeys go up a stack

Without a landing, everything in a stack governs everything above it, so a tall stack can only be one thing, more and more bent. A landing ends that. What stands on it turns as the foot does, at the foot's pitch, loudness and tone, whatever the gears and cams just below have done. So one trunk can carry a bass line, hats and a tune, each with time and pitch of its own, and no arms.

It keeps the one rule. A landing hands on motion like any other part; what it hands on is the motion at the bottom.

A **climb** cam makes the height mean something. Storeys are counted from it: the first stands straight on it, and each landing starts the next. The step at the wire says which of them sound, either every storey up to that one, or only that one. A storey that is waiting goes on turning, silent and faint, so it comes in where it would have been.

- **Under the climb is for everything.** A landing comes back to the last climb below it, not past it. Harmony, swing or a kick put under the climb is shared by every storey, or always there.
- **Read upwards, it is an arrangement.** Up to 1, 2, 3, 4 is a song building. Only 1, 2, 1, 3 is verse and chorus. Each step can be seen as the pile of storeys it opens.
- **Storeys move whole.** Alt with the arrows moves a part one place up or down, and a landing takes everything standing on it.
- **Arms and belts hang from their storey.** They are silent while it is. On an arm, a landing goes back to where the arm begins; on a belted sculpture, to what the belt brings.

A cam has its own reduction, *a* : *b*, so it can turn slowly without slowing what is above it. One step a turn is 1 : 4 on a cam of four steps.

### Castings are the function

Frame a part and everything on it, and the run becomes a casting with a letter. Pour another and there are two A's. Every A holds the same parts: change something in any one of them, a peg, a step, a whole part slipped in or lifted out, and all of them change at once.

- **There is no separate mould to go and find.** Each casting is the mould. The one you are looking at is the one you edit.
- **What it stands on is its argument.** Three A's stood on a turn, a lift and nothing are the same tune late, transposed and plain. That is what a function call is here: the same thing, given a different motion.
- **The frame does nothing to the motion.** A casting sounds exactly as its parts would without it, and what stands on it is moved by the last part inside.
- **A casting can hold other castings**, but not itself, directly or through another. There is no recursion.
- **Melting** takes the frame off one, which then changes by itself. The others stay as they are.

### Belts join sculptures

A belt runs from any part, or any foot, to the foot of another sculpture. That foot stops listening to the floor and receives what the part hands on: time, pitch, loudness and tone together. So the rule does not change. A belted sculpture is moved by what holds it up, only at a distance, and it sounds exactly as it would standing there, except that it keeps its own place on the floor, left or right.

- **A conductor** is a small sculpture that others are belted to. Its lift is their shared harmony, its gears their shared time, and its brake stops them all.
- **Which part the belt comes from is the choice of what to share.** Belted below the swing, a sculpture shares the harmony and stays straight. Belted above it, it swings too.
- **One part can drive many feet, and belts can run on from sculpture to sculpture**, but a foot has one belt at most, and belts cannot run in a ring: a machine that turned itself would have no first cause.
- **A belt belongs to its part.** Move the part and the belt goes with it. Take the part away, or stack it on the sculpture it drives, and the belt comes off, leaving that foot to the floor.
- The belt is one to one whatever the size of its wheels. Gears bend time; belts only carry it. A lift is carried as pitch, but the belted sculpture's foot stays on the ground.

### Drawn flat

Everything is drawn in two dimensions, square on, with flat colour and no perspective or shading. A turning part cannot be shown going round in a flat picture, so its rim is rolled out across its width instead: holes, pegs, steps and teeth slide from left to right, pass the wire down the middle, go off one edge and come back on the other.

That is clearer than a view in the round, because nothing is ever hidden round the back. Every hole of every drum and every step of every cam is in sight all the time, and what is at the wire is what is sounding.

### Colours are Totems' colours

A colour means here what it means in Totems, whose carved panels are painted by what an operation does and whose numbers are coloured by their kind.

| Colour | In Totems | Here |
|---|---|---|
| Teal | Rhythm: `mod`, `zmod` | Gears |
| Green | Logic: `and`, `not`, `=` | What lets things through or does not: a clutch, a climb, a gate |
| Pink | Arithmetic: `+`, `*`, `rand` | Chance: chance cams, dice, and the edge of any cam that picks its steps |
| Navy | Lists: `list`, `at`, `cycle` | The band of every other cam, which is a list read out as it turns |
| Red | A whole number | Steps of pitch: lift, glide |
| Light blue | A decimal | Steps that are parts of a whole: reach, shine, lean, tone, chance |
| Yellow | A sound, or a control such as `:res` | The line and foot of a tone cam, which moves a control |
| Orange | Structure: `do`, `let`, `lambda`, `call` | Yokes, landings and the frames of castings |
| Purple | A name | The letter of a casting |
| Olive | Other totems: `heard`, `since`, `share` | What one thing has from another: belts, strikers, which feel a drum's pegs, and the lines from gates to what they hear |
| The material | The sound a totem makes, or marble for none | Drums, and the foot, which takes the first sound of its sculpture |

So a cam has two colours. The band says that it is a list, and the steps say what kind of number is in it, standing out of it as the ridges stand out of a totem. A foot is a shade darker than its material, so that it does not run together with a drum on it, as Totems does with one panel inside another of its colour. Totems' brown and cream have no part of their own here: `play` is the wire, and nothing edits itself.

Cams of the same colours are told apart by their shape, as they always were: columns, blocks, tiles, arrows, or blocks either side of a line, which is yellow for a tone and cream for a glide.

### Or round

Any drum, cam or gear can be drawn as a circle facing you instead, turning about its middle. It is still flat: a wheel seen square on. Each part has its own switch, so a stack can mix the two. It plays the same notes either way. The one thing that can shift is left and right: a round lift is wider, so an arm below it may have to reach a little further out.

- **The wire comes down to the middle**, so now is at the top of the circle. Things pass it from left to right, as they do when a rim is rolled out.
- **A round lift is a cam in earnest.** Its edge stands out as far as each step is high, and the part above rides on the edge at the top, up and down its own pole while it turns. Nothing else moves.
- **A round gear shows its two speeds**, the dark wheel turned from below and the light one that it turns.
- **A round drum has a band round a hub.** Wider is still lower. Its height is no longer free to show how long it rings, so the depth of the band does.

Yokes, castings, landings and feet do not go round, so they have no such switch. Rolled out is how a part comes, because it is shorter: a circle is as tall as it is wide.

### Shape is sound

The Totems specification set geometry-driven pitch aside for a separate experiment. This is that experiment.

| What you see | What you hear |
|---|---|
| A wider drum | A lower note. Drag its edge |
| A taller drum, or a deeper band on a round one | A longer note. Drag its top, or its hub |
| A longer peg | A louder note. There are twelve lengths, and a click goes through the three common ones |
| The material | The instrument |
| A part riding higher on a lift | A higher note |
| Pegs drawn in | Quieter, down to silence |
| A brighter surface | A brighter tone |
| Words beside a drum | The instrument's own controls, where they have been changed |
| Further left on the floor, or out on a left arm, or a lean cam's bead to the left | Further left in the sound |

An instrument has more to it than a shape can show. The rest is on the bench: a level and fine tuning for every drum, the 303's cutoff, resonance, sweep, wave and glide, the pulse's cutoff and width, the pad's cutoff, the kick's punch. A drum with any of these changed says so in words beside it. They are plain settings, the same for every peg of the drum, and tone and glide cams are how they change from note to note. Shine still opens and closes the filter, or the kick's punch, from wherever the drum has set it.

## Stacking and plugging

Both gestures are kept from Totems, and both are literal now.

**Stacking** is dropping a part onto a stack, or slipping it between two others. It is the only way to say that one thing governs another. Pick a part up and everything it holds up comes with it, because that is what holding up means. Hold Shift to slip one part out alone, and the rest drops down.

**Plugging** is putting a peg in a hole, or a stack in the cup of an arm. Pegs are the notes. Arms are the branches: what a gear or a cam does out on an arm stays on that arm.

The first gesture, to match the one in the Totems specification: a drum with four pegs is turning. Pick up the 3 : 2 gear lying on the floor and slip it under the drum. The rhythm changes to six in a turn without starting again, because nothing was restarted: the drum is simply being turned faster now. Undo, and it is four again.

## What this way of thinking makes easy, and hard

Easy here, hard or impossible in Totems:

- **Phasing that slides.** The Totems guide says of its Reich piece that "the slow slide between positions in Reich's own pieces is not possible here", because Totems plays on its ticks. A slip is exactly that slide. The piece *Phase* is two arms, twelve notes each, and one slip.
- **Swing, triplets against fours, any ratio.** Time is a real number, so 3 : 2 needs no finer grid.
- **Tune and rhythm of different lengths.** A lift of five steps under a drum of eight holes, geared 8 : 5, is five notes against eight.
- **Seeing the piece.** The outline of the sculpture is the orchestration, the parts riding up and down their lifts are the tune, and what is at the wire is what you hear.

Hard here, easy in Totems:

- **Arithmetic.** There are no numbers to add. A casting is a function only of what it stands on, and cannot be given a number. A cam is a list and a gear is a multiplication of time, and that is all the mathematics there is.
- **Self-editing.** Nothing in a turning rearranges itself.
- **Reading it cold.** A totem says `zmod clock 4` on its face. A gear says only 3 : 2.

## The sound

The same SuperCollider audio as Totems, not a likeness of it.

- The files in `src/sc` are Totems' own: the OSC codec, the scsynth connection with its handshake, voice limits and overrun checks, the child-process supervisor, and the instrument registry. They were copied and given this project's namespace; the wire contract is unchanged. Turnings runs its own private scsynth over loopback TCP, creates group 100, voice group 101 and the master on bus 16, and sends each note as a timed `/s_new` in a bundle.
- The instruments in `synthdefs` are Totems' compiled SynthDefs and manifests, byte for byte, with their source. An instrument made for one works in the other.
- What is new is the player in `src/run`. Totems seals one tick at a time. Turnings has no ticks, so its player works out, a millisecond at a time and a little ahead of the clock, which pegs pass the front, and gives each its own exact time.

## What is built

A desktop application in C++20 and Qt 6, like Totems: `build/dev/Turnings.app`.

- All six kinds of part, castings, all eleven gears and eight cams, yokes inside yokes up to twelve deep.
- The floor: drag from the rack, stack, slip between, plug into arms, lift out with or without what is above, copy with Alt, put back on the rack to discard. Pegs by clicking holes. Drums reshaped by dragging their edges.
- Belts: pulled from a ring beside the selected part to another foot, moved or taken off by dragging the belt itself. Files with belts are marked schema 2, and those with storeys, strikers or drums with controls of their own schema 3, and those with chance, gates, anything that happens once or the finer values schema 4, so an earlier build refuses them rather than playing them wrongly.
- Gates: pulled from a ring at their right to any drum, or chosen from a list on the bench.
- The bench: the selected part's rim rolled out flat, with every hole or step at once, and its numbers, with every control its instrument has.
- Run, stop, tempo while playing, panic, undo and redo, save and open, a silent simulation when SuperCollider is missing.
- Seventeen pieces: *First turn*, *Phase*, *Five against eight*, *Clockwork*, *Conductor*, *Catch and release*, *Round*, *Storeys*, *Slides*, *Wheels*, *Sway*, *Knock on*, *Squelch*, *Loose change*, *Question and answer*, *There and gone* and *Nineteen*.

Checked on this Mac (Apple Silicon, macOS 26.4, Qt 6.8.3, SuperCollider 3.14.1):

| Check | Result |
|---|---|
| The mechanism: 57 tests of gears, clutches, cams, chance, gates, storeys, arms, belts, castings, instrument controls, shape-to-sound, editing and saving | Pass |
| The window: 27 tests making the gestures with real mouse events, offscreen | Pass |
| The real server: boots scsynth, loads the nine SynthDefs, plays every instrument, confirms notes started, stops with nothing left, panics. Once with the player alone and once driven by the window | Pass, with the output sent to BlackHole so it was silent |
| Each piece rendered offline through scsynth with the live encoding | Sound present, peaks 0.10 to 0.55, nothing at the limiter |

Not checked: nobody has listened to it through loudspeakers yet, so the balance of the pieces is by the numbers only. Windows and Intel Macs are untried. The window has been drawn and driven offscreen but not used by hand.

## What comes next

Everything that was on this list has been built. The one thing that Totems can do in music and this cannot is rebuild itself while it plays, with `swap`, `trade` and `handover`. That has been left out by choice.
