#include "run/player.h"
#include <functional>
#include <QAbstractEventDispatcher>
#include <chrono>
#include <thread>

namespace turnings {

static constexpr qint64 kMs = 1000000;

void notes(const Document &d, double from, double to, bool opening, const Registry &reg, std::vector<Note> *out, Ears *ears, std::vector<Asked> *asked) {
    const size_t first = out->size();
    std::vector<Calling> calling;
    const std::vector<Drive> before = drives(d, from, ears), after = drives(d, to, ears);
    std::vector<std::vector<Pluck>> all(d.sculptures.size());
    for (size_t i = 0; i < all.size(); ++i) if (after[i].turning) plucks(d.sculptures[i].stack, before[i].flow, after[i].flow, opening, &all[i]);
    // Whether what is beneath a totem sounds with it. A totem that hangs on more than its clock is asked, wherever it stands: the turning may come by belt.
    const std::function<bool(const Pluck &)> below = [&](const Pluck &p) {
        if (!p.flow.teller) return p.below;
        const Part *under = d.part(p.flow.teller);
        if (!under) return false;
        const totem::CarvedPtr c = totem::carve(under->code);
        for (const std::vector<Pluck> &some : all)
            for (const Pluck &q : some)
                if (q.drum == under->id && !totem::reckon(*c, worldOf(*under, q.flow, q.count, below(q)), totem::Ask::Notes).plays.empty()) return true;
        return false;
    };
    for (size_t i = 0; i < d.sculptures.size(); ++i) {
        const Sculpture &s = d.sculptures[i];
        const std::vector<Pluck> &found = all[i];
        if (found.empty()) continue;
        const Standing st = stand(s, after[i].flow);
        for (const Pluck &p : found) {
            double x = s.x;
            const Part *drum = nullptr;
            for (const Placed &pl : st.parts) if (pl.part->id == p.drum) { x += pl.at.x(); drum = pl.part; }
            if (!drum) continue;
            if (drum->kind == Kind::Totem) {                    // a tick: it works out what to play, and each note is bent by what holds it up
                const totem::CarvedPtr c = totem::carve(drum->code);
                totem::Outcome o = totem::reckon(*c, worldOf(*drum, p.flow, p.count, c->below && below(p)), totem::Ask::Notes);
                if (asked && !o.edits.empty()) asked->push_back({p.drum, from + p.when * (to - from), std::move(o.edits)});
                int which = 0;
                for (const totem::Sounding &s : o.plays) {
                    if (!lucky(p.flow, s.sound, p.count, drum->a, ++which)) continue;
                    Note n;
                    n.event = voice(s, p.flow, x, reg);
                    if (!n.event.instrument) continue;
                    n.cue = {p.drum, s.node, p.peg, float(std::clamp(p.flow.reach, 0.0, 1.0)), 0, float(n.event.control(QStringLiteral("amp")))};
                    n.when = p.when;
                    calling.push_back({p.drum, from + p.when * (to - from), p.flow.bars});
                    out->push_back(std::move(n));
                }
                continue;
            }
            Note n;
            n.event = voice(*drum, p.peg, p.flow, x, reg);
            if (!n.event.instrument) continue;
            n.cue = {p.drum, p.hole, p.peg, float(std::clamp(p.flow.reach, 0.0, 1.0)), 0, float(n.event.control(QStringLiteral("amp")))};
            n.when = p.when;
            calling.push_back({p.drum, from + p.when * (to - from), p.flow.bars});
            out->push_back(std::move(n));
        }
    }
    Ears none;
    listen(&calling, ears ? ears : &none);
    size_t kept = first;
    for (size_t i = 0; i < calling.size(); ++i)
        if (calling[i].sounds) {
            if (kept != first + i) (*out)[kept] = std::move((*out)[first + i]);
            ++kept;
        }
    out->resize(kept);
}

bool perform(Rewriter &r, double from, double to, bool opening, const Registry &reg, std::vector<Note> *out, Ears *ears) {
    std::vector<Asked> asked;
    const bool landed = r.land(from, to, opening, ears);
    notes(r.now(), from, to, opening, reg, out, ears, &asked);
    return r.apply(asked, to, ears) || landed;
}

Player::Player(Registry reg, QObject *parent) : QThread(parent), registry_(std::move(reg)), backend_(std::make_unique<ScBackend>()) {
    doc_ = std::make_shared<Document>();
}

Player::~Player() {
    quit_ = true;
    wait();
}

void Player::show(std::shared_ptr<const Document> d, int version, bool afresh) {
    const QMutexLocker l(&lock_);
    version_ = version;
    if (afresh) freshAt_ = version;
    doc_ = std::move(d);
}

double Player::turns(const Floor &f, qint64 t) const {
    if (!f.turning || t <= f.fromNs) return f.turning ? f.fromTurns : 0;
    return f.fromTurns + double(t - f.fromNs) * f.bpm / 240e9;       // one turn is a bar of four beats
}

double Player::turnsAt(qint64 t) const {
    const QMutexLocker l(&lock_);
    return turns(floor_, t);
}

QList<Cue> Player::takeCues() {
    const QMutexLocker l(&lock_);
    QList<Cue> out;
    out.swap(cues_);
    return out;
}

QList<Turned> Player::takeTurned() {
    const QMutexLocker l(&lock_);
    QList<Turned> out;
    out.swap(turned_);
    return out;
}

// Work out everything that sounds between the horizon and a little way ahead of now, a millisecond at a time.
void Player::advance(qint64 now) {
    const qint64 target = now + qint64(lookahead_) * kMs;
    if (horizon_ < now + 5 * kMs) {                // fell behind: what was missed is not played late
        if (!opening_) ++late_;
        if (!opening_) horizon_ = now + 5 * kMs;
    }
    std::vector<Note> found;
    while (horizon_ < target) {
        const qint64 t0 = horizon_, t1 = std::min(target, t0 + kMs);
        std::shared_ptr<const Document> doc;
        Floor f;
        int version, fresh;
        {
            const QMutexLocker l(&lock_);
            doc = doc_;
            version = version_;
            fresh = freshAt_;
            if (doc->bpm != floor_.bpm) {          // a new tempo takes over from here, without a jump
                floor_.fromTurns = turns(floor_, t0);
                floor_.fromNs = t0;
                floor_.bpm = doc->bpm;
            }
            f = floor_;
        }
        found.clear();
        if (fresh > followed_) rewriter_.start();
        followed_ = version;
        rewriter_.follow(doc);
        rewriter_.hold(hold_);
        if (perform(rewriter_, turns(f, t0), turns(f, t1), opening_, registry_, &found, &ears_)) {
            const auto became = std::make_shared<const Became>(rewriter_.became());
            const QMutexLocker l(&lock_);
            if (turned_.size() >= 4096) turned_.removeFirst();
            turned_ << Turned{became, t1, version};
        }
        opening_ = false;
        for (Note &n : found) {
            const qint64 onset = t0 + qint64(n.when * double(t1 - t0));
            if (backend_->dispatch({n.event}, onset, offsetNs_, now).front()) {
                n.cue.onsetNs = onset;
                const QMutexLocker l(&lock_);
                if (cues_.size() < 4096) cues_ << n.cue;
            }
        }
        horizon_ = t1;
    }
}

void Player::run() {
    TimeSource &time = realTime();
    backend_->open();
    State last = State::Stopped;
    QString fault;
    while (!quit_) {
        QAbstractEventDispatcher::instance()->processEvents(QEventLoop::AllEvents);
        const qint64 now = time.steadyNs();
        backend_->pump(now);
        State s = state_;
        const int req = request_.exchange(0);
        const auto stop = [&] {
            const QMutexLocker l(&lock_);
            floor_.turning = false;
            cues_.clear();
            turned_.clear();
        };
        if (panic_.exchange(false)) { backend_->panic(now); stop(); s = State::Stopping; }
        if ((req & kStop) && s == State::Running) { backend_->stop(now); stop(); s = State::Stopping; }
        if (const QString f = backend_->fault(); !f.isEmpty()) {
            if (s != State::Fault) { stop(); fault = f; s = State::Fault; }
        } else if (s == State::Fault && backend_->ready() && backend_->idle()) { fault.clear(); s = State::Stopped; }
        if (s == State::Stopping && backend_->idle()) s = State::Stopped;
        if ((req & kStart) && s == State::Stopped && backend_->ready() && backend_->idle()) {
            const qint64 lead = std::max<qint64>(100 * kMs, (qint64(lookahead_) + 10) * kMs);
            offsetNs_ = time.systemNs() - now;
            horizon_ = now + lead;
            opening_ = true;
            ears_.clear();
            rewriter_.start();
            const QMutexLocker l(&lock_);
            floor_ = Floor{true, horizon_, 0, doc_->bpm};
            s = State::Running;
        }
        if (s == State::Running) advance(now);
        voices_ = backend_->voices();
        dropped_ = backend_->dropped();
        if (s != last) {
            last = s;
            state_ = s;
            Q_EMIT stateChanged(s == State::Fault ? fault : QString());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(s == State::Running ? 1 : 3));
    }
    backend_->stop(time.steadyNs());
    backend_->close();
}

}
