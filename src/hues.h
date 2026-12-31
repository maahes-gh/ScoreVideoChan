#pragma once
#include <QColor>

// The colours of the windows. Gold leads. Its complement is blue, but the two hues beside
// blue go with it instead: a split-complementary scheme, the Y template of Cohen-Or et al.,
// "Color Harmonization" (2006). The hues are degrees of OKLCH, in which another hue does
// not change how light a colour looks. No picture or video contains these colours.
struct Hues {
    static constexpr double lead = 84, sky = lead + 150, wisteria = lead + 210;
    QColor base, surface;                                // the window, and what lies on it
    QColor ink, second, muted;                           // text, the less it matters the weaker
    QColor gold, onGold;                                 // what to look at first, and text on it
    QColor sign;                                         // gold for text and small marks
    QColor chosen;                                       // sky: what is chosen, and going on
    QColor silence;                                      // wisteria: where there is no music
    QColor upperLeft, upperRight, lowerLeft, lowerRight; // of the light behind everything
    static const Hues &of(bool dark);
};
