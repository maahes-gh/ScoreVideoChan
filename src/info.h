#pragma once
#include "stage.h"

// What is played, shown small in a corner of the picture: the title, the rehearsal mark, how
// much of the piece has passed, the time and the measure. It is no part of the score, in which
// nothing points at the music.

struct InfoLook {
    const char *japanese, *inEnglish;
    const char *about, *aboutInEnglish;
    int rows; // that the score leaves free for it, in a picture with 1080
};
// The first one is none. Projects store the index, so new ones go to the end.
const QList<InfoLook> &infos();
int rowsOf(const Info &);

// Everything that could be told at one moment
struct Told {
    QString title, credit;
    QStringList marks;    // the names of the parts
    QList<double> places; // where they begin, as parts of the whole
    int mark = -1;        // that of this moment
    double since = 1e9;   // seconds since it began
    double progress = 0;
    int passed = 0, lasts = 0;     // ms
    int measure = 0, measures = 0; // printed numbers
};
Told tell(const Assets &, const Plan &, int videoMs);

// The painter counts in pixels of a picture that is 1920 wide. It lies between two rows, and a
// share below 1 lets it fade.
void paint(QPainter &, const Info &, const Told &, const Tone &, const QColor &accent, int top,
           int bottom, double share);
// A small example for a list
QImage showInfo(const Info &, const Backdrop &, QSize, int ms);
inline constexpr int infoLoop = 6000;
