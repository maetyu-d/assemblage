#include "ui/canvas.h"
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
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
    reveal_.setSingleShot(true);
    reveal_.setInterval(QApplication::doubleClickInterval() + 20);
    connect(&reveal_, &QTimer::timeout, this, &Canvas::reveal);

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
    // Totems: code, carved, to stand among the rest. Each is a place to start from, and is written over on the bench.
    tiles_ << Tile{QStringLiteral("beat"), QStringLiteral("totem"), makeTotem(QStringLiteral("(when (zmod clock 4)\n  (play pulse :freq 220 :dur 0.11))")), false, {}, QStringLiteral("A note on every beat")};
    tiles_ << Tile{QStringLiteral("tune"), QStringLiteral("totem"), makeTotem(QStringLiteral("(when (zmod clock 2)\n  (play sine :amp 0.12\n    :freq (at (list 220 262 330 392) (/ clock 2))))")), false, {}, QStringLiteral("A tune from a list")};
    tiles_ << Tile{QStringLiteral("echo"), QStringLiteral("totem"), makeTotem(QStringLiteral("(when (heard)\n  (play clap :amp 0.3))")), false, {}, QStringLiteral("A clap whenever it hears a drum")};
    tiles_ << Tile{QStringLiteral("bend"), QStringLiteral("totem"), makeTotem(QStringLiteral("(lift (cycle (list 0 3 7 12)))"), 4), false, {}, QStringLiteral("Moves the pitch of what stands on it")};
    // These two rewrite: a list in the totem itself, and whatever the ring is dragged to.
    tiles_ << Tile{QStringLiteral("shift"), QStringLiteral("totem"), makeTotem(QStringLiteral("(let ((steps (list 220 262 330 392)))\n  (when (zmod clock 2)\n    (play pulse :freq (at steps (/ clock 2))\n      :dur 0.1))\n  (when (= (mod clock 16) 15)\n    (rotate steps 1)))")), false, {}, QStringLiteral("A tune that turns its own list round")};
    tiles_ << Tile{QStringLiteral("wake"), QStringLiteral("totem"), makeTotem(QStringLiteral("(when (= (mod clock 32) 15) (wake))\n(when (= (mod clock 32) 31) (park))")), false, {}, QStringLiteral("Wakes what it hears, and parks it again")};
    tiles_ << Tile{QStringLiteral("yoke"), QStringLiteral("build"), makeYoke(), false, {}};
    tiles_ << Tile{QStringLiteral("casting"), QStringLiteral("build"), makeCast(0, {}), false, {}};
    tiles_ << Tile{QStringLiteral("landing"), QStringLiteral("build"), makeLanding(), false, {}};
    tiles_ << Tile{QStringLiteral("foot"), QStringLiteral("build"), Part{}, true, {}};
    double y = 0;
    int column = 0;
    QString section;
    for (Tile &t : tiles_) {
        if (t.section != section) {
            if (column) y += 27;
            section = t.section;
            column = 0;
            y += 20;                                // for its heading, clear of the tiles over it
        }
        t.rect = QRectF(6 + column * 61, y, 59, 26);
        if (++column == 2) { column = 0; y += 27; }
    }

    timer_.setInterval(40);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (moving() && realTime().steadyNs() - lastFrame_ > 35 * kMs) { asked_ = false; frameNow(); }
    });
    timer_.start();
}

// ---- Keeping step with the display

bool Canvas::moving() const { return (player_ && player_->running()) || !anims_.isEmpty() || !pending_.isEmpty() || scene_.sailing(); }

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
    if (editor_ && o == editor_) return editorKey(ev) || QWidget::eventFilter(o, ev);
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

void Canvas::publish(bool afresh) {
    told_.clear();                                  // what a totem said of itself may hang on any other part
    ++version_;
    if (afresh) { freshAt_ = version_; became_ = {}; }
    rewriting_ = rewrites(doc_);
    rooms_ = roomsFor(doc_);
    reshow();
    if (player_) player_->show(std::make_shared<const Document>(doc_), version_, afresh);
}

// ---- What the totems have made of it. The piece as it was made is doc_, and is what is saved. What is seen and heard is shown_.

void Canvas::reshow() { shown_ = became_.parts.isEmpty() && rooms_.isEmpty() ? doc_ : become(doc_, became_, rooms_); }

void Canvas::takeTurned(qint64 now) {
    turned_ << player_->takeTurned();
    const bool runs = player_->running();
    if (!runs) turned_.clear();
    if (ran_ != runs) {                             // it is as it was made again, but what it had become can still be kept
        if (ran_) last_ = became_;
        ran_ = runs;
        became_ = {};
        reshow();
        QMetaObject::invokeMethod(this, &Canvas::rewritten, Qt::QueuedConnection);
    }
    bool any = false;
    while (!turned_.isEmpty() && turned_.first().fromNs <= now) {
        const Turned t = turned_.takeFirst();
        if (t.version < freshAt_) continue;
        became_ = *t.became;
        for (auto it = touched_.cbegin(); it != touched_.cend(); ++it) if (t.version < *it) forget(it.key());      // from before the hand was on it
        any = true;
    }
    if (!any) return;
    reshow();
    QMetaObject::invokeMethod(this, &Canvas::rewritten, Qt::QueuedConnection);
}

void Canvas::forget(PartId id) {
    became_.parts.remove(id);
    became_.skipped.remove(id);
    std::erase_if(became_.coming, [id](const Coming &c) { return c.by == id || c.a.part == id || c.b.part == id; });
}

// The piece with everything the totems have made of it written in.
Document Canvas::kept(const Became &b) const {
    Document d = become(doc_, b);
    const std::function<void(Stack &)> clean = [&](Stack &s) { for (Part &p : s) { p.before = 0; clean(p.left); clean(p.right); } };
    for (Sculpture &s : d.sculptures) clean(s.stack);
    d.pour(doc_);
    return d;
}

bool Canvas::canKeep() const { const Became &b = became_.parts.isEmpty() ? last_ : became_; return !b.parts.isEmpty() && !(kept(b) == doc_); }

void Canvas::keep() {
    if (!canKeep()) { Q_EMIT said(QStringLiteral("Nothing has been rewritten, so there is nothing to keep")); return; }
    commit(kept(became_.parts.isEmpty() ? last_ : became_), {});
    Q_EMIT said(QStringLiteral("Kept. The piece now starts from here"));
}

void Canvas::holdRewriting(bool on) {
    if (player_) player_->hold(on);
    holding_ = on;
    update();
}

void Canvas::setDocument(Document d) {
    cancel();
    last_ = {};
    doc_ = std::move(d);
    setSaved();
    undo_.clear();
    redo_.clear();
    lastKey_.clear();
    selected_ = 0;
    hover_ = {};
    anims_.clear();
    pending_.clear();
    fitted_ = false;
    publish(true);
    rebuild();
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
    publish();
    rebuild();
    update();
    Q_EMIT changed();
}

