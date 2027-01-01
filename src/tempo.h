#pragma once
#include "score.h"

// Finds where the measures of a score are in audio whose tempo wanders, and moves everything
// that the score tells to these times. The audio itself stays as it is.

struct Trail {
    Timing timing;    // times of the reference and where the same is heard in the other audio
    double score = 0; // how much both have in common along the way, 1 for the same sound
    // Measured with seven pieces in another sound with a tempo that is up to twice as fast or as
    // slow: the same piece has .855 or more, another one .79 or less.
    static constexpr double enough = .82;
};
// Looks for these times in ms, which have to rise. Those that are not certain are left out.
Trail trace(const QVector<qint16> &reference, const QVector<qint16> &other, int rate,
            const QList<int> &times, const Progress &);

// The same score with all of its times moved, or the original for no timing. The files and notes
// that were added to one of them belong to both.
Data retimed(const Data &, const Timing &);
void addSound(Assets &, const QString &file, const QString &wav);
void addNotes(Assets &, const QString &file, const QList<Note> &);
// What the keys play: the notes of the score or of the chosen file, which has its own times.
QList<Note> notesOf(const Assets &, const Piano &);
// Keyframes, appearances and parts stay at the same place of the music, which begins after the
// title.
Edit retimed(Edit, const Timing &, int intro);
// Back to the audio that was made from the score
void dropAudio(Edit &, int intro);
