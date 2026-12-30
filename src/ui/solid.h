// Drawing the parts flat. Each is a plain shape seen square on, with its rim rolled out across its width:
// as the part turns, what is on the rim slides from left to right, past the wire down the middle, and comes round again.
#pragma once
#include "core/sound.h"
#include <QColor>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>

namespace turnings {

// Where a place on a rim is drawn, as a part of the width: 0 is at the wire, -0.5 and 0.5 are the two edges. a is in turns.
double across(double a);
// The same as a point, at height z above `axis`, which is the middle of the part's underside. Up is negative y.
QPointF rim(QPointF axis, double a, double r, double z);

// Where a hole of a drum is, on the floor, `a` turns past the wire: on its rolled-out rim, or round its face, where the wire is at the top.
QPointF holeOf(const Placed &, QPointF origin, double a);
double pegOf(const Placed &, quint8 peg);       // how long a peg is drawn, fully out

struct Look {                           // how one part is to be drawn this frame
    double own = 0;                     // how far the part itself has turned
    double out = 0;                     // and how far it turns what it holds up
    bool ghost = false;                 // lifted out, not yet put down
    bool still = false;                 // braked, or lying loose
    QList<float> flash;                 // drums: per hole, 1 just plucked, fading to 0
    bool open = false;                  // gates: notes are getting through
    float struck = 0;                   // drums: the same for the whole drum
};

void drawPart(QPainter &, const Placed &, QPointF origin, const Look &);
void drawFoot(QPainter &, QPointF origin, bool braked, bool loose, const QColor &);
QColor footOf(const Sculpture &);       // the material of its first sound, as a totem has
// A belt runs straight from the side of what drives it to the side of the foot it turns.
struct Wheel { QPointF centre; double r = 0; };
QLineF beltRun(const Wheel &driver, const Wheel &driven);
void drawBelt(QPainter &, const Wheel &driver, const Wheel &driven, double turns, bool lit);
void leanArrow(QPainter &, QPointF at, int lean, double wide, double tall, double turned, const QColor &);
QRectF tag(const Placed &, QPointF origin);      // the lettered tab on a casting's frame, which it is picked up by
QPainterPath silhouette(const Placed &, QPointF origin, double grow = 0);
QString label(const Part &);            // the few words written beside a gear, a geared cam, or a drum with controls of its own
QString describe(const Part &);         // one line for the status bar
QColor colourOf(const Part &);          // by what it does
QColor stepsOf(const Part &);           // the steps of a cam or a clutch, by the kind of number they are
QColor hot(const QColor &);             // the same, at the wire

namespace paint {
inline const QColor wall(0xed, 0xe8, 0xdf), ink(0x24, 0x21, 0x1d), faint(0x7a, 0x73, 0x67),
    accent(0x1b, 0x5c, 0xe0), iron(0x4a, 0x4b, 0x50), steel(0x9a, 0xa0, 0xa8), peg(0xf6, 0xee, 0xdc);
// The colours of Totems' carved panels, which say what an operation does, on the parts that do the same here.
inline const QColor structure(238, 124, 24),        // run these together: yokes, landings, castings
    rhythm(18, 150, 150),                           // gears
    logic(70, 156, 66),                             // whether anything gets through: clutches, climbs, gates
    lists(46, 74, 146),                             // values read out one by one: every other cam
    arithmetic(222, 104, 156),                      // chance, which is a sum there
    others(142, 146, 48),                           // what one totem has from another: belts, and what a gate hears
    marble(218, 214, 204);                          // a totem with no sound of its own
// And of the pieces in them, which say what kind of value it is.
inline const QColor whole(222, 38, 38), decimal(56, 172, 246), control(255, 214, 10), name(104, 40, 184);
}

}
