# Playing Turnings

A turning is a stack of parts on a foot. The foot turns once every four beats, and each part is moved by whatever holds it up.

![The first piece, with a gear on its way under the drum](img/first-turn.png)

## The first minute

1. Open Turnings. One drum stands on a foot, and three spare parts lie on the floor. The top bar shows `● scsynth 48 kHz` once sound is ready; it starts with the first Run.
2. Press **Space**. The drum turns, and each of its four pegs plucks the wire down its middle as it slides past.
3. Drag the small gear marked 3 : 2 from the floor and let go when the blue bar appears under the drum. The drum now goes round three times for every two of the foot: six notes a turn. Nothing started again.
4. Drag the cam with the red steps in above the gear. The drum rides up and down on its steps, and the notes go with it. Dashes mark how low and how high it goes; anything stacked above it sits still on the top line.
5. Undo with **Cmd+Z** (Ctrl+Z elsewhere), twice. Press **Space** to stop.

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
| A block with a step, on a ground line | The **foot**. It is made of whatever its first drum is, or marble if it has none. The triangle on it means it turns; an open square means the brake is on |

The colours are the ones Totems uses for the same jobs. Teal is rhythm: gears. Green lets things through or does not: clutches, climbs and gates. Pink is chance: chance cams, dice, and the edge of any cam that picks its steps. Navy is a list, read out step by step: the other cams. On a cam, red steps are whole numbers, which here are steps of pitch, and light blue steps are decimals. Yellow is a control of an instrument: tone cams. Orange is structure: yokes, landings and castings. Purple is a name, and olive is what one thing has from another: belts, and strikers.

### Round parts

Select a drum, a cam or a gear and tick **round** on the bench, or press **Cmd+R**, and it is drawn as a circle that turns facing you. Select a foot first to do its whole sculpture, or a yoke or a casting to do everything in it. It plays the same notes either way.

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
| Take a part away | Drag it back to the rack, or select it and press Backspace |
| Plug a peg in | Click an empty hole |
| Change a peg | Click it: longer, then shorter, then out. For any of twelve lengths, drag it on the bench |
| Have a gate hear a drum, or stop | Select the gate and drag the ring at its right to the drum |
| Make a drum lower or higher | Select it and drag the handle on its right edge |
| Make a drum ring longer | Select it and drag the handle at its top left |
| Draw a part round, or rolled out again | Tick **round** on the bench, or Cmd+R |
| Put the brake on | Click the mark on the foot, or Cmd+B |
| Move a sculpture | Drag its foot |
| Belt one sculpture to another | Select a part or a foot, then drag the ring at its left to the other sculpture |
| Move a belt | Drag the belt, where it crosses open floor, to another foot |
| Take a belt off | Drag it to open floor, or select the foot it turns and press **Take Belt Off** |
| Select the part above or below | Up and Down arrows |
| Move a part, or a whole storey by its landing, up or down | Alt with the up and down arrows |
| Pan and zoom | Drag the floor, scroll with two fingers, pinch. A mouse wheel zooms |
| Fit everything | Cmd+0 |

While you carry a part, bars show where it can go, and the line at the bottom says what letting go will do.

### Belts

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

**File, Open Example** has seventeen.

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
| A part will not go where you want | Bars show the places that can take it. A part cannot go inside what it is holding up |
