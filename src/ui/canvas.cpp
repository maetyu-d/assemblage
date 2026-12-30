#include "ui/canvas.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QNativeGestureEvent>
#include <QWheelEvent>
#include <QVarLengthArray>
#include <cmath>
#include <numbers>

namespace turnings {

static constexpr qint64 kMs = 1000000;
static constexpr double kFlashMs = 190, kTwangMs = 340;

static StackRef refOf(quint64 key) { return {PartId(key >> 2), int(key & 3)}; }

static void collect(const Stack &s, QSet<PartId> *ids) {
    for (const Part &p : s) {
        ids->insert(p.id);
        collect(p.left, ids);
        collect(p.right, ids);
    }
}

Canvas::Canvas(Player *player, QWidget *parent) : QWidget(parent), player_(player) {
    setAttribute(Qt::WA_OpaquePaintEvent);          // every pixel is painted here
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(720, 400);
    setAccessibleName(QStringLiteral("Floor"));

    // The rack: one of everything, to be dragged out onto the floor.
    static const struct { const char *sound, *pegs; } drums[] = {
        {"kick", "2000200020002000"}, {"clap", "0000200000002000"}, {"hat", "0020002000200020"}, {"acid", "2002002020020020"},
        {"sine", "2000002000200000"}, {"pulse", "2000200020002000"}, {"pad", "2000000000000000"}, {"noise", "0000000000002000"}};
    for (const auto &d : drums) {
        Part p = makeDrum(QString::fromLatin1(d.sound));
        for (int i = 0; i < 16; ++i) p.pegs[i] = quint8((d.pegs[i] - '0') * kShort);
        tiles_ << Tile{QString::fromLatin1(d.sound), QStringLiteral("sound"), p, false, {}};
    }
    for (CamKind k : {CamKind::Lift, CamKind::Reach, CamKind::Shine, CamKind::Climb, CamKind::Glide, CamKind::Lean, CamKind::Tone, CamKind::Chance}) tiles_ << Tile{camName(k), QStringLiteral("shape"), makeCam(k), false, {}};
    for (GearKind k : {GearKind::Ratio, GearKind::Back, GearKind::Turn, GearKind::Slip, GearKind::Swing, GearKind::Ratchet, GearKind::Index, GearKind::Strike, GearKind::Clutch, GearKind::Dice, GearKind::Once})
        tiles_ << Tile{k == GearKind::Ratio ? QStringLiteral("gear") : gearName(k), QStringLiteral("time"), makeGear(k), false, {}};
    tiles_ << Tile{QStringLiteral("gate"), QStringLiteral("time"), makeGate(), false, {}};
    tiles_ << Tile{QStringLiteral("yoke"), QStringLiteral("build"), makeYoke(), false, {}};
    tiles_ << Tile{QStringLiteral("casting"), QStringLiteral("build"), makeCast(0, {}), false, {}};
    tiles_ << Tile{QStringLiteral("landing"), QStringLiteral("build"), makeLanding(), false, {}};
    tiles_ << Tile{QStringLiteral("foot"), QStringLiteral("build"), Part{}, true, {}};
    double y = 6;
    int column = 0;
    QString section;
    for (Tile &t : tiles_) {
        if (t.section != section) {
            if (column) y += 32;
            section = t.section;
            column = 0;
            y += 17;
        }
        t.rect = QRectF(6 + column * 61, y, 59, 31);
        if (++column == 2) { column = 0; y += 32; }
    }

    timer_.setInterval(40);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (moving() && realTime().steadyNs() - lastFrame_ > 35 * kMs) { asked_ = false; frameNow(); }
    });
    timer_.start();
}

// ---- Keeping step with the display

bool Canvas::moving() const { return (player_ && player_->running()) || !anims_.isEmpty() || !pending_.isEmpty(); }

void Canvas::askForFrame() {
    QWindow *w = window()->windowHandle();
    if (asked_ || !w || !isVisible()) return;
    if (screenWindow_ != w) {
        if (screenWindow_) screenWindow_->removeEventFilter(this);
        screenWindow_ = w;
        w->installEventFilter(this);
    }
    asked_ = true;
    w->requestUpdate();                             // answered at the display's next refresh
}

bool Canvas::eventFilter(QObject *o, QEvent *ev) {
    if (o != screenWindow_ || ev->type() != QEvent::UpdateRequest || !asked_) return QWidget::eventFilter(o, ev);
    asked_ = false;
    frameNow();
    return true;                                    // only what moves is drawn again, not the whole window
}

void Canvas::frameNow() {
    const qint64 now = realTime().steadyNs();
    const double hz = screen() ? screen()->refreshRate() : 60;
    const qint64 period = qint64(1e9 / (hz >= 30 && hz <= 500 ? hz : 60));
    if (now - lastFrame_ > period / 2) {            // where there is no display to wait for, the answer comes at once
        // The moment drawn goes on by whole refreshes, whatever small delay this one had, so that steady motion looks steady.
        const qint64 refreshes = std::max<qint64>(1, qint64(std::llround(double(now - lastFrame_) / double(period))));
        drawAt_ += refreshes * period;
        const qint64 off = now - drawAt_;
        drawAt_ = std::llabs(off) > 2 * period ? now : drawAt_ + off / 16;
        lastFrame_ = now;
        update();
        Q_EMIT frame();
    }
    if (moving()) askForFrame();
}

// ---- The document and its history

void Canvas::publish() {
    if (player_) player_->show(std::make_shared<const Document>(doc_));
}

void Canvas::setDocument(Document d) {
    cancel();
    doc_ = std::move(d);
    saved_ = doc_;
    undo_.clear();
    redo_.clear();
    lastKey_.clear();
    selected_ = 0;
    hover_ = {};
    anims_.clear();
    pending_.clear();
    fitted_ = false;
    rebuild();
    publish();
    update();
    Q_EMIT changed();
    Q_EMIT selectionChanged();
}

void Canvas::commit(Document next, const QString &key) {
    if (next == doc_) return;
    if (key.isEmpty() || key != lastKey_) {
        undo_ << doc_;
        if (undo_.size() > 200) undo_.removeFirst();
    }
    redo_.clear();
    lastKey_ = key;
    doc_ = std::move(next);
    rebuild();
    publish();
    update();
    Q_EMIT changed();
}

bool Canvas::edit(const std::function<bool(Document &)> &change, const QString &key) {
    Document next = doc_;
    if (!change(next)) return false;
    if (!next.pour(doc_)) { Q_EMIT said(QStringLiteral("That would make too many parts, once every casting had it")); return false; }
    next.sweep();
    commit(std::move(next), key);
    return true;
}

void Canvas::undo() {
    if (undo_.isEmpty()) return;
    cancel();
    redo_ << doc_;
    doc_ = undo_.takeLast();
    lastKey_.clear();
    if (!doc_.part(selected_) && !doc_.sculpture(selected_)) selected_ = 0;
    rebuild();
    publish();
    update();
    Q_EMIT changed();
    Q_EMIT selectionChanged();
}

void Canvas::redo() {
    if (redo_.isEmpty()) return;
    cancel();
    undo_ << doc_;
    doc_ = redo_.takeLast();
    lastKey_.clear();
    if (!doc_.part(selected_) && !doc_.sculpture(selected_)) selected_ = 0;
    rebuild();
    publish();
    update();
    Q_EMIT changed();
    Q_EMIT selectionChanged();
}

void Canvas::select(PartId id) {
    if (id && !doc_.part(id) && !doc_.sculpture(id)) id = 0;
    if (id == selected_) return;
    selected_ = id;
    endGesture();
    update();
    Q_EMIT selectionChanged();
}

void Canvas::removeSelected() {
    const PartId id = selected_;
    if (!id) return;
    select(0);
    edit([id](Document &d) {
        Stack gone;
        if (d.take(id, true, &gone)) return true;
        return std::erase_if(d.sculptures, [id](const Sculpture &s) { return s.id == id; }) > 0;
    });
}

void Canvas::duplicateSelected() {
    PartId made = 0;
    const PartId id = selected_;
    edit([&](Document &d) {
        if (const Part *p = d.part(id)) {
            const Sculpture *s = d.sculpture(d.sculptureOf(id));
            Stack copy{*p};
            d.renumber(copy);
            made = copy[0].id;
            return d.stand(std::move(copy), s->x + stand(*s, 0).right + 70, s->y, false) != 0;
        }
        if (const Sculpture *s = d.sculpture(id)) {
            Stack copy = s->stack;
            d.renumber(copy);
            const double x = s->x + stand(*s, 0).right * 2 + 60, y = s->y;
            const PartId belt = s->belt;                          // a copy is turned by whatever turns the first
            made = d.stand(std::move(copy), x, y, s->foot);
            if (made && belt) d.belt(belt, made);
            return made != 0;
        }
        return false;
    });
    if (made) select(made);
}

