# Playing Totems II

A turning is a stack of parts on a foot. The foot turns once every four beats, and each part is moved by whatever holds it up.

![The first piece, with a gear on its way under the drum](img/first-turn.png)

## The first minute

1. Open Totems II. One drum stands on a foot, and three spare parts lie on the floor. The top bar shows `● scsynth 48 kHz` once sound is ready; it starts with the first Run.
2. Press **Space**. The drum turns, and each of its four pegs plucks the wire down its middle as it slides past.
3. Drag the small gear marked 3 : 2 from the floor and let go when the blue bar appears under the drum. The drum now goes round three times for every two of the foot: six notes a turn. Nothing started again.
4. Drag the cam with the red steps in above the gear. The drum rides up and down on its steps, and the notes go with it. Dashes mark how low and how high it goes; anything stacked above it sits still on the top line.
5. Undo with **Cmd+Z** (Ctrl+Z elsewhere), twice. Press **Space** to stop.

While it plays, the four lamps in the top bar are the beats of a turn, the first in orange, and beside them is the turn it is in, counted from 1.

**Panic** is Escape twice, or the red button. It silences everything and ends the sound server. The next Run starts a fresh one.

## Reading a sculpture

Read it from the foot up. Motion comes in at the bottom, and every part hands it on, changed, to the part standing on it. The wire down the middle is now: whatever is at the wire is what you hear.

Everything is drawn flat. A part's rim is rolled out across its width, so as it turns its pegs, steps and teeth slide from left to right past the wire, go off the right edge and come back on the left. Nothing is hidden: every hole and step is always in sight.

| Part | What it does |
|---|---|
| A block of one material with a row of holes | A **drum**. A peg in a hole sounds as it passes the wire |
| Teal bands with teeth | A **gear**. It bends time for everything above it. The words beside it say how |
| Red columns on a navy band, with a pin standing on one | A **lift** cam. It raises the pitch of everything above it by the step at the wire, in semitones. The bench can set it to other divisions of the octave. The part standing on it rides up and down inside a dashed outline; the parts above that sit still. A yoke or a casting on a lift stays put, so its arms do not move |
| A navy band with light blue blocks | A **reach** cam. It pushes the pegs above it out, or draws them in: 4 is full, 0 is silent |
| A band of blue tiles, dark to bright | A **shine** cam. It brightens or dulls everything above it, from 0 to 8 |
| A navy band with red blocks above and below a line | A **glide** cam. Each note above slides in from that far above or below. Only `acid` drums glide |
| A navy band of light blue arrows with a bead above | A **lean** cam. Each note above sounds as far left or right as the arrow at the wire says. The bead shows where that is now |
| A navy band with light blue blocks either side of a yellow line | A **tone** cam. It moves one control of the instruments above, such as resonance. The words beside it say which |
| A pink band with light blue blocks | A **chance** cam. Each note above sounds or not by chance. The taller the block at the wire, the likelier |
| A pink band with two dice | **Dice**. What stands on it is thrown from place to place |
| A green frame with bars | A **gate**. Notes above get through only when, or unless, another drum has just sounded. A dotted line runs to each drum it hears. The bars are up while it is open |
| A green band with piles of blocks | A **climb** cam. The pile at the wire shows which storeys sound |
| A wide orange slab with a number | A **landing**. It starts a new storey, free of the gears and cams below |
| An orange bar with a cup at each end | A **yoke**. Each arm carries its own stack. What happens on an arm stays on that arm |
| An orange frame with a letter on purple | A **casting**. Every frame with that letter holds the same parts, and they change together |
| A block with a step, on the ground | The **foot**. It is made of whatever its first drum is, or marble if it has none. The triangle on it means it turns; an open square means the brake is on |

The colours are the ones Totems uses for the same jobs. Teal is rhythm: gears. Green lets things through or does not: clutches, climbs and gates. Pink is chance: chance cams, dice, and the edge of any cam that picks its steps. Navy is a list, read out step by step: the other cams. On a cam, red steps are whole numbers, which here are steps of pitch, and light blue steps are decimals. Yellow is a control of an instrument: tone cams. Orange is structure: yokes, landings and castings. Purple is a name, and olive is what one thing has from another: belts, and strikers.

### Sky and land

The sculptures stand on Totems' land, under its sky. The ground comes up to meet each foot, and what stands there throws its shadow on it, flat. The hour goes with how loud the music is: dawn when it is quiet or stopped, then day, dusk, and night at its loudest. The sun crosses the sky as that changes, and the moon comes up as it sets. It keeps time with the tempo, and never takes less than twenty turns to go from dawn to night. When you stop, it goes back to dawn.

### The white gallery

