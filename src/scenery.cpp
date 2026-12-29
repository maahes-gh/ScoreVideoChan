// The quiet pictures on the backgrounds of the thumbnail. Each shows one thing at the
// right and leaves the left to the texts.
#include "motifs.h"
#include "parts.h"
#include <cmath>

using namespace Motifs;

// Three averages in both directions come close to the blur of a lens.
void Motifs::blur(QImage &image, int radius) {
    const auto pass = [radius](uchar *line, int count, qsizetype step) {
        QVarLengthArray<uchar, 1280> copy(count);
        for (int part = 0; part < 4; ++part) {
            for (int i = 0; i < count; ++i)
                copy[i] = line[i * step + part];
            int sum = copy[0] * (radius + 1);
            for (int i = 1; i <= radius; ++i)
                sum += copy[qMin(i, count - 1)];
            for (int i = 0; i < count; ++i) {
                line[i * step + part] = uchar((sum + radius) / (2 * radius + 1));
                sum += copy[qMin(i + radius + 1, count - 1)] - copy[qMax(i - radius, 0)];
            }
        }
    };
    const Rows lines(image);
    for (int time = 0; radius > 0 && time < 3; ++time) {
        inParts(0, image.height(), [&](int from, int to) {
            for (int y = from; y < to; ++y)
                pass(lines.first + y * lines.step, image.width(), 4);
        });
        inParts(0, image.width(), [&](int from, int to) {
            for (int x = from; x < to; ++x)
                pass(lines.first + x * 4, image.height(), lines.step);
        });
    }
}

QPainterPath Motifs::leaf(QPointF at, double turn, double length, double width) {
    const auto along = way(turn, length), side = way(turn + pi / 2, length * width);
    QPainterPath path(at);
    path.cubicTo(at + along * .25 + side, at + along * .7 + side * .8, at + along);
    path.cubicTo(at + along * .7 - side * .8, at + along * .25 - side, at);
    return path;
}

namespace {
// The sun through a window with two by three panes, on a wall
void paintWindow(QPainter &painter, const QList<QRgb> &paints) {
    const auto panes = [&](QPainter &p, double strength) {
        p.setTransform(QTransform(1, .2, -.42, 1, W * .66, -70), true);
        p.setBrush(faint(paints[0], strength));
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 2; ++column)
                p.drawRect(QRectF(column * 232, row * 218, 214, 200));
    };
    // The light comes from far away, so its edges are softer than its middle.
    soft(painter, 34, [&](QPainter &p) { panes(p, .4); });
    soft(painter, 7, [&](QPainter &p) { panes(p, .62); });
}

// The shadow of twigs. What is further from the wall is less clear.
void paintLeaves(QPainter &painter, const QList<QRgb> &paints) {
    struct Twig {
        QPointF from, over, to;
        int leaves;
        double length;
    };
    const auto draw = [&](QPainter &p, const QList<Twig> &twigs, double strength, quint32 seed) {
        QRandomGenerator dice(seed);
        QPainterPath all;
        all.setFillRule(Qt::WindingFill);
        for (const auto &twig : twigs) {
            QPainterPath stem(twig.from);
            stem.quadTo(twig.over, twig.to);
            QPainterPathStroker pen;
            pen.setWidth(5);
            all.addPath(pen.createStroke(stem));
            for (int i = 1; i <= twig.leaves; ++i) {
                const double part = double(i) / twig.leaves;
                const double along = -stem.angleAtPercent(part) * pi / 180;
                const double size =
                    twig.length * (1.15 - .55 * part) * (.85 + .3 * dice.generateDouble());
                const double open =
                    part >= 1 ? 0 : ((i % 2) ? 1 : -1) * (.75 + .3 * dice.generateDouble());
                all.addPath(leaf(stem.pointAtPercent(part), along + open, size));
            }
        }
        p.setBrush(faint(paints[0], strength));
        p.drawPath(all);
    };
    soft(painter, 26, [&](QPainter &p) {
        draw(p,
             {{{W * 1.05, H * .5}, {W * .86, H * .42}, {W * .62, H * .72}, 9, 190},
              {{W * .7, -60}, {W * .62, H * .1}, {W * .42, H * .2}, 7, 170}},
             .36, 4);
    });
    soft(painter, 7, [&](QPainter &p) {
        draw(p,
             {{{W * 1.04, -40}, {W * .86, H * .1}, {W * .64, H * .46}, 13, 150},
              {{W * 1.04, H * .3}, {W * .95, H * .5}, {W * .8, H * .92}, 11, 140}},
             .5, 9);
    });
}

