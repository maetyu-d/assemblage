#include "core/model.h"
#include "core/totem.h"
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace totems {

static const char *const kKinds[] = {"drum", "cam", "gear", "yoke", "cast", "landing", "gate", "totem"};
static const char *const kCams[] = {"lift", "reach", "shine", "climb", "glide", "lean", "tone", "chance"};
static const char *const kWays[] = {"round", "once", "random"};
static const char *const kGears[] = {"ratio", "back", "turn", "slip", "swing", "ratchet", "index", "clutch", "striker", "dice", "once"};

QString kindName(Kind k) { return QString::fromLatin1(kKinds[int(k)]); }
QString camName(CamKind k) { return QString::fromLatin1(kCams[int(k)]); }
QString gearName(GearKind k) { return QString::fromLatin1(kGears[int(k)]); }

template <class F> static bool eachStack(Stack &s, const StackRef &ref, F &&f) {
    if (f(s, ref)) return true;
    for (Part &p : s)
        if ((p.kind == Kind::Yoke || p.kind == Kind::Cast) && (eachStack(p.left, {p.id, 1}, f) || (p.kind == Kind::Yoke && eachStack(p.right, {p.id, 2}, f)))) return true;
    return false;
}

template <class F> static bool eachStack(Document &d, F &&f) {
    for (Sculpture &s : d.sculptures)
        if (eachStack(s.stack, {s.id, 0}, f)) return true;
    return false;
}

Sculpture *Document::sculpture(PartId id) {
    for (Sculpture &s : sculptures)
        if (s.id == id) return &s;
    return nullptr;
}

Stack *Document::stack(const StackRef &want) {
    Stack *found = nullptr;
    eachStack(*this, [&](Stack &s, const StackRef &ref) { if (ref == want) found = &s; return found != nullptr; });
    return found;
}

Part *Document::part(PartId id) {
    Part *found = nullptr;
    eachStack(*this, [&](Stack &s, const StackRef &) {
        for (Part &p : s) if (p.id == id) found = &p;
        return found != nullptr;
    });
    return found;
}

std::optional<Where> Document::find(PartId id) const {
    std::optional<Where> at;
    eachStack(const_cast<Document &>(*this), [&](Stack &s, const StackRef &ref) {
        for (size_t i = 0; i < s.size(); ++i) if (s[i].id == id) at = Where{ref, int(i)};
        return at.has_value();
    });
    return at;
}

bool contains(const Stack &s, PartId id) {
    for (const Part &p : s)
        if (p.id == id || contains(p.left, id) || contains(p.right, id)) return true;
    return false;
}

int depthOf(const Stack &s) {
    int d = 0;
    for (const Part &p : s)
        if (p.kind == Kind::Yoke || p.kind == Kind::Cast) d = std::max({d, 1 + depthOf(p.left), 1 + depthOf(p.right)});
    return d;
}

static int countOf(const Stack &s) {
    int n = 0;
    for (const Part &p : s) n += 1 + countOf(p.left) + countOf(p.right);
    return n;
}

PartId Document::sculptureOf(PartId part) const {
    for (const Sculpture &s : sculptures)
        if (s.id == part || contains(s.stack, part)) return s.id;
    return 0;
}

int Document::count() const {
    int n = 0;
    for (const Sculpture &s : sculptures) n += countOf(s.stack);
    return n;
}

bool Document::take(PartId id, bool alone, Stack *out) {
    const auto at = find(id);
    if (!at) return false;
    Stack *s = stack(at->in);
    const auto from = s->begin() + at->index, to = alone ? from + 1 : s->end();
    out->assign(std::make_move_iterator(from), std::make_move_iterator(to));
    s->erase(from, to);
    return true;
}

// How deep the stack named by ref already sits inside yokes.
static int depthAt(const Document &d, StackRef ref) {
    int n = 0;
    while (ref.side != 0) {
        const auto up = d.find(ref.owner);
        if (!up) return limits::depth;
        ref = up->in;
        ++n;
    }
    return n;
}

bool Document::insert(const Where &w, Stack parts) {
    Stack *s = stack(w.in);
    if (!s || w.index < 0 || w.index > int(s->size()) || parts.empty()) return false;
    if (count() + countOf(parts) > limits::parts) return false;
    if (depthAt(*this, w.in) + depthOf(parts) > limits::depth || !fits(w.in, parts)) return false;
    s->insert(s->begin() + w.index, std::make_move_iterator(parts.begin()), std::make_move_iterator(parts.end()));
    return true;
}

PartId Document::shift(PartId id, int by) {
    const auto at = find(id);
    if (!at || (by != 1 && by != -1)) return 0;
    Stack &s = *stack(at->in);
    const int n = int(s.size()), i = at->index;
    if (s[size_t(i)].kind != Kind::Landing) {
        if (i + by < 0 || i + by >= n) return 0;
        std::swap(s[size_t(i)], s[size_t(i + by)]);
        return id;
    }
    // A storey is a landing and what stands on it, up to the next landing or climb. The lowest has no landing under it.
    const auto divides = [&](int k) { return s[size_t(k)].kind == Kind::Landing || (s[size_t(k)].kind == Kind::Cam && s[size_t(k)].cam == CamKind::Climb); };
    const auto end = [&](int k) { for (++k; k < n && !divides(k); ++k) {} return k; };
    const auto b = s.begin();
    const int top = end(i);
    if (by > 0) {
        if (top >= n || s[size_t(top)].kind != Kind::Landing) return 0;
        std::rotate(b + i, b + top, b + end(top));
        return id;
    }
    int low = i;
    while (low > 0 && !divides(low - 1)) --low;
    if (low > 0 && s[size_t(low - 1)].kind == Kind::Landing) {
        std::rotate(b + low - 1, b + i, b + top);
        return id;
    }
    if (low == i && top == i + 1) return 0;                 // nothing either side
    // Down to the lowest storey: the two change places about the landing, which stays between them.
    std::rotate(b + low, b + i, b + top);                   // landing, upper, lower
    std::rotate(b + low, b + low + 1, b + low + (top - i)); // upper, landing, lower
    return top - i > 1 ? s[size_t(low)].id : id;
}

PartId Document::stand(Stack parts, double x, double y, bool foot) {
    if (int(sculptures.size()) >= limits::sculptures || count() + countOf(parts) > limits::parts) return 0;
    Sculpture s;
    s.id = fresh();
    s.x = x;
    s.y = y;
    s.foot = foot;
    s.stack = std::move(parts);
    sculptures.push_back(std::move(s));
    return sculptures.back().id;
}

bool Document::ringed(PartId id) const {
    PartId at = id;
    for (size_t i = 0; i <= sculptures.size(); ++i) {
        const Sculpture *s = sculpture(at);
        if (!s || !s->belt) return false;
        at = sculptureOf(s->belt);
        if (at == id) return true;
    }
    return false;                       // it leads into a ring, but is not part of one
}

bool Document::belt(PartId driver, PartId foot) {
    Sculpture *s = sculpture(foot);
    const Sculpture *from = sculpture(sculptureOf(driver));
    if (!s || !s->foot || !from || !from->foot) return false;
    const PartId was = s->belt;
    s->belt = driver;
    if (!ringed(foot)) return true;
    s->belt = was;
    return false;
}

// ---- Castings

template <class F> static void eachPart(Stack &s, F &&f) {
    for (Part &p : s) { f(p); eachPart(p.left, f); eachPart(p.right, f); }
}
template <class F> static void eachPart(Document &d, F &&f) { for (Sculpture &s : d.sculptures) eachPart(s.stack, f); }

// Parts have new ids. A gate that heard one of them hears it still.
static void rehear(Stack &s, const QHash<PartId, PartId> &now) {
    eachPart(s, [&](Part &p) { for (PartId &id : p.hears) id = now.value(id, id); });
}

void Document::renumber(Stack &s) {
    QHash<PartId, PartId> now;
    eachPart(s, [&](Part &p) {
        const PartId was = p.id;
        p.id = fresh();
        if (was) now.insert(was, p.id);
    });
    rehear(s, now);
}

QList<PartId> Document::earsOn(PartId drum) const {
    QList<PartId> out;
    eachPart(const_cast<Document &>(*this), [&](Part &p) { if (p.hears.contains(drum)) out << p.id; });
    return out;
}

bool Document::hear(PartId gate, PartId drum) {
    Part *g = part(gate);
    const Part *d = part(drum);
    if (!g || !d || !canRing(*g, *d)) return false;
    if (g->hears.removeAll(drum)) return true;
    if (g->hears.size() >= limits::ears) return false;
    g->hears << drum;
    return true;
}

bool Document::turnFace(PartId id) {
    std::vector<Part *> all;
    const auto want = [&](Part &p) { if (canRound(p)) all.push_back(&p); };
    if (!id) eachPart(*this, want);
    else if (Sculpture *s = sculpture(id)) eachPart(s->stack, want);
    else if (Part *p = part(id)) { want(*p); eachPart(p->left, want); eachPart(p->right, want); }
    if (all.empty()) return false;
    const bool on = std::any_of(all.begin(), all.end(), [](Part *p) { return !p->round; });
    for (Part *p : all) p->round = on;
    return true;
}

bool alike(const Stack &a, const Stack &b) {
    // A gate that hears a drum beside it is like one that hears the same drum beside itself.
    const auto bare = [](Stack s) {
        QHash<PartId, PartId> place;
        eachPart(s, [&](Part &p) { place.insert(p.id, ~PartId(place.size())); });
        rehear(s, place);
        eachPart(s, [](Part &p) { p.id = 0; });
        return s;
    };
    return bare(a) == bare(b);
}

static std::vector<Part *> castings(Document &d, int mould) {
    std::vector<Part *> all;
    eachPart(d, [&](Part &p) { if (p.kind == Kind::Cast && p.mould == mould) all.push_back(&p); });
    return all;
}

int Document::poured(int mould) const { return int(castings(const_cast<Document &>(*this), mould).size()); }

QList<QPair<PartId, int>> Document::castsAround(StackRef ref) const {
    QList<QPair<PartId, int>> out;
    while (ref.side != 0) {
        const Part *p = part(ref.owner);
        const auto up = find(ref.owner);
        if (!p || !up) break;
        if (p->kind == Kind::Cast) out << qMakePair(p->id, p->mould);
        ref = up->in;
    }
    return out;
}

bool Document::fits(const StackRef &in, const Stack &parts) const {
    const auto around = castsAround(in);
    bool ok = true;
    if (!around.isEmpty())
        eachPart(const_cast<Stack &>(parts), [&](Part &p) {
            for (const auto &[id, mould] : around) if (p.kind == Kind::Cast && p.mould == mould) ok = false;
        });
    return ok;
}

PartId Document::cast(const Where &w) {
    Stack *s = stack(w.in);
    if (!s || w.index < 0 || w.index >= int(s->size()) || count() >= limits::parts) return 0;
    const auto from = s->begin() + w.index;
    Stack inside(from, s->end());
    if (depthAt(*this, w.in) + 1 + depthOf(inside) > limits::depth) return 0;
    int mould = 0;
    eachPart(*this, [&](Part &p) { mould = std::max(mould, p.mould); });
    s->erase(from, s->end());
    s->push_back(makeCast(mould + 1, std::move(inside)));
    return s->back().id = fresh();
}

bool Document::melt(PartId id) {
    const auto at = find(id);
    if (!at || part(id)->kind != Kind::Cast) return false;
    Stack *s = stack(at->in);
    Stack inside = std::move((*s)[size_t(at->index)].left);
    const auto hole = s->erase(s->begin() + at->index);
    s->insert(hole, std::make_move_iterator(inside.begin()), std::make_move_iterator(inside.end()));
    return true;
}

bool Document::pour(const Document &was) {
    QMap<int, int> depth;                       // of each mould's contents, so that one inside another is settled first
    eachPart(*this, [&](Part &p) { if (p.kind == Kind::Cast) depth[p.mould] = std::max(depth.value(p.mould), depthOf(p.left)); });
    if (depth.isEmpty()) return true;
    QList<int> order = depth.keys();
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return depth[a] < depth[b]; });
    Document &before = const_cast<Document &>(was);
    const auto ids = [](Stack &s) { QList<PartId> out; eachPart(s, [&](Part &p) { out << p.id; }); return out; };
    for (int mould : std::as_const(order)) {
        const auto now = castings(*this, mould), old = castings(before, mould);
        if (now.size() < 2) continue;
        Part *master = now[0];
        if (!old.empty())
            for (Part *p : now) if (!alike(p->left, old[0]->left)) { master = p; break; }
        const auto earlier = [&](PartId id) { for (Part *p : old) if (p->id == id) return p; return static_cast<Part *>(nullptr); };
        for (Part *p : now) {
            if (p == master || alike(p->left, master->left)) continue;
            Stack copy = master->left;
            // A part that was there before keeps its own id in every casting, so belts and the selection stay with it.
            QHash<PartId, PartId> same;
            Part *a = earlier(master->id), *b = earlier(p->id);
            if (a && b && alike(a->left, b->left)) {
                const QList<PartId> x = ids(a->left), y = ids(b->left);
                for (int i = 0; i < x.size(); ++i) same.insert(x[i], y[i]);
            }
            QHash<PartId, PartId> now;
            eachPart(copy, [&](Part &q) { now.insert(q.id, same.contains(q.id) ? same.value(q.id) : fresh()); q.id = now.value(q.id); });
            rehear(copy, now);
            p->left = std::move(copy);
        }
    }
    QSet<PartId> taken;
    eachPart(*this, [&](Part &p) { if (taken.contains(p.id)) p.id = fresh(); taken.insert(p.id); });
    for (const Sculpture &s : sculptures) if (depthOf(s.stack) > limits::depth) return false;
    return count() <= limits::parts;
}