Press **B**, or choose **View > Background > White Gallery** or the same from the menu on open floor, to show the sculptures in a white gallery instead, and **B** again to go back. Each foot stands on a white plinth, as high as the foot is, and what stands there throws its shadow on the wall behind it. The light follows the music here too: cool while it is quiet, bright as it grows, and warm and lower at its loudest, with the daylight from the windows crossing the wall. Totems II remembers which of the two you chose.

### Round parts

Select a drum, a cam or a gear and press **R**, or tick **round** on the bench, and it is drawn as a circle that turns facing you. Select a foot first to do its whole sculpture, or a yoke or a casting to do everything in it. With nothing selected, R does everything on the floor. If circles would stand taller than the window, the view draws back to keep them all in sight, and returns when you flip back. It plays the same notes either way.

On a circle, now is at the top: the wire comes down from there to the middle. On a round lift, the part above rides up and down on the edge as it turns. A round drum rings longer the deeper its band is: drag the handle on its hub.

![Wheels, with the round lift selected](img/wheels.png)

A drum's shape is its sound: wider is lower, taller rings longer, and a longer peg is louder. Its material is its instrument, the same as in Totems.

| Material | Sound | Material | Sound |
|---|---|---|---|
| Basalt | `kick` | Ash | `sine` |
| Limestone | `clap` | Cedar | `pulse` |
| Copper | `hat` | Jade | `pad` |
| Brass | `acid` | Flint | `noise` |

Where a sculpture stands on the floor, left to right, is where it sounds. So is which arm a drum is on.

## The gears

| Gear | Everything above it |
|---|---|
| 3 : 2 | goes round 3 times for every 2 below |
| back | turns the other way |
| turn 1/4 | is set a quarter turn ahead |
| slip 1/12 in 4 | creeps ahead, a twelfth of a turn every 4 turns |
| swing 62 | plays the second of each pair late, at 62 in 100 |
| click 8 | moves in 8 clicks a turn |
| index 8 | moves one click of an eighth for each whole turn below |
| strike 8 | is knocked round an eighth by each peg of the drum below |
| dice 16, 8 a turn | is thrown to one of 16 places, 8 times a turn. A drum sounds the peg it lands on |
| after 4, for 8 | stands still for 4 turns, goes for 8, and then never again |
| clutch 1 : 4 | turns while the clutch is in, holds still while it is out, then goes on from where it stopped. The words beside it say when it is out |

A cam with 1 : 4 beside it turns once for every four turns below it, so a cam of four steps changes once a turn.

## Editing

| To | Do this |
|---|---|
| Add a part | Drag it from the rack on the left onto a sculpture |
| Start a new sculpture | Drag the foot from the rack onto the floor |
| Move a part | Drag it. Everything it holds up comes too |
| Move one part alone | Shift-drag. The rest drops down |
| Copy | Alt-drag, or Cmd+D |
| Fold the rack away | Click the arrows at its top right, or press Shift+H. It leaves a strip down the side: click that to bring it back, or drop a part there to take it away. Totems II remembers which you chose |
| Take a part away | Drag it back to the rack, or select it and press Backspace |
| Plug a peg in | Click an empty hole |
| Change a peg | Click it: longer, then shorter, then out. For any of twelve lengths, drag it on the bench |
| Have a gate hear a drum, or stop | Select the gate and drag the ring at its right to the drum |
| Have a totem hear a drum, or get hold of it to rewrite it | Select the totem and drag the ring at its right there. It can go to a cam too |
| Make a drum lower or higher | Select it and drag the handle on its right edge |
| Make a drum ring longer | Select it and drag the handle at its top left |
| Flip a part between side on and front on | Press R, or tick **round** on the bench. With nothing selected, R flips everything |
| Put the brake on | Click the mark on the foot, or Cmd+B |
| Move a sculpture | Drag its foot |
| Move a block of a totem's code | Select the totem and drag the block by its word, onto any totem or the floor. With Alt, a copy |
| Add, change or take off a block | Press **N**, or right-click a block |
| Place a new totem | Right-click the floor, or double-click it, or press **N** with nothing selected |
| Place a new part or a foot | Right-click the floor |
| Put a totem or a part on another part, or under it | Right-click the part |
| Everything else that can be done with a thing | Right-click it, or select it and press **M** |
| Belt one sculpture to another | Select a part or a foot, then drag the ring at its left to the other sculpture |
| Move a belt | Drag the belt, in the ground by the foot it turns, to another foot |
| Take a belt off | Drag it to open floor, or select the foot it turns and press **Take Belt Off** |
| Select the part or the block above or below | Up and Down arrows |
| Change a block of code where it stands | Double-click it, or select it and press Enter |
| Move a part, or a whole storey by its landing, up or down | Alt with the up and down arrows |
| Pan and zoom | Drag the floor, scroll with two fingers, pinch. A mouse wheel zooms |
| See everything | **Fit**, in the bottom right corner, or Cmd+0. The window opens filling the screen with everything in view, and keeps it in view as you resize it until you pan or zoom |
| Come near a stack | Double-click it, or select it or a part of it and press F |
| Move about when near | Drag the map in the corner |
| Name a stack | Select its foot, and type a name on the bench |