// A ribbon of thin lines, like a tone that is drawn again and again
void paintRibbon(QPainter &painter, const QList<QRgb> &paints) {
    QLinearGradient colour(0, 0, W, 0);
    colour.setColorAt(0, faint(paints[0], 0));
    colour.setColorAt(.3, faint(paints[0], .3));
    colour.setColorAt(.75, faint(paints[1], .7));
    colour.setColorAt(1, faint(paints[1], .4));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QBrush(colour), 1.5));
    for (int i = 0; i < 44; ++i) {
        const double k = i / 43.;
        QPolygonF line;
        for (double x = -10; x <= W + 10; x += 8) {
            const double at = x / W, high = 40 + 210 * at * at;
            line << QPointF(x, H * (.6 - .16 * at) +
                                   high * std::sin(at * 6.4 + k * 1.5 + .4) * (1 - k * .8) +
                                   70 * (k - .5) * std::cos(at * 5 + 1));
        }
        painter.drawPolyline(line);
    }
    painter.setPen(Qt::NoPen);
}

// Ranges of hills in the mist, with the sun or the moon above them
void paintHills(QPainter &painter, const Mesh &mesh) {
    const QPointF at(W * .77, H * (mesh.dark ? .27 : .52)); // the sun has just risen
    if (mesh.dark) {
        glow(painter, at, 460, faint(mesh.paints[1], .12));
        glow(painter, at, 190, faint(mesh.paints[1], .16), .3);
    }
    soft(painter, mesh.dark ? 5 : 1, [&](QPainter &p) {
        p.setBrush(faint(mesh.paints[1], mesh.dark ? .7 : .62));
        p.drawEllipse(at, 84, 84);
    });
    for (int range = 0; range < 4; ++range) {
        const double base = H * (.6 + range * .115), high = 78 - range * 9.;
        QPainterPath ridge(QPointF(0, H));
        for (double x = 0; x <= W + 4; x += 4) {
            const double u = x / W * 6.2832;
            ridge.lineTo(x, base - high * (std::sin(u * (.8 + range * .23) + range * 2.1) * .75 +
                                           std::sin(u * 2.3 + range * 1.3) * .32 +
                                           std::sin(u * 5.9 + range * 4) * .1));
        }
        ridge.lineTo(W + 4, H);
        ridge.closeSubpath();
        // The mist lies in the valleys.
        QLinearGradient mist(0, base - high, 0, base + H * .2);
        const double strength = (mesh.dark ? .42 : .2) + range * (mesh.dark ? .13 : .07);
        mist.setColorAt(0, faint(mesh.paints[0], strength));
        mist.setColorAt(1, faint(mesh.paints[0], strength * .12));
        painter.setBrush(mist);
        painter.drawPath(ridge);
    }
}

// Quarters and halves of circles in two rows above the texts
void paintShapes(QPainter &painter, const QList<QRgb> &paints) {
    constexpr double cell = 160;
    enum Shape { Nothing, Quarter, Half, Disc };
    struct Tile {
        int shape, turn, paint, ground; // ground is -1 for none
    };
    static constexpr Tile tiles[2][8]{{{Quarter, 0, 1, -1},
                                       {Half, 3, 0, -1},
                                       {Nothing, 0, 0, -1},
                                       {Quarter, 2, 2, -1},
                                       {Disc, 0, 0, 3},
                                       {Quarter, 1, 1, -1},
                                       {Half, 0, 2, -1},
                                       {Quarter, 3, 0, 1}},
                                      {{Disc, 0, 2, -1},
                                       {Quarter, 2, 3, -1},
                                       {Half, 2, 1, 0},
                                       {Quarter, 0, 0, -1},
                                       {Quarter, 3, 1, -1},
                                       {Nothing, 0, 0, -1},
                                       {Quarter, 0, 3, -1},
                                       {Disc, 0, 0, 2}}};
    for (int row = 0; row < 2; ++row)
        for (int column = 0; column < 8; ++column) {
            const auto &tile = tiles[row][column];
            painter.save();
            painter.translate((column + .5) * cell, (row + .5) * cell);
            painter.rotate(tile.turn * 90);
            const QRectF box(-cell / 2, -cell / 2, cell, cell);
            if (tile.ground >= 0)
                painter.fillRect(box, QColor(paints[tile.ground]));
            painter.setBrush(QColor(paints[tile.paint]));
            if (tile.shape == Quarter)
                painter.drawPie(QRectF(-cell * 1.5, -cell / 2, cell * 2, cell * 2), 0, 90 * 16);
            else if (tile.shape == Half)
                painter.drawPie(QRectF(-cell / 2, 0, cell, cell), 0, 180 * 16);
            else if (tile.shape == Disc)
                painter.drawEllipse(QPointF(), cell * .32, cell * .32);
            painter.restore();
        }
}

