#pragma once
#include "score.h"

// How one screen gives way to the next: a cut, a fade, along the brightness of an image, or
// with both screens on the move.

struct Travel {
    const char *japanese, *inEnglish;
    const char *about, *aboutInEnglish;
};
// The first one is none. Projects store the index, so new ones go to the end.
const QList<Travel> &travels();

class Passage {
  public:
    // "way" and "mask" have to outlive it. The mask is as large as the screens and only
    // used if the settings name an image. What is below the first rows, the piano, stays.
    Passage(const Crossing &way, const QImage &mask, double progress, int rows);
    // Turns the next screen into the one of this moment. Notes are ink on white paper,
    // pictures lie on nothing.
    void draw(QImage &next, const QImage &previous) const;
    // The same for complete pictures, of which one takes the place of the other. Where only
    // the score moves, they fade.
    void drawWhole(QImage &next, const QImage &previous) const;
    // Whether the screens float one after the other, with gaps through which one sees what
    // lies behind them.
    bool floats() const;
    // The plain sheets that run ahead of the new screen, over everything else.
    bool sheets() const { return way.sheets && !way.travel && !way.maskPath.isEmpty(); }
    void drawSheets(QImage &over, const QColor &paper, const QColor &accent) const;

  private:
    double paced(double part) const;
    void fade(QImage &next, const QImage &previous, int from) const;
    void wipe(QImage &next, const QImage &previous) const;
    void travel(QImage &next, const QImage &previous, bool whole) const;
    double head(int sheet) const; // how far it has got, 0 is the screen behind all of them
    const Crossing &way;
    const QImage &mask;
    const double progress;
    const int rows;
};

// How the transition of some settings looks between two small screens, for a list. The time
// goes around in a loop, and a negative one shows its middle. Throws if the image is bad.
QImage showPassage(const Crossing &look, QSize, int ms);
inline constexpr int passageLasts = 900, passageLoop = 2100;
