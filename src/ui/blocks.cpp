// The blocks of a totem's code, in the hand: taking hold of one, where it can go, letting go, and choosing a new one.
#include "ui/canvas.h"
#include "ui/chooser.h"
#include <QContextMenuEvent>
#include <QElapsedTimer>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <algorithm>

namespace turnings {

using namespace totem;
using PartKind = turnings::Kind;
static constexpr double kNear = 20;             // how far from the pointer a place can be and still be the one meant

QString Canvas::tidied(const QString &code) { return code.contains(u';') ? code : pretty(code); }       // what is noted beside the code stays where it was written

static QString nounOf(const QString &text, Tag tag) {
    if (tag == Tag::Control || tag == Tag::Binding || tag == Tag::Number || tag == Tag::Reference || tag == Tag::Boolean || tag == Tag::Aim) return text.simplified().left(24);
    const QString word = text.mid(1).section(QRegularExpression(QStringLiteral("[\\s()]")), 0, 0);
    return word;
}

// Among things that are done one after another, where a value by itself would do nothing.
static bool doing(const Carved &c, const Slot &s) {
    const int in = s.over >= 0 ? c.nodes[size_t(s.over)].parent : s.parent;
    const Node &n = c.nodes[size_t(in)];
    if (n.op == Op::When) return s.over >= 0 ? n.kids[0] != s.over : s.index > 0;
    return n.op == Op::Run;
}
static bool does(const Node &n) {
    const OpInfo *o = n.tag == Tag::Form ? findOperator(n.value) : nullptr;
    return o && (o->effect || o->category == QByteArray("Structure"));
}

QString Canvas::faceOf(PartId id) const { const Part *p = shown_.part(id); return p && p->kind == PartKind::Totem ? p->face() : QString(); }

// Whether a totem that says `was` can say `next`. A sound without the control it is given is no better than what cannot be read.
bool Canvas::readable(const QString &was, const QString &next) const {
    const CarvedPtr k = carveOnce(next);
    if (!k->readable() || next.size() > turnings::limits::code) return false;
    return !player_ || soundProblem(*k, player_->registry()).isEmpty() || !soundProblem(*carve(was), player_->registry()).isEmpty();
}

// Names that it would need there, and would not find.
QStringList Canvas::strangers(PartId id, const QString &was, const QString &next) const {
    QStringList known = carve(was)->wants, out;
    for (const Given &g : flowAt(id).names) known << g.name;
    const CarvedPtr k = carveOnce(next);
    for (const QString &n : k->wants) if (!known.contains(n)) out << n;
    return out;
}

void Canvas::beginBlock(PartId from, int node, bool copy) {
    const CarvedPtr c = carve(faceOf(from));
    node = holdOf(*c, node);
    if (node < 0) { grab_ = Grab::None; return; }
    hold_ = {from, pathOf(*c, node), textOf(*c, node), c->nodes[size_t(node)].tag, copy};
    fits_.clear();
    goal_.reset();
    grab_ = Grab::Block;
    setCursor(Qt::ClosedHandCursor);
}

// What letting go at one place would come to. Nothing, when it cannot go there.
std::optional<Canvas::Goal> Canvas::judge(PartId id, const Fits &f, const Spot &spot) const {
    const QString &code = f.code, &source = f.source;
    const CarvedPtr c = carve(code), s = carve(source);
    const int node = hold_.from ? nodeAtPath(*s, hold_.path) : -1;
    const bool within = hold_.from == id && !hold_.copy;
    const CarvedPtr held = carve(hold_.text);
    const bool acts = !held->nodes[0].kids.empty() && does(held->nodes[size_t(held->nodes[0].kids[0])]);
    const Slot &to = spot.slot;
    if (!suits(*c, to, hold_.tag)) return {};
    if (!acts && doing(*c, to) && !c->nodes[0].kids.empty() && (to.over < 0 || does(c->nodes[size_t(to.over)]))) return {};
    Goal g{id, spot, {}, {}, {}, false, false};
    const bool hole = to.over >= 0 && c->nodes[size_t(to.over)].tag == Tag::Hole;
    g.fills = hole || (to.over < 0 && !spot.rect.isNull());
    const QString under = to.over >= 0 && !hole ? textOf(*c, to.over) : QString();
    if (within) {
        g.next = moved(*c, node, to);
        if (g.next.isNull()) return {};
        if (!under.isNull()) {
            if (holds(*c, to.over, node)) {                 // what was round it comes away
                const CarvedPtr round = carve(under);
                const QList<int> all = pathOf(*c, node);
                const int inner = nodeAtPath(*round, QList<int>{0} + all.mid(pathOf(*c, to.over).size()));
                if (inner > 0) g.left = without(*round, inner);
            } else g.swap = true;
        }
    } else {
        g.next = put(*c, to, hold_.text);
        if (hold_.from && !hold_.copy) {
            if (!under.isNull()) {
                g.back = spliced(*s, node, under);
                g.swap = readable(source, g.back) && suits(*s, {node, -1, 0}, c->nodes[size_t(to.over)].tag);
            }
            if (!g.swap) g.back = without(*s, node);
            if (!g.back.isEmpty() && !readable(source, g.back)) return {};
        }
        if (!g.swap && to.over >= 0) {                          // of a control or a name, what it was set to is what can stand by itself
            const Node &was = c->nodes[size_t(to.over)];
            g.left = was.tag == Tag::Control || was.tag == Tag::Binding ? textOf(*c, was.kids.back()) : under;
        }
    }
    if (!readable(code, g.next)) return {};
    return g;
}

// Everywhere on a totem that what is in the hand can go. Each place is tried by reading what the code would be, which for a long one takes longer than
// a frame has. So those near the pointer are tried at once, and the rest a few at a time as it is drawn, until the code there changes.
const QList<Canvas::Goal> &Canvas::goalsOn(PartId id, std::optional<QPointF> near) {
    const QString code = faceOf(id), source = faceOf(hold_.from);
    Fits &f = fits_[id];
    if (!f.known || f.code != code || f.source != source) {
        f = {true, code, source, {}, {}};
        const CarvedPtr s = carve(source);
        const int node = nodeAtPath(*s, hold_.path);
        if (node <= 0 || textOf(*s, node) != hold_.text) return f.goals;                                // rewritten while it was in the hand
        if (hold_.from != id) {                                 // from one casting to another of the same mould is from a place to itself
            const auto a = doc_.find(hold_.from), b = doc_.find(id);
            if (a && b) for (const auto &x : doc_.castsAround(a->in)) for (const auto &y : doc_.castsAround(b->in)) if (x.second == y.second) return f.goals;
        }
        f.untried = spotsOf(*carve(code));
    }
    const auto tryIt = [&](qsizetype k) { if (const auto g = judge(id, f, f.untried.takeAt(k))) f.goals << *g; };
    if (near) {
        for (qsizetype k = f.untried.size(); k-- > 0;) if (away(f.untried[k], *near) < kNear || (f.untried[k].slot.over >= 0 && f.untried[k].rect.contains(*near) && f.untried[k].rect.height() <= face::row)) tryIt(k);
    } else {
        QElapsedTimer spent;
        for (spent.start(); !f.untried.isEmpty() && spent.nsecsElapsed() < 3000000;) tryIt(f.untried.size() - 1);
        if (!f.untried.isEmpty()) update();
    }
    return f.goals;
}

PartId Canvas::totemUnder(QPointF world, QPointF *local) const {
    for (int si = int(seen_.size()) - 1; si >= 0; --si)
        for (int i = int(seen_[si].st.parts.size()) - 1; i >= 0; --i) {
            const Placed &pl = seen_[si].st.parts[i];
            if (pl.part->kind != PartKind::Totem) continue;
            const QPointF at = world - (seen_[si].origin + pl.at - QPointF(0, pl.h));
            if (!QRectF(-pl.r - 16, -5, 2 * pl.r + 32, pl.h + 10).contains(at)) continue;
            if (local) *local = at;
            return pl.part->id;
        }
    return 0;
}

void Canvas::aimBlock(QPointF screen) {
    const QPointF w = toWorld(screen);
    carryAt_ = w;
    toRack_ = screen.x() < rack();
    goal_.reset();
    over_ = 0;
    const QString noun = nounOf(hold_.text, hold_.tag);
    if (toRack_) { Q_EMIT said(hold_.copy ? QStringLiteral("Let go to leave it") : QStringLiteral("Let go here to throw %1 away").arg(noun)); return; }
    QPointF local;
    over_ = totemUnder(w, &local);
    if (!over_) {
        const Hit h = hitTest(screen);
        blocked_ = h.what != Hit::Nothing && h.what != Hit::Belt;
        if (blocked_) Q_EMIT said(QStringLiteral("Blocks go on totems, or on open floor"));
        else if (hold_.tag == Tag::Control) { blocked_ = true; Q_EMIT said(QStringLiteral("A control goes on a play. To throw it away, take it to the rack")); }
        else if (hold_.tag == Tag::Binding) { blocked_ = true; Q_EMIT said(QStringLiteral("A name goes among the names of a let or a share. To throw it away, take it to the rack")); }
        else if (hold_.tag == Tag::Aim) { blocked_ = true; Q_EMIT said(QStringLiteral("This only means something in rotate, swap, trade and the like. To throw it away, take it to the rack")); }
        else Q_EMIT said(QStringLiteral("Let go to lay %1 on the floor by itself. It will not play there").arg(noun));
        return;
    }
    const CarvedPtr c = carve(faceOf(over_));
    double best = kNear;
    for (const Goal &g : goalsOn(over_, local)) {
        const double d = g.fills && g.spot.rect.contains(local) ? 0 : away(g.spot, local);
        if (d < best) { best = d; goal_ = g; }
    }
    if (!goal_) { Q_EMIT said(QStringLiteral("%1 does not fit here").arg(noun)); return; }
    const auto wordAt = [&](int n) { return n < 0 ? QString() : nounOf(textOf(*c, n), c->nodes[size_t(n)].tag); };
    QString say;
    if (goal_->fills) say = QStringLiteral("Let go to put %1 here").arg(noun);
    else if (goal_->swap) say = QStringLiteral("Let go and %1 and %2 change places").arg(noun, wordAt(goal_->spot.slot.over));
    else if (goal_->spot.slot.over >= 0) say = QStringLiteral("Let go to put %1 in place of %2").arg(noun, wordAt(goal_->spot.slot.over));
    else {
        const Node &in = c->nodes[size_t(goal_->spot.slot.parent)];
        say = in.op == Op::Run ? QStringLiteral("Let go to put %1 here").arg(noun) : QStringLiteral("Let go to put %1 in this %2").arg(noun, in.tag == Tag::Bindings ? c->nodes[size_t(in.parent)].value : in.value);
    }
    const bool emptied = (hold_.from != over_ && !hold_.copy && carve(goal_->back)->holes > carve(faceOf(hold_.from))->holes) || carve(goal_->next)->holes > c->holes;
    QStringList lost = strangers(over_, faceOf(over_), goal_->next);
    if (goal_->swap && !goal_->back.isEmpty()) lost += strangers(hold_.from, faceOf(hold_.from), goal_->back);       // and for what goes the other way
    if (!lost.isEmpty()) say += QStringLiteral(". Nothing there is called %1").arg(lost.join(QStringLiteral(" or ")));
    else if (emptied) say += QStringLiteral(". It leaves an empty place. Until that is filled, its totem plays what it had");
    Q_EMIT said(say);
}

// Lays a piece of code on the floor, as a totem of its own that nothing turns: in the nearest place to where it is let go that is clear of what stands there.
PartId Canvas::lay(Document &d, const QString &text, int ticks, QPointF at) const {
    Part p = makeTotem({}, ticks);
    if (!write(p, tidied(text))) return 0;
    const double r = form::radius(p) + carve(p.face())->overhang + 4, h = form::height(p);
    at = clearOf(d, r, r, h, at);
    p.id = d.fresh();
    const PartId id = p.id;
    return d.stand({p}, at.x(), at.y(), false) ? id : 0;
}

// A loose totem with nothing left on it is nothing.
void Canvas::clear(Document &d, PartId id) {
    const Part *p = d.part(id);
    const Sculpture *s = p ? d.sculpture(d.sculptureOf(id)) : nullptr;
    if (!s || !p->face().trimmed().isEmpty() || s->foot || s->belt || s->stack.size() != 1 || s->stack[0].id != id) return;
    Stack gone;
    d.take(id, false, &gone);
}

bool Canvas::apply(const Goal &g) {
    const PartId from = hold_.copy ? 0 : hold_.from;
    const Seen *home = seen(doc_.sculptureOf(g.part));
    const QPointF beside = home ? QPointF(home->s->x + home->st.right + 90, home->s->y) : QPointF();
    const QString next = tidied(g.next), back = tidied(g.back);
    const bool atom = !g.left.startsWith(u'(') || g.left.contains(QStringLiteral("(of "));            // a word is not worth a place on the floor
    return edit([&](Document &d) {
        Part *p = d.part(g.part);
        if (!p || !write(*p, next)) return false;
        const int ticks = p->a;
        if (from && from != g.part) {
            Part *q = d.part(from);
            if (!q || !write(*q, back)) return false;
            clear(d, from);
        }
        if (!atom) lay(d, g.left, ticks, beside);
        return true;
    });
}

// The top left of what is in the hand: below and to the right of the pointer, so that where it is going can be seen.
QPointF Canvas::inHand() const { return carryAt_ + QPointF(9, 9) / std::max(0.6, zoom_); }

void Canvas::dropBlock() {
    const Hold hold = hold_;
    const std::optional<Goal> goal = goal_;
    const PartId over = over_;
    const bool away = toRack_, blocked = blocked_;
    const QPointF held = inHand();
    if (goal) {
        apply(*goal);
        cancel();
        select(goal->part);
        return;
    }
    const CarvedPtr c = carve(faceOf(hold.from));
    const int node = nodeAtPath(*c, hold.path);
    const Part *source = shown_.part(hold.from);
    const int ticks = source ? source->a : 16;
    cancel();
    if (over || (blocked && !away)) return;                     // it goes back where it was
    if (node <= 0 || textOf(*c, node) != hold.text) { Q_EMIT said(QStringLiteral("A totem rewrote that while it was in your hand, so it stays")); return; }
    const QString rest = tidied(without(*c, node));
    PartId made = 0;
    edit([&](Document &d) {
        if (!hold.copy) {
            Part *q = d.part(hold.from);
            if (!q || !write(*q, rest)) return false;
            clear(d, hold.from);
        } else if (away) return false;
        if (!away) {                                            // just where it was seen in the hand
            Part as = makeTotem({}, ticks);
            if (!write(as, hold.text)) return false;
            made = lay(d, hold.text, ticks, held + QPointF(form::radius(as), form::height(as)));
        }
        return true;
    });
    select(made ? made : doc_.part(hold.from) ? hold.from : 0);
}

// ---- Choosing

QList<Choice> Canvas::choicesAt(PartId id, const Slot &to, bool around) const {
    const QString code = faceOf(id);
    const CarvedPtr c = carve(code);
    static const Part blank = makeTotem({});                    // one that is not there yet
    const Part *p = id ? shown_.part(id) : &blank;
    QList<Choice> out;
    if (!p) return out;
    const auto fits = [&](const QString &text, Tag tag) {
        if (!suits(*c, to, tag)) return false;
        const QString next = put(*c, to, text);
        return readable(code, next) && strangers(id, code, next).isEmpty();
    };
    const auto colour = [](const char *text) { const CarvedPtr m = carve(QString::fromLatin1(text)); return panelColour(m->nodes.back()); };
    if (around) {                                               // what can go round it
        const QString inside = textOf(*c, to.over);
        for (const Make &m : makes()) {
            if (!*m.around) continue;
            QString text = QString::fromLatin1(m.around);
            text.replace(text.indexOf(u'?'), 1, inside);
            const OpInfo *o = nullptr;
            for (const OpInfo &x : operators()) if (x.op == m.op) o = &x;
            if (fits(text, Tag::Form)) out << Choice{QString::fromLatin1(o->name), QString::fromLatin1(o->help), text, colour(m.fresh)};
        }
        return out;
    }
    const int over = to.over;
    const Node *was = over >= 0 ? &c->nodes[size_t(over)] : nullptr;
    const Registry *reg = player_ ? &player_->registry() : nullptr;
    if (was && was->tag == Tag::Instrument) {
        if (reg) for (const QString &k : reg->keys()) if (k != was->value) out << Choice{k, QString(), k, paint::control};
        return out;
    }
    const int within = over >= 0 ? was->parent : to.parent;
    if (c->nodes[size_t(within)].op == Op::Play && reg) {
        if (const InstrumentPtr def = reg->find(c->nodes[size_t(c->nodes[size_t(within)].kids[0])].value))
            for (const ControlSpec &k : def->controls) {
                const QString text = u':' + k.key + u' ' + formatNumber(k.def);
                if (fits(text, Tag::Control)) out << Choice{u':' + k.key, QStringLiteral("%1 to %2").arg(formatNumber(k.min), formatNumber(k.max)), text, paint::control};
            }
        return out;
    }
    if (c->nodes[size_t(within)].tag == Tag::Bindings) {
        for (const char *n : {"a", "b", "c", "d", "e", "f", "steps", "level"}) {
            bool used = false;
            for (const Node &x : c->nodes) used |= x.tag == Tag::Declaration && x.value == QLatin1String(n);
            if (!used) out << Choice{QString::fromLatin1(n), QStringLiteral("A new name, which is 1 to begin with"), QStringLiteral("(%1 1)").arg(QLatin1String(n)), paint::name};
        }
        return out;
    }
    // Names first: they are what is particular to this totem.
    QStringList names;
    for (const Node &x : c->nodes) if (x.tag == Tag::Declaration && !names.contains(x.value)) names << x.value;
    for (const Given &g : flowAt(id).names) if (!names.contains(g.name)) names << g.name;
    const auto word = [&](const QString &text, const QString &detail, const QColor &colour) { if (fits(text, Tag::Reference) && (!was || was->value != text)) out << Choice{text, detail, text, colour}; };
    for (const QString &n : std::as_const(names)) word(n, QStringLiteral("A name"), paint::name);
    for (int i = 0; i < p->hears.size(); ++i) {
        const QString at = QStringLiteral("(of %1").arg(i + 1);
        if (fits(at + u')', Tag::Aim)) out << Choice{QStringLiteral("of %1").arg(i + 1), drumName(p->hears[i]), at + u')', paint::name};
        const Part *q = shown_.part(p->hears[i]);
        if (const CarvedPtr far = q && q->kind == PartKind::Totem ? carve(q->face()) : nullptr)
            for (const Node &x : far->nodes)
                if (x.tag == Tag::Declaration && fits(at + u' ' + x.value + u')', Tag::Aim)) out << Choice{QStringLiteral("of %1 %2").arg(i + 1).arg(x.value), drumName(p->hears[i]), at + u' ' + x.value + u')', paint::name};
    }
    const bool body = doing(*c, to);
    if (!body) {
        const struct { const char *text, *detail; } words[] = {{"clock", "Ticks so far"}, {"beat", "Beats so far"}, {"time", "Seconds so far"}, {"bpm", "Beats a minute"}, {"tpb", "Ticks to a beat"}, {"true", "Always"}, {"false", "Never"}};
        for (const auto &w : words) word(QString::fromLatin1(w.text), QString::fromLatin1(w.detail), paint::name);
        for (const char *n : {"0", "1", "2", "4", "8", "16", "0.5"}) if (fits(QString::fromLatin1(n), Tag::Number)) { out << Choice{QString::fromLatin1(n), QStringLiteral("Or type any other"), QString::fromLatin1(n), QString::fromLatin1(n).contains(u'.') ? paint::decimal : paint::whole}; if (*n == '1') break; }
    }
    if (reg) for (const QString &k : reg->keys()) if (const QString text = QStringLiteral("(play %1)").arg(k); fits(text, Tag::Form)) out << Choice{QStringLiteral("play ") + k, QStringLiteral("Play one note at this tick"), text, paint::sound};
    for (const Make &m : makes()) {
        const OpInfo *o = nullptr;
        for (const OpInfo &x : operators()) if (x.op == m.op) o = &x;
        if (body && !o->effect && o->category != QByteArray("Structure")) continue;             // a sum by itself does nothing there
        if (fits(QString::fromLatin1(m.fresh), Tag::Form)) out << Choice{QString::fromLatin1(o->name), QString::fromLatin1(o->help), QString::fromLatin1(m.fresh), colour(m.fresh)};
    }
    return out;
}

void Canvas::choose(PartId id, const Slot &to, bool around, QPointF screen) {
    const CarvedPtr c = carve(faceOf(id));
    const Tag was = to.over >= 0 ? c->nodes[size_t(to.over)].tag : Tag::Form;
    const QList<int> path = pathOf(*c, to.over >= 0 ? to.over : to.parent);
    const QString code = c->code;
    if (!chooser_) chooser_ = new Chooser(window());
    const auto tagOf = [was, to, c](const QString &text) {
        return text.startsWith(u':') ? Tag::Control : c->nodes[size_t(to.over >= 0 ? c->nodes[size_t(to.over)].parent : to.parent)].tag == Tag::Bindings ? Tag::Binding : was == Tag::Aim ? Tag::Aim : Tag::Form;
    };
    const QString title = around ? QStringLiteral("Put round it…") : was == Tag::Instrument ? QStringLiteral("Which sound…") : to.over >= 0 && was != Tag::Hole ? QStringLiteral("Change it for…") : QStringLiteral("Put here…");
    chooser_->open(mapToGlobal(screen.toPoint()) + QPoint(6, 6), title, choicesAt(id, to, around),
        [this, id, to, code, tagOf, around](const QString &text) {
            const CarvedPtr k = carve(code);
            const QString next = put(*k, to, text);
            if (around || !suits(*k, to, tagOf(text)) || !readable(code, next)) return Chooser::No;
            return strangers(id, code, next).isEmpty() ? Chooser::Sure : Chooser::Perhaps;
        },
        [this, id, to, code, path, was](const QString &text) {
            // It may have been rewritten while the list was open. The place is then the same place in what it is now.
            const CarvedPtr k = carve(faceOf(id));
            Slot now = to;
            if (k->code != code) {
                const int n = nodeAtPath(*k, path);
                if (n < 0 || (to.over >= 0 && k->nodes[size_t(n)].tag != was)) { Q_EMIT said(QStringLiteral("A totem rewrote that place while you were choosing")); return; }
                (to.over >= 0 ? now.over : now.parent) = n;
                if (to.over < 0) now.index = std::min(now.index, int(k->nodes[size_t(n)].kids.size()));
            }
            QString next = put(*k, now, text);
            if (was == Tag::Instrument && !readable(k->code, next) && player_) {             // the controls that the new sound does not have come off
                const InstrumentPtr def = player_->registry().find(text);
                for (bool any = true; any && def;) {
                    any = false;
                    const CarvedPtr m = carve(next);
                    const int play = m->nodes[size_t(nodeAtPath(*m, path))].parent;
                    for (int x : m->nodes[size_t(play)].kids) if (m->nodes[size_t(x)].tag == Tag::Control && def->controlIndex(m->nodes[size_t(x)].value) < 0) { next = without(*m, x); any = true; break; }
                }
            }
            if (!readable(k->code, next)) { Q_EMIT said(QStringLiteral("That does not fit there")); return; }
            QList<int> made = pathOf(*k, now.over >= 0 ? now.over : now.parent);
            if (now.over < 0) made << now.index;
            if (edit([&](Document &d) { Part *p = d.part(id); return p && write(*p, tidied(next)); }) && selected_ == id) selectPlaced(id, made);
        });
}

void Canvas::addBlock() {
    const Part *p = selectedPart();
    if (!p || p->kind != PartKind::Totem) { Q_EMIT said(QStringLiteral("Select a totem first, and then add a block to it")); return; }
    rebuild();
    QPointF o;
    const Placed *pl = placed(selected_, &o);
    if (pl) choose(selected_, {-1, 0, int(carve(p->face())->nodes[0].kids.size())}, false, toScreen(o + pl->at));
}

static constexpr double kBeside = 90;

void Canvas::layBlock(PartId id, int node) {
    const CarvedPtr k = carve(faceOf(id));
    hold_ = {id, pathOf(*k, node), textOf(*k, node), k->nodes[size_t(node)].tag, false};
    goal_.reset();
    over_ = 0;
    blocked_ = toRack_ = false;
    const Seen *home = seen(doc_.sculptureOf(id));
    carryAt_ = home ? QPointF(home->s->x + home->st.right + kBeside, home->s->y - 30) : QPointF();
    dropBlock();
}

void Canvas::throwBlock(PartId id, int node) {
    selectBlock(id, node);
    blockAct(QStringLiteral("delete"));
}

// What can be done to a block, or to the totem when it is none of them.
void Canvas::blockMenu(QMenu *menu, int raw, QPointF at) {
    const PartId id = selected_;
    const CarvedPtr c = carve(faceOf(id));
    const auto add = [&](const QString &text, const Slot &to, bool around = false) { if (!choicesAt(id, to, around).isEmpty()) menu->addAction(text, this, [this, id, to, around, at] { choose(id, to, around, at); }); };
    if (raw >= 0 && (raw >= int(c->nodes.size()) || (c->nodes[size_t(raw)].tag != Tag::Hole && holdOf(*c, raw) < 0))) raw = -1;
    if (raw >= 0) menu->addAction(QStringLiteral("Edit\tEnter"), this, [this, id, was = pathOf(*c, raw)] { if (const int n = nodeAtPath(*carve(faceOf(id)), was); n > 0) editBlock(id, n); });
    if (raw >= 0 && c->nodes[size_t(raw)].tag == Tag::Hole) add(QStringLiteral("Put Something Here…"), {raw, -1, 0});
    else if (raw >= 0) {
        const int node = holdOf(*c, raw);
        if (c->nodes[size_t(raw)].tag == Tag::Instrument) add(QStringLiteral("Another Sound…"), {raw, -1, 0});
        else add(QStringLiteral("Change For…"), {node, -1, 0});
        if (alone(*c, node)) add(QStringLiteral("Put Round It…"), {node, -1, 0}, true);
        const int parent = c->nodes[size_t(node)].parent, index = pathOf(*c, node).last();
        const QList<Slot> all = slotsOf(*c);
        if (all.contains(Slot{-1, parent, index})) { menu->addSeparator(); add(QStringLiteral("Add Before…"), {-1, parent, index}); add(QStringLiteral("Add After…"), {-1, parent, index + 1}); }
        if (const Slot in{-1, node, int(c->nodes[size_t(node)].kids.size())}; all.contains(in)) add(QStringLiteral("Add Inside…"), in);
        menu->addSeparator();
        const QList<int> path = pathOf(*c, node);
        const QString text = textOf(*c, node);
        using Act = void (Canvas::*)(PartId, int);
        const auto still = [this, id, path, text](Act act) {        // unless it was rewritten while the menu was open
            const CarvedPtr k = carve(faceOf(id));
            if (const int n = nodeAtPath(*k, path); n > 0 && textOf(*k, n) == text) (this->*act)(id, n);
        };
        menu->addAction(QStringLiteral("Pick Up\tX"), this, [still] { still(&Canvas::pickUpBlock); });
        if (alone(*c, node)) menu->addAction(QStringLiteral("Lay on the Floor\tShift+D"), this, [still] { still(&Canvas::layBlock); });
        menu->addAction(QStringLiteral("Throw Away\tBackspace"), this, [still] { still(&Canvas::throwBlock); });
    } else {
        add(QStringLiteral("Add at the Top…"), {-1, 0, 0});
        if (!c->nodes[0].kids.empty()) add(QStringLiteral("Add at the Bottom…"), {-1, 0, int(c->nodes[0].kids.size())});
    }
}

void Canvas::mouseDoubleClickEvent(QMouseEvent *ev) {
    rebuild();
    if (foldClick_) return;                                     // the rack went from under it at the first click
    const Hit h = ev->button() == Qt::LeftButton ? hitTest(ev->position()) : Hit{};
    const bool block = h.what == Hit::Block || h.what == Hit::Number || h.what == Hit::Empty;
    // A stack is brought near to be read. So is a totem too far off for its blocks to be told apart.
    if (h.what == Hit::Nothing && ev->button() == Qt::LeftButton && ev->position().x() >= rack()) {
        grab_ = Grab::None;
        newTotem(toWorld(ev->position()));
        return;
    }
    if (h.what == Hit::PartBody || h.what == Hit::Foot || (block && zoom_ < kWords)) {
        grab_ = Grab::None;
        if (const Seen *e = seen(h.sculpture)) frameOn(bounds(*e), toWorld(ev->position()));
        return;
    }
    if (!block) { mousePressEvent(ev); return; }
    grab_ = Grab::None;
    pressed_ = {};
    pressed_.what = Hit::Tile;                                  // the button coming up again has nothing more to say
    editBlock(h.part, h.hole);
}

// ---- Drawing

void Canvas::drawBlocks(QPainter &p) {
    const auto corner = [&](PartId id) { QPointF o; const Placed *pl = placed(id, &o); return pl ? o + pl->at - QPointF(0, pl->h) : QPointF(); };
    const auto rectOf = [&](PartId id, int node) { const CarvedPtr k = carve(faceOf(id)); for (const Box &b : k->boxes) if (b.node == node) return b.rect.translated(corner(id)); return QRectF(); };
    const auto outline = [&](const QRectF &r, double wide) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, wide + 2));
        p.drawRect(r);
        p.setPen(QPen(paint::accent, wide));
        p.drawRect(r);
    };
    if (const int n = blockNode(); n > 0 && grab_ != Grab::Block) outline(rectOf(selected_, n), 2);
    if (grab_ == Grab::None && hover_.what == Hit::Block && hover_.part == selected_) {
        const CarvedPtr c = carve(faceOf(selected_));
        if (hover_.hole < int(c->nodes.size())) if (const int n = holdOf(*c, hover_.hole); n > 0) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white, 2.4));
            p.drawRect(rectOf(selected_, n));
            p.setPen(QPen(paint::accent, 1.2));
            p.drawRect(rectOf(selected_, n));
        }
    }
    if (grab_ != Grab::Block) return;
    // A totem has rewritten one of the two meanwhile: what the move comes to is worked out afresh.
    if (const auto f = fits_.constFind(over_); over_ && !keyed_ && (f == fits_.cend() || f->code != faceOf(over_) || f->source != faceOf(hold_.from))) aimBlock(lastAt_);
    if (!hold_.copy) {                                          // the place that it came from, faint while it is away
        const CarvedPtr c = carve(faceOf(hold_.from));
        if (const int n = nodeAtPath(*c, hold_.path); n > 0) {
            const QRectF r = rectOf(hold_.from, n);
            p.fillRect(r, QColor(paint::wall.red(), paint::wall.green(), paint::wall.blue(), 170));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(paint::ink, 0.9, Qt::DashLine));
            p.drawRect(r);
        }
    }
    if (keyed_) {                                               // the block that it would go by, under the mark for the place itself
        const CarvedPtr c = carve(faceOf(keyTo_.id));
        if (!goal_ || goal_->spot.slot.over < 0) if (const QRectF r = blockRect(keyTo_.id, nodeAtPath(*c, keyTo_.path)); !r.isEmpty()) outline(r, 1.2);
    }
    if (over_) {
        const QPointF at = corner(over_);
        const auto mark = [&](const Goal &g, bool chosen) {
            const bool line = g.spot.slot.over < 0 && !g.fills;
            const QLineF l = g.spot.line.translated(at);
            const QRectF r = g.spot.rect.translated(at);
            if (!chosen) {                                      // where else it could go: a short mark at the start of each place
                if (g.spot.slot.over >= 0 && !g.fills) return;
                p.setPen(QPen(Qt::white, 1.6));
                if (line) p.drawLine(l.p1(), l.pointAt(std::min(1.0, 9 / std::max(1.0, l.length()))));
                else { p.setBrush(Qt::NoBrush); p.drawRect(r); }
                return;
            }
            p.setBrush(line ? QBrush(Qt::NoBrush) : QBrush(QColor(27, 92, 224, 50)));
            for (const auto &[colour, wide] : {std::pair{QColor(Qt::white), 4.6}, std::pair{paint::accent, 2.4}}) {
                p.setPen(QPen(colour, wide, Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin));
                if (line) p.drawLine(l);
                else p.drawRect(r);
            }
        };
        if (!keyed_) for (const Goal &g : goalsOn(over_, std::nullopt)) mark(g, false);
        if (goal_) mark(*goal_, true);
    }
    if (keyed_) return;                                         // it is not at the pointer. What is in the hand is said below
    const QPointF top = inHand();
    p.save();
    p.setOpacity(0.94);
    Part held = makeTotem({}, 16);
    const bool block = hold_.tag != Tag::Control && hold_.tag != Tag::Binding && hold_.tag != Tag::Aim && write(held, hold_.text);
    if (block) {
        Placed pl;
        pl.part = &held;
        pl.r = form::radius(held);
        pl.h = form::height(held);
        drawPart(p, pl, top + QPointF(pl.r, pl.h), Look{});
    } else {
        QFont f(QStringLiteral("Menlo"));
        f.setStyleHint(QFont::Monospace);
        f.setPixelSize(10);
        p.setFont(f);
        QString text = hold_.text.simplified();
        if (text.startsWith(u'(')) text = text.mid(1, text.size() - 2);
        if (text.size() > 30) text = text.left(29) + QStringLiteral("…");
        const QRectF r(top, QSizeF(QFontMetricsF(f).horizontalAdvance(text) + 8, face::row));
        const QColor colour = hold_.tag == Tag::Control ? paint::control : paint::name;
        p.setPen(QPen(colour.darker(150), 0.8));
        p.setBrush(colour);
        p.drawRect(r);
        p.setPen(hold_.tag == Tag::Control ? paint::ink : QColor(Qt::white));
        p.drawText(r, Qt::AlignCenter, text);
    }
    p.restore();
}

}
