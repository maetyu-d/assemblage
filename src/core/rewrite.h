// Totems that rewrite themselves and each other while the floor turns: rotate, swap, trade, handover, wake and park.
//
// The piece as it was made is never touched. What it has become is kept beside it, from when the floor starts until it stops,
// so a piece goes the same way every time it is run. A list is reached by its name, or through the ring: the steps of a cam and
// the pegs of a drum are lists as well.
#pragma once
#include "core/mechanism.h"
#include <memory>

namespace turnings {

// What of a part can be rewritten.
struct Shape {
    QString code;
    QList<int> steps;
    QList<quint8> pegs;
    bool asleep = false;
    bool operator==(const Shape &) const = default;
};
Shape shapeOf(const Part &);

struct Rewritten {
    Shape was, now;                     // as it was made, and as it is
    QList<Shape> past;                  // the last few it has been, the newest last. One of these can have been kept in the piece meanwhile
    double before = 0;                  // see Part
    double at = -1;                     // when it last changed, in turns of the floor
    QString name;                       // and which list or number of it that was. Empty for the whole part
    int nth = 0;
};

// One end of an exchange: a list in some part.
struct Place {
    PartId part = 0;
    QString name;                       // of a list in a totem. Empty for a cam's steps or a drum's pegs
    int nth = 0;
    bool operator==(const Place &) const = default;
};

// A handover that has been called and is on its way.
struct Coming {
    PartId by = 0;                      // the totem that called it
    int node = 0;                       // the word on it that did
    Place a, b;
    int total = 0, left = 0;            // ticks of its clock, from the call and from now
};

struct Became {
    QHash<PartId, Rewritten> parts;
    std::vector<Coming> coming;
    QHash<PartId, QString> skipped;     // why the last thing a totem asked for was not done
    bool empty() const { return parts.isEmpty() && coming.empty() && skipped.isEmpty(); }
};

// What a totem has asked for, and when in turns of the floor.
struct Asked { PartId by = 0; double at = 0; std::vector<totem::Edit> edits; };

// The most room that each part can come to need, when lists of other lengths can be put on it. It is given that much from the start, so that
// whatever stands on it, or beside it, never moves.
struct Room { double tall = 0, far = 0, wide = 0; bool naps = false; };       // naps: it can be parked, and says so beside it
using Rooms = QHash<PartId, Room>;
Rooms roomsFor(const Document &made);

// The piece as it has become. A part that has been changed by hand since goes as the hand left it.
Document become(const Document &made, const Became &, const Rooms & = {});
bool rewrites(const Document &);        // it has a totem that can
bool byHand(const Rewritten &, const Part &made);

class Rewriter {
public:
    void start() { became_ = {}; now_.reset(); stale_ = true; }          // as it was made
    void follow(std::shared_ptr<const Document> made);          // what there is to play, whenever it may have changed
    void hold(bool on) { held_ = on; }                           // nothing is rewritten while it is held. What has been stays
    const Document &now() const { return now_ ? *now_ : *made_; }
    const Became &became() const { return became_; }

    // To be called for each moment, before and after the notes in it are worked out. Each says whether anything changed.
    bool land(double from, double to, bool opening, const Ears *);       // handovers drop into place on the tick they are due
    bool apply(const std::vector<Asked> &, double to, const Ears *);     // the rest happens just after the tick that asked for it

private:
    QString exchange(const Place &a, const Place &b, bool lists, double at, const Ears *);
    void change(const Place &, const Shape &, double at, const Ears *);
    void remake();
    std::shared_ptr<const Document> made_, now_;        // now_ is null while there is nothing to tell them apart
    Became became_;
    Rooms rooms_;
    bool held_ = false, stale_ = true;
};

}
