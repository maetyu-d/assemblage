// A block of a totem's code, selected, and what the keys do with it, as in Totems: the arrows go from one to the next, Tab from totem to totem, Enter
// changes it where it is, and one that is picked up can be put anywhere without the mouse. Methods of Canvas.
#include "core/blocks.h"
#include "ui/canvas.h"
#include <QKeyEvent>
#include <QLineEdit>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace turnings {
using namespace totem;
using PartKind = turnings::Kind;

static const Node &nodeOf(const CarvedPtr &c, int n) { return c->nodes[size_t(n)]; }
static bool drawn(const Carved &c, int node) { return std::any_of(c.boxes.begin(), c.boxes.end(), [&](const Box &b) { return b.node == node; }); }
static int holeIn(const Carved &c, int node) {
    if (c.nodes[size_t(node)].tag == Tag::Hole) return node;
    for (int k : c.nodes[size_t(node)].kids) if (const int h = holeIn(c, k); h > 0) return h;
    return -1;
}

// ---- Which one is selected

int Canvas::blockNode() const {
    if (block_.isEmpty()) return -1;
    const CarvedPtr c = carve(faceOf(selected_));
    const int n = c->readable() ? nodeAtPath(*c, block_) : -1;
    return n > 0 ? n : -1;
}

QString Canvas::selectedBlock() const { const int n = blockNode(); return n > 0 ? textOf(*carve(faceOf(selected_)), n) : QString(); }

void Canvas::selectBlock(PartId id, int node) {
    select(id);
    if (selected_ != id || node <= 0) return;
    const CarvedPtr c = carve(faceOf(id));
    if (node >= int(c->nodes.size())) return;
    block_ = pathOf(*c, node);
    update();
    Q_EMIT blockChanged();
}

// The block at a place in it, or the first empty place inside that, which is what there is to do next.
void Canvas::selectPlaced(PartId id, const QList<int> &path) {
    const CarvedPtr c = carve(faceOf(id));
    const int n = c->readable() ? nodeAtPath(*c, path) : -1;
    if (n <= 0) { select(id); return; }
    const int hole = holeIn(*c, n);
    selectBlock(id, hole > 0 ? hole : n);
}

QRectF Canvas::blockRect(PartId id, int node) const {
    QPointF o;
    const Placed *pl = placed(id, &o);
    if (!pl) return {};
    const QPointF corner = o + pl->at - QPointF(0, pl->h);
    if (node <= 0) return QRectF(corner.x() - pl->r, corner.y(), 2 * pl->r, pl->h);
    const CarvedPtr c = carve(faceOf(id));
    for (const Box &b : c->boxes) if (b.node == node) return b.rect.translated(corner);
    // A name is written on the row of what it names, at the start of it.
    const int row = node < int(c->nodes.size()) ? nodeOf(c, node).parent : -1;
    for (const Box &b : c->boxes) if (row > 0 && b.node == row) return QRectF(b.rect.topLeft(), QSizeF(face::letter * nodeOf(c, node).value.size() + 8, face::row)).translated(corner);
    return row > 0 ? blockRect(id, row) : QRectF();
}

// ---- From one to the next

// Everything there is, in the order it is read: the stacks from left to right, each from the top down, and in a totem what is written on it.
QList<Canvas::Stop> Canvas::stops() const {
    QList<Stop> out;
    const std::function<void(const Stack &)> all = [&](const Stack &s) {
        for (auto it = s.rbegin(); it != s.rend(); ++it) {
            out << Stop{it->id, {}};
            if (it->kind == PartKind::Totem) {
                const CarvedPtr c = carve(faceOf(it->id));
                if (!c->readable()) continue;
                const std::function<void(int)> down = [&](int n) {
                    if (n > 0 && drawn(*c, n)) out << Stop{it->id, pathOf(*c, n)};
                    for (int k : c->nodes[size_t(n)].kids) down(k);
                };
                down(0);
            }
            all(it->left);
            all(it->right);
        }
    };
    std::vector<const Sculpture *> row;
    for (const Sculpture &s : doc_.sculptures) row.push_back(&s);
    std::stable_sort(row.begin(), row.end(), [](const Sculpture *a, const Sculpture *b) { return a->x < b->x; });
    for (const Sculpture *s : row) {
        all(s->stack);
        if (s->foot) out << Stop{s->id, {}};
    }
    return out;
}