// Whether something the totems have rewritten is written differently there.
bool Canvas::touches(const Document &other) const {
    for (auto it = became_.parts.cbegin(); it != became_.parts.cend(); ++it) {
        const Part *a = doc_.part(it.key()), *b = other.part(it.key());
        if (a && b && shapeOf(*a) != shapeOf(*b)) return true;
    }
    return false;
}

bool Canvas::edit(const std::function<bool(Document &)> &change, const QString &key) {
    Document next = doc_, was = doc_;
    bool done = false;
    if (!became_.parts.isEmpty()) {
        // What is seen is what is changed. When the hand is on something the totems have rewritten, all that they have done is written in first.
        Document now = kept(became_);
        const Document before = now;
        if (!change(now)) return false;
        QList<PartId> hand;
        for (auto it = became_.parts.cbegin(); it != became_.parts.cend(); ++it) {
            const Part *a = before.part(it.key()), *b = now.part(it.key()), *made = doc_.part(it.key());
            if (a && b && made && !byHand(*it, *made) && shapeOf(*a) != shapeOf(*b)) hand << it.key();
        }
        for (PartId id : std::as_const(hand)) { touched_[id] = version_ + 1; forget(id); }
        if (!hand.isEmpty()) { next = std::move(now); was = before; done = true; }
    }
    if (!done && !change(next)) return false;
    if (!next.pour(was)) { Q_EMIT said(QStringLiteral("That would make too many parts, once every casting had it")); return false; }
    next.sweep();
    commit(std::move(next), key);
    return true;
}

void Canvas::undo() {
    if (undo_.isEmpty()) return;
    cancel();
    redo_ << doc_;
    const bool afresh = touches(undo_.last());        // back to what is written, where the totems have been at work
    doc_ = undo_.takeLast();
    lastKey_.clear();
    if (!doc_.part(selected_) && !doc_.sculpture(selected_)) selected_ = 0;
    publish(afresh);
    rebuild();
    update();
    Q_EMIT changed();
    Q_EMIT selectionChanged();
}

void Canvas::redo() {
    if (redo_.isEmpty()) return;
    cancel();
    undo_ << doc_;
    const bool afresh = touches(redo_.last());        // back to what is written, where the totems have been at work
    doc_ = redo_.takeLast();
    lastKey_.clear();
    if (!doc_.part(selected_) && !doc_.sculpture(selected_)) selected_ = 0;
    publish(afresh);
    rebuild();
    update();
    Q_EMIT changed();
    Q_EMIT selectionChanged();
}

