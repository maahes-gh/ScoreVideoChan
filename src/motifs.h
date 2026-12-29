#pragma once
#include "thumbnail.h"
#include <QPainterPath>
#include <numbers>

// Parts that the pictures on the backgrounds of the thumbnail share. Lengths are in
// pixels of the whole thumbnail, whatever size is drawn.
namespace Motifs {
constexpr double W = Thumbnail::size.width(), H = Thumbnail::size.height();
constexpr double pi = std::numbers::pi;

QColor faint(QRgb colour, double strength);
void glow(QPainter &, QPointF at, double radius, const QColor &, double solid = 0);
void blur(QImage &, int radius);
// The turn is in radians, the width a part of the length on either side.
QPainterPath leaf(QPointF at, double turn, double length, double width = .3);
inline QPointF way(double turn, double length) {
    return {std::cos(turn) * length, std::sin(turn) * length};
}

// Paints something out of focus. The spread is the standard deviation.
template <class F> void soft(QPainter &painter, double spread, F draw) {
    // What is blurred needs fewer pixels, and a small picture even less.
    const int part = qBound(2, int(W / painter.device()->width()), 8);
    QImage layer(int(W) / part, int(H) / part, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    QPainter inner(&layer);
    inner.setRenderHint(QPainter::Antialiasing);
    inner.setPen(Qt::NoPen);
    inner.scale(1. / part, 1. / part);
    draw(inner);
    inner.end();
    blur(layer, qRound(spread / part));
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(0, 0, W, H), layer);
    painter.restore();
}

// Paints around a point, turned by degrees. A length of 1 becomes the size.
template <class F> void placed(QPainter &painter, QPointF at, double turn, double size, F draw) {
    painter.save();
    painter.translate(at);
    painter.rotate(turn);
    painter.scale(size, size);
    draw();
    painter.restore();
}

using Paint = void (*)(QPainter &, const QList<QRgb> &);
Paint vignette(Motif);    // null for those of other files
Paint abstraction(Motif); // the same
} // namespace Motifs

// The quiet pictures: one thing on a calm wall, and room for the texts on the left.
void paintScenery(QPainter &, const Mesh &);
