#pragma once
#include "thumbnail.h"
#include <QTextLayout>

// Blurred by shrinking and enlarging.
QImage blurred(const QImage &, double radius);
// The shape of a layer in one colour, blurred.
QImage shadowOf(QImage layer, const QColor &, double blur);
QImage emptyLayer(QSize);

// The fonts for Japanese and for Western letters in one size.
struct Fonts {
    explicit Fonts(const Wording &);
    QFont japanese, latin;

    void setSize(int size) {
        japanese.setPixelSize(size);
        latin.setPixelSize(size);
    }
    double ascent() const {
        return qMax(QFontMetricsF(japanese).ascent(), QFontMetricsF(latin).ascent());
    }
    double height() const {
        return ascent() + qMax(QFontMetricsF(japanese).descent(), QFontMetricsF(latin).descent());
    }
    // Says which font each part of the text takes.
    QList<QTextLayout::FormatRange> parts(const QString &) const;
};

// One line of a text and what its letters cover, seen from its left end and the
// upper edge of the line. Fonts leave a different space beside each letter, so
// only this makes texts of different sizes start at the same place.
struct Line {
    std::unique_ptr<QTextLayout> layout;
    QRectF ink;
};
struct Text {
    std::vector<Line> lines;
    double ascent = 0, height = 0; // of one line
    Thumbnail::Spot spot;
};
// In the usual size times zoom, or smaller until two lines of this width are enough.
Text setText(const QString &words, const Fonts &, int usual, int zoom, int align, int width);
// With more pixels for every one that was counted with, if "fine" is more than 1
QImage textLayer(const std::array<Text, 2> &, const QColor &ink, QSize, double fine = 1);
void paintText(QPainter &, const QImage &text, const QColor &paper, double halo, double fine = 1);
void addFonts(); // those that come with the program
