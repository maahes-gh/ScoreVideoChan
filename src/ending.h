#pragma once
#include "opening.h"

// The end card after the music: words of thanks, with places for the videos and the button
// that YouTube lays over the last 5 to 20 seconds of a video.

const QList<Design> &endings(); // projects store the index, so new ones go to the end

// The texts that were entered, or the usual ones.
Ending wordsOf(const Ending &);
QJsonObject encodeEnding(const Ending &);
Ending decodeEnding(const QJsonObject &);

// Lets a Japanese text break between its phrases only, because a line that ends within a word
// is hard to read. The marks that do this cannot be seen.
QString phrased(const QString &);