static void clearEmpty(Stack &s) {
    for (Part &p : s) { clearEmpty(p.left); clearEmpty(p.right); }
    std::erase_if(s, [](const Part &p) { return p.kind == Kind::Cast && p.left.empty(); });
}

void Document::sweep() {
    for (Sculpture &s : sculptures) clearEmpty(s.stack);
    std::erase_if(sculptures, [](const Sculpture &s) { return !s.foot && s.stack.empty(); });
    // A belt stays on its part wherever that goes, but comes off when the part is gone, or has moved to where it would drive itself.
    for (Sculpture &s : sculptures)
        if (s.belt && (!s.foot || !sculptureOf(s.belt) || ringed(s.id))) s.belt = 0;
    eachPart(*this, [&](Part &p) { p.hears.removeIf([&](PartId id) { const Part *to = part(id); return !to || !canRing(p, *to); }); });
}

Part makeDrum(const QString &sound, int holes) {
    Part p;
    p.kind = Kind::Drum;
    p.sound = sound;
    p.pegs = QList<quint8>(holes, 0);
    static const struct { const char *key; double ring; } rings[] = {{"kick", 0.35}, {"clap", 0.25}, {"hat", 0.05}, {"pad", 2.0}, {"acid", 0.15}};
    for (const auto &r : rings) if (sound == QLatin1String(r.key)) p.ring = r.ring;
    return p;
}