// Round pieces of thin, coloured paper that lie on each other
void paintPaper(QPainter &painter, const QList<QRgb> &paints) {
    struct Piece {
        double x, y, radius;
        int paint;
    };
    painter.save();
    painter.setCompositionMode(QPainter::CompositionMode_Multiply);
    for (const auto &[x, y, radius, paint] :
         {Piece{.98, .8, 300, 0}, {.74, .14, 230, 1}, {1., .08, 190, 2}, {.52, .01, 60, 0}}) {
        painter.setBrush(QColor(paints[paint]));
        painter.drawEllipse(QPointF(x * W, y * H), radius, radius);
    }
    painter.restore();
}

// The keys of a piano in nearly one colour, seen from above
void paintKeys(QPainter &painter, const QList<QRgb> &paints) {
    constexpr double white = 142, deep = H * .6;
    for (int i = 0; i * white < W; ++i) {
        QLinearGradient face(0, 0, 0, H);
        face.setColorAt(0, faint(paints[0], .02));
        face.setColorAt(1, faint(paints[0], .08));
        painter.fillRect(QRectF(i * white + 2, 0, white - 4, H), face);
        painter.fillRect(QRectF(i * white + 2, 0, 1.5, H), faint(paints[0], .1));
    }
    const auto black = [&](QPainter &p, QPointF offset, double longer) {
        for (int i = 1; i * white < W + white; ++i)
            if (const int step = i % 7; step != 3 && step != 0) // two and three of them
                p.drawRoundedRect(QRectF(i * white - 42, -20, 84, deep + 20 + longer).translated(offset),
                                  7, 7);
    };
    soft(painter, 16, [&](QPainter &p) {
        p.setBrush(faint(0x000000, .3));
        black(p, {14, 0}, 16);
    });
    QLinearGradient body(0, 0, 0, deep);
    body.setColorAt(0, QColor(paints[1]));
    body.setColorAt(1, QColor(paints[2]));
    painter.setBrush(body);
    black(painter, {}, 0);
    painter.setBrush(faint(paints[0], .04));
    for (int i = 1; i * white < W + white; ++i)
        if (const int step = i % 7; step != 3 && step != 0)
            painter.drawRoundedRect(QRectF(i * white - 33, -20, 66, deep - 16), 5, 5);
}

// The strings of a grand piano, which cross each other
void paintStrings(QPainter &painter, const QList<QRgb> &paints) {
    painter.save();
    const auto set = [&](QPointF from, double turn, double gap, int count, double width,
                         double strength) {
        painter.save();
        painter.translate(from);
        painter.rotate(turn);
        for (int i = 0; i < count; ++i) {
            // The light runs across them.
            const double lit = 520 + 130 * std::sin(i * .35) + i * 9;
            QLinearGradient shine(-900, 0, 900 + lit, 0);
            shine.setColorAt(0, faint(paints[0], 0));
            shine.setColorAt(.55, faint(paints[0], strength * .45));
            shine.setColorAt(.68, faint(paints[1], strength));
            shine.setColorAt(.8, faint(paints[0], strength * .5));
            shine.setColorAt(1, faint(paints[0], strength * .15));
            painter.fillRect(QRectF(-900, i * gap, 2700, width), shine);
        }
        painter.restore();
    };
    set({W * .52, H * -.1}, 34, 15, 34, 1.4, .42);
    set({W * .4, H * 1.02}, -38, 27, 17, 3, .62);
    painter.restore();
}

