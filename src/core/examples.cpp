#include "core/examples.h"
#include "core/ported.h"

namespace turnings {

Part drum(const QString &sound, const QString &pegs, int pitch, double ring) {
    Part p = makeDrum(sound, int(pegs.size()));
    for (int i = 0; i < pegs.size(); ++i) p.pegs[i] = quint8(pegs[i].digitValue() * kShort);
    p.pitch = pitch;
    if (ring > 0) p.ring = ring;
    tidy(p);
    return p;
}

Part cam(CamKind k, QList<int> steps, int a, int b) {
    Part p = makeCam(k, std::move(steps));
    p.a = a;
    p.b = b;
    tidy(p);
    return p;
}

Part gear(GearKind k, int a, int b, int c) {
    Part p = makeGear(k);
    p.a = a;
    p.b = b;
    p.c = c;
    tidy(p);
    return p;
}

Part clutch(QList<int> steps, int a, int b) {
    Part p = makeGear(GearKind::Clutch);
    p.steps = std::move(steps);
    p.a = a;
    p.b = b;
    tidy(p);
    return p;
}

Part climb(QList<int> steps, int a, int b, bool only) {
    Part p = cam(CamKind::Climb, std::move(steps), a, b);
    p.c = only ? 2 : 1;
    return p;
}

Part tone(const QString &control, QList<int> steps, int a, int b) {
    Part p = cam(CamKind::Tone, std::move(steps), a, b);
    p.control = control;
    return p;
}

Part once(Part cam) { cam.way = Way::Once; return cam; }

Part random(Part cam, int seed, int again) {
    cam.way = Way::Random;
    cam.seed = seed;
    cam.again = again;
    tidy(cam);
    return cam;
}

Part gate(bool unless, int a, int b, QList<PartId> hears) {
    Part p = makeGate();
    p.unless = unless;
    p.a = a;
    p.b = b;
    p.hears = std::move(hears);
    return p;
}

Part faced(Part p) {
    p.round = true;
    tidy(p);
    return p;
}

Part toned(Part p, QMap<QString, double> tone) {
    p.tone = std::move(tone);
    tidy(p);
    return p;
}

Part yoke(Stack left, Stack right) {
    Part p = makeYoke();
    p.left = std::move(left);
    p.right = std::move(right);
    return p;
}

Part carved(const QString &code, int ticks) { return makeTotem(code, ticks); }

Part casting(int mould, Stack inside) { return makeCast(mould, std::move(inside)); }

PartId add(Document &d, double x, Stack s, bool foot) {
    d.renumber(s);
    return d.stand(std::move(s), x, 0, foot);
}

// One drum, four pegs. The pieces lying beside it are there to be dropped in while it turns.
static Document firstTurn() {
    Document d;
    d.bpm = 110;
    add(d, -150, {drum(QStringLiteral("pulse"), QStringLiteral("2000200020002000"), 0, 0.14)});
    add(d, 20, {gear(GearKind::Ratio, 3, 2)}, false);
    add(d, 110, {cam(CamKind::Lift, {0, 3, 7, 12})}, false);
    add(d, 215, {drum(QStringLiteral("hat"), QStringLiteral("0020002000200020"))}, false);
    return d;
}

// Two arms with the same twelve notes. The right one stands on a slip, so it creeps ahead: a note every four turns.
static Document phase() {
    Document d;
    d.bpm = 96;
    const QList<int> tune = {-5, -3, 2, 4, 5, -3, -5, 4, 2, -3, 5, 4};
    const auto player = [&] { return Stack{cam(CamKind::Lift, tune), drum(QStringLiteral("sine"), QStringLiteral("222222222222"), 0, 0.2)}; };
    Stack right = player();
    right.insert(right.begin(), gear(GearKind::Slip, 1, 12, 4));
    add(d, 0, {yoke(player(), std::move(right))});
    return d;
}

// Five notes against eight holes: the cam turns eight fifths as fast as the drum above it, so the tune never falls the same way twice running.
static Document fiveAgainstEight() {
    Document d;
    d.bpm = 104;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("2000000020000000")),
        yoke({gear(GearKind::Ratio, 1, 2), drum(QStringLiteral("pad"), QStringLiteral("2000"), -12, 2.4)},
             {gear(GearKind::Swing, 60, 4), drum(QStringLiteral("hat"), QStringLiteral("10201020"))}),
        cam(CamKind::Lift, {0, 3, 7, 10, 14}, 8, 5),
        drum(QStringLiteral("pulse"), QStringLiteral("22122122"), 0, 0.16),
    });
    return d;
}