// What a stop is in: a block in a block, that in its totem, a part on an arm in its yoke, and any other on its foot.
std::optional<Canvas::Stop> Canvas::outOf(const Stop &s) const {
    if (!s.path.isEmpty()) {
        const CarvedPtr c = carve(faceOf(s.id));
        int n = nodeAtPath(*c, s.path);
        if (n > 0) n = nodeOf(c, n).parent;
        while (n > 0 && !drawn(*c, n)) n = nodeOf(c, n).parent;
        return Stop{s.id, n > 0 ? pathOf(*c, n) : QList<int>()};
    }
    const auto at = doc_.find(s.id);
    if (!at) return {};
    if (at->in.side) return Stop{at->in.owner, {}};
    const Sculpture *on = doc_.sculpture(at->in.owner);
    return on && on->foot ? std::optional(Stop{on->id, {}}) : std::nullopt;
}

void Canvas::go(const Stop &s) {
    if (s.path.isEmpty()) select(s.id);
    else selectBlock(s.id, nodeAtPath(*carve(faceOf(s.id)), s.path));
    show(s);
}

void Canvas::step(int dx, int dy) {
    rebuild();
    const Stop now{selected_, blockNode() > 0 ? block_ : QList<int>()};
    if (dx < 0) { if (const auto to = outOf(now)) go(*to); return; }
    const QList<Stop> all = stops();
    if (all.isEmpty()) return;
    const qsizetype i = all.indexOf(now);
    if (dx > 0) {
        if (const Sculpture *s = doc_.sculpture(selected_)) { if (!s->stack.empty()) go({s->stack.front().id, {}}); return; }
        if (i >= 0 && i + 1 < all.size() && outOf(all[i + 1]) == std::optional(now)) go(all[i + 1]);
        return;
    }
    go(i < 0 ? all.first() : all[std::clamp<qsizetype>(i + dy, 0, all.size() - 1)]);
}

// The next totem. A stack that has none is stopped at once, so that every stack can be come to.
void Canvas::cycle(int by) {
    rebuild();
    const QList<Stop> all = stops();
    const auto stackOf = [&](const Stop &s) { return doc_.part(s.id) ? doc_.sculptureOf(s.id) : s.id; };
    QList<qsizetype> at;
    for (qsizetype i = 0; i < all.size(); ++i) {
        const Part *p = doc_.part(all[i].id);
        if (p && p->kind == PartKind::Totem && all[i].path.isEmpty()) at << i;
        else if ((i + 1 == all.size() || stackOf(all[i + 1]) != stackOf(all[i])) && (at.isEmpty() || stackOf(all[at.last()]) != stackOf(all[i]))) at << i;
    }
    if (at.isEmpty()) return;
    const qsizetype now = all.indexOf(Stop{selected_, {}});
    qsizetype to = -1;
    if (by > 0) { for (qsizetype i : std::as_const(at)) if (i > now) { to = i; break; } if (to < 0) to = at.first(); }
    else { for (qsizetype i : std::as_const(at)) if (now < 0 || i < now) to = i; if (to < 0) to = at.last(); }
    go(all[to]);
}