### The right button and the keys

As in Totems, the floor can be worked without the rack. **Right-click open floor** and choose **New Totem…**, and a list opens: the totems on the rack, a sound on every beat, or any block by itself. Type to find one, or write what the totem is to say. It stands on a foot of its own, so it plays at once. It stands on the land at the place you clicked, or beside whatever is there already. **New Part…** does the same with drums, cams, gears and the rest.

![The list for a new totem](img/new-totem.png)

**Right-click a part**, a foot or a belt for all that can be done with it. **Put a Totem on Top…**, **Put a Part on Top…** and **Put a Part Underneath…** build a stack where it stands. **Pick Up** takes the part and what it holds up into your hand without a button held: click where it is to go. On a block of a totem's code, the menu is about that block, and **The Whole Totem** has the rest.

| Key | What it does |
|---|---|
| Tab, Shift+Tab | The next totem, or the one before. A stack with no totem is stopped at once |
| Up, Down | What is above or below: parts, and in a totem the blocks on it, in the order they are read |
| Left, Right | Out to what holds the block or part, or in to the first thing in it |
| Enter | Change the selected block where it stands. On any other part, go to the bench |
| E | Go to the bench. Escape comes back |
| Alt+Up, Alt+Down | Step the selected number. On a part, move it up or down its stack |
| N | A new totem. On a selected totem, a new block; on a selected block, one inside it or after it. On any other part or a foot, a totem on top |
| Shift+N | A totem on top of what is selected |
| P, Shift+P | A part on top of what is selected, or underneath. With nothing selected, a new one |
| X | Pick up what is selected. Then click, or choose a place with the keys and press Enter |
| D | Duplicate |
| Shift+D | Set it down on the floor, with what it holds up. A block is laid there as a totem of its own |
| Backspace | Take away the selected block, or the whole part when no block is selected |
| A | Put the brake on or take it off. Under loose parts, put a foot |
| R | Flip between side on, with the rim rolled out, and front on, as a circle. It does the selected drum, cam or gear, everything on a selected foot, yoke or casting, or the whole floor when nothing is selected |
| G | Stand every foot on level ground |
| B | Change the background between the sky and land and the white gallery |
| I J K L | Move about the floor. With Shift, further |
| = and -, 0, F | Nearer, further, everything, and near what is selected |
| M | The menu |
| Cmd+T | The tempo |
| Shift+Cmd+R | Record, or end the recording |
| Shift+H | Fold the rack of parts away, or bring it back |
| H | Hide the bars, the rack, the bench and the map, or bring them back |

**Blocks.** Click a block of a totem's code to select it, or click the totem's edge for the whole totem. Enter types over a number or a name there on the totem. A name that is changed where it is given changes wherever it is used, on the totems above as well. On a sound or an empty place Enter opens a list, and on a form it adds to it, or goes to the first empty place in it.

![A number being typed over on a totem](img/typing.png)

**Putting a block down with the keys.** After X, the arrows choose a block on any totem, and Tab goes round the places by it: inside, in place of it, after, before, and on the floor beside its totem. Places where it cannot go are left out. The line at the bottom says what Enter will do.

While you carry a part, bars show where it can go, and the line at the bottom says what letting go will do.

### Saving, and what is kept anyway

**Cmd+S** saves. A new piece is offered a place in Documents, or in the folder you last saved in. An example asks for a name of its own, so the original stays as it was, even when it was opened from its file.

Pieces are `.totems` files. The first Totems gives its own the same ending, but they are not the same inside, so neither app opens the other's. Older pieces that end in `.turnings` open as they did.

Every 15 seconds Totems II also keeps a copy of a piece that has changed since it was saved. If it stops short, it offers you that piece the next time it opens. If you close a piece without saving and wish you had not, look in **File, Open Unsaved Work**: the last ten are there. A piece you get back from there is not in a file until you save it. Each window keeps its own, so several can be open at once.

### Recording

Press **Record**, or **Shift+Cmd+R**, to keep what you play as a sound file.

- **While the floor stands still** it waits, and begins with Run, just ahead of the first note.
- **While the floor turns** it begins at once.
- **To end it** press the button again, and the floor goes on turning, or press Stop. The button counts the time.