void Canvas::toggleBrake() {
    const PartId s = doc_.sculpture(selected_) ? selected_ : doc_.sculptureOf(selected_);
    edit([s](Document &d) {
        Sculpture *sc = d.sculpture(s);
        if (!sc || !sc->foot) return false;
        sc->braked = !sc->braked;
        return true;
    });
}

void Canvas::faceSelected() {
    const PartId id = selected_;
    if (!edit([id](Document &d) { return d.turnFace(id); }) && id) Q_EMIT said(QStringLiteral("Only drums, cams and gears go round, so only they can be drawn round"));
}

void Canvas::castSelected() {
    PartId made = 0;
    const PartId id = selected_;
    edit([&](Document &d) {
        if (const Part *p = d.part(id); p && p->kind == Kind::Cast) {
            made = p->left.front().id;
            return d.melt(id);
        }
        const auto at = d.sculpture(id) ? std::optional(Where{{id, 0}, 0}) : d.find(id);
        return at && (made = d.cast(*at)) != 0;
    });
    if (made) select(made);
}

void Canvas::unbelt(PartId id) {
    edit([id](Document &d) {
        Sculpture *s = d.sculpture(id);
        if (!s || !s->belt) return false;
        s->belt = 0;
        return true;
    });
}

QString Canvas::driverOf(PartId id) const {
    const Sculpture *s = doc_.sculpture(id);
    if (!s || !s->belt) return {};
    const Part *p = doc_.part(s->belt);
    return p ? QStringLiteral("the ") + nameOf(*p) : QStringLiteral("another foot");
}

void Canvas::shiftSelected(int by) {
    PartId now = 0;
    const PartId id = selected_;
    if (!edit([&](Document &d) { return (now = d.shift(id, by)) != 0; })) {
        if (doc_.part(id)) Q_EMIT said(by > 0 ? QStringLiteral("It is at the top already") : QStringLiteral("It is at the bottom already"));
        return;
    }
    select(now);
}

void Canvas::step(int by) {
    const auto at = doc_.find(selected_);
    if (!at) return;
    const Stack *s = doc_.stack(at->in);
    const int i = at->index + by;
    if (i >= 0 && i < int(s->size())) select((*s)[size_t(i)].id);
}

// ---- Where things are

double Canvas::floorTurns() const {
    if (held_) return *held_;
    return player_ ? player_->turnsAt(drawing_ ? drawAt_ : realTime().steadyNs()) : 0;
}

void Canvas::rebuild() {
    seen_.clear();
    const double t = floorTurns();
    const std::vector<Drive> turning = drives(doc_, t);
    for (size_t i = 0; i < doc_.sculptures.size(); ++i) {
        const Sculpture &s = doc_.sculptures[i];
        Seen e;
        e.s = &s;
        e.origin = {s.x, s.y};
        e.drive = turning[i];
        e.st = stand(s, e.drive.flow);
        seen_ << e;
    }
    std::stable_sort(seen_.begin(), seen_.end(), [](const Seen &a, const Seen &b) { return a.origin.y() < b.origin.y(); });
}

const Placed *Canvas::placed(PartId id, QPointF *origin) const {
    for (const Seen &e : seen_)
        for (const Placed &pl : e.st.parts)
            if (pl.part->id == id) {
                if (origin) *origin = e.origin;
                return &pl;
            }
    return nullptr;
}

Flow Canvas::flowAt(PartId id) const {
    const Placed *pl = placed(id);
    return pl ? pl->flow : Flow{};
}

QPointF Canvas::partCentre(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    QPointF o;
    const Placed *pl = placed(id, &o);
    if (pl && pl->part->kind == Kind::Cast) return toScreen(tag(*pl, o).center());
    return pl ? toScreen(o + pl->at + QPointF(pl->r * 0.55, -form::centre(*pl->part))) : QPointF();
}

QPointF Canvas::holeAt(PartId drum, int hole) const {
    const_cast<Canvas *>(this)->rebuild();
    QPointF o;
    const Placed *pl = placed(drum, &o);
    if (!pl || pl->part->kind != Kind::Drum || hole < 0 || hole >= pl->part->pegs.size()) return {};
    return toScreen(holeOf(*pl, o, pl->flow.turns - double(hole) / double(pl->part->pegs.size())));
}

QPointF Canvas::seatAt(const Where &w) const {
    const_cast<Canvas *>(this)->rebuild();
    const Stack *s = const_cast<Document &>(doc_).stack(w.in);
    if (!s) return {};
    if (w.index < int(s->size())) {
        QPointF o;
        const Placed *pl = placed((*s)[size_t(w.index)].id, &o);
        return toScreen(o + pl->at);
    }
    for (const Seen &e : seen_)
        if (e.st.tops.contains(stackKey(w.in))) return toScreen(e.origin + e.st.tops.value(stackKey(w.in)));
    return {};
}

// ---- Belts

const Canvas::Seen *Canvas::seen(PartId id) const {
    for (const Seen &e : seen_) if (e.s->id == id) return &e;
    return nullptr;
}

static constexpr double kNeck = form::footRadius * 0.8;           // belts run to the upper step of a foot, clear of its mark

Wheel Canvas::driven(const Seen &e) { return {e.origin - QPointF(0, form::footHeight * 0.78), kNeck}; }

std::optional<Wheel> Canvas::driving(PartId id) const {
    QPointF o;
    if (const Placed *pl = placed(id, &o)) return Wheel{o + pl->at - QPointF(0, form::centre(*pl->part)), pl->r};
    if (const Seen *e = seen(id)) return Wheel{e->origin - QPointF(0, form::footHeight * 0.78), kNeck};
    return {};
}

std::optional<QPointF> Canvas::pulley() const {
    const Sculpture *s = doc_.sculpture(doc_.sculptureOf(selected_));
    if (!selected_ || !s || !s->foot) return {};                    // what lies loose turns nothing
    const auto w = driving(selected_);
    if (!w) return {};
    return w->centre - QPointF((s->id == selected_ ? form::footRadius : w->r) + 22, 0);
}

QPointF Canvas::pulleyAt(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    const auto at = id == selected_ ? pulley() : std::nullopt;
    return at ? toScreen(*at) : QPointF();
}

QPointF Canvas::beltAt(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    const Seen *e = seen(id);
    const auto from = e && e->s->belt ? driving(e->s->belt) : std::nullopt;
    return from ? toScreen(beltRun(*from, driven(*e)).pointAt(0.6)) : QPointF();
}

QPointF Canvas::footAt(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    const Seen *e = seen(id);
    return e ? toScreen(e->origin - QPointF(form::footRadius * 0.7, form::footHeight * 0.3)) : QPointF();
}

void Canvas::aimBelt(QPointF screen) {
    carryAt_ = toWorld(screen);
    beltTo_ = 0;
    const PartId over = hitTest(screen).sculpture;
    const Sculpture *s = doc_.sculpture(over);
    const PartId home = doc_.sculptureOf(beltFrom_);
    if (s && s->foot && over != home) {
        Document scratch = doc_;
        if (scratch.belt(beltFrom_, over)) {
            beltTo_ = over;
            Q_EMIT said(QStringLiteral("Let go to belt it to this foot. The sculpture will turn as if it stood on what drives it"));
        } else Q_EMIT said(QStringLiteral("That sculpture already drives this one, and belts cannot run in a ring"));
    } else if (over == home) Q_EMIT said(QStringLiteral("Take the belt to the foot of another sculpture"));
    else if (over) Q_EMIT said(QStringLiteral("These parts have no foot for a belt to go round"));
    else Q_EMIT said(beltOf_ ? QStringLiteral("Let go here to take the belt off. The foot will turn with the floor again")
                             : QStringLiteral("Take the belt to the foot of another sculpture"));
}

void Canvas::dropBelt() {
    const PartId from = beltFrom_, of = beltOf_, to = beltTo_;
    const bool offered = to || (hitTest(lastAt_).sculpture == 0);
    cancel();
    if (!offered || (!of && !to)) return;                            // let go somewhere it cannot go: it springs back
    const bool made = edit([&](Document &d) {
        if (Sculpture *s = d.sculpture(of)) s->belt = 0;
        return !to || d.belt(from, to);
    });
    if (made) select(to ? to : of);
}

