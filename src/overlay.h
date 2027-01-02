#pragma once
#include "score.h"
#include <QImage>

// An image of the user that lies over the background and under the score.

// How its colours meet those below. Projects store the index, so new ones go to the end.
struct Blend {
    enum Kind { Normal, Tinted, Soft, Contrast, Multiply, Screen, Darken, Lighten, Colour };
    const char *japanese, *inEnglish;
    const char *about, *aboutInEnglish;
};
const QList<Blend> &blends();

// Puts it on a picture of any size and throws if it cannot be read.
void lay(QImage &ground, const Overlay &);
