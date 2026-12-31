#include "core/blocks.h"
#include <algorithm>
#include <cmath>

namespace turnings::totem {

static const Node &at(const Carved &c, int n) { return c.nodes[size_t(n)]; }
static int indexOf(const Carved &c, int node) {
    const auto &kids = at(c, at(c, node).parent).kids;
    return int(std::find(kids.begin(), kids.end(), node) - kids.begin());
}
static int fixedOf(const Node &n) {
    if (n.tag == Tag::Binding) return 2;
    if (n.tag == Tag::Control) return 1;
    if (n.tag != Tag::Form || n.op == Op::Run) return 0;
    const OpInfo *o = findOperator(n.value);
    return o ? int(o->fixed.size()) : 0;
}

bool movable(const Carved &c, int node) {
    if (node <= 0 || node >= int(c.nodes.size())) return false;
    switch (at(c, node).tag) {
    case Tag::Form: case Tag::Number: case Tag::Boolean: case Tag::Reference: case Tag::Control: case Tag::Binding: case Tag::Aim: return true;
    default: return false;
    }
}

int holdOf(const Carved &c, int node) {
    while (node > 0 && !movable(c, node)) {
        if (at(c, node).tag == Tag::Hole) return -1;
        node = at(c, node).parent;
    }
    return node > 0 ? node : -1;
}

bool alone(const Carved &c, int node) {
    const Tag t = at(c, node).tag;
    return t == Tag::Form || t == Tag::Number || t == Tag::Boolean || t == Tag::Reference;
}

bool holds(const Carved &c, int outer, int inner) {
    for (; inner >= 0; inner = at(c, inner).parent) if (inner == outer) return true;
    return false;
}

QList<Slot> slotsOf(const Carved &c) {
    QList<Slot> out;
    if (!c.readable()) return out;
    for (int i = 0; i < int(c.nodes.size()); ++i) {
        const Node &n = at(c, i);
        if (n.parent < 0 && i != 0) continue;                   // a wrapping that came off
        const bool form = n.tag == Tag::Form;
        const OpInfo *o = form && n.op != Op::Run ? findOperator(n.value) : nullptr;
        const int fixed = fixedOf(n);
        for (int k = 0; k < int(n.kids.size()); ++k) {
            const Tag t = at(c, n.kids[size_t(k)]).tag;
            if (t != Tag::Bindings && t != Tag::Params && t != Tag::Declaration && t != Tag::Instrument) out << Slot{n.kids[size_t(k)], -1, 0};
        }
        const bool more = n.tag == Tag::Bindings || (form && (n.op == Op::Run || (o && o->rest != Role::None && (o->restMax < 0 || int(n.kids.size()) - fixed < o->restMax))));
        if (more) for (int k = fixed; k <= int(n.kids.size()); ++k) out << Slot{-1, i, k};
    }
    return out;
}

bool suits(const Carved &c, const Slot &s, Tag what) {
    const auto sort = [](Tag t) { return t == Tag::Binding ? 1 : t == Tag::Control ? 2 : 0; };
    if (s.over >= 0) return sort(at(c, s.over).tag) == sort(what);
    const Node &n = at(c, s.parent);
    return (n.tag == Tag::Bindings ? 1 : n.op == Op::Play ? 2 : 0) == sort(what);
}

QList<int> pathOf(const Carved &c, int node) {
    QList<int> out;
    for (; node > 0 && at(c, node).parent >= 0; node = at(c, node).parent) out.prepend(indexOf(c, node));
    return out;
}
int nodeAtPath(const Carved &c, const QList<int> &path) {
    int n = 0;
    for (int k : path) {
        if (k < 0 || k >= int(at(c, n).kids.size())) return -1;
        n = at(c, n).kids[size_t(k)];
    }
    return n;
}

namespace {
struct Change { int from, to; QString text; };

QString changed(const Carved &c, QList<Change> all) {
    std::stable_sort(all.begin(), all.end(), [](const Change &a, const Change &b) { return a.from > b.from; });       // from the last, so that the places before stay
    QString out = c.code;
    for (const Change &x : all) out.replace(x.from, x.to - x.from, x.text);
    return out.trimmed();
}

Change putting(const Carved &c, const Slot &s, const QString &text) {
    if (s.over >= 0) return {at(c, s.over).from, at(c, s.over).to, text};
    const Node &n = at(c, s.parent);
    const QString gap = s.parent == 0 ? QStringLiteral("\n") : QStringLiteral(" ");
    if (s.index < int(n.kids.size())) { const int p = at(c, n.kids[size_t(s.index)]).from; return {p, p, text + gap}; }
    if (!n.kids.empty()) { const int p = at(c, n.kids.back()).to; return {p, p, gap + text}; }
    const int p = s.parent == 0 ? int(c.code.size()) : n.to - 1;
    return {p, p, gap + text};
}

Change taking(const Carved &c, int node, bool needed) {
    const Node &n = at(c, node);
    if (needed) return {n.from, n.to, QStringLiteral("?")};
    // The space beside it goes too: before it, or after it when it is the first.
    int from = n.from, to = n.to;
    const auto &kids = at(c, n.parent).kids;
    if (indexOf(c, node) == 0 && kids.size() > 1) while (to < c.code.size() && c.code[to].isSpace()) ++to;
    else while (from > 0 && c.code[from - 1].isSpace()) --from;
    return {from, to, {}};
}

bool needed(const Carved &c, int node) {
    const Node &p = at(c, at(c, node).parent);
    if (p.op == Op::Run || p.tag == Tag::Bindings) return false;
    if (indexOf(c, node) < fixedOf(p)) return true;
    const OpInfo *o = findOperator(p.value);
    return o && int(p.kids.size()) - int(o->fixed.size()) <= o->restMin;
}
}

QString put(const Carved &c, const Slot &s, const QString &text) { return changed(c, {putting(c, s, text)}); }
QString without(const Carved &c, int node) { return changed(c, {taking(c, node, needed(c, node))}); }

QString moved(const Carved &c, int node, const Slot &s) {
    if (!suits(c, s, at(c, node).tag)) return {};
    const QString text = textOf(c, node);
    if (s.over >= 0) {
        if (holds(c, node, s.over)) return {};                                  // into itself
        if (holds(c, s.over, node) || at(c, s.over).tag == Tag::Hole) {         // out of what is round it, which goes; or into an empty place
            if (at(c, s.over).tag != Tag::Hole) return put(c, s, text);
            return changed(c, {putting(c, s, text), taking(c, node, needed(c, node))});
        }
        return changed(c, {putting(c, s, text), {at(c, node).from, at(c, node).to, textOf(c, s.over)}});
    }
    if (holds(c, node, s.parent)) return {};
    const bool same = at(c, node).parent == s.parent;
    if (same && (s.index == indexOf(c, node) || s.index == indexOf(c, node) + 1)) return {};
    return changed(c, {putting(c, s, text), taking(c, node, !same && needed(c, node))});
}

QList<Spot> spotsOf(const Carved &c) {
    QHash<int, int> box;
    for (int i = 0; i < int(c.boxes.size()); ++i) if (!box.contains(c.boxes[size_t(i)].node)) box.insert(c.boxes[size_t(i)].node, i);
    const QRectF all(-c.width / 2 + face::margin, face::margin, c.width - 2 * face::margin, c.height - 2 * face::margin);
    QList<Spot> out;
    for (const Slot &s : slotsOf(c)) {
        Spot p{s, {}, {}};
        if (s.over >= 0) {
            const auto it = box.constFind(s.over);
            if (it == box.cend()) continue;
            const Box &b = c.boxes[size_t(*it)];
            p.rect = b.rect;
            const double y = b.header.center().y();
            p.line = QLineF(b.header.left() + 2, y, b.header.right() - 2, y);
            out << p;
            continue;
        }
        const Node &n = at(c, s.parent);
        int holder = s.parent;                                                  // names have no box round them but that of their let
        while (holder > 0 && !box.contains(holder)) holder = at(c, holder).parent;
        const QRectF in = holder > 0 ? c.boxes[size_t(box.value(holder))].rect.adjusted(face::inset, 0, -face::inset, 0) : all;
        const QRectF head = holder > 0 ? c.boxes[size_t(box.value(holder))].header : QRectF(all.left(), all.top(), all.width(), 0);
        const auto rectOf = [&](int k) { const auto it = k >= 0 && k < int(n.kids.size()) ? box.constFind(n.kids[size_t(k)]) : box.cend(); return it == box.cend() ? QRectF() : c.boxes[size_t(*it)].rect; };
        const QRectF before = rectOf(s.index - 1), after = rectOf(s.index);
        const bool row = holder > 0 && ((!before.isNull() && before.center().y() < head.bottom()) || (!after.isNull() && after.center().y() < head.bottom()));
        if (n.kids.empty() && s.parent == 0) { p.rect = all; p.line = QLineF(all.left(), all.center().y(), all.right(), all.center().y()); out << p; continue; }
        if (row) {                                                              // written along one row
            const double x = !after.isNull() ? after.left() + 0.5 : before.right() - 0.5;
            p.line = QLineF(x, head.top() + 1.5, x, head.bottom() - 1.5);
        } else {
            // The end of an inner form and the place after it are nearly the same line, so each is held a little to its own side.
            const double y = !after.isNull() ? after.top() + (before.isNull() ? 0.5 : 0) : !before.isNull() ? before.bottom() + (s.parent == 0 ? 1 : -1.5) : head.bottom() - 1.5;
            p.line = QLineF(in.left(), y, in.right(), y);
        }
        out << p;
    }
    return out;
}

int gripAt(const Carved &c, QPointF p) {
    int found = -1;
    if (c.readable()) for (const Box &b : c.boxes) if (b.header.contains(p)) found = b.node;
    return found;
}

double away(const Spot &s, QPointF p) {
    if (!s.rect.isNull() && s.slot.over < 0) return s.rect.contains(p) ? 0 : 1e6;
    const QPointF d = s.line.p2() - s.line.p1(), v = p - s.line.p1();
    const double len = QPointF::dotProduct(d, d);
    return QLineF(p, s.line.pointAt(len > 0 ? std::clamp(QPointF::dotProduct(v, d) / len, 0.0, 1.0) : 0)).length();
}

const QList<Make> &makes() {
    static const QList<Make> all = {
        {Op::When, "(when (zmod clock 4))", "(when (zmod clock 4) ?)"},
        {Op::If, "(if (zmod clock 8) ? ?)", "(if (zmod clock 8) ? ?)"},
        {Op::Do, "(do)", "(do ?)"},
        {Op::Let, "(let ((x 1)) ?)", "(let ((x 1)) ?)"},
        {Op::Lambda, "(lambda (x) x)", "(lambda (x) ?)"},
        {Op::Call, "(call ? 1)", "(call ?)"},
        {Op::Add, "(+ clock 1)", "(+ ? 0)"},
        {Op::Sub, "(- clock 1)", "(- ? 0)"},
        {Op::Mul, "(* clock 2)", "(* ? 1)"},
        {Op::Div, "(/ clock 4)", "(/ ? 1)"},
        {Op::Pow, "(pow 2 1)", "(pow 2 ?)"},
        {Op::Rand, "(rand 0 1)", "(rand 0 ?)"},
        {Op::ZMod, "(zmod clock 4)", "(zmod ? 4)"},
        {Op::Mod, "(mod clock 8)", "(mod ? 8)"},
        {Op::Eq, "(= (mod clock 16) 0)", "(= ? 0)"},
        {Op::Lt, "(< (mod clock 16) 4)", "(< ? 4)"},
        {Op::Gt, "(> (mod clock 16) 11)", "(> ? 4)"},
        {Op::And, "(and ? ?)", "(and ? true)"},
        {Op::Or, "(or ? ?)", "(or ? false)"},
        {Op::Not, "(not (zmod clock 4))", "(not ?)"},
        {Op::List, "(list 0 3 7 12)", "(list ?)"},
        {Op::At, "(at (list 0 3 7 12) clock)", "(at ? clock)"},
        {Op::Cycle, "(cycle (list 0 3 7 12))", "(cycle ?)"},
        {Op::Map, "(map (lambda (x) (* x 2)) (list 1 2 3))", "(map (lambda (x) x) ?)"},
        {Op::Len, "(len ?)", "(len ?)"},
        {Op::Heard, "(heard)", ""},
        {Op::Since, "(since)", ""},
        {Op::Below, "(below)", ""},
        {Op::Share, "(share ((x 1)))", ""},
        {Op::Lift, "(lift (cycle (list 0 3 7 12)))", "(lift ?)"},
        {Op::Reach, "(reach 1)", "(reach ?)"},
        {Op::Shine, "(shine 0.5)", "(shine ?)"},
        {Op::Lean, "(lean 0)", "(lean ?)"},
        {Op::Rotate, "(rotate ? 1)", ""},
        {Op::Swap, "(swap ? ?)", ""},
        {Op::Trade, "(trade ? ?)", ""},
        {Op::Handover, "(handover ? ? 16)", ""},
        {Op::Wake, "(wake)", ""},
        {Op::Park, "(park)", ""},
    };
    return all;
}

}