void Canvas::drawBelts(QPainter &p) {
    for (const Seen &e : std::as_const(seen_)) {
        if (!e.s->belt || (grab_ == Grab::Belt && beltOf_ == e.s->id)) continue;
        const auto from = driving(e.s->belt);
        if (!from) continue;
        const bool lit = selected_ == e.s->id || selected_ == e.s->belt || (hover_.what == Hit::Belt && hover_.sculpture == e.s->id && grab_ == Grab::None);
        drawBelt(p, *from, driven(e), e.drive.flow.turns, lit);
    }
}

void Canvas::drawBeltInHand(QPainter &p) {
    if (grab_ == Grab::Belt) {
        const auto from = driving(beltFrom_);
        if (!from) return;
        for (const Seen &e : std::as_const(seen_)) {
            if (!e.s->foot || e.s->id == doc_.sculptureOf(beltFrom_)) continue;
            const bool chosen = beltTo_ == e.s->id;
            p.setPen(QPen(chosen ? paint::accent : QColor(0, 0, 0, 70), chosen ? 2.4 : 1, chosen ? Qt::SolidLine : Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(e.origin.x() - form::footRadius - 6, e.origin.y() - form::footHeight - 6, 2 * form::footRadius + 12, form::footHeight + 12));
        }
        const Seen *to = beltTo_ ? seen(beltTo_) : nullptr;
        drawBelt(p, *from, to ? driven(*to) : Wheel{carryAt_, 0}, 0, true);
    } else if (const auto at = pulley()) {
        const auto w = driving(selected_);
        p.setPen(QPen(paint::others, 1.6));
        p.drawLine(*at + QPointF(6, 0), w->centre - QPointF(w->r, 0));
        const bool hot = hover_.what == Hit::Pulley;
        p.setBrush(hot ? paint::others : QColor(Qt::white));
        p.drawEllipse(*at, 6, 6);
        p.setBrush(hot ? QColor(Qt::white) : paint::others);
        p.drawEllipse(*at, 1.6, 1.6);
    }
}

QPointF Canvas::rackTile(const QString &name) const {
    for (const Tile &t : tiles_) if (t.name == name) return t.rect.center();
    return {};
}

void Canvas::fit() {
    rebuild();
    QRectF all;
    for (const Seen &e : seen_) all |= QRectF(e.origin.x() - e.st.left - 20, e.origin.y() + e.st.top - 30, e.st.left + e.st.right + 40, -e.st.top + 60);
    const double w = width() - kRack, h = height();
    if (all.isEmpty() || w < 50 || h < 50) {
        zoom_ = 1;
        pan_ = {kRack + w / 2, h * 0.75};
    } else {
        zoom_ = std::clamp(std::min((w - 80) / all.width(), (h - 70) / all.height()), 0.25, 1.5);
        pan_ = QPointF(kRack + w / 2, h / 2) - all.center() * zoom_;
    }
    update();
}

void Canvas::zoomBy(double f) {
    const QPointF c(kRack + (width() - kRack) / 2.0, height() / 2.0), world = toWorld(c);
    zoom_ = std::clamp(zoom_ * f, 0.25, 4.0);
    pan_ = c - world * zoom_;
    update();
}

QString Canvas::nameOf(const Part &p) const {
    switch (p.kind) {
    case Kind::Drum: return QStringLiteral("%1 drum").arg(QLatin1String(material(p.sound).name));
    case Kind::Cam: return camName(p.cam) + QStringLiteral(" cam");
    case Kind::Gear: return p.gear == GearKind::Ratio ? QStringLiteral("gear") : p.gear == GearKind::Back ? QStringLiteral("back gear") : gearName(p.gear);
    case Kind::Yoke: return QStringLiteral("yoke");
    case Kind::Landing: return QStringLiteral("landing");
    case Kind::Gate: return QStringLiteral("gate");
    case Kind::Cast: return QStringLiteral("casting %1").arg(mouldName(p.mould));
    }
    return {};
}

QString Canvas::nameAt(const StackRef &ref, int index) const {
    const Stack *s = const_cast<Document &>(doc_).stack(ref);
    if (s && index >= 0 && index < int(s->size())) return QStringLiteral("the ") + nameOf((*s)[size_t(index)]);
    if (const Part *in = doc_.part(ref.owner); index < 0 && in && in->kind == Kind::Cast) return QStringLiteral("the frame");
    if (index < 0) return ref.side ? QStringLiteral("the arm") : doc_.sculpture(ref.owner) && doc_.sculpture(ref.owner)->foot ? QStringLiteral("the foot") : QString();
    return {};
}

// ---- Pointing

// The handle that sets how long a drum rings: at its top left, or on the hub of a round one.
static QPointF ringHandle(const Placed &pl) { return pl.part->round ? QPointF(-form::hub(*pl.part), -pl.r) : QPointF(-pl.r - 7, -pl.h); }

Canvas::Hit Canvas::hitTest(QPointF screen) const {
    Hit hit;
    if (screen.x() < kRack) {
        for (int i = 0; i < tiles_.size(); ++i)
            if (tiles_[i].rect.contains(screen)) { hit.what = Hit::Tile; hit.tile = i; }
        return hit;
    }
    const QPointF w = toWorld(screen);
    const double near = 6 / std::max(zoom_, 0.5);
    // The handles of the selected drum come first: they stick out past its edge.
    if (const Part *sel = doc_.part(selected_); sel && sel->kind == Kind::Drum) {
        QPointF o;
        if (const Placed *pl = placed(selected_, &o)) {
            const QPointF axis = o + pl->at;
            if (QLineF(w, axis + QPointF(pl->r + 7, -pl->h / 2)).length() < near + 1) return {Hit::Width, doc_.sculptureOf(selected_), selected_, -1, -1};
            if (QLineF(w, axis + ringHandle(*pl)).length() < near + 1) return {Hit::Height, doc_.sculptureOf(selected_), selected_, -1, -1};
        }
    }
    if (const auto at = ear(); at && QLineF(w, *at).length() < near + 2) return {Hit::Ear, doc_.sculptureOf(selected_), selected_, -1, -1};
    if (const auto at = pulley(); at && QLineF(w, *at).length() < near + 2)
        return {Hit::Pulley, doc_.sculptureOf(selected_), doc_.part(selected_) ? selected_ : 0, -1, -1};
    // The topmost thing under the pointer. Later in the list is nearer the eye.
    for (int si = int(seen_.size()) - 1; si >= 0 && hit.what == Hit::Nothing; --si) {
        const Seen &e = seen_[si];
        for (int i = int(e.st.parts.size()) - 1; i >= 0; --i) {
            const Placed &pl = e.st.parts[i];
            if (ghosts_.contains(pl.part->id)) continue;
            if (silhouette(pl, e.origin, 1).contains(w)) { hit = {Hit::PartBody, e.s->id, pl.part->id, -1, -1}; break; }
        }
        if (hit.what != Hit::Nothing || !e.s->foot) continue;
        if (QLineF(w, e.origin - QPointF(0, form::footHeight * 0.28)).length() < 7) hit = {Hit::Mark, e.s->id, 0, -1, -1};
        else if (QRectF(e.origin.x() - form::footRadius, e.origin.y() - form::footHeight - 6, 2 * form::footRadius, form::footHeight + 10).contains(w))
            hit = {Hit::Foot, e.s->id, 0, -1, -1};
    }
    // A hole or a peg near the pointer, on the drum under it or on one whose pegs stick out beside it.
    double best = near;
    for (const Seen &e : seen_)
        for (const Placed &pl : e.st.parts) {
            if (pl.part->kind != Kind::Drum || ghosts_.contains(pl.part->id)) continue;
            if (hit.what == Hit::PartBody && hit.part != pl.part->id) continue;
            if (hit.what != Hit::PartBody && hit.what != Hit::Nothing) continue;
            const int n = int(pl.part->pegs.size());
            for (int k = 0; k < n; ++k) {
                const double a = pl.flow.turns - double(k) / n, half = pegOf(pl, pl.part->pegs[k]) / 2, turn = pl.part->round ? 2 * std::numbers::pi * a : 0;
                // From the middle of the peg to the pointer, along the peg and across it.
                const QPointF off = w - holeOf(pl, e.origin, a);
                const double along = off.x() * std::sin(turn) - off.y() * std::cos(turn), side = off.x() * std::cos(turn) + off.y() * std::sin(turn);
                const double d = std::hypot(side, std::max(0.0, std::fabs(along) - half));
                if (d < best && (hit.what == Hit::PartBody || pl.part->pegs[k])) {
                    best = d;
                    hit = {Hit::Hole, e.s->id, pl.part->id, k, -1};
                }
            }
        }
    if (hit.what != Hit::Nothing) return hit;
    // A belt, where it crosses open floor.
    const auto off = [&](const QLineF &l) {
        const QPointF d = l.p2() - l.p1(), v = w - l.p1();
        const double len = QPointF::dotProduct(d, d);
        return QLineF(w, l.pointAt(len > 0 ? std::clamp(QPointF::dotProduct(v, d) / len, 0.0, 1.0) : 0)).length();
    };
    for (const Seen &e : seen_) {
        const auto from = e.s->belt ? driving(e.s->belt) : std::nullopt;
        if (!from) continue;
        if (off(beltRun(*from, driven(e))) < near) return {Hit::Belt, e.s->id, 0, -1, -1};
    }
    return hit;
}

void Canvas::hover(QPointF screen) {
    rebuild();
    const Hit h = hitTest(screen);
    if (h.what != hover_.what || h.part != hover_.part || h.hole != hover_.hole || h.tile != hover_.tile || h.sculpture != hover_.sculpture) update();
    hover_ = h;
    switch (h.what) {
    case Hit::Tile:
        setCursor(Qt::OpenHandCursor);
        Q_EMIT said(tiles_[h.tile].foot ? QStringLiteral("Foot. Drag it onto the floor to start a new sculpture. It turns once every four beats")
                                         : describe(tiles_[h.tile].proto) + QStringLiteral(". Drag it onto a sculpture"));
        break;
    case Hit::PartBody:
        setCursor(Qt::OpenHandCursor);
        Q_EMIT said(describe(*doc_.part(h.part)));
        break;
    case Hit::Hole:
        setCursor(Qt::PointingHandCursor);
        Q_EMIT said(doc_.part(h.part)->pegs.value(h.hole) ? QStringLiteral("A peg. Click to change its length: longer is louder, and after the shortest it comes out")
                                                           : QStringLiteral("An empty hole. Click to plug a peg in"));
        break;
    case Hit::Width: setCursor(Qt::SizeHorCursor); Q_EMIT said(QStringLiteral("Drag to make the drum wider, and lower, or narrower, and higher")); break;
    case Hit::Height:
        if (doc_.part(h.part)->round) { setCursor(Qt::SizeHorCursor); Q_EMIT said(QStringLiteral("Drag towards the middle to deepen the band, so the drum rings longer, or outwards for shorter")); break; }
        setCursor(Qt::SizeVerCursor); Q_EMIT said(QStringLiteral("Drag to make the drum taller, so it rings longer, or shorter")); break;
    case Hit::Mark: setCursor(Qt::PointingHandCursor); Q_EMIT said(QStringLiteral("Click to put the brake on or take it off. A braked sculpture stands still and silent")); break;
    case Hit::Foot: setCursor(Qt::SizeAllCursor); Q_EMIT said(QStringLiteral("The foot. Drag to move the sculpture: left and right on the floor is left and right in the sound")); break;
    case Hit::Pulley: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("Drag a belt from here to the foot of another sculpture, and this will turn it")); break;
    case Hit::Ear: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("Drag from here to a drum, and the gate will hear it. Drag to one that it hears already to stop")); break;
    case Hit::Belt: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("A belt from %1. Drag it to another foot, or to open floor to take it off").arg(driverOf(h.sculpture))); break;
    case Hit::Nothing: unsetCursor(); Q_EMIT said({}); break;
    }
}

