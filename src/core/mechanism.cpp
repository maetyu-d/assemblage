#include "core/mechanism.h"
#include <algorithm>
#include <cmath>
#include <QSet>
#include <functional>

namespace turnings {

static constexpr double kEps = 1e-9;

static double frac(double x) { return x - std::floor(x); }

// The kth throw of a run: from 0 up to 1, always the same for the same k, seed and salt.
static double toss(qint64 k, int seed, quint64 salt) {
    quint64 x = quint64(k) * 0x9e3779b97f4a7c15ull ^ quint64(seed) * 0xd1b54a32d192ed03ull ^ salt * 0x94d049bb133111ebull;
    for (int i = 0; i < 2; ++i) {
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
        x ^= x >> 31;
    }
    return double(x >> 11) / 9007199254740992.0;
}

static qint64 wrap(qint64 k, qint64 round) { return round <= 0 ? k : ((k % round) + round) % round; }

static quint64 spell(const QString &s) {                       // so that two sounds on one chance cam are thrown for apart
    quint64 h = 0xcbf29ce484222325ull;
    for (QChar c : s) h = (h ^ c.unicode()) * 0x100000001b3ull;
    return h;
}

Flow grounded(Flow f) {
    f.shut = !f.open();
    f.ground = {f.turns, f.lift, f.reach, f.shine, f.glide, f.lean, f.back, f.knock, f.beat, f.nudges, f.odds, f.bars, f.dice, f.waiting, f.begun, f.names, f.teller};
    f.storey = 1;
    f.from = 1;
    f.to = 1000;
    return f;
}

static Knock knockOf(const Part &d, const Flow &in) {
    Knock k;
    k.on = true;
    k.by = d.id;
    k.back = in.back;
    k.pos = in.turns;
    k.at = d.before;
    if (d.asleep) return k;
    const int n = int(d.pegs.size());
    if (in.dice) {                                  // each throw knocks, wherever it lands
        if (std::all_of(d.pegs.cbegin(), d.pegs.cend(), [](quint8 g) { return !g; })) return k;
        k.at += in.beat.at;
        k.since = in.beat.since;
        k.pos = in.beat.pos;
        k.held = in.beat.held;
        return k;
    }
    for (int i = 0; i < n; ++i) {
        if (!d.pegs[i]) continue;
        // Whole times that this peg has come to the wire, as strike() below has it, the start itself not counted.
        const double u = in.turns - double(i) / n, m = in.back ? std::ceil(u - kEps) : std::floor(u + kEps);
        k.at += in.back ? m : m + (i > 0);
        k.since = std::min(k.since, std::max(0.0, std::fabs(u - m)));
    }
    if (k.since > 1) return k;                      // no pegs, no knocks
    if (!d.pegs[0]) k.at += in.back ? 1 : -1;       // one that is at the wire from the start has knocked already
    k.held = k.since > 1e-7 || (in.beat.on && in.beat.held);
    if (in.beat.on) { k.pos = in.beat.pos; k.since += in.beat.since; }          // itself knocked round: at the same instant
    return k;
}

qint64 tickOf(const Part &p, const Flow &in) { return qint64(std::floor(in.turns * p.a + 1e-7)); }

totem::World worldOf(const Part &p, const Flow &in, qint64 tick, bool below) {
    totem::World w;
    w.tick = tick;
    w.tpb = p.a / 4.0;
    w.beat = in.turns * 4;
    w.bpm = in.bpm;
    w.time = in.now * 240.0 / std::max(1, in.bpm);
    w.seed = p.seed;
    w.names = &in.names;
    w.below = below;
    // What it hears is told in ticks of the floor, and only what sounded before this moment counts.
    for (PartId id : p.hears) {
        double ago = 1e6;
        if (in.ears)
            if (const auto it = in.ears->constFind(id); it != in.ears->cend() && in.now - *it >= kSame) ago = std::max(1.0, std::round((in.now - *it) * p.a));
        w.ago.push_back(ago);
    }
    return w;
}

// What a totem's notes do to a striker above it. They can be counted only when they hang on nothing but its own clock.
static void knockOfTotem(const Part &p, const totem::Carved &c, const Flow &in, Flow *out) {
    if (c.sounds.isEmpty()) return;
    out->teller = in.dice || !c.alone ? p.id : 0;
    if (out->teller) return;
    Knock k;
    k.on = true;
    k.by = p.id;
    k.back = in.back;
    k.pos = in.turns;
    k.at = p.before;
    if (p.asleep) { out->knock = k; return; }
    const totem::Tally t = totem::knocks(c, p.seed, in.turns * p.a, in.back);
    k.at += t.at;
    k.since = t.since / p.a;
    k.held = k.since > 1e-7 || (in.beat.on && in.beat.held);
    if (in.beat.on) { k.pos = in.beat.pos; k.since += in.beat.since; }
    out->knock = k;
}

Flow through(const Part &p, const Flow &in) {
    Flow out = in;
    const double t = in.turns;
    if (p.kind == Kind::Drum) { out.knock = knockOf(p, in); out.teller = 0; }
    else if (p.kind == Kind::Totem) {
        const totem::CarvedPtr c = totem::carve(p.code);
        if (c->ok()) {
            if (c->bends || !c->shares.isEmpty()) {             // what it hands on, as a cam would, and the names it gives
                totem::Outcome o = totem::reckon(*c, worldOf(p, in, tickOf(p, in), !in.teller && in.knock.on && !in.knock.held), totem::Ask::Bends);
                for (totem::Given &g : o.shares) g.from = p.id;
                if (o.ok) out.names += o.shares;
                if (o.ok && !p.asleep) {
                    out.lift += o.lift;
                    out.reach *= o.reach;
                    if (o.shine) out.shine = *o.shine;
                    out.lean += o.lean;
                }
            }
            knockOfTotem(p, *c, in, &out);
        }
    }
    else if (p.kind == Kind::Cam) {
        const int v = p.steps.value(frontStep(p, in));
        switch (p.cam) {
        case CamKind::Lift: out.lift += v * 12.0 / p.octave; break;                 // lifts add up, so a tune can ride on a progression
        case CamKind::Reach: out.reach *= v / 4.0; break;         // reaches multiply, so an accent can ride on an arrangement
        case CamKind::Shine: out.shine = v / 8.0; break;          // the nearest shine below is the one that shows
        case CamKind::Glide: out.glide += v; break;               // glides add up, as lifts do
        case CamKind::Lean: out.lean += v / 8.0; break;           // and so do leans
        case CamKind::Tone: out.nudges << Nudge{p.id, p.control, v / 8.0}; break;      // and these, control by control
        case CamKind::Chance: out.odds << Odds{v / 8.0, p.seed, p.again}; break;        // each throws for itself, so a half of a half is a quarter
        case CamKind::Climb:                                      // storeys are counted from here, and landings come back to here
            out = grounded(in);
            out.to = v;
            out.from = p.c == 2 ? v : 1;
            break;
        }
    } else if (p.kind == Kind::Gate) {
        if (!p.hears.isEmpty()) out.bars << Bar{p.id, p.hears, p.unless, double(p.a) / p.b};
    } else if (p.kind == Kind::Landing) {                         // a new storey: nothing on the one below reaches it
        out.turns = in.ground.turns;
        out.lift = in.ground.lift;
        out.reach = in.ground.reach;
        out.shine = in.ground.shine;
        out.glide = in.ground.glide;
        out.lean = in.ground.lean;
        out.back = in.ground.back;
        out.knock = in.ground.knock;
        out.teller = in.ground.teller;
        out.beat = in.ground.beat;
        out.nudges = in.ground.nudges;
        out.odds = in.ground.odds;
        out.bars = in.ground.bars;
        out.dice = in.ground.dice;
        out.waiting = in.ground.waiting;
        out.begun = in.ground.begun;
        out.names = in.ground.names;
        ++out.storey;
    } else if (p.kind == Kind::Cast) {
        for (const Part &q : p.left) out = through(q, out);         // what stands on a casting stands on the last part in it
    } else if (p.kind == Kind::Gear) {
        switch (p.gear) {
        case GearKind::Ratio: out.turns = t * p.a / p.b; break;                       // a turns above for every b below
        case GearKind::Back: out.turns = -t; out.back = !in.back; break;
        case GearKind::Turn: out.turns = t + double(p.a) / p.b; break;                // set ahead by a of b parts of a turn
        case GearKind::Slip: out.turns = t * (1 + double(p.a) / (double(p.b) * p.c));      // creeps ahead a/b of a turn every c turns
            out.back = in.back != (p.a < -p.b * p.c);
            break;
        case GearKind::Swing: {                                                       // b pairs a turn; the middle of each comes late
            const double r = p.a / 100.0, pair = std::floor(t * p.b), u = t * p.b - pair;
            out.turns = (pair + (u < r ? 0.5 * u / r : 0.5 + 0.5 * (u - r) / (1 - r))) / p.b;
            break;
        }
        case GearKind::Ratchet: out.turns = std::floor(t * p.a + kEps) / p.a; break;  // a clicks a turn
        case GearKind::Index: out.turns = std::floor(t + kEps) / p.a; break;          // one click of 1/a for each whole turn below
        case GearKind::Strike:                                                        // one notch of 1/a for each peg of the drum below
            out.turns = in.knock.at / p.a;
            out.back = in.knock.back;
            out.beat = in.knock;
            out.dice = false;
            out.beat.on = true;                                                       // with no drum it is never struck, and stands still
            break;
        case GearKind::Dice: {
            // Thrown b times for each turn below, to one of a notches. It stands there until the next throw.
            const double u = t * p.b, k = in.dice ? in.beat.at : std::floor(u + kEps);
            out.turns = std::floor(toss(wrap(qint64(k), in.dice ? 0 : qint64(p.again) * p.b), p.seed, 1) * p.a) / p.a;
            if (!in.dice) {
                out.beat.on = true;
                out.beat.at = k;
                out.beat.since = std::max(0.0, u - k) / p.b;
                out.beat.pos = t;
                out.beat.held = out.beat.since > 1e-7 || (in.beat.on && in.beat.held);
                if (in.beat.on) { out.beat.pos = in.beat.pos; out.beat.since += in.beat.since; }
            }
            out.dice = true;
            break;
        }
        case GearKind::Once: {
            // Still for a turns, then goes for b, or for good, and never again. It stops just short of the end, on its last step.
            const double far = std::fabs(t);
            out.waiting = in.waiting || far < p.a - kEps;
            if (p.a > 0) out.begun = far - p.a;
            double gone = std::max(0.0, far - p.a);
            if (p.b > 0) gone = std::min(gone, p.b - 1e-6);
            out.turns = t < 0 ? -gone : gone;
            break;
        }
        case GearKind::Clutch: {
            // Passes motion on only while the step at the wire is in. What it holds up has turned as far as the clutch
            // has been in, so it stands still while the clutch is out, and goes on from where it stopped.
            const int n = int(p.steps.size());
            if (n <= 0) break;
            const double own = t * p.a / p.b, whole = std::floor(own), pos = (own - whole) * n;
            const int at = std::min(n - 1, int(pos));
            int in = 0, before = 0;
            for (int i = 0; i < n; ++i) { in += p.steps[i] != 0; if (i < at) before += p.steps[i] != 0; }
            out.turns = (whole * in + before + (p.steps[at] ? pos - at : 0)) / n * p.b / p.a;
            break;
        }
        }
    }
    return out;
}

// The step that a cam which picks has at the wire for the kth step's length of time.
static int pick(const Part &p, qint64 k) {
    const int n = std::max(1, int(p.steps.size()));
    return std::min(n - 1, int(toss(wrap(k, qint64(p.again) * n), p.seed, 100 + quint64(p.cam)) * n));
}

double ownTurns(const Part &p, const Flow &in) {
    if (p.kind == Kind::Cam || isClutch(p)) {
        const double own = in.turns * p.a / p.b;
        if (p.way == Way::Once) return std::clamp(own, -1.0, 1 - 1e-6);              // round once, and stays on the last step
        if (p.way == Way::Random) {                                                   // as long on each step as ever, but any of them
            const int n = std::max(1, int(p.steps.size()));
            const double k = std::floor(own * n + kEps);
            return (pick(p, qint64(k)) + std::max(0.0, own * n - k)) / n;
        }
        return own;
    }
    if (p.kind == Kind::Gear) return through(p, in).turns;
    return in.turns;
}

int frontStep(const Part &cam, const Flow &in) {
    const int n = int(cam.steps.size());
    if (n <= 0) return 0;
    return int(std::floor(frac(ownTurns(cam, in)) * n + kEps)) % n;
}

// Whether the kth note of a drum gets past the chance cams below it. It depends on nothing else, so a tune that is played again
// a turn later, or cast twice, loses the same notes.
bool lucky(const Flow &f, const QString &sound, qint64 k, int round, int which) {
    quint64 salt = spell(sound) + quint64(which) * 0x2545f4914f6cdd1dull;
    for (const Odds &o : f.odds) {
        if (toss(wrap(k, qint64(o.again) * round), o.seed, ++salt) >= o.odds) return false;
    }
    return true;
}
static bool lucky(const Part &d, const Flow &f, qint64 k) { return d.kind == Kind::Totem || lucky(f, d.sound, k, int(d.pegs.size())); }       // a totem's notes are thrown for one by one, later

static void strike(const Part &d, const Flow &f0, const Flow &f1, bool opening, std::vector<Pluck> *out) {
    if (d.asleep) return;
    const bool carved = d.kind == Kind::Totem;
    if (carved) { const totem::CarvedPtr c = totem::carve(d.code); if (!c->ok() || (c->sounds.isEmpty() && !c->rewrites)) return; }
    const int n = carved ? d.a : int(d.pegs.size());
    const auto pegAt = [&](int i) -> quint8 { return carved ? quint8(kMedium) : d.pegs[i]; };
    // The drum or totem beneath it sounds in this same moment.
    const bool below = !f1.teller && f1.knock.on && (f0.knock.at != f1.knock.at || (opening && !f0.knock.held));
    const double p0 = f0.turns, p1 = f1.turns;
    if (n <= 0 || f1.reach <= 0 || !f1.open() || f1.waiting) return;
    // Coming off a once gear, it starts part of the way through this moment.
    const double late = f0.waiting && f1.begun > f0.begun ? std::clamp(-f0.begun / (f1.begun - f0.begun), 0.0, 1.0) : 0;
    if (f1.dice) {                                                      // whatever peg it has been thrown to, and none on the way
        if (f0.beat.at == f1.beat.at && !f0.waiting && (!opening || f0.beat.held)) return;
        const double u = (p1 - std::floor(p1)) * n, hole = std::floor(u + 0.5);
        const int i = int(hole) % n;
        if (std::fabs(u - hole) > 1e-6 || !pegAt(i) || !lucky(d, f1, qint64(f1.beat.at))) return;
        const double swept = std::fabs(f1.beat.pos - f0.beat.pos);
        out->push_back({d.id, i, pegAt(i), f0.waiting ? late : swept > 0 ? std::clamp(1 - f1.beat.since / swept, 0.0, 1.0) : 0, f1, qint64(std::llround(p1 * n)), below});
        return;
    }
    if (p0 == p1 && !opening && !f0.waiting) return;
    if (f1.beat.on && f0.beat.held) opening = false;                    // it has come to rest there, and waits for the first knock
    if (f0.waiting) opening = true;                                     // it starts now
    const bool forward = p1 >= p0;
    const double span = p1 - p0, swept = std::fabs(f1.beat.pos - f0.beat.pos);
    int made = 0;
    for (int i = 0; i < n && made < 8; ++i) {
        if (!pegAt(i)) continue;
        const double q = double(i) / n;
        // Whole turns m at which this peg is at the front: p0 < m + q <= p1 going forward, p1 <= m + q < p0 going back.
        double first, last;
        if (forward) {
            first = std::floor(p0 - q + kEps - (opening ? 1e-7 : 0)) + 1;
            last = std::floor(p1 - q + kEps);
        } else {
            first = std::ceil(p1 - q - kEps);
            last = std::ceil(p0 - q - kEps + (opening ? 1e-7 : 0)) - 1;
        }
        for (double m = first; m <= last && made < 8; ++m, ++made) {
            double when = span == 0 ? 0 : std::clamp((m + q - p0) / span, 0.0, 1.0);
            if (f0.waiting) when = late + (1 - late) * when;
            if (f1.beat.on && when > 0) when = swept > 0 ? std::clamp(1 - f1.beat.since / swept, 0.0, 1.0) : 1;      // together with the peg that knocked
            if (lucky(d, f1, qint64(m) * n + i)) out->push_back({d.id, i, pegAt(i), when, f1, qint64(m) * n + i, below});
        }
    }
}

double knocked(const Document &d, PartId id, double turns, const Ears *ears) {
    double at = 0;
    const std::vector<Drive> all = drives(d, turns, ears);
    for (size_t i = 0; i < all.size(); ++i)
        climb(d.sculptures[i].stack, all[i].flow, {d.sculptures[i].id, 0}, [&](const Part &p, const Flow &f, const StackRef &, int) {
            if (p.id == id && sounds(p)) if (const Flow up = through(p, f); up.knock.by == id) at = up.knock.at;
        });
    return at;
}

bool opens(const Bar &b, const Ears &ears, double at) {
    bool heard = false;
    for (PartId id : b.hears)
        if (const auto it = ears.constFind(id); it != ears.cend()) {
            const double ago = at - *it;
            heard |= b.within > 0 ? ago >= kSame && ago <= b.within + kSame : ago < kSame;
        }
    return heard != b.unless;
}

void listen(std::vector<Calling> *all, Ears *ears) {
    std::vector<Calling *> order;
    for (Calling &c : *all) order.push_back(&c);
    std::stable_sort(order.begin(), order.end(), [](const Calling *a, const Calling *b) { return a->at < b->at; });
    for (size_t i = 0; i < order.size();) {
        size_t end = i;
        while (end < order.size() && order[end]->at - order[i]->at < kSame) ++end;
        // First what sounded earlier, which is settled. Then what sounds now, in the order that they hear each other.
        QSet<PartId> undecided, now;
        std::vector<Calling *> left;
        for (size_t k = i; k < end; ++k) {
            Calling &c = *order[k];
            c.sounds = std::all_of(c.bars.cbegin(), c.bars.cend(), [&](const Bar &b) { return b.within <= 0 || opens(b, *ears, c.at); });
            if (c.sounds) { left.push_back(&c); undecided.insert(c.drum); }
        }
        const auto decide = [&](Calling &c) {
            for (const Bar &b : std::as_const(c.bars)) {
                if (b.within > 0) continue;
                const bool heard = opens({b.from, b.hears, false, 0}, *ears, c.at) || std::any_of(b.hears.cbegin(), b.hears.cend(), [&](PartId id) { return now.contains(id); });
                if (heard == b.unless) return false;
            }
            return true;
        };
        while (!left.empty()) {
            const auto ready = [&](const Calling *c) {
                for (const Bar &b : c->bars) if (b.within <= 0) for (PartId id : b.hears) if (undecided.contains(id)) return false;
                return true;
            };
            std::vector<Calling *> next, later;
            for (Calling *c : left) (ready(c) ? next : later).push_back(c);
            if (next.empty()) {                                             // a ring: nobody in it hears the others
                QHash<PartId, QSet<PartId>> waits;
                for (const Calling *c : later) for (const Bar &b : c->bars) if (b.within <= 0) for (PartId id : b.hears) if (undecided.contains(id)) waits[c->drum].insert(id);
                const auto ringed = [&](const Calling *c) {
                    QSet<PartId> met;
                    QList<PartId> ahead = waits.value(c->drum).values();
                    while (!ahead.isEmpty()) {
                        const PartId id = ahead.takeLast();
                        if (id == c->drum) return true;
                        if (met.contains(id)) continue;
                        met.insert(id);
                        for (PartId on : waits.value(id)) ahead << on;
                    }
                    return false;
                };
                const std::vector<Calling *> all = std::move(later);
                later.clear();
                for (Calling *c : all) (ringed(c) ? next : later).push_back(c);
                if (next.empty()) std::swap(next, later);
            }
            for (Calling *c : next) c->sounds = decide(*c);
            for (Calling *c : next) if (c->sounds) now.insert(c->drum);
            undecided.clear();
            for (Calling *c : later) undecided.insert(c->drum);
            left = std::move(later);
        }
        for (; i < end; ++i) if (order[i]->sounds) ears->insert(order[i]->drum, order[i]->at);
    }
}

static void pass(const Stack &s, Flow f0, Flow f1, bool opening, std::vector<Pluck> *out) {
    for (const Part &p : s) {
        if (sounds(p)) strike(p, f0, f1, opening, out);
        else if (p.kind == Kind::Yoke) {
            pass(p.left, grounded(f0), grounded(f1), opening, out);
            pass(p.right, grounded(f0), grounded(f1), opening, out);
        } else if (p.kind == Kind::Cast) pass(p.left, f0, f1, opening, out);
        f0 = through(p, f0);
        f1 = through(p, f1);
    }
}

void plucks(const Stack &s, const Flow &from, const Flow &to, bool opening, std::vector<Pluck> *out) { pass(s, grounded(from), grounded(to), opening, out); }

Flow floorFlow(const Document &d, double floorTurns, const Ears *ears) {
    Flow f;
    f.turns = f.now = floorTurns;
    f.bpm = d.bpm;
    f.ears = ears;
    return f;
}

std::vector<Drive> drives(const Document &d, double floorTurns, const Ears *ears) {
    const int n = int(d.sculptures.size());
    std::vector<Drive> out{size_t(n)};
    QHash<PartId, int> home;                        // the sculpture each belt comes from
    QHash<PartId, Flow> carried;                    // and what it carries
    for (const Sculpture &s : d.sculptures) if (s.belt) home.insert(s.belt, -1);
    if (!home.isEmpty()) {
        const std::function<void(const Stack &, int)> look = [&](const Stack &s, int i) {
            for (const Part &p : s) {
                if (const auto it = home.find(p.id); it != home.end()) *it = i;
                look(p.left, i);
                look(p.right, i);
            }
        };
        for (int i = 0; i < n; ++i) {
            if (const auto it = home.find(d.sculptures[size_t(i)].id); it != home.end()) *it = i;
            look(d.sculptures[size_t(i)].stack, i);
        }
    }
    std::vector<char> seen(size_t(n), 0);
    const std::function<void(int)> resolve = [&](int i) {
        if (seen[size_t(i)]) return;                // done, or in a ring, which then stands still
        seen[size_t(i)] = 1;
        const Sculpture &s = d.sculptures[size_t(i)];
        Drive &drive = out[size_t(i)];
        if (!s.foot || s.braked) return;
        if (!s.belt) {
            drive.flow = floorFlow(d, floorTurns, ears);
            drive.turning = true;
            drive.flow = grounded(drive.flow);
        } else {
            const int from = home.value(s.belt, -1);
            if (from < 0) return;
            resolve(from);
            if (!out[size_t(from)].turning) return;
            drive = {grounded(carried.value(s.belt)), true};
        }
        if (home.isEmpty()) return;
        if (home.contains(s.id)) carried.insert(s.id, drive.flow);
        climb(s.stack, drive.flow, StackRef{s.id, 0}, [&](const Part &p, const Flow &f, const StackRef &, int) {
            if (home.contains(p.id)) carried.insert(p.id, through(p, f));
        });
    };
    for (int i = 0; i < n; ++i) resolve(i);
    return out;
}

void plucks(const Stack &s, double from, double to, bool opening, std::vector<Pluck> *out) {
    Flow f0, f1;
    f0.turns = from;
    f1.turns = to;
    pass(s, grounded(f0), grounded(f1), opening, out);
}

namespace form {

static constexpr double kWidest = 40, kPerSemitone = 0.9, kLow = 10, kTall = 54, kShortest = 0.02, kLongest = 6.0;

double radius(const Part &p) {
    if (p.round && p.kind == Kind::Cam) return p.cam == CamKind::Lift ? liftBody + crest(p) : 36;
    if (p.round && p.kind == Kind::Gear) return 30;
    switch (p.kind) {
    case Kind::Drum: return std::clamp(kWidest - p.pitch * kPerSemitone, 7.0, 73.0);
    case Kind::Cam:
        return p.cam == CamKind::Lift ? 32 : p.cam == CamKind::Reach ? 30 : p.cam == CamKind::Shine ? 27 : p.cam == CamKind::Climb ? 34 : 32;
    case Kind::Gear: return 25;
    case Kind::Yoke: return 13;
    case Kind::Landing: return 50;
    case Kind::Gate: return 30;
    case Kind::Totem: return totem::carve(p.face())->width / 2;
    case Kind::Cast: {
        double r = 13;
        for (const Part &q : p.left) r = std::max(r, radius(q));
        return r + rim;
    }
    }
    return 20;
}

// How long a drum rings, from 0 to 1.
static double length(const Part &p) { return std::log(std::clamp(p.ring, kShortest, kLongest) / kShortest) / std::log(kLongest / kShortest); }

double hub(const Part &p) { return radius(p) * (0.62 - 0.5 * length(p)); }
double ringAtHub(double hub, double r) { return ringAt(kLow + kTall * (0.62 - hub / r) / 0.5); }

double centre(const Part &p) { return p.round && p.kind == Kind::Cam && p.cam == CamKind::Lift ? radius(p) : height(p) / 2; }

double height(const Part &p) {
    if (p.round) return p.kind == Kind::Cam && p.cam == CamKind::Lift ? 2 * liftBody + crest(p) : 2 * radius(p);     // a lift's steps go all the way round
    switch (p.kind) {
    case Kind::Drum: return kLow + kTall * length(p);
    case Kind::Cam: return p.cam == CamKind::Lift ? 8 : p.cam == CamKind::Climb ? 26 : p.cam == CamKind::Tone ? 24 : p.cam == CamKind::Chance ? 18 : p.cam == CamKind::Glide || p.cam == CamKind::Lean ? 22 : 12;
    case Kind::Gear: return p.gear == GearKind::Clutch ? 24 : p.gear == GearKind::Strike || p.gear == GearKind::Dice || p.gear == GearKind::Once ? 17 : p.gear == GearKind::Ratio || p.gear == GearKind::Slip ? 13 : 9;
    case Kind::Yoke: return 12;
    case Kind::Landing: return 13;
    case Kind::Gate: return 16;
    case Kind::Totem: return totem::carve(p.face())->height;
    case Kind::Cast: {
        double h = 2 * rim;
        for (const Part &q : p.left) h += height(q);
        return h;
    }
    }
    return 10;
}

int pitchAt(double r) { return int(std::lround((kWidest - r) / kPerSemitone)); }
double ringAt(double h) { return kShortest * std::exp(std::clamp((h - kLow) / kTall, 0.0, 1.0) * std::log(kLongest / kShortest)); }

double rise(const Part &cam, int step) {
    if (cam.kind != Kind::Cam || cam.cam != CamKind::Lift || cam.steps.isEmpty()) return 0;
    const int low = *std::min_element(cam.steps.cbegin(), cam.steps.cend());
    return 3 + std::min(60.0, (cam.steps.value(step) - low) * 15.6 / cam.octave);
}

double crest(const Part &cam) {
    double top = 0;
    for (int i = 0; i < cam.steps.size(); ++i) top = std::max(top, rise(cam, i));
    return top;
}

double lobe(const Part &cam, int step) { return 19 + cam.steps.value(step) * 4.5; }

static int lowest(const Part &cam) { return int(std::min_element(cam.steps.cbegin(), cam.steps.cend()) - cam.steps.cbegin()); }

static double seatNow(const Part &p, const Flow &in) {
    if (p.kind == Kind::Cast) {
        double h = 2 * rim;
        Flow f = in;
        const Part *under = nullptr;
        for (const Part &q : p.left) {
            h += seat(q, f) + (under && rides(q) ? room(*under) : 0);
            f = through(q, f);
            under = &q;
        }
        return h;
    }
    if (p.kind != Kind::Cam || p.cam != CamKind::Lift) return height(p);
    // What stands on a lift rides on a pin, long enough to keep it clear of the highest step while the lowest is at the wire.
    return height(p) + rise(p, lowest(p)) + crest(p) + 2;
}

double seat(const Part &p, const Flow &in) { return std::max(p.tall, seatNow(p, in)); }
double room(const Part &p) { return std::max(p.far, travel(p)); }
double spread(const Part &p) { return radius(p) + (p.kind == Kind::Totem ? totem::carve(p.face())->overhang : 0); }

double travel(const Part &p) { return p.kind == Kind::Cam && p.cam == CamKind::Lift ? crest(p) - rise(p, lowest(p)) : 0; }
// A value of the step at the wire, on its way to that of the next.
template <class F> static double eased(const Part &p, const Flow &in, F &&value) {
    const int n = int(p.steps.size()), front = frontStep(p, in);
    int after = (front + 1) % n;
    if (p.way == Way::Once) after = std::min(front + 1, n - 1);
    if (p.way == Way::Random) after = pick(p, qint64(std::floor(in.turns * p.a / p.b * n + kEps)) + 1);
    const double pos = frac(ownTurns(p, in)) * n, u = pos - std::floor(pos + kEps);        // how far through the step
    // The last sixteenth of a turn of a step, or its last half if it is short, is spent on the way to the next, so that
    // the part is in place when its note sounds.
    const double w = std::min(0.5, n * double(p.a) / p.b / 16);
    const double k = std::clamp((u - (1 - w)) / w, 0.0, 1.0), ease = k * k * (3 - 2 * k);
    const double here = value(front), next = value(after);
    return here + (next - here) * ease;
}

double ride(const Part &p, const Flow &in) { return travel(p) <= 0 ? 0 : eased(p, in, [&](int i) { return rise(p, i); }) - rise(p, lowest(p)); }
double bead(const Part &p, const Flow &in) { return p.steps.isEmpty() ? 0 : eased(p, in, [&](int i) { return p.steps[i] / 8.0; }); }
bool rides(const Part &p) { return p.kind != Kind::Yoke && p.kind != Kind::Cast; }

double pegLength(double peg) {
    if (peg <= 0) return 0;
    return peg <= kShort ? 2.5 + 2.5 * peg / kShort : peg <= kMedium ? 5 + 4 * (peg - kShort) / 4 : 9 + 5 * (std::min(peg, double(kLong)) - kMedium) / 4;
}

}

namespace {

struct Reach { double left = 0, right = 0; };

// Room beside a part for what is written there: the name of what it moves or hears, or how it goes round.
double words(const Part &p) {
    if (p.kind == Kind::Gate) return 116;
    const double sleep = p.asleep || p.naps ? 40 : 0;
    if (p.kind == Kind::Totem) return (p.a == 16 ? 0 : 62) + (p.hears.isEmpty() ? 0 : 50 + 50 * std::min(5, int(p.hears.size()))) + sleep;
    if (p.kind != Kind::Cam) return sleep;
    const double way = p.way == Way::Round ? 0 : p.way == Way::Once ? 34 : 54, more = way + (p.octave == 12 ? 0 : 76) + (p.again ? 64 : 0);
    return isTone(p) ? 86 + more : more > 0 ? more + 12 + (p.a == p.b ? 0 : 26) : 0;
}

// How far a stack spreads to each side of its own axis, and how long each yoke's arms must be to clear what is above them.
// Lower arms are the longer ones, so the stacks they carry stand outside those of the arms above.
Reach measure(const Stack &s, QHash<PartId, Reach> *arms, Reach r = {}) {         // r: what is above it already spreads this far
    for (auto it = s.rbegin(); it != s.rend(); ++it) {
        if (it->kind == Kind::Cast) {
            r = measure(it->left, arms, r);
            r.left += form::rim + 20;                 // the frame, and its tag
            r.right += form::rim;
            continue;
        }
        const double own = std::max(it->wide, form::spread(*it) + (it->kind == Kind::Drum ? 14 : 0));
        if (it->kind == Kind::Yoke) {
            const Reach l = it->left.empty() ? Reach{form::socket, form::socket} : measure(it->left, arms);
            const Reach g = it->right.empty() ? Reach{form::socket, form::socket} : measure(it->right, arms);
            const Reach arm{std::max(r.left, own) + form::gap + l.right, std::max(r.right, own) + form::gap + g.left};
            arms->insert(it->id, arm);
            r.left = arm.left + l.left;
            r.right = arm.right + g.right;
        }
        r.left = std::max(r.left, own);
        r.right = std::max(r.right, own + words(*it));
    }
    return r;
}

void set(const Stack &s, const StackRef &ref, QPointF at, Flow f, const QHash<PartId, Reach> &arms, Standing *out) {
    int i = 0;
    out->bases.insert(stackKey(ref), at);
    const Part *under = nullptr;                    // the part just below, and where it is in what has been set
    Flow below;
    qsizetype underAt = -1;
    for (const Part &p : s) {
        // Only the part standing right on a lift goes up and down. Room is left for it, so what is above it sits still.
        const double room = under && form::rides(p) ? form::room(*under) : 0, up = room > 0 ? form::ride(*under, below) : 0;
        if (underAt >= 0 && room > 0) (*out).parts[underAt].pin += up;
        Placed pl;
        pl.part = &p;
        pl.in = ref;
        pl.index = i++;
        pl.at = at;
        pl.r = form::radius(p);
        pl.h = form::height(p);
        pl.flow = f;
        pl.at.ry() -= up;
        pl.ride = up;
        pl.travel = room;
        pl.pin = form::seat(p, f);
        const qsizetype mine = out->parts.size();
        if (p.kind == Kind::Yoke) {
            const Reach arm = arms.value(p.id);
            pl.armLeft = arm.left;
            pl.armRight = arm.right;
            out->parts << pl;
            set(p.left, {p.id, 1}, at + QPointF(-arm.left, 0), grounded(f), arms, out);
            set(p.right, {p.id, 2}, at + QPointF(arm.right, 0), grounded(f), arms, out);
        } else if (p.kind == Kind::Cast) {
            pl.h = form::seat(p, f);
            const auto me = out->parts.size();
            out->parts << pl;
            set(p.left, {p.id, 1}, at - QPointF(0, form::rim), f, arms, out);
            double l = 0, r = 0;                        // the frame goes round whatever is in it
            for (auto k = me + 1; k < out->parts.size(); ++k) {
                const Placed &q = out->parts[k];
                l = std::max(l, at.x() - q.at.x() + (q.part->kind == Kind::Cast ? q.armLeft + 18 : q.r));
                r = std::max(r, q.at.x() - at.x() + (q.part->kind == Kind::Cast ? q.armRight : q.r));
            }
            Placed &frame = out->parts[me];
            frame.armLeft = l + form::rim;
            frame.armRight = r + form::rim;
            frame.r = std::max(frame.armLeft, frame.armRight);
        } else out->parts << pl;
        at.ry() -= form::seat(p, f) + room;
        under = &p;
        below = f;
        underAt = mine;
        f = through(p, f);
        out->top = std::min(out->top, at.y());
    }
    out->tops.insert(stackKey(ref), at);
}

}

Standing stand(const Sculpture &s, double floorTurns) {
    Flow f;
    f.turns = f.now = floorTurns;
    return stand(s, f);
}

Standing stand(const Sculpture &s, const Flow &f) {
    Standing out;
    QHash<PartId, Reach> arms;
    const Reach r = measure(s.stack, &arms);
    out.left = std::max(r.left, s.foot ? form::footRadius : 0.0);
    out.right = std::max(r.right, s.foot ? form::footRadius : 0.0);
    set(s.stack, {s.id, 0}, QPointF(0, s.foot ? -form::footHeight : 0), grounded(f), arms, &out);
    return out;
}

}
