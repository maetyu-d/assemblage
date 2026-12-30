// Where the time comes from, and how it is written for the sound server. Taken from Totems.
#pragma once
#include <QtGlobal>

namespace turnings {

// Injected so tests can run without waiting.
struct TimeSource {
    virtual ~TimeSource() = default;
    virtual qint64 steadyNs() = 0;
    virtual qint64 systemNs() = 0;        // Unix epoch
};
TimeSource &realTime();
void replaceRealTime(TimeSource *);       // for tools that film: before anything has asked for the time

// Seconds since 1900 in the high word, binary fraction in the low word; wraps modulo 2^32 seconds.
quint64 ntpFromUnixNs(qint64 unixNs);

}