Each recording is a new WAV file, stereo and 24-bit, in the **Totems II** folder in your Music folder, named after the piece and the moment it began. **Sound, Show Recordings** opens the folder. The sound server writes the file from exactly what it plays, so what you do on the floor meanwhile cannot disturb it. Panic closes the file before it ends the sound. The silent simulation has nothing to record.

### Near and far

A big piece starts far out, where its parts are too small to read. From there:

- **Names** under the feet say which stack is which. A stack goes by what it plays until you give it a name.
- **What sounds is outlined**, its foot lights, and so does the lamp beside its name.
- **Words beside parts** are left out, but for those of the part you select or point at, and what is wrong with a totem. Nearer in they come back. Names and words stay one size however far out you go.

Double-click a stack to come near enough to read it, at the place you clicked. The map in the corner then shows the whole floor, with a white frame round what is in sight. The bench opens along the bottom while something is selected, and closes when you press Escape. Names and words can each be turned off in the View menu.

![Arpeggios in phase from far out, with a name under every stack and the belts in the ground](img/arpeggios-in-phase.png)

### Belts

A belt goes down beside the stack it comes from, along under the land, and up into the foot it turns. Belts from one part share one run in the ground, with a branch up to each foot. A branch grows bright as its stack is heard.

A belted sculpture behaves as if it stood on the part its belt comes from. Its time, pitch, loudness and tone all arrive along the belt. It keeps its own place on the floor, so it still sounds from where it stands.

Try it: open *Clockwork*, drag a foot from the rack to the floor beside it, and stack a drum on it. It turns with the floor. Now select the lift marked 1 : 4 and drag its ring to the new foot. The drum follows the harmony.

Put the brake on a sculpture and everything belted to it stops as well. Belts can run on from one sculpture to the next, but not back round to the start.

### Storeys

Drop a **landing** on a drum and stack more on top. What stands on the landing turns with the foot again: the gears and lifts below it do not reach it. So one stack can hold several lines, each with a time and a tune of its own.

Now slip a **climb** cam in at the bottom. The storeys above it are numbered from 1, starting right on top of the climb, and each landing shows its own number. On the bench, drag the climb's steps to say which storeys sound, and choose between **every storey up to it** and **only that storey**. A storey that is waiting is faint, and keeps its place.

Put what every storey should share, such as the harmony, under the climb. Select a landing and press **Alt+Up** or **Alt+Down** to move its storey.

### Glides

Slip a **glide** cam under an `acid` drum. Give it as many steps as the drum has holes, turning 1 for every 1, and each step belongs to the hole beside it. On the bench, drag a step up to slide down into that note from above, or down to slide up from below; 12 is an octave, 0 is no slide. It adds to the drum's own glide.

### Changing the tone from note to note

Slip a **tone** cam under a drum, and choose on the bench what it moves. Beside each control are the sounds that have it.

| Control | Sounds |
|---|---|
| level, length, tune | all |
| cutoff | `acid`, `pad`, `pulse` |
| resonance, sweep, wave | `acid` |
| width | `pulse` |
| punch | `kick` |

**Length** is how long each note rings, and **tune** is fine tuning, up to a semitone either way.

The yellow line is the drum's own setting. Drag a step up or down from it: +8 is as far as the instrument goes, -8 is as low, and 0 leaves the note as it is. For one step to each hole, give the cam as many steps as the drum has holes, turning 1 for every 1. For a slow change, try 1 for every 8.

Stack as many as you like. Two for the same control add up, and others do not touch each other. If the words say **no drum above has it**, choose another control, or another drum. For glide, use the **glide** cam.

If there is a lift as well, put it right under the drum, above the tone cams. Whatever stands on a lift is what goes up and down.

### Leaving it to chance

- **Which notes sound:** slip a **chance** cam under a drum. On the bench, each step shows how often notes sound while it is at the wire.
- **Which steps a cam takes:** select any cam and change **over and over** to **at random**. The lift under a tune then picks its notes, and the drum above keeps its time.
- **Where the drum is:** slip **dice** under it. It jumps from peg to peg, and an empty hole is a rest.

Chance is the same every time you press Run. For other luck, change the number after **throw**. To turn a run of luck into a pattern, set **again after** to a number of turns, such as 4.

### Drums that listen

Slip a **gate** under a drum. Drag the ring at its right to another drum, on this sculpture or any other. Now the notes above the gate get through only **when** that drum has just sounded, or **unless** it has. On the bench, choose **at the same moment**, or how far back to listen in parts of a turn.