void Canvas::mousePressEvent(QMouseEvent *ev) {
    setFocus();
    if (ev->button() != Qt::LeftButton && ev->button() != Qt::MiddleButton) return;
    rebuild();
    pressAt_ = lastAt_ = ev->position();
    pressMods_ = ev->modifiers();
    moved_ = false;
    pressed_ = ev->button() == Qt::MiddleButton ? Hit{} : hitTest(ev->position());
    endGesture();
    switch (pressed_.what) {
    case Hit::Nothing: grab_ = Grab::Pan; break;
    case Hit::Width:
    case Hit::Height: {
        const Placed *pl = placed(pressed_.part);
        grab_ = pressed_.what == Hit::Width ? Grab::Width : Grab::Height;
        startValue_ = pressed_.what == Hit::Width ? pl->r : pl->part->round ? form::hub(*pl->part) : pl->h;
        break;
    }
    default: grab_ = Grab::Press;
    }
}

void Canvas::beginCarry(QMouseEvent *ev) {
    carried_ = Sculpture{};
    carried_.foot = false;
    ghosts_.clear();
    fromRack_ = newFoot_ = alone_ = copy_ = false;
    grabOffset_ = {};
    if (pressed_.what == Hit::Tile) {
        const Tile &t = tiles_[pressed_.tile];
        fromRack_ = true;
        newFoot_ = t.foot;
        carried_.foot = t.foot;
        if (!t.foot) carried_.stack = {t.proto};
        grabOffset_ = QPointF(0, t.foot ? -form::footHeight / 2 : -form::height(t.proto) / 2);
    } else {
        alone_ = (ev->modifiers() | pressMods_) & Qt::ShiftModifier;
        copy_ = (ev->modifiers() | pressMods_) & Qt::AltModifier;
        Document scratch = doc_;
        if (!scratch.take(pressed_.part, alone_, &carried_.stack)) { grab_ = Grab::None; return; }
        if (!copy_) collect(carried_.stack, &ghosts_);
        QPointF o;
        if (const Placed *pl = placed(pressed_.part, &o)) grabOffset_ = toWorld(pressAt_) - (o + pl->at);
    }
    grab_ = Grab::Carry;
    setCursor(Qt::ClosedHandCursor);
}

void Canvas::aim(QPointF screen) {
    carryAt_ = toWorld(screen) - grabOffset_;
    carried_.x = carryAt_.x();
    carried_.y = carryAt_.y();
    toRack_ = screen.x() < kRack;
    seats_.clear();
    target_.reset();
    if (newFoot_ || toRack_) {
        Q_EMIT said(toRack_ ? (fromRack_ ? QStringLiteral("Let go to leave it on the rack") : QStringLiteral("Let go here to take it off the floor"))
                            : QStringLiteral("Let go to stand a new foot here"));
        return;
    }
    const std::optional<Where> src = fromRack_ || copy_ ? std::nullopt : doc_.find(pressed_.part);
    const bool framing = fromRack_ && carried_.stack.front().kind == Kind::Cast;
    const auto from = src ? doc_.castsAround(src->in) : QList<QPair<PartId, int>>();
    for (const Seen &e : seen_)
        for (auto it = e.st.tops.cbegin(); it != e.st.tops.cend(); ++it) {
            const StackRef ref = refOf(it.key());
            if (ghosts_.contains(ref.owner)) continue;
            const Stack *s = doc_.stack(ref);
            if (!s) continue;
            if (!doc_.fits(ref, carried_.stack)) continue;
            // From one casting to another of the same mould is from a place to itself.
            bool twin = false;
            for (const auto &[id, mould] : doc_.castsAround(ref)) for (const auto &[id2, mould2] : from) twin |= mould == mould2 && id != id2;
            if (twin) continue;
            const int n = int(s->size());
            for (int i = 0; i <= n - (framing ? 1 : 0); ++i) {
                if (src && src->in == ref && (alone_ ? (i == src->index || i == src->index + 1) : i >= src->index)) continue;
                QPointF at = e.origin + it.value();
                if (i < n) {
                    const Placed *pl = placed((*s)[size_t(i)].id);
                    if (!pl) continue;
                    at = e.origin + pl->at;
                }
                seats_ << Seat{{ref, i}, at};
            }
        }
    double best = 1e9;
    for (const Seat &s : std::as_const(seats_)) {
        const QPointF d = s.at - carryAt_;
        const double dist = std::hypot(d.x(), d.y() * 1.5);
        if (std::fabs(d.x()) < 48 && std::fabs(d.y()) < 30 && dist < best) { best = dist; target_ = s; }
    }
    if (framing) {
        Q_EMIT said(target_ ? QStringLiteral("Let go to make a casting of %1 and everything on it").arg(nameAt(target_->where.in, target_->where.index))
                            : QStringLiteral("Hold it at the foot of a part. That part, and everything on it, will become a casting"));
        return;
    }
    if (target_) {
        const QString below = nameAt(target_->where.in, target_->where.index - 1), above = nameAt(target_->where.in, target_->where.index);
        const Kind k = carried_.stack.front().kind;
        const QString follows = k == Kind::Gear ? QStringLiteral(" It will bend time for everything above it") : k == Kind::Gate ? QStringLiteral(" It will let through the notes above it, or not") : k == Kind::Cam ? QStringLiteral(" Everything above it will follow") : k == Kind::Landing ? QStringLiteral(" Everything above it will turn as if it stood lower down, free of what is just below") : QString();
        const auto around = doc_.castsAround(target_->where.in);
        const QString also = around.isEmpty() ? follows : follows + QStringLiteral(" Every casting %1 will have it").arg(mouldName(around.front().second));
        if (above.isEmpty()) Q_EMIT said(QStringLiteral("Let go to stand it on %1.").arg(below.isEmpty() ? QStringLiteral("the floor") : below) + also);
        else if (below.isEmpty()) Q_EMIT said(QStringLiteral("Let go to slip it under %1.").arg(above) + also);
        else Q_EMIT said(QStringLiteral("Let go to slip it between %1 and %2.").arg(below, above) + also);
    } else Q_EMIT said(QStringLiteral("Let go to leave it on the floor, where it will not turn. Hold it over a sculpture to stack it"));
}

