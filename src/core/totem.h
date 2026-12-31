// A totem: code carved into a block, which stands in a stack like any other part. The language is the one Totems has,
// with four more words for what a totem hands on to whatever stands on it.
#pragma once
#include <QHash>
#include <QList>
#include <QMutex>
#include <QLineF>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <memory>
#include <optional>
#include <vector>

namespace turnings::totem {

enum class Tag : quint8 { Form, Bindings, Params, Binding, Control, Declaration, Reference, Instrument, Number, Boolean, Aim, Hole };

enum class Op : quint8 {
    Run, When, If, Do, Let, Lambda, Call, Add, Mul, Sub, Div, Pow, Mod, ZMod, Eq, Lt, Gt, And, Or, Not,
    List, Len, At, Cycle, Map, Rand, Play, Rotate, Swap,
    // Between parts. These words came later in Totems, so they stay free to use as names.
    Heard, Since, Below, Share, Trade, Handover, Wake, Park,
    // What a totem hands on to whatever it holds up, as a cam would.
    Lift, Reach, Shine, Lean,
    // Leaves and the pieces of a form.
    Number, Boolean, Clock, Beat, Time, Bpm, Tpb, Local, Ground, Bindings, Params, Binding, Declaration, Control, Instrument, Aim, Hole
};

enum class Kind : quint8 { Unknown, Number, Bool, List, Closure, Unit };
enum class Role : quint8 { None, Number, Integer, PositiveInteger, Bool, List, Closure, Value, Body, Instrument, Control, Bindings, Params, ListAim, NumberAim, PartAim };

struct OpInfo {
    Op op;
    const char *name;
    QList<Role> fixed;
    Role rest;              // None when there are no more
    int restMin, restMax;   // restMax -1: any number
    Kind result;
    bool effect;
    const char *category;   // which gives its colour, as in Totems
    const char *help;
};
const QList<OpInfo> &operators();
const OpInfo *findOperator(const QString &name);

struct Node {
    Tag tag = Tag::Number;
    Op op = Op::Number;
    QString value;                  // the word as written; a control's name without its colon
    double num = 0;                 // a number's value; 1 for true; 1 for a lambda that plays or hands on
    int ref = -1;                   // Local: the node that declares it
    QString name;                   // an aim, which is what an edit is of: the name of the list or the number. num is what the ring is dragged to that has it,
                                    // the first, the second and so on; 0 for this totem or one below, and -1 for the totem itself
    int parent = -1;
    int from = 0, to = 0;           // where it is written, as offsets into the code
    std::vector<int> kids;
};

// One rectangle of the carving: a panel, a word, or a ridge. Laid out with the totem's middle at x = 0 and its top at y = 0.
struct Box {
    enum Style : quint8 { Panel, Row, Atom, Ridge };
    int node = 0;
    Style style = Atom;
    QRectF rect;
    QRectF header;                  // the row with its word on
    QString text;
    int depth = 0;
    int parent = -1;
    double level = -1;              // a ridge: how far it stands out, 0 to 1
    int cells = 0;                  // a counting form: how many steps before it comes round again
    bool beat = false;              // its first step is the one that counts (zmod)
    bool stepped = false;           // a list read one item for each tick
    int reads = -1;                 // a ridge: the node whose value says which of the list is read, when that is not simply the clock
    bool face = false;              // a play: it has eyes
};

struct Carved {
    QString code;
    std::vector<Node> nodes;        // 0 is the run: everything written is inside it
    QString error;                  // empty when it can be run
    int errorAt = -1;               // offset into the code
    int holes = 0;                  // places with nothing in them yet, written ?. It cannot be run, but it can be carved
    bool ok() const { return error.isEmpty(); }
    bool readable() const { return ok() || holes > 0; }

    QStringList sounds;             // the instruments it plays, in the order written
    QStringList shares;             // the names it gives to what it holds up
    QStringList wants;              // the names it needs from below
    bool bends = false;             // it lifts, reaches, shines or leans
    bool listens = false;           // heard or since
    bool rewrites = false;          // it has a word on it that changes a totem as it plays
    bool rings = false;             // it has something to do with what its ring is dragged to: it listens, or rewrites there
    int ears = 0;                   // the highest numbered thing it asks after; 0 when it only asks after any of them
    bool below = false;             // it asks whether what is beneath it sounds
    bool alone = true;              // what it plays hangs on its own clock and nothing else, so its notes can be counted