// A whole piece on one foot. The drums sit below the harmony, so it does not move them; everything above it follows.
static Document clockwork() {
    Document d;
    d.bpm = 126;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000200030002000")),
        yoke({drum(QStringLiteral("clap"), QStringLiteral("0000200000002000"))},
             {gear(GearKind::Swing, 57, 8), drum(QStringLiteral("hat"), QStringLiteral("1021102110211023"))}),
        cam(CamKind::Shine, {2, 3, 4, 5, 6, 7, 8, 5}, 1, 16),         // the filter opens over sixteen turns
        cam(CamKind::Lift, {0, 0, 3, -2}, 1, 4),                      // the harmony: one step a turn
        yoke({drum(QStringLiteral("pad"), QStringLiteral("2000000000000000"), 0, 2.6)},
             {gear(GearKind::Ratio, 3, 4), drum(QStringLiteral("sine"), QStringLiteral("20010010"), 19, 0.35)}),
        cam(CamKind::Lift, {0, 0, 12, 0, 0, 10, 0, 12, 0, 0, 7, 0, 10, 0, 12, 15}),   // the riff rides on the harmony
        drum(QStringLiteral("acid"), QStringLiteral("3012201230122013")),
    });
    return d;
}

// One small sculpture turns three others. Its lift is the harmony of them all, and its brake stops them all.
static Document conductor() {
    Document d;
    d.bpm = 112;
    const PartId lead = add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000002020000200")),
        cam(CamKind::Lift, {0, -4, 3, -2}, 1, 4),                     // the harmony: one step a turn
        gear(GearKind::Swing, 58, 8),
        drum(QStringLiteral("hat"), QStringLiteral("0010201000102011")),
    });
    const PartId harmony = d.sculpture(lead)->stack[1].id, swing = d.sculpture(lead)->stack[2].id;
    const PartId slow = add(d, -300, {
        drum(QStringLiteral("pad"), QStringLiteral("2000000020000000"), 0, 2.2),
        gear(GearKind::Ratio, 3, 2),
        drum(QStringLiteral("sine"), QStringLiteral("20010010"), 12, 0.4),
    });
    const PartId riff = add(d, 290, {
        cam(CamKind::Shine, {2, 3, 4, 6, 7, 5, 4, 3}, 1, 8),
        cam(CamKind::Lift, {0, 0, 12, 0, 7, 0, 10, 12}),
        drum(QStringLiteral("acid"), QStringLiteral("3012201220120013")),
    });
    // The last is belted to the riff, not to the conductor, so it follows the riff's own tune as well, a fifth above and half as fast.
    const PartId echo = add(d, 560, {
        cam(CamKind::Reach, {0, 2, 4, 2}, 1, 8),
        gear(GearKind::Ratio, 1, 2),
        drum(QStringLiteral("pulse"), QStringLiteral("2010020100200100"), 19, 0.12),
    });
    d.belt(harmony, slow);
    d.belt(swing, riff);
    d.belt(d.sculpture(riff)->stack[1].id, echo);
    return d;
}

// The kick never stops. Above it a clutch lets go for the last turn of every four: the bass and the hats hold where they are,
// and go on from there. A second clutch on the right arm drops the hats out for half of every turn they do get.
static Document catchAndRelease() {
    Document d;
    d.bpm = 118;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000200030002000")),
        clutch({1, 1, 1, 0}, 1, 4),
        yoke({drum(QStringLiteral("clap"), QStringLiteral("0000200000002000"))},
             {clutch({1, 0}, 1, 1), drum(QStringLiteral("hat"), QStringLiteral("2121212121212121"))}),
        cam(CamKind::Lift, {0, 0, 3, 5, 0, 7, 5, 3}),
        drum(QStringLiteral("acid"), QStringLiteral("3020102030201020"), -12, 0.18),
    });
    return d;
}

// A round. One tune, cast three times: as it is, a turn late and lower, two turns late and higher. Change one and all three change.
static Document roundSong() {
    Document d;
    d.bpm = 100;
    const auto tune = [] {
        return casting(1, {cam(CamKind::Lift, {0, 3, 5, 7, 7, 5, 3, 5, 10, 7, 5, 3, 0, -2, 0, 0}, 1, 4),
                           drum(QStringLiteral("pulse"), QStringLiteral("3000100020001020"), 0, 0.3)});
    };
    add(d, -260, {gear(GearKind::Turn, -1, 1), cam(CamKind::Lift, {-12}), tune()});
    add(d, 0, {drum(QStringLiteral("kick"), QStringLiteral("2000000020000000")), tune()});
    add(d, 260, {gear(GearKind::Turn, -2, 1), cam(CamKind::Lift, {12}), tune()});
    return d;
}