void Canvas::drop() {
    PartId made = 0;
    const auto src = fromRack_ || copy_ ? std::nullopt : doc_.find(pressed_.part);
    const PartId source = pressed_.part;
    const bool fromRack = fromRack_, copy = copy_, alone = alone_, newFoot = newFoot_, toRack = toRack_;
    const std::optional<Seat> target = target_;
    const QPointF at = carryAt_;
    Stack fresh = carried_.stack;
    cancel();
    if (toRack && fromRack) return;
    if (fromRack && !newFoot && fresh.front().kind == Kind::Cast) {
        if (target) edit([&](Document &d) { return (made = d.cast(target->where)) != 0; });
        if (made) select(made);
        return;
    }
    edit([&](Document &d) {
        if (newFoot) {
            made = d.stand({}, at.x(), std::clamp(at.y() + form::footHeight, -10.0, 900.0), true);
            return made != 0;
        }
        Stack parts;
        if (fromRack || copy) {
            parts = std::move(fresh);
            d.renumber(parts);
        } else if (!d.take(source, alone, &parts)) return false;
        if (toRack) return true;
        made = parts.front().id;
        if (target) {
            Where w = target->where;
            if (src && alone && src->in == w.in && w.index > src->index) --w.index;
            return d.insert(w, std::move(parts));
        }
        return d.stand(std::move(parts), at.x(), std::clamp(at.y(), -10.0, 900.0), false) != 0;
    });
    if (made) select(made);
}

void Canvas::cancel() {
    if (grab_ == Grab::Carry || grab_ == Grab::Belt || grab_ == Grab::Ear) unsetCursor();
    grab_ = Grab::None;
    ghosts_.clear();
    beltFrom_ = beltOf_ = beltTo_ = earTo_ = 0;
    seats_.clear();
    target_.reset();
    carried_ = Sculpture{};
    toRack_ = false;
    update();
}

void Canvas::mouseMoveEvent(QMouseEvent *ev) {
    const QPointF at = ev->position(), delta = at - lastAt_;
    lastAt_ = at;
    if (grab_ == Grab::None) { hover(at); return; }
    if (!moved_ && QLineF(at, pressAt_).length() < 5) return;
    rebuild();
    if (!moved_) {
        moved_ = true;
        if (grab_ == Grab::Press) {
            if (pressed_.what == Hit::Foot || pressed_.what == Hit::Mark) {
                grab_ = Grab::Sculpture;
                const Sculpture *s = doc_.sculpture(pressed_.sculpture);
                startPos_ = {s->x, s->y};
            } else if (pressed_.what == Hit::Pulley || pressed_.what == Hit::Belt) {
                beltOf_ = pressed_.what == Hit::Belt ? pressed_.sculpture : 0;
                beltFrom_ = beltOf_ ? doc_.sculpture(beltOf_)->belt : selected_;
                grab_ = Grab::Belt;
                setCursor(Qt::ClosedHandCursor);
            } else if (pressed_.what == Hit::Ear) {
                grab_ = Grab::Ear;
                setCursor(Qt::ClosedHandCursor);
            } else beginCarry(ev);
        }
    }
    const QPointF moved = (at - pressAt_) / zoom_;
    switch (grab_) {
    case Grab::Pan: pan_ += delta; break;
    case Grab::Sculpture:
        edit([&](Document &d) {
            Sculpture *s = d.sculpture(pressed_.sculpture);
            if (!s) return false;
            s->x = startPos_.x() + moved.x();
            s->y = std::clamp(startPos_.y() + moved.y(), -10.0, 900.0);
            return true;
        }, QStringLiteral("move"));
        break;
    case Grab::Width:
        edit([&](Document &d) {
            Part *p = d.part(pressed_.part);
            if (!p) return false;
            p->pitch = form::pitchAt(startValue_ + moved.x());
            tidy(*p);
            return true;
        }, QStringLiteral("width"));
        Q_EMIT said(QStringLiteral("%1 semitones from its home note").arg(doc_.part(pressed_.part)->pitch));
        break;
    case Grab::Height:
        edit([&](Document &d) {
            Part *p = d.part(pressed_.part);
            if (!p) return false;
            p->ring = std::round((p->round ? form::ringAtHub(startValue_ - moved.x(), form::radius(*p)) : form::ringAt(startValue_ - moved.y())) * 100) / 100;
            tidy(*p);
            return true;
        }, QStringLiteral("height"));
        Q_EMIT said(QStringLiteral("Rings for %1 s").arg(doc_.part(pressed_.part)->ring, 0, 'f', 2));
        break;
    case Grab::Carry: aim(at); break;
    case Grab::Belt: aimBelt(at); break;
    case Grab::Ear: aimEar(at); break;
    default: break;
    }
    update();
}

void Canvas::mouseReleaseEvent(QMouseEvent *ev) {
    const Grab was = grab_;
    if (was == Grab::Carry) { drop(); hover(ev->position()); return; }
    if (was == Grab::Belt) { lastAt_ = ev->position(); rebuild(); aimBelt(lastAt_); dropBelt(); hover(ev->position()); return; }
    if (was == Grab::Ear) {
        const PartId gate = pressed_.part, to = earTo_;
        cancel();
        if (to) edit([&](Document &d) { return d.hear(gate, to); });
        hover(ev->position());
        return;
    }
    grab_ = Grab::None;
    endGesture();
    if (!moved_) {
        switch (pressed_.what) {
        case Hit::Nothing: select(0); break;
        case Hit::PartBody: select(pressed_.part); break;
        case Hit::Foot:
        case Hit::Belt: select(pressed_.sculpture); break;
        case Hit::Mark: select(pressed_.sculpture); toggleBrake(); break;
        case Hit::Hole:
            select(pressed_.part);
            edit([&](Document &d) {
                Part *p = d.part(pressed_.part);
                if (!p || pressed_.hole >= p->pegs.size()) return false;
                p->pegs[pressed_.hole] = nextPeg(p->pegs[pressed_.hole]);
                return true;
            });
            break;
        default: break;
        }
    }
    hover(ev->position());
    update();
}

void Canvas::leaveEvent(QEvent *) {
    if (grab_ == Grab::None) { hover_ = {}; Q_EMIT said({}); update(); }
}

void Canvas::wheelEvent(QWheelEvent *ev) {
    if (!ev->pixelDelta().isNull() && !(ev->modifiers() & Qt::ControlModifier)) pan_ += ev->pixelDelta();
    else {
        const QPointF c = ev->position(), world = toWorld(c);
        zoom_ = std::clamp(zoom_ * std::pow(1.0015, ev->angleDelta().y()), 0.25, 4.0);
        pan_ = c - world * zoom_;
    }
    update();
}

bool Canvas::event(QEvent *ev) {
    if (ev->type() == QEvent::NativeGesture) {
        auto *g = static_cast<QNativeGestureEvent *>(ev);
        if (g->gestureType() == Qt::ZoomNativeGesture) {
            const QPointF c = g->position(), world = toWorld(c);
            zoom_ = std::clamp(zoom_ * (1 + g->value()), 0.25, 4.0);
            pan_ = c - world * zoom_;
            update();
            return true;
        }
    }
    return QWidget::event(ev);
}

