// Reading the head of a sound file, and putting it right in one whose writer was stopped short.
#pragma once
#include <QString>
#include <optional>

namespace turnings {

struct Wav {
    int channels = 0, rate = 0, bits = 0;
    qint64 start = 0, bytes = 0;            // where the sound is in the file
    double seconds() const { return rate && channels && bits ? double(bytes) / (double(rate) * channels * (bits / 8)) : 0; }
};
std::optional<Wav> readWav(const QString &path);
// The lengths in the head are written last. If they were not, they are set from what is there. Says whether it is a sound file with something in it.
bool mendWav(const QString &path);

}