Part makeCam(CamKind k, QList<int> steps) {
    Part p;
    p.kind = Kind::Cam;
    p.cam = k;
    if (steps.isEmpty()) steps = k == CamKind::Lift ? QList<int>{0, 3, 7, 10} : k == CamKind::Reach ? QList<int>{4, 2, 3, 2} : k == CamKind::Shine ? QList<int>{2, 4, 6, 8} : k == CamKind::Climb ? QList<int>{1, 2, 3, 2} : k == CamKind::Glide ? QList<int>{0, 0, 12, 0, 0, -5, 0, 0} : k == CamKind::Lean ? QList<int>{-6, 0, 6, 0} : k == CamKind::Chance ? QList<int>{8, 4, 6, 2} : QList<int>{0, 4, 8, -4};
    p.steps = steps;
    if (k == CamKind::Tone) p.control = QStringLiteral("res");
    if (k == CamKind::Climb) p.b = 4;                           // one step a turn
    return p;
}

Part makeGear(GearKind k) {
    Part p;
    p.kind = Kind::Gear;
    p.gear = k;
    switch (k) {
    case GearKind::Ratio: p.a = 2; p.b = 1; break;              // twice round for each turn below
    case GearKind::Back: break;
    case GearKind::Turn: p.a = 1; p.b = 4; break;               // a quarter turn ahead
    case GearKind::Slip: p.a = 1; p.b = 16; p.c = 4; break;     // gains a sixteenth every four turns
    case GearKind::Swing: p.a = 62; p.b = 8; break;             // eight pairs a turn, the second of each late
    case GearKind::Ratchet: p.a = 8; break;                     // eight clicks a turn
    case GearKind::Index: p.a = 8; break;                       // one eighth of a turn for each turn below
    case GearKind::Strike: p.a = 8; break;                      // eight knocks a turn
    case GearKind::Clutch: p.steps = {1, 1, 1, 0}; p.a = 1; p.b = 4; break;   // in for three turns, out for the fourth
    case GearKind::Dice: p.a = 16; p.b = 8; break;              // eight throws a turn, among sixteen notches
    case GearKind::Once: p.a = 4; p.b = 4; break;               // waits four turns, goes for four, and stays put
    }
    return p;
}