    std::vector<Box> boxes;         // the face
    double width = 64, height = 16;
    double overhang = 0;            // how far its longest ridge stands out at each side

    // How many notes it has played, tick by tick, for knocking a striker. Worked out once and kept.
    mutable QMutex lock;
    mutable QHash<int, std::pair<std::vector<quint32>, std::vector<quint32>>> played;
};
using CarvedPtr = std::shared_ptr<const Carved>;

// The same code always gives the same carving, which is kept.
CarvedPtr carve(const QString &code);

// A value that one totem gives to those it holds up.
struct Shared {
    Kind kind = Kind::Number;
    double num = 0;                 // or 1 for true
    std::vector<Shared> items;
    bool operator==(const Shared &) const = default;
};
struct Given { QString name; Shared value; quint32 from = 0; bool operator==(const Given &) const = default; };

// Everything outside itself that a totem can tell of.
struct World {
    qint64 tick = 0;
    double beat = 0, time = 0;
    int bpm = 120;
    double tpb = 4;
    int seed = 1;
    const QList<Given> *names = nullptr;        // from below, the nearest last
    std::vector<double> ago;                    // ticks since each thing it hears last sounded. A million when it has not
    bool below = false;                         // the drum or totem beneath sounds at this moment
};

struct Sounding {
    int node = 0;
    QString sound;
    std::vector<std::pair<QString, double>> controls;       // as written. The rest are as the instrument comes
};

// What an edit is of, and what is to be done to it. It is only asked for here: see core/rewrite.h for how it is done.
struct Aim {
    int ring = 0;                               // as in Node: 0 here or below. kAll for everything the ring is dragged to
    QString name;                               // empty for the part itself, or for the steps of a cam or the pegs of a drum
    int nth = 0;                                // which of the places with this name, counted through the code
    quint32 from = 0;                           // the part that shares it. 0: this one
    static constexpr int kSelf = -1, kAll = -2;
};
struct Edit { Op op = Op::Rotate; int node = 0; Aim a, b; double by = 0; int ahead = 0; };      // ahead: of a handover, in ticks

struct Outcome {
    bool ok = true;
    QString error;
    int errorNode = -1;
    std::vector<Sounding> plays;
    std::vector<Edit> edits;
    double lift = 0, reach = 1, lean = 0;       // what it hands on. Lifts and leans add up; reaches multiply
    std::optional<double> shine;
    QList<Given> shares;
    int visits = 0;
    QString watched;                            // the value of the node asked about
};

enum class Ask { Notes, Bends };                // Bends: only what it hands on. Nothing is played
Outcome reckon(const Carved &, const World &, Ask, int watch = -1);

// The notes that a totem working alone has played by the time its clock has gone this far, as a striker counts them.
struct Tally { bool on = false; double at = 0; double since = 1e9; };      // since: in ticks
Tally knocks(const Carved &, int seed, double ticks, bool back);

QString pretty(const QString &code);                                // set out over lines, for reading
QString withNumber(const Carved &, int node, double value);         // the code with one number changed
QString withNumber(const Carved &, int node, const QString &written);
CarvedPtr carveOnce(const QString &code);            // the same, for trying something out: it is not kept
QString formatNumber(double);
bool isIntegerLexeme(const QString &);
QString categoryOf(const Node &);                                   // of a form

std::optional<Aim> aimOf(const Carved &, int node, const QList<Given> *names);      // what an aim is at. Nothing when no totem below shares the name
// For rewriting. A list or a number is known by its name, since its place in the code moves.
int placeOf(const Carved &, const QString &name, int nth = 0);      // the node that has the name, as a value written out. -1 when there is none
bool loose(const Carved &, int node);                               // it uses no name from outside itself, so it means the same anywhere
QString textOf(const Carved &, int node);
QString spliced(const Carved &, int node, const QString &text);     // the code with one piece of it changed for another
QString rotated(const Carved &, int list, double by);               // to the left
int nodeAt(const Carved &, QPointF);                                // the innermost box there, as a node, or -1

namespace face { inline constexpr double row = 13, ridge = 9, pad = 4, inset = 4, lip = 3, letter = 6.02, margin = 3, out = 14; }

}