// A record that is cut off by the right side
void paintRecord(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .9, H * .5);
    constexpr double edge = 450, label = 138;
    soft(painter, 30, [&](QPainter &p) {
        p.setBrush(faint(0x000000, .16));
        p.drawEllipse(at + QPointF(-6, 22), edge, edge);
    });
    painter.setBrush(QColor(paints[1]));
    painter.drawEllipse(at, edge, edge);
    // Light is reflected by the grooves in two opposite directions.
    QConicalGradient sheen(at, 128);
    for (const double turn : {0., .5}) {
        sheen.setColorAt(turn, faint(paints[2], .55));
        sheen.setColorAt(turn + .09, faint(paints[2], .1));
        sheen.setColorAt(turn + .25, faint(paints[2], 0));
        sheen.setColorAt(turn + .42, faint(paints[2], .12));
    }
    sheen.setColorAt(1, faint(paints[2], .55));
    painter.setBrush(sheen);
    painter.drawEllipse(at, edge - 5, edge - 5);
    painter.setBrush(Qt::NoBrush);
    QRandomGenerator dice(12);
    for (double radius = label + 22; radius < edge - 10; radius += 4.5) {
        const bool pause = std::fmod(radius, 83) < 5; // between two pieces
        painter.setPen(
            QPen(faint(0x000000, pause ? .09 : .02 + .04 * dice.generateDouble()), pause ? 4 : 1.6));
        painter.drawEllipse(at, radius, radius);
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(paints[0]));
    painter.drawEllipse(at, label, label);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(faint(paints[1], .6), 2));
    painter.drawEllipse(at, label * .8, label * .8);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(paints[1]));
    painter.drawEllipse(at, 9, 9);
}

// The sun above a sea without waves
void paintSunset(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .74, H * .34);
    constexpr double radius = 138, line = H * .54;
    glow(painter, at, 420, faint(paints[0], .3), .2);
    painter.save();
    painter.setClipRect(QRectF(0, 0, W, line));
    QLinearGradient disc(0, at.y() - radius, 0, at.y() + radius);
    disc.setColorAt(0, QColor(paints[0]));
    disc.setColorAt(1, QColor(paints[1]));
    painter.setBrush(disc);
    painter.drawEllipse(at, radius, radius);
    painter.restore();
    QLinearGradient sea(0, line, 0, H);
    sea.setColorAt(0, faint(paints[2], .45));
    sea.setColorAt(1, faint(paints[2], .7));
    painter.fillRect(QRectF(0, line, W, H - line), sea);
    for (int i = 0; i < 9; ++i) {
        const double y = line + 9 + i * 15 + i * i * 1.3;
        const double half = radius * (.92 - i * .07) * ((i % 2) ? .72 : 1);
        painter.setBrush(faint(paints[1], .62 - i * .062));
        painter.drawRoundedRect(QRectF(at.x() - half + (i % 3 - 1) * 12, y, half * 2, 4 + i * .3), 3, 3);
    }
}

// A lamp that hangs from the ceiling
void paintLamp(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .78, H * .31); // of the lower edge of its shade
    soft(painter, 46, [&](QPainter &p) {
        QLinearGradient light(0, at.y(), 0, H * 1.05);
        light.setColorAt(0, faint(paints[0], .85));
        light.setColorAt(1, faint(paints[0], .15));
        p.setBrush(light);
        p.drawPolygon(
            QPolygonF({at - QPointF(80, 0), at + QPointF(80, 0), {at.x() + 430, H}, {at.x() - 430, H}}));
    });
    glow(painter, at + QPointF(0, 14), 330, faint(paints[0], .4));
    painter.fillRect(QRectF(at.x() - 2, 0, 4, at.y() - 90), QColor(paints[1]));
    painter.setBrush(QColor(paints[0]));
    painter.drawEllipse(at + QPointF(0, 1), 34, 21);
    QPainterPath shade(at + QPointF(-104, 0));
    shade.cubicTo(at + QPointF(-98, -62), at + QPointF(-46, -78), at + QPointF(-17, -94));
    shade.lineTo(at + QPointF(17, -94));
    shade.cubicTo(at + QPointF(46, -78), at + QPointF(98, -62), at + QPointF(104, 0));
    shade.closeSubpath();
    QLinearGradient metal(at.x() - 104, 0, at.x() + 104, 0);
    metal.setColorAt(0, QColor(paints[1]));
    metal.setColorAt(.3, QColor(paints[2]));
    metal.setColorAt(.62, QColor(paints[1]));
    metal.setColorAt(1, QColor(paints[1]).darker(106));
    painter.setBrush(metal);
    painter.drawPath(shade);
    painter.fillRect(QRectF(at.x() - 104, at.y() - 2.5, 208, 3), faint(paints[0], .75));
}