void Canvas::select(PartId id) {
    if (id && !doc_.part(id) && !doc_.sculpture(id)) id = 0;
    if (id == selected_) {
        if (!block_.isEmpty()) { block_.clear(); update(); Q_EMIT blockChanged(); }
        return;
    }
    selected_ = id;
    block_.clear();
    endGesture();
    update();
    Q_EMIT selectionChanged();
    reveal_.start();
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
    if (grab_ != Grab::None) return;                // not while something is in the hand
    rebuild();
    const auto whole = [this] { return inView().contains(extent().adjusted(20, 30, -20, -30)); };
    const bool had = whole();
    const PartId id = selected_;
    if (!edit([id](Document &d) { return d.turnFace(id); })) {
        Q_EMIT said(QStringLiteral("Only drums, cams and gears can be seen front on. Select one, or a foot for all that it turns, or nothing for everything"));
        return;
    }
    // Circles stand taller than rims. If all of it was in sight it stays so, and flipped back it is seen from where it was, unless the view has been moved since.
    rebuild();
    if (flipTo_ && *flipTo_ == qMakePair(zoom_, pan_)) {
        const auto from = *flipFrom_, to = *flipTo_;
        look(from.first, from.second);
        if (whole()) { flipTo_.reset(); return; }
        look(to.first, to.second);
    } else flipTo_.reset();
    if (!had || whole()) return;
    if (!flipTo_) flipFrom_ = qMakePair(zoom_, pan_);
    fit();
    flipTo_ = qMakePair(zoom_, pan_);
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

// ---- Where things are

double Canvas::floorTurns() const {
    if (held_) return *held_;
    return player_ ? player_->turnsAt(drawing_ ? drawAt_ : realTime().steadyNs()) : 0;
}

void Canvas::rebuild() {
    seen_.clear();
    const double t = floorTurns();
    listenHeld();
    const std::vector<Drive> turning = drives(shown_, t, &heard_);
    for (size_t i = 0; i < shown_.sculptures.size(); ++i) {
        const Sculpture &s = shown_.sculptures[i];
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

QString Canvas::nameOf(const Part &p) const {
    switch (p.kind) {
    case Kind::Drum: return QStringLiteral("%1 drum").arg(QLatin1String(material(p.sound).name));
    case Kind::Cam: return camName(p.cam) + QStringLiteral(" cam");
    case Kind::Gear: return p.gear == GearKind::Ratio ? QStringLiteral("gear") : p.gear == GearKind::Back ? QStringLiteral("back gear") : gearName(p.gear);
    case Kind::Yoke: return QStringLiteral("yoke");
    case Kind::Landing: return QStringLiteral("landing");
    case Kind::Gate: return QStringLiteral("gate");
    case Kind::Totem: return QStringLiteral("totem");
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
    if (screen.x() < rack()) {
        if (foldAt().contains(screen)) { hit.what = Hit::Fold; return hit; }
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
    // A number carved on the selected totem is taken hold of where it is.
    if (const Part *sel = shown_.part(selected_); sel && sel->kind == Kind::Totem) {
        QPointF o;
        if (const Placed *pl = placed(selected_, &o)) {
            const totem::CarvedPtr c = totem::carve(sel->face());
            const int node = totem::gripAt(*c, w - (o + pl->at - QPointF(0, pl->h)));
            const totem::Tag tag = node >= 0 ? c->nodes[size_t(node)].tag : totem::Tag::Form;
            if (node >= 0) return {tag == totem::Tag::Number ? Hit::Number : tag == totem::Tag::Hole ? Hit::Empty : Hit::Block, doc_.sculptureOf(selected_), selected_, node, -1};
        }
    }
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
    // A belt, in the ground or beside the stack that drives it.
    if (const PartId of = beltUnder(w, near)) return {Hit::Belt, of, 0, -1, -1};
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
        Q_EMIT said(describe(*shown_.part(h.part)));
        break;
    case Hit::Hole:
        setCursor(Qt::PointingHandCursor);
        Q_EMIT said(shown_.part(h.part)->pegs.value(h.hole) ? QStringLiteral("A peg. Click to change its length: longer is louder, and after the shortest it comes out")
                                                           : QStringLiteral("An empty hole. Click to plug a peg in"));
        break;
    case Hit::Width: setCursor(Qt::SizeHorCursor); Q_EMIT said(QStringLiteral("Drag to make the drum wider, and lower, or narrower, and higher")); break;
    case Hit::Height:
        if (doc_.part(h.part)->round) { setCursor(Qt::SizeHorCursor); Q_EMIT said(QStringLiteral("Drag towards the middle to deepen the band, so the drum rings longer, or outwards for shorter")); break; }
        setCursor(Qt::SizeVerCursor); Q_EMIT said(QStringLiteral("Drag to make the drum taller, so it rings longer, or shorter")); break;
    case Hit::Mark: setCursor(Qt::PointingHandCursor); Q_EMIT said(QStringLiteral("Click to put the brake on or take it off. A braked sculpture stands still and silent")); break;
    case Hit::Foot: setCursor(Qt::SizeAllCursor); Q_EMIT said(QStringLiteral("The foot. Drag to move the sculpture: left and right on the floor is left and right in the sound")); break;
    case Hit::Pulley: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("Drag a belt from here to the foot of another sculpture, and this will turn it")); break;
    case Hit::Ear: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("Drag from here to a drum or a totem, and this will hear it. Drag to one that it hears already to stop")); break;
    case Hit::Number: setCursor(Qt::SizeVerCursor); Q_EMIT said(QStringLiteral("A number. Drag it up or down to change it, as it plays, or sideways to take it somewhere else")); break;
    case Hit::Block: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("Drag to take this block out, onto any totem or the floor. With Alt, a copy. With Shift, the whole totem. N adds a new one")); break;
    case Hit::Empty: setCursor(Qt::PointingHandCursor); Q_EMIT said(QStringLiteral("An empty place. Click to choose what goes in it, or drop a block here")); break;
    case Hit::Belt: setCursor(Qt::OpenHandCursor); Q_EMIT said(QStringLiteral("A belt from %1. Drag it to another foot, or to open floor to take it off").arg(driverOf(h.sculpture))); break;
    case Hit::Fold:
        setCursor(Qt::PointingHandCursor);
        Q_EMIT said(folded_ ? QStringLiteral("Click to bring the rack of parts back, or press Shift+H. A part dropped here is taken off the floor") : QStringLiteral("Click to fold the rack away, or press Shift+H"));
        break;
    case Hit::Nothing: unsetCursor(); Q_EMIT said({}); break;
    }
}

void Canvas::mousePressEvent(QMouseEvent *ev) {
    setFocus();
    if (ev->button() != Qt::LeftButton && ev->button() != Qt::MiddleButton) return;
    rebuild();
    if (pickup_) {                                  // it is already in the hand, and goes down as the button comes up
        lastAt_ = ev->position();
        if (grab_ == Grab::Carry) aim(lastAt_);
        else { keyed_ = false; aimBlock(lastAt_); }
        return;
    }
    pressAt_ = lastAt_ = ev->position();
    pressMods_ = ev->modifiers();
    moved_ = false;
    pressed_ = ev->button() == Qt::MiddleButton ? Hit{} : hitTest(ev->position());
    endGesture();
    foldClick_ = pressed_.what == Hit::Fold;
    switch (pressed_.what) {
    case Hit::Fold: grab_ = Grab::None; Q_EMIT rackAsked(); hover(ev->position()); break;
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

void Canvas::beginCarry(Qt::KeyboardModifiers mods) {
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
        grabOffset_ = QPointF(0, t.foot ? -form::footHeight / 2 : -std::min(form::height(t.proto) / 2, 18.0));     // a tall one is held near its foot, which is what is aimed
    } else {
        alone_ = (mods | pressMods_) & Qt::ShiftModifier;
        copy_ = (mods | pressMods_) & Qt::AltModifier;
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
    toRack_ = screen.x() < rack();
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
        const QString follows = k == Kind::Gear ? QStringLiteral(" It will bend time for everything above it") : k == Kind::Gate ? QStringLiteral(" It will let through the notes above it, or not") : k == Kind::Totem ? QStringLiteral(" What is below will turn its clock and bend its notes") : k == Kind::Cam ? QStringLiteral(" Everything above it will follow") : k == Kind::Landing ? QStringLiteral(" Everything above it will turn as if it stood lower down, free of what is just below") : QString();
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
    if (grab_ == Grab::Carry || grab_ == Grab::Belt || grab_ == Grab::Ear || grab_ == Grab::Block) unsetCursor();
    grab_ = Grab::None;
    pickup_ = keyed_ = false;
    ghosts_.clear();
    beltFrom_ = beltOf_ = beltTo_ = earTo_ = 0;
    seats_.clear();
    target_.reset();
    carried_ = Sculpture{};
    toRack_ = blocked_ = false;
    hold_ = {};
    fits_.clear();
    goal_.reset();
    over_ = 0;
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
            } else if ((pressed_.what == Hit::Block || (pressed_.what == Hit::Number && std::fabs(at.x() - pressAt_.x()) > std::fabs(at.y() - pressAt_.y()))) && !((ev->modifiers() | pressMods_) & Qt::ShiftModifier)) {
                beginBlock(pressed_.part, pressed_.hole, (ev->modifiers() | pressMods_) & Qt::AltModifier);
            } else if (pressed_.what == Hit::Number && !((ev->modifiers() | pressMods_) & Qt::ShiftModifier)) {
                grab_ = Grab::Number;
                startCode_ = shown_.part(pressed_.part)->face();
            } else beginCarry(ev->modifiers());
        }
    }
    const QPointF moved = (at - pressAt_) / zoom_;
    switch (grab_) {
    case Grab::Pan: look(zoom_, pan_ + delta); break;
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
    case Grab::Number: {
        // A whole number goes by ones, and one with places after the point by its last place.
        const totem::CarvedPtr was = totem::carve(startCode_);
        const totem::Node &n = was->nodes[size_t(pressed_.hole)];
        const int point = int(n.value.indexOf(u'.')), places = point < 0 || n.value.contains(u'e', Qt::CaseInsensitive) ? 0 : int(n.value.size()) - point - 1;
        const double value = n.num + std::round((pressAt_.y() - at.y()) / 5) * std::pow(10.0, -places);
        const QString written = QString::number(value, 'f', places), next = totem::withNumber(*was, pressed_.hole, written);
        if (!totem::carve(next)->readable()) { Q_EMIT said(totem::carve(next)->error); break; }
        edit([&](Document &d) {
            Part *p = d.part(pressed_.part);
            return p && p->face() != next && write(*p, next);
        }, QStringLiteral("number"));
        Q_EMIT said(written);
        break;
    }
    case Grab::Carry: aim(at); break;
    case Grab::Belt: aimBelt(at); break;
    case Grab::Ear: aimEar(at); break;
    case Grab::Block: keyed_ = false; aimBlock(at); break;
    default: break;
    }
    update();
}