Part makeYoke() {
    Part p;
    p.kind = Kind::Yoke;
    return p;
}

Part makeLanding() {
    Part p;
    p.kind = Kind::Landing;
    return p;
}

Part makeGate() {
    Part p;
    p.kind = Kind::Gate;
    p.a = 1;
    p.b = 8;                                                    // an eighth of a turn, half a beat
    return p;
}

Part makeTotem(const QString &code, int ticks) {
    Part p;
    p.kind = Kind::Totem;
    p.code = code;
    p.a = ticks;                                                // sixteen to the turn is four to the beat, as Totems comes
    return p;
}

bool write(Part &p, const QString &code) {
    if (code.size() > limits::code) return false;
    const totem::CarvedPtr c = totem::carve(code);
    if (!c->readable()) return false;
    if (c->ok()) { p.code = code; p.draft.clear(); }
    else p.draft = code;
    return true;
}

Part makeCast(int mould, Stack inside) {
    Part p;
    p.kind = Kind::Cast;
    p.mould = mould;
    p.left = std::move(inside);
    return p;
}

QString mouldName(int n) { return n >= 1 && n <= 26 ? QString(QChar(u'A' + n - 1)) : QString::number(n); }

int lowestStep(const Part &p) {
    if (p.kind != Kind::Cam) return 0;
    switch (p.cam) {
    case CamKind::Lift: return -3 * p.octave;                   // three octaves either way
    case CamKind::Glide: return -24;
    case CamKind::Lean: case CamKind::Tone: return -8;
    default: return 0;
    }
}

int highestStep(const Part &p) {
    if (p.kind != Kind::Cam) return 1;
    switch (p.cam) {
    case CamKind::Lift: return 3 * p.octave;
    case CamKind::Glide: return 24;
    case CamKind::Reach: return 4;
    default: return 8;
    }
}

quint8 nextPeg(quint8 p) {
    static const quint8 next[] = {kMedium, 0, kLong, kShort};   // by the length it is nearest to, from above
    return next[(p + 3) / 4];
}