// One bent tube of light, and what it throws on the wall
void paintTube(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .77, H * .35);
    constexpr double radius = 192;
    QConicalGradient colour(at, 40);
    colour.setColorAt(0, QColor(paints[0]));
    colour.setColorAt(.45, QColor(paints[1]));
    colour.setColorAt(.9, QColor(paints[1]));
    colour.setColorAt(1, QColor(paints[0]));
    const auto ring = [&](QPainter &p, const QBrush &brush, double width) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(brush, width, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(at.x() - radius, at.y() - radius, 2 * radius, 2 * radius), 62 * 16, 318 * 16);
        p.setPen(Qt::NoPen);
    };
    for (auto [spread, width, strength] : {std::tuple{70., 60., .26}, {18., 20., .24}}) {
        painter.setOpacity(strength);
        soft(painter, spread, [&, width = width](QPainter &p) { ring(p, colour, width); });
    }
    painter.setOpacity(1);
    ring(painter, colour, 6);
    ring(painter, faint(0xffffff, .6), 2.2);
}

// The light of a projector in a dark hall
void paintProjector(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * 1.03, H * .06);
    for (auto [spread, open, strength] : {std::tuple{30., 1., .2}, {16., .62, .16}})
        soft(painter, spread, [&, open = open, strength = strength](QPainter &p) {
            QRadialGradient light(at, W * .95);
            light.setColorAt(0, faint(paints[0], strength * 1.7));
            light.setColorAt(.3, faint(paints[0], strength));
            light.setColorAt(1, faint(paints[0], 0));
            p.setBrush(light);
            const double middle = 2.62, half = .27 * open; // in radians
            p.drawPolygon(
                QPolygonF({at, at + 1500 * QPointF(std::cos(middle - half), std::sin(middle - half)),
                           at + 1500 * QPointF(std::cos(middle + half), std::sin(middle + half))}));
        });
    glow(painter, at, 260, faint(paints[0], .3));
}

// Thin ink that was drawn once across wet paper
void paintWash(QPainter &painter, const QList<QRgb> &paints) {
    soft(painter, 54, [&](QPainter &p) {
        p.setBrush(faint(paints[0], .22));
        p.drawEllipse(QPointF(W * .86, H * .2), 330, 150);
        p.setBrush(faint(paints[0], .14));
        p.drawEllipse(QPointF(W * .58, H * .34), 260, 70);
    });
    soft(painter, 9, [&](QPainter &p) {
        QPainterPath stroke(QPointF(W * .5, H * .37));
        stroke.cubicTo(W * .66, H * .2, W * .8, H * .44, W * 1.02, H * .2);
        stroke.lineTo(W * 1.02, H * .3);
        stroke.cubicTo(W * .84, H * .5, W * .68, H * .3, W * .5, H * .37);
        p.setBrush(faint(paints[0], .22));
        p.drawPath(stroke);
    });
}

// A line from side to side with a ring that rests on it, like a note
void paintLine(QPainter &painter, const QList<QRgb> &paints) {
    constexpr double line = H * .5, radius = 62;
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(faint(paints[0], .7), 2));
    painter.drawLine(QPointF(Thumbnail::margin, line), QPointF(W - Thumbnail::margin, line));
    painter.drawEllipse(QPointF(W * .8, line - radius), radius, radius);
    painter.setPen(Qt::NoPen);
}

// Petals in the air, the larger ones out of focus
void paintPetals(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(21);
    const auto some = [&](QPainter &p, int count, double length, double strength) {
        for (int i = 0; i < count; ++i) {
            // They come from the upper right corner.
            const double far = std::sqrt(dice.generateDouble());
            const QPointF at(W * (1.02 - far * .62 * dice.generateDouble()),
                             H * (-.02 + far * .78 * dice.generateDouble()));
            const double size = length * (.7 + .6 * dice.generateDouble());
            QPainterPath petal(QPointF(0, 0));
            petal.cubicTo(size * .2, -size * .42, size * .8, -size * .4, size, -size * .1);
            petal.lineTo(size * .88, 0); // the notch at its end
            petal.lineTo(size, size * .1);
            petal.cubicTo(size * .8, size * .4, size * .2, size * .42, 0, 0);
            p.save();
            p.translate(at);
            p.rotate(360 * dice.generateDouble());
            p.scale(1, .55 + .45 * dice.generateDouble());
            p.setBrush(faint(paints[i % 2], strength));
            p.drawPath(petal);
            p.restore();
        }
    };
    soft(painter, 13, [&](QPainter &p) { some(p, 9, 130, .6); });
    soft(painter, 2, [&](QPainter &p) { some(p, 17, 46, .75); });
}

