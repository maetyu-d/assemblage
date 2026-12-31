// What can be done with what is pointed at, from one list: the right button, the keys and the menus all read it. As in Totems, a new totem goes where the
// floor was clicked, and anything that a drag does can be done with single clicks. Methods of Canvas.
#include "core/blocks.h"
#include "ui/canvas.h"
#include <QContextMenuEvent>
#include <QMenu>
#include <algorithm>

namespace turnings {
using namespace totem;
using PartKind = turnings::Kind;

// ---- Where a new thing goes

// The nearest place to `at` where something this big is clear of all the rest. It is moved along the floor, never up or down.
QPointF Canvas::clearOf(const Document &d, double left, double right, double tall, QPointF at) const {
    at.setY(std::clamp(at.y(), -10.0, 900.0));
    QList<QRectF> taken;
    for (const Seen &e : seen_) {
        if (!d.sculpture(e.s->id)) continue;
        const double base = e.s->foot ? form::footRadius : 0;
        taken << QRectF(QPointF(e.origin.x() - std::max(e.st.left, base), e.origin.y() + e.st.top), QPointF(e.origin.x() + std::max(e.st.right, base), e.origin.y()));
    }
    QList<double> places{at.x()};
    for (const QRectF &t : std::as_const(taken)) places << t.left() - right - 6 << t.right() + left + 6;
    std::stable_sort(places.begin(), places.end(), [&](double a, double b) { return std::fabs(a - at.x()) < std::fabs(b - at.x()); });
    for (double x : std::as_const(places)) {
        const QRectF here(x - left, at.y() - tall, left + right, tall);
        if (std::none_of(taken.cbegin(), taken.cend(), [&](const QRectF &t) { return t.intersects(here); })) { at.setX(x); break; }
    }
    return at;
}

// In the middle of what is in sight.
QPointF Canvas::openPlace() const {
    const QRectF in = inView();
    return {in.center().x(), in.top() + in.height() * 0.7};
}

// On the land, whether that was clicked or the sky over it. Where feet stand in rows, level with the nearest row.
double Canvas::levelNear(double y) const {
    y = std::clamp(y, -10.0, 900.0);
    double lowest = -1e9, best = y, near = 160;
    for (const Seen &e : seen_) {
        if (!e.s->foot) continue;
        lowest = std::max(lowest, e.s->y);
        if (const double d = std::fabs(e.s->y - y); d < near) { near = d; best = e.s->y; }
    }
    return lowest > -1e9 && y > lowest ? lowest : best;
}

void Canvas::placeNew(Stack parts, bool foot, QPointF at) {
    rebuild();
    if (foot) at.setY(levelNear(at.y()));
    PartId made = 0;
    edit([&](Document &d) {
        d.renumber(parts);
        Sculpture s;
        s.foot = foot;
        s.stack = parts;
        const Standing st = turnings::stand(s, 0.0);
        const double base = foot ? form::footRadius : 0;
        at = clearOf(d, std::max(st.left, base) + 6, std::max(st.right, base) + 6, std::max(-st.top, form::footHeight), at);
        const PartId id = d.stand(parts, at.x(), at.y(), foot);
        made = id && !parts.empty() ? parts.front().id : id;
        return id != 0;
    });
    if (made) select(made);
    else Q_EMIT said(QStringLiteral("There is no room for any more"));
}

void Canvas::putBy(PartId id, int above, Stack parts) {
    PartId made = 0;
    edit([&](Document &d) {
        std::optional<Where> to = d.find(id);
        if (to) to->index += above;
        else if (const Sculpture *s = d.sculpture(id)) to = Where{{id, 0}, above ? int(s->stack.size()) : 0};
        if (!to) return false;
        d.renumber(parts);
        made = parts.front().id;
        if (!d.insert(*to, parts)) made = 0;
        return made != 0;
    });
    if (made) select(made);
    else Q_EMIT said(QStringLiteral("There is no room for that there"));
}

// ---- Choosing what it is

// A totem to begin with: the ones on the rack, a sound on every beat, or any block by itself. Whatever it can say can be typed.
void Canvas::offerTotems(const QString &title, QPointF screen, std::function<void(Stack)> done) {
    QList<Choice> all;
    for (const Tile &t : std::as_const(tiles_))
        if (t.proto.kind == PartKind::Totem) all << Choice{t.name, t.said, t.proto.code, colourOf(t.proto)};
    if (player_)
        for (const QString &k : player_->registry().keys())
            all << Choice{k, QStringLiteral("Plays on every beat"), QStringLiteral("(when (zmod clock 4)\n  (play %1))").arg(k), colourOf(makeDrum(k))};
    const Slot top{-1, 0, 0};
    for (const Choice &c : choicesAt(0, top, false)) if (!c.text.startsWith(QStringLiteral("(play "))) all << c;
    all << Choice{QStringLiteral("nothing yet"), QStringLiteral("An empty totem, to put blocks on"), QString(), paint::name};
    if (!chooser_) chooser_ = new Chooser(window());
    chooser_->open(mapToGlobal(screen.toPoint()) + QPoint(6, 6), title, all,
        [this](const QString &text) { return !readable({}, text) ? Chooser::No : strangers(0, {}, text).isEmpty() ? Chooser::Sure : Chooser::Perhaps; },
        [this, done](const QString &text) {
            Part p = makeTotem({});
            for (const Tile &t : std::as_const(tiles_)) if (t.proto.kind == PartKind::Totem && t.proto.code == text) p = t.proto;      // with its own number of ticks
            if (write(p, tidied(text))) done({p});
        });
}

void Canvas::offerParts(const QString &title, QPointF screen, std::function<void(Stack)> done) {
    QList<Choice> all;
    for (int i = 0; i < tiles_.size(); ++i) {
        const Tile &t = tiles_[i];
        if (!t.foot && t.proto.kind != PartKind::Cast && t.proto.kind != PartKind::Totem) all << Choice{t.name, describe(t.proto), QString::number(i), colourOf(t.proto)};
    }
    if (!chooser_) chooser_ = new Chooser(window());
    chooser_->open(mapToGlobal(screen.toPoint()) + QPoint(6, 6), title, all, {}, [this, done](const QString &text) { done({tiles_[text.toInt()].proto}); });
}

void Canvas::newTotem(QPointF world) {
    offerTotems(QStringLiteral("New totem…"), toScreen(world), [this, world](Stack s) { placeNew(std::move(s), true, world); });
}

void Canvas::newPart(QPointF world) {
    offerParts(QStringLiteral("New part…"), toScreen(world), [this, world](Stack s) { placeNew(std::move(s), true, world); });
}

void Canvas::newTotemHere() { rebuild(); newTotem(openPlace()); }
void Canvas::newPartHere() { rebuild(); newPart(openPlace()); }

// ---- In the hand without a button held

void Canvas::pickUp(PartId id) {
    rebuild();
    QPointF o;
    const Placed *pl = placed(id, &o);
    if (!pl) return;
    pressed_ = {Hit::PartBody, doc_.sculptureOf(id), id, -1, -1};
    const QPointF at = o + pl->at, hold(0, -std::min(pl->h / 2, 18.0));
    pressMods_ = {};
    pressAt_ = lastAt_ = toScreen(at + hold);
    grab_ = Grab::Press;
    beginCarry({});
    if (grab_ != Grab::Carry) return;
    grabOffset_ = hold;
    moved_ = pickup_ = true;
    aim(lastAt_);
    Q_EMIT said(QStringLiteral("Click where it is to go. Or choose a place with the arrows, and press Enter. Escape puts it back"));
    update();
}

void Canvas::pickUpBlock(PartId id, int node) {
    pressed_ = {Hit::Block, doc_.sculptureOf(id), id, node, -1};
    grab_ = Grab::Press;
    beginBlock(id, node, false);
    if (grab_ != Grab::Block) return;
    moved_ = pickup_ = true;
    // By the keys until the mouse moves: first by what it is in.
    const std::optional<Stop> in = outOf({id, hold_.path});
    keyTo_ = in ? *in : Stop{id, {}};
    tryWays(0, 1);
}

// The places it can go, from left to right, and up each stack.
void Canvas::nextSeat(int by) {
    if (seats_.isEmpty()) { Q_EMIT said(QStringLiteral("It does not fit anywhere else")); return; }
    std::stable_sort(seats_.begin(), seats_.end(), [](const Seat &a, const Seat &b) { return std::fabs(a.at.x() - b.at.x()) > 1 ? a.at.x() < b.at.x() : a.at.y() > b.at.y(); });
    int now = by > 0 ? -1 : int(seats_.size());
    for (int i = 0; target_ && i < seats_.size(); ++i) if (seats_[i].where == target_->where) now = i;
    if (!target_) {                                 // from where it is
        for (int i = 0; i < seats_.size(); ++i) if (by > 0 ? seats_[i].at.x() < carryAt_.x() - 1 : seats_[seats_.size() - 1 - i].at.x() > carryAt_.x() + 1) now += by;
    }
    const int n = int(seats_.size());
    target_ = seats_[((now + by) % n + n) % n];
    toRack_ = false;
    carryAt_ = target_->at;
    carried_.x = carryAt_.x();
    carried_.y = carryAt_.y();
    Q_EMIT said(QStringLiteral("Press Enter to put it here"));
    update();
}

// ---- Things done to a whole stack

void Canvas::setDown(PartId id) {
    rebuild();
    const auto at = doc_.find(id);
    const Seen *home = seen(doc_.sculptureOf(id));
    if (!at || !home) return;
    if (at->index == 0 && at->in.side == 0 && !home->s->foot) { Q_EMIT said(QStringLiteral("It is on the floor already")); return; }
    const QPointF beside(home->s->x + home->st.right + 90, home->s->y);
    edit([&](Document &d) {
        Stack parts;
        if (!d.take(id, false, &parts)) return false;
        Sculpture s;
        s.foot = false;
        s.stack = parts;
        const Standing st = turnings::stand(s, 0.0);
        const QPointF to = clearOf(d, st.left + 6, st.right + 6, -st.top, beside);
        return d.stand(std::move(parts), to.x(), to.y(), false) != 0;
    });
    select(id);
}

void Canvas::footOrBrake() {
    const PartId id = doc_.sculpture(selected_) ? selected_ : doc_.sculptureOf(selected_);
    const Sculpture *s = doc_.sculpture(id);
    if (!s) return;
    if (s->foot) { toggleBrake(); return; }
    edit([id](Document &d) {
        Sculpture *q = d.sculpture(id);
        q->foot = true;
        q->y = std::clamp(q->y + form::footHeight, -10.0, 900.0);     // what stands on it stays where it was
        return true;
    });
}

// Every foot as low as the lowest. Left and right are heard, so nothing goes sideways unless it would stand in another.
void Canvas::levelGround() {
    rebuild();
    struct Spot { PartId id; double x, left, right; };
    QList<Spot> all;
    double level = -1e9;
    for (const Seen &e : seen_) {
        if (!e.s->foot) continue;
        all << Spot{e.s->id, e.s->x, std::max(e.st.left, form::footRadius), std::max(e.st.right, form::footRadius)};
        level = std::max(level, e.s->y);
    }
    if (all.isEmpty()) return;
    std::stable_sort(all.begin(), all.end(), [](const Spot &a, const Spot &b) { return a.x < b.x; });
    for (int i = 1; i < all.size(); ++i) all[i].x = std::max(all[i].x, all[i - 1].x + all[i - 1].right + all[i].left);
    const Document was = doc_;
    edit([&](Document &d) {
        for (const Spot &s : std::as_const(all)) { Sculpture *q = d.sculpture(s.id); q->x = s.x; q->y = level; }
        return !(d == was);
    });
}

// ---- The list

QList<Canvas::Action> Canvas::actions(std::optional<QPointF> pointer) {
    rebuild();
    QList<Action> out;
    const PartId id = selected_;
    const Part *p = shown_.part(id);
    const Sculpture *s = doc_.sculpture(p ? doc_.sculptureOf(id) : id);
    const auto add = [&](const char *name, const QString &text, const char *key, bool on, std::function<void()> f) { out << Action{QString::fromLatin1(name), text, QString::fromLatin1(key), on, std::move(f)}; };
    const auto line = [&] { if (!out.isEmpty()) out << Action{}; };
    // The list opens at the pointer, or else beside what is selected.
    QPointF screen = pointer.value_or(p ? partCentre(id) : s ? footAt(s->id) : QPointF());
    if (!p && !s) {
        const QPointF at = pointer ? toWorld(*pointer) : openPlace();
        add("totem", QStringLiteral("New Totem…"), "N", true, [=, this] { newTotem(at); });
        add("part", QStringLiteral("New Part…"), "P", true, [=, this] { newPart(at); });
        add("foot", QStringLiteral("New Foot"), "", true, [=, this] { placeNew({}, true, at); });
    } else {
        const auto put = [=, this](int above) { return [=, this](Stack parts) { putBy(id, above, std::move(parts)); }; };
        if (p && p->kind == PartKind::Yoke) {
            for (int side : {1, 2})
                add(side == 1 ? "left" : "right", side == 1 ? QStringLiteral("Put on the Left Arm…") : QStringLiteral("Put on the Right Arm…"), "", true, [=, this] {
                    offerParts(QStringLiteral("On the arm…"), screen, [=, this](Stack parts) {
                        PartId made = 0;
                        edit([&](Document &d) {
                            const Stack *arm = d.stack({id, side});
                            d.renumber(parts);
                            made = parts.front().id;
                            if (!arm || !d.insert({{id, side}, int(arm->size())}, parts)) made = 0;
                            return made != 0;
                        });
                        if (made) select(made);
                    });
                });
            line();
        }
        add("totemon", QStringLiteral("Put a Totem on Top…"), "Shift+N", true, [=, this] { offerTotems(QStringLiteral("A totem on top…"), screen, put(1)); });
        add("parton", QStringLiteral("Put a Part on Top…"), "P", true, [=, this] { offerParts(QStringLiteral("On top of it…"), screen, put(1)); });
        if (p) add("partunder", QStringLiteral("Put a Part Underneath…"), "Shift+P", true, [=, this] { offerParts(QStringLiteral("Underneath it…"), screen, put(0)); });
        line();
        add("edit", QStringLiteral("Change It on the Bench"), "E", true, [this] { Q_EMIT benchAsked(); });
        if (p) {
            add("pickup", QStringLiteral("Pick Up"), "X", true, [=, this] { pickUp(id); });
            add("up", QStringLiteral("Move Up"), "Alt+Up", true, [this] { shiftSelected(1); });
            add("down", QStringLiteral("Move Down"), "Alt+Down", true, [this] { shiftSelected(-1); });
            add("setdown", QStringLiteral("Set Down on the Floor"), "Shift+D", true, [=, this] { setDown(id); });
        }
        add("duplicate", QStringLiteral("Duplicate"), "D", true, [this] { duplicateSelected(); });
        add("delete", QStringLiteral("Take Away"), "Backspace", true, [this] { removeSelected(); });
        line();
        if (s) add("arm", !s->foot ? QStringLiteral("Put a Foot Under It") : s->braked ? QStringLiteral("Take the Brake Off") : QStringLiteral("Put the Brake On"), "A", true, [this] { footOrBrake(); });
        if (s && s->belt) add("unbelt", QStringLiteral("Take Belt Off"), "", true, [this, foot = s->id] { unbelt(foot); });
        if (!p || canRound(*p) || p->kind == PartKind::Yoke || p->kind == PartKind::Cast) add("round", p && canRound(*p) ? (p->round ? QStringLiteral("See It Side On") : QStringLiteral("See It Front On")) : QStringLiteral("Flip Front On or Side On"), "R", true, [this] { faceSelected(); });
        add("cast", p && p->kind == PartKind::Cast ? QStringLiteral("Melt the Casting") : QStringLiteral("Cast It"), "", p || (s && !s->stack.empty()), [this] { castSelected(); });
    }
    line();
    add("near", p || s ? QStringLiteral("Come Near") : QStringLiteral("Fit Everything"), p || s ? "F" : "0", true, [=, this] { p || s ? frameSelected() : fit(); });
    add("level", QStringLiteral("Stand on Level Ground"), "G", std::any_of(doc_.sculptures.begin(), doc_.sculptures.end(), [](const Sculpture &q) { return q.foot; }), [this] { levelGround(); });
    if (!p && !s) {
        add("round", QStringLiteral("Flip Everything Front On or Side On"), "R", !doc_.sculptures.empty(), [this] { faceSelected(); });
        add("background", scene_.gallery() ? QStringLiteral("Show the Sky and Land") : QStringLiteral("Show the White Gallery"), "B", true, [this] { Q_EMIT backgroundAsked(); });
        add("rack", folded_ ? QStringLiteral("Show the Rack") : QStringLiteral("Hide the Rack"), "Shift+H", !bare_, [this] { Q_EMIT rackAsked(); });
        add("chrome", bare_ ? QStringLiteral("Show Controls") : QStringLiteral("Hide Controls"), "H", true, [this] { Q_EMIT controlsAsked(); });
        line();
        add("undo", QStringLiteral("Undo"), "", canUndo(), [this] { undo(); });
        add("redo", QStringLiteral("Redo"), "", canRedo(), [this] { redo(); });
        add("play", player_ && player_->running() ? QStringLiteral("Stop") : QStringLiteral("Run"), "Space", true, [this] { Q_EMIT runAsked(); });
    }
    return out;
}

bool Canvas::trigger(const QString &name) {
    if (blockAct(name)) return true;                // it is a block that is selected
    for (const Action &a : actions()) if (a.id == name) { if (a.on) { const auto f = a.run; f(); } return a.on; }
    return false;
}

void Canvas::fill(QMenu *menu, const QList<Action> &all) {
    for (const Action &a : all) {
        if (a.id.isEmpty()) { menu->addSeparator(); continue; }
        QAction *q = menu->addAction(a.key.isEmpty() ? a.text : a.text + u'\t' + a.key, this, a.run);
        q->setObjectName(a.id);
        q->setEnabled(a.on);
    }
}

void Canvas::contextMenuEvent(QContextMenuEvent *ev) {
    if (pickup_) { cancel(); Q_EMIT said({}); return; }
    if (grab_ != Grab::None && grab_ != Grab::Press && grab_ != Grab::Pan) return;
    grab_ = Grab::None;
    if (ev->reason() == QContextMenuEvent::Mouse) openMenu(ev->pos(), ev->globalPos());
    else openMenuHere();
}

void Canvas::openMenuHere() {
    const QPointF at = doc_.part(selected_) ? partCentre(selected_) : doc_.sculpture(selected_) ? footAt(selected_) : QPointF();
    auto *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("menu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const int n = blockNode();
    if (n > 0) {
        blockMenu(menu, n, besideBlock(selected_, n));
        QMenu *whole = menu->addMenu(QStringLiteral("The Whole Totem"));
        whole->setObjectName(QStringLiteral("whole"));
        fill(whole, actions());
    } else fill(menu, actions());
    menu->popup(mapToGlobal((n > 0 ? besideBlock(selected_, n) : selected_ ? at : toScreen(openPlace())).toPoint()));
}

void Canvas::openMenu(QPointF at, QPoint global) {
    if (at.x() < rack()) return;
    rebuild();
    lastAt_ = at;
    const Hit h = hitTest(at);
    const PartId on = h.part ? h.part : h.sculpture;
    // Letting go shuts the bench, and choosing opens it, and the floor may move when it does. So the list is made for the place that was clicked.
    const QPointF world = toWorld(at);
    if (!on) select(0);
    auto *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("menu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (!on) fill(menu, actions(toScreen(world)));
    else {
        select(on);
        const Part *p = shown_.part(on);
        bool block = false;
        if (p && p->kind == PartKind::Totem && h.what != Hit::Ear && h.what != Hit::Pulley) {
            rebuild();
            const Hit now = hitTest(at);            // which block it is can be told now that its totem is selected
            block = now.what == Hit::Block || now.what == Hit::Number || now.what == Hit::Empty;
            if (block) selectBlock(on, now.hole);
            blockMenu(menu, block ? now.hole : -1, at);
        }
        if (!menu->isEmpty()) menu->addSeparator();
        if (block) {                                // there is enough there already
            QMenu *whole = menu->addMenu(QStringLiteral("The Whole Totem"));
            whole->setObjectName(QStringLiteral("whole"));
            fill(whole, actions(at));
        } else fill(menu, actions(at));
    }
    menu->popup(global);
}

}
