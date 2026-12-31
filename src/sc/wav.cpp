#include "sc/wav.h"
#include <QFile>
#include <QtEndian>
#include <algorithm>

namespace turnings {

static quint32 u32(const QByteArray &b, qsizetype at) { return qFromLittleEndian<quint32>(b.constData() + at); }
static quint16 u16(const QByteArray &b, qsizetype at) { return qFromLittleEndian<quint16>(b.constData() + at); }

// Also where the length of the sound is written.
static std::optional<Wav> head(QFile &f, qint64 *lengthAt) {
    const QByteArray riff = f.read(12);
    if (riff.size() < 12 || !riff.startsWith("RIFF") || riff.mid(8, 4) != "WAVE") return {};
    Wav w;
    for (qint64 at = 12; f.seek(at);) {
        const QByteArray h = f.read(8);
        if (h.size() < 8) return {};
        const quint32 size = u32(h, 4);
        if (h.startsWith("fmt ")) {
            const QByteArray b = f.read(16);
            if (b.size() < 16) return {};
            w.channels = u16(b, 2);
            w.rate = int(u32(b, 4));
            w.bits = u16(b, 14);
        } else if (h.startsWith("data")) {
            if (!w.channels || !w.rate || w.bits < 8) return {};
            w.start = at + 8;
            w.bytes = size;
            *lengthAt = at + 4;
            return w;
        }
        at += 8 + qint64(size) + (size & 1);
    }
    return {};
}

std::optional<Wav> readWav(const QString &path) {
    QFile f(path);
    qint64 at = 0;
    return f.open(QIODevice::ReadOnly) ? head(f, &at) : std::nullopt;
}

bool mendWav(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadWrite)) return false;
    qint64 at = 0;
    const auto w = head(f, &at);
    if (!w) return false;
    const qint64 frame = qint64(w->channels) * (w->bits / 8), there = std::min<qint64>((f.size() - w->start) / frame * frame, 0xffffff00);
    if (w->bytes > 0 && w->start + w->bytes <= f.size() && f.size() - w->start - w->bytes < 4096) return true;      // as it should be, but for what may follow the sound
    const auto put = [&](qint64 to, qint64 value) { char b[4]; qToLittleEndian(quint32(value), b); return f.seek(to) && f.write(b, 4) == 4; };
    return there > 0 && put(at, there) && put(4, w->start + there - 8);
}

}