// Broad rays that fall from the upper right
void paintRays(QPainter &painter, const QList<QRgb> &paints) {
    for (auto [left, width, spread] : {std::tuple{.98, 190., 20.}, {.76, 96., 13.}, {.62, 44., 9.}})
        soft(painter, spread, [&, left = left, width = width](QPainter &p) {
            QLinearGradient light(0, 0, 0, H);
            light.setColorAt(0, faint(paints[0], .85));
            light.setColorAt(1, faint(paints[0], .1));
            p.setBrush(light);
            const double from = W * left, slope = 330;
            p.drawPolygon(QPolygonF({{from, -40},
                                     {from + width, -40},
                                     {from + width - slope, H + 40},
                                     {from - slope, H + 40}}));
        });
}

// Thin arcs around the upper right corner
void paintArcs(QPainter &painter, const QList<QRgb> &paints) {
    painter.setBrush(Qt::NoBrush);
    for (int i = 0; i < 15; ++i) {
        const double radius = 120 + i * 34;
        painter.setPen(QPen(faint(paints[0], .6 - i * .036), 1.8));
        painter.drawEllipse(QPointF(W * .97, H * .06), radius, radius);
    }
    painter.setPen(Qt::NoPen);
}

// One large disc that fades towards its lower edge
void paintDisc(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .76, H * .38);
    constexpr double radius = 205;
    QLinearGradient colour(0, at.y() - radius, 0, at.y() + radius);
    colour.setColorAt(0, faint(paints[0], .62));
    colour.setColorAt(1, faint(paints[0], .08));
    painter.setBrush(colour);
    painter.drawEllipse(at, radius, radius);
}

// The sun through a blind
void paintSlats(QPainter &painter, const QList<QRgb> &paints) {
    soft(painter, 6, [&](QPainter &p) {
        p.setTransform(QTransform(1, .12, -.3, 1, W * .62, -60), true);
        for (int i = 0; i < 13; ++i) {
            p.setBrush(faint(paints[0], .85 - i * .055));
            p.drawRect(QRectF(0, i * 47, 560, 27));
        }
    });
}

// The outlines of rings that lie on each other
void paintRings(QPainter &painter, const QList<QRgb> &paints) {
    struct Ring {
        double x, y, radius;
    };
    for (const auto &[x, y, radius] :
         {Ring{.86, .3, 190}, {.7, .2, 112}, {.96, .66, 132}, {.6, .4, 44}, {.77, .56, 66}}) {
        painter.setPen(QPen(faint(paints[0], .5), 2));
        painter.setBrush(faint(paints[0], .06));
        painter.drawEllipse(QPointF(x * W, y * H), radius, radius);
    }
    painter.setPen(Qt::NoPen);
}

