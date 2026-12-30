#include "sc/voice.h"
#include <cmath>
#include <limits>

namespace turnings {

double PlayEvent::control(const QString &key) const {
    const int i = instrument ? instrument->controlIndex(key) : -1;
    return i < 0 || size_t(i) >= controls.size() ? std::numeric_limits<double>::quiet_NaN() : controls[size_t(i)];
}

void SilentBackend::pump(qint64 now) { std::erase_if(ends_, [now](qint64 e) { return e <= now; }); }

std::vector<bool> SilentBackend::dispatch(const std::vector<PlayEvent> &events, qint64 onset, qint64, qint64) {
    std::vector<bool> ok;
    for (const PlayEvent &e : events) {
        if (ends_.size() >= size_t(limits::voices)) { ++dropped_; ok.push_back(false); continue; }
        const double dur = e.control(QStringLiteral("dur"));
        ends_.push_back(onset + qint64((std::isnan(dur) ? e.instrument->maxLifetime : dur) * 1e9));
        ok.push_back(true);
    }
    return ok;
}

}