void Canvas::keyPressEvent(QKeyEvent *ev) {
    switch (ev->key()) {
    case Qt::Key_Escape:
        if (grab_ != Grab::None) cancel();
        else select(0);
        break;
    case Qt::Key_Backspace:
    case Qt::Key_Delete: removeSelected(); break;
    case Qt::Key_Up: step(1); break;
    case Qt::Key_Down: step(-1); break;
    default: QWidget::keyPressEvent(ev);
    }
}

// ---- Drawing

void Canvas::takeCues(qint64 now) {
    if (!player_ || held_) return;
    pending_ << player_->takeCues();
    if (!player_->running()) { pending_.clear(); heard_.clear(); }
    for (auto it = pending_.begin(); it != pending_.end();) {
        if (it->onsetNs > now) { ++it; continue; }
        Anim &a = anims_[it->drum];
        if (a.holes.size() <= it->hole) a.holes.resize(it->hole + 1);
        a.holes[it->hole] = it->onsetNs;
        a.struck = it->onsetNs;
        a.strength = it->strength * float(it->peg) / kLong;
        heard_[it->drum] = player_->turnsAt(it->onsetNs);
        it = pending_.erase(it);
    }
    anims_.removeIf([now](auto it) { return now - it.value().struck > qint64(kTwangMs + 60) * kMs; });
}

// ---- What gates hear

QList<PartId> Canvas::drums() const {
    QList<PartId> out;
    const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { if (p.kind == Kind::Drum) out << p.id; all(p.left); all(p.right); } };
    for (const Sculpture &s : doc_.sculptures) all(s.stack);
    return out;
}

QString Canvas::drumName(PartId id) const {
    const Part *me = doc_.part(id);
    if (!me) return {};
    int same = 0, mine = 0;
    for (PartId d : drums()) if (doc_.part(d)->sound == me->sound) { ++same; if (d == id) mine = same; }
    return same > 1 ? QStringLiteral("%1 %2").arg(me->sound).arg(mine) : me->sound;
}

std::optional<QPointF> Canvas::ear() const {
    const Part *p = doc_.part(selected_);
    QPointF o;
    const Placed *pl = p && p->kind == Kind::Gate ? placed(selected_, &o) : nullptr;
    if (!pl) return {};
    return o + pl->at + QPointF(pl->r + 16, -pl->h / 2);
}

QPointF Canvas::earAt(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    const auto at = id == selected_ ? ear() : std::nullopt;
    return at ? toScreen(*at) : QPointF();
}

void Canvas::aimEar(QPointF screen) {
    carryAt_ = toWorld(screen);
    const Part *over = doc_.part(hitTest(screen).part);
    earTo_ = over && over->kind == Kind::Drum ? over->id : 0;
    if (!earTo_) Q_EMIT said(QStringLiteral("Take it to a drum, on this sculpture or any other"));
    else if (doc_.part(selected_)->hears.contains(earTo_)) Q_EMIT said(QStringLiteral("Let go, and the gate will no longer hear the %1").arg(drumName(earTo_)));
    else Q_EMIT said(QStringLiteral("Let go, and the gate will hear the %1").arg(drumName(earTo_)));
}

// What has sounded by the moment drawn. While it runs, that is what was heard; a moment held still is played up to, silently.
bool Canvas::openNow(const Part &g) {
    if (g.hears.isEmpty()) return true;
    if (held_ && player_ && (heldFor_ != doc_ || heardTo_ != *held_)) {
        heard_.clear();
        std::vector<Note> notesHere;
        const double step = 1.0 / 256;
        const int n = int(std::min(*held_, 512.0) / step);
        for (int i = 0; i <= n; ++i) { notesHere.clear(); notes(doc_, i * step, std::min(*held_, (i + 1) * step), i == 0, player_->registry(), &notesHere, &heard_); }
        heldFor_ = doc_;
        heardTo_ = *held_;
    }
    const double now = floorTurns(), within = std::max(double(g.a) / g.b, 1.0 / 24);      // long enough to see
    bool heard = false;
    for (PartId id : g.hears) if (const auto it = heard_.constFind(id); it != heard_.cend()) heard |= now >= *it && now - *it <= within;
    return heard != g.unless;
}

QString Canvas::gateText(const Part &g) const {
    if (g.hears.isEmpty()) return QStringLiteral("hears no drum yet");
    QStringList names;
    for (PartId id : g.hears) names << drumName(id);
    return (g.unless ? QStringLiteral("unless ") : QStringLiteral("when ")) + names.join(QStringLiteral(" or "))
        + (g.a ? QStringLiteral(" in last %1/%2").arg(g.a).arg(g.b) : QStringLiteral(" now"));
}

// A dotted line from each gate to what it hears. It lights up as that sounds.
void Canvas::drawEars(QPainter &p, qint64 now) {
    for (const Seen &e : std::as_const(seen_))
        for (const Placed &g : e.st.parts) {
            if (g.part->kind != Kind::Gate || ghosts_.contains(g.part->id)) continue;
            for (PartId id : g.part->hears) {
                QPointF o;
                const Placed *d = placed(id, &o);
                if (!d) continue;
                const QPointF from = e.origin + g.at - QPointF(0, g.h / 2), to = o + d->at - QPointF(0, form::centre(*d->part));
                QPolygonF run;
                QPointF end;
                if (std::fabs(from.x() - to.x()) < 1) {              // on one pole: round the outside, at the left
                    double out = std::max(g.r, d->r);
                    for (const Placed &q : e.st.parts) if (std::fabs(e.origin.x() + q.at.x() - from.x()) < 1 && q.at.y() <= std::max(g.at.y(), d->at.y()) && q.at.y() >= std::min(g.at.y(), d->at.y())) out = std::max(out, q.r);
                    end = to - QPointF(d->r, 0);
                    run << from - QPointF(g.r, 0);
                    run << QPointF(from.x() - out - 12, from.y()) << QPointF(from.x() - out - 12, to.y()) << end;
                } else {
                    const double side = to.x() > from.x() ? 1 : -1;
                    end = to - QPointF(side * d->r, 0);
                    run << from + QPointF(side * g.r, 0) << end;
                }
                const auto a = anims_.constFind(id);
                const double lit = a == anims_.constEnd() ? 0 : std::max(0.0, 1 - double(now - a->struck) / (kFlashMs * kMs));
                const QColor c = selected_ == g.part->id || selected_ == id ? paint::accent : paint::others;
                p.setPen(Qt::NoPen);
                p.setBrush(c);
                // Dots, as one lot of small squares, which swell as the drum sounds. This is drawn at every frame, and any pen along the whole line,
                // dashed or solid, takes many times as long.
                const double half = 0.9 + 1.1 * lit;
                QVarLengthArray<QRectF, 256> dots;
                double at = 0;
                for (int i = 1; i < run.size(); ++i) {
                    const QLineF part(run[i - 1], run[i]);
                    const double len = part.length();
                    for (; at < len && dots.size() < 1000; at += 5) dots.append(QRectF(part.pointAt(at / len) - QPointF(half, half), QSizeF(2 * half, 2 * half)));
                    at -= len;
                }
                p.drawRects(dots.constData(), int(dots.size()));
                p.drawEllipse(end, 3, 3);
            }
        }
}

void Canvas::drawEarInHand(QPainter &p) {
    const auto at = ear();
    if (!at) return;
    QPointF o;
    const Placed *g = placed(selected_, &o);
    const QPointF side = o + g->at + QPointF(g->r, -g->h / 2);
    const bool out = grab_ == Grab::Ear, hot = out || hover_.what == Hit::Ear;
    p.setPen(QPen(paint::others, 1.6));
    p.setBrush(Qt::NoBrush);
    if (out) {
        p.drawLine(side, carryAt_);
        QPointF at2;
        if (const Placed *d = earTo_ ? placed(earTo_, &at2) : nullptr) { p.setPen(QPen(paint::accent, 2.4)); p.drawPath(silhouette(*d, at2, 4)); }
    } else p.drawLine(side, *at - QPointF(6, 0));
    const QPointF c = out ? carryAt_ : *at;
    p.setPen(QPen(paint::others, 1.6));
    p.setBrush(hot ? paint::others : QColor(Qt::white));
    p.drawEllipse(c, 6, 6);
    p.setBrush(hot ? QColor(Qt::white) : paint::others);
    p.drawEllipse(c, 1.6, 1.6);
}