// A song read from the ground up. The kick and the harmony are under the climb, so they are always there and every storey has them.
// The climb lets in one storey more every two turns, then takes them away. Nothing on one storey touches the next:
// the bass line's own lift stops at the landing over it.
static Document storeys() {
    Document d;
    d.bpm = 122;
    add(d, 0, {
        toned(drum(QStringLiteral("kick"), QStringLiteral("3000200030002000")), {{QStringLiteral("punch"), 0.8}}),
        cam(CamKind::Lift, {0, 0, 3, -2}, 1, 4),
        climb({1, 2, 3, 4, 4, 3, 2, 1}, 1, 16),
        cam(CamKind::Lift, {0, 0, 12, 0, 0, 7, 0, 10}, 1, 1),
        toned(drum(QStringLiteral("acid"), QStringLiteral("3012201230122013"), 0, 0.2),
              {{QStringLiteral("res"), 0.9}, {QStringLiteral("env"), 4}, {QStringLiteral("glide"), -5}}),
        makeLanding(),
        gear(GearKind::Swing, 58, 8),
        drum(QStringLiteral("hat"), QStringLiteral("1021102110211023")),
        makeLanding(),
        yoke({drum(QStringLiteral("clap"), QStringLiteral("0000200000002000"))},
             {toned(drum(QStringLiteral("pad"), QStringLiteral("2000000000000000"), 0, 2.4), {{QStringLiteral("cutoff"), 800}})}),
        makeLanding(),
        gear(GearKind::Ratio, 3, 2),
        cam(CamKind::Lift, {0, 7, 12, 15, 12, 7}),
        toned(drum(QStringLiteral("pulse"), QStringLiteral("202020"), 12, 0.25), {{QStringLiteral("width"), 0.2}}),
    });
    return d;
}

// Two bars of a 303 whose notes slide in each its own way: from an octave up, from a fourth below, or not at all.
// The glide cam goes round three times for every two of the tune, so the slides keep falling on different notes.
static Document slides() {
    Document d;
    d.bpm = 124;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000200030002000")),
        yoke({drum(QStringLiteral("clap"), QStringLiteral("0000200000002000"))},
             {gear(GearKind::Swing, 56, 8), drum(QStringLiteral("hat"), QStringLiteral("0020102000201021"))}),
        cam(CamKind::Lift, {0, 0, 12, 0, 3, 0, 0, 10, 0, 0, 7, 0, 5, 3, 0, 12}),
        cam(CamKind::Glide, {0, 0, 12, 0, 0, -5, 0, 0}, 3, 2),
        toned(drum(QStringLiteral("acid"), QStringLiteral("3022201230222013"), 0, 0.22), {{QStringLiteral("res"), 0.85}}),
    });
    return d;
}

// The same kind of machine seen as wheels: every part that goes round is drawn as a circle, turning. The bass rides up and down
// on the edge of a real cam as it turns. The hats are left rolled out, to compare.
static Document wheels() {
    Document d;
    d.bpm = 116;
    add(d, 0, {
        faced(drum(QStringLiteral("kick"), QStringLiteral("3000200030002000"))),
        yoke({faced(gear(GearKind::Ratio, 3, 2)), faced(drum(QStringLiteral("sine"), QStringLiteral("20010010"), 12, 0.4))},
             {gear(GearKind::Swing, 57, 8), drum(QStringLiteral("hat"), QStringLiteral("1021102110211023"))}),
        faced(cam(CamKind::Lift, {0, 0, 12, 0, 3, 7, 0, 10})),
        faced(drum(QStringLiteral("acid"), QStringLiteral("3012201230122013"))),
    });
    return d;
}

// One stack in the middle of the floor that fills the whole width. The hats go from side to side, each note its own way; the arpeggio
// drifts slowly across and back, on a cam that takes eight turns to go round. The kick is below both, so it stays in the middle.
static Document sway() {
    Document d;
    d.bpm = 112;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000002030000200")),
        cam(CamKind::Lean, {-7, 5, -3, 7}, 2, 1),
        drum(QStringLiteral("hat"), QStringLiteral("0120012001200122")),
        makeLanding(),
        cam(CamKind::Lean, {-8, -7, -4, 0, 4, 7, 8, 7, 4, 0, -4, -7}, 1, 8),
        cam(CamKind::Lift, {0, 3, 7, 10, 12, 10, 7, 3}),
        drum(QStringLiteral("pulse"), QStringLiteral("21212121"), 0, 0.3),
    });
    return d;
}

