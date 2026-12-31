# Totems II: code as a kinetic sculpture

Totems II is a second answer to the question Totems asked. It keeps two things from Totems: you build by stacking parts and plugging parts in, and the sound is the same SuperCollider server playing the same instruments. Everything else is thought about differently.

![The piece Clockwork, with its brass drum selected](docs/img/clockwork.png)

## The different thought

A totem is an inscription. The program is a text, a nest of expressions, carved into a pole that stands still. A clock reads it eight times a second and asks each `when` whether its turn has come. Where a totem stands and how big it is mean nothing to the sound.

A turning is a mechanism. Nothing is written on it. The program is the machine, and running it is the machine turning, so you watch the program run by watching the sculpture move.

| | Totems | Totems II |
|---|---|---|
| The sculpture is | a carved pole, read | a machine, run |
| Code is | nested expressions | a train of parts |
| Time is | a number, `clock`, that you test | a motion that enters at the foot and climbs |
| Now is | the current tick | a place: the wire down the middle of every stack, which is rigid and never moves |
| Stacking means | one totem can hear the one below | the part below drives the part above |
| Plugging means | a block fills a slot as an argument | a peg in a hole is a note; a stack in an arm is a branch |
| Scope is | which block encloses which | which part holds up which |
| Shape | is free, and silent | is the sound |
| Time moves | in ticks | continuously |

