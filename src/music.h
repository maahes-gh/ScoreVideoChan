#pragma once
#include <QtCore>
#include <optional>

// What the score says beside its notes, in the order in which it is played. The
// times are in ms from the beginning of the music.
struct Music {
    struct Bar {
        int ms;
        int index;  // of the measure in the score, a repeated one has the same
        int number; // as printed, 0 if it is not counted
    };
    struct Mark { // a rehearsal mark
        int ms;
        QString text;
    };
    struct Key {
        int ms;
        int fifths; // sharps, or flats if it is negative
    };
    QList<Bar> bars; // never empty after a score was read
    QList<Mark> marks;
    QList<Key> keys;
    QList<QPointF> loudness; // ms and -1 (very soft) to 1 (very loud), in between it is even
    QStringList times;       // time signatures
    QList<double> tempi;     // quarter notes in a minute
    QString subtitle, lyricist, composer, arranger;

    // Both change gently around the place where the score has a sign.
    double loudnessAt(double ms) const;
    double turnAt(double ms) const; // fifths from the first key, the shorter way round
    int barAt(int ms) const;        // index in bars
    // The first bar with this number from another one on, or -1. A number inside a rest
    // that takes several measures finds that rest.
    int find(int number, int from = 0) const;
    int lowest() const, highest() const; // of the numbers
};

// Adds what a MusicXML file tells to the bars. Leaves everything else empty if the file
// does not have the same measures. The score itself, as in a .mscx file, also has the
// rehearsal marks that are hidden.
void readMusic(Music &, const QString &file, int measures, const QByteArray &score = {});
// "ト長調", or both names of the signature if the notes do not decide it.
QString keyName(int fifths, std::optional<bool> minor);
struct Note;
// Whether the notes from one time to another suit minor better than the major key with the
// same signature. Nothing without enough notes.
std::optional<bool> soundsMinor(const QList<Note> &, int fifths, int from, int to);
