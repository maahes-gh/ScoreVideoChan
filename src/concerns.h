#pragma once
#include "thumbnail.h"

// What would be a pity to find only in the finished video.
struct Concern {
    enum Kind { Cut, Silence, Covered, Outside, Coarse };
    Kind kind;
    int ms; // of the video, where it can be seen or heard first
    QString text;
};
// Looks through the part of the video that this plan shows. It reads the sound from the disk.
QList<Concern> concernsOf(const Assets &, const Plan &);
// The same for a Short. The spots are those of its texts and its video.
QList<Concern> concernsOf(const Assets &, const Plan &, const Shorts &, const Thumbnail::Spots &);

// How loud a WAV file is in the ms before this time, against its loud passages in decibels. It
// is null for a file that cannot be read, and -100 for silence and behind the end.
std::optional<double> levelBefore(const QString &wav, int ms);