| To get | Set the gate to |
|---|---|
| Hats that keep out of the kick's way | unless, kick, at the same moment |
| An answer just after a call | when, the call, in the last 1 of 4 |
| A voice that fills a silence | unless, the other voice, in the last 1 of 1 |

- Drag the ring to more drums and the gate listens for any of them. Drag it to one again to stop.
- Stack two gates and a note has to get through both.
- Two sculptures can listen to each other, each with a gate. Make one of them **unless**, or each waits for the other and neither starts.
- A gate that hears nothing yet is open.

### Things that happen once

- **Come in later, or stop:** slip **once** under a drum. Set how many turns it waits, and how many it goes for. **Good** means it never stops.
- **Build and end:** select a cam and choose **once, then stays**. Give it a slow turn, such as 1 for every 32. A shine cam opens the filter one time. A climb cam with 0 as its last step ends the piece.

Press Run and it all begins again.

### Other tunings

Select a lift and change **steps to the octave**. With 12 they are semitones. Try 19 or 24, or 5 for wide even steps. Each lift has its own. A drum's own **tune** goes up or down by hundredths of a semitone: set two pads a little apart and they shimmer.

### One drum knocking another

Put a **striker** on a drum, and whatever stands on the striker stops turning by itself. It is knocked round one notch by each peg of the drum below, at the very moment that peg sounds.

Try it: put a drum with an uneven rhythm at the bottom, a striker on it, a lift cam on that and a drum full of pegs on top. Set the striker's knocks a turn to the number of steps in the lift, and give the top drum as many holes. Now the bottom drum decides when, and the cam decides which note. Take a peg out of the bottom drum and the same tune falls differently.

- For a hammer that you do not hear, set the level of the bottom drum to 0.
- A striker does not need to stand right on its drum. It takes the nearest one below it. Select the striker and that drum is ringed with dashes.
- To knock something in another sculpture, belt from the drum to its foot and put a striker there.
- If it says **no drum below**, nothing can knock it, and what stands on it is silent. A landing between them cuts it off too.

### Leaning left and right

Slip a **lean** cam under a drum and its notes spread out across the speakers. On the bench, drag a step left or right: L8 is hard left, R8 is hard right, and 0 is wherever the drum stands. Give the cam as many steps as the drum has holes and each note has its own place. Make it slow, such as 1 for every 8, and the whole line drifts across.

A sculpture that stands to one side starts from there, so a lean of 0 leaves it where it was.

### Totems in a stack

A totem is code, carved on a block. Here it is a part like any other. Drag **beat**, **tune**, **echo** or **bend** from the rack, under TOTEM, onto a stack. Each is a place to start from.

- **Write on it.** Click it and its code is on the bench. Type there. It is carved again the moment it can be read. Until then the totem goes on playing what it had, and the bench says what is missing.
- **Drag its numbers.** On the selected totem, drag any number up or down. A whole number goes by ones, and `0.12` goes by hundredths.
- **Move its blocks.** See below.
- **Read it.** A panel's colour says what its word does, and a list of numbers is ridges that stand out as far as they are large. The ridge being read is lit, the cells under `zmod` count, and the eyes on `play` open when it sounds.

**Its blocks move.** Select a totem and point at a block. It is outlined, with everything in it. Drag it by its word, or drag a number sideways, to another place on that totem, to another totem on any stack, or to the floor. Short white marks show everywhere it can go. A blue line means it will go in there, and a blue box that it will go in place of what is there. The line at the bottom says which.

![A play on its way from one totem to another](img/moving-a-block.png)

- **On top of another block,** the two change places. When that cannot be, the one that was there is laid on the floor beside its sculpture. Nothing that has other blocks in it is thrown away unless you take it to the rack.
- **On the floor,** a block is a loose totem. It does not play there. Drag it back when you want it. You can also stand the loose totem on a stack, as it is.
- **An empty place** is left where something is needed, as a dashed box with a cross. The totem goes on playing what it had until you fill it. Drop a block there, or click it and choose. On the bench, and typed, it is `?`.
- **Alt** drags a copy. **Shift** drags the totem itself, as does its edge. **Escape** puts the block back. The rack throws it away.
- **To choose a new one,** press **N** for the bottom of the totem, double-click a block to change it for another, or right-click it to add beside it, inside it or round it. Type to search the list, or to write what you want. It offers only what fits.

**Its clock is how far it has been turned.** `clock` counts sixteen ticks to the turn, so `(zmod clock 4)` is every beat. Set **ticks a turn** on the bench for another number. So everything under a totem works on it without a word of it changing:

| Put under it | And |
|---|---|
| A gear | It goes faster or slower. **back** makes its clock count down, **swing** swings it |
| A clutch | It stops, and goes on from where it was |
| A striker, on a drum | Each note of the drum is one tick |
| A lift, reach, shine, lean, glide or tone cam | Every note it plays is raised, quietened, brightened, moved or slid |
| A chance cam or a gate | Each of its notes is left to luck, or let through by what another drum does |

