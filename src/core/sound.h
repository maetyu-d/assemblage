// Shape read back as sound: what one peg, on one drum, plays as it passes the front.
#pragma once
#include "core/mechanism.h"
#include "sc/voice.h"

namespace turnings {

struct Material { const char *sound, *name; quint32 colour; double home; };   // home: the note of a drum of middling width, in Hz
const Material &material(const QString &sound);
const QList<Material> &materials();

// Left and right on the floor is left and right in the sound.
double panAt(double x);

// What else an instrument can be set to, beyond what a drum's shape and place give it. All come with a level.
struct Tone { QString key, name, unit, tip; double def = 0, lo = 0, hi = 1, step = 0.05; int decimals = 2; };
QList<Tone> tones(const InstrumentDef &);
bool hasTone(const InstrumentDef &, const QString &key);
QString toneName(const QString &key);
// Every control that a tone cam can move, with the length of each note, and the instruments that have it. Glide has a cam of its own, in semitones.
QList<QPair<QString, QStringList>> movable(const Registry &);
QString toneText(const Part &drum);         // those that have been changed, in words, two to a line

// Empty instrument when the registry has no such sound.
PlayEvent voice(const Part &drum, quint8 peg, const Flow &, double x, const Registry &);
// One note of a totem, as its code has it, bent by whatever holds the totem up. Controls that the instrument has not are left out.
PlayEvent voice(const totem::Sounding &, const Flow &, double x, const Registry &);
// What is wrong with a totem as far as the instruments go: a sound that is not there, or a control that it has not. Empty when nothing is.
QString soundProblem(const totem::Carved &, const Registry &);
const Material &materialOf(const Part &);      // of a drum, or of a totem by the first sound it plays. Marble when it plays none

}