// What rises from a cup below the picture
void paintSteam(QPainter &painter, const QList<QRgb> &paints) {
    for (auto [left, width, spread, strength] :
         {std::tuple{.8, 74., 20., .8}, {.88, 40., 12., .7}, {.73, 26., 10., .6}})
        soft(painter, spread, [&, left = left, width = width, strength = strength](QPainter &p) {
            QLinearGradient fades(0, 0, 0, H);
            fades.setColorAt(0, faint(paints[0], 0));
            fades.setColorAt(.4, faint(paints[0], strength));
            fades.setColorAt(1, faint(paints[0], strength * .4));
            const double x = W * left;
            QPainterPath way(QPointF(x, H * 1.05));
            way.cubicTo(x - 130, H * .8, x + 150, H * .62, x + 10, H * .4);
            way.cubicTo(x - 90, H * .24, x + 70, H * .14, x + 20, -30);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(fades, width, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(way);
        });
}

// Small clouds with a flat lower side
void paintClouds(QPainter &painter, const QList<QRgb> &paints) {
    struct Cloud {
        double x, y, size, spread;
    };
    for (const auto &[x, y, size, spread] :
         {Cloud{.84, .3, 1.25, 11.}, {.57, .15, .62, 9.}, {1., .62, .8, 13.}})
        soft(painter, spread, [&, x = x, y = y, size = size](QPainter &p) {
            QPainterPath cloud;
            cloud.setFillRule(Qt::WindingFill);
            const auto puff = [&](double dx, double dy, double radius) {
                cloud.addEllipse(QPointF(dx, dy), radius, radius);
            };
            puff(-118, 4, 46);
            puff(-52, -34, 72);
            puff(34, -52, 88);
            puff(112, -8, 58);
            cloud.addRoundedRect(QRectF(-168, 0, 344, 52), 26, 26);
            p.translate(x * W, y * H);
            p.scale(size, size);
            p.setBrush(faint(paints[0], .85));
            p.drawPath(cloud);
        });
}

// Rows of firs, each closer than the one behind it
void paintWoods(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(31);
    for (int row = 0; row < 3; ++row) {
        const double ground = H * (.44 + row * .15), size = 120 + row * 44;
        soft(painter, 5 - row * 1.5, [&](QPainter &p) {
            QLinearGradient mist(0, ground - size * 1.3, 0, ground + H * .1);
            mist.setColorAt(0, faint(paints[0], .22 + row * .07));
            mist.setColorAt(1, faint(paints[0], .02));
            p.setBrush(mist);
            QPainterPath firs;
            firs.setFillRule(Qt::WindingFill);
            for (double x = -20; x < W + 40; x += size * (.26 + .3 * dice.generateDouble())) {
                const double high = size * (.65 + .6 * dice.generateDouble());
                QPolygonF fir{{x, ground - high}};
                for (int side : {1, -1}) // down one side and up the other
                    for (int i = 0; i < 4; ++i) {
                        const int step = side > 0 ? i : 3 - i;
                        const double y = ground - high + high * (step + 1) / 4;
                        const double wide = high * .2 * (step + 1) / 4;
                        const QPointF tip(x + side * wide, y), inner(x + side * wide * .55, y - 3);
                        fir << (side > 0 ? tip : inner) << (side > 0 ? inner : tip);
                    }
                QPainterPath one;
                one.addPolygon(fir);
                one.closeSubpath();
                firs.addPath(one);
            }
            firs.addRect(QRectF(-20, ground - 4, W + 60, H * .12));
            p.drawPath(firs);
        });
    }
}

// Thin waves that run out on the sand
void paintShore(QPainter &painter, const QList<QRgb> &paints) {
    const auto edge = [](double x, int wave) {
        const double u = x / W;
        return H * (.3 + wave * .13 - u * .16) + 20 * std::sin(u * 7 + wave * 1.9) +
               9 * std::sin(u * 17 + wave);
    };
    for (int wave = 0; wave < 3; ++wave) {
        QPainterPath water(QPointF(0, -20)), foam;
        for (double x = 0; x <= W + 8; x += 8) {
            const QPointF at(x, edge(x, wave));
            water.lineTo(at);
            x > 0 ? foam.lineTo(at) : foam.moveTo(at);
        }
        water.lineTo(W + 8, -20);
        water.closeSubpath();
        painter.setBrush(faint(paints[1], .17));
        painter.drawPath(water);
        soft(painter, 3, [&](QPainter &p) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(faint(paints[0], .9), 9 - wave));
            p.drawPath(foam);
        });
    }
}

// Rings on the water where drops have fallen
void paintRipples(QPainter &painter, const QList<QRgb> &paints) {
    struct Drop {
        double x, y, size;
        int rings;
    };
    painter.setBrush(Qt::NoBrush);
    for (const auto &[x, y, size, rings] : {Drop{.8, .36, 250, 5},
                                            {.56, .16, 120, 3},
                                            {.98, .72, 150, 3},
                                            {.62, .5, 60, 2},
                                            {.95, .1, 80, 2}})
        for (int ring = 1; ring <= rings; ++ring) {
            const double part = double(ring) / rings;
            painter.setPen(QPen(faint(paints[0], .55 * (1.15 - part)), 2.2));
            painter.drawEllipse(QPointF(x * W, y * H), size * part, size * part * .36);
        }
    painter.setPen(Qt::NoPen);
}