**It bends what stands on it.** These four words are a cam, written:

| Write | And everything above is |
|---|---|
| `(lift 7)` | raised by that many semitones |
| `(reach 0.5)` | that loud, from 0 to 1 |
| `(shine 0.8)` | that bright, from 0 to 1 |
| `(lean -0.5)` | that far left or right, from -1 to 1 |

`(lift (cycle (list 0 3 7 12)))`, with 4 ticks a turn, moves the drums above through four notes, one a beat. A totem can play and bend at once.

**It listens.** Write `(heard)` or `(since)` and a ring appears at the totem's right. Drag it to a drum or another totem. `(heard)` is true when that sounded in the tick before, and `(since)` is how many ticks ago it last did. Drag to several, and `(heard 2)` asks after the second. `(below)` is true when the drum or totem right beneath sounds at this moment. A gate's ring can be dragged to a totem too.

**It shares.** `(share ((root 110) (steps (list 1 1.5 2))))` at the top of a totem gives those names to every totem it holds up: up the stack, out along the arms of a yoke, and along a belt. A landing stops them.

**It knocks.** Put a striker on a totem and each note the totem plays knocks the parts above one notch on. This works when what it plays hangs on its clock alone.

**It rewrites.** A totem can change the piece while it plays: itself, other totems, cams and drums. Give a list a name with `let`, and use the name.

| Write | And |
|---|---|
| `(rotate steps 1)` | the list called `steps` goes round by one |
| `(swap low high)` | two named numbers change places, in this totem or, as `(of 1 low)`, in another |
| `(trade steps (of 1))` | the list changes places with the steps of the cam, or the pegs of the drum, that the ring was dragged to first |
| `(trade steps (of 2 line))` | it changes places with the list called `line` in the second thing the ring was dragged to |
| `(handover steps (of 2 line) 16)` | the same, sixteen ticks from now. You see the two lists hop across, with the beats left |
| `(wake 1)`, `(park 1)` | the first thing on the ring sounds, or falls silent. `(wake)` alone is all of them, `(park self)` is this totem |

- These happen at every tick unless you say when: `(when (= (mod clock 16) 15) (rotate steps 1))` is once a turn. **shift** and **wake** on the rack are places to start from.
- To have a part silent until it is woken, tick **asleep** on the bench. It is drawn faint, and still turns and holds up what is on it.
- Your piece is not changed. Press Stop and it is as you made it. To have it stay as it has become, choose **Edit, Keep What It Has Become**, playing or stopped. Undo takes that back.
- **Rewriting** in the toolbar holds everything as it is now. Click again to let it go on.
- You can change anything while it is being rewritten. You start from what you see.
- A dashed outline over a totem is room for a longer list that may come to it. Nothing above moves when it does.

The words are those of Totems: `when if do let lambda call`, `+ - * / pow mod zmod`, `= < > and or not`, `list len at cycle map rand`, `play`, and `clock beat time bpm tpb`. `:amp` is as loud as written, so a totem's notes are quieter than a drum's until you raise it.

### Castings

Drag **casting** from the rack to the foot of a part, or select the part and press **Cmd+K**. That part and everything on it goes into a frame with a letter.

- **Pour another:** Alt-drag the casting by its lettered tab, or select it and press **Pour Another**.
- **Change them all:** change anything inside any one of them. The others are ringed with dashes while you work, to show they are changing too.
- **Make them differ:** put a gear or a cam under one, outside its frame.
- **Set one free:** select it and press **Melt**, or Cmd+K again.

### The bench

Click a part and the bench under the floor shows its rim rolled out larger, with every hole or step still. The one at the wire is lit as it turns. Click a hole to plug a peg in, or drag a peg or a step up and down. The numbers beside it set the number of holes or steps, a drum's pitch and ring, and what a gear does.

A drum has the rest of its instrument there too:

| Instrument | Controls |
|---|---|
| All of them | **level**, how loud the whole drum is; **tune**, in hundredths of a semitone |
| `acid` | **cutoff**, **resonance**, **sweep** (how far the filter opens on each note), **wave** (0 saw, 1 square), **glide** (how many semitones away each note slides in from) |
| `pulse` | **cutoff**, **width** |
| `pad` | **cutoff** |
| `kick` | **punch** |

What you change is written beside the drum. Changing the drum to another sound keeps its level and tuning, and forgets the others. `sine`, `clap`, `hat` and `noise` have nothing more to set.

## The pieces

