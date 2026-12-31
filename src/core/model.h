// A sculpture as data: turned parts stacked on a foot, with arms plugged into yokes.
#pragma once
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>
#include <optional>
#include <vector>

namespace turnings {

using PartId = quint32;

enum class Kind : quint8 { Drum, Cam, Gear, Yoke, Cast, Landing, Gate, Totem };
enum class CamKind : quint8 { Lift, Reach, Shine, Climb, Glide, Lean, Tone, Chance };
enum class Way : quint8 { Round, Once, Random };        // how a cam goes through its steps: over and over, once and then stays on the last, or picking
enum class GearKind : quint8 { Ratio, Back, Turn, Slip, Swing, Ratchet, Index, Clutch, Strike, Dice, Once };

QString kindName(Kind);
QString camName(CamKind);
QString gearName(GearKind);

struct Part;
using Stack = std::vector<Part>;        // bottom first: each part holds up the next

struct Part {
    PartId id = 0;
    Kind kind = Kind::Drum;

    // Drum: it sounds. Pegs pluck the wire as they pass the front.
    QString sound = QStringLiteral("pulse");
    int pitch = 0;                      // semitones from the sound's home note. Wider is lower
    double ring = 0.2;                  // seconds. Taller rings longer
    QList<quint8> pegs;                 // one per hole: how long, in quarters of a short one. 0 empty, 4 short, 8 medium, 12 long. Longer is louder
    QMap<QString, double> tone;         // the instrument's own controls, by name, where they are not as it comes. "level" is loudness, 1 as it comes

    // Cam: it shapes a value for everything it holds up. The step at the front is the one that counts.
    CamKind cam = CamKind::Lift;
    QList<int> steps;                   // lift: semitones. reach: 0 to 4. shine: 0 to 8. climb: which storey, 0 to 8. glide: semitones, -24 to 24. lean: -8 left to 8 right. tone: -8 to 8. chance: 0 to 8 in 8. Also a clutch's: 1 in, 0 out

    QString control;                    // tone: which of an instrument's own controls it moves
    int octave = 12;                    // lift: how many of its steps make an octave
    Way way = Way::Round;               // any cam

    // Chance: cams that pick, chance cams and dice. The same throws come every time it is run.
    int seed = 1;                       // which run of throws
    int again = 0;                      // turns after which the same ones come round again. 0: never

    // Gear: it bends time for everything it holds up. Cams use a and b too, for their own reduction.
                                        // A climb cam uses c: 1 opens every storey up to the step, 2 only that one.
    GearKind gear = GearKind::Ratio;
    int a = 1, b = 1, c = 1;            // see through() in mechanism.cpp

    // Yoke: two arms, each carrying a stack of its own.
    Stack left, right;

    // Casting: a run of parts in a frame, held in `left`. All castings of one mould hold the same parts.
    int mould = 0;

    // Drums, cams and gears: seen as a circle turning face on, rather than with the rim rolled out. Only a way of looking.
    bool round = false;

    // Gate: it lets notes through by what other drums have just done. Never moves.
    QList<PartId> hears;                // drums, anywhere. With none it is always open
    bool unless = false;                // opens when none of them has sounded, rather than when one has
                                        // a of b parts of a turn of the floor is how long ago still counts. a = 0: at the same moment

    // Totem: code, carved. Its clock is how far it has been turned, a ticks to the turn, so whatever holds it up drives it, and
    // bends what it plays. It can hear drums and other totems, as a gate does, with `hears`, and has `seed` for its chances.
    QString code;
    QString draft;                      // what is on it while a place in it is still empty. `code` is then the last that was whole, and goes on playing
    const QString &face() const { return draft.isEmpty() ? code : draft; }

    // Drums and totems: silent until a totem wakes it. It still turns, holds up what stands on it, and shares its names.
    bool asleep = false;
    double before = 0;                  // knocks to add to those it is worked out to have made, so that a striker above does not jump when the
                                        // part is rewritten. Never part of a piece as it is made: see core/rewrite.h
    bool naps = false;                  // nor this: a totem can put it to sleep
    double tall = 0, far = 0, wide = 0; // nor are these: the room it needs for the largest it can be rewritten to, so that nothing else ever moves.
                                        // How high the next part sits, how far a lift goes, and how far out it spreads

    // Landing: nothing of its own. What stands on it starts afresh: see through() in mechanism.cpp.

    bool operator==(const Part &) const = default;
};

struct Sculpture {
    PartId id = 0;
    double x = 0, y = 0;                // where it stands on the floor. Left and right is where it sounds
    bool foot = true;                   // without a foot the parts just lie there
    bool braked = false;                // a braked foot stands still and silent
    QString name;                       // what the maker calls it. Empty: it goes by what it plays
    PartId belt = 0;                    // the part, or the foot, of another sculpture that turns this foot. 0: the floor does
    Stack stack;
    bool operator==(const Sculpture &) const = default;
};

namespace limits {
inline constexpr int holes = 64, steps = 64, parts = 512, depth = 12, sculptures = 64, ears = 32, octave = 72, seed = 999, wait = 999, code = 8192, name = 40;
}

// A stack is named by what owns it: a sculpture's trunk, or one arm of a yoke.
struct StackRef {
    PartId owner = 0;
    int side = 0;                       // 0 trunk of sculpture `owner`; 1 left arm, 2 right arm of yoke `owner`; 1 inside casting `owner`
    bool operator==(const StackRef &) const = default;
};
struct Where { StackRef in; int index = 0; bool operator==(const Where &) const = default; };

struct Document {
    int bpm = 120;
    std::vector<Sculpture> sculptures;
    PartId next = 1;

