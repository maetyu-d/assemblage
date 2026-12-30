// How a sculpture runs. Motion enters at the foot and climbs; every part hands it on, changed, to what it holds up.
#pragma once
#include "core/model.h"
#include <QHash>
#include <QPointF>

namespace turnings {

// The pegs that a drum has had go past the wire: what a striker above it is moved by. It is worked out from how far the drum
// has turned, like everything else, so nothing has to be counted as it happens.
struct Knock {
    bool on = false;        // there is a drum at all
    PartId by = 0;
    double at = 0;          // notches: 0 once the first peg has knocked, 1 after the second. Down from 0 for a drum going backwards
    double since = 1e9;     // how far the drum has turned since the last one
    double pos = 0;         // and how far it has turned altogether
    bool back = false;      // it goes backwards
    bool held = true;       // no peg is at the wire at this instant
};

// What a tone cam does to one of the controls of an instrument.
struct Nudge { PartId from = 0; QString control; double by = 0; };       // -1 to 1: all the way down, or up, from where the drum has it

// The odds that a chance cam gives each note, and what its throws are drawn from.
struct Odds { double odds = 1; int seed = 1, again = 0; };

// A gate that a note has to get through. Whether it is open depends on what has sounded, so it is asked last: see Ears.
struct Bar { PartId from = 0; QList<PartId> hears; bool unless = false; double within = 0; };

// What reaches a part from below.
struct Flow {
    double turns = 0;       // how far round, in whole turns
    bool back = false;      // it is turning the other way
    Knock knock;            // of the nearest drum below
    Knock beat;             // above a striker: the knock that brought it here. It moves only when there is one
    double lift = 0;        // semitones
    double reach = 1;       // 0 out of reach, so silent; 1 full
    double shine = 0.5;     // 0 dull, 1 bright
    double glide = 0;       // semitones away that notes slide in from, on top of the drum's own
    double lean = 0;        // left of where it stands, to -1, or right of it, to 1

    QList<Nudge> nudges;    // one for each tone cam below

    QList<Odds> odds;       // one for each chance cam below
    QList<Bar> bars;        // and for each gate
    bool dice = false;      // thrown from place to place: `beat` is the throw, and the way between is not travelled
    bool waiting = false;   // on a once gear that has not started
    double begun = 0;       // and how far past its start that gear is, or short of it