**File, Open Example** has twenty-nine. After seventeen of turned parts come five that mix them with totems, then the six that come with Totems, and last a longer piece with both kinds of part in every stack.

- **First turn.** One drum, and parts to drop in.
- **Phase.** Two arms play the same twelve notes. The right arm stands on a slip, so it creeps ahead by a note every four turns, sliding all the way. The two drums ride at different heights when they are on different notes. After 48 turns they are together again. Change the slip's numbers to go faster, or take it out to hear them in step.
- **Five against eight.** A lift of five steps turns eight fifths as fast as the drum of eight holes above it, so the tune falls differently every turn. The kick is at the bottom, below the lift, so the lift does not move it. The pad and the hats are out on arms, each with a gear of its own.
- **Clockwork.** A whole piece on one foot at 126 beats a minute. From the bottom: kick; a yoke with clap and swung hats; a shine cam that opens the filter over sixteen turns; a lift that changes the harmony once a turn; a yoke with a pad and a bell; a lift with the riff; and the 303 on top. Everything above the harmony follows it, and the drums below do not. Try changing a step of the harmony, or dragging the 303 down below it.
- **Conductor.** Four sculptures joined by belts. The one at the back has the kick, a lift with the harmony and a swing. The pad on the left is belted to the lift, so it follows the harmony but plays straight. The 303 on the right is belted to the swing above it, so it does both. The last is belted to the 303's own lift, and plays a fifth above its tune at half the speed. Change one step of the conductor's lift and all of them move. Put its brake on and all of them stop.

- **Catch and release.** The kick at the bottom never stops. The clutch above it is in for three turns and out for the fourth, so the clap, the hats and the bass all freeze for a turn and then go on from where they were. The hats have a second clutch of their own. Click a step of either clutch on the bench to put it in or out.

- **Round.** One tune, cast three times. The middle one plays it plain, the left one a turn late and an octave down, the right one two turns late and an octave up. Change a step of the tune in any of them and all three sing it.

- **Storeys.** A song read from the ground up. The kick and the harmony are under the climb, so every storey has them. Above it are the 303, swung hats, a clap and pad, and a bell in threes. The climb lets in one more every two turns, holds all four, then takes them away. Select a landing and press Alt+Down to change the order they come in.

- **Slides.** A 303 over a kick, a clap and hats, with a glide cam under it. Some notes drop in from an octave up, some rise from a fourth below, and the rest come straight. The cam goes round three times for every two of the tune, so the slides keep landing on different notes. Set it to 1 for every 1 to pin each slide to its note.

- **Wheels.** Kick, bell and 303 as circles turning, with the 303 riding on the edge of a round lift. The hats are left rolled out, to compare.

- **Sway.** One stack in the middle that fills the whole width. The hats jump from side to side, the arpeggio drifts across and back over eight turns, and the kick, below both lean cams, stays in the middle.

- **Knock on.** The hats have a rhythm and each one knocks the tune to its next note, six knocks against seven notes. Every third note of the tune knocks a bell. The kick is belted to the pads, and every fourth kick changes their chord.

- **Squelch.** One bass line whose filter keeps changing. Five steps of resonance go round against sixteen holes, and the sweep opens and closes over eight turns. On the arms, a pulse turns from hollow to nasal and back, and a pad slowly brightens.

- **Loose change.** The kick is steady and the rest is luck. The bass picks its notes, but the same picks come round every four turns, so they turn into a riff. The hats drop out by chance, and the bells are thrown by dice. Set the bass lift's **again after** to never, and it stops repeating.

- **Question and answer.** The pulse on the left sings when the sine on the right has been quiet for half a turn. The sine answers only when it has just been sung to. In the middle, the hats leave room for the kick.

- **There and gone.** A piece that ends. The climb goes round once in 32 turns, lets the voices in and takes them all away. The filter opens once on the way, and one crash comes at the sixteenth turn. Stop and Run to hear it again.

- **Nineteen.** Nineteen equal steps to the octave. The pads change chord every two turns, the tune's notes are long and short by turns, and its pegs are of many lengths. One pad is a little sharp of the other.

- **Carved and turned.** The tune on the left is a totem. It stands on a lift cam, which moves it from turn to turn, and it rides the cam as a drum would. On the right a totem does a cam's work in one line for the acid drum on it, and another claps half a beat after each kick it hears.

- **Knock code.** The totem at the bottom works out a rhythm of three in every eight. Each note it plays knocks the striker, which steps the cam and the bell above to the next note. The hats above the landing are free of that. The totem on the right hears the bell and answers a tick later, at a pitch left to chance.