void Canvas::mouseReleaseEvent(QMouseEvent *ev) {
    const Grab was = grab_;
    if (was == Grab::Carry) { drop(); hover(ev->position()); return; }
    if (was == Grab::Belt) { lastAt_ = ev->position(); rebuild(); aimBelt(lastAt_); dropBelt(); hover(ev->position()); return; }
    if (was == Grab::Block) { lastAt_ = ev->position(); rebuild(); aimBlock(lastAt_); dropBlock(); hover(ev->position()); return; }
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
        case Hit::PartBody:
            select(pressed_.part);
            // The block that was clicked, when it is near enough to tell which that is.
            if (const Hit h = zoom_ >= kWords ? hitTest(ev->position()) : Hit{}; h.part == pressed_.part && (h.what == Hit::Block || h.what == Hit::Number || h.what == Hit::Empty)) selectBlock(h.part, h.hole);
            break;
        case Hit::Block:
        case Hit::Number: selectBlock(pressed_.part, pressed_.hole); break;
        case Hit::Empty: selectBlock(pressed_.part, pressed_.hole); choose(pressed_.part, {pressed_.hole, -1, 0}, false, ev->position()); break;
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
    if (!ev->pixelDelta().isNull() && !(ev->modifiers() & Qt::ControlModifier)) look(zoom_, pan_ + ev->pixelDelta());
    else zoomAt(zoom_ * std::pow(1.0015, ev->angleDelta().y()), ev->position());
}

bool Canvas::event(QEvent *ev) {
    if (ev->type() == QEvent::KeyPress) {           // Tab goes from totem to totem, as in Totems. E, or Enter on a part, goes to the bench
        const int k = static_cast<QKeyEvent *>(ev)->key();
        if ((k == Qt::Key_Tab || k == Qt::Key_Backtab) && !(static_cast<QKeyEvent *>(ev)->modifiers() & (Qt::ControlModifier | Qt::MetaModifier | Qt::AltModifier))) {
            keyPressEvent(static_cast<QKeyEvent *>(ev));
            return true;
        }
    }
    if (ev->type() == QEvent::NativeGesture) {
        auto *g = static_cast<QNativeGestureEvent *>(ev);
        if (g->gestureType() == Qt::ZoomNativeGesture) {
            zoomAt(zoom_ * (1 + g->value()), g->position());
            return true;
        }
    }
    return QWidget::event(ev);
}

void Canvas::keyPressEvent(QKeyEvent *ev) {
    const bool plain = !(ev->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)), shift = ev->modifiers() & Qt::ShiftModifier;
    const int k = ev->key();
    const bool enter = k == Qt::Key_Return || k == Qt::Key_Enter;
    const double far = shift ? 240 : 80;
    if (plain) switch (k) {                         // these are the same with something in the hand
    case Qt::Key_0: fit(); return;
    case Qt::Key_Equal: case Qt::Key_Plus: zoomBy(1.2); return;
    case Qt::Key_Minus: zoomBy(1 / 1.2); return;
    case Qt::Key_I: look(zoom_, pan_ + QPointF(0, far)); return;
    case Qt::Key_K: look(zoom_, pan_ - QPointF(0, far)); return;
    case Qt::Key_J: look(zoom_, pan_ + QPointF(far, 0)); return;
    case Qt::Key_L: look(zoom_, pan_ - QPointF(far, 0)); return;
    default: break;
    }
    if (k == Qt::Key_Escape) {
        if (grab_ != Grab::None) { cancel(); Q_EMIT said({}); }
        else select(0);
        return;
    }
    if (pickup_ && grab_ == Grab::Carry) {
        if (k == Qt::Key_Left || k == Qt::Key_Down || k == Qt::Key_Backtab) nextSeat(-1);
        else if (k == Qt::Key_Right || k == Qt::Key_Up || k == Qt::Key_Tab) nextSeat(1);
        else if (enter && !ev->isAutoRepeat()) drop();
        return;
    }
    if (pickup_ && grab_ == Grab::Block) {
        if (k == Qt::Key_Left) stepHeld(-1, 0);
        else if (k == Qt::Key_Right) stepHeld(1, 0);
        else if (k == Qt::Key_Up) stepHeld(0, -1);
        else if (k == Qt::Key_Down) stepHeld(0, 1);
        else if (k == Qt::Key_Tab) tryWays(keyWay_ + 1, 1);
        else if (k == Qt::Key_Backtab) tryWays(keyWay_ + 4, -1);
        else if (enter && !ev->isAutoRepeat()) putHeld();
        return;
    }
    if (grab_ != Grab::None) return;                // the mouse has hold of something
    switch (k) {
    case Qt::Key_Backspace:
    case Qt::Key_Delete: trigger(QStringLiteral("delete")); return;
    case Qt::Key_Up: step(0, -1); return;
    case Qt::Key_Down: step(0, 1); return;
    case Qt::Key_Left: step(-1, 0); return;
    case Qt::Key_Right: step(1, 0); return;
    case Qt::Key_Tab: cycle(1); return;
    case Qt::Key_Backtab: cycle(-1); return;
    case Qt::Key_Return:
    case Qt::Key_Enter: if (!ev->isAutoRepeat()) editSelected(); return;
    default: break;
    }
    if (!plain) { QWidget::keyPressEvent(ev); return; }
    // The letters are those that Totems has for the same things.
    const Part *p = selectedPart();
    switch (k) {
    case Qt::Key_N:
        if (!selected_) newTotemHere();
        else if (p && p->kind == Kind::Totem && !shift) { if (!blockAct(QStringLiteral("new"))) addBlock(); }
        else trigger(QStringLiteral("totemon"));
        break;
    case Qt::Key_P: trigger(!selected_ ? QStringLiteral("part") : shift ? QStringLiteral("partunder") : QStringLiteral("parton")); break;
    case Qt::Key_X: trigger(QStringLiteral("pickup")); break;
    case Qt::Key_D: trigger(shift ? QStringLiteral("setdown") : QStringLiteral("duplicate")); break;
    case Qt::Key_A: trigger(QStringLiteral("arm")); break;
    case Qt::Key_G: trigger(QStringLiteral("level")); break;
    case Qt::Key_R: if (!ev->isAutoRepeat()) faceSelected(); break;
    case Qt::Key_E: if (selected_) Q_EMIT benchAsked(); break;
    case Qt::Key_M: openMenuHere(); break;
    case Qt::Key_H:
        if (!shift) Q_EMIT controlsAsked();
        else if (!bare_ && !ev->isAutoRepeat()) Q_EMIT rackAsked();
        break;
    case Qt::Key_B: if (!ev->isAutoRepeat()) Q_EMIT backgroundAsked(); break;
    default: QWidget::keyPressEvent(ev);
    }
}

// ---- Drawing

void Canvas::takeCues(qint64 now) {
    if (!player_ || held_) return;
    takeTurned(now);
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
        scene_.heard(it->amp);
        it = pending_.erase(it);
    }
    anims_.removeIf([now](auto it) { return now - it.value().struck > qint64(kTwangMs + 60) * kMs; });
}

// ---- The land they stand on

