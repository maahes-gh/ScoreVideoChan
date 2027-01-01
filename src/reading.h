#pragma once
#include "score.h"

// The steps of reading what the notation program writes, which the pages and the line share.
QByteArray readSmall(const QString &);
// What a file with the positions of the measures tells beside their places
struct Positions {
    QVector<QRectF> staves; // of every system
    QList<Run> runs;
    QList<int> beats;
    QList<Music::Bar> bars;
};
// Adds the systems and the measures.
Positions readPositions(Engraving &, const QString &file, int pages, QList<int> numbers);
// Makes the positions fit to pages with a coarser grid.
void fitPositions(Engraving &, QVector<QRectF> &staves, const QByteArray &firstPage);
QPointF startOfLine(const QString &points);
Drawn::Kind kindOf(const QString &cls);