The two are no longer kept apart. A totem can stand in a stack of turned parts as one more part, turned and bent by what holds it up, and bending what stands on it. See [Totems are parts too](#totems-are-parts-too).

## The one rule

**A part is moved by what holds it up.**

Motion enters at the foot, one turn for every four beats, and climbs the stack. A belt can bring it in from another sculpture instead. Each part passes on what it receives, changed, to whatever stands on it. So does pitch, loudness and tone. That is the whole language. There are no names, no arguments and no clock to consult, because a part never needs to ask for anything: what it needs arrives from below.

This rule does the work that nesting does in Totems. To make a gear affect a drum, put the drum on the gear. To keep it from affecting another drum, put that drum somewhere the gear does not hold up: below it, or out on an arm.

## The parts

Six kinds of part, a foot, a belt, and a frame to cast copies in.

| Part | What it does to what it holds up | Looks like |
|---|---|---|
| **Drum** | Nothing. It sounds. It has holes round its rim, and a peg plugged into a hole sounds, and shines, as it passes the wire | A block in the colour of the sound's material: basalt for `kick`, brass for `acid`, and so on, as in Totems |
| **Gear** | Bends time | Teal bands with teeth |
| **Cam** | Bends a value: pitch, loudness or tone | A navy band with steps in red or light blue |
| **Gate** | Lets notes through, or not, by what other drums have just done | A green frame with bars that go up and down, and a dotted olive line to each drum it hears |
| **Landing** | Starts a new storey, free of what is below | A wide orange slab with the storey's number on it |
| **Yoke** | Passes everything on three ways: up, and out along two arms | An orange hub with two arms, each ending in a cup |
| **Foot** | Turns. A brake stops it | A block with a step, in the material of the first drum it turns |
| **Belt** | Turns another sculpture's foot, as if that sculpture stood on the part the belt comes from | An olive strap with stitches, which runs in the ground |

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

It is decided by its own steps and nothing else. A clutch worked by a cam in another sculpture would need to know how long that cam had been in since the start, and positions here are worked out afresh from how far the floor has turned, with nothing remembered but what gates hear and what totems have rewritten. That is what lets an edit take over mid-turn. A belt from above a clutch does pass its stopping on to other sculptures.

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

### Totems are parts too

A totem can stand in a stack. It is the seventh kind of part: a block with code carved on it, written and painted as Totems does it, and drawn flat like everything else here. The one rule holds for it as for any other part, and that is how the two ways of thinking meet.

![Carved and turned: a tune written as a totem, riding a lift cam, with a kick below and hats above](docs/img/carved-and-turned.png)

**What holds a totem up moves it.** In Totems, `clock` counts by itself. Here it is how far the totem has been turned, sixteen ticks to the turn unless you set another number. Nothing in the code has to change for any of this:

| Under the totem | What it does to the code above |
|---|---|
| A gear | The clock runs faster or slower. Back makes it count down, swing swings its ticks, turn sets it ahead |
| A clutch | The clock stops, and goes on from where it was |
| A striker | Each knock of the drum below is one tick |
| A once gear, a landing, a belt | It comes in late, turns with the foot again, or takes its time from another sculpture |
| A lift, reach, shine, lean, glide or tone cam | Every note it plays is bent: `:freq` raised, `:amp` scaled, `:cutoff` opened, `:pan` moved, and so on for whatever the instrument has |
| A chance cam, a gate, a climb | Each note is thrown for, let through or not, or waits for its storey |

Where the sculpture stands, left to right, is added to `:pan`, as it is for a drum.

**A totem moves what it holds up.** Four words that Totems does not have do by code what a cam does by its shape: `(lift n)` in semitones, `(reach x)` from 0 to 1, `(shine x)` from 0 to 1 and `(lean x)` from -1 to 1. A drum stood on `(lift (cycle (list 0 3 7 12)))` is moved through those four notes. `share` names values for every totem the sharer holds up: up the stack, out along arms and along belts, and no further than a landing. That is the scope everything else has here, which part holds up which.

**It hears and is heard.** `(heard)` and `(since)` ask after whatever the totem's ring has been dragged to, drum or totem, as a gate's ring is. With a number, `(heard 2)`, they ask after the second of them. A gate can hear a totem. `(below)` is true when the drum or totem right beneath sounds at this moment. And what a totem plays knocks a striker above it, as pegs do, so a rhythm that is worked out can step a cam that is shaped.

What is not the same as in Totems:

| | In Totems | As a part here |
|---|---|---|
| `clock` | Counts the ticks of the piece | Counts the ticks of whatever holds the totem up |
| `heard`, `since` | Name the totem they ask after | Ask after what the ring is dragged to. A name written the Totems way is read as the first, second and so on |
| `rotate`, `swap`, `trade`, `handover`, `wake`, `park` | Point at a piece by picking it, and can be turned off for a document | Point at it by its name. See [Totems rewrite](#totems-rewrite) |
| Building | Blocks are dragged into slots, on totems that stand on poles | The same, between totems anywhere in the stacks. Taken off, a block is a loose totem, which can be stood on a stack as a part. Or the code is typed on the bench |
| A block put on top of another | The one that was there is parked beside | They change places when both fit, and otherwise it is laid on the floor |

Of the 38 totems in the six pieces that come with Totems, 31 can be put on a part as they are written. The other seven rewrite, or are rewritten, and need their lists given names first. With that done, all six come with Totems II, and they were played in both programs for up to 2,400 ticks: the same 32,461 notes at the same ticks, with every control the same and the place between the speakers within 0.025, but for values from `rand`, which each program draws for itself.

Chance is still the same every time: `rand` gives the same numbers at the same tick, and each totem has a **throw** number for another run of them.

### Totems rewrite

Six words change the piece while it plays. They reach drums and cams as well as totems.

| Word | What it does |
|---|---|
| `(rotate steps 1)` | Moves every item of a list along by one, and the last comes round to the front |
| `(swap low high)` | Two numbers change places, in one totem or two |
| `(trade mine (of 1 line))` | Two pieces change places, wherever they are |
| `(handover (of 1 line) (of 2 line) 16)` | The same, called so many ticks ahead, and seen coming |
| `(wake 1)`, `(park 1)` | Sound again, or fall silent. A part asleep goes on turning and holding up |

**A name says what to change.** Any list or number that `let` or `share` gives a name to can be rewritten. In Totems the piece is picked with the pointer. Here a name does it, so that the code says all of it, typed or dragged.

**The ring says where.** `(of 2 line)` is the list called `line` in the second thing that the totem's ring has been dragged to. `(of 2)` alone is the steps of a cam or the pegs of a drum. So a written list and a shaped cam can trade: that is where the two ways of building meet most closely.

![Spare steps, just after the cam and the totem have traded](docs/img/spare-steps.png)

**The piece as it was made is not touched.** What the totems make of it lasts from Run to Stop, so a piece goes the same way each time, and that is what is saved. **Keep What It Has Become** writes it into the piece, as one step that can be undone. **Hold** stops all rewriting and leaves everything as it stands.

**The hand has the last word.** A change made by hand to something that has been rewritten starts from what is seen, and calls off any handover on its way there.

**Nothing else in the stack moves.** A totem that may be given a longer list has room for the longest from the start, drawn as a dashed outline. A cam that may be given higher steps has room for those. What stands on them never shifts.

- What a tick asks for is done just after that moment, so the next tick is the first to hear it. If two ask for the same thing at once, the first has it. What could not be done is said beside the totem.
- A striker keeps its place when the drum or totem that knocks it is rewritten, parked or woken.
- Each copy from a casting is rewritten by itself. Keeping makes them the same again.
- A list that uses a name from outside itself can be rotated but not traded, because the name may mean nothing where it is going.

### Drawn flat

Everything is drawn in two dimensions, square on, with flat colour, and no perspective or shading on the parts. A turning part cannot be shown going round in a flat picture, so its rim is rolled out across its width instead: holes, pegs, steps and teeth slide from left to right, pass the wire down the middle, go off one edge and come back on the other.

That is clearer than a view in the round, because nothing is ever hidden round the back. Every hole of every drum and every step of every cam is in sight all the time, and what is at the wire is what is sounding.

Behind them is Totems' scene made simpler, with no gradients, no glow and no outlines: a sky of one colour, a sun and a moon, one range of mesas, and ground of one colour that rises to meet each foot. Shadows are the outlines of the parts slanted along the ground. The hour follows how loud a beat is, by the same sums as in Totems. The land is as wide as the foot and not as what stands on it, so that nothing in it moves when a part rides or reaches. Words beside the parts are on dark plates, so they read at any hour.

The white gallery is the other thing that can lie behind them, and it is flat and seen square on as well: a wall, the gap it stops at, a floor, doorways to a further room, and a white plinth under each foot in place of the raised land. Shadows there are the outlines of the parts moved a little to one side on the wall. The same hour moves them and warms the light, but the wall is never dark. Guides, marks and the threads between parts are drawn dark on it and light on the land.

What lies behind fills the window at every frame, so nearly all that it costs is the filling. Measured, one wide plain fill takes half as long as copying a ready picture of the same size, and a small part of what blending one takes. It also takes less time to paint over a place twice than to cut a fill into pieces that go round it. So both are plain fills, as few and as wide as can be. Only the soft shadows on the land and the slanting daylight on the wall are kept as pictures, no larger than they need to be, and shadows are worked out again only when something that throws one has moved. Drawing only the part of the window that moves was tried too. It saves little once a piece plays, because most of it moves, and it could leave marks behind.

### Near and far

A piece of eleven stacks does not fit a window at a size that can be read, so there are two ways of seeing it. From far out it is a row of stacks, and what matters is which is which and which is sounding: each has a name under its foot, and is outlined as it sounds. Near in it is parts, and what matters is what is written on them. Names and words are laid on the screen and not on the floor, so they are always one size, and no two are ever laid over each other. One that has no room is left out.

Belts run in the ground, as the roots between totems do in Totems. In the air they crossed every stack on their way. Each driver has a depth of its own, so that two runs can be told apart.

The bench is there only while something is selected. It opens over the foot of the floor, so nothing moves when it does, except that what it would have hidden is brought up from under it.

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

A totem standing here is painted exactly so, panel by panel and piece by piece, so the carved parts and the turned parts beside them are read by the same colours.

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

- The files in `src/sc` are Totems' own: the OSC codec, the scsynth connection with its handshake, voice limits and overrun checks, the child-process supervisor, and the instrument registry. They were copied and given this project's namespace; the wire contract is unchanged. Totems II runs its own private scsynth over loopback TCP, creates group 100, voice group 101 and the master on bus 16, and sends each note as a timed `/s_new` in a bundle.
- The instruments in `synthdefs` are Totems' compiled SynthDefs and manifests, byte for byte, with their source. An instrument made for one works in the other.
- What is new is the player in `src/run`. Totems seals one tick at a time. Totems II has no ticks, so its player works out, a millisecond at a time and a little ahead of the clock, which pegs pass the front, and gives each its own exact time.

## What is built

A desktop application in C++20 and Qt 6, like Totems: `build/dev/Totems II.app`.

- All seven kinds of part, castings, all eleven gears and eight cams, yokes inside yokes up to twelve deep.
- Totems as parts: the Totems language, with the words that rewrite, and with `lift`, `reach`, `shine` and `lean` added. Code is typed on the bench and carved as soon as it can be read; until then the totem goes on as it was, and what is wrong is said beside it. Numbers are dragged on the totem.
- Blocks: dragged along a totem, between totems and to and from the floor, copied, swapped, thrown away, and chosen from a list of what fits. An empty place is carved as one, and the totem plays its last whole version meanwhile.
- The floor: drag from the rack, stack, slip between, plug into arms, lift out with or without what is above, copy with Alt, put back on the rack to discard. Pegs by clicking holes. Drums reshaped by dragging their edges.
- Belts: pulled from a ring beside the selected part to another foot, moved or taken off by dragging the belt itself. Files with belts are marked schema 2, and those with storeys, strikers or drums with controls of their own schema 3, and those with chance, gates, anything that happens once or the finer values schema 4, and those with totems schema 5, so an earlier build refuses them rather than playing them wrongly.
- The view: names under the stacks, zoom buttons, a map of the floor, and coming near a stack by double-clicking it.
- Gates: pulled from a ring at their right to any drum, or chosen from a list on the bench.
- The bench: the selected part's rim rolled out flat, with every hole or step at once, and its numbers, with every control its instrument has.
- Run, stop, a count of turns and beats, tempo while playing, panic, undo and redo, save and open, copies kept of unsaved pieces (`src/ui/keep.h`: a folder for each, with its last three copies and a lock while a window has it open), recording to a WAV file that the sound server writes itself (`turnings_record_v1`, after the master), a silent simulation when SuperCollider is missing.
- Rewriting: lists, steps, pegs and whole parts changed by totems as they play, shown on the floor and the bench, held or kept from the Edit menu.
- One list of what can be done (`src/ui/actions.cpp`), read by the right button and the keys, as in Totems: new totems and parts where the floor is clicked, stacking from the menu, and picking up with single clicks. Blocks can be selected, typed over and placed with the keys alone (`src/ui/keys.cpp`): Tab goes from totem to totem, so the bench is reached with Enter or E.
- Twenty-nine pieces: *First turn*, *Phase*, *Five against eight*, *Clockwork*, *Conductor*, *Catch and release*, *Round*, *Storeys*, *Slides*, *Wheels*, *Sway*, *Knock on*, *Squelch*, *Loose change*, *Question and answer*, *There and gone*, *Nineteen*, and five that mix the two kinds of part, *Carved and turned*, *Knock code*, *One root*, *Spare steps* and *Changing hands*, and the six that come with Totems: *First gesture*, *Computed controls*, *Rotating list*, *Acid*, *Electropop* and *Arpeggios in phase*, and last *Small hours*, a slow sad song over a fast break, with both kinds of part in every stack.
- The sky, the land and the shadows from Totems, with the hour following the music.

Checked on this Mac (Apple Silicon, macOS 26.4, Qt 6.8.3, SuperCollider 3.14.1):

| Check | Result |
|---|---|
| The mechanism: 74 tests of gears, clutches, cams, chance, gates, storeys, arms, belts, castings, totems, moving blocks, rewriting, instrument controls, shape-to-sound, editing and saving | Pass |
| The window: 43 tests making the gestures with real mouse events, offscreen. One drags blocks at random 400 times, and no form is ever lost | Pass |
| The real server: boots scsynth, loads the nine SynthDefs, plays every instrument, confirms notes started, stops with nothing left, panics. Once with the player alone and once driven by the window | Pass, with the output sent to BlackHole so it was silent |
| Each piece rendered offline through scsynth with the live encoding | Sound present, peaks 0.10 to 0.57, and 0.03 to 0.90 for the six from Totems. Nothing at the limiter |

Not checked: nobody has listened to it through loudspeakers yet, so the balance of the pieces is by the numbers only. Windows and Intel Macs are untried. The window has been drawn and driven offscreen but not used by hand.

## What comes next

Everything that was on this list has been built, the words that rewrite among them.

The six pieces that come with Totems have been brought over as pieces here. A file of your own from Totems cannot be opened: each of its totems would have to be put on a part by hand, pole by pole.