// Notes that set off other notes. The hats have the rhythm and no tune: each one knocks the tune on to its next note, and six
// knocks against seven notes means that it never falls the same way twice until seven turns are up. Every third note of the
// tune knocks a bell. The kick is belted to the pads, and every fourth kick moves their chord on.
static Document knockOn() {
    Document d;
    d.bpm = 108;
    const PartId trunk = add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000200030002000")),
        drum(QStringLiteral("hat"), QStringLiteral("2010010200100100")),
        gear(GearKind::Strike, 7),
        cam(CamKind::Lift, {0, 3, 7, 5, 10, 12, 7}),
        drum(QStringLiteral("pulse"), QStringLiteral("3122122"), 0, 0.25),
        gear(GearKind::Strike, 3),
        drum(QStringLiteral("sine"), QStringLiteral("200"), 12, 0.8),
    });
    const PartId pads = add(d, 260, {
        gear(GearKind::Strike, 16),
        cam(CamKind::Lift, {0, -4, 3, -2}),
        drum(QStringLiteral("pad"), QStringLiteral("2000200020002000"), 0, 2.4),
    });
    d.belt(d.sculpture(trunk)->stack[0].id, pads);
    return d;
}

// One bass line whose filter is never the same twice running. Its resonance changes from note to note, five steps against sixteen
// holes, and the sweep opens slowly over eight turns. Out on the arms, a pulse goes from hollow to nasal and back, and a pad
// slowly brightens.
static Document squelch() {
    Document d;
    d.bpm = 126;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000300030003000")),
        yoke({tone(QStringLiteral("width"), {0, 3, 5, 7, 5, 3, 0, -3}, 1, 4), cam(CamKind::Lift, {0, 3, 7, 12, 10, 7}), drum(QStringLiteral("pulse"), QStringLiteral("0201020102010201"), 0, 0.12)},
             {tone(QStringLiteral("cutoff"), {-4, -2, 0, 3}, 1, 8), drum(QStringLiteral("pad"), QStringLiteral("2000"), 0, 2.2)}),
        tone(QStringLiteral("env"), {-6, -4, -1, 2, 4, 6, 3, -2}, 1, 8),
        tone(QStringLiteral("res"), {-6, 0, 7, -3, 5}, 16, 5),
        cam(CamKind::Lift, {0, 0, 12, 0, 3, 0, 10, 0}),
        drum(QStringLiteral("acid"), QStringLiteral("3021201230210213"), 0, 0.2),
    });
    return d;
}

// The same machine, never the same bar. The bass picks its notes, but the same picks come round again after four turns, so they
// become a riff. The hats fall out by chance, more often towards the end of each turn. The bells are thrown by dice.
static Document looseChange() {
    Document d;
    d.bpm = 118;
    Part thin = cam(CamKind::Chance, {8, 5, 6, 3}), dice = gear(GearKind::Dice, 8, 6);
    dice.seed = 3;
    add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000300030003000")),
        yoke({thin, gear(GearKind::Swing, 58, 8), drum(QStringLiteral("hat"), QStringLiteral("2131213121312131"))},
             {dice, cam(CamKind::Lift, {0, 3, 7, 10, 12, 15, 19, 22}), toned(drum(QStringLiteral("sine"), QStringLiteral("20202002"), 12, 0.6), {{QStringLiteral("level"), 0.8}})}),
        random(cam(CamKind::Reach, {4, 3, 2, 4}), 5, 4),
        random(cam(CamKind::Lift, {0, 0, 3, 5, 7, 10, 12, -2}), 4, 4),
        drum(QStringLiteral("acid"), QStringLiteral("2022202220222022"), 0, 0.18),
    });
    return d;
}

// Two who listen. The pulse sings when the sine has been quiet for half a turn, and the sine answers for as long as the pulse has
// just sung, so neither talks over the other. The hats keep out of the way of the kick, as a drummer's hands do.
static Document questionAndAnswer() {
    Document d;
    d.bpm = 104;
    const PartId ask = add(d, -260, {
        gate(true, 1, 2),
        cam(CamKind::Lift, {0, 3, 5, 7, 10}, 1, 3),
        drum(QStringLiteral("pulse"), QStringLiteral("2200220022002200"), 0, 0.22),
    });
    const PartId beat = add(d, 0, {
        drum(QStringLiteral("kick"), QStringLiteral("3000002030000000")),
        gate(true, 0, 1),
        drum(QStringLiteral("hat"), QStringLiteral("1010101010101010")),
    });
    const PartId answer = add(d, 260, {
        gate(false, 3, 8),
        gear(GearKind::Turn, -1, 8),
        cam(CamKind::Lift, {12, 10, 7, 5, 3, 7, 0}, 3, 4),
        drum(QStringLiteral("sine"), QStringLiteral("2020202020202020"), 0, 0.4),
    });
    const auto part = [&](PartId s, int i) { return d.sculpture(s)->stack[size_t(i)].id; };
    d.hear(part(ask, 0), part(answer, 3));
    d.hear(part(answer, 0), part(ask, 2));
    d.hear(part(beat, 1), part(beat, 0));
    return d;
}

