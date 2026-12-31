#include "core/totem.h"
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace turnings::totem {

namespace limits {
inline constexpr int edits = 16, ahead = 1024, nodes = 2048, depth = 48, listItems = 64, visits = 4096, frames = 32, notes = 16, arenaBytes = 128 * 1024, code = 8192;
inline constexpr qint64 counted = 1 << 18;         // ticks of a totem's own notes that are counted for a striker
inline constexpr double maxInteger = 9007199254740991.0;
}

static QString roleName(Role r) {
    switch (r) {
    case Role::Number: return QStringLiteral("number");
    case Role::Integer: return QStringLiteral("whole number");
    case Role::PositiveInteger: return QStringLiteral("whole number above 0");
    case Role::Bool: return QStringLiteral("test");
    case Role::List: return QStringLiteral("list");
    case Role::Closure: return QStringLiteral("function");
    case Role::Value: return QStringLiteral("value");
    case Role::Body: return QStringLiteral("body");
    case Role::Instrument: return QStringLiteral("instrument");
    case Role::Control: return QStringLiteral("control");
    case Role::Bindings: return QStringLiteral("names");
    case Role::Params: return QStringLiteral("inputs");
    case Role::ListAim: return QStringLiteral("name of a list");
    case Role::NumberAim: return QStringLiteral("name of a number");
    case Role::PartAim: return QStringLiteral("part");
    case Role::None: break;
    }
    return QStringLiteral("nothing");
}

static QString kindName(Kind k) {
    switch (k) {
    case Kind::Number: return QStringLiteral("a number");
    case Kind::Bool: return QStringLiteral("a true or false test");
    case Kind::List: return QStringLiteral("a list");
    case Kind::Closure: return QStringLiteral("a function");
    case Kind::Unit: return QStringLiteral("an action");
    default: return QStringLiteral("a value");
    }
}

const QList<OpInfo> &operators() {
    using R = Role;
    static const QList<OpInfo> table = {
        {Op::Run, "run", {}, R::Body, 0, -1, Kind::Unit, true, "Structure", "Everything in the totem, done once every tick"},
        {Op::When, "when", {R::Bool}, R::Body, 0, -1, Kind::Unit, false, "Structure", "Do the body only when the test is true"},
        {Op::If, "if", {R::Bool, R::Body, R::Body}, R::None, 0, 0, Kind::Unknown, false, "Structure", "Choose one of two branches"},
        {Op::Do, "do", {}, R::Body, 0, -1, Kind::Unknown, false, "Structure", "Several expressions in order"},
        {Op::Let, "let", {R::Bindings}, R::Body, 1, -1, Kind::Unknown, false, "Structure", "Name a value for use inside"},
        {Op::Lambda, "lambda", {R::Params}, R::Body, 1, -1, Kind::Closure, false, "Structure", "A function with named inputs"},
        {Op::Call, "call", {R::Closure}, R::Value, 0, -1, Kind::Unknown, false, "Structure", "Use a function"},
        {Op::Add, "+", {}, R::Number, 2, -1, Kind::Number, false, "Arithmetic", "Add"},
        {Op::Mul, "*", {}, R::Number, 2, -1, Kind::Number, false, "Arithmetic", "Multiply"},
        {Op::Sub, "-", {R::Number, R::Number}, R::None, 0, 0, Kind::Number, false, "Arithmetic", "Subtract"},
        {Op::Div, "/", {R::Number, R::Number}, R::None, 0, 0, Kind::Number, false, "Arithmetic", "Divide"},
        {Op::Pow, "pow", {R::Number, R::Number}, R::None, 0, 0, Kind::Number, false, "Arithmetic", "Raise a to the power b"},
        {Op::Mod, "mod", {R::Integer, R::PositiveInteger}, R::None, 0, 0, Kind::Number, false, "Rhythm", "Remainder: counts 0 to m-1"},
        {Op::ZMod, "zmod", {R::Integer, R::PositiveInteger}, R::None, 0, 0, Kind::Bool, false, "Rhythm", "True every m-th tick"},
        {Op::Eq, "=", {R::Number, R::Number}, R::None, 0, 0, Kind::Bool, false, "Logic", "Are two numbers equal"},
        {Op::Lt, "<", {R::Number, R::Number}, R::None, 0, 0, Kind::Bool, false, "Logic", "Is a less than b"},
        {Op::Gt, ">", {R::Number, R::Number}, R::None, 0, 0, Kind::Bool, false, "Logic", "Is a greater than b"},
        {Op::And, "and", {R::Bool, R::Bool}, R::None, 0, 0, Kind::Bool, false, "Logic", "Both are true"},
        {Op::Or, "or", {R::Bool, R::Bool}, R::None, 0, 0, Kind::Bool, false, "Logic", "Either is true"},
        {Op::Not, "not", {R::Bool}, R::None, 0, 0, Kind::Bool, false, "Logic", "Opposite of a test"},
        {Op::List, "list", {}, R::Value, 0, -1, Kind::List, false, "Lists", "An ordered list of values"},
        {Op::Len, "len", {R::List}, R::None, 0, 0, Kind::Number, false, "Lists", "How many items"},
        {Op::At, "at", {R::List, R::Integer}, R::None, 0, 0, Kind::Unknown, false, "Lists", "Item i, wrapping around"},
        {Op::Cycle, "cycle", {R::List}, R::None, 0, 0, Kind::Unknown, false, "Lists", "Step through a list, one item for each tick"},
        {Op::Map, "map", {R::Closure, R::List}, R::None, 0, 0, Kind::List, false, "Lists", "Apply a function to every item"},
        {Op::Rand, "rand", {R::Number, R::Number}, R::None, 0, 0, Kind::Number, false, "Arithmetic", "A repeatable random number between two bounds"},
        {Op::Play, "play", {R::Instrument}, R::Control, 0, -1, Kind::Unit, true, "Sound", "Play one note at this tick"},
        {Op::Rotate, "rotate", {R::ListAim, R::Integer}, R::None, 0, 0, Kind::Unit, true, "Edits", "Move the first items of a list round to its end, this many of them"},
        {Op::Swap, "swap", {R::NumberAim, R::NumberAim}, R::None, 0, 0, Kind::Unit, true, "Edits", "Exchange two numbers that have names"},
        {Op::Heard, "heard", {}, R::PositiveInteger, 0, 1, Kind::Bool, false, "Others", "Did something it hears sound in the tick before this one. With a number, that one of them"},
        {Op::Since, "since", {}, R::PositiveInteger, 0, 1, Kind::Number, false, "Others", "Ticks since something it hears last sounded; a million if it has not. With a number, that one of them"},
        {Op::Below, "below", {}, R::None, 0, 0, Kind::Bool, false, "Others", "Does the drum or totem beneath sound at this moment"},
        {Op::Share, "share", {R::Bindings}, R::None, 0, 0, Kind::Unit, true, "Others", "Name values for every totem it holds up"},
        {Op::Trade, "trade", {R::ListAim, R::ListAim}, R::None, 0, 0, Kind::Unit, true, "Edits", "Exchange two lists, here or in other parts"},
        {Op::Handover, "handover", {R::ListAim, R::ListAim, R::PositiveInteger}, R::None, 0, 0, Kind::Unit, true, "Edits", "Exchange two lists this many ticks from now, in full view"},
        {Op::Wake, "wake", {}, R::PartAim, 0, 1, Kind::Unit, true, "Edits", "Wake what the ring is dragged to. With a number, that one of them"},
        {Op::Park, "park", {}, R::PartAim, 0, 1, Kind::Unit, true, "Edits", "Put to sleep what the ring is dragged to. With a number, that one of them"},
        {Op::Lift, "lift", {R::Number}, R::None, 0, 0, Kind::Unit, true, "Others", "Raise everything it holds up by this many semitones"},
        {Op::Reach, "reach", {R::Number}, R::None, 0, 0, Kind::Unit, true, "Others", "How loud everything it holds up is: 0 silent, 1 full"},
        {Op::Shine, "shine", {R::Number}, R::None, 0, 0, Kind::Unit, true, "Others", "How bright everything it holds up is: 0 dull, 1 bright"},
        {Op::Lean, "lean", {R::Number}, R::None, 0, 0, Kind::Unit, true, "Others", "Move everything it holds up left, to -1, or right, to 1"},
    };
    return table;
}

const OpInfo *findOperator(const QString &name) {
    static const QHash<QString, const OpInfo *> index = [] {
        QHash<QString, const OpInfo *> h;
        for (const OpInfo &o : operators()) h.insert(QString::fromLatin1(o.name), &o);
        return h;
    }();
    return index.value(name);
}

namespace {

struct Builtin { Op op; const char *name; };
const Builtin kBuiltins[] = {{Op::Clock, "clock"}, {Op::Beat, "beat"}, {Op::Time, "time"}, {Op::Bpm, "bpm"}, {Op::Tpb, "tpb"}};
const Builtin *findBuiltin(const QString &n) {
    for (const Builtin &b : kBuiltins) if (n == QLatin1String(b.name)) return &b;
    return nullptr;
}
bool isReserved(const QString &n) {
    const OpInfo *o = findOperator(n);
    return (o && o->op < Op::Heard) || findBuiltin(n) || n == u"true" || n == u"false" || n == u"target";
}
bool isIdentifier(const QString &n) {
    static const QRegularExpression re(QStringLiteral("\\A[A-Za-z][A-Za-z0-9_-]*\\z"));
    return n.size() <= 64 && re.match(n).hasMatch();
}
bool parseNumber(const QString &lexeme, double *out) {
    static const QRegularExpression re(QStringLiteral("\\A-?[0-9]+([.][0-9]+)?([eE][+-]?[0-9]+)?\\z"));
    if (lexeme.size() > 40 || !re.match(lexeme).hasMatch()) return false;
    bool ok = false;
    const double v = lexeme.toDouble(&ok);
    if ((!ok && !(v == 0.0)) || !std::isfinite(v)) return false;
    if (out) *out = v;
    return true;
}
bool isIntegral(double v) { return std::isfinite(v) && std::trunc(v) == v && std::fabs(v) <= limits::maxInteger; }
bool leafTag(Tag t) { return t == Tag::Number || t == Tag::Boolean || t == Tag::Reference || t == Tag::Instrument || t == Tag::Declaration || t == Tag::Aim || t == Tag::Hole; }

struct Fail { QString message; int at; };

struct Parser {
    const QString &src;
    std::vector<Node> &nodes;
    int pos = 0;
    QStringList targets;        // what Totems names as heard, in the order it is first met. Here they are the first, second and so on of what the ring is dragged to

    void skip() {
        while (pos < src.size()) {
            const QChar c = src[pos];
            if (c == u';') while (pos < src.size() && src[pos] != u'\n') ++pos;
            else if (c.isSpace()) ++pos;
            else break;
        }
    }
    bool peek(QChar c) { skip(); return pos < src.size() && src[pos] == c; }
    void expect(QChar c) {
        if (!peek(c)) throw Fail{pos >= src.size() ? QStringLiteral("It ends too soon: a '%1' is missing").arg(c) : QStringLiteral("A '%1' belongs here").arg(c), pos};
        ++pos;
    }
    QString atom(int *start) {
        skip();
        *start = pos;
        while (pos < src.size() && !src[pos].isSpace() && src[pos] != u'(' && src[pos] != u')' && src[pos] != u';') ++pos;
        if (pos == *start) throw Fail{pos >= src.size() ? QStringLiteral("It ends too soon") : QStringLiteral("A word or a number belongs here"), pos};
        return src.mid(*start, pos - *start);
    }
    int add(Tag tag, const QString &value, int from, int to, std::vector<int> kids = {}) {
        if (int(nodes.size()) >= limits::nodes) throw Fail{QStringLiteral("Too much for one totem"), from};
        Node n;
        n.tag = tag;
        n.value = value;
        n.from = from;
        n.to = to;
        n.kids = std::move(kids);
        nodes.push_back(std::move(n));
        const int id = int(nodes.size()) - 1;
        for (int k : nodes[size_t(id)].kids) nodes[size_t(k)].parent = id;
        return id;
    }
    int hole(Role role, int from) {                 // num is what belongs there
        const int id = add(Tag::Hole, QStringLiteral("?"), from, pos);
        nodes[size_t(id)].num = double(role);
        return id;
    }
    int declaration() {
        int s;
        const QString n = atom(&s);
        if (!isIdentifier(n)) throw Fail{QStringLiteral("'%1' cannot be a name").arg(n), s};
        if (isReserved(n)) throw Fail{QStringLiteral("'%1' is a word of the language, so it cannot be a name").arg(n), s};
        return add(Tag::Declaration, n, s, pos);
    }
    // What an edit is of: a name, (of 2 name) for one in the second thing the ring is dragged to, or (of 2) for the steps of a cam or the pegs of
    // a drum. For wake and park, which are of whole parts, a number or self.
    int aim(Role role) {
        const int open = peek(u'(') ? pos++ : pos;
        const bool form = pos > open;
        int s;
        QString a = atom(&s), name;
        double ring = 0;
        const auto named = [&](const QString &n, int at) {
            if (!isIdentifier(n) || isReserved(n)) throw Fail{QStringLiteral("The name of a %1 belongs here").arg(role == Role::NumberAim ? QStringLiteral("number") : QStringLiteral("list")), at};
            return n;
        };
        const auto which = [&](const QString &n, int at) {
            double v;
            if (!parseNumber(n, &v) || !isIntegral(v) || v < 1 || v > 99) throw Fail{QStringLiteral("Which one its ring is dragged to is said with a plain number, from 1"), at};
            return v;
        };
        if (a == u"?" && !form) return hole(role, s);
        if (form && a == u"target") {
            name = atom(&s);
            if (role == Role::PartAim) {
                if (!targets.contains(name)) targets << name;
                ring = double(targets.indexOf(name) + 1);
                name.clear();
            } else name = named(name, s);
        } else if (role == Role::PartAim) {
            if (form) throw Fail{QStringLiteral("A number belongs here, for which one its ring is dragged to, or self"), s};
            ring = a == u"self" ? Aim::kSelf : which(a, s);
        } else if (form) {
            if (a != u"of") throw Fail{QStringLiteral("The list has to have a name, given with let or share. It cannot be worked out here"), s};
            a = atom(&s);
            ring = which(a, s);
            if (!peek(u')')) { a = atom(&s); name = named(a, s); }
            else if (role == Role::NumberAim) throw Fail{QStringLiteral("The name of a number belongs here"), pos};
        } else name = named(a, s);
        if (form) expect(u')');
        const int id = add(Tag::Aim, src.mid(open, pos - open).simplified(), open, pos);
        nodes[size_t(id)].num = ring;
        nodes[size_t(id)].name = name;
        return id;
    }
    int expr(int depth, Role role, bool top = false) {
        if (role == Role::ListAim || role == Role::NumberAim || role == Role::PartAim) return aim(role);
        if (depth > limits::depth) throw Fail{QStringLiteral("Nested deeper than %1 levels").arg(limits::depth), pos};
        if (role == Role::PositiveInteger && peek(u'(')) {         // (heard (target x)), as Totems writes it
            const int open = pos, mark = pos++;
            int s;
            if (atom(&s) == u"target") {
                const QString name = atom(&s);
                expect(u')');
                if (!targets.contains(name)) targets << name;
                return add(Tag::Number, QString::number(targets.indexOf(name) + 1), open, pos);
            }
            pos = mark;
        }
        if (!peek(u'(')) {
            int s;
            const QString a = atom(&s);
            if (a == u"?" && role != Role::Instrument) return hole(role, s);
            if (role == Role::Instrument) {
                if (!isIdentifier(a)) throw Fail{QStringLiteral("An instrument's name belongs here"), s};
                return add(Tag::Instrument, a, s, pos);
            }
            if (parseNumber(a, nullptr)) return add(Tag::Number, a, s, pos);
            if (a == u"true" || a == u"false") return add(Tag::Boolean, a, s, pos);
            if (isIdentifier(a) && (findBuiltin(a) || !isReserved(a))) return add(Tag::Reference, a, s, pos);
            throw Fail{QStringLiteral("'%1' is not a number or a name").arg(a), s};
        }
        const int open = pos++;
        int s;
        const QString name = atom(&s);
        const OpInfo *op = findOperator(name);
        if (!op) {
            if (name == u"target") throw Fail{QStringLiteral("Targets are not written here. Drag from the ring beside the totem to what it should hear"), s};
            if (name == u"of") throw Fail{QStringLiteral("of can only say what is to be rotated, swapped, traded or handed over"), s};
            throw Fail{QStringLiteral("'%1' is not a word of the language").arg(name), s};
        }
        if (role == Role::Instrument) throw Fail{QStringLiteral("An instrument's name belongs here"), s};
        if (op->op == Op::Run && !top) throw Fail{QStringLiteral("run cannot be inside anything"), s};
        std::vector<int> kids;
        int n = 0;
        while (!peek(u')')) {
            const int at = pos;
            if (at >= src.size()) throw Fail{QStringLiteral("It ends too soon: a ')' is missing"), at};
            const Role r = n < op->fixed.size() ? op->fixed[n] : op->rest;
            if (r == Role::None || (n >= op->fixed.size() && op->restMax >= 0 && n - int(op->fixed.size()) >= op->restMax)) throw Fail{QStringLiteral("Too much for %1").arg(name), at};
            if (r == Role::Bindings) kids.push_back(bindings(depth + 1));
            else if (r == Role::Params) kids.push_back(params());
            else if (r == Role::Control) kids.push_back(control(depth + 1));
            else kids.push_back(expr(depth + 1, r));
            ++n;
        }
        const int min = int(op->fixed.size()) + op->restMin;
        if (n < min) throw Fail{QStringLiteral("%1 needs %2 thing(s) after it, and has %3").arg(name).arg(min).arg(n), pos};
        ++pos;
        const int id = add(Tag::Form, name, open, pos, std::move(kids));
        nodes[size_t(id)].op = op->op;
        return id;
    }
    int bindings(int depth) {
        const int open = pos;
        expect(u'(');
        std::vector<int> kids;
        while (!peek(u')')) {
            const int at = pos;
            expect(u'(');
            const int d = declaration();
            const int v = expr(depth + 2, Role::Value);
            expect(u')');
            kids.push_back(add(Tag::Binding, {}, at, pos, {d, v}));
        }
        ++pos;
        return add(Tag::Bindings, {}, open, pos, std::move(kids));
    }
    int params() {
        const int open = pos;
        expect(u'(');
        std::vector<int> kids;
        while (!peek(u')')) kids.push_back(declaration());
        ++pos;
        return add(Tag::Params, {}, open, pos, std::move(kids));
    }
    int control(int depth) {
        int s;
        const QString k = atom(&s);
        if (!k.startsWith(u':') || !isIdentifier(k.mid(1))) throw Fail{QStringLiteral("A control belongs here, such as :freq"), s};
        if (peek(u')')) throw Fail{QStringLiteral("%1 needs a value").arg(k), pos};
        const int v = expr(depth + 1, Role::Number);
        return add(Tag::Control, k.mid(1), s, pos, {v});
    }
};

// What is known of an expression before it is run.
enum class Effect : quint8 { Pure, Effect, Unknown };
Effect join(Effect a, Effect b) {
    if (a == Effect::Effect || b == Effect::Effect) return Effect::Effect;
    if (a == Effect::Unknown || b == Effect::Unknown) return Effect::Unknown;
    return Effect::Pure;
}
struct Type {
    Kind kind = Kind::Unknown;
    Effect effect = Effect::Pure;
    Effect callEffect = Effect::Unknown;
    int arity = -1;
    std::shared_ptr<Type> result;
};

struct Checker {
    Carved &c;
    std::vector<Node> &nodes;
    struct Scope { QString name; int decl; Type type; };
    std::vector<Scope> scope;
    bool usesBelow = false;
    QString firstHole;
    QHash<QString, int> given;      // the values of the names it shares

    // An edit is of something written out under a name, which can be found again when the code has moved round it.
    void aim(int id, Role role) {
        Node &n = nodes[size_t(id)];
        n.op = Op::Aim;
        c.rewrites = true;
        if (n.num != 0) {
            if (n.num > 0) { c.rings = true; c.ears = std::max(c.ears, int(n.num)); }
            return;
        }
        int value = -1;
        for (auto it = scope.rbegin(); it != scope.rend(); ++it)
            if (it->name == n.name) {
                const Node &by = nodes[size_t(nodes[size_t(it->decl)].parent)];
                if (by.tag != Tag::Binding) error(id, QStringLiteral("'%1' is an input of a function, so there is nothing written to change").arg(n.name));
                n.ref = it->decl;
                value = by.kids[1];
                break;
            }
        if (value < 0 && given.contains(n.name)) { value = given.value(n.name); n.ref = nodes[size_t(nodes[size_t(value)].parent)].kids[0]; }
        if (value < 0) {                                        // shared by a totem below
            if (!c.wants.contains(n.name)) c.wants << n.name;
            return;
        }
        if (nodes[size_t(value)].tag == Tag::Hole) return;
        if (role == Role::ListAim && nodes[size_t(value)].op != Op::List) error(id, QStringLiteral("'%1' is not a list written out, such as (list 1 2 3)").arg(n.name));
        if (role == Role::NumberAim && nodes[size_t(value)].tag != Tag::Number) error(id, QStringLiteral("'%1' is not a number written out").arg(n.name));
    }

    [[noreturn]] void error(int n, const QString &m) { throw Fail{m, nodes[size_t(n)].from}; }

    void expect(int id, const Type &t, Role role) {
        const Node &n = nodes[size_t(id)];
        if (t.effect == Effect::Effect) error(id, QStringLiteral("Only a calculation can go here, not something that plays or hands on"));
        const auto want = [&](Kind k) { if (t.kind != Kind::Unknown && t.kind != k) error(id, QStringLiteral("A %1 belongs here, but this gives %2").arg(roleName(role), kindName(t.kind))); };
        switch (role) {
        case Role::Number: want(Kind::Number); break;
        case Role::Integer: case Role::PositiveInteger:
            want(Kind::Number);
            if (n.tag == Tag::Number) {
                if (!isIntegral(n.num)) error(id, QStringLiteral("A whole number belongs here"));
                if (role == Role::PositiveInteger && n.num <= 0) error(id, QStringLiteral("This must be above 0"));
            }
            break;
        case Role::Bool: want(Kind::Bool); break;
        case Role::List: want(Kind::List); break;
        case Role::Closure: want(Kind::Closure); break;
        case Role::Value: if (t.kind == Kind::Unit) error(id, QStringLiteral("A value belongs here, but this gives nothing")); break;
        default: break;
        }
    }
    Type body(int self, int from, bool pure, int depth) {
        Type last{Kind::Unit, Effect::Pure, Effect::Unknown, -1, {}};
        Effect e = Effect::Pure;
        const std::vector<int> kids = nodes[size_t(self)].kids;
        for (size_t i = size_t(from); i < kids.size(); ++i) {
            last = expr(kids[i], pure, depth);
            e = join(e, last.effect);
            if (pure && last.effect == Effect::Effect) error(kids[i], QStringLiteral("Nothing that plays or hands on can be used inside a calculation"));
        }
        last.effect = e;
        return last;
    }
    Type expr(int id, bool pure, int depth) {
        Node &n = nodes[size_t(id)];
        switch (n.tag) {
        case Tag::Number:
            if (!parseNumber(n.value, &n.num)) error(id, QStringLiteral("Not a number"));
            n.op = Op::Number;
            return Type{Kind::Number, Effect::Pure, Effect::Unknown, -1, {}};
        case Tag::Boolean:
            n.op = Op::Boolean;
            n.num = n.value == u"true";
            return Type{Kind::Bool, Effect::Pure, Effect::Unknown, -1, {}};
        case Tag::Reference: {
            if (const Builtin *b = findBuiltin(n.value)) { n.op = b->op; return Type{Kind::Number, Effect::Pure, Effect::Unknown, -1, {}}; }
            for (auto it = scope.rbegin(); it != scope.rend(); ++it)
                if (it->name == n.value) {
                    n.op = Op::Local;
                    n.ref = it->decl;
                    Type t = it->type;
                    t.effect = Effect::Pure;
                    return t;
                }
            n.op = Op::Ground;                                  // shared by this totem, or by one below
            if (!c.shares.contains(n.value) && !c.wants.contains(n.value)) c.wants << n.value;
            return {};
        }
        case Tag::Form: return form(id, pure, depth);
        case Tag::Hole:                                         // anything may come here
            n.op = Op::Hole;
            if (!c.holes++) { c.errorAt = n.from; firstHole = QStringLiteral("There is an empty place, which needs a %1").arg(roleName(Role(int(n.num)))); }
            return {};
        default: error(id, QStringLiteral("This does not belong here"));
        }
    }
    Type form(int id, bool pure, int depth) {
        const OpInfo *o = findOperator(nodes[size_t(id)].value);
        const std::vector<int> kids = nodes[size_t(id)].kids;
        const int count = int(kids.size());
        Type t{o->result, Effect::Pure, Effect::Unknown, -1, {}};
        const auto role = [&](int i) { return i < o->fixed.size() ? o->fixed[i] : o->rest; };
        switch (o->op) {
        case Op::Run: case Op::Do: {
            const Type b = body(id, 0, pure, depth + 1);
            if (o->op == Op::Do) t = b;
            t.effect = b.effect;
            return t;
        }
        case Op::When:
            expect(kids[0], expr(kids[0], true, depth + 1), Role::Bool);
            t.effect = body(id, 1, pure, depth + 1).effect;
            return t;
        case Op::If: {
            expect(kids[0], expr(kids[0], true, depth + 1), Role::Bool);
            const Type a = expr(kids[1], pure, depth + 1), b = expr(kids[2], pure, depth + 1);
            if (a.kind == b.kind && a.kind != Kind::Closure) t.kind = a.kind;
            t.effect = join(a.effect, b.effect);
            return t;
        }
        case Op::Let: return let(id, pure, depth);
        case Op::Lambda: return lambda(id, depth);
        case Op::Call: {
            const Type f = expr(kids[0], pure, depth + 1);
            expect(kids[0], f, Role::Closure);
            for (int i = 1; i < count; ++i) expect(kids[size_t(i)], expr(kids[size_t(i)], true, depth + 1), Role::Value);
            if (f.arity >= 0 && f.arity != count - 1) error(id, QStringLiteral("This function takes %1 input(s), and is given %2").arg(f.arity).arg(count - 1));
            if (f.result) t = *f.result;
            t.effect = f.callEffect;
            if (pure && t.effect == Effect::Effect) error(id, QStringLiteral("This function plays or hands on, so it cannot be called inside a calculation"));
            return t;
        }
        case Op::Map: {
            const Type f = expr(kids[0], true, depth + 1);
            expect(kids[0], f, Role::Closure);
            if (f.arity >= 0 && f.arity != 1) error(kids[0], QStringLiteral("map needs a function with exactly one input"));
            if (f.callEffect == Effect::Effect) error(kids[0], QStringLiteral("map needs a function that only calculates"));
            if (f.result && f.result->kind == Kind::Unit) error(kids[0], QStringLiteral("map needs a function that gives a value"));
            expect(kids[1], expr(kids[1], true, depth + 1), Role::List);
            return t;
        }
        case Op::Play: play(id, depth); t.effect = Effect::Effect; break;
        case Op::Share:
            if (nodes[size_t(id)].parent != 0) error(id, QStringLiteral("share belongs at the top of a totem, inside nothing else"));
            share(id, depth);
            t.effect = Effect::Effect;
            break;
        case Op::Rotate: case Op::Swap: case Op::Trade: case Op::Handover: case Op::Wake: case Op::Park:
            if (!count) c.rings = c.rewrites = true;            // wake or park, of everything
            for (int i = 0; i < count; ++i) {
                if (nodes[size_t(kids[size_t(i)])].tag == Tag::Aim) aim(kids[size_t(i)], role(i));
                else expect(kids[size_t(i)], expr(kids[size_t(i)], true, depth + 1), role(i));
            }
            t.effect = Effect::Effect;
            break;
        case Op::Heard: case Op::Since:
            c.listens = c.rings = true;
            if (count) {
                expect(kids[0], expr(kids[0], true, depth + 1), Role::PositiveInteger);
                if (nodes[size_t(kids[0])].tag == Tag::Hole) break;
                if (nodes[size_t(kids[0])].tag != Tag::Number) error(kids[0], QStringLiteral("Which one it hears is said with a plain number"));
                c.ears = std::max(c.ears, int(nodes[size_t(kids[0])].num));
            }
            break;
        case Op::Below: usesBelow = true; break;
        case Op::Lift: case Op::Reach: case Op::Shine: case Op::Lean:
            expect(kids[0], expr(kids[0], true, depth + 1), Role::Number);
            c.bends = true;
            t.effect = Effect::Effect;
            break;
        default:
            if (o->op == Op::List && count > limits::listItems) error(id, QStringLiteral("A list can hold at most %1 items").arg(limits::listItems));
            for (int i = 0; i < count; ++i) expect(kids[size_t(i)], expr(kids[size_t(i)], true, depth + 1), role(i));
        }
        if (pure && t.effect == Effect::Effect) error(id, QStringLiteral("%1 cannot be used inside a calculation").arg(nodes[size_t(id)].value));
        return t;
    }
    void checkName(int id, const std::vector<Scope> &fresh) {
        for (const Scope &s : fresh) if (s.name == nodes[size_t(id)].value) error(id, QStringLiteral("'%1' is named twice here").arg(s.name));
        nodes[size_t(id)].op = Op::Declaration;
    }
    Type scoped(int self, const std::vector<Scope> &fresh, bool pure, int depth) {
        const size_t mark = scope.size();
        scope.insert(scope.end(), fresh.begin(), fresh.end());
        const Type b = body(self, 1, pure, depth + 1);
        scope.resize(mark);
        return b;
    }
    Type let(int id, bool pure, int depth) {
        const int g = nodes[size_t(id)].kids[0];
        nodes[size_t(g)].op = Op::Bindings;
        std::vector<Scope> fresh;
        for (int b : std::vector<int>(nodes[size_t(g)].kids)) {
            nodes[size_t(b)].op = Op::Binding;
            const int decl = nodes[size_t(b)].kids[0], value = nodes[size_t(b)].kids[1];
            checkName(decl, fresh);
            const Type v = expr(value, true, depth + 3);
            expect(value, v, Role::Value);
            fresh.push_back({nodes[size_t(decl)].value, decl, v});
        }
        return scoped(id, fresh, pure, depth);
    }
    Type lambda(int id, int depth) {
        const int g = nodes[size_t(id)].kids[0];
        nodes[size_t(g)].op = Op::Params;
        std::vector<Scope> fresh;
        for (int d : std::vector<int>(nodes[size_t(g)].kids)) {
            checkName(d, fresh);
            fresh.push_back({nodes[size_t(d)].value, d, Type{}});
        }
        const Type b = scoped(id, fresh, false, depth);
        Type t;
        t.kind = Kind::Closure;
        t.arity = int(fresh.size());
        t.callEffect = b.effect;
        t.result = std::make_shared<Type>(b);
        nodes[size_t(id)].num = b.effect == Effect::Effect;
        return t;
    }
    void play(int id, int depth) {
        const std::vector<int> kids = nodes[size_t(id)].kids;
        nodes[size_t(kids[0])].op = Op::Instrument;
        if (!c.sounds.contains(nodes[size_t(kids[0])].value)) c.sounds << nodes[size_t(kids[0])].value;
        QSet<QString> seen;
        for (size_t i = 1; i < kids.size(); ++i) {
            Node &k = nodes[size_t(kids[i])];
            k.op = Op::Control;
            if (seen.contains(k.value)) error(kids[i], QStringLiteral(":%1 is set twice on this play").arg(k.value));
            seen.insert(k.value);
            const int v = k.kids[0];
            expect(v, expr(v, true, depth + 2), Role::Number);
        }
    }
    void share(int id, int depth) {
        const int g = nodes[size_t(id)].kids[0];
        nodes[size_t(g)].op = Op::Bindings;
        for (int b : std::vector<int>(nodes[size_t(g)].kids)) {
            nodes[size_t(b)].op = Op::Binding;
            const int decl = nodes[size_t(b)].kids[0], value = nodes[size_t(b)].kids[1];
            const QString name = nodes[size_t(decl)].value;
            nodes[size_t(decl)].op = Op::Declaration;
            if (c.shares.contains(name)) error(decl, QStringLiteral("'%1' is shared twice").arg(name));
            const Type v = expr(value, true, depth + 3);
            expect(value, v, Role::Value);
            if (v.kind == Kind::Closure) error(value, QStringLiteral("A function cannot be shared, only numbers, tests and lists"));
            c.shares << name;
            given.insert(name, value);
        }
    }
};

// The face. Panels are cut one inside another, each a little narrower, and the numbers of a list are ridges right round.
struct Carver {
    const std::vector<Node> &nodes;
    std::vector<Box> &out;
    static double wide(const QString &s) { return std::ceil(double(s.size()) * face::letter) + 2 * face::pad; }

    int open(int node, Box::Style style, int parent, int depth) {
        Box b;
        b.node = node;
        b.style = style;
        b.parent = parent;
        b.depth = depth;
        out.push_back(b);
        return int(out.size()) - 1;
    }
    QSizeF atom(int id, double x, double y, int parent, int depth) {
        const int i = open(id, Box::Atom, parent, depth);
        Box &b = out[size_t(i)];
        b.text = nodes[size_t(id)].value;
        if (b.text.startsWith(u'(')) b.text = b.text.mid(1, b.text.size() - 2);         // an aim
        b.header = b.rect = QRectF(x, y, nodes[size_t(id)].tag == Tag::Hole ? 30 : wide(b.text), face::row);
        return b.rect.size();
    }
    bool numbers(int list) const {
        const Node &n = nodes[size_t(list)];
        return n.op == Op::List && !n.kids.empty() && std::all_of(n.kids.begin(), n.kids.end(), [&](int k) { return nodes[size_t(k)].tag == Tag::Number; });
    }
    // A label with its value: beside it when the value is one word, under it when it is a form.
    QSizeF row(int id, double x, double y, int parent, int depth) {
        const Node &n = nodes[size_t(id)];
        const int i = open(id, Box::Row, parent, depth);
        const bool binding = n.tag == Tag::Binding;
        const int value = n.kids[binding ? 1 : 0];
        const QString text = binding ? nodes[size_t(n.kids[0])].value : u':' + n.value;
        const double label = wide(text) - face::pad;
        double w, h;
        if (leafTag(nodes[size_t(value)].tag)) {
            w = label + node(value, x + label, y, i, depth + 1).width();
            h = face::row;
        } else {
            const QSizeF s = node(value, x + face::inset, y + face::row, i, depth + 1);
            w = std::max(label + face::pad, s.width() + 2 * face::inset);
            h = face::row + s.height() + face::lip;
            stretch(i, w - 2 * face::inset);
        }
        Box &b = out[size_t(i)];
        b.text = text;
        b.rect = QRectF(x, y, w, h);
        b.header = QRectF(x, y, w, face::row);
        return b.rect.size();
    }
    // Makes the boxes that stand right inside this one as wide as the room there is.
    void stretch(int box, double width) {
        for (size_t k = size_t(box) + 1; k < out.size(); ++k) {
            Box &b = out[k];
            if (b.parent != box || b.style == Box::Ridge || b.style == Box::Atom) continue;
            const double more = width - b.rect.width();
            if (more <= 0) continue;
            b.rect.setWidth(width);
            b.header.setWidth(b.header.width() + more);
            if (b.rect.height() > face::row + 0.5) stretch(int(k), width - 2 * face::inset);
        }
    }
    QSizeF node(int id, double x, double y, int parent, int depth) {
        const Node &n = nodes[size_t(id)];
        if (leafTag(n.tag)) return atom(id, x, y, parent, depth);
        if (n.tag == Tag::Control || n.tag == Tag::Binding) return row(id, x, y, parent, depth);
        if (n.tag == Tag::Bindings) {                              // no box of its own
            double w = 0, h = 0;
            for (int k : n.kids) { const QSizeF s = node(k, x, y + h, parent, depth); w = std::max(w, s.width()); h += s.height(); }
            return {w, h};
        }
        const int i = open(id, Box::Panel, parent, depth);
        const QString name = n.value;
        double head = wide(name) + (n.op == Op::Play ? 20 : 0);
        // Short forms are written along one row.
        size_t along = 0;
        if (n.op == Op::Lambda) along = 1;
        else if (n.op != Op::List && n.op != Op::Play && n.op != Op::Share && n.op != Op::Let) {
            double w = head;
            bool all = !n.kids.empty();
            for (int k : n.kids) { all &= leafTag(nodes[size_t(k)].tag); w += (nodes[size_t(k)].tag == Tag::Hole ? 30 : wide(nodes[size_t(k)].value)) - face::pad; }
            if (all && w <= 132) along = n.kids.size();
        }
        double beside = x + head - face::pad;
        for (size_t k = 0; k < along; ++k) {
            const int kid = n.kids[k];
            if (nodes[size_t(kid)].tag == Tag::Params) {
                for (int d : nodes[size_t(kid)].kids) beside += atom(d, beside, y, i, depth + 1).width() - face::pad;
            } else beside += atom(kid, beside, y, i, depth + 1).width() - face::pad;
        }
        head = std::max(head, beside - x + face::pad);
        double w = 0, h = 0;
        const bool ridged = numbers(id);
        if (ridged) {
            double lo = nodes[size_t(n.kids[0])].num, hi = lo;
            for (int k : n.kids) { lo = std::min(lo, nodes[size_t(k)].num); hi = std::max(hi, nodes[size_t(k)].num); }
            for (int k : n.kids) {
                const int r = open(k, Box::Ridge, i, depth + 1);
                Box &b = out[size_t(r)];
                b.text = nodes[size_t(k)].value;
                b.level = hi > lo ? 0.12 + 0.88 * (nodes[size_t(k)].num - lo) / (hi - lo) : 0.4;
                b.header = b.rect = QRectF(x + face::inset, y + face::row + h, wide(b.text), face::ridge);
                w = std::max(w, b.rect.width());
                h += face::ridge;
            }
        } else {
            for (size_t k = along; k < n.kids.size(); ++k) {
                const QSizeF s = node(n.kids[k], x + face::inset, y + face::row + h, i, depth + 1);
                w = std::max(w, s.width());
                h += s.height();
            }
        }
        const bool tall = h > 0;
        const double width = tall ? std::max(head, w + 2 * face::inset) : head;
        if (tall) stretch(i, width - 2 * face::inset);
        Box &b = out[size_t(i)];
        b.text = name;
        b.face = n.op == Op::Play;
        b.rect = QRectF(x, y, width, face::row + (tall ? h + face::lip : 0));
        b.header = QRectF(x, y, width, face::row);
        // How it counts, for the cells along its foot.
        const auto clock = [&](int k) { return nodes[size_t(k)].op == Op::Clock; };
        if ((n.op == Op::ZMod || n.op == Op::Mod) && clock(n.kids[0]) && nodes[size_t(n.kids[1])].tag == Tag::Number && nodes[size_t(n.kids[1])].num >= 1 && nodes[size_t(n.kids[1])].num <= 32) {
            b.cells = int(nodes[size_t(n.kids[1])].num);
            b.beat = n.op == Op::ZMod;
        } else if ((n.op == Op::Cycle || (n.op == Op::At && clock(n.kids[1]))) && numbers(n.kids[0])) {
            b.cells = int(nodes[size_t(n.kids[0])].kids.size());
            for (size_t k = size_t(i) + 1; k < out.size(); ++k) if (out[k].style == Box::Ridge && nodes[size_t(out[k].node)].parent == n.kids[0]) out[k].stepped = true;
        } else if (n.op == Op::At && numbers(n.kids[0])) {       // read by something worked out
            for (size_t k = size_t(i) + 1; k < out.size(); ++k) if (out[k].style == Box::Ridge && nodes[size_t(out[k].node)].parent == n.kids[0]) out[k].reads = n.kids[1];
        }
        return b.rect.size();
    }
};

void layOut(Carved &c) {
    Carver carver{c.nodes, c.boxes};
    double y = face::margin, w = 64 - 2 * face::margin;
    std::vector<int> tops;
    if (c.readable())
        for (int k : c.nodes[0].kids) {
            tops.push_back(int(c.boxes.size()));
            const QSizeF s = carver.node(k, face::margin, y, -1, 0);
            w = std::max(w, s.width());
            y += s.height() + 2;
        }
    if (tops.empty()) y += face::row;                           // an empty one, or one that cannot be read, is a blank block
    for (int t : tops) {
        Box &b = c.boxes[size_t(t)];
        if (b.style == Box::Atom) continue;
        const double more = w - b.rect.width();
        if (more > 0) { b.rect.setWidth(w); b.header.setWidth(b.header.width() + more); if (b.rect.height() > face::row + 0.5) carver.stretch(t, w - 2 * face::inset); }
    }
    c.width = w + 2 * face::margin;
    c.height = y - 2 + face::margin + (tops.empty() ? 2 : 0);
    for (Box &b : c.boxes) {
        b.rect.translate(-c.width / 2, 0);
        b.header.translate(-c.width / 2, 0);
        if (b.style == Box::Ridge) {
            const double out = face::out * b.level;
            b.header = b.rect = QRectF(-c.width / 2 - out, b.rect.top(), c.width + 2 * out, face::ridge);
            c.overhang = std::max(c.overhang, out);
        }
    }
}

quint64 mix(quint64 x) {
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}
double randomUnit(int seed, int node, qint64 tick, quint32 invocation) {
    const quint64 x = mix(mix(quint64(seed) * 0x9e3779b97f4a7c15ull ^ quint64(node)) ^ mix(quint64(tick) + 0x632be59bd9b4e019ull) ^ quint64(invocation) * 0xd1b54a32d192ed03ull);
    return double(x >> 11) / 9007199254740992.0;
}
double euclidMod(double a, double m) {
    const double r = std::fmod(a, m);
    return r < 0 ? r + m : r + 0.0;
}

struct Closure;
struct ListV;
struct Value {
    Kind kind = Kind::Unit;
    union { double num; bool flag; const ListV *list; const Closure *fn; };
    Value() : num(0) {}
    static Value number(double v) { Value r; r.kind = Kind::Number; r.num = v; return r; }
    static Value boolean(bool v) { Value r; r.kind = Kind::Bool; r.flag = v; return r; }
};
struct Env { int decl; Value value; const Env *next; };
struct ListV { quint32 size; const Value *items; };
struct Closure { int node; const Env *env; bool effectful; };
struct EvalError { int node; QString message; };

QString describe(const Value &v) {
    switch (v.kind) {
    case Kind::Number: return formatNumber(v.num);
    case Kind::Bool: return v.flag ? QStringLiteral("true") : QStringLiteral("false");
    case Kind::Closure: return QStringLiteral("a function");
    case Kind::List: {
        QStringList s;
        for (quint32 i = 0; i < std::min<quint32>(v.list->size, 8); ++i) s << (v.list->items[i].kind == Kind::List ? QStringLiteral("[…]") : describe(v.list->items[i]));
        if (v.list->size > 8) s << QStringLiteral("…");
        return u'[' + s.join(u' ') + u']';
    }
    default: return QStringLiteral("done");
    }
}

std::optional<Aim> aimOf(const std::vector<Node> &nodes, int node, const QList<Given> *names) {
    const Node &n = nodes[size_t(node)];
    Aim a;
    a.ring = int(n.num);
    a.name = n.name;
    if (a.ring) return a;
    if (n.ref >= 0) {                                   // which of the places that have this name it is, counted through the code
        for (int i = 0; i < n.ref; ++i) {
            const Node &d = nodes[size_t(i)];
            a.nth += d.tag == Tag::Declaration && d.value == n.name && nodes[size_t(d.parent)].tag == Tag::Binding;
        }
        return a;
    }
    if (names) for (auto it = names->crbegin(); it != names->crend(); ++it) if (it->name == n.name) { a.from = it->from; return a; }
    return {};
}

struct Machine {
    std::unique_ptr<std::byte[]> arena{new std::byte[limits::arenaBytes]};
    size_t used = 0;
    const std::vector<Node> *nodes = nullptr;
    const World *w = nullptr;
    Outcome *out = nullptr;
    bool notes = true;
    int visits = 0, frames = 0, pure = 0, watch = -1;
    std::vector<std::pair<int, quint32>> randCounts;

    [[noreturn]] static void fail(int n, const QString &m) { throw EvalError{n, m}; }
    const Node &at(int n) const { return (*nodes)[size_t(n)]; }
    int kid(int n, int i) const { return at(n).kids[size_t(i)]; }
    void charge(int n, int k = 1) {
        visits += k;
        if (visits > limits::visits) fail(n, QStringLiteral("Too much work for one tick"));
    }
    template <class T> T *alloc(int n, size_t count) {
        const size_t from = (used + alignof(T) - 1) & ~(alignof(T) - 1), bytes = sizeof(T) * count;
        if (bytes > size_t(limits::arenaBytes) || from + bytes > size_t(limits::arenaBytes)) fail(n, QStringLiteral("Too much to hold for one tick"));
        used = from + bytes;
        T *t = reinterpret_cast<T *>(arena.get() + from);
        for (size_t i = 0; i < count; ++i) new (t + i) T{};
        return t;
    }
    double number(int n, const Env *e) {
        const Value v = eval(n, e);
        if (v.kind != Kind::Number) fail(n, QStringLiteral("A number belongs here, but this gives %1").arg(kindName(v.kind)));
        return v.num;
    }
    double integer(int n, const Env *e) {
        const double v = number(n, e);
        if (!isIntegral(v)) fail(n, QStringLiteral("A whole number belongs here, but this gives %1").arg(formatNumber(v)));
        return v;
    }
    bool boolean(int n, const Env *e) {
        const Value v = eval(n, e);
        if (v.kind != Kind::Bool) fail(n, QStringLiteral("A true or false test belongs here, but this gives %1").arg(kindName(v.kind)));
        return v.flag;
    }
    const ListV *list(int n, const Env *e) {
        const Value v = eval(n, e);
        if (v.kind != Kind::List) fail(n, QStringLiteral("A list belongs here, but this gives %1").arg(kindName(v.kind)));
        return v.list;
    }
    Value value(int n, const Env *e) {
        const Value v = eval(n, e);
        if (v.kind == Kind::Unit) fail(n, QStringLiteral("A value belongs here, but this gives nothing"));
        return v;
    }
    static double finite(int n, double v) {
        if (!std::isfinite(v)) fail(n, QStringLiteral("The result is not a number that can be used"));
        return v;
    }
    struct Pure {
        Machine &m;
        explicit Pure(Machine &x) : m(x) { ++m.pure; }
        ~Pure() { --m.pure; }
    };
    Value body(int n, int from, const Env *e) {
        Value v;
        for (int i = from; i < int(at(n).kids.size()); ++i) v = eval(kid(n, i), e);
        return v;
    }
    const Env *bind(int n, int decl, Value v, const Env *next) {
        Env *f = alloc<Env>(n, 1);
        *f = Env{decl, v, next};
        return f;
    }
    Value call(int from, const Closure *c, const Value *args, int count) {
        const int params = kid(c->node, 0);
        if (int(at(params).kids.size()) != count) fail(from, QStringLiteral("This function takes %1 input(s), and is given %2").arg(at(params).kids.size()).arg(count));
        if (pure && c->effectful) fail(from, QStringLiteral("This function plays or hands on, so it cannot be called inside a calculation"));
        if (frames >= limits::frames) fail(from, QStringLiteral("Functions are nested more than %1 calls deep").arg(limits::frames));
        const Env *e = c->env;
        for (int i = 0; i < count; ++i) e = bind(from, kid(params, i), args[i], e);
        ++frames;
        const Value v = body(c->node, 1, e);
        --frames;
        return v;
    }
    Value item(int n, const ListV *xs, double index) {
        if (!xs->size) fail(n, QStringLiteral("The list is empty"));
        return xs->items[size_t(euclidMod(index, xs->size))];
    }
    Value makeList(int n, const Value *items, quint32 size) {
        ListV *l = alloc<ListV>(n, 1);
        *l = ListV{size, items};
        Value v;
        v.kind = Kind::List;
        v.list = l;
        return v;
    }
    Value surface(int n, const Shared &s) {
        if (s.kind == Kind::Number) return Value::number(s.num);
        if (s.kind == Kind::Bool) return Value::boolean(s.num != 0);
        charge(n, int(s.items.size()) + 1);
        Value *items = alloc<Value>(n, s.items.size());
        for (size_t i = 0; i < s.items.size(); ++i) items[i] = surface(n, s.items[i]);
        return makeList(n, items, quint32(s.items.size()));
    }
    Shared bury(int n, const Value &v) {
        if (v.kind == Kind::Number) return {Kind::Number, v.num, {}};
        if (v.kind == Kind::Bool) return {Kind::Bool, v.flag ? 1.0 : 0.0, {}};
        if (v.kind != Kind::List) fail(n, QStringLiteral("Only numbers, tests and lists can be shared"));
        charge(n, int(v.list->size) + 1);
        Shared s{Kind::List, 0, {}};
        for (quint32 i = 0; i < v.list->size; ++i) s.items.push_back(bury(n, v.list->items[i]));
        return s;
    }
    Value eval(int n, const Env *e) {
        charge(n);
        const Value v = step(n, e);
        if (n == watch) out->watched = describe(v);
        return v;
    }
    Aim aim(int n) {
        const std::optional<Aim> a = aimOf(*nodes, n, w->names);
        if (!a) fail(n, QStringLiteral("Nothing below shares '%1'").arg(at(n).name));
        return *a;
    }
    double ago(int n) {                                 // ticks since what it hears: any of them, or the one that is numbered
        const Node &nd = at(n);
        double least = 1e6;
        if (nd.kids.empty()) { for (double a : w->ago) least = std::min(least, a); return least; }
        const size_t which = size_t(at(nd.kids[0]).num) - 1;
        return which < w->ago.size() ? w->ago[which] : 1e6;
    }
    Value step(int n, const Env *e) {
        const Node &nd = at(n);
        const int count = int(nd.kids.size());
        switch (nd.op) {
        case Op::Number: return Value::number(nd.num);
        case Op::Boolean: return Value::boolean(nd.num != 0);
        case Op::Clock: return Value::number(double(w->tick));
        case Op::Beat: return Value::number(w->beat);
        case Op::Time: return Value::number(w->time);
        case Op::Bpm: return Value::number(w->bpm);
        case Op::Tpb: return Value::number(w->tpb);
        case Op::Local:
            for (const Env *f = e; f; f = f->next) if (f->decl == nd.ref) return f->value;
            fail(n, QStringLiteral("This name has no value here"));
        case Op::Ground: {
            for (auto it = out->shares.crbegin(); it != out->shares.crend(); ++it) if (it->name == nd.value) return surface(n, it->value);
            if (w->names) for (auto it = w->names->crbegin(); it != w->names->crend(); ++it) if (it->name == nd.value) return surface(n, it->value);
            fail(n, QStringLiteral("Nothing below shares '%1'").arg(nd.value));
        }
        case Op::Share: {
            Pure g(*this);
            for (int b : at(kid(n, 0)).kids) {
                const Shared s = bury(kid(b, 1), eval(kid(b, 1), e));
                out->shares << Given{at(kid(b, 0)).value, s};
            }
            return {};
        }
        case Op::Below: return Value::boolean(w->below);
        case Op::Heard: { const double a = ago(n); return Value::boolean(a >= 0.5 && a < 1.5); }
        case Op::Since: return Value::number(ago(n));
        case Op::Lift: case Op::Reach: case Op::Shine: case Op::Lean: {
            if (pure) fail(n, QStringLiteral("%1 cannot be used inside a calculation").arg(nd.value));
            double v;
            { Pure g(*this); v = finite(n, number(kid(n, 0), e)); }
            if (nd.op == Op::Lift) out->lift += std::clamp(v, -96.0, 96.0);
            else if (nd.op == Op::Reach) out->reach *= std::clamp(v, 0.0, 1.0);
            else if (nd.op == Op::Shine) out->shine = std::clamp(v, 0.0, 1.0);
            else out->lean += std::clamp(v, -1.0, 1.0);
            return {};
        }
        case Op::Rotate: case Op::Swap: case Op::Trade: case Op::Handover: case Op::Wake: case Op::Park: {
            if (pure) fail(n, QStringLiteral("%1 cannot be used inside a calculation").arg(nd.value));
            if (!notes) return {};
            Edit r;
            r.op = nd.op;
            r.node = n;
            r.a.ring = Aim::kAll;
            if (count) r.a = aim(kid(n, 0));
            if (nd.op == Op::Swap || nd.op == Op::Trade || nd.op == Op::Handover) r.b = aim(kid(n, 1));
            Pure g(*this);
            if (nd.op == Op::Rotate) r.by = integer(kid(n, 1), e);
            if (nd.op == Op::Handover) {
                const double v = integer(kid(n, 2), e);
                if (v < 1 || v > limits::ahead) fail(kid(n, 2), QStringLiteral("A handover needs from 1 to %1 ticks, and is given %2").arg(limits::ahead).arg(formatNumber(v)));
                r.ahead = int(v);
            }
            if (out->edits.size() >= size_t(limits::edits)) fail(n, QStringLiteral("More than %1 changes in one tick").arg(limits::edits));
            out->edits.push_back(std::move(r));
            return {};
        }
        case Op::Run: case Op::Do: {
            const Value v = body(n, 0, e);
            return nd.op == Op::Run ? Value() : v;
        }
        case Op::When: {
            bool t;
            { Pure g(*this); t = boolean(kid(n, 0), e); }
            if (t) body(n, 1, e);
            return {};
        }
        case Op::If: {
            bool t;
            { Pure g(*this); t = boolean(kid(n, 0), e); }
            return eval(kid(n, t ? 1 : 2), e);
        }
        case Op::Let: {
            const Env *inner = e;
            {
                Pure guard(*this);
                for (int b : at(kid(n, 0)).kids) inner = bind(b, kid(b, 0), value(kid(b, 1), e), inner);
            }
            return body(n, 1, inner);
        }
        case Op::Lambda: {
            Closure *c = alloc<Closure>(n, 1);
            *c = Closure{n, e, nd.num != 0};
            Value v;
            v.kind = Kind::Closure;
            v.fn = c;
            return v;
        }
        case Op::Call: {
            const Value f = eval(kid(n, 0), e);
            if (f.kind != Kind::Closure) fail(kid(n, 0), QStringLiteral("A function belongs here, but this gives %1").arg(kindName(f.kind)));
            Value *args = alloc<Value>(n, size_t(count));
            {
                Pure g(*this);
                for (int i = 1; i < count; ++i) args[i - 1] = value(kid(n, i), e);
            }
            return call(n, f.fn, args, count - 1);
        }
        case Op::Add: case Op::Mul: {
            double r = nd.op == Op::Add ? 0 : 1;
            for (int i = 0; i < count; ++i) {
                const double v = number(kid(n, i), e);
                r = nd.op == Op::Add ? r + v : r * v;
            }
            return Value::number(finite(n, r));
        }
        case Op::Sub: { const double a = number(kid(n, 0), e), b = number(kid(n, 1), e); return Value::number(finite(n, a - b)); }
        case Op::Div: {
            const double a = number(kid(n, 0), e), b = number(kid(n, 1), e);
            if (b == 0) fail(n, QStringLiteral("Division by zero"));
            return Value::number(finite(n, a / b));
        }
        case Op::Pow: {
            const double a = number(kid(n, 0), e), b = number(kid(n, 1), e);
            return Value::number(b == 0 ? 1.0 : finite(n, std::pow(a, b)));
        }
        case Op::Mod: case Op::ZMod: {
            const double a = integer(kid(n, 0), e), m = integer(kid(n, 1), e);
            if (m <= 0) fail(kid(n, 1), QStringLiteral("This must be above 0"));
            const double r = euclidMod(a, m);
            return nd.op == Op::Mod ? Value::number(r) : Value::boolean(r == 0);
        }
        case Op::Eq: { const double a = number(kid(n, 0), e), b = number(kid(n, 1), e); return Value::boolean(a == b); }
        case Op::Lt: { const double a = number(kid(n, 0), e), b = number(kid(n, 1), e); return Value::boolean(a < b); }
        case Op::Gt: { const double a = number(kid(n, 0), e), b = number(kid(n, 1), e); return Value::boolean(a > b); }
        case Op::And: return Value::boolean(boolean(kid(n, 0), e) && boolean(kid(n, 1), e));
        case Op::Or: return Value::boolean(boolean(kid(n, 0), e) || boolean(kid(n, 1), e));
        case Op::Not: return Value::boolean(!boolean(kid(n, 0), e));
        case Op::List: {
            charge(n);
            Value *items = alloc<Value>(n, size_t(count));
            for (int i = 0; i < count; ++i) items[i] = value(kid(n, i), e);
            return makeList(n, items, quint32(count));
        }
        case Op::Len: return Value::number(list(kid(n, 0), e)->size);
        case Op::At: { const ListV *xs = list(kid(n, 0), e); return item(n, xs, integer(kid(n, 1), e)); }
        case Op::Cycle: return item(n, list(kid(n, 0), e), double(w->tick));
        case Op::Map: {
            Pure g(*this);
            const Value f = eval(kid(n, 0), e);
            if (f.kind != Kind::Closure) fail(kid(n, 0), QStringLiteral("A function belongs here, but this gives %1").arg(kindName(f.kind)));
            const ListV *xs = list(kid(n, 1), e);
            Value *items = alloc<Value>(n, xs->size);
            for (quint32 i = 0; i < xs->size; ++i) {
                charge(n);
                items[i] = call(n, f.fn, xs->items + i, 1);
                if (items[i].kind == Kind::Unit) fail(kid(n, 0), QStringLiteral("map needs a function that gives a value"));
            }
            return makeList(n, items, xs->size);
        }
        case Op::Rand: {
            const double lo = number(kid(n, 0), e), hi = number(kid(n, 1), e);
            if (lo > hi) fail(n, QStringLiteral("The lower bound is above the upper one"));
            finite(n, hi - lo);
            quint32 k = 0;
            auto it = std::find_if(randCounts.begin(), randCounts.end(), [&](const auto &c) { return c.first == n; });
            if (it == randCounts.end()) randCounts.emplace_back(n, 1);
            else k = it->second++;
            if (lo == hi) return Value::number(lo);
            const double r = lo + (hi - lo) * randomUnit(w->seed, n, w->tick, k);
            return Value::number(r >= hi ? std::nextafter(hi, lo) : r);
        }
        case Op::Play: {
            if (pure) fail(n, QStringLiteral("play cannot be used inside a calculation"));
            if (!notes) return {};
            Sounding s{n, at(kid(n, 0)).value, {}};
            {
                Pure g(*this);
                for (int i = 1; i < count; ++i) {
                    const int c = kid(n, i);
                    charge(c);
                    s.controls.emplace_back(at(c).value, finite(c, number(kid(c, 0), e)));
                    if (c == watch) out->watched = formatNumber(s.controls.back().second);
                }
            }
            if (out->plays.size() >= size_t(limits::notes)) fail(n, QStringLiteral("More than %1 notes in one tick").arg(limits::notes));
            out->plays.push_back(std::move(s));
            return {};
        }
        default: fail(n, QStringLiteral("This cannot be worked out"));
        }
    }
};

QString flat(const std::vector<Node> &nodes, int id) {
    const Node &n = nodes[size_t(id)];
    QStringList kids;
    for (int k : n.kids) kids << flat(nodes, k);
    const QString body = kids.join(u' ');
    switch (n.tag) {
    case Tag::Form: return u'(' + n.value + (kids.isEmpty() ? QString() : u' ' + body) + u')';
    case Tag::Bindings: case Tag::Params: case Tag::Binding: return u'(' + body + u')';
    case Tag::Control: return u':' + n.value + u' ' + body;
    default: return n.value;
    }
}

void setOut(const std::vector<Node> &nodes, int id, int indent, QString *out) {
    const Node &n = nodes[size_t(id)];
    const QString one = flat(nodes, id);
    const bool does = n.op == Op::When || n.op == Op::If || n.op == Op::Play || n.op == Op::Let;      // a sum may run on further along the line than what is done
    if (leafTag(n.tag) || one.size() + indent <= (does ? 44 : 52)) { *out += one; return; }
    const QString pad(indent + 2, u' ');
    if (n.tag == Tag::Control) {
        *out += u':' + n.value + u' ';
        setOut(nodes, n.kids[0], indent + int(n.value.size()) + 2, out);
        return;
    }
    if (n.tag == Tag::Binding) {
        *out += u'(' + nodes[size_t(n.kids[0])].value + u' ';
        setOut(nodes, n.kids[1], indent + int(nodes[size_t(n.kids[0])].value.size()) + 2, out);
        *out += u')';
        return;
    }
    if (n.tag == Tag::Bindings || n.tag == Tag::Params) {
        *out += u'(';
        for (size_t i = 0; i < n.kids.size(); ++i) {
            if (i) *out += u'\n' + QString(indent + 1, u' ');
            setOut(nodes, n.kids[i], indent + 1, out);
        }
        *out += u')';
        return;
    }
    *out += u'(' + n.value;
    size_t i = 0;
    if (n.op == Op::List && std::all_of(n.kids.begin(), n.kids.end(), [&](int k) { return leafTag(nodes[size_t(k)].tag); })) {       // a row of numbers fills its lines
        int along = indent + int(n.value.size()) + 1;
        for (int k : n.kids) {
            const QString &item = nodes[size_t(k)].value;
            if (along + item.size() + 1 > 52 && along > indent + 7) { *out += u'\n' + QString(indent + 6, u' '); along = indent + 6; }
            else { *out += u' '; ++along; }
            *out += item;
            along += int(item.size());
        }
        *out += u')';
        return;
    }
    // What a form is about stays on its first line: a test, the names, an instrument.
    if (!n.kids.empty() && (n.op == Op::When || n.op == Op::If || n.op == Op::Play || n.op == Op::Let || n.op == Op::Lambda || n.op == Op::Share || leafTag(nodes[size_t(n.kids[0])].tag))) {
        *out += u' ';
        setOut(nodes, n.kids[0], indent + int(n.value.size()) + 2, out);
        i = 1;
    }
    for (; i < n.kids.size(); ++i) {
        *out += u'\n' + pad;
        setOut(nodes, n.kids[i], indent + 2, out);
    }
    *out += u')';
}

}

QString formatNumber(double v) { return QString::number(v, 'g', 6); }
bool isIntegerLexeme(const QString &l) { return !l.contains(u'.') && !l.contains(u'e') && !l.contains(u'E'); }

QString categoryOf(const Node &n) {
    const OpInfo *o = n.tag == Tag::Form ? findOperator(n.value) : nullptr;
    return o ? QString::fromLatin1(o->category) : QString();
}

static std::shared_ptr<Carved> make(const QString &code) {
    auto c = std::make_shared<Carved>();
    c->code = code;
    Node run;
    run.tag = Tag::Form;
    run.op = Op::Run;
    run.value = QStringLiteral("run");
    run.to = int(code.size());
    c->nodes.push_back(run);
    try {
        if (code.size() > limits::code) throw Fail{QStringLiteral("Too much for one totem"), limits::code};
        Parser p{code, c->nodes, 0, {}};
        std::vector<int> tops;
        for (p.skip(); p.pos < code.size(); p.skip()) tops.push_back(p.expr(1, Role::Body, true));
        // What Totems writes out is wrapped in a run. Here the stack is the run, so the wrapping comes off.
        if (tops.size() == 1 && c->nodes[size_t(tops[0])].op == Op::Run && c->nodes[size_t(tops[0])].tag == Tag::Form) tops = c->nodes[size_t(tops[0])].kids;
        for (int t : tops) {
            if (c->nodes[size_t(t)].tag == Tag::Form && c->nodes[size_t(t)].op == Op::Run) throw Fail{QStringLiteral("run cannot be inside anything"), c->nodes[size_t(t)].from};
            c->nodes[size_t(t)].parent = 0;
        }
        c->nodes[0].kids = tops;
        Checker check{*c, c->nodes, {}, false, {}, {}};
        check.body(0, 0, false, 1);
        c->error = check.firstHole;
        c->below = check.usesBelow;
        c->alone = !c->listens && !check.usesBelow && c->wants.isEmpty();
    } catch (const Fail &f) {
        c->error = f.message;
        c->errorAt = f.at;
        c->sounds.clear();
        c->shares.clear();
        c->wants.clear();
        c->bends = c->listens = c->rewrites = c->rings = false;
        c->ears = c->holes = 0;
        c->alone = false;
    }
    layOut(*c);
    return c;
}

CarvedPtr carveOnce(const QString &code) { return make(code); }

CarvedPtr carve(const QString &code) {
    static QMutex lock;
    static QHash<QString, CarvedPtr> kept;
    {
        const QMutexLocker l(&lock);
        if (const auto it = kept.constFind(code); it != kept.cend()) return *it;
    }
    const CarvedPtr made = make(code);
    const QMutexLocker l(&lock);
    if (kept.size() > 2048) kept.clear();               // a long scrub passes through many numbers
    kept.insert(code, made);
    return made;
}

Outcome reckon(const Carved &c, const World &w, Ask ask, int watch) {
    Outcome out;
    if (!c.ok()) { out.ok = false; out.error = c.error; return out; }
    static thread_local Machine m;
    m.used = 0;
    m.nodes = &c.nodes;
    m.w = &w;
    m.out = &out;
    m.notes = ask == Ask::Notes;
    m.visits = m.frames = m.pure = 0;
    m.watch = watch;
    m.randCounts.clear();
    try {
        m.eval(0, nullptr);
    } catch (const EvalError &e) {
        out = Outcome{};
        out.ok = false;
        out.error = e.message;
        out.errorNode = e.node;
    }
    out.visits = m.visits;
    return out;
}

Tally knocks(const Carved &c, int seed, double ticks, bool back) {
    Tally t;
    if (!c.ok() || !c.alone || c.sounds.isEmpty()) return t;
    t.on = true;
    const qint64 k = std::clamp(qint64(back ? std::ceil(ticks - 1e-7) : std::floor(ticks + 1e-7)), -limits::counted, limits::counted);
    const QMutexLocker l(&c.lock);
    auto &[fore, aft] = c.played[seed];                 // fore[i]: notes' ticks from 0 to i. aft[j]: from -1 down to -(j + 1)
    const auto grow = [&](std::vector<quint32> &v, qint64 to, bool down) {
        while (qint64(v.size()) <= to) {
            World w;
            w.tick = down ? -qint64(v.size()) - 1 : qint64(v.size());
            w.beat = double(w.tick) / 4;
            w.seed = seed;
            const Outcome o = reckon(c, w, Ask::Notes);
            v.push_back((v.empty() ? 0 : v.back()) + (o.plays.empty() ? 0 : 1));
        }
    };
    const auto from0 = [&](qint64 to) -> qint64 { if (to < 0) return 0; grow(fore, to, false); return fore[size_t(to)]; };       // in 0..to
    const auto below0 = [&](qint64 to) -> qint64 { if (to > -1) return 0; grow(aft, -to - 1, true); return aft[size_t(-to - 1)]; };   // in to..-1
    if (!back) {
        t.at = double(k >= 0 ? from0(k) : -(below0(k + 1))) - 1;
        if (k >= 0 && fore[size_t(k)] > 0) {            // the last tick with a note, at or before this one
            const auto first = std::lower_bound(fore.begin(), fore.begin() + k + 1, fore[size_t(k)]);
            t.since = std::max(0.0, ticks - double(first - fore.begin()));
        }
    } else {
        t.at = 1 - double(k <= 0 ? below0(k) + from0(0) : -(from0(k - 1) - from0(0)));
        if (k <= 0) {
            if (k < 0 && aft[size_t(-k - 1)] > 0) {
                const auto first = std::lower_bound(aft.begin(), aft.begin() + (-k), aft[size_t(-k - 1)]);
                t.since = std::max(0.0, -double(first - aft.begin()) - 1 - ticks);
            } else if (from0(0) > 0) t.since = std::max(0.0, -ticks);
        }
    }
    return t;
}

QString pretty(const QString &code) {
    const CarvedPtr c = carve(code);
    if (!c->readable()) return code;
    QString out;
    for (int k : c->nodes[0].kids) {
        if (!out.isEmpty()) out += u'\n';
        setOut(c->nodes, k, 0, &out);
    }
    return out;
}

QString withNumber(const Carved &c, int node, const QString &written) {
    if (node < 0 || node >= int(c.nodes.size()) || c.nodes[size_t(node)].tag != Tag::Number) return c.code;
    const Node &n = c.nodes[size_t(node)];
    return c.code.left(n.from) + written + c.code.mid(n.to);
}
QString withNumber(const Carved &c, int node, double value) { return withNumber(c, node, formatNumber(value)); }

std::optional<Aim> aimOf(const Carved &c, int node, const QList<Given> *names) { return aimOf(c.nodes, node, names); }

int placeOf(const Carved &c, const QString &name, int nth) {
    for (const Node &n : c.nodes)
        if (n.tag == Tag::Declaration && n.value == name && n.parent >= 0 && c.nodes[size_t(n.parent)].tag == Tag::Binding && nth-- == 0) return c.nodes[size_t(n.parent)].kids[1];
    return -1;
}

static bool under(const Carved &c, int n, int top) {
    for (; n >= 0; n = c.nodes[size_t(n)].parent) if (n == top) return true;
    return false;
}

bool loose(const Carved &c, int node) {
    for (int i = 0; i < int(c.nodes.size()); ++i) {
        const Node &n = c.nodes[size_t(i)];
        if ((n.op == Op::Ground || (n.op == Op::Local && !under(c, n.ref, node))) && under(c, i, node)) return false;
    }
    return true;
}

QString textOf(const Carved &c, int node) { const Node &n = c.nodes[size_t(node)]; return c.code.mid(n.from, n.to - n.from); }
QString spliced(const Carved &c, int node, const QString &text) { const Node &n = c.nodes[size_t(node)]; return c.code.left(n.from) + text + c.code.mid(n.to); }

QString rotated(const Carved &c, int list, double by) {
    const std::vector<int> &kids = c.nodes[size_t(list)].kids;
    if (kids.empty()) return c.code;
    const size_t k = size_t(euclidMod(by, double(kids.size())));
    QString out = c.code;                                       // from the last to the first, so that the places before stay where they are
    for (size_t i = kids.size(); i-- > 0;) {
        const Node &to = c.nodes[size_t(kids[i])];
        out.replace(to.from, to.to - to.from, textOf(c, kids[(i + k) % kids.size()]));
    }
    return out;
}

int nodeAt(const Carved &c, QPointF p) {
    int found = -1;
    for (const Box &b : c.boxes) if (b.rect.contains(p)) found = b.node;        // later boxes are inside earlier ones
    return found;
}

}