    PartId fresh() { return next++; }
    Sculpture *sculpture(PartId id);
    const Sculpture *sculpture(PartId id) const { return const_cast<Document *>(this)->sculpture(id); }
    Stack *stack(const StackRef &);
    Part *part(PartId id);
    const Part *part(PartId id) const { return const_cast<Document *>(this)->part(id); }
    std::optional<Where> find(PartId id) const;
    PartId sculptureOf(PartId part) const;     // 0 when not found
    int count() const;

    // Editing. Each returns false and changes nothing when it cannot be done.
    // Lifting a part lifts everything it holds up, unless alone is set.
    bool take(PartId id, bool alone, Stack *out);
    bool insert(const Where &, Stack parts);
    PartId shift(PartId id, int by);                              // up or down one place in its stack. A landing takes its whole storey along. Gives what to select
    PartId stand(Stack parts, double x, double y, bool foot);     // a new sculpture, or loose parts on the floor
    void renumber(Stack &);                                       // fresh ids all through, for copies
    bool belt(PartId driver, PartId foot);                        // from a part or a foot to another sculpture's foot. Never in a ring
    bool ringed(PartId sculpture) const;                          // its belts lead back to itself
    bool turnFace(PartId);                                        // a part, or everything on a foot, an arm or in a casting, or with 0 everything there is: round, or rolled out again
    // Castings.
    PartId cast(const Where &);                                   // frames the part there and all that stands on it. 0 when it cannot
    bool melt(PartId casting);                                    // takes the frame away and leaves the parts
    int poured(int mould) const;                                  // how many there are
    QList<QPair<PartId, int>> castsAround(StackRef) const;        // the castings a stack is inside, with their moulds
    bool fits(const StackRef &, const Stack &) const;             // nothing may be put inside itself
    QList<PartId> earsOn(PartId drum) const;                      // the gates and totems that hear it
    bool hear(PartId gate, PartId drum);                          // a gate or a totem hears a drum or a totem, or a totem has hold of a cam. Or stops, when it does already
    bool pour(const Document &before);                            // whichever casting was changed, make the others of its mould the same
    void sweep();                                                 // forget footless sculptures that are empty, and belts and ears with nothing at the other end

    bool operator==(const Document &) const = default;
};

bool contains(const Stack &, PartId);
int depthOf(const Stack &);

// New parts as they come off the rack.
Part makeDrum(const QString &sound, int holes = 16);
Part makeCam(CamKind, QList<int> steps = {});
Part makeGear(GearKind);
inline bool canRound(const Part &p) { return p.kind == Kind::Drum || p.kind == Kind::Cam || p.kind == Kind::Gear; }
inline bool isChance(const Part &p) { return p.kind == Kind::Cam && p.cam == CamKind::Chance; }
inline bool isDice(const Part &p) { return p.kind == Kind::Gear && p.gear == GearKind::Dice; }
inline bool throws(const Part &p) { return isChance(p) || isDice(p) || (p.kind == Kind::Cam && p.way == Way::Random); }
int lowestStep(const Part &);            // what a step of a cam or a clutch can be
int highestStep(const Part &);
inline constexpr int kShort = 4, kMedium = 8, kLong = 12;       // pegs
quint8 nextPeg(quint8);                  // what a click makes of one: in, longer, shorter, out
inline bool isTone(const Part &p) { return p.kind == Kind::Cam && p.cam == CamKind::Tone; }
inline bool isClutch(const Part &p) { return p.kind == Kind::Gear && p.gear == GearKind::Clutch; }
inline bool isStriker(const Part &p) { return p.kind == Kind::Gear && p.gear == GearKind::Strike; }
Part makeYoke();
Part makeLanding();
Part makeGate();
Part makeTotem(const QString &code, int ticks = 16);
bool write(Part &totem, const QString &code);        // puts this on it. With a place still empty it is only what is seen. False when it cannot be read
inline bool sounds(const Part &p) { return p.kind == Kind::Drum || p.kind == Kind::Totem; }      // it can be heard
inline bool listens(const Part &p) { return p.kind == Kind::Gate || p.kind == Kind::Totem; }
inline bool canRing(const Part &from, const Part &to) {          // what a ring can be dragged to: a totem can also rewrite cams
    return from.id != to.id && listens(from) && (sounds(to) || (from.kind == Kind::Totem && to.kind == Kind::Cam));
}
Part makeCast(int mould, Stack inside);
QString mouldName(int mould);            // A, B, C…
bool alike(const Stack &, const Stack &);   // the same but for ids
void tidy(Part &);                       // brings every number into range

QByteArray toJson(const Document &);
std::optional<Document> fromJson(const QByteArray &, QString *error);

}