// Moves the floor no more than it takes to have this in sight.
void Canvas::show(const Stop &s) {
    rebuild();
    QRectF r;
    if (doc_.part(s.id)) r = blockRect(s.id, s.path.isEmpty() ? 0 : nodeAtPath(*carve(faceOf(s.id)), s.path));
    else if (const Seen *e = seen(s.id)) r = QRectF(e->origin.x() - form::footRadius, e->origin.y() - form::footHeight, 2 * form::footRadius, form::footHeight);
    if (r.isEmpty()) return;
    const QRectF on(toScreen(r.topLeft()), toScreen(r.bottomRight()));
    const QRectF in(rack() + 24, 24, width() - rack() - 48, height() - covered_ - 48);
    const auto by = [](double a, double b, double from, double to) { return a < from || b - a > to - from ? from - a : b > to ? to - b : 0; };
    const bool seenAlready = in.contains(on) || (on.contains(in) && s.path.isEmpty());
    if (!seenAlready) look(zoom_, pan_ + QPointF(by(on.left(), on.right(), in.left(), in.right()), by(on.top(), on.bottom(), in.top(), in.bottom())));
}

// ---- Changing it where it is

// Beside the totem, so that a list does not hide the block that it is for.
QPointF Canvas::besideBlock(PartId id, int node) const {
    return toScreen(QPointF(blockRect(id, 0).right() + carve(faceOf(id))->overhang + 8, blockRect(id, node).top()));
}

void Canvas::editSelected() {
    rebuild();
    const Part *p = shown_.part(selected_);
    if (!p || p->kind != PartKind::Totem) { if (selected_) Q_EMIT benchAsked(); return; }
    const int n = blockNode();
    editBlock(selected_, n > 0 ? n : 0);
}

void Canvas::editBlock(PartId id, int node) {
    rebuild();
    const CarvedPtr c = carve(faceOf(id));
    if (!c->readable()) { Q_EMIT benchAsked(); return; }         // what cannot be read is put right on the bench
    const Node &n = nodeOf(c, node);
    if (node > 0 && drawn(*c, node)) selectBlock(id, node);
    const auto list = [&](const Slot &to) { choose(id, to, false, besideBlock(id, node)); };
    switch (n.tag) {
    case Tag::Number: case Tag::Boolean: case Tag::Reference: case Tag::Declaration: openEditor(id, node); return;
    case Tag::Hole: case Tag::Instrument: case Tag::Aim: list({node, -1, 0}); return;
    case Tag::Control: case Tag::Binding: case Tag::Bindings: case Tag::Params: if (!n.kids.empty()) editBlock(id, n.kids.front()); return;
    case Tag::Form: break;
    }
    for (int k : n.kids) if (nodeOf(c, k).tag == Tag::Hole) { editBlock(id, k); return; }
    if (const Slot in{-1, node, int(n.kids.size())}; slotsOf(*c).contains(in) && !choicesAt(id, in, false).isEmpty()) list(in);
    else if (!n.kids.empty()) editBlock(id, n.kids.front());
}

void Canvas::openEditor(PartId id, int node) {
    const CarvedPtr c = carve(faceOf(id));
    if (!editor_) {
        editor_ = new QLineEdit(this);
        editor_->setObjectName(QStringLiteral("editor"));
        editor_->setFrame(false);
        editor_->setStyleSheet(QStringLiteral("QLineEdit{background:#fff;color:#000;border:2px solid #000;padding:0 4px;selection-background-color:#FF9000}"));
        editor_->installEventFilter(this);
        connect(this, &Canvas::viewChanged, this, &Canvas::placeEditor);
        connect(this, &Canvas::frame, this, &Canvas::placeEditor);
    }
    editing_ = {id, pathOf(*c, node), textOf(*c, node), nodeOf(c, node).tag, false};
    editor_->setText(editing_.text);
    editor_->setAccessibleName(nodeOf(c, node).tag == Tag::Declaration ? QStringLiteral("Name") : QStringLiteral("Value"));
    placeEditor();
    editor_->show();
    editor_->selectAll();
    editor_->setFocus();
    Q_EMIT said(QStringLiteral("Type a number or a name. Enter puts it there, and Escape leaves it as it was"));
}