// The hour goes by the beat, so that a faster piece has faster days. After a late frame it goes on from where it was, and does not leap to catch up.
void Canvas::passTime(qint64 now) {
    const qint64 gone = std::clamp<qint64>(now - passedAt_, 0, 30 * kMs);
    passedAt_ = now;
    if (held_) return;
    if (player_ && player_->running()) {
        const qint64 beat = qint64(std::floor(player_->turnsAt(now) * 4));
        if (beat != beatAt_ && beatAt_ >= 0) scene_.beat();
        beatAt_ = beat;
    } else if (beatAt_ >= 0 || scene_.goal() > 0) {
        beatAt_ = -1;
        scene_.rest();
    }
    if (scene_.sailing()) { scene_.sail(double(gone) * doc_.bpm / 60e9); askForFrame(); }
}

// Only what has a foot meets the ground. It is as wide as the foot, not as what stands there, which may be moving.
std::vector<Ground> Canvas::ground() const {
    std::vector<Base> feet;
    double lowest = toWorld(QPointF(0, height() * 0.78)).y();
    bool any = false;
    for (const Seen &e : seen_) {
        if (e.s->foot) feet.push_back({e.origin.x() - form::footRadius - 54, e.origin.x() + form::footRadius + 54, e.origin.y()});
        lowest = any ? std::max(lowest, e.origin.y()) : e.origin.y();
        any = true;
    }
    // Something loose lying near one of them has the same land under it.
    for (const Seen &e : seen_) {
        if (e.s->foot || feet.empty()) continue;
        const Base near = *std::min_element(feet.begin(), feet.end(), [&](const Base &a, const Base &b) { return std::fabs(a.left + a.right - 2 * e.origin.x()) < std::fabs(b.left + b.right - 2 * e.origin.x()); });
        if (std::fabs(near.y - e.origin.y()) <= 40) feet.push_back({e.origin.x() - e.st.left - 30, e.origin.x() + e.st.right + 30, near.y});
    }
    return groundUnder(std::move(feet), lowest);
}

// All that stands in the light, in squares. A round part is cut into slices.
std::vector<Shade> Canvas::shades() const {
    std::vector<Shade> out;
    for (const Seen &e : seen_) {
        if (!e.s->foot) continue;
        const double foot = e.origin.y();
        const auto box = [&](double left, double right, double top, double bottom) { out.push_back({QRectF(QPointF(left, top), QPointF(right, bottom)), foot}); };
        box(e.origin.x() - form::footRadius, e.origin.x() + form::footRadius, foot - form::footHeight * 0.55, foot);
        box(e.origin.x() - form::footRadius * 0.8, e.origin.x() + form::footRadius * 0.8, foot - form::footHeight, foot);
        for (auto it = e.st.bases.cbegin(); it != e.st.bases.cend(); ++it) {
            const QPointF base = e.origin + it.value(), top = e.origin + e.st.tops.value(it.key());
            box(base.x() - 1.6, base.x() + 1.6, top.y() - 12, base.y());
        }
        for (const Placed &pl : e.st.parts) {
            if (pl.part->kind == Kind::Cast || ghosts_.contains(pl.part->id)) continue;     // a frame lets the light through
            const QPointF axis = e.origin + pl.at;
            if (pl.part->round) {
                const QPointF c = axis - QPointF(0, form::centre(*pl.part));
                if (scene_.gallery()) { out.push_back({QRectF(c.x() - pl.r, c.y() - pl.r, 2 * pl.r, 2 * pl.r), foot, true}); continue; }
                constexpr int slices = 24;
                for (int i = 0; i < slices; ++i) {
                    const double y = 2 * (i + 0.5) / slices - 1, half = pl.r * std::sqrt(1 - y * y);
                    box(c.x() - half, c.x() + half, c.y() + pl.r * (y - 1.0 / slices), c.y() + pl.r * (y + 1.0 / slices));
                }
                continue;
            }
            if (pl.part->kind == Kind::Yoke) { box(axis.x() - pl.armLeft, axis.x() + pl.armRight, axis.y() - pl.h, axis.y()); continue; }
            box(axis.x() - pl.r, axis.x() + pl.r, axis.y() - pl.h, axis.y());
            if (pl.part->kind != Kind::Totem) continue;
            const totem::CarvedPtr c = totem::carve(pl.part->face());
            for (const totem::Box &b : c->boxes)                 // the items of its lists stand out from its sides
                if (b.style == totem::Box::Ridge) box(axis.x() + b.rect.left(), axis.x() + b.rect.right(), axis.y() - pl.h + b.rect.top(), axis.y() - pl.h + b.rect.bottom());
        }
    }
    return out;
}

// ---- What gates hear

QList<PartId> Canvas::drums() const {
    QList<PartId> out;
    const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { if (sounds(p)) out << p.id; all(p.left); all(p.right); } };
    for (const Sculpture &s : doc_.sculptures) all(s.stack);
    return out;
}

QList<PartId> Canvas::rings(PartId from) const {
    QList<PartId> out;
    const Part *me = doc_.part(from);
    const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { if (me && canRing(*me, p)) out << p.id; all(p.left); all(p.right); } };
    for (const Sculpture &s : doc_.sculptures) all(s.stack);
    return out;
}

QString Canvas::drumName(PartId id) const {
    const Part *me = doc_.part(id);
    if (!me) return {};
    if (me->kind == Kind::Cam) {
        int same = 0, mine = 0;
        const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { if (p.kind == Kind::Cam && p.cam == me->cam) { ++same; if (p.id == id) mine = same; } all(p.left); all(p.right); } };
        for (const Sculpture &s : doc_.sculptures) all(s.stack);
        return camName(me->cam) + (same > 1 ? QStringLiteral(" cam %1").arg(mine) : QStringLiteral(" cam"));
    }
    int same = 0, mine = 0;
    for (PartId d : drums()) if (doc_.part(d)->kind == me->kind && doc_.part(d)->sound == me->sound) { ++same; if (d == id) mine = same; }
    const QString name = me->kind == Kind::Totem ? QStringLiteral("totem") : me->sound;
    return same > 1 ? QStringLiteral("%1 %2").arg(name).arg(mine) : name;
}

std::optional<QPointF> Canvas::ear() const {
    const Part *p = doc_.part(selected_);
    QPointF o;
    // A totem has one when what is written on it listens.
    const bool has = p && (p->kind == Kind::Gate || (p->kind == Kind::Totem && (!p->hears.isEmpty() || totem::carve(p->code)->rings)));
    const Placed *pl = has ? placed(selected_, &o) : nullptr;
    if (!pl) return {};
    return o + pl->at + QPointF(pl->r + (p->kind == Kind::Totem ? totem::carve(p->face())->overhang : 0) + 16, -pl->h / 2);
}

QPointF Canvas::earAt(PartId id) const {
    const_cast<Canvas *>(this)->rebuild();
    const auto at = id == selected_ ? ear() : std::nullopt;
    return at ? toScreen(*at) : QPointF();
}

