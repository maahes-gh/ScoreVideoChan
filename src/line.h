#pragma once
#include "score.h"

// The score without its line breaks, see Unbroken in score.h.
// Takes the line and page breaks and the frames out of the notation, and what keeps measures
// together in a system. Breaks between sections stay, because they also change how it is played.
QByteArray withoutBreaks(const QByteArray &notation);
// Reads the pages on which there is room for all of it beside each other. They go with the
// same music as the score, or an error is thrown.
std::shared_ptr<const Unbroken> readLine(const Assets &, const QStringList &pages,
                                         const QString &positions, const QString &steps);