// It keeps to its block, which may be riding on a lift.
void Canvas::placeEditor() {
    if (!editor_ || !editing_.from) return;
    const CarvedPtr c = carve(faceOf(editing_.from));
    const int n = nodeAtPath(*c, editing_.path);
    const QRectF r = n > 0 ? blockRect(editing_.from, n) : QRectF();
    if (r.isEmpty()) { closeEditor(); return; }
    QFont f(QStringLiteral("Menlo"));
    f.setStyleHint(QFont::Monospace);
    f.setPixelSize(std::max(12, int(10 * zoom_)));
    if (editor_->font().pixelSize() != f.pixelSize()) editor_->setFont(f);
    const QSize size(std::max(int(r.width() * zoom_) + 4, 90), std::max(int(r.height() * zoom_) + 4, QFontMetrics(f).height() + 6));
    const QRect to(toScreen(r.topLeft()).toPoint() - QPoint(2, 2), size);
    if (editor_->geometry() != to) editor_->setGeometry(to);
}

void Canvas::closeEditor() {
    if (!editor_ || !editing_.from) return;
    editing_ = {};
    const bool had = editor_->hasFocus();
    editor_->hide();
    if (had) setFocus();
}

bool Canvas::commitEditor() {
    if (!editor_ || !editing_.from) return true;
    const QString text = editor_->text().trimmed();
    const Hold on = editing_;
    const CarvedPtr c = carve(faceOf(on.from));
    const int n = nodeAtPath(*c, on.path);
    if (n <= 0 || nodeOf(c, n).tag != on.tag) { closeEditor(); Q_EMIT said(QStringLiteral("A totem rewrote that while you were typing")); return true; }
    if (text == textOf(*c, n)) { closeEditor(); return true; }
    if (const QString why = on.tag == Tag::Declaration ? rename(on.from, n, text) : retype(on.from, n, text); !why.isEmpty()) { Q_EMIT said(why); return false; }
    closeEditor();
    Q_EMIT blockChanged();
    return true;
}

// Puts a number or a name in the place of another. Gives what is wrong with it, or nothing.
QString Canvas::retype(PartId id, int node, const QString &text) {
    static const QRegularExpression word(QStringLiteral("^[^\\s()\"';?:]+$"));
    if (text.isEmpty() || !word.match(text).hasMatch()) return QStringLiteral("Type a number or a name");
    const CarvedPtr c = carve(faceOf(id));
    const QString next = spliced(*c, node, text);
    const CarvedPtr k = carveOnce(next);
    if (!k->readable()) return k->error;
    if (!readable(c->code, next)) return QStringLiteral("That does not fit there");
    if (!strangers(id, c->code, next).isEmpty()) return QStringLiteral("Nothing here is called %1").arg(text);
    edit([&](Document &d) { Part *p = d.part(id); return p && write(*p, tidied(next)); });
    return {};
}