void Canvas::aimEar(QPointF screen) {
    carryAt_ = toWorld(screen);
    const Part *over = doc_.part(hitTest(screen).part);
    const Part *me = doc_.part(selected_);
    earTo_ = over && canRing(*me, *over) ? over->id : 0;
    const QString who = nameOf(*doc_.part(selected_));
    const bool hears = me->kind == Kind::Gate || !totem::carve(me->code)->rewrites;          // or it has hold of it, to rewrite it
    if (!earTo_) Q_EMIT said(me->kind == Kind::Gate ? QStringLiteral("Take it to a drum or a totem, on this sculpture or any other") : QStringLiteral("Take it to a drum, a totem or a cam, on this sculpture or any other"));
    else if (me->hears.contains(earTo_)) Q_EMIT said((hears ? QStringLiteral("Let go, and the %1 will no longer hear the %2") : QStringLiteral("Let go, and the %1 will no longer have hold of the %2")).arg(who, drumName(earTo_)));
    else Q_EMIT said((hears ? QStringLiteral("Let go, and the %1 will hear the %2") : QStringLiteral("Let go, and the %1 will have hold of the %2")).arg(who, drumName(earTo_)) + (me->kind == Kind::Totem ? QStringLiteral(". It will be number %1").arg(me->hears.size() + 1) : QString()));
}

// What has sounded by the moment drawn. While it runs, that is what was heard; a moment held still is played up to, silently.
void Canvas::listenHeld() {
    if (!held_ || !player_ || (heldFor_ == doc_ && heardTo_ == *held_)) return;
    heard_.clear();
    heldFor_ = doc_;
    heardTo_ = *held_;
    bool any = false;
    const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { any |= !p.hears.isEmpty(); all(p.left); all(p.right); } };
    for (const Sculpture &s : doc_.sculptures) all(s.stack);
    became_ = {};
    if (!any && !rewriting_) { reshow(); return; }
    Rewriter r;
    r.follow(std::make_shared<const Document>(doc_));
    std::vector<Note> notesHere;
    const double step = 1.0 / 256;
    const int n = int(std::min(*held_, 512.0) / step);
    for (int i = 0; i <= n; ++i) { notesHere.clear(); perform(r, i * step, std::min(*held_, (i + 1) * step), i == 0, player_->registry(), &notesHere, &heard_); }
    became_ = r.became();
    reshow();
}

QString Canvas::hearsText(const Part &t) const {
    const totem::CarvedPtr c = totem::carve(t.code);
    const QString how = c->rings && !c->listens ? QStringLiteral("has hold of ") : QStringLiteral("hears ");
    if (t.hears.isEmpty()) return c->rings ? how + QStringLiteral("nothing yet") : QString();
    QStringList names;                              // numbered when the code tells them apart
    for (PartId id : t.hears) names << (c->ears && t.hears.size() > 1 ? QString::number(names.size() + 1) + QStringLiteral(": ") : QString()) + drumName(id);
    return how + names.join(QStringLiteral(", "));
}

const Canvas::Told &Canvas::told(const Placed &pl) const {
    const totem::CarvedPtr c = totem::carve(pl.part->face());
    const qint64 tick = tickOf(*pl.part, pl.flow);
    Told &t = told_[pl.part->id];
    if (t.carved == c && t.tick == tick) return t;
    t = Told{c, tick, {}, {}};
    if (!c->ok()) { t.fault = c->error; return t; }
    const totem::World w = worldOf(*pl.part, pl.flow, tick, false);
    t.fault = player_ ? soundProblem(*c, player_->registry()) : QString();
    if (t.fault.isEmpty()) t.fault = totem::reckon(*c, w, totem::Ask::Notes).error;
    if (!t.fault.isEmpty()) return t;
    // Which item of a list is being read, where that is worked out: the place is asked for, once for each such list.
    int asked = -1;
    for (const totem::Box &b : c->boxes) {
        if (b.reads < 0 || b.reads == asked) continue;
        asked = b.reads;
        const totem::Outcome o = totem::reckon(*c, w, totem::Ask::Notes, b.reads);
        bool ok = false;
        const double at = o.watched.toDouble(&ok);
        const int list = c->nodes[size_t(b.node)].parent, count = int(c->nodes[size_t(list)].kids.size());
        if (ok && o.ok && std::floor(at) == at) t.read.insert(list, int(std::fmod(std::fmod(at, count) + count, count)));
    }
    return t;
}

QString Canvas::fault(PartId id) const {
    const Placed *pl = placed(id);
    if (!pl || pl->part->kind != Kind::Totem) return {};
    const QString wrong = told(*pl).fault;
    return wrong.isEmpty() && became_.skipped.contains(id) ? QStringLiteral("Not done: ") + became_.skipped.value(id) : wrong;
}

QPointF Canvas::numberAt(PartId id, int nth) const {
    const_cast<Canvas *>(this)->rebuild();
    QPointF o;
    const Placed *pl = placed(id, &o);
    if (!pl || pl->part->kind != Kind::Totem) return {};
    const totem::CarvedPtr c = totem::carve(pl->part->face());
    for (const totem::Box &b : c->boxes)
        if (c->nodes[size_t(b.node)].tag == totem::Tag::Number && nth-- == 0) return toScreen(o + pl->at - QPointF(0, pl->h) + b.rect.center());
    return {};
}

QPointF Canvas::blockAt(PartId id, const QString &text, int nth) const {
    const_cast<Canvas *>(this)->rebuild();
    QPointF o;
    const Placed *pl = placed(id, &o);
    if (!pl || pl->part->kind != Kind::Totem) return {};
    const totem::CarvedPtr c = totem::carve(pl->part->face());
    for (const totem::Box &b : c->boxes)                        // by its word, clear of what may be written beside it
        if (totem::textOf(*c, b.node).simplified() == text && nth-- == 0) return toScreen(o + pl->at - QPointF(0, pl->h) + QPointF(b.header.left() + 5, b.header.center().y()));
    return {};
}

QPointF Canvas::slotAt(PartId id, const totem::Slot &s) const {
    const_cast<Canvas *>(this)->rebuild();
    QPointF o;
    const Placed *pl = placed(id, &o);
    if (!pl || pl->part->kind != Kind::Totem) return {};
    const totem::CarvedPtr c = totem::carve(pl->part->face());
    for (const totem::Spot &spot : totem::spotsOf(*c)) if (spot.slot == s) return toScreen(o + pl->at - QPointF(0, pl->h) + spot.line.center());
    return {};
}

