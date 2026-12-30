#pragma once
#include "score.h"
// Decides which system every mark on a page belongs to and stores the
// resulting bounds (and a mask where two systems overlap vertically). The elements are told
// their systems.
struct Marks {
    QList<QRectF> pageTexts; // titles and page numbers, never part of a system
    QList<QRectF> words;     // multi-letter marks that must not be split
    QList<QLineF> links;     // joins the text, line and hook of one spanner
};
void assignInk(Assets &, int page, QSvgRenderer &, const QList<QRectF> &staves, const Marks &,
               QList<Drawn> &);