// A name goes by another, there and wherever it is used: on this totem, and on any that have it from this one.
QString Canvas::rename(PartId id, int node, const QString &name) {
    static const QRegularExpression word(QStringLiteral("^[A-Za-z][A-Za-z0-9_-]*$"));
    if (!word.match(name).hasMatch()) return QStringLiteral("Names start with a letter and use letters, digits, - and _");
    const CarvedPtr c = carve(faceOf(id));
    const QString old = nodeOf(c, node).value;
    const auto written = [&](const CarvedPtr &k, const std::function<bool(int)> &uses) {
        QString out = k->code;
        std::vector<int> at;
        for (int i = 0; i < int(k->nodes.size()); ++i) if ((i == 0 || nodeOf(k, i).parent >= 0) && uses(i)) at.push_back(i);
        std::sort(at.begin(), at.end(), [&](int a, int b) { return nodeOf(k, a).from > nodeOf(k, b).from; });
        for (int i : at) {
            const Node &n = nodeOf(k, i);
            QString text = k->code.mid(n.from, n.to - n.from);
            if (n.tag == Tag::Aim && text.startsWith(u'(')) text = text.left(text.lastIndexOf(old)) + name + u')';
            else text = name;
            out.replace(n.from, n.to - n.from, text);
        }
        return out;
    };
    // Nothing may be lost by it, or come to mean something else.
    const auto same = [](const CarvedPtr &a, const CarvedPtr &b) {
        return b->readable() && a->nodes.size() == b->nodes.size() && std::equal(a->nodes.begin(), a->nodes.end(), b->nodes.begin(), [](const Node &x, const Node &y) { return x.op == y.op && x.ref == y.ref; });
    };
    const QString clash = QStringLiteral("%1 would clash with another use of that name").arg(name);
    QList<QPair<PartId, QString>> all;
    const QString mine = written(c, [&](int i) { return i == node || (nodeOf(c, i).ref == node && (nodeOf(c, i).op == Op::Local || nodeOf(c, i).tag == Tag::Aim)); });
    const CarvedPtr then = carveOnce(mine);
    if (!then->readable()) return then->error;
    if (!same(c, then) || c->wants.contains(name) || (c->shares.contains(name) && c->shares.contains(old))) return clash;
    all << qMakePair(id, mine);
    if (c->shares.contains(old))
        for (PartId other : drums()) {
            const Part *q = other == id ? nullptr : shown_.part(other);
            if (!q || q->kind != PartKind::Totem) continue;
            const CarvedPtr k = carve(q->face());
            bool below = false;                     // the nearest one that shares this name is the one it means
            const QList<Given> names = flowAt(other).names;
            for (auto it = names.crbegin(); it != names.crend(); ++it) if (it->name == old) { below = it->from == quint32(id); break; }
            const int ring = int(q->hears.indexOf(id)) + 1;
            const auto uses = [&](int i) {
                const Node &n = nodeOf(k, i);
                if (n.tag == Tag::Aim) return n.name == old && n.ref < 0 && ((below && int(n.num) == 0) || (ring > 0 && int(n.num) == ring));
                return below && n.op == Op::Ground && n.value == old;
            };
            const QString next = written(k, uses);
            if (next == k->code) continue;
            if (!same(k, carveOnce(next)) || k->wants.contains(name)) return clash;
            all << qMakePair(other, next);
        }
    edit([&](Document &d) {
        for (const auto &[part, code] : std::as_const(all)) { Part *p = d.part(part); if (!p || !write(*p, tidied(code))) return false; }
        return true;
    });
    return {};
}

bool Canvas::editorKey(QEvent *ev) {
    if (ev->type() == QEvent::KeyPress) {
        const int k = static_cast<QKeyEvent *>(ev)->key();
        if (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Tab || k == Qt::Key_Backtab) { commitEditor(); return true; }
        if (k == Qt::Key_Escape) { closeEditor(); return true; }
    }
    if (ev->type() == QEvent::FocusOut && editing_.from && static_cast<QFocusEvent *>(ev)->reason() != Qt::ActiveWindowFocusReason) if (!commitEditor()) closeEditor();
    return false;
}

// ---- The other things there are to do with it. Gives false when it is not a block that is selected.

// What is taken away or picked up with a word: a name of a let has its value with it. A sound goes with its play, and is only changed for another.
int Canvas::wholeOf(int node) const {
    const CarvedPtr c = carve(faceOf(selected_));
    if (nodeOf(c, node).tag == Tag::Declaration && nodeOf(c, nodeOf(c, node).parent).tag == Tag::Binding) return nodeOf(c, node).parent;
    return movable(*c, node) ? node : -1;
}

