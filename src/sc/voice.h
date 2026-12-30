// One note on its way to the sound server, and the two places it can go. Taken from Totems.
#pragma once
#include "sc/clock.h"
#include "sc/registry.h"
#include <vector>

namespace turnings {

namespace limits { inline constexpr int voices = 64; }

struct PlayEvent {
    InstrumentPtr instrument;
    std::vector<double> controls;   // one per instrument control, defaults filled in, clamped
    double control(const QString &key) const;
};

// Where notes go. Lives on the player thread.
class Backend {
public:
    virtual ~Backend() = default;
    virtual void open() {}
    virtual void close() {}
    virtual void pump(qint64 nowNs) = 0;                     // service I/O; must not block
    virtual bool ready() const = 0;
    virtual bool idle() const = 0;                           // nothing left over from the last stop
    virtual QString fault() const { return {}; }             // non-empty: playback must end
    // Returns which events were given a voice, in order.
    virtual std::vector<bool> dispatch(const std::vector<PlayEvent> &, qint64 onsetNs, qint64 systemOffsetNs, qint64 nowNs) = 0;
    virtual void stop(qint64 nowNs) = 0;
    virtual void panic(qint64 nowNs) = 0;
    virtual int voices() const = 0;
    virtual quint64 dropped() const = 0;
};

// Same limits as the server backend, with lifetimes taken from the declared duration.
class SilentBackend final : public Backend {
public:
    void pump(qint64 now) override;
    bool ready() const override { return true; }
    bool idle() const override { return true; }
    std::vector<bool> dispatch(const std::vector<PlayEvent> &, qint64, qint64, qint64) override;
    void stop(qint64) override { ends_.clear(); }
    void panic(qint64) override { ends_.clear(); }
    int voices() const override { return int(ends_.size()); }
    quint64 dropped() const override { return dropped_; }
private:
    std::vector<qint64> ends_;
    quint64 dropped_ = 0;
};

}
