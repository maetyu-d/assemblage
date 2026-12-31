#include "ui/solid.h"
#include <QVarLengthArray>
#include <cmath>
#include <numbers>

namespace turnings {

double across(double a) { return a - std::floor(a + 0.5); }

QPointF rim(QPointF axis, double a, double r, double z) { return {axis.x() + across(a) * 2 * r, axis.y() - z}; }

// Lighter or darker. Colour carries meaning here, not light: a brighter drum is a brighter sound.
static QColor lit(const QColor &c, double b) {
    return QColor(std::min(255, int(c.red() * b)), std::min(255, int(c.green() * b)), std::min(255, int(c.blue() * b)), c.alpha());
}

static QRectF slab(QPointF axis, double z0, double z1, double r) { return {axis.x() - r, axis.y() - z1, 2 * r, z1 - z0}; }

static void flat(QPainter &p, const QRectF &r, const QColor &c) {
    p.setPen(QPen(lit(c, 0.62), 0.9, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.setBrush(c);
    p.drawRect(r);
}

// Marks at equal distances round a rim, sliding across the band as it turns.
static void ticks(QPainter &p, const QRectF &band, double turned, int count, const QColor &c, double width = 1.1) {
    p.save();
    p.setClipRect(band.adjusted(0.6, 0.6, -0.6, -0.6));
    p.setPen(QPen(c, width, Qt::SolidLine, Qt::FlatCap));
    for (int i = 0; i < count; ++i) {
        const double x = band.center().x() + across(turned + double(i) / count) * band.width();
        p.drawLine(QPointF(x, band.top()), QPointF(x, band.bottom()));
    }
    p.restore();
}

// A toothed wheel, square on: a band, with its teeth as marks.
static void wheel(QPainter &p, QPointF axis, double z0, double z1, double r, double turned, const QColor &c) {
    const QRectF band = slab(axis, z0, z1, r);
    flat(p, band, c);
    ticks(p, band, turned, std::clamp(int(r * 0.45), 5, 18), lit(c, 0.62));
}

QColor colourOf(const Part &p) {
    switch (p.kind) {
    case Kind::Drum: return QColor::fromRgb(material(p.sound).colour);
    case Kind::Cam: return p.cam == CamKind::Climb ? paint::logic : p.cam == CamKind::Chance ? paint::arithmetic : paint::lists;
    case Kind::Gear: return isClutch(p) ? paint::logic : isStriker(p) ? paint::others : isDice(p) ? paint::arithmetic : paint::rhythm;
    case Kind::Gate: return paint::logic;
    case Kind::Totem: return QColor::fromRgb(materialOf(p).colour);
    case Kind::Yoke: case Kind::Landing: case Kind::Cast: return paint::structure;
    }
    return paint::steel;
}

QColor stepsOf(const Part &p) {
    if (p.kind != Kind::Cam || p.cam == CamKind::Climb) return colourOf(p);
    return p.cam == CamKind::Lift || p.cam == CamKind::Glide ? paint::whole : paint::decimal;          // semitones, or parts of a whole
}

static QColor mix(const QColor &a, const QColor &b, double t) {
    const auto f = [t](int x, int y) { return int(std::lround(x + (y - x) * t)); };
    return QColor(f(a.red(), b.red()), f(a.green(), b.green()), f(a.blue(), b.blue()));
}

QColor hot(const QColor &c) { return mix(c, Qt::white, 0.4); }

// A tile of a shine cam, from dull to polished.
static QColor tile(int step) { return step <= 4 ? mix(lit(paint::lists, 0.6), paint::decimal, step / 4.0) : mix(paint::decimal, Qt::white, (step - 4) / 5.0); }

static const Part *firstDrum(const Stack &s) {
    for (const Part &p : s) {
        if (p.kind == Kind::Drum) return &p;
        if (const Part *q = firstDrum(p.left)) return q;
        if (const Part *q = firstDrum(p.right)) return q;
    }
    return nullptr;
}

QColor footOf(const Sculpture &s) {
    // A shade darker, as a panel is in one of its own colour, or it would run together with a drum that stands on it.
    const Part *drum = firstDrum(s.stack);
    return lit(drum ? colourOf(*drum) : paint::marble, 0.8);
}

static QColor inkOn(const QColor &c) { return qGray(c.rgb()) > 115 ? paint::ink : paint::peg; }

QString label(const Part &p) {
    if (p.kind == Kind::Cam) {
        QStringList words;
        if (const QString first = QStringLiteral("%1 %2").arg(isTone(p) ? toneName(p.control) : QString(), p.a == p.b ? QString() : QStringLiteral("%1 : %2").arg(p.a).arg(p.b)).trimmed(); !first.isEmpty()) words << first;
        if (p.octave != 12) words << QStringLiteral("%1 to the octave").arg(p.octave);
        if (p.way != Way::Round) words << (p.way == Way::Once ? QStringLiteral("once") : QStringLiteral("at random"));
        if (p.again) words << QStringLiteral("again after %1").arg(p.again);
        return words.join(QStringLiteral(" · "));
    }
    if (p.kind == Kind::Drum) return toneText(p);
    if (p.kind == Kind::Totem) return p.a == 16 ? QString() : p.a == 1 ? QStringLiteral("1 tick a turn") : QStringLiteral("%1 ticks a turn").arg(p.a);
    if (p.kind != Kind::Gear) return {};
    switch (p.gear) {
    case GearKind::Ratio: return QStringLiteral("%1 : %2").arg(p.a).arg(p.b);
    case GearKind::Back: return QStringLiteral("back");
    case GearKind::Turn: return QStringLiteral("turn %1/%2").arg(p.a).arg(p.b);
    case GearKind::Slip: return QStringLiteral("slip %1/%2 in %3").arg(p.a).arg(p.b).arg(p.c);
    case GearKind::Swing: return QStringLiteral("swing %1").arg(p.a);
    case GearKind::Ratchet: return QStringLiteral("click %1").arg(p.a);
    case GearKind::Index: return QStringLiteral("index %1").arg(p.a);
    case GearKind::Strike: return QStringLiteral("strike %1").arg(p.a);
    case GearKind::Dice: return QStringLiteral("dice %1, %2 a turn").arg(p.a).arg(p.b) + (p.again ? QStringLiteral(" · again after %1").arg(p.again) : QString());
    case GearKind::Once: return p.a && p.b ? QStringLiteral("after %1, for %2").arg(p.a).arg(p.b) : p.a ? QStringLiteral("after %1").arg(p.a) : p.b ? QStringLiteral("for %1").arg(p.b) : QStringLiteral("once");
    case GearKind::Clutch: return p.a == p.b ? QStringLiteral("clutch") : QStringLiteral("clutch %1 : %2").arg(p.a).arg(p.b);
    }
    return {};
}

static QString plainly(const Part &p) {
    switch (p.kind) {
    case Kind::Drum: {
        int pegs = 0;
        for (quint8 g : p.pegs) pegs += g > 0;
        return QStringLiteral("%1 drum, the sound %2. %3 holes, %4 pegs. %5, longer pegs are louder")
            .arg(QLatin1String(material(p.sound).name), p.sound).arg(p.pegs.size()).arg(pegs).arg(p.round ? QStringLiteral("Wider is lower, a deeper band rings longer") : QStringLiteral("Wider is lower, taller rings longer"));
    }
    case Kind::Cam:
        switch (p.cam) {
        case CamKind::Lift: return QStringLiteral("Lift cam. Raises everything it holds up by the step at the wire, in %1").arg(p.octave == 12 ? QStringLiteral("semitones") : QStringLiteral("steps of which %1 make an octave").arg(p.octave));
        case CamKind::Reach: return QStringLiteral("Reach cam. Pushes the pegs of everything it holds up out or in: 4 is full, 0 is out of reach and silent");
        case CamKind::Shine: return QStringLiteral("Shine cam. Brightens or dulls everything it holds up, from 0 to 8");
        case CamKind::Glide: return QStringLiteral("Glide cam. Each note above slides in from as many semitones above or below as the step at the wire says. Only acid drums glide");
        case CamKind::Lean: return QStringLiteral("Lean cam. Each note above sounds as far to the left or right of its drum as the step at the wire says, from 8 left to 8 right");
        case CamKind::Tone: return QStringLiteral("Tone cam. Moves the %1 of each note above from where its drum has it, by the step at the wire: 8 is as high as the instrument goes, -8 as low").arg(toneName(p.control));
        case CamKind::Chance: return QStringLiteral("Chance cam. Each note above sounds or not by chance, at the odds of the step at the wire: 8 is always, 4 is half the time, 0 is never");
        case CamKind::Climb: return p.c == 2 ? QStringLiteral("Climb cam. Only the storey numbered by the step at the wire sounds. Storeys are parted by landings")
                                             : QStringLiteral("Climb cam. Every storey up to the step at the wire sounds, and those above it wait. Storeys are parted by landings");
        }
        break;
    case Kind::Gear:
        switch (p.gear) {
        case GearKind::Ratio: return QStringLiteral("Gear. Everything it holds up goes round %1 times for every %2 below").arg(p.a).arg(p.b);
        case GearKind::Back: return QStringLiteral("Back gear. Everything it holds up turns the other way");
        case GearKind::Turn: return QStringLiteral("Turn. Sets everything it holds up %1 of %2 parts of a turn ahead").arg(p.a).arg(p.b);
        case GearKind::Slip: return QStringLiteral("Slip. Everything it holds up creeps ahead, %1/%2 of a turn every %3 turns").arg(p.a).arg(p.b).arg(p.c);
        case GearKind::Swing: return QStringLiteral("Swing. %1 pairs a turn, and the second of each pair comes late, at %2 in 100").arg(p.b).arg(p.a);
        case GearKind::Ratchet: return QStringLiteral("Ratchet. Everything it holds up moves in %1 clicks a turn").arg(p.a);
        case GearKind::Index: return QStringLiteral("Index. Everything it holds up moves one click of %1 for each whole turn below").arg(p.a);
        case GearKind::Strike: return QStringLiteral("Striker. Each peg of the nearest drum below knocks everything it holds up one notch round, of %1 to a turn").arg(p.a);
        case GearKind::Dice: return QStringLiteral("Dice. Throws everything it holds up to one of %1 places, %2 times a turn. A drum sounds the peg it lands on").arg(p.a).arg(p.b);
        case GearKind::Once: return QStringLiteral("Once. Holds everything above it still%1, then turns it%2")
            .arg(p.a ? QStringLiteral(" for %1 turns").arg(p.a) : QStringLiteral(" until the floor starts"), p.b ? QStringLiteral(" for %1, and stops it for good").arg(p.b) : QStringLiteral(" from then on"));
        case GearKind::Clutch: return QStringLiteral("Clutch. Everything it holds up turns only while the step at the wire is in, and holds still while it is out");
        }
        break;
    case Kind::Yoke: return QStringLiteral("Yoke. Each arm carries a stack of its own. What an arm does to time or pitch stays on that arm");
    case Kind::Gate:
        if (p.hears.isEmpty()) return QStringLiteral("Gate. Lets notes above through by what another drum has just done. Click it, then drag from the ring at its right to a drum");
        return QStringLiteral("Gate. Notes above get through %1 a drum it hears %2").arg(p.unless ? QStringLiteral("unless") : QStringLiteral("only when"),
            p.a ? QStringLiteral("has sounded in the last %1/%2 of a turn").arg(p.a).arg(p.b) : QStringLiteral("sounds at the same moment"));
    case Kind::Totem:
        return QStringLiteral("Totem. Code, carved. Its clock is how far it has been turned, %1 ticks to the turn, so gears below change its time and cams below bend its notes. "
                              "With lift, reach, shine and lean it bends what stands on it").arg(p.a);
    case Kind::Landing: return QStringLiteral("Landing. Starts a new storey: what stands on it turns with the foot again, untouched by the gears and cams below. A climb cam below is kept");
    case Kind::Cast:
        if (p.left.empty()) return QStringLiteral("Casting. Frames a part and everything on it, so that copies of it all change together");
        return QStringLiteral("Casting %1. Change anything in it and every other casting %1 changes too. Alt-drag to pour another").arg(mouldName(p.mould));
    }
    return {};
}

QString describe(const Part &p) {
    return plainly(p) + (p.way == Way::Once ? QStringLiteral(". It goes through its steps once, and stays on the last") : p.way == Way::Random ? QStringLiteral(". It picks its steps by chance") : QString());
}

static void drawDrum(QPainter &p, const Placed &pl, QPointF axis, const Look &look) {
    const Part &d = *pl.part;
    // Shine shows: a bright sound is a bright surface.
    const QColor c = lit(colourOf(d), 0.86 + 0.28 * std::clamp(pl.flow.shine, 0.0, 1.0) + 0.25 * look.struck);
    flat(p, slab(axis, 0, pl.h, pl.r), c);
    const int n = int(d.pegs.size());
    const double reach = std::clamp(pl.flow.reach, 0.0, 1.0), wide = std::clamp(2 * pl.r / std::max(1, n) * 0.6, 1.0, 3.0);
    for (int i = 0; i < n; ++i) {
        const QPointF at = rim(axis, look.own - double(i) / n, pl.r, pl.h / 2);
        if (!d.pegs[i]) {                                   // an empty hole
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 80));
            p.drawEllipse(at, std::min(1.5, wide * 0.6), std::min(1.5, wide * 0.6));
            continue;
        }
        // A peg, seen as its length: longer is louder, and a reach cam below draws it in.
        const double len = std::min(pl.h - 3, 2 + (form::pegLength(d.pegs[i]) - 2) * reach);
        const QPointF up(0, len / 2);
        const float hot = look.flash.value(i);
        p.setPen(QPen(QColor(0, 0, 0, 150), wide + 1.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(at - up, at + up);
        p.setPen(QPen(hot > 0 ? QColor::fromRgbF(1, 1, 0.55f + 0.4f * (1 - hot)) : paint::peg, wide, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(at - up, at + up);
    }
}

// The pin that rides on the step of a lift at the wire, and carries the one part that stands on it.
static void drawPin(QPainter &p, const Placed &pl, QPointF axis) {
    const Part &c = *pl.part;
    const double low = form::rise(c, int(std::min_element(c.steps.cbegin(), c.steps.cend()) - c.steps.cbegin()));
    const double foot = axis.y() - pl.h - low - form::ride(c, pl.flow), top = axis.y() - (pl.pin > 0 ? pl.pin : form::seat(c, pl.flow));
    flat(p, QRectF(axis.x() - 2.5, top, 5, foot - top), paint::steel);
}

// An arrow the way a step leans, bigger for further. Upright, it stands on a rim whose way round at the top is to the right.
void leanArrow(QPainter &p, QPointF at, int lean, double wide, double tall, double turned, const QColor &c) {
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    if (!lean) { p.drawEllipse(at, std::min(1.4, wide / 2), std::min(1.4, wide / 2)); return; }
    const double s = lean > 0 ? 1 : -1, size = 0.35 + 0.65 * std::abs(lean) / 8.0, w = std::min(wide * 0.42, tall * 0.6) * (0.6 + 0.4 * size), h = tall / 2 * size;
    const double cs = std::cos(turned), sn = std::sin(turned);
    const auto put = [&](double x, double y) { return at + QPointF(x * cs - y * sn, x * sn + y * cs); };
    p.drawPolygon(QPolygonF{put(-s * w, -h), put(s * w, 0), put(-s * w, h)});
}

// The track that a lean cam's bead runs along, and the bead, at where the notes above now lean to.
static void leanTrack(QPainter &p, const Placed &pl, QPointF middle, double half) {
    p.setPen(QPen(paint::peg, 1));
    p.drawLine(middle - QPointF(half, 0), middle + QPointF(half, 0));
    for (const double x : {-half, 0.0, half}) p.drawLine(middle + QPointF(x, -2), middle + QPointF(x, 2));
    p.setPen(QPen(paint::ink, 0.8));
    p.setBrush(paint::peg);
    p.drawEllipse(middle + QPointF(half * form::bead(*pl.part, pl.flow), 0), 3, 3);
}

static void drawCam(QPainter &p, const Placed &pl, QPointF axis, const Look &look) {
    const Part &c = *pl.part;
    const int n = int(c.steps.size()), front = frontStep(c, pl.flow);
    const QColor colour = colourOf(c), steps = stepsOf(c);
    const double w = 2 * pl.r / n;
    const QRectF band = slab(axis, 0, pl.h, pl.r);
    // Step i is at the wire while the cam has turned from i/n to (i+1)/n. One cut by the edge shows at both ends.
    const auto each = [&](auto &&f) {
        for (int i = 0; i < n; ++i) {
            const double u = across(look.own - double(i + 1) / n);
            f(i, axis.x() + u * 2 * pl.r);
            if (u + 1.0 / n > 0.5) f(i, axis.x() + (u - 1) * 2 * pl.r);
        }
    };
    if (c.cam == CamKind::Lift) {
        const double crest = form::crest(c);
        flat(p, band, colour);
        p.save();
        p.setClipRect(QRectF(band.left() - 0.5, band.top() - crest - 1, band.width() + 1, crest + 1));
        each([&](int i, double x) { flat(p, QRectF(x, band.top() - form::rise(c, i), w, form::rise(c, i)), i == front ? hot(steps) : steps); });
        p.restore();
        drawPin(p, pl, axis);
        return;
    }
    flat(p, band, lit(colour, c.cam == CamKind::Climb ? 0.5 : 0.8));
    if (c.cam == CamKind::Lean) {
        // Arrows on the rim, and above them the track.
        const double track = 9;
        flat(p, band, lit(colour, 0.6));
        const QRectF cells = band.adjusted(0, track, 0, 0);
        p.save();
        p.setClipRect(band);
        each([&](int i, double x) {
            flat(p, QRectF(x, cells.top(), w, cells.height()), colour);
            leanArrow(p, QPointF(x + w / 2, cells.center().y()), c.steps[i], w, cells.height() - 2, 0, i == front ? hot(steps) : steps);
        });
        p.restore();
        leanTrack(p, pl, QPointF(axis.x(), band.top() + track / 2), pl.r - 6);
        return;
    }
    if (c.cam == CamKind::Glide) {
        // The line across the middle is the note. A block stands above or hangs below it, as far off as the slide begins.
        const double mid = band.center().y();
        int most = 12;
        for (int v : c.steps) most = std::max(most, std::abs(v));
        p.save();
        p.setClipRect(band);
        each([&](int i, double x) {
            const double tall = (pl.h / 2 - 1) * c.steps[i] / most;
            if (c.steps[i]) flat(p, QRectF(QPointF(x, mid - tall), QPointF(x + w, mid)).normalized(), i == front ? hot(steps) : steps);
        });
        p.setPen(QPen(paint::peg, 1));
        p.drawLine(QPointF(band.left(), mid), QPointF(band.right(), mid));
        p.restore();
        return;
    }
    if (c.cam == CamKind::Tone) {
        // The yellow line is where the drum has the control. A block goes up or down from it, as far as the note is moved.
        const double foot = 4, mid = band.center().y() - foot / 2, room = (pl.h - foot) / 2 - 1;
        p.save();
        p.setClipRect(band);
        each([&](int i, double x) {
            if (c.steps[i]) flat(p, QRectF(QPointF(x, mid - room * c.steps[i] / 8), QPointF(x + w, mid)).normalized(), i == front ? hot(steps) : steps);
        });
        p.setPen(QPen(paint::control, 1.6));
        p.drawLine(QPointF(band.left(), mid), QPointF(band.right(), mid));
        p.restore();
        flat(p, slab(axis, 0, foot, pl.r), paint::control);
        return;
    }
    if (c.cam == CamKind::Climb) {
        // Each step shows the storeys it opens, as a pile of blocks.
        const int most = std::max(4, *std::max_element(c.steps.cbegin(), c.steps.cend()));
        const double tall = pl.h / most;
        p.save();
        p.setClipRect(band);
        each([&](int i, double x) {
            for (int k = c.c == 2 ? c.steps[i] : 1; k >= 1 && k <= c.steps[i]; ++k)
                flat(p, QRectF(x + std::min(1.0, w * 0.1), band.bottom() - k * tall + 0.6, w - 2 * std::min(1.0, w * 0.1), tall - 1.2), i == front ? hot(steps) : steps);
        });
        p.restore();
        p.setPen(QPen(lit(colour, 0.62), 0.9));
        p.setBrush(Qt::NoBrush);
        p.drawRect(band);
        return;
    }
    p.save();
    p.setClipRect(band);
    each([&](int i, double x) {
        if (c.cam != CamKind::Shine) {                          // how far the pegs above are pushed out, or how often they sound: nothing at all is never
            const double tall = pl.h * c.steps[i] / highestStep(c);
            if (tall > 0) flat(p, QRectF(x, band.bottom() - tall, w, tall), i == front ? hot(steps) : steps);
        } else flat(p, QRectF(x, band.top(), w, pl.h), tile(c.steps[i]));     // tiles, dull to polished
    });
    p.restore();
    p.setPen(QPen(lit(colour, 0.62), 0.9));
    p.setBrush(Qt::NoBrush);
    p.drawRect(band);
}

// The face of a die, square on.
static void die(QPainter &p, QPointF c, double size, int face) {
    flat(p, QRectF(c.x() - size / 2, c.y() - size / 2, size, size), paint::peg);
    p.setPen(Qt::NoPen);
    p.setBrush(paint::ink);
    const double off = size * 0.27, dot = size * 0.1;
    const auto put = [&](double x, double y) { p.drawEllipse(c + QPointF(x * off, y * off), dot, dot); };
    if (face % 2) put(0, 0);
    if (face > 1) { put(-1, -1); put(1, 1); }
    if (face > 3) { put(1, -1); put(-1, 1); }
    if (face == 6) { put(-1, 0); put(1, 0); }
}

static int notchOf(const Part &g, double turns) { return int(std::lround((turns - std::floor(turns)) * g.a)) % std::max(1, g.a); }

// How much of the way of a once gear is waiting, and how far along it is. With no end, it is drawn as a third as long again.
struct Along { double wait = 0, now = 0; };
static Along along(const Placed &pl) {
    const double a = pl.part->a, b = pl.part->b > 0 ? pl.part->b : std::max(1.0, a / 3);
    return {a / (a + b), std::min(1.0, std::fabs(pl.flow.turns) / (a + b))};
}

// The finger of a striker. A peg of the drum below pushes it over as it goes by, and that pushes the wheel. `from` is where it
// stands and `to` its tip at rest; it leans the way the wheel goes there.
static void finger(QPainter &p, const Placed &pl, QPointF from, QPointF to, double lean) {
    const Knock &k = pl.flow.knock;
    const double push = std::clamp(1 - k.since / 0.05, 0.0, 1.0);
    p.save();
    if (!k.on) p.setOpacity(p.opacity() * 0.35);                 // nothing to push it
    p.setPen(QPen(paint::ink, 0.8));
    p.setBrush(paint::peg);
    p.drawPolygon(QPolygonF{from + QPointF(-4, 0), to + QPointF(lean * push * (k.back ? -1 : 1), 0), from + QPointF(4, 0)});
    p.restore();
}

static void drawGear(QPainter &p, const Placed &pl, QPointF axis, const Look &look) {
    const Part &g = *pl.part;
    const QColor light = colourOf(g), dark = lit(light, 0.62);
    const double r = pl.r * 0.9;
    switch (g.gear) {
    case GearKind::Ratio: {
        // The driver below, the driven above: a big wheel under a small one speeds things up.
        const double scale = pl.r / std::max(g.a, g.b);
        wheel(p, axis, 0, pl.h / 2, std::max(9.0, g.a * scale), look.own, dark);
        wheel(p, axis, pl.h / 2, pl.h, std::max(9.0, g.b * scale), look.out, light);
        break;
    }
    case GearKind::Back:
        wheel(p, axis, 0, pl.h / 2, r, look.own, dark);
        wheel(p, axis, pl.h / 2, pl.h, r, look.out, light);
        break;
    case GearKind::Turn: {
        // Two marks: where it is turned from below, and where it has been set ahead to.
        const QRectF band = slab(axis, 0, pl.h, r);
        flat(p, band, light);
        ticks(p, band, look.own, 1, lit(light, 0.5), 1.4);
        ticks(p, band, look.out, 1, paint::peg, 2.6);
        break;
    }
    case GearKind::Slip:
        wheel(p, axis, 0, pl.h * 0.38, r, look.own, dark);
        flat(p, slab(axis, pl.h * 0.38, pl.h * 0.62, pl.r * 0.72), lit(light, 0.4));          // the band that slips
        wheel(p, axis, pl.h * 0.62, pl.h, r, look.out, light);
        break;
    case GearKind::Swing: {
        // Marks in pairs, the second of each set late: each is at the wire when its note is.
        const QRectF band = slab(axis, 0, pl.h, r);
        flat(p, band, light);
        ticks(p, band, look.own, g.b, lit(light, 0.5), 1.4);
        ticks(p, band, look.own - g.a / 100.0 / g.b, g.b, lit(light, 0.62), 0.9);
        break;
    }
    case GearKind::Ratchet: {
        // Saw teeth along the top.
        const QRectF band = slab(axis, 0, pl.h * 0.5, r), top = slab(axis, pl.h * 0.5, pl.h, r);
        const double w = top.width() / g.a;
        p.save();
        p.setClipRect(top.adjusted(0, -1, 0, 0));
        p.setPen(QPen(lit(light, 0.62), 0.8));
        p.setBrush(light);
        for (int i = 0; i < g.a; ++i)
            for (const double u : {across(look.out + double(i) / g.a), across(look.out + double(i) / g.a) - 1}) {
                const double x = axis.x() + u * top.width();
                p.drawPolygon(QPolygonF{{x, top.bottom()}, {x + w, top.bottom()}, {x + w, top.top()}});
            }
        p.restore();
        flat(p, band, light);
        break;
    }
    case GearKind::Clutch: {
        // Below, its own rim: a raised block where it is in, a gap where it is out. Above, the plate it turns,
        // joined to it by a dog while the step at the wire is in.
        const int n = int(g.steps.size()), front = frontStep(g, pl.flow);
        const bool in = g.steps.value(front) != 0;
        const double w = 2 * r / n, low = pl.h * 0.14, high = pl.h * 0.42;
        const QRectF band = slab(axis, 0, high, r);
        flat(p, slab(axis, 0, low, r), dark);
        p.save();
        p.setClipRect(band.adjusted(-0.5, -1, 0.5, 0));
        for (int i = 0; i < n; ++i) {
            if (!g.steps[i]) continue;
            const double u = across(look.own - double(i + 1) / n);
            for (const double x : {axis.x() + u * 2 * r, axis.x() + (u - 1) * 2 * r})
                flat(p, QRectF(x, band.top(), w, high - low), i == front ? paint::peg : light);
        }
        p.restore();
        if (in) flat(p, QRectF(axis.x() - 7, axis.y() - pl.h * 0.7, 14, pl.h * 0.28), paint::peg);
        wheel(p, axis, pl.h * 0.7, pl.h, r, look.out, in ? light : lit(light, 0.6));
        break;
    }
    case GearKind::Strike: {
        // Notches along the bottom of the wheel, and under them the finger that moves it on.
        const double gap = pl.h * 0.45;
        const QRectF band = slab(axis, gap, pl.h, r);
        flat(p, slab(axis, 0, gap, r), dark);
        flat(p, band, light);
        const QRectF cut = band.adjusted(0, band.height() * 0.45, 0, 0);
        ticks(p, cut, look.out, g.a, lit(light, 0.45), std::clamp(band.width() / g.a * 0.35, 0.8, 4.0));
        ticks(p, band, look.out, 1, paint::peg, 1.6);           // where it started, to see it go round by
        finger(p, pl, axis, axis - QPointF(0, gap + 3), 6);
        break;
    }
    case GearKind::Dice: {
        // Notches, one for each place it can land, and the throw.
        const QRectF band = slab(axis, 0, pl.h, r);
        flat(p, band, light);
        ticks(p, band.adjusted(0, pl.h * 0.72, 0, 0), look.out, g.a, lit(light, 0.45), std::clamp(band.width() / g.a * 0.35, 0.8, 4.0));
        for (const double side : {-0.55, 0.55}) die(p, axis + QPointF(side * r, -pl.h * 0.6), 9.5, notchOf(g, look.out) % 6 + 1);
        break;
    }
    case GearKind::Once: {
        // Above, the wheel. Below, the whole of its way from left to right: waiting, then going, and where it is now.
        const Along way = along(pl);
        const QRectF track = slab(axis, 0, pl.h * 0.45, r);
        wheel(p, axis, pl.h * 0.45, pl.h, r, look.out, pl.flow.waiting || through(g, pl.flow).waiting ? lit(light, 0.6) : light);
        flat(p, track, dark);
        flat(p, QRectF(track.left(), track.top(), track.width() * way.wait, track.height()), lit(light, 0.35));
        flat(p, QRectF(track.left() + (track.width() - 3) * way.now, track.top(), 3, track.height()), paint::peg);
        break;
    }
    case GearKind::Index: {
        // Notches, one for each click.
        const QRectF band = slab(axis, 0, pl.h, r);
        flat(p, band, light);
        ticks(p, band.adjusted(0, 0, 0, -pl.h * 0.45), look.out, g.a, lit(light, 0.45), std::clamp(band.width() / g.a * 0.35, 0.8, 4.0));
        break;
    }
    }
}

static void drawYoke(QPainter &p, const Placed &pl, QPointF axis, const Look &) {
    const QColor colour = colourOf(*pl.part);
    flat(p, QRectF(axis.x() - pl.armLeft, axis.y() - pl.h / 2 - 2.5, pl.armLeft + pl.armRight, 5), colour);
    for (const double reach : {-pl.armLeft, pl.armRight})
        flat(p, QRectF(axis.x() + reach - form::socket, axis.y() - 3, 2 * form::socket, 6), colour);     // the cup an arm's stack stands in
    flat(p, slab(axis, 0, pl.h, pl.r), colour);
}

// Two posts and a lintel, shut by bars across the wire. They are up while notes get through.
static void drawGate(QPainter &p, const Placed &pl, QPointF axis, const Look &look) {
    const QColor c = colourOf(*pl.part);
    const double half = pl.r * 0.56;
    flat(p, slab(axis, 0, pl.h, pl.r), c);
    const QRectF way(axis.x() - half, axis.y() - pl.h + 3.5, 2 * half, pl.h - 3.5);
    flat(p, way, look.open ? paint::wall : lit(c, 0.42));
    if (look.open) { flat(p, QRectF(way.left(), way.top(), way.width(), 2.5), lit(c, 0.42)); return; }
    p.setPen(QPen(paint::peg, 1.8, Qt::SolidLine, Qt::FlatCap));
    for (int i = -2; i <= 2; ++i) p.drawLine(QPointF(axis.x() + i * half * 0.4, way.top() + 1), QPointF(axis.x() + i * half * 0.4, way.bottom() - 1));
}

// ---- Totems: code, carved, as flat as everything else. A panel is painted by what its word does, and the pieces in it by what kind
// of value they are, as in Totems. A list of numbers is ridges right across, each standing out as far as it is large.

static const QFont &carvedFont(bool small) {
    static const auto make = [](int px) { QFont f(QStringLiteral("Menlo")); f.setStyleHint(QFont::Monospace); f.setPixelSize(px); return f; };
    static const QFont big = make(10), little = make(8);
    return small ? little : big;
}

QColor panelColour(const totem::Node &n) {
    const QString c = totem::categoryOf(n);
    return c == u"Rhythm" ? paint::rhythm : c == u"Logic" ? paint::logic : c == u"Arithmetic" ? paint::arithmetic : c == u"Lists" ? paint::lists : c == u"Sound" ? paint::sound : c == u"Others" ? paint::others : c == u"Edits" ? paint::edits : paint::structure;
}

static QColor pieceOf(const totem::Node &n) {
    switch (n.tag) {
    case totem::Tag::Instrument: case totem::Tag::Control: return paint::control;
    case totem::Tag::Number: return totem::isIntegerLexeme(n.value) ? paint::whole : paint::decimal;
    default: return paint::name;
    }
}

// The face of a totem, from its top left. All of it, or only what stays as it is, or only what is changing at this moment: what plays, with all that is
// inside it, the item being read, and the cells that count.
enum class Carving { All, Still, Live };
static void drawFace(QPainter &p, const totem::Carved &c, const Look &look, const QRectF &seen, bool playing, bool words, bool plain, Carving which) {
    using namespace totem;
    const auto count = qsizetype(c.boxes.size());
    QVarLengthArray<QColor, 96> paints(count);
    QVarLengthArray<bool, 96> inner(count), live(count);
    if (plain) p.setRenderHint(QPainter::Antialiasing, false);
    p.setFont(carvedFont(false));
    for (qsizetype i = 0; i < count; ++i) {
        const Box &b = c.boxes[size_t(i)];
        const Node &n = c.nodes[size_t(b.node)];
        const float played = which != Carving::Still && b.face && playing ? look.flash.value(b.node) : 0;
        inner[i] = false;
        live[i] = played > 0 || (b.parent >= 0 && live[b.parent]);
        if (b.style == Box::Ridge || !b.rect.intersects(seen)) continue;
        const bool draw = which != Carving::Live || live[i];
        if (n.tag == Tag::Hole) {                   // an empty place
            paints[i] = paint::wall;
            if (!draw) continue;
            const QRectF r = b.rect.adjusted(2, 2, -2, -2);
            p.setBrush(paint::wall);
            p.setPen(words ? QPen(paint::ink, 0.9, Qt::DashLine) : QPen(Qt::NoPen));
            p.drawRect(r);
            if (words) {
                p.setPen(QPen(paint::ink, 1.1));
                const QPointF m = r.center();
                p.drawLine(m - QPointF(2.6, 0), m + QPointF(2.6, 0));
                p.drawLine(m - QPointF(0, 2.6), m + QPointF(0, 2.6));
            }
            continue;
        }
        QColor colour;
        if (b.style == Box::Panel) {
            colour = panelColour(n);
            int up = b.parent;                      // one inside another of its own kind is a shade darker
            while (up >= 0 && c.boxes[size_t(up)].style != Box::Panel) up = c.boxes[size_t(up)].parent;
            if (up >= 0 && panelColour(c.nodes[size_t(c.boxes[size_t(up)].node)]) == colour && !inner[up]) { inner[i] = true; colour = lit(colour, 0.8); }
        } else if (b.style == Box::Row) colour = n.tag == Tag::Control ? paint::control : paint::name;
        else colour = pieceOf(n);
        paints[i] = colour;
        if (!draw) continue;
        if (played > 0) colour = lit(colour, 1 + 0.5 * played);
        const QRectF r = b.style == Box::Atom ? b.rect.adjusted(0.8, 1.2, -0.8, -1.2) : b.rect;
        if (words && plain) {                       // its edge, and what is inside it: many times quicker than a line round it
            p.fillRect(r.adjusted(-0.35, -0.35, 0.35, 0.35), lit(colour, 0.62));
            p.fillRect(r.adjusted(0.35, 0.35, -0.35, -0.35), colour);
        } else if (words) {
            p.setPen(QPen(lit(colour, 0.62), 0.7));
            p.setBrush(colour);
            p.drawRect(r);
        } else p.fillRect(r, colour);               // far off, an edge is less than can be seen, and costs most of the drawing
        if (words) {
            p.setPen(inkOn(colour));
            p.drawText(QPointF(b.header.left() + face::pad, b.header.top() + 10), b.text);
        }
        if (b.face && (words || played > 0)) {      // it sounds: a face, whose eyes open as it plays
            const double eye = 2.1 + 1.2 * played, y = b.header.center().y();
            p.setRenderHint(QPainter::Antialiasing, true);
            for (const double x : {b.header.right() - 14, b.header.right() - 6}) {
                p.setPen(Qt::NoPen);
                p.setBrush(played > 0 ? QColor(Qt::white) : paint::peg);
                p.drawEllipse(QPointF(x, y), eye, eye);
                p.setBrush(paint::ink);
                p.drawEllipse(QPointF(x, y), 0.9, 0.9);
            }
            p.setRenderHint(QPainter::Antialiasing, !plain);
        }
    }
    // Ridges, and the cells that count. The one being read at this tick is lit.
    p.setFont(carvedFont(true));
    int nth = 0, list = -1;
    for (qsizetype i = 0; i < count; ++i) {
        const Box &b = c.boxes[size_t(i)];
        const Node &n = c.nodes[size_t(b.node)];
        if (b.style == Box::Ridge) {
            nth = n.parent == list ? nth + 1 : 0;
            list = n.parent;
            if (!b.rect.intersects(seen)) continue;
            const int items = int(c.nodes[size_t(list)].kids.size());
            const bool read = which != Carving::Still && (b.stepped ? nth == int(((look.tick % items) + items) % items) : playing && look.read.value(list, -1) == nth);
            if (which == Carving::Live && !read && !live[i]) continue;
            const QColor colour = read ? hot(pieceOf(n)) : pieceOf(n);
            const QRectF r = b.rect.adjusted(0, 0.5, 0, -0.5);
            if (words) {
                if (plain) {
                    p.fillRect(r.adjusted(-0.35, -0.35, 0.35, 0.35), lit(pieceOf(n), 0.62));
                    p.fillRect(r.adjusted(0.35, 0.35, -0.35, -0.35), colour);
                } else {
                    p.setPen(QPen(lit(pieceOf(n), 0.62), 0.7));
                    p.setBrush(colour);
                    p.drawRect(r);
                }
                p.setPen(inkOn(colour));
                p.drawText(b.rect, Qt::AlignCenter, b.text);
            } else p.fillRect(r, colour);
        } else if (which != Carving::Still && b.cells > 0 && b.style == Box::Panel && b.header.intersects(seen)) {
            const double w = (b.header.width() - 2) / b.cells;
            const int now = int(((look.tick % b.cells) + b.cells) % b.cells);
            for (int k = 0; k < b.cells; ++k)
                p.fillRect(QRectF(b.header.left() + 1 + k * w + 0.3, b.header.bottom() - 2.2, w - 0.6, 2.2), k == now ? QColor(Qt::white) : b.beat && k == 0 ? paint::ink : lit(paints[i], 0.62));
        }
    }
}

// A face near enough to read is hundreds of blocks, each with its word, and all but a few of them stay as they are from frame to frame. So a picture of
// it is kept, for as long as it is drawn at the same size. Null when there is none, and it has to be drawn.
static const QImage *facePicture(const totem::CarvedPtr &c, double scale, double dpr, const QRectF &all) {
    struct Kept { totem::CarvedPtr of; QImage image; quint64 used = 0; };
    static QHash<const totem::Carved *, Kept> kept;
    static double at = 0;
    static quint64 clock = 0;
    static qsizetype bytes = 0;
    if (scale * dpr != at) {                        // on its way nearer or further: not worth a picture until it stays
        at = scale * dpr;
        kept.clear();
        bytes = 0;
        return nullptr;
    }
    const QSize size(int(std::ceil(all.width() * at)) + 1, int(std::ceil(all.height() * at)) + 1);
    constexpr qsizetype most = 160 << 20;
    if (qsizetype(size.width()) * size.height() * 4 > most / 4) return nullptr;
    auto it = kept.find(c.get());
    if (it == kept.end()) {
        while (!kept.isEmpty() && bytes + qsizetype(size.width()) * size.height() * 4 > most) {
            const auto old = std::min_element(kept.begin(), kept.end(), [](const Kept &a, const Kept &b) { return a.used < b.used; });
            bytes -= old->image.sizeInBytes();
            kept.erase(old);
        }
        QImage image(size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(at, at);
        p.translate(-all.topLeft());
        drawFace(p, *c, {}, all, false, true, true, Carving::Still);
        p.end();
        image.setDevicePixelRatio(dpr);
        bytes += image.sizeInBytes();
        it = kept.insert(c.get(), {c, image, 0});
    }
    it->used = ++clock;
    return &it->image;
}

static void drawTotem(QPainter &p, const Placed &pl, QPointF axis, const Look &look) {
    using namespace totem;
    const Part &t = *pl.part;
    const CarvedPtr c = carve(t.face());
    const bool playing = t.draft.isEmpty();         // what sounds is what is seen
    const QColor body = lit(colourOf(t), 0.86 + 0.28 * std::clamp(pl.flow.shine, 0.0, 1.0) + 0.25 * look.struck);
    const QRectF block = slab(axis, 0, pl.h, pl.r);
    flat(p, block, body);
    // Its collar: a mark for each tick, sliding past the wire as whatever holds it up turns it.
    ticks(p, QRectF(block.left(), block.bottom() - face::margin, block.width(), face::margin), look.own, t.a, lit(body, 0.5), 1.0);
    if (!c->readable()) {                           // it cannot be read: a blank block, struck through
        p.setPen(QPen(lit(body, 0.6), 1.2));
        p.drawLine(block.topLeft() + QPointF(4, 4), block.bottomRight() - QPointF(4, 6));
        return;
    }
    const double scale = p.worldTransform().m11();
    const bool words = scale >= 0.6;                // too small to read, and the colours say it
    const bool plain = !look.fine && pl.travel <= 0;        // it stands still, so its edges need no smoothing. drawPart puts this back
    p.translate(axis.x(), axis.y() - pl.h);
    // A long one is mostly off the screen when it is near enough to read, and what is not seen is not drawn.
    const QRectF seen = p.device() ? p.worldTransform().inverted().mapRect(QRectF(0, 0, p.device()->width(), p.device()->height())).adjusted(-2, -2, 2, 2) : QRectF(-1e6, -1e6, 2e6, 2e6);
    const QRectF all(-pl.r - c->overhang - 1, -1, 2 * (pl.r + c->overhang + 1), pl.h + 2);
    if (!all.intersects(seen)) return;
    if (words && plain && p.device() && look.still == false) {
        const double dpr = p.device()->devicePixelRatio();
        if (const QImage *kept = facePicture(c, scale, dpr, all)) {
            const QTransform way = p.worldTransform();
            const QPointF at = way.map(all.topLeft());
            p.resetTransform();
            p.drawImage(QPointF(std::round(at.x() * dpr) / dpr, std::round(at.y() * dpr) / dpr), *kept);
            p.setWorldTransform(way);
            drawFace(p, *c, look, seen, playing, true, true, Carving::Live);
            return;
        }
    }
    drawFace(p, *c, look, seen, playing, words, plain, Carving::All);
}

// ---- Round: the same parts as circles that turn face on. The wire comes down to the middle, so its place on a rim is the top,
// and what goes past the wire goes from left to right as it does when the rim is rolled out.

static QPointF onFace(QPointF c, double a, double r) {
    const double t = 2 * std::numbers::pi * a;
    return c + QPointF(r * std::sin(t), -r * std::cos(t));
}

static void disc(QPainter &p, QPointF c, double r, const QColor &colour) {
    // One circle on another, which is much quicker than going round the edge with a pen.
    p.setPen(Qt::NoPen);
    p.setBrush(lit(colour, 0.62));
    p.drawEllipse(c, r + 0.45, r + 0.45);
    p.setBrush(colour);
    p.drawEllipse(c, r - 0.45, r - 0.45);
}

// What goes round is drawn as many-sided shapes, filled, with a slightly larger dark one behind each for its edge. Curves and pens look
// the same and take several times as long, and there can be hundreds of these on the floor, sixty times a second.
static void filled(QPainter &p, const QPainterPath &path, const QColor &colour) {
    if (path.isEmpty()) return;
    p.setPen(Qt::NoPen);
    p.setBrush(colour);
    p.drawPath(path);
}

static void ngon(QPainterPath &path, QPointF at, double r, int sides) {
    for (int i = 0; i < sides; ++i) { const QPointF q = onFace(at, double(i) / sides, r); i ? path.lineTo(q) : path.moveTo(q); }
    path.closeSubpath();
}

// A line with round ends.
static void bar(QPainterPath &path, const QLineF &l, double wide) {
    const double len = std::max(1e-6, l.length()), r = wide / 2;
    const QPointF u(l.dx() / len * r, l.dy() / len * r), v(-u.y(), u.x());
    static constexpr double ends[][2] = {{0, 1}, {0.5, 0.866}, {0.866, 0.5}, {1, 0}, {0.866, -0.5}, {0.5, -0.866}, {0, -1}};
    for (int i = 0; i < 7; ++i) { const QPointF q = l.p2() + ends[i][0] * u + ends[i][1] * v; i ? path.lineTo(q) : path.moveTo(q); }
    for (const auto &e : ends) path.lineTo(l.p1() - e[0] * u - e[1] * v);
    path.closeSubpath();
}

// Part of a ring, from `a` turns past the top and on for `span`, larger by `more` all round.
static void ring(QPainterPath &path, QPointF c, double a, double span, double r0, double r1, double more) {
    r0 = std::max(0.5, r0 - more);
    r1 = std::max(r0, r1 + more);
    const double full = 2 * std::numbers::pi;
    const bool whole = span > 0.9999;
    const int sides = std::max(2, int(std::ceil(span * full * std::sqrt(r1) * 2.2)));         // never further from the curve than a thirtieth of a pixel
    const auto arc = [&](double r, bool back) {
        const double wider = whole ? 0 : more / (full * r), from = a - wider, by = std::max(0.0, span + 2 * wider);
        for (int i = 0; i <= sides; ++i) { const QPointF q = onFace(c, from + by * (back ? sides - i : i) / sides, r); i || back ? path.lineTo(q) : path.moveTo(q); }
    };
    arc(r1, false);
    arc(r0, true);
    path.closeSubpath();
}

// The steps of a cam. Those of one colour are drawn at once, and the one that is at work over them.
struct Steps {
    struct Kind { QPainterPath edge, face; } rest, now;
    Steps() { for (Kind *k : {&rest, &now}) { k->edge.setFillRule(Qt::WindingFill); k->face.setFillRule(Qt::WindingFill); } }
    void add(bool front, QPointF c, double a, double span, double r0, double r1) {
        Kind &k = front ? now : rest;
        ring(k.edge, c, a, span, r0, r1, 0.4);
        ring(k.face, c, a, span, r0, r1, -0.4);
    }
    void draw(QPainter &p, const QColor &colour) const {
        for (const auto &[k, own] : {std::pair{&rest, colour}, std::pair{&now, hot(colour)}}) { filled(p, k->edge, lit(own, 0.62)); filled(p, k->face, own); }
    }
};

static void wedge(QPainter &p, QPointF c, double a, double span, double r0, double r1, const QColor &colour) {
    Steps one;
    one.add(false, c, a, span, r0, r1);
    one.draw(p, colour);
}

// A toothed wheel, with one mark on it that shows it going round.
static void cog(QPainter &p, QPointF c, double r, int teeth, double turned, const QColor &colour, bool saw = false) {
    QPolygonF edge;
    const double deep = std::min(4.0, r * 0.16);
    for (int i = 0; i < teeth; ++i) {
        const auto at = [&](double part, double radius) { edge << onFace(c, turned + (i + part) / teeth, radius); };
        if (saw) { at(0, r - deep * 1.4); at(0, r); }
        else { at(-0.32, r - deep); at(-0.18, r); at(0.18, r); at(0.32, r - deep); }
    }
    p.setPen(QPen(lit(colour, 0.62), 0.9, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.setBrush(colour);
    p.drawPolygon(edge);
    QPainterPath mark;
    ngon(mark, onFace(c, turned, r - deep - 3.5), 1.5, 10);
    filled(p, mark, lit(colour, 0.45));
}

static void spokes(QPainter &p, QPointF c, double r0, double r1, double turned, int count, const QColor &colour, double width) {
    p.setPen(QPen(colour, width, Qt::SolidLine, Qt::FlatCap));
    QList<QLineF> all;
    for (int i = 0; i < count; ++i) all << QLineF(onFace(c, turned + double(i) / count, r0), onFace(c, turned + double(i) / count, r1));
    p.drawLines(all);
}

QPointF holeOf(const Placed &pl, QPointF origin, double a) {
    const QPointF axis = origin + pl.at;
    if (!pl.part->round) return rim(axis, a, pl.r, pl.h / 2);
    return onFace(axis - QPointF(0, pl.r), a, (pl.r + form::hub(*pl.part)) / 2);
}

double pegOf(const Placed &pl, quint8 peg) {
    const double len = form::pegLength(peg);
    return pl.part->round ? len * std::min(1.0, (pl.r - form::hub(*pl.part) - 3) / form::pegLength(kLong)) : std::min(pl.h - 3, len);
}

static void drawRoundDrum(QPainter &p, const Placed &pl, QPointF c, const Look &look) {
    const Part &d = *pl.part;
    const QColor colour = lit(colourOf(d), 0.86 + 0.28 * std::clamp(pl.flow.shine, 0.0, 1.0) + 0.25 * look.struck);
    const double hub = form::hub(d), mid = (pl.r + hub) / 2;
    disc(p, c, pl.r, colour);
    disc(p, c, hub, lit(colour, 0.72));
    const int n = int(d.pegs.size());
    const double reach = std::clamp(pl.flow.reach, 0.0, 1.0), wide = std::clamp(2 * std::numbers::pi * mid / std::max(1, n) * 0.5, 1.0, 3.2);
    QPainterPath holes, edges, pegs;
    edges.setFillRule(Qt::WindingFill);
    pegs.setFillRule(Qt::WindingFill);
    QList<std::pair<QLineF, QColor>> struck;
    for (int i = 0; i < n; ++i) {
        const double a = look.own - double(i) / n;
        if (!d.pegs[i]) { ngon(holes, onFace(c, a, mid), std::min(1.5, wide * 0.6), 10); continue; }
        const double half = std::max(1.0, pegOf(pl, d.pegs[i]) * reach) / 2;
        const QLineF peg(onFace(c, a, mid - half), onFace(c, a, mid + half));
        bar(edges, peg, wide + 1.4);
        bar(pegs, peg, wide);
        if (const float hot = look.flash.value(i); hot > 0) struck << std::pair{peg, QColor::fromRgbF(1, 1, 0.55f + 0.4f * (1 - hot))};
    }
    filled(p, holes, QColor(0, 0, 0, 80));
    filled(p, edges, QColor(0, 0, 0, 150));
    filled(p, pegs, paint::peg);
    for (const auto &[peg, colour] : std::as_const(struck)) { QPainterPath one; bar(one, peg, wide); filled(p, one, colour); }
}

static void drawRoundCam(QPainter &p, const Placed &pl, QPointF axis, QPointF c, const Look &look) {
    const Part &m = *pl.part;
    const int n = int(m.steps.size()), front = frontStep(m, pl.flow);
    const QColor colour = colourOf(m), steps = stepsOf(m);
    const double r = pl.r, in = m.cam == CamKind::Lift ? form::liftBody - 6 : r * 0.27, span = 1.0 / n;
    const auto from = [&](int i) { return look.own - double(i + 1) / n; };       // step i is at the top while the cam has turned from i/n to (i+1)/n
    Steps made;
    switch (m.cam) {
    case CamKind::Lift: {
        // A cam in earnest: its edge is as far out as the step is high, and what stands on it is carried by the edge at the top.
        for (int i = 0; i < n; ++i) made.add(i == front, c, from(i), span, in, form::liftBody + form::rise(m, i));
        made.draw(p, steps);
        disc(p, c, in, colour);
        drawPin(p, pl, axis);
        break;
    }
    case CamKind::Reach:
    case CamKind::Chance:
        disc(p, c, r, lit(colour, 0.8));
        for (int i = 0; i < n; ++i) if (m.steps[i] > 0) made.add(i == front, c, from(i), span, in, in + (r - in) * m.steps[i] / highestStep(m));
        made.draw(p, steps);
        disc(p, c, in, lit(colour, 0.6));
        break;
    case CamKind::Shine:
        for (int i = 0; i < n; ++i) wedge(p, c, from(i), span, in, r, tile(m.steps[i]));
        disc(p, c, in, lit(colour, 0.72));
        break;
    case CamKind::Lean: {
        // Arrows round the rim, seen the way they lean when they come to the top. The track is across the middle, and does not turn.
        const double hub = r * 0.52, mid = (r + hub) / 2;
        for (int i = 0; i < n; ++i) {
            wedge(p, c, from(i), span, hub, r, colour);
            const double a = from(i) + span / 2;
            leanArrow(p, onFace(c, a, mid), m.steps[i], 2 * std::numbers::pi * mid * span, r - hub - 2, 2 * std::numbers::pi * a, i == front ? hot(steps) : steps);
        }
        disc(p, c, hub, lit(colour, 0.6));
        leanTrack(p, pl, c, hub - 4);
        break;
    }
    case CamKind::Climb: {
        // The storeys each step opens, piled up from the middle.
        const int most = std::max(4, *std::max_element(m.steps.cbegin(), m.steps.cend()));
        const double tall = (r - in) / most;
        disc(p, c, r, lit(colour, 0.5));
        for (int i = 0; i < n; ++i)
            for (int k = m.c == 2 ? m.steps[i] : 1; k >= 1 && k <= m.steps[i]; ++k)
                made.add(i == front, c, from(i) + span * 0.04, span * 0.92, in + (k - 1) * tall + 0.6, in + k * tall - 0.6);
        made.draw(p, steps);
        disc(p, c, in, lit(colour, 0.72));
        break;
    }
    case CamKind::Tone: {
        // The yellow circle is where the drum has the control. A block outside it moves it up, one inside it down.
        const double mid = (r + in) / 2, room = (r - in) / 2 - 1;
        disc(p, c, r, lit(colour, 0.8));
        for (int i = 0; i < n; ++i) {
            const double off = room * m.steps[i] / 8;
            if (m.steps[i]) made.add(i == front, c, from(i), span, std::min(mid, mid + off), std::max(mid, mid + off));
        }
        made.draw(p, steps);
        p.setPen(QPen(paint::control, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, mid, mid);
        disc(p, c, in, paint::control);
        break;
    }
    case CamKind::Glide: {
        // The circle half way out is the note. A block outside it comes from above, one inside it from below.
        int most = 12;
        for (int v : m.steps) most = std::max(most, std::abs(v));
        const double mid = (r + in) / 2, room = (r - in) / 2 - 1;
        disc(p, c, r, lit(colour, 0.8));
        for (int i = 0; i < n; ++i) {
            const double off = room * m.steps[i] / most;
            if (m.steps[i]) made.add(i == front, c, from(i), span, std::min(mid, mid + off), std::max(mid, mid + off));
        }
        made.draw(p, steps);
        p.setPen(QPen(paint::peg, 1));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, mid, mid);
        disc(p, c, in, lit(colour, 0.72));
        break;
    }
    }
}

static void drawRoundGear(QPainter &p, const Placed &pl, QPointF c, const Look &look) {
    const Part &g = *pl.part;
    const QColor light = colourOf(g), dark = lit(light, 0.62);
    const double r = pl.r;
    const auto teeth = [](double radius) { return std::clamp(int(radius * 0.6), 6, 24); };
    switch (g.gear) {
    case GearKind::Ratio: {
        // The dark wheel is the one below, the light one what it turns. A big wheel driving a small one speeds things up.
        const double small = r * std::clamp(double(std::min(g.a, g.b)) / std::max(g.a, g.b), 0.36, 0.72);
        const bool faster = g.a >= g.b;
        cog(p, c, r, teeth(r), faster ? look.own : look.out, faster ? dark : light);
        cog(p, c, small, teeth(small), faster ? look.out : look.own, faster ? light : dark);
        break;
    }
    case GearKind::Back:
        cog(p, c, r, teeth(r), look.own, dark);
        cog(p, c, r * 0.66, teeth(r * 0.66), look.out, light);
        break;
    case GearKind::Turn:
        disc(p, c, r, light);
        spokes(p, c, 5, r - 1, look.own, 1, lit(light, 0.5), 1.6);
        spokes(p, c, 5, r - 1, look.out, 1, paint::peg, 3);
        break;
    case GearKind::Slip:
        cog(p, c, r, teeth(r), look.own, dark);
        disc(p, c, r * 0.74, lit(light, 0.4));
        cog(p, c, r * 0.6, teeth(r * 0.6), look.out, light);
        break;
    case GearKind::Swing:
        disc(p, c, r, light);
        spokes(p, c, r * 0.5, r - 1, look.own, g.b, lit(light, 0.5), 1.8);
        spokes(p, c, r * 0.72, r - 1, look.own - g.a / 100.0 / g.b, g.b, lit(light, 0.62), 1.1);
        break;
    case GearKind::Ratchet: cog(p, c, r, g.a, look.out, light, true); break;
    case GearKind::Strike:
        cog(p, c, r, g.a, look.out, light, true);
        disc(p, c, r * 0.55, dark);
        spokes(p, c, r * 0.55, r * 0.8, look.out, 1, paint::peg, 1.8);
        finger(p, pl, c + QPointF(0, r), c + QPointF(0, r * 0.62), -6);        // underneath, where the wheel goes the other way
        break;
    case GearKind::Dice:
        disc(p, c, r, light);
        spokes(p, c, r * 0.8, r - 0.5, look.out, g.a, lit(light, 0.45), std::clamp(2 * std::numbers::pi * r / g.a * 0.35, 0.8, 4.0));
        spokes(p, c, r * 0.8, r - 0.5, look.out, 1, paint::peg, 3);
        die(p, c, r * 0.8, notchOf(g, look.out) % 6 + 1);
        break;
    case GearKind::Once: {
        // Outside, the wheel. Inside, the whole of its way, clockwise from the top.
        const Along way = along(pl);
        cog(p, c, r, teeth(r), look.out, through(g, pl.flow).waiting ? lit(light, 0.6) : light);
        disc(p, c, r * 0.6, dark);
        if (way.wait > 0) wedge(p, c, 0, way.wait, 0.1, r * 0.6, lit(light, 0.35));
        spokes(p, c, 0, r * 0.6, way.now, 1, paint::peg, 2.4);
        break;
    }
    case GearKind::Index:
        disc(p, c, r, light);
        spokes(p, c, r * 0.68, r - 0.5, look.out, g.a, lit(light, 0.45), std::clamp(2 * std::numbers::pi * r / g.a * 0.35, 0.8, 4.0));
        break;
    case GearKind::Clutch: {
        // Outside, its own rim: a block where it is in, a gap where it is out. Inside, the plate it turns, joined at the top while it is in.
        const int n = int(g.steps.size()), front = frontStep(g, pl.flow);
        const bool in = g.steps.value(front) != 0;
        disc(p, c, r, dark);
        for (int i = 0; i < n; ++i) if (g.steps[i]) wedge(p, c, look.own - double(i + 1) / n, 1.0 / n, r * 0.74, r, i == front ? paint::peg : light);
        disc(p, c, r * 0.72, lit(light, 0.45));
        cog(p, c, r * 0.54, 10, look.out, in ? light : lit(light, 0.6));
        if (in) flat(p, QRectF(c.x() - 3.5, c.y() - r * 0.76, 7, r * 0.3), paint::peg);
        break;
    }
    }
}

static void drawRound(QPainter &p, const Placed &pl, QPointF axis, const Look &look) {
    const QPointF c = axis - QPointF(0, form::centre(*pl.part));
    if (pl.part->kind == Kind::Drum) drawRoundDrum(p, pl, c, look);
    else if (pl.part->kind == Kind::Cam) drawRoundCam(p, pl, axis, c, look);
    else drawRoundGear(p, pl, c, look);
    if (pl.part->kind == Kind::Cam && pl.part->way == Way::Random) { p.setPen(QPen(paint::arithmetic, 3)); p.setBrush(Qt::NoBrush); p.drawEllipse(c, 6, 6); }
    if (pl.part->kind == Kind::Cam && pl.part->way == Way::Once) spokes(p, c, pl.r * 0.27, pl.part->cam == CamKind::Lift ? form::liftBody : pl.r, look.own, 1, paint::ink, 2.6);
    if (pl.part->kind == Kind::Cam && pl.part->cam == CamKind::Lean) return;        // its track is there
    p.setPen(Qt::NoPen);
    p.setBrush(paint::iron);
    p.drawEllipse(c, 2.4, 2.4);                     // the pole it turns on, end on
}

QRectF tag(const Placed &pl, QPointF origin) {
    const QPointF axis = origin + pl.at;
    return {axis.x() - pl.armLeft - 18, axis.y() - pl.h, 18, 18};
}

static void drawCast(QPainter &p, const Placed &pl, QPointF origin) {
    const QPointF axis = origin + pl.at;
    const QColor c = colourOf(*pl.part);
    QColor wash = c;
    wash.setAlpha(46);
    p.setPen(QPen(c, 2, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.setBrush(wash);
    p.drawRect(QRectF(axis.x() - pl.armLeft, axis.y() - pl.h, pl.armLeft + pl.armRight, pl.h).adjusted(1, 1, -1, -1));
    if (pl.part->mould < 1) return;                 // the one on the rack
    const QRectF t = tag(pl, origin);
    p.setPen(Qt::NoPen);
    p.setBrush(paint::name);
    p.drawRect(t);
    QFont f = p.font();
    f.setPixelSize(12);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(t, Qt::AlignCenter, mouldName(pl.part->mould));
}

static void drawLanding(QPainter &p, const Placed &pl, QPointF axis) {
    flat(p, slab(axis, 0, pl.h, pl.r), colourOf(*pl.part));
    if (!pl.part->id) return;                       // the one on the rack
    QFont f = p.font();
    f.setPixelSize(9);
    p.setFont(f);
    const bool open = through(*pl.part, pl.flow).open();
    if (!open) p.setOpacity(1);                     // a storey that is waiting is faint, but its number can still be read
    p.setPen(open ? paint::ink : paint::faint);
    p.drawText(QRectF(axis.x() - pl.r, axis.y() - pl.h, pl.r - 3, pl.h), Qt::AlignCenter, QStringLiteral("storey %1").arg(pl.flow.storey + 1));
}

void drawPart(QPainter &p, const Placed &pl, QPointF origin, const Look &look) {
    const QPointF axis = origin + pl.at;
    p.save();
    if (look.ghost) p.setOpacity(p.opacity() * 0.3);
    if (pl.part->round) drawRound(p, pl, axis, look);
    else switch (pl.part->kind) {
    case Kind::Drum: drawDrum(p, pl, axis, look); break;
    case Kind::Cam:
        drawCam(p, pl, axis, look);
        if (pl.part->way == Way::Random) flat(p, slab(axis, 0, 3, pl.r), paint::arithmetic);        // it picks
        if (pl.part->way == Way::Once) ticks(p, slab(axis, 0, pl.h, pl.r), look.own, 1, paint::ink, 3);     // where it stops
        break;
    case Kind::Gate: drawGate(p, pl, axis, look); break;
    case Kind::Gear: drawGear(p, pl, axis, look); break;
    case Kind::Yoke: drawYoke(p, pl, axis, look); break;
    case Kind::Cast: drawCast(p, pl, origin); break;
    case Kind::Landing: drawLanding(p, pl, axis); break;
    case Kind::Totem: drawTotem(p, pl, axis, look); break;
    }
    p.restore();
}

void drawFoot(QPainter &p, QPointF origin, bool braked, bool loose, const QColor &colour) {
    if (loose) return;
    flat(p, slab(origin, 0, form::footHeight * 0.55, form::footRadius), colour);
    flat(p, slab(origin, form::footHeight * 0.55, form::footHeight, form::footRadius * 0.8), colour);
    // The mark: a triangle when it turns, an open square when the brake is on.
    const QPointF c = origin - QPointF(0, form::footHeight * 0.28);
    p.setPen(QPen(inkOn(colour), 1.2));
    if (braked) {
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(c.x() - 3, c.y() - 3, 6, 6));
    } else {
        p.setBrush(inkOn(colour));
        p.drawPolygon(QPolygonF{c + QPointF(-3, -3.5), c + QPointF(4, 0), c + QPointF(-3, 3.5)});
    }
}

QColor mixed(const QColor &a, const QColor &b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    const auto one = [t](int x, int y) { return int(std::lround(x + (y - x) * t)); };
    return QColor(one(a.red(), b.red()), one(a.green(), b.green()), one(a.blue(), b.blue()), one(a.alpha(), b.alpha()));
}

QLineF beltRun(const Wheel &a, const Wheel &b) {
    const double side = b.centre.x() >= a.centre.x() ? 1 : -1;
    return {a.centre + QPointF(side * a.r, 0), b.centre - QPointF(side * b.r, 0)};
}

void drawBelt(QPainter &p, const Wheel &a, const Wheel &b, double turns, bool lit) {
    const QLineF run = beltRun(a, b);
    p.save();
    // Flat ends, which the discs cover: Qt takes ten times as long over a line with round ones.
    p.setPen(QPen(QColor(0, 0, 0, 140), 4.6, Qt::SolidLine, Qt::FlatCap));
    p.drawLine(run);
    p.setPen(QPen(lit ? paint::accent : paint::others, 3.4, Qt::SolidLine, Qt::FlatCap));
    p.drawLine(run);
    // Stitches, which show it running. From far off they are finer than can be seen, and cost more than all the rest of it.
    if (p.worldTransform().m11() >= 0.4) {
        QPen stitch(QColor(255, 240, 215, 200), 1.1, Qt::CustomDashLine, Qt::FlatCap);
        stitch.setDashPattern({3, 8});
        stitch.setDashOffset(-std::fmod(turns * 240, 11.0));
        p.setPen(stitch);
        p.drawLine(run);
    }
    p.setPen(QPen(QColor(0, 0, 0, 140), 0.8));
    p.setBrush(lit ? paint::accent : paint::others);
    for (const QPointF end : {run.p1(), run.p2()}) p.drawEllipse(end, 3.2, 3.2);
    p.restore();
}

QPainterPath silhouette(const Placed &pl, QPointF origin, double grow) {
    const QPointF axis = origin + pl.at;
    const double r = pl.r + grow, top = axis.y() - pl.h - form::crest(*pl.part) - grow;
    QPainterPath path;
    if (pl.part->kind == Kind::Cast) {
        QPainterPath tab;
        tab.addRect(tag(pl, origin).adjusted(-grow, -grow, 0, grow));
        path.addRect(QRectF(axis.x() - pl.armLeft, axis.y() - pl.h, pl.armLeft + pl.armRight, pl.h).adjusted(-grow, -grow, grow, grow));
        return path.united(tab);
    }
    if (pl.part->round) { path.addEllipse(axis - QPointF(0, form::centre(*pl.part)), r, r); return path; }
    path.addRect(QRectF(axis.x() - r, top, 2 * r, axis.y() + grow - top));
    return path;
}

}