bool Canvas::blockAct(const QString &name) {
    const int node = blockNode();
    if (node <= 0) return false;
    const PartId id = selected_;
    const CarvedPtr c = carve(faceOf(id));
    const Node &n = nodeOf(c, node);
    const int whole = wholeOf(node);
    const auto next = [&](int at) { return Slot{-1, nodeOf(c, at).parent, pathOf(*c, at).last() + 1}; };
    if (name == u"new") {
        if (n.tag == Tag::Hole) { editBlock(id, node); return true; }
        for (const Slot &to : {Slot{-1, node, int(n.kids.size())}, whole > 0 ? next(whole) : Slot{}})
            if (to.parent >= 0 && slotsOf(*c).contains(to) && !choicesAt(id, to, false).isEmpty()) { choose(id, to, false, besideBlock(id, node)); return true; }
        addBlock();
        return true;
    }
    if (name != u"pickup" && name != u"duplicate" && name != u"setdown" && name != u"delete") return false;
    if (whole <= 0 && !(n.tag == Tag::Hole && name == u"delete")) {
        Q_EMIT said(n.tag == Tag::Hole ? QStringLiteral("There is nothing here yet. Enter chooses what goes in it") : n.tag == Tag::Instrument ? QStringLiteral("A sound goes with its play. Left selects that") : QStringLiteral("That goes with what is round it. Left selects that"));
        return true;
    }
    if (name == u"pickup") { pickUpBlock(id, whole); return true; }
    if (name == u"setdown") {
        if (alone(*c, whole)) layBlock(id, whole);
        else Q_EMIT said(QStringLiteral("That means nothing by itself"));
        return true;
    }
    if (name == u"duplicate") {
        const QString text = textOf(*c, whole);
        const Slot to = next(whole);
        const QString code = slotsOf(*c).contains(to) && suits(*c, to, nodeOf(c, whole).tag) ? put(*c, to, text) : QString();
        if (!code.isEmpty() && readable(c->code, code)) {
            QList<int> path = pathOf(*c, whole);
            ++path.last();
            edit([&](Document &d) { Part *p = d.part(id); return p && write(*p, tidied(code)); });
            const CarvedPtr now = carve(faceOf(id));
            selectBlock(id, nodeAtPath(*now, path));
        } else if (alone(*c, whole)) {
            PartId made = 0;
            const Seen *home = seen(doc_.sculptureOf(id));
            const QPointF at = home ? QPointF(home->s->x + home->st.right + 90, home->s->y) : QPointF();
            edit([&](Document &d) { return (made = lay(d, text, shown_.part(id)->a, at)) != 0; });
            if (made) select(made);
        } else Q_EMIT said(QStringLiteral("There can only be one of that here"));
        return true;
    }
    // Take it away. What comes after it is selected then, or else what it was in.
    const int gone = whole > 0 ? whole : node;
    const QString code = without(*c, gone);
    if (code == c->code) { Q_EMIT said(QStringLiteral("This place has to have something in it")); return true; }
    const QList<int> path = pathOf(*c, gone);
    const bool loose = !doc_.sculpture(doc_.sculptureOf(id))->foot;
    if (!readable(c->code, code) || !edit([&](Document &d) {
            Part *p = d.part(id);
            if (!p || !write(*p, tidied(code))) return false;
            clear(d, id);
            return true;
        })) { Q_EMIT said(QStringLiteral("That cannot be taken away")); return true; }
    if (loose && !doc_.part(id)) { select(0); return true; }
    const CarvedPtr now = carve(faceOf(id));
    const int in = nodeAtPath(*now, path.mid(0, path.size() - 1));
    if (in < 0) { select(id); return true; }
    const int there = path.last() < int(nodeOf(now, in).kids.size()) ? nodeOf(now, in).kids[size_t(path.last())] : in;
    int to = there;
    while (to > 0 && !drawn(*now, to)) to = nodeOf(now, to).parent;
    if (to > 0) selectBlock(id, to);
    else select(id);
    return true;
}