void tidy(Part &p) {
    p.pitch = std::clamp(p.pitch, -36, 36);
    p.ring = std::isfinite(p.ring) ? std::clamp(p.ring, 0.02, 6.0) : 0.2;
    if (p.kind == Kind::Drum) {
        if (p.pegs.isEmpty()) p.pegs = QList<quint8>(16, 0);
        if (p.pegs.size() > limits::holes) p.pegs.resize(limits::holes);
        for (quint8 &g : p.pegs) g = std::min<quint8>(g, kLong);
        p.tone.removeIf([](auto it) { return it.key().isEmpty() || it.key().size() > 32 || !std::isfinite(it.value()); });
        while (p.tone.size() > 16) p.tone.erase(std::prev(p.tone.end()));
    } else { p.pegs.clear(); p.tone.clear(); }
    p.octave = p.kind == Kind::Cam && p.cam == CamKind::Lift ? std::clamp(p.octave, 1, limits::octave) : 12;
    if (p.kind != Kind::Cam) p.way = Way::Round;
    p.seed = throws(p) || p.kind == Kind::Totem ? std::clamp(p.seed, 1, limits::seed) : 1;
    p.again = throws(p) ? std::clamp(p.again, 0, 64) : 0;
    if (p.kind == Kind::Cam) {
        if (p.steps.isEmpty()) p.steps = {0};
        if (p.steps.size() > limits::steps) p.steps.resize(limits::steps);
        for (int &v : p.steps) v = std::clamp(v, lowestStep(p), highestStep(p));
        p.a = std::clamp(p.a, 1, 64);
        p.b = std::clamp(p.b, 1, 64);
        p.c = p.cam == CamKind::Climb ? std::clamp(p.c, 1, 2) : 1;
    } else if (isClutch(p)) {
        if (p.steps.isEmpty()) p.steps = {1};
        if (p.steps.size() > limits::steps) p.steps.resize(limits::steps);
        for (int &v : p.steps) v = v ? 1 : 0;
    } else p.steps.clear();
    if (!isTone(p)) p.control.clear();
    else if (p.control.isEmpty() || p.control.size() > 32) p.control = QStringLiteral("res");
    if (p.kind == Kind::Gear) {
        p.b = p.gear == GearKind::Once ? std::clamp(p.b, 0, limits::wait) : std::clamp(p.b, 1, 64);     // 0: once started, for good
        p.c = std::clamp(p.c, 1, 64);
        switch (p.gear) {
        case GearKind::Turn: case GearKind::Slip: p.a = std::clamp(p.a, -64, 64); break;
        case GearKind::Swing: p.a = std::clamp(p.a, 50, 80); break;
        case GearKind::Once: p.a = std::clamp(p.a, 0, limits::wait); break;
        default: p.a = std::clamp(p.a, 1, 64);
        }
    }
    if (p.kind == Kind::Gate) {
        p.a = std::clamp(p.a, 0, 64);
        p.b = std::clamp(p.b, 1, 64);
        p.c = 1;
        if (p.hears.size() > limits::ears) p.hears.resize(limits::ears);
    } else if (p.kind == Kind::Totem) {
        p.a = std::clamp(p.a, 1, 64);
        p.b = p.c = 1;
        p.unless = false;
        if (p.hears.size() > limits::ears) p.hears.resize(limits::ears);
        if (p.code.size() > limits::code) p.code.truncate(limits::code);
    } else { p.hears.clear(); p.unless = false; }
    if (p.kind != Kind::Totem) { p.code.clear(); p.draft.clear(); }
    if (p.draft == p.code || p.draft.size() > limits::code) p.draft.clear();
    if (!sounds(p)) p.asleep = false;
    p.before = p.tall = p.far = p.wide = 0;
    p.naps = false;
    if (p.kind != Kind::Yoke) p.right.clear();
    if (p.kind != Kind::Yoke && p.kind != Kind::Cast) p.left.clear();
    if (p.kind != Kind::Cast) p.mould = 0;
    if (!canRound(p)) p.round = false;
}

// A peg is a digit when it is one of the three common lengths, and otherwise a letter: a is the shortest, k one short of the longest.
static QChar pegText(quint8 g) { return g % 4 ? QChar(u'a' + g - 1) : QChar(u'0' + g / 4); }
static int pegFrom(QChar c) {
    if (c >= u'0' && c <= u'3') return (c.unicode() - u'0') * 4;
    return c >= u'a' && c <= u'k' ? c.unicode() - u'a' + 1 : -1;
}

// Ids are not saved. A part that drives a belt, or a drum that a gate hears, is given a pulley number in the file, and the belt or gate names that.
using Pulleys = QHash<PartId, int>;

static QJsonArray encode(const Stack &s, const Pulleys &pulleys);