// A piece with a beginning and an end. The climb goes round once in 32 turns: it lets the voices in, and then takes them all away
// and stays there. The filter opens once on the way, and there is one crash, at the sixteenth turn, that never comes again.
static Document thereAndGone() {
    Document d;
    d.bpm = 124;
    Part rise = once(climb({1, 2, 3, 3, 3, 2, 1, 0}, 1, 32));
    add(d, 0, {
        cam(CamKind::Lift, {0, 0, -4, 3}, 1, 8),
        rise,
        drum(QStringLiteral("pad"), QStringLiteral("2000000000000000"), 0, 2.2),
        makeLanding(),
        once(cam(CamKind::Shine, {1, 2, 3, 4, 5, 6, 7, 8}, 1, 20)),
        cam(CamKind::Lift, {0, 0, 12, 0, 7, 0, 10, 0}),
        drum(QStringLiteral("acid"), QStringLiteral("3012201230122013"), 0, 0.18),
        makeLanding(),
        drum(QStringLiteral("kick"), QStringLiteral("3000300030003000")),
        gear(GearKind::Swing, 57, 8),
        drum(QStringLiteral("hat"), QStringLiteral("0020002000200021")),
    });
    add(d, 250, {gear(GearKind::Once, 16, 1), toned(drum(QStringLiteral("noise"), QStringLiteral("3000000000000000"), 0, 2.5), {{QStringLiteral("level"), 0.7}})});
    return d;
}

// Nineteen equal steps to the octave, where the thirds are sweeter than a piano's. The chords move by steps that no piano has.
// The melody's notes are short and long by turns, and two pads a little out of tune with each other beat slowly.
static Document nineteen() {
    Document d;
    d.bpm = 92;
    const auto lift19 = [](QList<int> steps, int a = 1, int b = 1) { Part p = makeCam(CamKind::Lift, {0}); p.octave = 19; p.steps = std::move(steps); p.a = a; p.b = b; tidy(p); return p; };
    const auto pad = [](double cents) { return toned(drum(QStringLiteral("pad"), QStringLiteral("20000000"), -12, 2.6), cents ? QMap<QString, double>{{QStringLiteral("tune"), cents}, {QStringLiteral("level"), 1.5}} : QMap<QString, double>{{QStringLiteral("level"), 1.5}}); };
    Part tune = drum(QStringLiteral("sine"), QStringLiteral("20120112"), 0, 0.3);
    tune.pegs = {12, 0, 5, 9, 0, 3, 6, 10};
    add(d, 0, {
        lift19({0, 5, -3, 2}, 1, 8),
        yoke({pad(0)}, {lift19({6}), pad(14)}),
        lift19({11}),
        toned(drum(QStringLiteral("pad"), QStringLiteral("00002000"), 0, 1.8), {{QStringLiteral("level"), 1.2}}),
        lift19({0, 6, 11, 16, 19, 16, 13}, 8, 7),
        tone(QStringLiteral("dur"), {-3, 2, -4, 3, 0}, 8, 5),
        toned(tune, {{QStringLiteral("level"), 1.5}}),
    });
    return d;
}

// Both kinds of part in one stack. The tune is written, as a totem; the cam under it moves it from turn to turn, and it rides
// the lift as a drum would. Across the floor a totem does a cam's work, by a line of code, for the acid drum that stands on it,
// and another claps half a beat after each kick it hears.
static Document carvedAndTurned() {
    Document d;
    d.bpm = 108;
    const PartId left = add(d, -150, {
        drum(QStringLiteral("kick"), QStringLiteral("3000200030002000")),
        cam(CamKind::Lift, {0, 0, 5, 3}, 1, 4),
        carved(QStringLiteral("(when (zmod clock 2)\n  (play pulse :amp 0.1 :dur 0.14\n    :freq (at (list 220 262 330 392 330 262) (/ clock 2))))")),
        drum(QStringLiteral("hat"), QStringLiteral("0010001000100011")),
    });
    const PartId right = add(d, 150, {
        carved(QStringLiteral("(lift (cycle (list 0 0 7 5)))"), 1),
        drum(QStringLiteral("acid"), QStringLiteral("2002002020020020"), -12, 0.16),
        carved(QStringLiteral("(when (= (since) 2)\n  (play clap :amp 0.22))")),
    });
    d.hear(d.sculpture(right)->stack[2].id, d.sculpture(left)->stack[0].id);
    return d;
}