- **One root.** The totem at the bottom plays nothing. It names a root, which changes every turn, and a set of steps. Two totems on the arms of the yoke play by those names, one of them slowed by a gear. A belt takes the names to the pad across the floor.
- **Spare steps.** The totem holds a second set of steps for the lift cam. Every two turns the cam and the totem trade. While a set waits on the totem it is turned round by one each turn, so it comes back changed.
- **Changing hands.** The totem at the right plays nothing. It hands the bass line and the tune over to each other, called four beats ahead, turns the hat's pegs round, and wakes the clap for the end of every eight turns.

These six are the pieces from Totems, totem for totem, with the same code:

- **First gesture**, **Computed controls** and **Rotating list.** The three small ones to learn from, with their spare blocks lying at the right to be dragged in.
- **Acid.** Ten totems at 130 beats a minute, with a build, a drop, and lists handed over between the totem at the left and the bass.
- **Electropop.** A song for twelve totems, 72 turns long before it comes round.
- **Arpeggios in phase.** Two totems play one figure and drift apart.

They play the notes that they play in Totems, but for what `rand` throws, which each program throws for itself. A place on the floor is a place between the speakers here, so each stack off the middle stands on a lean cam that leans it back: take one out, or change its step, and that voice moves to the side it stands on. The belts carry the names that the first totem shares, and its clock.

The last one was written for both kinds of part together:

- **Small hours.** A slow, sad song over a fast break, at 86 beats a minute, and sixteen turns long before it comes round. Every drum, cam and gear in it is seen front on, as a circle.
  - *Chords.* The totem at the bottom names the chord, which changes every two turns, and lifts everything on it. The bass and two pads above it are drums. The two upper notes of each chord are written, on the totem above the yoke, and so is the broken chord on the top one, which comes in for the second eight turns.
  - *Tune.* A lift cam and two drums. The totem on top answers each note it hears a little later, at whatever note the cam has come to by then.
  - *Beat.* A fast break against a slow song: the kick and the snare have sixty-four holes each and go round once in two turns. The small totem on the snare gives the backbeats a body. The tall totem cuts the break up. It plays bursts of snare by its list called `cut`, where 4 is slow, 1 is a buzz and 0 is none, and it turns that list round every turn. Its ring is on the kick, which it turns round by a bar every two turns. The hats are eleven steps long. Each one knocks the striker above, which moves a cam of seven notes and a drum of five holes one on, so the high notes never fall the same way twice. The beat is silent for the first two turns of every sixteen.
  - *Answer.* It plays nothing. It holds the second half of the tune and hands it over to the cam every four turns, called a turn ahead, and it turns the hats and the seven notes round.

  Try changing a step of the tune's cam, or a number in the list on the totem at the right, or a number in `cut` on the tall totem of the beat. Take the reach cam out of the beat and it never stops.

![Small hours, with the second half of the tune on its way to the cam](img/small-hours.png)

![Acid, brought over from Totems](img/acid.png)

![Changing hands, with a handover on its way](img/changing-hands.png)

![Carved and turned, with the tune selected](img/carved-and-turned.png)

![Knock code, with the striker selected](img/knock-code.png)

![One root, with the totem that shares selected](img/one-root.png)

![Question and answer, with the left gate selected](img/question-and-answer.png)

![Loose change, with the chance cam selected](img/loose-change.png)

![Squelch, with the resonance cam selected](img/squelch.png)

![Knock on, with the tune's striker selected](img/knock-on.png)

![Sway, with the hats' lean cam selected](img/sway.png)

![Slides, with the glide cam selected](img/slides.png)

![Storeys, with the climb selected](img/storeys.png)

![Round, with the middle casting selected](img/round.png)

![Conductor, with the harmony selected](img/conductor.png)

## When something is wrong

| You see | Do this |
|---|---|
| `○ Simulation, silent` | Click it to use sound. If SuperCollider is not installed, install it |
| `▲ Sound fault` | Click it to read why, then Retry. **Sound, Server Log…** has the detail |
| Ready but silent | Check that the foot shows a triangle, that the drum has pegs, that no reach or chance cam below it is at 0, and that no gate below it is shut or once gear finished |
| A sculpture will not turn, though its foot shows a triangle | It is belted to one that is braked, or that has been stopped the same way |
| A belt will not go to a foot | That sculpture already drives this one, directly or through others |
| Red words beside a totem | That is what is wrong with its code. The same words are on the bench. `Nothing below shares` a name means no totem under it gives that name |
| `There is an empty place` beside a totem | It has a dashed box with nothing in it. It plays what it had before. Drop a block there, click it to choose one, or undo |
| A totem is a blank block, struck through | Its code cannot be read. Click it and finish it on the bench |
| A part will not go where you want | Bars show the places that can take it. A part cannot go inside what it is holding up |