bool Canvas::heeded(const Part &tone) const {
    if (!player_) return true;
    for (const Seen &e : seen_)
        for (const Placed &pl : e.st.parts) {
            if (pl.part->kind != Kind::Drum) continue;
            for (const Nudge &n : pl.flow.nudges)
                if (n.from == tone.id)
                    if (const InstrumentPtr def = player_->registry().find(pl.part->sound); def && hasTone(*def, tone.control)) return true;
        }
    return false;
}

void Canvas::drawSculpture(QPainter &p, const Seen &e, qint64 now) {
    const Sculpture &s = *e.s;
    p.save();
    if (s.foot && !e.drive.turning) p.setOpacity(0.62);
    drawFoot(p, e.origin, s.braked, !s.foot, footOf(s));
    // A casting stands on the axle it is slipped onto, and has no wire of its own.
    QHash<quint64, quint64> outer;
    for (const Placed &pl : e.st.parts) if (pl.part->kind == Kind::Cast) outer.insert(stackKey({pl.part->id, 1}), stackKey(pl.in));
    const auto axle = [&](quint64 k) { while (outer.contains(k)) k = outer.value(k); return k; };
    if (s.foot)
        for (auto it = e.st.bases.cbegin(); it != e.st.bases.cend(); ++it) {         // the axles, seen wherever a lift opens a gap
            if (outer.contains(it.key())) continue;
            const QPointF base = e.origin + it.value(), top = e.origin + e.st.tops.value(it.key());
            p.setPen(QPen(paint::iron, 3.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(base, top - QPointF(0, 10));
        }
    for (const Placed &pl : e.st.parts) {
        Look look;
        // A gear is turned from below at one speed and turns what is above at another. Both show.
        look.own = pl.part->kind == Kind::Gear && !isClutch(*pl.part) ? pl.flow.turns : ownTurns(*pl.part, pl.flow);
        look.out = through(*pl.part, pl.flow).turns;
        look.ghost = ghosts_.contains(pl.part->id);
        look.still = !e.drive.turning;
        if (pl.part->kind == Kind::Gate) look.open = openNow(*pl.part);
        if (const auto a = anims_.constFind(pl.part->id); a != anims_.constEnd()) {
            look.struck = float(std::max(0.0, 1 - double(now - a->struck) / (kFlashMs * kMs))) * a->strength;
            for (qint64 t : a->holes) look.flash << float(t ? std::max(0.0, 1 - double(now - t) / (kFlashMs * kMs)) : 0);
        }
        // A storey the climb has not opened is faint, and so is anything on its arms.
        const bool open = (pl.part->kind == Kind::Landing ? through(*pl.part, pl.flow) : pl.flow).open();
        const double full = p.opacity();
        if (pl.travel > 0 && !look.ghost) {
            // How low and how high it goes on its pole. The part above sits on the top line, and does not move.
            const double x = e.origin.x() + pl.at.x(), low = e.origin.y() + pl.at.y() + pl.ride, high = low - pl.travel - pl.h;
            p.setPen(QPen(QColor(0, 0, 0, 70), 0.8, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(x - pl.r, high, 2 * pl.r, low - high));
            p.setPen(QPen(paint::ink, 1.4, Qt::SolidLine, Qt::FlatCap));
            for (const double y : {low, high}) for (const double side : {-1.0, 1.0}) p.drawLine(QPointF(x + side * pl.r, y), QPointF(x + side * (pl.r + 5), y));
        }
        if (!open) {
            if (pl.part->round) {
                QPainterPath under;
                under.addEllipse(e.origin + pl.at - QPointF(0, form::centre(*pl.part)), pl.r, pl.r);
                p.fillPath(under, paint::wall);
            } else if (pl.part->kind != Kind::Cast) p.fillRect(QRectF(e.origin.x() + pl.at.x() - pl.r, e.origin.y() + pl.at.y() - pl.h, 2 * pl.r, pl.h), paint::wall);   // no axle showing through
            p.setOpacity(full * 0.3);
        }
        drawPart(p, pl, e.origin, look);
        p.setOpacity(full);
    }
    if (s.foot)
        for (auto it = e.st.bases.cbegin(); it != e.st.bases.cend(); ++it) {
            if (outer.contains(it.key())) continue;
            const QPointF base = e.origin + it.value(), top = e.origin + e.st.tops.value(it.key()) - QPointF(0, 10);
            p.setPen(Qt::NoPen);
            p.setBrush(paint::iron);
            p.drawEllipse(top, 3.2, 3.2);
            if (std::fabs(top.y() + 10 - base.y()) < 0.5) continue;               // nothing on this stack yet
            // The wire down the front. A peg plucks it as it passes, and it shows.
            struct Bump { double y, amp; };
            QVarLengthArray<Bump, 8> bumps;
            for (const Placed &pl : e.st.parts) {
                if (axle(stackKey(pl.in)) != it.key() || pl.part->kind != Kind::Drum) continue;
                const auto a = anims_.constFind(pl.part->id);
                if (a == anims_.constEnd()) continue;
                const double t = double(now - a->struck) / 1e9;
                if (t < 0 || t > kTwangMs / 1000) continue;
                bumps.append({holeOf(pl, e.origin, 0).y(), 5.5 * a->strength * std::exp(-t / 0.09) * std::cos(2 * std::numbers::pi * 24 * t)});
            }
            // On a round part it comes down to the middle only, so that it is plain which way up now is.
            QPainterPath wire;
            const auto run = [&](double from, double to) {
                if (to <= from) return;
                wire.moveTo(top.x(), from);
                if (!bumps.isEmpty())
                    for (double y = from + 3; y < to; y += 3) {
                        double x = top.x();
                        for (const Bump &b : bumps) x += b.amp * std::exp(-std::pow((y - b.y) / 15, 2));
                        wire.lineTo(x, y);
                    }
                wire.lineTo(top.x(), to);
            };
            double from = top.y();
            for (auto part = e.st.parts.crbegin(); part != e.st.parts.crend(); ++part) {
                if (!part->part->round || axle(stackKey(part->in)) != it.key()) continue;
                const double under = e.origin.y() + part->at.y();
                run(from, under - form::centre(*part->part));
                from = under;
            }
            run(from, base.y());
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(20, 18, 15, 190), 0.9));
            p.drawPath(wire);
            p.setPen(QPen(QColor(255, 255, 255, 110), 0.5));
            p.drawPath(wire.translated(0.8, 0));
        }
    if (labels_) {
        // A few words beside each gear, clear of whatever is stacked on it.
        QFont f = p.font();
        f.setPixelSize(9);
        p.setFont(f);
        for (const Placed &pl : e.st.parts) {
            QString text = pl.part->kind == Kind::Gate ? gateText(*pl.part) : label(*pl.part);
            if (isClutch(*pl.part) && !pl.part->steps.value(frontStep(*pl.part, pl.flow))) text += QStringLiteral(" · out");
            if (isStriker(*pl.part) && !pl.flow.knock.on) text += QStringLiteral(" · no drum below");
            if (isTone(*pl.part) && !heeded(*pl.part)) text += QStringLiteral(" · no drum above has it");
            if (pl.part->kind == Kind::Cam && pl.part->cam == CamKind::Climb)
                text = (pl.part->c == 2 ? QStringLiteral("only storey %1") : QStringLiteral("up to storey %1")).arg(pl.part->steps.value(frontStep(*pl.part, pl.flow))) + (text.isEmpty() ? QString() : u'\n' + text);
            if (text.isEmpty() || ghosts_.contains(pl.part->id)) continue;
            double clear = pl.r + (pl.part->kind == Kind::Drum && pl.part->id == selected_ ? 9 : pl.part->kind == Kind::Gate && pl.part->id == selected_ ? 24 : 0);      // and of the handle
            for (const Placed &other : e.st.parts)
                if (other.in == pl.in && std::abs(other.index - pl.index) == 1) clear = std::max(clear, other.r * 0.92);
            for (const Placed &frame : e.st.parts)                                   // and outside any casting it is in
                if (frame.part->kind == Kind::Cast && contains(frame.part->left, pl.part->id)) clear = std::max(clear, frame.at.x() + frame.armRight - pl.at.x());
            const QPointF at = e.origin + pl.at + QPointF(clear + 7, -form::centre(*pl.part) + 3);
            p.setPen(QPen(QColor(0, 0, 0, 50), 0.6));
            p.drawLine(e.origin + pl.at + QPointF(pl.r + 2, -form::centre(*pl.part)), at + QPointF(-2, -3));
            // What a gate hears is on a line that may run just here.
            if (pl.part->kind == Kind::Gate) p.fillRect(QRectF(at + QPointF(-1, -9), QSizeF(p.fontMetrics().horizontalAdvance(text) + 2, 12)), paint::wall);
            p.setPen(paint::faint);
            const QStringList lines = text.split(u'\n');
            for (int i = 0; i < lines.size(); ++i) p.drawText(at + QPointF(0, (i - (lines.size() - 1) / 2.0) * 11), lines[i]);
        }
    }
    p.restore();

    // What is pointed at, and what is selected. The other castings of a selected mould are ringed too: they change with it.
    // So is the drum that knocks a selected striker, wherever that is.
    const Placed *chosen = placed(selected_);
    const PartId knocker = chosen && isStriker(*chosen->part) ? chosen->flow.knock.by : 0;
    p.setBrush(Qt::NoBrush);
    QSet<int> moulds;
    if (const auto at = doc_.find(selected_)) {
        for (const auto &[id, mould] : doc_.castsAround(at->in)) moulds.insert(mould);
        if (const Part *sel = doc_.part(selected_); sel->kind == Kind::Cast) moulds.insert(sel->mould);
    }
    for (const Placed &pl : e.st.parts) {
        const PartId id = pl.part->id;
        if ((knocker && id == knocker) || (pl.part->kind == Kind::Cast && id != selected_ && moulds.contains(pl.part->mould))) {
            p.setPen(QPen(paint::accent, 1.4, Qt::DashLine));
            p.drawPath(silhouette(pl, e.origin, 2.5));
        }
        if (id == hover_.part && grab_ == Grab::None && id != selected_) {
            p.setPen(QPen(QColor(0, 0, 0, 70), 1.2));
            p.drawPath(silhouette(pl, e.origin, 1.5));
        }
        if (id != selected_) continue;
        p.setPen(QPen(paint::accent, 1.8));
        p.drawPath(silhouette(pl, e.origin, 2.5));
        if (pl.part->kind == Kind::Drum) {
            const QPointF axis = e.origin + pl.at;
            p.setBrush(Qt::white);
            p.setPen(QPen(paint::accent, 1.4));
            p.drawEllipse(axis + QPointF(pl.r + 7, -pl.h / 2), 4, 4);
            p.drawEllipse(axis + ringHandle(pl), 4, 4);
            p.setBrush(Qt::NoBrush);
        }
    }
    if (s.foot && (selected_ == s.id || (hover_.sculpture == s.id && (hover_.what == Hit::Foot || hover_.what == Hit::Mark) && grab_ == Grab::None))) {
        p.setPen(QPen(selected_ == s.id ? paint::accent : QColor(0, 0, 0, 70), selected_ == s.id ? 1.8 : 1.2));
        Placed foot;
        Part none;
        foot.part = &none;
        foot.r = form::footRadius;
        foot.h = form::footHeight;
        none.kind = Kind::Yoke;
        p.drawPath(silhouette(foot, e.origin, 2.5));
    }
}

void Canvas::drawCarried(QPainter &p) {
    // Where it could go. The chosen place is ringed wide enough to show round whatever stands there.
    for (const Seat &s : std::as_const(seats_)) {
        const bool chosen = target_ && target_->where == s.where;
        if (!chosen && QLineF(s.at, carryAt_).length() > 150) continue;
        double r = 18;
        if (chosen) {
            r = 30;
            const Stack *stack = doc_.stack(s.where.in);
            for (int i : {s.where.index - 1, s.where.index})
                if (stack && i >= 0 && i < int(stack->size())) r = std::max(r, form::radius((*stack)[size_t(i)]) + 9);
        }
        p.setPen(QPen(chosen ? paint::accent : QColor(0, 0, 0, 60), chosen ? 2.4 : 1, chosen ? Qt::SolidLine : Qt::DashLine));
        p.setBrush(chosen ? QBrush(QColor(27, 92, 224, 40)) : QBrush(Qt::NoBrush));
        p.drawRoundedRect(QRectF(s.at.x() - r, s.at.y() - 3.5, 2 * r, 7), 3.5, 3.5);
    }
    p.save();
    const QPointF at = carryAt_;
    p.setOpacity(0.92);
    Sculpture s = carried_;
    const Standing st = stand(s, 0);
    drawFoot(p, at + QPointF(0, s.foot ? form::footHeight : 0), false, !s.foot, footOf(s));
    for (Placed pl : st.parts) {
        if (pl.part->kind == Kind::Cast && pl.part->left.empty()) pl.armLeft = pl.armRight = 40;
        drawPart(p, pl, at, Look{});
    }
    p.restore();
}

void Canvas::drawRack(QPainter &p) {
    p.fillRect(QRectF(0, 0, kRack, height()), QColor(0xe2, 0xdc, 0xcf));
    p.setPen(QPen(QColor(0, 0, 0, 40), 1));
    p.drawLine(QPointF(kRack - 0.5, 0), QPointF(kRack - 0.5, height()));
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    QString section;
    for (int i = 0; i < tiles_.size(); ++i) {
        const Tile &t = tiles_[i];
        if (t.section != section) {
            section = t.section;
            p.setPen(paint::faint);
            QFont caps = f;
            caps.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
            p.setFont(caps);
            p.drawText(QPointF(8, t.rect.top() - 5), section.toUpper());
            p.setFont(f);
        }
        const bool hot = hover_.what == Hit::Tile && hover_.tile == i && grab_ == Grab::None;
        p.setPen(Qt::NoPen);
        p.setBrush(hot ? QColor(255, 255, 255, 190) : QColor(255, 255, 255, 70));
        p.drawRoundedRect(t.rect, 5, 5);
        p.save();
        p.translate(t.rect.center().x(), t.rect.top() + 10);
        if (t.foot) {
            p.scale(0.4, 0.4);
            drawFoot(p, QPointF(0, 16), false, false, footOf(Sculpture()));
        } else {
            Placed pl;
            pl.part = &t.proto;
            pl.r = form::radius(t.proto);
            pl.h = form::height(t.proto);
            pl.flow.turns = 0.07;
            const double tall = form::seat(t.proto, pl.flow), wide = t.proto.kind == Kind::Yoke ? 110 : t.proto.kind == Kind::Cast ? 84 : 2 * pl.r + 6;
            const double scale = std::min({0.62, 17 / tall, 52 / wide});
            p.scale(scale, scale);
            pl.at = QPointF(0, tall / 2);
            pl.armLeft = pl.armRight = 40;
            Look look;
            pl.flow.knock.on = true;
            look.own = 0.07;
            look.out = 0.07;
            pl.flow.turns = 0.07;
            drawPart(p, pl, QPointF(0, 0), look);
        }
        p.restore();
        p.setPen(paint::ink);
        p.drawText(QRectF(t.rect.left(), t.rect.bottom() - 12.5, t.rect.width(), 12), Qt::AlignCenter, t.name);
    }
}

void Canvas::paintEvent(QPaintEvent *) {
    if (!fitted_ && width() > 0) { fitted_ = true; fit(); }
    const qint64 real = realTime().steadyNs();
    if (std::llabs(real - drawAt_) > 50 * kMs) drawAt_ = real;         // drawn for some other reason than the display asking
    const qint64 now = drawAt_;
    takeCues(now);
    drawing_ = true;
    rebuild();
    drawing_ = false;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), paint::wall);

    p.save();
    p.translate(pan_);
    p.scale(zoom_, zoom_);
    drawBelts(p);                                   // under the sculptures, so a belt never covers a part
    drawEars(p, now);
    for (const Seen &e : std::as_const(seen_)) drawSculpture(p, e, now);
    drawBeltInHand(p);
    drawEarInHand(p);
    if (grab_ == Grab::Carry) drawCarried(p);
    p.restore();
    // The rack only changes when it is pointed at.
    const double dpr = p.device()->devicePixelRatio();
    const QString key = QStringLiteral("%1/%2/%3").arg(height()).arg(dpr).arg(hover_.what == Hit::Tile && grab_ == Grab::None ? hover_.tile : -1);
    if (key != rackKey_) {
        rackKey_ = key;
        rack_ = QPixmap(QSize(kRack, height()) * dpr);
        rack_.setDevicePixelRatio(dpr);
        QPainter r(&rack_);
        r.setRenderHint(QPainter::Antialiasing);
        drawRack(r);
    }
    p.drawPixmap(0, 0, rack_);
}

}