// A rhythm that is worked out, three in every eight, knocks a striker: each note the totem plays moves the cam and the drum above
// it one notch on. So code says when, and the cam says which note. The hats above the landing are free of all that.
static Document knockCode() {
    Document d;
    d.bpm = 116;
    const PartId s = add(d, -110, {
        carved(QStringLiteral("(when (< (mod (* clock 3) 8) 3)\n  (play kick :amp 0.7))"), 8),
        gear(GearKind::Strike, 8),
        cam(CamKind::Lift, {0, 12, 7, 5, 10, 3, 7, -2}),
        drum(QStringLiteral("sine"), QStringLiteral("22222222"), 0, 0.3),
        makeLanding(),
        drum(QStringLiteral("hat"), QStringLiteral("1010101010101010")),
    });
    const PartId echo = add(d, 150, {
        gear(GearKind::Ratio, 2, 1),
        carved(QStringLiteral("(when (heard)\n  (play pulse :amp 0.05 :dur 0.06\n    :freq (rand 660 1320)))")),
    });
    d.hear(d.sculpture(echo)->stack[1].id, d.sculpture(s)->stack[3].id);
    return d;
}

// One totem at the bottom names a root and a set of steps, and everything it holds up plays by them: two totems out on the arms
// of a yoke, one of them slowed by a gear, and a third on another sculpture, which a belt brings the names to with the turning.
static Document oneRoot() {
    Document d;
    d.bpm = 100;
    const PartId lead = add(d, -170, {
        carved(QStringLiteral("(share ((root (cycle (list 110 110 147 98)))\n        (steps (list 1 1.5 2 1.5 1.25 2 3 2))))"), 1),
        yoke({carved(QStringLiteral("(when (zmod clock 2)\n  (play sine :amp 0.14 :dur 0.2\n    :freq (* root 2 (at steps (/ clock 2)))))"))},
             {gear(GearKind::Ratio, 3, 4), carved(QStringLiteral("(when (zmod clock 4)\n  (play pulse :amp 0.07 :dur 0.3 :cutoff 1400\n    :freq (* root 4 (at steps (/ clock 4)))))"))}),
    });
    const PartId bass = add(d, 190, {
        drum(QStringLiteral("kick"), QStringLiteral("2000002020000000")),
        carved(QStringLiteral("(when (zmod clock 16)\n  (play pad :amp 0.2 :dur 2 :freq root))")),
        drum(QStringLiteral("hat"), QStringLiteral("0010001000100010")),
    });
    d.belt(d.sculpture(lead)->stack[0].id, bass);
    return d;
}

// A cam and a totem that makes no sound pass a set of steps between them. While one is played on the cam, the other waits on the totem, where it
// is turned round by one each turn, so it is never quite the same when it comes back.
static Document spareSteps() {
    Document d;
    d.bpm = 104;
    const PartId s = add(d, -120, {
        cam(CamKind::Lift, {0, 7, 5, 3, 0, 7, 10, 5}),
        drum(QStringLiteral("sine"), QStringLiteral("2020220220202202"), 0, 0.35),
        makeLanding(),
        drum(QStringLiteral("kick"), QStringLiteral("2000200020002000")),
        drum(QStringLiteral("hat"), QStringLiteral("0010001000100011")),
    });
    const PartId t = add(d, 170, {
        carved(QStringLiteral("(let ((spare (list 12 7 3 -2)))\n  (when (= (mod clock 16) 7)\n    (rotate spare 1))\n  (when (= (mod clock 32) 31)\n    (trade spare (of 1))))")),
    });
    d.hear(d.sculpture(t)->stack[0].id, d.sculpture(s)->stack[0].id);
    return d;
}

// The totem at the right plays nothing. It hands the bass line and the tune over to each other, called four beats ahead, turns the pegs of the hat
// round, and wakes the clap for the end of every eight turns. The bass is eight steps long and the tune five, so they go in and out of step.
static Document changingHands() {
    Document d;
    d.bpm = 118;
    const PartId low = add(d, -290, {
        drum(QStringLiteral("kick"), QStringLiteral("2000200020002000")),
        carved(QStringLiteral("(let ((line (list 1 1 1.5 1 1.2 1 1.8 1)))\n  (when (zmod clock 2)\n    (play acid :amp 0.2 :dur 0.16 :cutoff 700\n      :freq (* 55 (at line (/ clock 2))))))")),
    });
    Part clap = drum(QStringLiteral("clap"), QStringLiteral("0000200000002002"));
    clap.asleep = true;
    const PartId high = add(d, 10, {
        drum(QStringLiteral("hat"), QStringLiteral("1010110101101011")),
        clap,
        carved(QStringLiteral("(let ((line (list 2 1.5 1.2 1.8 1.5)))\n  (when (zmod clock 2)\n    (play sine :amp 0.13 :dur 0.2\n      :freq (* 220 (at line (/ clock 2))))))")),
    });
    const PartId chief = add(d, 290, {
        carved(QStringLiteral("(when (= (mod clock 64) 48)\n  (handover (of 1 line) (of 2 line) 16))\n(when (= (mod clock 16) 15)\n  (rotate (of 3) 3))\n(when (= (mod clock 128) 95) (wake 4))\n(when (= (mod clock 128) 127) (park 4))")),
    });
    const PartId me = d.sculpture(chief)->stack[0].id;
    d.hear(me, d.sculpture(low)->stack[1].id);
    d.hear(me, d.sculpture(high)->stack[2].id);
    d.hear(me, d.sculpture(high)->stack[0].id);
    d.hear(me, d.sculpture(high)->stack[1].id);
    return d;
}

