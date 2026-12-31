// The pieces that come with Totems II, built here rather than drawn by hand.
#pragma once
#include "core/model.h"

namespace turnings {

struct Example { const char *key, *title; Document (*make)(); };
const QList<Example> &examples();

// Shorthand for building sculptures in code and in tests. Pegs are written one digit a hole: "2000100020003000".
Part drum(const QString &sound, const QString &pegs, int pitch = 0, double ring = 0);
Part cam(CamKind, QList<int> steps, int a = 1, int b = 1);
Part gear(GearKind, int a = 1, int b = 1, int c = 1);
Part clutch(QList<int> steps, int a = 1, int b = 1);          // 1 in, 0 out
Part climb(QList<int> steps, int a, int b, bool only = false);   // which storeys sound
Part tone(const QString &control, QList<int> steps, int a = 1, int b = 1);
Part once(Part cam);                                         // goes through its steps once, and stays on the last
Part random(Part cam, int seed = 1, int again = 0);          // picks its steps. The same picks come again after so many turns
Part gate(bool unless, int a, int b, QList<PartId> hears = {});
Part carved(const QString &code, int ticks = 16);              // code, carved. Its clock is how far it has been turned
Part faced(Part);                                            // drawn round
Part toned(Part drum, QMap<QString, double> tone);
Part yoke(Stack left, Stack right);
Part casting(int mould, Stack inside);
PartId add(Document &, double x, Stack, bool foot = true);

}