bool Canvas::openNow(const Part &g) {
    if (g.hears.isEmpty()) return true;
    listenHeld();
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
            if (!listens(*g.part) || ghosts_.contains(g.part->id)) continue;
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
                const QColor c = thread(selected_ == g.part->id || selected_ == id);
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

// Where a list or a number is on the floor: its place on a totem, or the whole of a cam or a drum.
QRectF Canvas::placeAt(const Place &at) const {
    QPointF o;
    const Placed *pl = placed(at.part, &o);
    if (!pl) return {};
    o += pl->at - QPointF(0, pl->h);
    if (pl->part->kind == Kind::Totem && !at.name.isEmpty()) {
        const totem::CarvedPtr c = totem::carve(pl->part->face());
        const int node = c->readable() ? totem::placeOf(*c, at.name, at.nth) : -1;
        for (const totem::Box &b : c->boxes) if (b.node == node) return b.rect.translated(o);
    }
    return QRectF(o - QPointF(pl->r, 0), QSizeF(2 * pl->r, pl->h));
}

// What the totems are changing. Something that has just been rewritten is bright for a moment. The two lists of a handover hop across to each
// other's places, a hop to a beat of the clock that called it, with the beats that are left on them, and land as the sound changes.
void Canvas::drawRewriting(QPainter &p) {
    if (became_.empty()) return;
    const double now = floorTurns();
    for (auto it = became_.parts.cbegin(); it != became_.parts.cend(); ++it) {
        const double ago = now - it->at;
        if (ago < 0 || ago > 0.14 || ghosts_.contains(it.key())) continue;
        const QRectF at = placeAt({it.key(), it->name, it->nth});
        const double k = 1 - ago / 0.14;
        // An outline and no more: what it has become can be read from the first moment, and it is not taken for asleep.
        p.setBrush(Qt::NoBrush);
        for (const auto &[colour, wide] : {std::pair{paint::ink, 4.4}, std::pair{paint::edits, 2.4}}) {
            QColor c = colour;
            c.setAlphaF(float(k));
            p.setPen(QPen(c, wide, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            p.drawRect(at.adjusted(-1, -1, 1, 1));
        }
    }
    QFont f = p.font();
    f.setPixelSize(10);
    f.setBold(true);
    p.setFont(f);
    for (const Coming &c : became_.coming) {
        const Placed *by = placed(c.by);
        if (!by) continue;
        const double turned = by->flow.turns * by->part->a, beat = std::max(1.0, by->part->a / 4.0);
        const double part = by->flow.back ? std::ceil(turned) - turned : turned - std::floor(turned), gone = std::min(double(c.total), c.total - c.left + part);
        const int hops = std::max(1, int(std::ceil(c.total / beat - 1e-9)));
        const double at = gone / c.total * hops, whole = std::min(std::floor(at), hops - 1.0), u = std::clamp((at - whole - 0.4) / 0.6, 0.0, 1.0), step = u * u * (3 - 2 * u);
        const QRectF a = placeAt(c.a), b = placeAt(c.b);
        const auto across = [&](const QRectF &from, const QRectF &to, const Place &what) {
            const QLineF way(from.center(), to.center());
            const QPointF off = way.length() > 0 ? QPointF(-way.dy(), way.dx()) / way.length() * 26 : QPointF();        // each keeps to its own right, so they pass
            const auto along = [&](double k) { return way.pointAt(k) + off * std::sin(std::numbers::pi * k); };
            p.setPen(Qt::NoPen);
            for (int h = 0; h <= hops; ++h) { p.setBrush(h <= whole ? mark() : guide()); p.drawEllipse(along(double(h) / hops), 1.8, 1.8); }
            const QPointF here = along((whole + step) / hops) - QPointF(0, 12 * std::sin(std::numbers::pi * step));
            // The list, small: as many ridges as it has items, each as far out as it is large.
            QList<double> items;
            if (const Placed *pl = placed(what.part)) {
                if (pl->part->kind == Kind::Totem) {
                    const totem::CarvedPtr code = totem::carve(pl->part->code);
                    const int node = code->ok() ? totem::placeOf(*code, what.name, what.nth) : -1;
                    if (node >= 0) for (int k : code->nodes[size_t(node)].kids) items << code->nodes[size_t(k)].num;
                } else if (pl->part->kind == Kind::Cam) for (int v : pl->part->steps) items << v;
                else for (quint8 v : pl->part->pegs) items << v;
            }
            if (items.isEmpty()) items << 0;
            const double lo = *std::min_element(items.cbegin(), items.cend()), hi = *std::max_element(items.cbegin(), items.cend());
            const double each = std::min(3.4, 40.0 / double(items.size())), high = each * double(items.size()) + 6;
            const QRectF chip(here - QPointF(17, high / 2), QSizeF(34, high));
            p.setPen(QPen(paint::ink, 1));
            p.setBrush(paint::lists);
            p.drawRect(chip);
            p.setPen(Qt::NoPen);
            p.setBrush(paint::edits);
            for (int i = 0; i < items.size(); ++i) {
                const double w = 8 + 20 * (hi > lo ? (items[i] - lo) / (hi - lo) : 0.4);
                p.drawRect(QRectF(here.x() - w / 2, chip.top() + 3 + i * each, w, each - 0.7));
            }
            const QRectF tag(chip.right() - 5, chip.top() - 9, 15, 15);
            p.setPen(QPen(paint::ink, 1));
            p.drawEllipse(tag);
            p.drawText(tag, Qt::AlignCenter, QString::number(hops - int(whole)));
        };
        across(a, b, c.a);
        across(b, a, c.b);
    }
}

void Canvas::drawEarInHand(QPainter &p) {
    const auto at = ear();
    if (!at) return;
    const QPointF side(at->x() - 16, at->y());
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
    if (s.foot && !e.drive.turning) {                                               // standing still: dimmed, with nothing behind showing through
        for (const Placed &pl : e.st.parts) if (pl.part->kind != Kind::Cast) p.fillPath(silhouette(pl, e.origin), paint::slate);
        p.fillRect(QRectF(e.origin.x() - form::footRadius, e.origin.y() - form::footHeight * 0.55, 2 * form::footRadius, form::footHeight * 0.55), paint::slate);
        p.setOpacity(0.62);
    }
    drawFoot(p, e.origin, s.braked, !s.foot, footOf(s));
    // A casting stands on the axle it is slipped onto, and has no wire of its own.
    QHash<quint64, quint64> outer;
    for (const Placed &pl : e.st.parts) if (pl.part->kind == Kind::Cast) outer.insert(stackKey({pl.part->id, 1}), stackKey(pl.in));
    const auto axle = [&](quint64 k) { while (outer.contains(k)) k = outer.value(k); return k; };
    if (s.foot)
        for (auto it = e.st.bases.cbegin(); it != e.st.bases.cend(); ++it) {         // the axles, seen wherever a lift opens a gap
            if (outer.contains(it.key())) continue;
            const QPointF base = e.origin + it.value(), top = e.origin + e.st.tops.value(it.key());
            p.setPen(QPen(paint::steel, 3.2, Qt::SolidLine, Qt::RoundCap));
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
        if (pl.part->kind == Kind::Totem) {
            look.tick = tickOf(*pl.part, pl.flow);
            look.read = told(pl).read;
        }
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
            p.setPen(QPen(guide(), 0.8, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(x - pl.r, high, 2 * pl.r, low - high));
            p.setPen(QPen(mark(), 1.4, Qt::SolidLine, Qt::FlatCap));
            for (const double y : {low, high}) for (const double side : {-1.0, 1.0}) p.drawLine(QPointF(x + side * pl.r, y), QPointF(x + side * (pl.r + 5), y));
        }
        if (pl.part->tall > pl.h + 1 && pl.part->kind == Kind::Totem && !look.ghost) {        // room for the longest list that can come here
            p.setPen(QPen(guide(), 0.8, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(e.origin.x() + pl.at.x() - pl.r, e.origin.y() + pl.at.y() - pl.part->tall, 2 * pl.r, pl.part->tall - pl.h));
        }
        const bool faint = !open || pl.part->asleep;
        if (faint) {
            const QColor unlit = scene_.gallery() ? QColor(208, 209, 210) : paint::slate;
            if (pl.part->round) {
                QPainterPath under;
                under.addEllipse(e.origin + pl.at - QPointF(0, form::centre(*pl.part)), pl.r, pl.r);
                p.fillPath(under, unlit);
            } else if (pl.part->kind != Kind::Cast) p.fillRect(QRectF(e.origin.x() + pl.at.x() - pl.r, e.origin.y() + pl.at.y() - pl.h, 2 * pl.r, pl.h), unlit);   // no axle showing through
            p.setOpacity(full * (open ? 0.42 : 0.3));
        }
        drawPart(p, pl, e.origin, look);
        p.setOpacity(full);
    }
    if (s.foot)
        for (auto it = e.st.bases.cbegin(); it != e.st.bases.cend(); ++it) {
            if (outer.contains(it.key())) continue;
            const QPointF base = e.origin + it.value(), top = e.origin + e.st.tops.value(it.key()) - QPointF(0, 10);
            p.setPen(Qt::NoPen);
            p.setBrush(paint::steel);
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
                // And it stops at the top of a totem, which has writing where a rim would be.
                const bool carved = part->part->kind == Kind::Totem;
                if ((!part->part->round && !carved) || axle(stackKey(part->in)) != it.key()) continue;
                const double under = e.origin.y() + part->at.y();
                run(from, under - (carved ? part->h : form::centre(*part->part)));
                from = under;
            }
            run(from, base.y());
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(20, 18, 15, 190), 0.9));
            p.drawPath(wire);
            p.setPen(QPen(QColor(255, 255, 255, 110), 0.5));
            p.drawPath(wire.translated(0.8, 0));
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
            p.setPen(QPen(guide(), 1.4));
            p.drawPath(silhouette(pl, e.origin, 1.5));
        }
        if (id != selected_) continue;
        for (const auto &[colour, wide] : {std::pair{paint::chalk, 4.2}, std::pair{paint::accent, 2.2}}) { p.setPen(QPen(colour, wide)); p.drawPath(silhouette(pl, e.origin, 2.8)); }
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
        p.setPen(QPen(selected_ == s.id ? paint::accent : guide(), selected_ == s.id ? 1.8 : 1.2));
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
        p.setPen(QPen(chosen ? paint::accent : guide(), chosen ? 2.4 : 1, chosen ? Qt::SolidLine : Qt::DashLine));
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
    p.fillRect(QRectF(0, 0, rack(), height()), paint::slate);
    p.setPen(QPen(QColor(255, 255, 255, 30), 1));
    p.drawLine(QPointF(rack() - 0.5, 0), QPointF(rack() - 0.5, height()));
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    // Two arrowheads, the way the rack will go.
    const bool lit = hover_.what == Hit::Fold && grab_ == Grab::None;
    const QPointF c(folded_ ? kStrip / 2.0 : kRack - 15.0, 11);
    const double way = folded_ ? 1 : -1;
    if (lit && folded_) p.fillRect(QRectF(0, 0, kStrip - 1, height()), QColor(255, 255, 255, 26));
    p.setPen(QPen(QColor(255, 255, 255, lit ? 255 : 170), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const double x : {-2.5, 2.5}) p.drawPolyline(QPolygonF({c + QPointF(x - 1.5 * way, -3.5), c + QPointF(x + 1.5 * way, 0), c + QPointF(x - 1.5 * way, 3.5)}));
    if (folded_) {
        f.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, lit ? 255 : 150));
        p.translate(kStrip / 2.0, 26);
        p.rotate(90);
        p.drawText(QRectF(0, -8, 80, 16), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("PARTS"));
        return;
    }
    QString section;
    for (int i = 0; i < tiles_.size(); ++i) {
        const Tile &t = tiles_[i];
        if (t.section != section) {
            section = t.section;
            p.setPen(QColor(255, 255, 255, 150));
            QFont caps = f;
            caps.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
            p.setFont(caps);
            p.drawText(QPointF(8, t.rect.top() - 5.5), section.toUpper());
            p.setFont(f);
        }
        const bool hot = hover_.what == Hit::Tile && hover_.tile == i && grab_ == Grab::None;
        p.setPen(Qt::NoPen);
        p.setBrush(hot ? QColor(255, 255, 255, 90) : QColor(255, 255, 255, 34));
        p.drawRoundedRect(t.rect, 5, 5);
        p.save();
        p.translate(t.rect.center().x(), t.rect.top() + 8);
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
            const double scale = std::min({0.62, 14 / tall, 52 / wide});
            p.scale(scale, scale);
            pl.at = QPointF(0, tall / 2);
            pl.armLeft = pl.armRight = 40;
            Look look;
            pl.flow.knock.on = true;
            look.fine = true;
            look.own = 0.07;
            look.out = 0.07;
            pl.flow.turns = 0.07;
            drawPart(p, pl, QPointF(0, 0), look);
        }
        p.restore();
        p.setPen(paint::chalk);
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
    passTime(now);
    scene_.paint(p, {QRect(rack(), 0, width() - rack(), height()), double(height()), zoom_, pan_, p.device()->devicePixelRatio()}, ground(), shades());

    p.save();
    p.translate(pan_);
    p.scale(zoom_, zoom_);
    drawBelts(p, now);                              // under the sculptures, so a belt never covers a part
    drawEars(p, now);
    for (const Seen &e : std::as_const(seen_)) drawSculpture(p, e, now);
    drawSounding(p, now);
    drawRewriting(p);
    drawBeltInHand(p);
    drawEarInHand(p);
    if (grab_ == Grab::Carry) drawCarried(p);
    drawBlocks(p);
    p.restore();
    drawWords(p, now);
    if (bare_) return;
    // The rack only changes when it is pointed at.
    const double dpr = p.device()->devicePixelRatio();
    const QString key = QStringLiteral("%1/%2/%3/%4").arg(height()).arg(dpr).arg(folded_).arg(grab_ != Grab::None ? -1 : hover_.what == Hit::Tile ? hover_.tile : hover_.what == Hit::Fold ? -2 : -1);
    if (key != rackKey_) {
        rackKey_ = key;
        rack_ = QPixmap(QSize(rack(), height()) * dpr);
        rack_.setDevicePixelRatio(dpr);
        QPainter r(&rack_);
        r.setRenderHint(QPainter::Antialiasing);
        drawRack(r);
    }
    p.drawPixmap(0, 0, rack_);
}

}