// Slow and sad, over a break that is neither, with both kinds of part in every stack. A totem at the bottom of the first names the chord and lifts all
// that stands on it: a bass and two pads that are turned, and the two upper notes of each chord and a broken chord, which are written. The tune is a cam
// and two drums, answered by a totem that plays whatever note the cam has come to a little after each one it hears.
// The break is sixty-four holes in two turns, so it goes at twice the speed of the rest. A totem on the snare drum gives the backbeats a body. The tall
// one cuts it up: it plays bursts by a list that it turns round every turn, and turns the kick round by a bar every two, so that the kick never falls
// the same way against the snare. Over it, hats eleven steps long knock a striker, and each knock moves a cam of seven notes one on. The break is
// silent for two turns in every sixteen.
// The totem at the right plays nothing: it holds the second half of the tune and hands it to the cam, called a turn ahead, and turns the hats and the
// seven notes round. All that can be is seen front on, as circles.
static Document smallHours() {
    Document d;
    d.bpm = 86;
    const PartId chords = add(d, -470, {
        cam(CamKind::Lean, {4}),                                      // back to the middle, for the bass
        carved(QStringLiteral("(share ((chord (/\n                 (- (mod clock 8) (mod clock 2))\n                 2))\n        (late (> (mod clock 16) 7))\n        (third (at (list 1.189 1.26 1.189 1.189) chord))\n        (top (at (list 1.122 1.122 1.122 0.891) chord))))\n(lift (at (list 0 -4 -7 -5) chord))"), 1),
        toned(drum(QStringLiteral("sine"), QStringLiteral("3000000000200100"), -24, 0.9), {{QStringLiteral("level"), 1.2}}),
        gear(GearKind::Ratio, 1, 2),
        cam(CamKind::Shine, {3, 3, 4, 5, 5, 4, 3, 2}, 1, 8),
        yoke({toned(drum(QStringLiteral("pad"), QStringLiteral("3000000000000000"), -5, 5.4), {{QStringLiteral("cutoff"), 700}})},
             {toned(drum(QStringLiteral("pad"), QStringLiteral("2000000000000000"), 0, 5.4), {{QStringLiteral("cutoff"), 800}})}),
        carved(QStringLiteral("(when (zmod clock 32)\n  (play pad :amp 0.14 :dur 5.4 :cutoff 900\n    :freq (* 220 third))\n  (play pad :amp 0.09 :dur 5.4 :cutoff 1300 :pan 0.3\n    :freq (* 440 top)))"), 32),
        carved(QStringLiteral("(when (and late (< (mod (* clock 3) 8) 3))\n  (play pulse :amp 0.06 :dur 0.14 :cutoff 1100\n    :width 0.35 :pan 0.6\n    :freq (* 220 (at (list 1 1.5 third 2 top) clock))))"), 32),
    });
    d.sculpture(chords)->name = QStringLiteral("chords");
    const PartId tune = add(d, -40, {
        gear(GearKind::Ratio, 1, 2),
        cam(CamKind::Lift, {7, 7, 7, 5, 3, 3, 2, 3, 3, 3, 0, 0, -2, -2, 0, 0}),
        yoke({toned(drum(QStringLiteral("sine"), QStringLiteral("3002201200302010"), 0, 0.6), {{QStringLiteral("level"), 1.4}})},
             {toned(drum(QStringLiteral("pulse"), QStringLiteral("2001101100201010"), 0, 0.5), {{QStringLiteral("cutoff"), 600}, {QStringLiteral("width"), 0.3}, {QStringLiteral("tune"), 8}, {QStringLiteral("level"), 1.5}})}),
        carved(QStringLiteral("(when (= (since) 6)\n  (play sine :freq 440 :amp 0.12 :dur 0.5 :pan 0.5))\n(when (= (since) 12)\n  (play sine :freq 880 :amp 0.03 :dur 0.4 :pan -0.6))"), 32),
    });
    d.sculpture(tune)->name = QStringLiteral("tune");
    const PartId notes = d.sculpture(tune)->stack[1].id;
    d.hear(d.sculpture(tune)->stack[3].id, d.sculpture(tune)->stack[2].left[0].id);
    const PartId beat = add(d, 560, {
        cam(CamKind::Lean, {-5}),
        cam(CamKind::Reach, {0, 4, 4, 4, 4, 4, 4, 4}, 1, 16),
        gear(GearKind::Swing, 53, 8),
        gear(GearKind::Ratio, 1, 2),                                  // the break is four bars of its own, at twice the speed, in two turns
        toned(drum(QStringLiteral("kick"), QStringLiteral("3020000000300000" "3000002000320000" "0030000030000200" "3002000000300020"), 2, 0.24), {{QStringLiteral("punch"), 0.7}, {QStringLiteral("level"), 0.8}}),
        yoke({toned(drum(QStringLiteral("clap"), QStringLiteral("0000300101003001" "0100300001003010" "0000300100100030" "0100301000003121"), -10, 0.15), {{QStringLiteral("level"), 1.1}}),
              carved(QStringLiteral("(when (and (below) (= (mod clock 8) 4))\n  (play sine :freq 185 :amp 0.24 :dur 0.09)\n  (play noise :freq 2100 :amp 0.13 :dur 0.1))"), 64)},
             {toned(drum(QStringLiteral("noise"), QStringLiteral("20102011201020102010201120102110"), 16, 0.05), {{QStringLiteral("level"), 0.8}})}),
        gear(GearKind::Ratio, 2, 1),
        carved(QStringLiteral("(let ((cut (list 0 0 0 4 0 0 2 1)))\n  (let ((n (at cut (/ (- clock (mod clock 8)) 8))))\n    (when (> n 0)\n      (when (zmod clock n)\n        (play clap :amp 0.24 :dur 0.05\n          :freq (+ 500 (* 190 (mod clock 8)))\n          :pan (rand -0.7 0.7)))))\n  (when (= (mod clock 64) 63)\n    (rotate cut 3))\n  (when (= (mod clock 128) 127)\n    (rotate (of 1) 16)))"), 64),
        gear(GearKind::Ratio, 32, 11),
        toned(drum(QStringLiteral("hat"), QStringLiteral("30110201021")), {{QStringLiteral("level"), 1.2}}),
        gear(GearKind::Strike, 5),
        cam(CamKind::Lean, {-5, 4, -2, 6, -6, 2, 5}, 5, 7),
        cam(CamKind::Lift, {12, 19, 15, 24, 17, 12, 22}, 5, 7),
        toned(drum(QStringLiteral("pulse"), QStringLiteral("20120"), 12, 0.07), {{QStringLiteral("cutoff"), 3200}, {QStringLiteral("width"), 0.2}, {QStringLiteral("level"), 0.5}}),
    });
    d.sculpture(beat)->name = QStringLiteral("beat");
    d.hear(d.sculpture(beat)->stack[7].id, d.sculpture(beat)->stack[4].id);
    const PartId spare = add(d, 980, {
        carved(QStringLiteral("(let ((answer (list 10 10 10 7 5 5 3 5 5 5 7 7 2 2 -2 -2)))\n  (when (= (mod clock 64) 48)\n    (handover answer (of 1) 16))\n  (when (= (mod clock 64) 31)\n    (rotate (of 2) 3))\n  (when (= (mod clock 128) 127)\n    (rotate (of 3) 1)))")),
    });
    d.sculpture(spare)->name = QStringLiteral("answer");
    const PartId me = d.sculpture(spare)->stack[0].id;
    d.hear(me, notes);
    d.hear(me, d.sculpture(beat)->stack[9].id);
    d.hear(me, d.sculpture(beat)->stack[12].id);
    d.turnFace(0);                                                    // every drum, cam and gear seen front on
    return d;
}