// Alt with the arrows: a number goes up or down by one, or by a hundredth when it is written with a point.
bool Canvas::nudge(int by) {
    const int node = blockNode();
    if (node <= 0) return false;
    const CarvedPtr c = carve(faceOf(selected_));
    const Node &n = nodeOf(c, node);
    if (n.tag != Tag::Number) { step(0, -by); return true; }
    QString text;
    if (isIntegerLexeme(n.value)) text = QString::number(qint64(n.num) + by);
    else if (n.value.contains(u'e', Qt::CaseInsensitive)) text = QString::number(n.num * std::pow(1.01, by), 'g', 8);
    else text = QString::number(n.num + by * 0.01, 'f', std::clamp(int(n.value.section(u'.', 1).size()), 2, 8));
    if (const QString why = retype(selected_, node, text); !why.isEmpty()) Q_EMIT said(why);
    else Q_EMIT said(text);
    return true;
}

// ---- Putting down what is in the hand, by the keys

// Where it goes by a block: 0 inside, 1 in its place, 2 after, 3 before, 4 on the floor beside its totem. Says why when it cannot.
bool Canvas::dropOn(const Stop &on, int way, QString *why) {
    goal_.reset();
    toRack_ = false;
    blocked_ = true;
    over_ = on.id;
    const CarvedPtr c = carve(faceOf(on.id));
    const int node = nodeAtPath(*c, on.path);
    if (node < 0) { *why = QStringLiteral("it is not there any more"); return false; }
    if (way == 4) {
        const Tag t = hold_.tag;
        if (t == Tag::Control || t == Tag::Binding || t == Tag::Aim) { *why = QStringLiteral("it means nothing by itself"); return false; }
        const Seen *home = seen(doc_.sculptureOf(on.id));
        carryAt_ = home ? QPointF(home->s->x + home->st.right + 90, home->s->y - 30) : QPointF();
        over_ = 0;
        blocked_ = false;
        return true;
    }
    QList<Slot> tries;
    if (way == 0) {
        const std::function<void(int)> into = [&](int n) {
            for (int k : nodeOf(c, n).kids) if (nodeOf(c, k).tag == Tag::Hole) tries << Slot{k, -1, 0};
            tries << Slot{-1, n, int(nodeOf(c, n).kids.size())};
            for (int k : nodeOf(c, n).kids) if (const Tag t = nodeOf(c, k).tag; t == Tag::Control || t == Tag::Binding || t == Tag::Bindings) into(k);
        };
        into(node);
    } else if (node == 0) { *why = QStringLiteral("choose a block on it, or go inside"); return false; }
    else if (way == 1) {
        const bool value = nodeOf(c, node).tag == Tag::Control && hold_.tag != Tag::Control;
        tries << Slot{value ? nodeOf(c, node).kids.front() : node, -1, 0};
    } else {
        int by = node;                              // beside a name is beside what it names
        if (nodeOf(c, node).tag == Tag::Declaration) by = nodeOf(c, node).parent;
        tries << Slot{-1, nodeOf(c, by).parent, pathOf(*c, by).last() + (way == 2 ? 1 : 0)};
    }
    *why = way == 0 ? QStringLiteral("no place in it fits") : QStringLiteral("it does not fit there");
    const auto a = doc_.find(hold_.from), b = doc_.find(on.id);
    if (hold_.from != on.id && a && b) for (const auto &x : doc_.castsAround(a->in)) for (const auto &y : doc_.castsAround(b->in)) if (x.second == y.second) return false;
    const Fits f{true, c->code, faceOf(hold_.from), {}, {}};
    const QList<Spot> spots = spotsOf(*c);
    for (const Slot &s : std::as_const(tries))
        for (const Spot &spot : spots)
            if (spot.slot == s) if (const auto g = judge(on.id, f, spot)) { goal_ = g; blocked_ = false; return true; }
    return false;
}

