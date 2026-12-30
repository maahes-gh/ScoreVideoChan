#pragma once
#include "opening.h"

// The card at the end of a Short. YouTube has no end screen there, only a link to a related
// video at the lower left, so the card names the whole video and points at the link.

namespace Finales {
enum Name {
    None,
    Centred,
    Card,
    Framed,
    Left,
    Band,
    Marker,
    Split,
    Shapes,
    Vertical,
    Photograph,
    Ripples,
    Circle,
    Glow,
    Magazine
};
}
const QList<Design> &finales(); // projects store the index, so new ones go to the end

// The texts that were entered, or the usual ones.
Finale wordsOf(const Finale &);
// What it says and shows stays, how it looks comes from the second one.
Finale restyled(const Finale &finale, const Finale &look);
QJsonObject encodeFinale(const Finale &);
Finale decodeFinale(const QJsonObject &);

// One moment of the card on its background. The painter counts in pixels of a picture that
// is 1920 wide. The fonts are those of the Short, empty for those of the design, and the
// picture shows the whole video. Null leaves it out.
void paintFinale(QPainter &, TitleCard::Store &, const Finale &, const Wording &fonts, double seconds,
                 double lasts, const Tone &, const QColor &accent, const QImage &picture);