const QList<Example> &examples() {
    static const QList<Example> all = QList<Example>{
        {"first-turn", "First turn", firstTurn},
        {"phase", "Phase", phase},
        {"five-against-eight", "Five against eight", fiveAgainstEight},
        {"clockwork", "Clockwork", clockwork},
        {"conductor", "Conductor", conductor},
        {"catch-and-release", "Catch and release", catchAndRelease},
        {"round", "Round", roundSong},
        {"storeys", "Storeys", storeys},
        {"slides", "Slides", slides},
        {"wheels", "Wheels", wheels},
        {"sway", "Sway", sway},
        {"knock-on", "Knock on", knockOn},
        {"squelch", "Squelch", squelch},
        {"loose-change", "Loose change", looseChange},
        {"question-and-answer", "Question and answer", questionAndAnswer},
        {"there-and-gone", "There and gone", thereAndGone},
        {"nineteen", "Nineteen", nineteen},
        {"carved-and-turned", "Carved and turned", carvedAndTurned},
        {"knock-code", "Knock code", knockCode},
        {"one-root", "One root", oneRoot},
        {"spare-steps", "Spare steps", spareSteps},
        {"changing-hands", "Changing hands", changingHands},
    } + portedPieces() + QList<Example>{{"small-hours", "Small hours", smallHours}};
    return all;
}

}