// Large, slow flakes
void paintFlakes(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(17);
    for (auto [count, size, spread] : {std::tuple{16, 34., 12.}, {34, 13., 4.}, {60, 5., 1.}})
        soft(painter, spread, [&, count = count, size = size](QPainter &p) {
            for (int i = 0; i < count; ++i) {
                const QPointF at(W * dice.generateDouble(), H * dice.generateDouble());
                const double radius = size * (.6 + .7 * dice.generateDouble());
                p.setBrush(faint(paints[0], .65 + .35 * dice.generateDouble()));
                p.drawEllipse(at, radius, radius);
            }
        });
}

// A few stars that are joined by thin lines
void paintConstellation(QPainter &painter, const QList<QRgb> &paints) {
    static constexpr std::array<std::array<double, 3>, 8> stars{{{.55, .3, 4},
                                                                 {.63, .2, 5},
                                                                 {.7, .27, 4},
                                                                 {.79, .16, 6},
                                                                 {.86, .3, 5},
                                                                 {.8, .44, 4},
                                                                 {.93, .47, 5},
                                                                 {.95, .2, 4}}};
    static constexpr std::array<std::array<size_t, 2>, 7> lines{
        {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {4, 6}, {3, 7}}};
    const auto place = [](size_t i) { return QPointF(stars[i][0] * W, stars[i][1] * H); };
    painter.setPen(QPen(faint(paints[0], .3), 1.5));
    for (const auto &[from, to] : lines)
        painter.drawLine(place(from), place(to));
    painter.setPen(Qt::NoPen);
    for (size_t i = 0; i < stars.size(); ++i) {
        glow(painter, place(i), stars[i][2] * 5, faint(paints[0], .22));
        painter.setBrush(faint(paints[0], .85));
        painter.drawEllipse(place(i), stars[i][2], stars[i][2]);
    }
    QRandomGenerator dice(8);
    for (int i = 0; i < 70; ++i) {
        const QPointF at(W * dice.generateDouble(), H * .8 * dice.generateDouble());
        painter.setBrush(faint(paints[0], .12 + .3 * dice.generateDouble()));
        painter.drawEllipse(at, 1.6, 1.6);
    }
}

// A trace of grain, as on a print. It also hides steps between dark colours.
void paintGrain(QPainter &painter) {
    static const QImage grain = [] {
        QImage image(256, 256, QImage::Format_ARGB32_Premultiplied);
        QRandomGenerator dice(2);
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const int strength = int(9 * dice.generateDouble());
                const int part = dice.bounded(2) ? strength : 0;
                reinterpret_cast<QRgb *>(image.scanLine(y))[x] = qRgba(part, part, part, strength);
            }
        return image;
    }();
    painter.save();
    painter.resetTransform();
    painter.fillRect(QRect(0, 0, painter.device()->width(), painter.device()->height()), QBrush(grain));
    painter.restore();
}
} // namespace

void paintScenery(QPainter &painter, const Mesh &mesh) {
    static const QHash<Motif, Paint> all{{Motif::Window, paintWindow},
                                         {Motif::Leaves, paintLeaves},
                                         {Motif::Ribbon, paintRibbon},
                                         {Motif::Shapes, paintShapes},
                                         {Motif::Paper, paintPaper},
                                         {Motif::Keys, paintKeys},
                                         {Motif::Strings, paintStrings},
                                         {Motif::Record, paintRecord},
                                         {Motif::Sunset, paintSunset},
                                         {Motif::Lamp, paintLamp},
                                         {Motif::Tube, paintTube},
                                         {Motif::Projector, paintProjector},
                                         {Motif::Wash, paintWash},
                                         {Motif::Line, paintLine},
                                         {Motif::Petals, paintPetals},
                                         {Motif::Rays, paintRays},
                                         {Motif::Arcs, paintArcs},
                                         {Motif::Disc, paintDisc},
                                         {Motif::Slats, paintSlats},
                                         {Motif::Rings, paintRings},
                                         {Motif::Steam, paintSteam},
                                         {Motif::Clouds, paintClouds},
                                         {Motif::Woods, paintWoods},
                                         {Motif::Shore, paintShore},
                                         {Motif::Ripples, paintRipples},
                                         {Motif::Flakes, paintFlakes},
                                         {Motif::Constellation, paintConstellation}};
    if (mesh.motif == Motif::Hills)
        paintHills(painter, mesh);
    else if (const auto paint = all.value(mesh.motif, vignette(mesh.motif)))
        paint(painter, mesh.paints);
    else if (const auto shape = abstraction(mesh.motif))
        shape(painter, mesh.paints);
    else
        return;
    paintGrain(painter);
}
