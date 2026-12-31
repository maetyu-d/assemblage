// Seeing the floor from near and far: where the view is, belts run through the ground, the names under the feet, the words beside the parts, and what
// sounds. The names and the words are on the screen and not on the floor, so they stay one size to read however far out it goes.
#include "ui/canvas.h"
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace turnings {

static constexpr double kFlash = 260e6;                 // how long a stack stays lit by a note, in ns
static constexpr double kRead = 1.0;                    // at this zoom the writing on a totem can be read

bool Canvas::wordsShown() const { return labels_ && zoom_ >= kWords; }

// ---- Where the view is

QRectF Canvas::bounds(const Seen &e) const { return QRectF(e.origin.x() - e.st.left - 20, e.origin.y() + e.st.top - 30, e.st.left + e.st.right + 40, -e.st.top + 60); }

QRectF Canvas::extent() const {
    QRectF all;
    for (const Seen &e : seen_) all |= bounds(e);
    return all;
}

QRectF Canvas::inView() const { return QRectF(toWorld(QPointF(rack(), 0)), toWorld(QPointF(width(), height() - covered_))); }

void Canvas::look(double zoom, QPointF pan) {
    zoom_ = std::clamp(zoom, kFurthest, kNearest);
    pan_ = pan;
    update();
    Q_EMIT viewChanged();
}

void Canvas::zoomAt(double zoom, QPointF screen) {
    const QPointF world = toWorld(screen);
    zoom = std::clamp(zoom, kFurthest, kNearest);
    look(zoom, screen - world * zoom);
}

void Canvas::zoomBy(double f) { zoomAt(zoom_ * f, QPointF(rack() + (width() - rack()) / 2.0, (height() - covered_) / 2.0)); }

void Canvas::centreOn(QPointF world) { look(zoom_, QPointF(rack() + (width() - rack()) / 2.0, (height() - covered_) / 2.0) - world * zoom_); }

void Canvas::fit() {
    rebuild();
    const QRectF all = extent();
    const double w = width() - rack(), h = height() - covered_;
    if (all.isEmpty() || w < 50 || h < 50) { look(1, {rack() + w / 2, h * 0.75}); return; }
    const double land = std::max(64.0, h * 0.12);       // and some ground below, for the shadows, the belts and the names
    const double zoom = std::clamp(std::min((w - 80) / all.width(), (h - 40 - land) / all.height()), kFurthest, 2.0);
    look(zoom, QPointF(rack() + w / 2, (h - land) / 2) - all.center() * zoom);
    fitZoom_ = zoom_;
    fitPan_ = pan_;
}

void Canvas::setFolded(bool on) {
    folded_ = on;
    hover_ = {};
    refit();
    update();
    Q_EMIT viewChanged();
}

// With more room or less everything is fitted again, unless the view has been moved since.
void Canvas::refit() { if (fitted_ && zoom_ == fitZoom_ && pan_ == fitPan_) fitted_ = false; }

// As near as it goes with all of it in sight, but no further out than its writing can be read. Then what is too tall is met where it was pointed at.
void Canvas::frameOn(const QRectF &what, QPointF at) {
    const double w = width() - rack(), h = height() - covered_, land = 64;
    if (what.isEmpty() || w < 50 || h < 100) return;
    const double zoom = std::clamp(std::min((w - 80) / what.width(), (h - 20 - land) / what.height()), kRead, 2.0);
    const auto middle = [zoom](double from, double to, double near, double room) {
        const double half = room / 2 / zoom;
        return to - from <= 2 * half ? (from + to) / 2 : std::clamp(near, from + half, to - half);
    };
    const QPointF c(middle(what.left(), what.right(), at.x(), w - 20), middle(what.top(), what.bottom(), at.y(), h - land));
    look(zoom, QPointF(rack() + w / 2, (h - land) / 2) - c * zoom);
}

void Canvas::frameSelected() {
    rebuild();
    QPointF o;
    if (const Placed *pl = placed(selected_, &o)) {
        const double l = pl->armLeft > 0 ? pl->armLeft : pl->r, r = pl->armRight > 0 ? pl->armRight : pl->r;
        const QRectF box(o.x() + pl->at.x() - l, o.y() + pl->at.y() - pl->h, l + r, pl->h);
        frameOn(box.adjusted(-60, -40, 60, 40), box.center());
    } else if (const Seen *e = seen(selected_)) frameOn(bounds(*e), e->origin);
    else fit();
}

// The bench opens over the foot of the floor, and nothing moves for it. But if it has come down on what is selected, that is brought up from under it,
// once it is plain that no second click is on its way.
void Canvas::setCovered(int px) {
    if (px == covered_) return;
    covered_ = px;
    Q_EMIT viewChanged();
}

void Canvas::reveal() {
    if (!selected_ || !covered_) return;
    if (grab_ != Grab::None) { reveal_.start(); return; }
    rebuild();
    QPointF o;
    double top, bottom;
    if (const Placed *pl = placed(selected_, &o)) { bottom = toScreen(o + pl->at).y(); top = bottom - pl->h * zoom_; }
    else if (const Seen *e = seen(selected_)) { bottom = toScreen(e->origin).y() + 24; top = bottom - 24 - form::footHeight * zoom_; }
    else return;
    const double under = bottom + 10 - (height() - covered_), room = top - 12;
    if (under > 0 && bottom - 1 < height() + 200 && room > 0) look(zoom_, pan_ - QPointF(0, std::min(under, room)));
}

// ---- What a stack is called

QString Canvas::titleOf(const Sculpture &s) {
    if (!s.name.isEmpty()) return s.name;
    QStringList heard;
    QStringList silent;
    bool any = false;
    const std::function<void(const Stack &)> all = [&](const Stack &stack) {
        for (const Part &p : stack) {
            any = true;
            if (p.kind == Kind::Drum) heard << p.sound;
            else if (p.kind == Kind::Totem) {
                heard << totem::carve(p.face())->sounds;
                silent << p.face();
            }
            all(p.left);
            all(p.right);
        }
    };
    all(s.stack);
    heard.removeDuplicates();
    if (heard.size() > 3) return heard.mid(0, 2).join(QStringLiteral(", ")) + QStringLiteral(" + %1").arg(heard.size() - 2);
    if (!heard.isEmpty()) return heard.join(QStringLiteral(", "));
    static const QRegularExpression share(QStringLiteral("\\(share\\b")), edits(QStringLiteral("\\((rotate|swap|trade|handover|wake|park)\\b"));
    return !silent.filter(share).isEmpty() ? QStringLiteral("shares names") : !silent.filter(edits).isEmpty() ? QStringLiteral("rewrites") : any ? QStringLiteral("no sound") : QString();
}

// ---- What sounds

float Canvas::litNow(PartId part, qint64 now) const {
    const auto a = anims_.constFind(part);
    return a == anims_.constEnd() || now < a->struck ? 0 : float(std::max(0.0, 1 - double(now - a->struck) / kFlash)) * std::clamp(a->strength, 0.45f, 1.0f);
}

float Canvas::litOf(const Seen &e, qint64 now) const {
    float lit = 0;
    for (const Placed &pl : e.st.parts) lit = std::max(lit, litNow(pl.part->id, now));
    return lit;
}

QList<Canvas::Block> Canvas::skyline() const {
    QList<Block> out;
    for (const Seen &e : seen_) {
        const float lit = litOf(e, drawAt_);
        if (e.st.parts.isEmpty()) { out << Block{QRectF(e.origin.x() - form::footRadius, e.origin.y() - form::footHeight, 2 * form::footRadius, form::footHeight), footOf(*e.s), lit}; continue; }
        for (const Placed &pl : e.st.parts) {
            const double l = pl.armLeft > 0 ? pl.armLeft : pl.r, r = pl.armRight > 0 ? pl.armRight : pl.r;
            if (pl.part->kind != Kind::Cast) out << Block{QRectF(e.origin.x() + pl.at.x() - l, e.origin.y() + pl.at.y() - pl.h, l + r, pl.h), colourOf(*pl.part), litNow(pl.part->id, drawAt_)};
        }
    }
    return out;
}

// From far off, the glow on a peg or a word is finer than can be seen. So the whole of what sounds is outlined, and its foot is lit.
void Canvas::drawSounding(QPainter &p, qint64 now) {
    const double far = std::clamp((0.95 - zoom_) / 0.3, 0.0, 1.0);
    if (far <= 0) return;
    p.setBrush(Qt::NoBrush);
    const double wide = 2.4 / zoom_;
    for (const Seen &e : std::as_const(seen_)) {
        const float lit = litOf(e, now);
        if (lit <= 0) continue;
        QColor c = paint::chalk;
        for (const Placed &pl : e.st.parts) {
            const float one = litNow(pl.part->id, now);
            if (one <= 0) continue;
            c.setAlphaF(float(one * far));
            p.setPen(QPen(c, wide, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            p.drawPath(silhouette(pl, e.origin, wide / 2));
        }
        if (!e.s->foot) continue;
        c.setAlphaF(float(lit * far * 0.9));
        p.fillRect(QRectF(e.origin.x() - form::footRadius, e.origin.y() - form::footHeight * 0.55, 2 * form::footRadius, form::footHeight * 0.55), c);
    }
}

// ---- Belts, which run through the ground like roots, clear of everything that stands on it

// Each driver has a depth of its own, and its belts share one run at that depth, with a branch up to each foot. From far off they lie further apart, to be
// told from each other.
QList<Canvas::Run> Canvas::runs() const {
    QList<Run> out;
    QList<PartId> drivers;
    std::vector<Ground> land;
    const double apart = std::max(1.0, 0.7 / zoom_);
    QHash<PartId, double> level;
    for (const Seen &e : seen_) {
        if (!e.s->belt) continue;
        const auto from = driving(e.s->belt);
        const Seen *home = seen(doc_.sculptureOf(e.s->belt));
        if (!from || !home) continue;
        if (land.empty()) land = ground();
        if (!drivers.contains(e.s->belt)) drivers << e.s->belt;
        const double side = e.origin.x() >= home->origin.x() ? 1 : -1, y = from->centre.y(), end = e.origin.x() - side * form::footRadius * 0.45;
        Run r{e.s->id, e.s->belt, {}, e.drive.flow.turns};
        double down = home->origin.x() + side * form::footRadius * 0.45;
        if (e.s->belt != home->s->id) {
            // Down the outside of the stack, past all that is lower than the part.
            double out_ = std::max(form::footRadius, side * (from->centre.x() - home->origin.x()) + from->r);
            for (const Placed &pl : home->st.parts) {
                if (home->origin.y() + pl.at.y() < y) continue;
                const double arm = side > 0 ? pl.armRight : pl.armLeft, ridge = pl.part->kind == Kind::Totem ? totem::carve(pl.part->face())->overhang : 0;
                out_ = std::max(out_, side * pl.at.x() + std::max(arm, pl.r + ridge));
            }
            down = home->origin.x() + side * (out_ + 9);
            r.line << QPointF(from->centre.x() + side * from->r, y);
        }
        r.line << QPointF(down, y) << QPointF(down, 0) << QPointF(end, 0) << QPointF(end, e.origin.y());
        // Under the lowest land on its way.
        double &deep = level.contains(e.s->belt) ? level[e.s->belt] : *level.insert(e.s->belt, home->origin.y());
        deep = std::max(deep, e.origin.y());
        for (const Ground &g : land) if (g.to > std::min(down, end) && g.from < std::max(down, end)) deep = std::max(deep, g.y);
        out << r;
    }
    for (Run &r : out) {
        const double y = level.value(r.driver) + (9 + 7 * drivers.indexOf(r.driver)) * apart;
        const int n = int(r.line.size());
        r.line[n - 3].setY(y);
        r.line[n - 2].setY(y);
    }
    return out;
}

double Canvas::rootsUnder() const {                     // how far the names must keep below the feet
    QSet<PartId> drivers;
    for (const Seen &e : seen_) if (e.s->belt) drivers.insert(e.s->belt);
    return drivers.isEmpty() ? 0 : (9 + 7 * (drivers.size() - 1) + 3) * std::max(1.0, 0.7 / zoom_);
}

void Canvas::drawBelts(QPainter &p, qint64 now) {
    struct Drawn { Run run; QColor colour; int order; };
    QList<Drawn> all;
    for (const Run &r : runs()) {
        if (grab_ == Grab::Belt && beltOf_ == r.sculpture) continue;
        const bool lit = selected_ == r.sculpture || selected_ == r.driver || (hover_.what == Hit::Belt && hover_.sculpture == r.sculpture && grab_ == Grab::None);
        const Seen *e = seen(r.sculpture);
        const float loud = e ? litOf(*e, now) : 0;          // it glows as what it turns is heard
        all << Drawn{r, mixed(lit ? paint::accent : paint::others, paint::chalk, loud * 0.55), lit ? 1000 : int(loud * 100)};
    }
    std::stable_sort(all.begin(), all.end(), [](const Drawn &a, const Drawn &b) { return a.order < b.order; });
    // All of it runs straight along or straight down, so it is all squares.
    const double wide = std::max(3.4, 2.2 / zoom_), edge = std::max(0.7, 0.6 / zoom_);
    const auto lay = [&](const Run &r, double w, const QColor &c) {
        for (int i = 1; i < r.line.size(); ++i) p.fillRect(QRectF(r.line[i - 1], r.line[i]).normalized().adjusted(-w / 2, -w / 2, w / 2, w / 2), c);
    };
    p.save();
    for (const Drawn &d : std::as_const(all)) lay(d.run, wide + 2 * edge, QColor(0, 0, 0, 255));
    for (const Drawn &d : std::as_const(all)) lay(d.run, wide, d.colour);
    // Stitches, which show it running. From far off they are finer than can be seen, and cost more than all the rest of it.
    if (zoom_ >= 0.4) {
        QList<QRectF> stitches;
        for (const Drawn &d : std::as_const(all)) {
            double at = std::fmod(d.run.turns * 240, 11.0);
            if (at < 0) at += 11;
            for (int i = 1; i < d.run.line.size(); ++i) {
                const QLineF part(d.run.line[i - 1], d.run.line[i]);
                const double len = part.length();
                const bool along = part.p1().y() == part.p2().y();
                for (; at < len && stitches.size() < 4000; at += 11) stitches << QRectF(part.pointAt(at / len) - (along ? QPointF(1.6, 0.55) : QPointF(0.55, 1.6)), along ? QSizeF(3.2, 1.1) : QSizeF(1.1, 3.2));
                at -= len;
            }
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 240, 215, 200));
        p.drawRects(stitches);
    }
    p.setPen(QPen(QColor(0, 0, 0, 140), 0.8));
    for (const Drawn &d : std::as_const(all)) {
        p.setBrush(d.colour);
        p.drawEllipse(d.run.line.first(), wide, wide);
    }
    p.restore();
}

// Where several run together, the one whose foot is nearest is meant.
PartId Canvas::beltUnder(QPointF w, double near) const {
    PartId best = 0;
    double least = 0;
    for (const Run &r : runs()) {
        bool on = false;
        for (int i = 1; i < r.line.size(); ++i) on |= QRectF(r.line[i - 1], r.line[i]).normalized().adjusted(-near, -near, near, near).contains(w);
        const double far = QLineF(w, r.line.last()).length();
        if (on && (!best || far < least)) { best = r.sculpture; least = far; }
    }
    return best;
}

QPointF Canvas::beltAt(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    for (const Run &r : runs()) if (r.sculpture == id) return toScreen(r.line[r.line.size() - 2]);
    return {};
}

// ---- Words

// The few words beside a part, or none.
QString Canvas::wordsFor(const Placed &pl) {
    const Part &part = *pl.part;
    QString text = part.kind == Kind::Gate ? gateText(part) : label(part);
    if (part.kind == Kind::Totem) {
        QStringList said{text, hearsText(part)};
        said.removeAll(QString());
        text = said.join(QStringLiteral(" · "));
        if (part.asleep) text = text.isEmpty() ? QStringLiteral("asleep") : QStringLiteral("asleep · ") + text;
        if (const QString wrong = fault(part.id); !wrong.isEmpty()) text = (text.isEmpty() ? QString() : text + u'\n') + QStringLiteral("! ") + wrong;
    }
    if (part.kind == Kind::Drum && part.asleep) text = text.isEmpty() ? QStringLiteral("asleep") : QStringLiteral("asleep · ") + text;
    if (isClutch(part) && !part.steps.value(frontStep(part, pl.flow))) text += QStringLiteral(" · out");
    if (isStriker(part) && !pl.flow.knock.on) text += QStringLiteral(" · no drum below");
    if (isTone(part) && !heeded(part)) text += QStringLiteral(" · no drum above has it");
    if (part.kind == Kind::Cam && part.cam == CamKind::Climb)
        text = (part.c == 2 ? QStringLiteral("only storey %1") : QStringLiteral("up to storey %1")).arg(part.steps.value(frontStep(part, pl.flow))) + (text.isEmpty() ? QString() : u'\n' + text);
    return text;
}

// All in pixels of the screen, over every sculpture. Words are there from near by; from far off, only those of what is selected or pointed at, and what is
// wrong. None is laid over another: it moves a little up or down, and if there is still no room it is left out until there is.
void Canvas::drawWords(QPainter &p, qint64 now) {
    p.save();
    QList<QRectF> taken;
    const QRectF floor(rack(), 0, width() - rack(), height());
    const auto free = [&](const QRectF &r) { return std::none_of(taken.cbegin(), taken.cend(), [&](const QRectF &t) { return t.intersects(r); }); };
    titles_.clear();
    if (names_) {
        QFont f = font();
        f.setPixelSize(11);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        const QFontMetricsF fm(f);
        const double down = rootsUnder() * zoom_ + 7, tall = 17;
        QList<const Seen *> feet;
        for (const Seen &e : std::as_const(seen_)) if (e.s->foot && !ghosts_.contains(e.s->id)) feet << &e;
        std::stable_sort(feet.begin(), feet.end(), [this](const Seen *a, const Seen *b) { return (a->s->id == selected_) != (b->s->id == selected_) ? a->s->id == selected_ : a->origin.x() < b->origin.x(); });
        struct Name { QRectF plate; QString text; float lit; bool chosen; double foot; };
        QList<Name> all;
        for (const Seen *e : std::as_const(feet)) {
            const QString text = fm.elidedText(titleOf(*e->s), Qt::ElideRight, 150);
            const QPointF foot = toScreen(e->origin);
            if (text.isEmpty() || foot.x() < floor.left() - 80 || foot.x() > floor.right() + 80) continue;
            const double wide = fm.horizontalAdvance(text) + 21;
            QRectF plate(std::round(foot.x() - wide / 2), std::round(foot.y() + down), wide, tall);
            int row = 0;
            while (row < 4 && !free(plate.adjusted(-2, 0, 2, 0))) { plate.translate(0, tall + 2); ++row; }
            if (row == 4) continue;
            taken << plate;
            titles_.insert(e->s->id, plate);
            all << Name{plate, text, litOf(*e, now), e->s->id == selected_, foot.y()};
        }
        for (const Name &n : std::as_const(all))            // a line up to the foot, for one that had to go lower
            if (n.plate.top() - n.foot - down > 2) p.fillRect(QRectF(std::round(n.plate.center().x()), n.foot + down - 5, 1, n.plate.top() - n.foot - down + 5), guide());
        for (const Name &n : std::as_const(all)) {
            p.fillRect(n.plate, n.chosen ? paint::accent : QColor(16, 17, 24, 225));
            p.fillRect(QRectF(n.plate.left() + 5, n.plate.center().y() - 3, 6, 6), mixed(QColor(84, 84, 88), paint::control, n.lit));      // a lamp, lit while it sounds
            p.setPen(paint::chalk);
            p.drawText(n.plate.adjusted(16, 0, 0, -1), Qt::AlignLeft | Qt::AlignVCenter, n.text);
        }
    }

    QFont f = font();
    const double size = std::clamp(9 * zoom_, 10.0, 14.0), step = size + 2.5;
    f.setPixelSize(int(std::round(size)));
    p.setFont(f);
    const QFontMetricsF fm(f);
    struct Word { QRectF plate; QStringList lines; QPointF edge; };
    struct Asked { const Seen *e; const Placed *pl; QString text; bool sure; };
    QList<Asked> asked;
    for (const Seen &e : std::as_const(seen_))
        for (const Placed &pl : e.st.parts) {
            const PartId id = pl.part->id;
            if (ghosts_.contains(id)) continue;
            const bool sure = id == selected_ || (id == hover_.part && grab_ == Grab::None);
            QString text;
            if (labels_ && (sure || wordsShown())) text = wordsFor(pl);
            else if (labels_ && pl.part->kind == Kind::Totem) if (const QString wrong = fault(id); !wrong.isEmpty()) text = QStringLiteral("! ") + wrong;
            if (!text.isEmpty()) asked << Asked{&e, &pl, text, sure || text.contains(QStringLiteral("! "))};
        }
    std::stable_partition(asked.begin(), asked.end(), [](const Asked &a) { return a.sure; });
    QList<Word> words;
    for (const Asked &a : std::as_const(asked)) {
        const Placed &pl = *a.pl;
        const PartId id = pl.part->id;
        double clear = pl.r, handle = 0;
        if (pl.part->kind == Kind::Totem) clear += totem::carve(pl.part->face())->overhang;
        if (id == selected_) handle = pl.part->kind == Kind::Drum ? 9 : ear() ? 24 : 0;            // and clear of its handle
        for (const Placed &other : a.e->st.parts) {
            if (other.in == pl.in && std::abs(other.index - pl.index) == 1) clear = std::max(clear, other.r * 0.92);
            if (other.part->kind == Kind::Cast && contains(other.part->left, id)) clear = std::max(clear, other.at.x() + other.armRight - pl.at.x());     // and outside any casting
        }
        const QPointF axis = a.e->origin + pl.at, middle(0, -form::centre(*pl.part));
        const QPointF edge = toScreen(axis + middle + QPointF(pl.r, 0)), at = toScreen(axis + middle + QPointF(clear + handle, 0));
        const QStringList lines = a.text.split(u'\n');
        double wide = 0;
        for (const QString &l : lines) wide = std::max(wide, fm.horizontalAdvance(l.startsWith(QStringLiteral("! ")) ? l.mid(2) : l));
        QRectF plate(at.x() + 7, at.y() - step * lines.size() / 2 - 1, wide + 8, step * lines.size() + 2);
        if (!plate.intersects(floor)) continue;
        if (a.sure) plate.moveLeft(std::max(floor.left() + 4, std::min(plate.left(), floor.right() - plate.width() - 4)));
        bool room = false;
        for (const double by : {0.0, -0.5, 0.5, -1.0, 1.0})
            if (const QRectF there = plate.translated(0, by * plate.height()); free(there)) { plate = there; room = true; break; }
        if (!room && !a.sure) continue;
        taken << plate;
        words << Word{plate, lines, edge};
    }
    p.setPen(QPen(guide(), 1));
    for (const Word &w : std::as_const(words)) if (w.plate.left() - w.edge.x() > 3) p.drawLine(w.edge + QPointF(2, 0), QPointF(w.plate.left(), w.plate.center().y()));
    for (const Word &w : std::as_const(words)) p.fillRect(w.plate, paint::plate);           // on a plate, so that it reads by day and by night
    for (const Word &w : std::as_const(words))
        for (int i = 0; i < w.lines.size(); ++i) {
            const bool wrong = w.lines[i].startsWith(QStringLiteral("! "));                  // what is wrong with a totem, in a red like that of its numbers
            p.setPen(wrong ? paint::wrong : paint::chalk);
            p.drawText(QRectF(w.plate.left() + 4, w.plate.top() + 1 + i * step, w.plate.width(), step), Qt::AlignLeft | Qt::AlignVCenter, wrong ? w.lines[i].mid(2) : w.lines[i]);
        }
    wordsDrawn_ = int(words.size());
    p.restore();
}

}
