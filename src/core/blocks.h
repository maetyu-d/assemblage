// Moving the blocks of a totem's code by hand: which can be picked up, where one can go, and what the code is afterwards.
// All of it works on the code as written, so what is not touched stays as it was.
#pragma once
#include "core/totem.h"

namespace turnings::totem {

// A place in a carving: over a block, whose place it takes, or in among the things inside a form, before the one that is `index`th.
struct Slot {
    int over = -1;
    int parent = -1, index = 0;
    bool operator==(const Slot &) const = default;
};

bool movable(const Carved &, int node);             // it can be taken hold of
int holdOf(const Carved &, int node);               // what is taken hold of at a word: a sound brings its play, an input its function. -1 for nothing
bool alone(const Carved &, int node);               // it can stand by itself on a totem of its own
QList<Slot> slotsOf(const Carved &);                // every place there is, whether or not anything fits there

bool suits(const Carved &, const Slot &, Tag);       // a named value only goes among names, and a control only on a play. The rest is for the reading to say

// Where a block is, said so that it can be found again when the code has changed round it.
QList<int> pathOf(const Carved &, int node);
int nodeAtPath(const Carved &, const QList<int> &);

QString put(const Carved &, const Slot &, const QString &text);
QString without(const Carved &, int node);          // where something has to be, an empty place is left
QString moved(const Carved &, int node, const Slot &);                  // within one totem. Over another, the two change places. Null when it is no move at all
int gripAt(const Carved &, QPointF);                // the word, number or empty place there, as a node. -1 on the plain part of a panel, which moves the totem
bool holds(const Carved &, int outer, int inner);   // outer is inner, or has it inside

// Where to aim for a place, as the totem is drawn: along this line. Empty places, and a totem with nothing on it, are aimed at anywhere inside.
struct Spot { Slot slot; QLineF line; QRectF rect; };
QList<Spot> spotsOf(const Carved &);
double away(const Spot &, QPointF);                 // how far off the pointer is

// What can be chosen for a new block. `around` has a ? where a block that is already there can go inside it.
struct Make { Op op; const char *fresh, *around; };
const QList<Make> &makes();

}
