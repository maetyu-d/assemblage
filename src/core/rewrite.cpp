#include "core/rewrite.h"
#include <QSet>
#include <algorithm>
#include <cmath>

namespace turnings {

static constexpr int kPast = 24;            // more than can happen between a change and its being seen
static constexpr int kAtOnce = 64;          // changes in one moment, on the whole floor

template <class F> static void each(Stack &s, F &&f) { for (Part &p : s) { f(p); each(p.left, f); each(p.right, f); } }
template <class F> static void each(const Stack &s, F &&f) { for (const Part &p : s) { f(p); each(p.left, f); each(p.right, f); } }

Shape shapeOf(const Part &p) { return {p.code, p.kind == Kind::Cam ? p.steps : QList<int>(), p.pegs, p.asleep}; }
static void put(Part &p, const Shape &s) {
    p.code = s.code;
    if (p.kind == Kind::Cam) p.steps = s.steps;
    p.pegs = s.pegs;
    p.asleep = s.asleep;
}

bool byHand(const Rewritten &r, const Part &made) {
    const Shape s = shapeOf(made);
    return s != r.was && s != r.now && !r.past.contains(s);
}

bool rewrites(const Document &d) {
    bool any = false;
    for (const Sculpture &s : d.sculptures) each(s.stack, [&](const Part &p) { any |= p.kind == Kind::Totem && totem::carve(p.code)->rewrites; });
    return any;
}

Document become(const Document &made, const Became &b, const Rooms &rooms) {
    Document d = made;
    if (b.parts.isEmpty() && rooms.isEmpty()) return d;
    for (Sculpture &s : d.sculptures) each(s.stack, [&](Part &p) {
        if (const auto r = rooms.constFind(p.id); r != rooms.cend()) { p.tall = r->tall; p.far = r->far; p.wide = r->wide; p.naps = r->naps; }
        const auto it = b.parts.constFind(p.id);
        if (it == b.parts.cend() || byHand(*it, p)) return;
        put(p, it->now);
        p.before = it->before;
    });
    return d;
}

struct Found { Place place; const Part *part = nullptr; totem::CarvedPtr carved; int node = -1; QString why; };
static Found find(const Document &d, const Place &at, bool list) {
    Found f{at, d.part(at.part), {}, -1, {}};
    if (!f.part) { f.why = QStringLiteral("what it would change is gone"); return f; }
    if (f.part->kind == Kind::Cam || f.part->kind == Kind::Drum) {
        if (!at.name.isEmpty() || !list) f.why = QStringLiteral("a %1 has no names on it").arg(f.part->kind == Kind::Cam ? QStringLiteral("cam") : QStringLiteral("drum"));
        return f;
    }
    if (f.part->kind != Kind::Totem) { f.why = QStringLiteral("only totems, cams and drums can be rewritten"); return f; }
    if (at.name.isEmpty()) { f.why = QStringLiteral("a totem can have many lists, so say which, as in (of 1 steps)"); return f; }
    f.carved = totem::carve(f.part->code);
    f.node = f.carved->ok() ? totem::placeOf(*f.carved, at.name, at.nth) : -1;
    if (f.node < 0) { f.why = QStringLiteral("nothing there is called '%1'").arg(at.name); return f; }
    const totem::Node &n = f.carved->nodes[size_t(f.node)];
    if (list ? n.op != totem::Op::List : n.tag != totem::Tag::Number) f.why = QStringLiteral("'%1' is not a %2 written out").arg(at.name, list ? QStringLiteral("list") : QStringLiteral("number"));
    return f;
}

static Found find(const Document &d, PartId by, const totem::Aim &a, bool list) {
    Place at{by, a.name, a.nth};
    if (a.from) at.part = a.from;
    if (a.ring > 0) {
        const Part *me = d.part(by);
        if (!me || a.ring > me->hears.size()) return {at, nullptr, {}, -1, QStringLiteral("its ring is dragged to nothing that is number %1").arg(a.ring)};
        at.part = me->hears[a.ring - 1];
    }
    return find(d, at, list);
}

// The steps of a cam or the pegs of a drum as a list written out, and back.
static QString listOf(const Part &p) {
    QStringList s{QStringLiteral("(list")};
    if (p.kind == Kind::Cam) for (int v : p.steps) s << QString::number(v);
    else for (quint8 v : p.pegs) s << QString::number(v);
    return s.join(u' ') + u')';
}
static bool fill(const Part &p, const QString &list, Shape *out, QString *why) {
    const totem::CarvedPtr c = totem::carve(QStringLiteral("(len %1)").arg(list));
    QList<int> v;
    if (c->ok())
        for (int k : c->nodes[size_t(c->nodes[size_t(c->nodes[0].kids[0])].kids[0])].kids) {
            const totem::Node &n = c->nodes[size_t(k)];
            if (n.tag != totem::Tag::Number || n.num != std::floor(n.num)) { v.clear(); break; }
            v << int(std::clamp(n.num, -1e6, 1e6));
        }
    const bool cam = p.kind == Kind::Cam;
    const int lo = cam ? lowestStep(p) : 0, hi = cam ? highestStep(p) : int(kLong);
    if (v.isEmpty() || std::any_of(v.cbegin(), v.cend(), [&](int x) { return x < lo || x > hi; })) {
        *why = QStringLiteral("%1 need whole numbers from %2 to %3").arg(cam ? QStringLiteral("the steps of that cam") : QStringLiteral("the pegs of a drum")).arg(lo).arg(hi);
        return false;
    }
    if (cam) out->steps = v;
    else { out->pegs.clear(); for (int x : v) out->pegs << quint8(x); }
    return true;
}

static bool readable(const QString &code, QString *why) {
    const totem::CarvedPtr c = totem::carve(code);
    if (!c->ok()) *why = QStringLiteral("it would not fit there: ") + c->error;
    return c->ok();
}
static QString written(const Found &f) { return f.carved ? totem::textOf(*f.carved, f.node) : listOf(*f.part); }
static bool give(const Found &to, const QString &list, Shape *out, QString *why) {
    if (!to.carved) return fill(*to.part, list, out, why);
    out->code = totem::spliced(*to.carved, to.node, list);
    return readable(out->code, why);
}

Rooms roomsFor(const Document &d) {
    Rooms out;
    if (!rewrites(d)) return out;
    // Whatever can change places with something can come to where anything else in the same ring of exchanges is.
    struct Ring { QList<Place> places; bool lists; };
    QList<Ring> rings;
    QSet<PartId> naps;
    const std::vector<Drive> all = drives(d, 0);
    for (size_t i = 0; i < all.size(); ++i)
        climb(d.sculptures[i].stack, all[i].flow, {d.sculptures[i].id, 0}, [&](const Part &p, const Flow &f, const StackRef &, int) {
            if (p.kind != Kind::Totem) return;
            const totem::CarvedPtr c = totem::carve(p.code);
            if (!c->rewrites) return;
            const auto names = f.names + totem::reckon(*c, worldOf(p, f, 0, false), totem::Ask::Bends).shares;
            for (const totem::Node &n : c->nodes) {
                if (n.tag == totem::Tag::Form && (n.op == totem::Op::Wake || n.op == totem::Op::Park)) {
                    const auto who = n.kids.empty() ? std::optional(totem::Aim{totem::Aim::kAll, {}, 0, 0}) : totem::aimOf(*c, n.kids[0], &names);
                    const int ring = who ? who->ring : totem::Aim::kAll;
                    if (ring == totem::Aim::kSelf) naps << p.id;
                    else for (int i = 0; i < p.hears.size(); ++i) if (ring == totem::Aim::kAll || ring == i + 1) naps << p.hears[i];
                    continue;
                }
                const bool lists = n.op != totem::Op::Swap;
                if (n.op != totem::Op::Swap && n.op != totem::Op::Trade && n.op != totem::Op::Handover) continue;
                const auto a = totem::aimOf(*c, n.kids[0], &names), b = totem::aimOf(*c, n.kids[1], &names);
                if (!a || !b) continue;
                const Found x = find(d, p.id, *a, lists), y = find(d, p.id, *b, lists);
                if (!x.why.isEmpty() || !y.why.isEmpty()) continue;
                Ring ring{{x.place, y.place}, lists};
                rings.removeIf([&](const Ring &r) {
                    if (r.lists != lists || (!r.places.contains(x.place) && !r.places.contains(y.place))) return false;
                    for (const Place &q : r.places) if (!ring.places.contains(q)) ring.places << q;
                    return true;
                });
                rings << ring;
            }
        });
    for (const Ring &r : std::as_const(rings))
        for (const Place &at : r.places) {
            const Found f = find(d, at, r.lists);
            const double now = form::seat(*f.part, {});
            double most = now;
            Room &room = out[at.part];
            if (room.tall == 0) room = {now, form::travel(*f.part), form::spread(*f.part)};
            for (const Place &from : r.places) {
                if (from == at) continue;
                Part p = *f.part;
                Shape s = shapeOf(p);
                QString why;
                if (!give(f, written(find(d, from, r.lists)), &s, &why)) continue;
                put(p, s);
                most = std::max(most, form::seat(p, {}));
                room.far = std::max(room.far, form::travel(p));
                room.wide = std::max(room.wide, form::spread(p));
            }
            room.tall += most - now;                            // two lists on one totem can both be long
        }
    for (PartId id : std::as_const(naps)) if (const Part *p = d.part(id); p && sounds(*p)) out[id].naps = true;
    return out;
}

void Rewriter::remake() {
    if (became_.parts.isEmpty() && rooms_.isEmpty()) now_.reset();
    else now_ = std::make_shared<const Document>(become(*made_, became_, rooms_));
}

void Rewriter::follow(std::shared_ptr<const Document> made) {
    if (made == made_ && !stale_) return;
    made_ = std::move(made);
    stale_ = false;
    // Whatever was changed by hand is as the hand left it, and what was on its way there is called off.
    QList<PartId> hand;
    for (auto it = became_.parts.begin(); it != became_.parts.end();) {
        const Part *p = made_->part(it.key());
        if (p && !byHand(*it, *p)) { it->was = shapeOf(*p); ++it; continue; }
        hand << it.key();
        it = became_.parts.erase(it);
    }
    std::erase_if(became_.coming, [&](const Coming &c) {
        for (PartId id : {c.by, c.a.part, c.b.part}) if (hand.contains(id) || !made_->part(id)) return true;
        return false;
    });
    became_.skipped.removeIf([&](auto it) { return !made_->part(it.key()); });
    rooms_ = roomsFor(*made_);
    remake();
}

void Rewriter::change(const Place &at, const Shape &to, double when, const Ears *ears) {
    const Part *p = now().part(at.part);
    if (!p) return;
    const Shape was = shapeOf(*p);
    if (was == to) return;
    // What stands on a striker goes on from where it is, however the count of the past comes out now.
    bool counted = false;
    if (sounds(*p)) for (const Sculpture &s : now().sculptures) each(s.stack, [&](const Part &q) { counted |= isStriker(q); });
    const double knocks = counted ? knocked(now(), at.part, when, ears) : 0;
    auto it = became_.parts.find(at.part);
    if (it == became_.parts.end()) it = became_.parts.insert(at.part, Rewritten{was, was, {}, 0, -1, {}, 0});
    it->past << it->now;
    if (it->past.size() > kPast) it->past.removeFirst();
    it->now = to;
    it->at = when;
    it->name = at.name;
    it->nth = at.nth;
    remake();
    if (!counted) return;
    const double off = knocks - knocked(now(), at.part, when, ears);
    if (off == 0) return;
    it->before += off;
    remake();
}

// Both ends change or neither does. Says why not.
QString Rewriter::exchange(const Place &a, const Place &b, bool lists, double at, const Ears *ears) {
    if (a == b) return QStringLiteral("it needs two different %1").arg(lists ? QStringLiteral("lists") : QStringLiteral("numbers"));
    const Found f = find(now(), a, lists), g = find(now(), b, lists);
    if (!f.why.isEmpty()) return f.why;
    if (!g.why.isEmpty()) return g.why;
    for (const Found *x : {&f, &g}) if (x->carved && !totem::loose(*x->carved, x->node)) return QStringLiteral("a list that uses a name cannot leave its place");
    const QString mine = written(f), other = written(g);
    QString why;
    if (a.part == b.part) {                                     // both in one totem
        const totem::Node &m = f.carved->nodes[size_t(f.node)], &n = f.carved->nodes[size_t(g.node)];
        if (m.from < n.to && n.from < m.to) return QStringLiteral("one list is inside the other");
        const bool first = m.from > n.from;                     // the later one first, so that the earlier stays where it is
        const QString &code = f.carved->code;
        const totem::Node &late = first ? m : n, &early = first ? n : m;
        Shape s = shapeOf(*f.part);
        s.code = code.left(early.from) + (first ? mine : other) + code.mid(early.to, late.from - early.to) + (first ? other : mine) + code.mid(late.to);
        if (!readable(s.code, &why)) return why;
        change(a, s, at, ears);
        return {};
    }
    Shape s = shapeOf(*f.part), t = shapeOf(*g.part);
    if (!give(f, other, &s, &why) || !give(g, mine, &t, &why)) return why;
    change(a, s, at, ears);
    change(b, t, at, ears);
    return {};
}

bool Rewriter::land(double from, double to, bool opening, const Ears *ears) {
    if (became_.coming.empty()) return false;
    if (held_) { became_.coming.clear(); return true; }
    // Every tick of whoever called it is one tick nearer.
    QHash<PartId, int> ticks;
    std::vector<Pluck> found;
    const std::vector<Drive> before = drives(now(), from, ears), after = drives(now(), to, ears);
    for (size_t i = 0; i < after.size(); ++i) if (after[i].turning) plucks(now().sculptures[i].stack, before[i].flow, after[i].flow, opening, &found);
    for (const Pluck &p : found) ++ticks[p.drum];
    bool any = false;
    std::vector<Coming> due;
    std::erase_if(became_.coming, [&](Coming &c) {
        const Part *by = now().part(c.by);
        if (!by || by->asleep) return any = true;               // called off
        const int n = ticks.value(c.by);
        any |= n > 0;
        c.left -= n;
        if (c.left > 0) return false;
        due.push_back(c);
        return true;
    });
    for (const Coming &c : due) {
        const QString why = exchange(c.a, c.b, true, from, ears);
        if (why.isEmpty()) became_.skipped.remove(c.by);
        else became_.skipped.insert(c.by, why);
    }
    return any;
}

bool Rewriter::apply(const std::vector<Asked> &asked, double to, const Ears *ears) {
    if (held_ || asked.empty()) return false;
    std::vector<const Asked *> order;
    for (const Asked &a : asked) order.push_back(&a);
    std::stable_sort(order.begin(), order.end(), [](const Asked *a, const Asked *b) { return a->at < b->at; });
    bool any = false;
    int done = 0;
    QList<QPair<double, Place>> claimed;                        // of two that want the same thing at the same moment, the first has it
    for (const Asked *asks : order) {
        const PartId by = asks->by;
        const auto skip = [&](const QString &why) { if (became_.skipped.value(by) != why) { became_.skipped.insert(by, why); any = true; } };
        const auto taken = [&](const Place &p) {
            for (const auto &[at, q] : std::as_const(claimed)) if (p == q && asks->at - at < kSame) { skip(QStringLiteral("something else changed the same thing at the same moment")); return true; }
            return false;
        };
        for (const totem::Edit &e : asks->edits) {
            using totem::Op, totem::Aim;
            if (++done > kAtOnce) { skip(QStringLiteral("too much is being changed at once")); break; }
            if (e.op == Op::Wake || e.op == Op::Park) {
                const Part *me = now().part(by);
                if (!me) continue;
                QList<PartId> which;
                if (e.a.ring == Aim::kSelf) which << by;
                else if (e.a.ring == Aim::kAll) which = me->hears;
                else if (e.a.ring <= me->hears.size()) which << me->hears[e.a.ring - 1];
                QString why = which.isEmpty() ? QStringLiteral("its ring is dragged to nothing it could %1").arg(e.op == Op::Wake ? QStringLiteral("wake") : QStringLiteral("park")) : QString();
                for (PartId id : std::as_const(which)) {
                    const Part *p = now().part(id);
                    if (!p) continue;
                    if (!sounds(*p)) { if (e.a.ring > 0) why = QStringLiteral("a cam makes no sound, so it cannot be woken or parked"); continue; }
                    Shape s = shapeOf(*p);
                    if (s.asleep == (e.op == Op::Park)) continue;
                    s.asleep = e.op == Op::Park;
                    change({id, {}, 0}, s, to, ears);
                    any = true;
                }
                if (!why.isEmpty()) skip(why);
                else any |= became_.skipped.remove(by);
                continue;
            }
            const bool two = e.op != Op::Rotate, lists = e.op != Op::Swap;
            const Found f = find(now(), by, e.a, lists), g = two ? find(now(), by, e.b, lists) : f;
            if (!f.why.isEmpty() || !g.why.isEmpty()) { skip(f.why.isEmpty() ? g.why : f.why); continue; }
            if (e.op == Op::Handover) {
                // One that is on its way is not called again until it lands.
                if (std::any_of(became_.coming.begin(), became_.coming.end(), [&](const Coming &c) { return c.by == by && c.node == e.node; })) continue;
                became_.coming.push_back({by, e.node, f.place, g.place, e.ahead, e.ahead});
                any = true;
                continue;
            }
            if (taken(f.place) || (two && taken(g.place))) continue;
            QString why;
            if (two) why = exchange(f.place, g.place, lists, to, ears);
            else {
                Shape s = shapeOf(*f.part);
                const auto turn = [&](auto &v) {
                    if (v.isEmpty()) return;
                    const double n = double(v.size());
                    std::rotate(v.begin(), v.begin() + qsizetype(e.by - std::floor(e.by / n) * n), v.end());
                };
                if (f.carved) s.code = totem::rotated(*f.carved, f.node, e.by);
                else if (f.part->kind == Kind::Cam) turn(s.steps);
                else turn(s.pegs);
                if (f.carved && !totem::carve(s.code)->ok()) why = QStringLiteral("it could not be read that way round");
                else change(f.place, s, to, ears);
            }
            if (!why.isEmpty()) { skip(why); continue; }
            became_.skipped.remove(by);
            claimed << qMakePair(asks->at, f.place);
            if (two) claimed << qMakePair(asks->at, g.place);
            any = true;
        }
    }
    return any;
}

}