static QJsonObject encode(const Part &p, const Pulleys &pulleys) {
    QJsonObject o;
    if (pulleys.contains(p.id)) o[u"pulley"] = pulleys.value(p.id);
    o[u"kind"] = kindName(p.kind);
    if (p.round) o[u"round"] = true;
    switch (p.kind) {
    case Kind::Drum: {
        QString pegs;
        for (quint8 g : p.pegs) pegs += pegText(g);
        o[u"sound"] = p.sound;
        o[u"pitch"] = p.pitch;
        o[u"ring"] = p.ring;
        o[u"pegs"] = pegs;
        if (!p.tone.isEmpty()) {
            QJsonObject tone;
            for (auto it = p.tone.cbegin(); it != p.tone.cend(); ++it) tone[it.key()] = it.value();
            o[u"tone"] = tone;
        }
        break;
    }
    case Kind::Cam: {
        QJsonArray steps;
        for (int v : p.steps) steps << v;
        o[u"shapes"] = camName(p.cam);
        o[u"steps"] = steps;
        o[u"a"] = p.a;
        o[u"b"] = p.b;
        if (p.cam == CamKind::Climb) o[u"only"] = p.c == 2;
        if (isTone(p)) o[u"control"] = p.control;
        if (p.octave != 12) o[u"octave"] = p.octave;
        if (p.way != Way::Round) o[u"way"] = QString::fromLatin1(kWays[int(p.way)]);
        break;
    }
    case Kind::Gear:
        o[u"does"] = gearName(p.gear);
        o[u"a"] = p.a;
        o[u"b"] = p.b;
        o[u"c"] = p.c;
        if (isClutch(p)) {
            QJsonArray steps;
            for (int v : p.steps) steps << v;
            o[u"steps"] = steps;
        }
        break;
    case Kind::Yoke:
        o[u"left"] = encode(p.left, pulleys);
        o[u"right"] = encode(p.right, pulleys);
        break;
    case Kind::Cast:
        o[u"mould"] = p.mould;
        o[u"parts"] = encode(p.left, pulleys);
        break;
    case Kind::Gate: {
        QJsonArray hears;
        for (PartId id : p.hears) if (pulleys.contains(id)) hears << pulleys.value(id);
        o[u"opens"] = p.unless ? QStringLiteral("unless") : QStringLiteral("when");
        o[u"hears"] = hears;
        o[u"a"] = p.a;
        o[u"b"] = p.b;
        break;
    }
    case Kind::Totem: {
        QJsonArray hears;
        for (PartId id : p.hears) if (pulleys.contains(id)) hears << pulleys.value(id);
        o[u"code"] = p.code;
        if (!p.draft.isEmpty()) o[u"draft"] = p.draft;
        o[u"ticks"] = p.a;
        if (!hears.isEmpty()) o[u"hears"] = hears;
        if (p.seed != 1) o[u"seed"] = p.seed;
        break;
    }
    case Kind::Landing: break;
    }
    if (p.asleep) o[u"asleep"] = true;
    if (throws(p)) {
        o[u"seed"] = p.seed;
        if (p.again) o[u"again"] = p.again;
    }
    return o;
}

static QJsonArray encode(const Stack &s, const Pulleys &pulleys) {
    QJsonArray a;
    for (const Part &p : s) a << encode(p, pulleys);
    return a;
}