    // Storeys. A landing goes back to what this was at the bottom: at the foot, at the start of an arm, or at the last climb cam.
    struct Ground { double turns = 0, lift = 0, reach = 1, shine = 0.5, glide = 0, lean = 0; bool back = false; Knock knock, beat; QList<Nudge> nudges; QList<Odds> odds; QList<Bar> bars; bool dice = false, waiting = false; double begun = 0; } ground;
    int storey = 1;                 // counted up from there
    int from = 1, to = 1000;        // the storeys the climb cam has open
    bool shut = false;              // all of this hangs on a storey that is not
    bool open() const { return !shut && storey >= from && storey <= to; }
};

Flow grounded(Flow);                               // the same, as the ground of a new set of storeys

Flow through(const Part &, const Flow &in);        // what the part hands on
double ownTurns(const Part &, const Flow &in);     // how far the part itself has turned
int frontStep(const Part &cam, const Flow &in);    // the step that faces front, which is the one that counts

// Every part of a stack, bottom first, with what reaches it. Arms are visited before the trunk goes on.
template <class F> void climb(const Stack &s, Flow f, const StackRef &ref, F &&visit) {
    int i = 0;
    for (const Part &p : s) {
        visit(p, f, ref, i++);
        if (p.kind == Kind::Yoke) {
            climb(p.left, grounded(f), {p.id, 1}, visit);
            climb(p.right, grounded(f), {p.id, 2}, visit);
        } else if (p.kind == Kind::Cast) climb(p.left, f, {p.id, 1}, visit);
        f = through(p, f);
    }
}

// What turns each sculpture, in the order they are in the document. A belted foot receives what its part hands on,
// just as if it stood there. One with the brake on, lying loose, or belted to one that is, does not turn.
struct Drive { Flow flow; bool turning = false; };
std::vector<Drive> drives(const Document &, double floorTurns);

struct Pluck {
    PartId drum = 0;
    int hole = 0;
    quint8 peg = 0;         // its length, 1 to 12
    double when = 0;        // 0 to 1 of the way through the moment asked about
    Flow flow;              // as it reached the drum
};

// Every peg that passes the front while the floor turns from `from` to `to`. Keep the two close together.
// `opening` also counts pegs that stand exactly at the front at `from`, as they do when the floor starts.
void plucks(const Stack &, const Flow &from, const Flow &to, bool opening, std::vector<Pluck> *out);
void plucks(const Stack &, double from, double to, bool opening, std::vector<Pluck> *out);

// When each drum last sounded, in turns of the floor. The only thing here that is remembered rather than worked out, since two
// drums can each wait on the other. It starts empty each time the floor starts, so a piece still goes the same way every time.
using Ears = QHash<PartId, double>;

// Of notes in the order they come, each with the time it comes at, those that get through their gates. What sounds goes into the
// ears. The order of the sculptures makes no difference: a gate that hears the same moment is asked after what it hears, and
// where gates wait on each other in a ring, none of them hears the others.
struct Calling { PartId drum = 0; double at = 0; QList<Bar> bars; bool sounds = false; };
void listen(std::vector<Calling> *, Ears *);
bool opens(const Bar &, const Ears &, double at);       // as it is now, for the drawing
inline constexpr double kSame = 1.0 / 1024;             // of a turn: closer than this is the same moment

// The shape of things. Shape is not decoration here: it is read back as sound.
namespace form {
inline constexpr double footRadius = 54, footHeight = 18, gap = 14, socket = 13, rim = 8;     // rim: of a casting's frame
double radius(const Part &);                       // widest point
double height(const Part &);                       // of the body
double centre(const Part &);                       // how far above its underside its middle is
double hub(const Part &drum);                      // a round drum has a band round its hub. The deeper the band, the longer it rings
double ringAtHub(double hub, double radius);       // the inverse, for reshaping by hand
inline constexpr double liftBody = 22;             // of a round lift, inside its steps
double rise(const Part &cam, int step);            // of one step of a lift cam above its body
double crest(const Part &cam);                     // of its highest step. 0 for anything but a lift
double lobe(const Part &cam, int step);            // radius of one step of a reach cam
double seat(const Part &, const Flow &in);         // how far above its underside the next part sits, at its lowest. Never changes as the part turns
double travel(const Part &lift);                   // how far the part standing on a lift goes up from there. 0 for anything but a lift
double ride(const Part &lift, const Flow &in);     // and how far up it is now. It eases to the next step, and is there when the step is
double bead(const Part &lean, const Flow &in);     // where a lean cam's bead is on its track, -1 to 1. It eases across in the same way
bool rides(const Part &);                          // a part with arms or a frame stays put, so that nothing else is moved
double pegLength(double peg);
int pitchAt(double radius);                        // the inverse of radius(), for reshaping by hand
double ringAt(double height);
}

struct Placed {
    const Part *part = nullptr;
    StackRef in;
    int index = 0;
    QPointF at;             // centre of its underside, with the foot of the sculpture at the origin and up negative
    double r = 0, h = 0;
    Flow flow;              // what reaches it
    double ride = 0, travel = 0;        // standing on a lift: how far up its pole it is now, and how far it can go
    double pin = 0;                     // lifts: how far above its underside its pin reaches
    double armLeft = 0, armRight = 0;   // yokes: how far out each arm goes. Castings: how far the frame does
};

struct Standing {
    QList<Placed> parts;                            // in drawing order
    QHash<quint64, QPointF> tops;                   // top of every stack, for dropping onto. Key: owner << 2 | side
    QHash<quint64, QPointF> bases;                  // and where each one starts
    double left = 0, right = 0, top = 0;            // how far it reaches from the foot
};
inline quint64 stackKey(const StackRef &r) { return (quint64(r.owner) << 2) | quint64(r.side); }

// Where every part is while this is what reaches the foot, or the foot has simply turned this far.
Standing stand(const Sculpture &, const Flow &);
Standing stand(const Sculpture &, double floorTurns);

}
