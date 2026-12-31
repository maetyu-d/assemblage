// Turns the floor and sends each pluck to the sound server ahead of time, on its own thread.
#pragma once
#include "core/rewrite.h"
#include "core/sound.h"
#include "sc/backend.h"
#include <QMutex>
#include <QThread>
#include <atomic>
#include <memory>

namespace turnings {

// A pluck on its way to being heard, for the drawing.
struct Cue {
    PartId drum = 0;
    int hole = 0;
    quint8 peg = 0;
    float strength = 0;
    qint64 onsetNs = 0;
    float amp = 0;                  // how loud it sounds
};

// What the totems have made of the piece, from a moment on.
struct Turned { std::shared_ptr<const Became> became; qint64 fromNs = 0; int version = 0; };       // version: of the piece as made, that it is of

class Player final : public QThread {
    Q_OBJECT
public:
    enum class State { Stopped, Running, Stopping, Fault };
    explicit Player(Registry, QObject *parent = nullptr);
    ~Player() override;

    ScBackend *backend() { return backend_.get(); }
    const Registry &registry() const { return registry_; }

    // From the window's thread.
    void show(std::shared_ptr<const Document>, int version = 0, bool afresh = false);      // what to play from the next moment on. Afresh: forget what the totems have rewritten
    void hold(bool on) { hold_ = on; }               // the totems rewrite nothing while this is on
    void play() { request_ |= kStart; }
    void halt() { request_ |= kStop; }
    void panic() { panic_ = true; }
    void setLookaheadMs(int ms) { lookahead_ = std::clamp(ms, 20, 200); }
    State state() const { return state_; }
    bool running() const { return state_ == State::Running; }
    double turnsAt(qint64 steadyNs) const;           // how far the floor has turned; 0 when stopped
    QList<Cue> takeCues();
    QList<Turned> takeTurned();
    int voices() const { return voices_; }
    quint64 dropped() const { return dropped_; }
    quint64 late() const { return late_; }

Q_SIGNALS:
    void stateChanged(const QString &fault);

protected:
    void run() override;

private:
    enum { kStart = 1, kStop = 2 };
    struct Floor { bool turning = false; qint64 fromNs = 0; double fromTurns = 0; int bpm = 120; };
    double turns(const Floor &, qint64 t) const;
    void advance(qint64 now);

    Registry registry_;
    std::unique_ptr<ScBackend> backend_;
    mutable QMutex lock_;                            // guards doc_, version_, freshAt_, floor_, cues_ and turned_
    std::shared_ptr<const Document> doc_;
    Floor floor_;
    int version_ = 0, freshAt_ = 0;
    QList<Cue> cues_;
    QList<Turned> turned_;
    std::atomic<int> request_{0}, voices_{0}, lookahead_{80};
    std::atomic<bool> panic_{false}, quit_{false}, hold_{false};
    std::atomic<quint64> dropped_{0}, late_{0};
    std::atomic<State> state_{State::Stopped};
    // Player thread only.
    qint64 horizon_ = 0, offsetNs_ = 0;
    bool opening_ = false;
    Ears ears_;
    Rewriter rewriter_;
    int followed_ = 0;                               // the version last played
};

// The plucks of a whole document between two moments of the floor, as notes. Shared by the player and the offline renderer.
struct Note { PlayEvent event; Cue cue; double when = 0; };                  // when: 0 to 1 of the way through
void notes(const Document &, double from, double to, bool opening, const Registry &, std::vector<Note> *out, Ears *ears = nullptr, std::vector<Asked> *asked = nullptr);     // ears: kept from one moment to the next, for gates. asked: what the totems want rewritten
// The same for a piece that rewrites itself: changes that are due, then the notes, then the changes they ask for. Says whether anything changed.
bool perform(Rewriter &, double from, double to, bool opening, const Registry &, std::vector<Note> *out, Ears *ears);

}