QByteArray toJson(const Document &d) {
    QJsonArray all;
    Pulleys pulleys;
    for (const Sculpture &s : d.sculptures)
        if (s.belt && !pulleys.contains(s.belt)) pulleys.insert(s.belt, int(pulleys.size()) + 1);
    eachPart(const_cast<Document &>(d), [&](Part &p) { for (PartId id : p.hears) if (!pulleys.contains(id)) pulleys.insert(id, int(pulleys.size()) + 1); });
    for (const Sculpture &s : d.sculptures) {
        QJsonObject o;
        if (pulleys.contains(s.id)) o[u"pulley"] = pulleys.value(s.id);
        if (s.belt) o[u"belt"] = pulleys.value(s.belt);
        o[u"x"] = s.x;
        o[u"y"] = s.y;
        if (!s.name.isEmpty()) o[u"name"] = s.name;
        o[u"foot"] = s.foot;
        o[u"braked"] = s.braked;
        o[u"stack"] = encode(s.stack, pulleys);
        all << o;
    }
    QJsonObject root;
    bool later = false, latest = false, carved = false;
    eachPart(const_cast<Document &>(d), [&](Part &p) { carved |= p.kind == Kind::Totem || p.asleep; });
    eachPart(const_cast<Document &>(d), [&](Part &p) { later |= !p.tone.isEmpty() || p.kind == Kind::Landing || isStriker(p) || (p.kind == Kind::Cam && (p.cam == CamKind::Climb || p.cam == CamKind::Glide || p.cam == CamKind::Lean || isTone(p))); });
    eachPart(const_cast<Document &>(d), [&](Part &p) {
        latest |= throws(p) || p.kind == Kind::Gate || p.way != Way::Round || p.octave != 12 || (p.kind == Kind::Gear && p.gear == GearKind::Once) || p.tone.contains(QStringLiteral("tune"))
            || (isTone(p) && (p.control == u"dur" || p.control == u"tune")) || std::any_of(p.pegs.cbegin(), p.pegs.cend(), [](quint8 g) { return g % 4; });
    });
    // 5 has totems, or drums that are asleep. 4 has chance, gates, whatever happens once, and values between the usual ones. 2 has belts; 3 has storeys, strikers, glide, lean and tone cams, or drums with controls of their own. A version without them would play them wrongly.
    root[u"schema"] = carved ? 5 : latest ? 4 : later ? 3 : pulleys.isEmpty() ? 1 : 2;
    root[u"bpm"] = d.bpm;
    root[u"sculptures"] = all;
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

struct Bad { QString why; };

template <size_t N> static int nameIndex(const char *const (&names)[N], const QString &n, const char *what) {
    for (size_t i = 0; i < N; ++i) if (n == QLatin1String(names[i])) return int(i);
    throw Bad{QStringLiteral("Unknown %1 '%2'").arg(QLatin1String(what), n.left(40))};
}

struct Load {
    int budget = limits::parts;
    QHash<int, PartId> pulleys;
    QList<QPair<PartId, QList<int>>> ears;
    void pulley(const QJsonObject &o, PartId id) {
        const int n = o[u"pulley"].toInt();
        if (!n) return;
        if (pulleys.contains(n)) throw Bad{QStringLiteral("Two parts have pulley %1").arg(n)};
        pulleys.insert(n, id);
    }
};

static Stack decode(const QJsonArray &a, Document &d, int depth, Load &load);

static Part decode(const QJsonObject &o, Document &d, int depth, Load &load) {
    if (--load.budget < 0) throw Bad{QStringLiteral("More than %1 parts").arg(limits::parts)};
    Part p;
    p.id = d.fresh();
    load.pulley(o, p.id);
    p.round = o[u"round"].toBool(false);
    p.kind = Kind(nameIndex(kKinds, o[u"kind"].toString(), "kind of part"));
    switch (p.kind) {
    case Kind::Drum: {
        p.sound = o[u"sound"].toString();
        if (p.sound.isEmpty() || p.sound.size() > 64) throw Bad{QStringLiteral("A drum has no sound")};
        p.pitch = o[u"pitch"].toInt();
        p.ring = o[u"ring"].toDouble(0.2);
        const QString pegs = o[u"pegs"].toString();
        if (pegs.isEmpty() || pegs.size() > limits::holes) throw Bad{QStringLiteral("A drum needs 1 to %1 holes").arg(limits::holes)};
        for (QChar c : pegs) {
            if (pegFrom(c) < 0) throw Bad{QStringLiteral("A peg must be 0 to 3, or a to k")};
            p.pegs << quint8(pegFrom(c));
        }
        const QJsonObject tone = o[u"tone"].toObject();
        for (auto it = tone.begin(); it != tone.end(); ++it) {
            if (!it.value().isDouble()) throw Bad{QStringLiteral("A drum's %1 is not a number").arg(it.key().left(40))};
            p.tone.insert(it.key(), it.value().toDouble());
        }
        break;
    }
    case Kind::Cam: {
        p.cam = CamKind(nameIndex(kCams, o[u"shapes"].toString(), "cam"));
        const QJsonArray steps = o[u"steps"].toArray();
        if (steps.isEmpty() || steps.size() > limits::steps) throw Bad{QStringLiteral("A cam needs 1 to %1 steps").arg(limits::steps)};
        for (const auto &v : steps) p.steps << v.toInt();
        p.a = o[u"a"].toInt(1);
        p.b = o[u"b"].toInt(1);
        if (o[u"only"].toBool()) p.c = 2;
        p.control = o[u"control"].toString();
        p.octave = o[u"octave"].toInt(12);
        if (o.contains(u"way")) p.way = Way(nameIndex(kWays, o[u"way"].toString(), "way round"));
        break;
    }
    case Kind::Gear:
        p.gear = GearKind(nameIndex(kGears, o[u"does"].toString(), "gear"));
        p.a = o[u"a"].toInt(1);
        p.b = o[u"b"].toInt(1);
        p.c = o[u"c"].toInt(1);
        if (isClutch(p)) {
            const QJsonArray steps = o[u"steps"].toArray();
            if (steps.isEmpty() || steps.size() > limits::steps) throw Bad{QStringLiteral("A clutch needs 1 to %1 steps").arg(limits::steps)};
            for (const auto &v : steps) p.steps << v.toInt();
        }
        break;
    case Kind::Yoke:
        if (depth >= limits::depth) throw Bad{QStringLiteral("Yokes are nested more than %1 deep").arg(limits::depth)};
        p.left = decode(o[u"left"].toArray(), d, depth + 1, load);
        p.right = decode(o[u"right"].toArray(), d, depth + 1, load);
        break;
    case Kind::Cast:
        if (depth >= limits::depth) throw Bad{QStringLiteral("Parts are nested more than %1 deep").arg(limits::depth)};
        p.mould = o[u"mould"].toInt();
        p.left = decode(o[u"parts"].toArray(), d, depth + 1, load);
        if (p.mould < 1 || p.mould > 9999 || p.left.empty()) throw Bad{QStringLiteral("A casting has no mould, or nothing in it")};
        break;
    case Kind::Gate: {
        const QString opens = o[u"opens"].toString();
        if (opens != u"when" && opens != u"unless") throw Bad{QStringLiteral("A gate opens neither when nor unless")};
        p.unless = opens == u"unless";
        p.a = o[u"a"].toInt(1);
        p.b = o[u"b"].toInt(8);
        QList<int> hears;
        for (const auto &v : o[u"hears"].toArray()) hears << v.toInt();
        if (hears.size() > limits::ears) throw Bad{QStringLiteral("A gate hears more than %1 drums").arg(limits::ears)};
        load.ears << qMakePair(p.id, hears);
        break;
    }
    case Kind::Totem: {
        if (!o[u"code"].isString() || o[u"code"].toString().size() > limits::code) throw Bad{QStringLiteral("A totem has no code, or too much")};
        p.code = o[u"code"].toString();
        if (const QString draft = o[u"draft"].toString(); totem::carve(draft)->holes > 0) p.draft = draft;
        p.a = o[u"ticks"].toInt(16);
        QList<int> hears;
        for (const auto &v : o[u"hears"].toArray()) hears << v.toInt();
        if (hears.size() > limits::ears) throw Bad{QStringLiteral("A totem hears more than %1 things").arg(limits::ears)};
        load.ears << qMakePair(p.id, hears);
        break;
    }
    case Kind::Landing: break;
    }
    p.seed = o[u"seed"].toInt(1);
    p.again = o[u"again"].toInt();
    p.asleep = o[u"asleep"].toBool();
    tidy(p);
    return p;
}

static Stack decode(const QJsonArray &a, Document &d, int depth, Load &load) {
    Stack s;
    for (const auto &v : a) s.push_back(decode(v.toObject(), d, depth, load));
    return s;
}

std::optional<Document> fromJson(const QByteArray &bytes, QString *error) {
    QString why;
    if (bytes.size() > 4 * 1024 * 1024) why = QStringLiteral("The file is larger than 4 MiB");
    else {
        QJsonParseError pe;
        const QJsonObject root = QJsonDocument::fromJson(bytes, &pe).object();
        if (pe.error != QJsonParseError::NoError) why = QStringLiteral("Not valid JSON: ") + pe.errorString();
        else if (root[u"schema"].toInt() < 1 || root[u"schema"].toInt() > 5) why = QStringLiteral("This file was made by a newer version");
        else if (!root[u"sculptures"].isArray())            // the files of the first Totems have the same ending. Opened as an empty floor, one would be lost at the next Save
            why = root.contains(u"nodes") ? QStringLiteral("This is a piece for the first Totems, which Totems II cannot open") : QStringLiteral("This is not a Totems II piece");
        else {
            try {
                Document d;
                d.bpm = std::clamp(root[u"bpm"].toInt(120), 20, 300);
                Load load;
                QList<QPair<PartId, int>> belts;
                const QJsonArray all = root[u"sculptures"].toArray();
                if (all.size() > limits::sculptures) throw Bad{QStringLiteral("More than %1 sculptures").arg(limits::sculptures)};
                for (const auto &v : all) {
                    const QJsonObject o = v.toObject();
                    Sculpture s;
                    s.id = d.fresh();
                    load.pulley(o, s.id);
                    if (const int n = o[u"belt"].toInt()) belts << qMakePair(s.id, n);
                    s.x = o[u"x"].toDouble();
                    s.y = o[u"y"].toDouble();
                    if (!std::isfinite(s.x) || !std::isfinite(s.y) || std::fabs(s.x) > 1e6 || std::fabs(s.y) > 1e6) throw Bad{QStringLiteral("A sculpture stands nowhere")};
                    s.name = o[u"name"].toString().simplified().left(limits::name);
                    s.foot = o[u"foot"].toBool(true);
                    s.braked = o[u"braked"].toBool(false);
                    s.stack = decode(o[u"stack"].toArray(), d, 0, load);
                    d.sculptures.push_back(std::move(s));
                }
                for (const auto &[gate, hears] : load.ears)
                    for (int n : hears) {
                        const Part *drum = load.pulleys.contains(n) ? d.part(load.pulleys.value(n)) : nullptr;
                        Part *g = d.part(gate);
                        if (!drum || !canRing(*g, *drum)) throw Bad{QStringLiteral("Something hears drum %1, which is not there").arg(n)};
                        if (!g->hears.contains(drum->id)) g->hears << drum->id;
                    }
                eachPart(d, [&](Part &p) {
                    if (p.kind != Kind::Cast) return;
                    eachPart(p.left, [&](Part &q) { if (q.kind == Kind::Cast && q.mould == p.mould) throw Bad{QStringLiteral("Casting %1 is inside itself").arg(mouldName(p.mould))}; });
                    if (!alike(p.left, castings(d, p.mould)[0]->left)) throw Bad{QStringLiteral("The castings of %1 are not the same").arg(mouldName(p.mould))};
                });
                for (const auto &[foot, n] : belts) {
                    if (!load.pulleys.contains(n)) throw Bad{QStringLiteral("A belt goes to pulley %1, which is not there").arg(n)};
                    if (!d.belt(load.pulleys.value(n), foot)) throw Bad{QStringLiteral("The belt from pulley %1 cannot go where it does").arg(n)};
                }
                return d;
            } catch (const Bad &b) { why = b.why; }
        }
    }
    if (error) *error = why;
    return {};
}

}