void Canvas::aimKeys() {
    static const char *const ways[] = {"inside", "in place of", "after", "before", "on the floor beside"};
    QString why;
    keyFits_ = dropOn(keyTo_, keyWay_, &why);
    const CarvedPtr c = carve(faceOf(keyTo_.id));
    const auto word = [](QString t) { t = t.simplified(); if (t.startsWith(u'(')) t = t.mid(1).section(QRegularExpression(QStringLiteral("[\\s()]")), 0, 0); return t.left(24); };
    const int n = nodeAtPath(*c, keyTo_.path);
    const QString what = n > 0 ? nodeOf(c, n).tag == Tag::Hole ? QStringLiteral("the empty place") : word(textOf(*c, n)) : QStringLiteral("the totem");
    Q_EMIT said(QStringLiteral("%1 %2 %3 %4%5. Arrows: another block. Tab: another place by it. Enter: put it there. Escape: put it back")
        .arg(word(hold_.text), keyFits_ ? QStringLiteral("goes") : QStringLiteral("cannot go"), QString::fromLatin1(ways[keyWay_]), keyWay_ == 4 ? QStringLiteral("this totem") : what, keyFits_ ? QString() : QStringLiteral(": ") + why));
    update();
}

// To the first way that it can go there, starting with the one asked for.
void Canvas::tryWays(int from, int by) {
    keyed_ = true;
    QString why;
    bool any = false;
    for (int i = 0; i < 5 && !any; ++i) any = dropOn(keyTo_, keyWay_ = ((from + i * by) % 5 + 5) % 5, &why);
    if (!any) keyWay_ = 0;
    aimKeys();
}

void Canvas::stepHeld(int dx, int dy) {
    rebuild();
    const auto held = [&](const Stop &s) { return s.id == hold_.from && !hold_.copy && s.path.size() >= hold_.path.size() && s.path.mid(0, hold_.path.size()) == hold_.path; };
    std::optional<Stop> to;
    if (dx < 0) {
        if (keyTo_.path.isEmpty()) return;
        to = outOf(keyTo_);
    } else {
        QList<Stop> all;
        for (const Stop &s : stops()) if (const Part *p = shown_.part(s.id); p && p->kind == PartKind::Totem && !held(s)) all << s;
        if (all.isEmpty()) return;
        const qsizetype i = all.indexOf(keyTo_);
        if (dx > 0) {
            if (i < 0 || i + 1 >= all.size() || all[i + 1].id != keyTo_.id || all[i + 1].path.size() <= keyTo_.path.size() || all[i + 1].path.mid(0, keyTo_.path.size()) != keyTo_.path) return;
            to = all[i + 1];
        } else to = i < 0 ? all.first() : all[std::clamp<qsizetype>(i + dy, 0, all.size() - 1)];
    }
    if (!to) return;
    keyTo_ = *to;
    show(keyTo_);
    tryWays(0, 1);
}

void Canvas::putHeld() {
    if (!keyed_) return;                            // it is with the mouse, and goes where that clicks
    aimKeys();                                      // it may have been rewritten there since
    if (!keyFits_) return;
    const PartId on = over_;
    const Hold was = hold_;
    const std::optional<Goal> goal = goal_;
    QList<int> path;
    if (goal) {
        const CarvedPtr c = carve(faceOf(on));
        const Slot &s = goal->spot.slot;
        path = pathOf(*c, s.over >= 0 ? s.over : s.parent);
        if (s.over < 0) path << s.index;
    }
    dropBlock();
    if (!goal || !doc_.part(on)) return;
    // What was taken from before it, on the same totem, brings it one nearer.
    const CarvedPtr c = carve(faceOf(on));
    const auto here = [&](const QList<int> &p) { const int n = nodeAtPath(*c, p); return n > 0 && textOf(*c, n).simplified() == was.text.simplified(); };
    QList<int> nearer = path;
    const qsizetype level = was.path.size() - 1;
    if (on == was.from && !was.copy && level < path.size() && path.mid(0, level) == was.path.mid(0, level) && was.path[level] < path[level]) --nearer[level];
    selectPlaced(on, here(nearer) ? nearer : path);
}

}
