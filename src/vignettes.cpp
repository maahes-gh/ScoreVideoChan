// More quiet pictures for the backgrounds of the thumbnail: plants and weather through
// the year, places, things that go with a kind of music, and lights at night.
#include "motifs.h"
#include <cmath>

using namespace Motifs;

namespace {
QPen line(QRgb colour, double strength, double width) {
    return QPen(faint(colour, strength), width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

// A ball with its light at the upper left
void ball(QPainter &painter, QPointF at, double radius, QRgb colour, double strength) {
    QRadialGradient shade(at, radius, at - QPointF(radius, radius) * .38);
    shade.setColorAt(0, faint(0xffffff, strength));
    shade.setColorAt(.45, faint(colour, strength * .8));
    shade.setColorAt(1, faint(colour, strength));
    painter.setBrush(shade);
    painter.drawEllipse(at, radius, radius);
}

// All that lies below a line across the whole picture, which is told by its heights
template <class F> QPainterPath ground(F height) {
    QPainterPath path(QPointF(0, H));
    for (double x = 0; x <= W + 8; x += 8)
        path.lineTo(x, height(x));
    path.lineTo(W + 8, H);
    path.closeSubpath();
    return path;
}

// ------------------------------------------------------------ Pale colours

// Broad waves, one behind the other
void paintSwell(QPainter &painter, const QList<QRgb> &paints) {
    for (int i = 0; i < 5; ++i) {
        painter.setBrush(faint(paints[0], .13 + i * .02));
        painter.drawPath(ground([i](double x) {
            return H * (.68 + i * .08) - x * .2 - 38 * std::sin(x / W * (5 + i) + i * 1.8);
        }));
    }
}

// The fan of a scallop
void paintShell(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF hinge(W * .8, H * .74);
    constexpr int ribs = 13;
    constexpr double from = -pi * .9, step = pi * .8 / ribs;
    const auto edge = [&](double i) { return 400 * (.8 + .2 * std::sin(pi * i / ribs)); };
    for (int i = 0; i < ribs; ++i) {
        const double a = from + i * step;
        QPainterPath rib(hinge);
        rib.lineTo(hinge + way(a, edge(i)));
        rib.quadTo(hinge + way(a + step / 2, edge(i + .5) * 1.1), hinge + way(a + step, edge(i + 1)));
        rib.closeSubpath();
        QRadialGradient colour(hinge, 420);
        colour.setColorAt(0, faint(paints[0], .75));
        colour.setColorAt(1, faint(paints[i % 2], .42));
        painter.setBrush(colour);
        painter.drawPath(rib);
    }
    painter.setBrush(Qt::NoBrush);
    for (double part : {.45, .66, .84}) { // it grew year by year
        QPainterPath ring;
        for (int i = 0; i <= ribs * 4; ++i) {
            const auto at = hinge + way(from + i * step / 4, edge(i / 4.) * part);
            i ? ring.lineTo(at) : ring.moveTo(at);
        }
        painter.setPen(line(0xffffff, .55, 3));
        painter.drawPath(ring);
    }
}

void paintBamboo(QPainter &painter, const QList<QRgb> &paints) {
    const auto stalk = [&](QPainter &p, double x, double width, double strength, double first) {
        QLinearGradient round(x, 0, x + width, 0);
        round.setColorAt(0, faint(paints[0], strength));
        round.setColorAt(.35, faint(paints[0], strength * .45));
        round.setColorAt(1, faint(paints[0], strength));
        p.setBrush(round);
        for (double y = first; y < H; y += 190)
            p.drawRoundedRect(QRectF(x, y, width, 184), 5, 5);
    };
    soft(painter, 9, [&](QPainter &p) {
        stalk(p, W * .64, 26, .34, -90);
        stalk(p, W * .93, 30, .34, -40);
    });
    soft(painter, 1, [&](QPainter &p) {
        stalk(p, W * .74, 40, .55, -130);
        stalk(p, W * .85, 34, .5, -20);
        p.setBrush(faint(paints[1], .6));
        for (const auto &[x, y, turn, length] : {std::array{.77, .085, 2.5, 150.},
                                                 {.77, .085, 2.05, 120.},
                                                 {.77, .085, 2.95, 110.},
                                                 {.877, .24, .65, 140.},
                                                 {.877, .24, 1.1, 120.},
                                                 {.877, .24, .2, 100.}})
            p.drawPath(leaf({x * W, y * H}, turn, length, .13));
    });
}

void paintLavender(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(14);
    const auto stem = [&](QPainter &p, double x, double high, double size, double strength) {
        QPainterPath path(QPointF(x, H + 20));
        const QPointF top(x + 70 * (dice.generateDouble() - .3), H - high);
        path.quadTo({x + 20, H - high * .5}, top);
        p.setBrush(Qt::NoBrush);
        p.setPen(line(paints[1], strength, size * .2));
        p.drawPath(path);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 13; ++i) {
            const auto at = path.pointAtPercent(1 - i * .034 - (i > 9 ? .03 : 0));
            for (int side : {-1, 1})
                placed(p, at, side * (32 + i * 2), size, [&] {
                    p.setBrush(faint(paints[0], strength * (.75 + .25 * dice.generateDouble())));
                    p.drawEllipse(QPointF(0, -.55), .3 + i * .012, .62);
                });
        }
    };
    soft(painter, 9, [&](QPainter &p) {
        for (double x : {.62, .76, .9, 1.})
            stem(p, W * x, H * (.62 + .2 * dice.generateDouble()), 26, .5);
    });
    for (double x : {.69, .8, .86, .95})
        stem(painter, W * x, H * (.55 + .3 * dice.generateDouble()), 21, .62);
}

void paintCitrus(QPainter &painter, const QList<QRgb> &paints) {
    for (const auto &[x, y, radius, turn] :
         {std::array{.86, .3, 215., 8.}, {.6, .16, 96., 20.}, {.68, .56, 66., 0.}})
        placed(painter, {x * W, y * H}, turn, radius, [&] {
            painter.setBrush(faint(paints[0], .62));
            painter.drawEllipse(QPointF(), 1, 1);
            painter.setBrush(faint(0xffffff, .82));
            painter.drawEllipse(QPointF(), .91, .91);
            painter.setBrush(faint(paints[1], .62));
            constexpr int parts = 10;
            for (int i = 0; i < parts; ++i) {
                const double a = i * 2 * pi / parts, half = pi / parts * .84;
                QPainterPath part(way(a, .1));
                part.lineTo(way(a - half, .76));
                part.quadTo(way(a - half * .8, .85), way(a, .85));
                part.quadTo(way(a + half * .8, .85), way(a + half, .76));
                part.closeSubpath();
                painter.drawPath(part);
            }
        });
}

// Pearls on a thread
void paintBeads(QPainter &painter, const QList<QRgb> &paints) {
    const auto strand = [&](QPainter &p, QPointF from, QPointF over, QPointF to, double radius) {
        QPainterPath thread(from);
        thread.quadTo(over, to);
        for (double at = 0, whole = thread.length(); at < whole; at += radius * 2.06)
            ball(p, thread.pointAtPercent(thread.percentAtLength(at)), radius, paints[0], .9);
    };
    soft(painter, 12, [&](QPainter &p) {
        p.translate(8, 20);
        p.setOpacity(.35);
        strand(p, {W * .5, -30}, {W * .82, H * .92}, {W * 1.04, H * .02}, 20);
    });
    strand(painter, {W * .62, -30}, {W * .86, H * .56}, {W * 1.04, H * -.05}, 14);
    strand(painter, {W * .5, -30}, {W * .82, H * .92}, {W * 1.04, H * .02}, 20);
}

// ------------------------------------------------------------ Through the year

// Petals around a centre. The width is a part of their length.
void flower(QPainter &painter, QPointF at, double size, double turn, int petals, double width,
            const QColor &colour, const QColor &centre) {
    placed(painter, at, turn, size, [&] {
        painter.setBrush(colour);
        for (int i = 0; i < petals; ++i) {
            QPainterPath petal;
            petal.cubicTo(-width, -.35, -width, -1, 0, -.96);
            petal.cubicTo(width, -1, width, -.35, 0, 0);
            painter.drawPath(petal);
            painter.rotate(360. / petals);
        }
        painter.setBrush(centre);
        painter.drawEllipse(QPointF(), .17, .17);
    });
}

// A branch of a plum tree in early spring
void paintPlum(QPainter &painter, const QList<QRgb> &paints) {
    const auto branch = [&](QPointF from, QPointF over, QPointF to, double width) {
        QPainterPath path(from);
        path.quadTo(over, to);
        QPainterPath wood; // it gets thinner towards its end
        for (int side : {1, -1})
            for (int i = 0; i <= 24; ++i) {
                const double t = side > 0 ? i / 24. : 1 - i / 24.;
                const double turn = -path.angleAtPercent(t) * pi / 180 + side * pi / 2;
                const auto at = path.pointAtPercent(t) + way(turn, width * (1 - t * .8) / 2);
                wood.elementCount() ? wood.lineTo(at) : wood.moveTo(at);
            }
        painter.setBrush(faint(paints[1], .55));
        painter.drawPath(wood.simplified());
    };
    branch({W * 1.03, H * .44}, {W * .82, H * .36}, {W * .56, H * .12}, 22);
    branch({W * .86, H * .35}, {W * .8, H * .2}, {W * .82, H * -.04}, 11);
    branch({W * .75, H * .28}, {W * .66, H * .4}, {W * .55, H * .42}, 9);
    int i = 0;
    for (const auto &[x, y, size] : {std::array{.86, .33, 50.},
                                     {.81, .16, 42.},
                                     {.72, .25, 46.},
                                     {.63, .37, 36.},
                                     {.66, .17, 30.},
                                     {.95, .43, 40.},
                                     {.825, .05, 26.}})
        flower(painter, {x * W, y * H}, size, 40. * ++i, 5, .52, faint(paints[0], .8),
               faint(paints[2], .8));
    for (const auto &[x, y] : {std::pair{.565, .125}, {.555, .42}, {.605, .19}, {.775, .24}})
        ball(painter, {x * W, y * H}, 11, paints[0], .9);
}

// A dandelion that the wind takes apart
void paintFluff(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(6);
    const QPointF at(W * .84, H * .44);
    const auto seed = [&](QPointF from, double turn, double length, double strength) {
        const auto end = from + way(turn, length);
        painter.setPen(line(paints[0], strength, 1.6));
        painter.drawLine(from, end);
        for (int k = -3; k <= 3; ++k)
            painter.drawLine(end, end + way(turn + k * .34, 25));
        painter.setPen(Qt::NoPen);
        painter.setBrush(faint(paints[1], strength));
        painter.drawEllipse(from, 2.6, 2.6);
    };
    painter.setBrush(Qt::NoBrush);
    painter.setPen(line(paints[1], .55, 6));
    QPainterPath stem(at);
    stem.quadTo(at + QPointF(30, 200), {W * .82, H + 20});
    painter.drawPath(stem);
    glow(painter, at, 190, faint(0xffffff, .8));
    for (int i = 0; i < 44; ++i)
        seed(at + way(i * 2.4, 12), i * 2.4, 40 + 76 * std::sqrt((i + 1) / 44.), .55);
    painter.setBrush(faint(paints[1], .6));
    painter.drawEllipse(at, 15, 15);
    for (const auto &[x, y] :
         {std::pair{.7, .24}, {.62, .36}, {.6, .13}, {.74, .1}, {.51, .24}, {.46, .08}, {.9, .1}})
        seed({x * W, y * H}, -2.2 + .8 * dice.generateDouble(), 44, .5);
}

// Young leaves with the light behind them
void paintSprouts(QPainter &painter, const QList<QRgb> &paints) {
    const auto draw = [&](QPainter &p, double x, double y, double turn, double length, double strength) {
        const QPointF at(x * W, y * H);
        p.setBrush(faint(paints[0], strength));
        p.drawPath(leaf(at, turn, length));
        p.setPen(line(0xffffff, strength, 2.4));
        p.drawLine(at, at + way(turn, length * .9));
        for (int side : {-1, 1})
            for (double part : {.25, .42, .59})
                p.drawLine(at + way(turn, length * part),
                           at + way(turn, length * part) + way(turn + side * .62, length * .2));
        p.setPen(Qt::NoPen);
    };
    soft(painter, 14, [&](QPainter &p) {
        draw(p, 1.02, .5, 2.7, 330, .42);
        draw(p, .7, -.05, 1.9, 260, .4);
    });
    draw(painter, 1.02, .06, 2.62, 330, .42);
    draw(painter, .97, -.04, 2.05, 300, .46);
    draw(painter, 1.03, .22, 2.2, 270, .4);
    draw(painter, .86, -.05, 2.4, 230, .36);
}

// The many small flowers of a hydrangea
void paintHydrangea(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(9);
    const auto head = [&](QPainter &p, QPointF at, double radius, double strength) {
        p.setBrush(faint(paints[2], strength * .8));
        for (double turn : {2.5, .75, 1.7})
            p.drawPath(leaf(at + way(turn, radius * .6), turn, radius * .95));
        for (int i = 0; i < 74; ++i) {
            const auto place = at + way(i * 2.4, radius * std::sqrt((i + .5) / 74.));
            flower(p, place, radius * .19, 90 * dice.generateDouble(), 4, .62,
                   faint(paints[dice.bounded(2)], strength), faint(0xffffff, .5));
        }
    };
    soft(painter, 12, [&](QPainter &p) { head(p, {W * .62, H * .1}, 120, .36); });
    head(painter, {W * .85, H * .34}, 190, .44);
}

// A wind chime of glass with its strip of paper
void paintChime(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .8, H * .3);
    painter.setPen(line(paints[0], .5, 2));
    painter.drawLine(QPointF(at.x(), -10), at - QPointF(0, 96));
    painter.drawLine(at + QPointF(0, 10), at + QPointF(7, 150));
    QPainterPath bell;
    bell.arcMoveTo(QRectF(at.x() - 112, at.y() - 96, 224, 196), -48);
    bell.arcTo(QRectF(at.x() - 112, at.y() - 96, 224, 196), -48, 276);
    QLinearGradient glass(at - QPointF(112, 96), at + QPointF(112, 96));
    glass.setColorAt(0, faint(0xffffff, .85));
    glass.setColorAt(.6, faint(paints[0], .16));
    glass.setColorAt(1, faint(paints[0], .36));
    painter.setBrush(glass);
    painter.setPen(line(paints[0], .5, 3));
    painter.drawPath(bell);
    painter.setPen(Qt::NoPen);
    painter.setClipPath(bell);
    painter.setBrush(faint(paints[1], .55)); // painted from the inside
    for (const auto &[dx, dy, radius] :
         {std::array{-58., 26., 21.}, {-16., 52., 15.}, {34., 34., 25.}, {74., 4., 13.}})
        painter.drawEllipse(at + QPointF(dx, dy), radius, radius);
    painter.setClipping(false);
    placed(painter, at + QPointF(7, 150), -5, 1, [&] {
        QLinearGradient paper(0, 0, 0, 200);
        paper.setColorAt(0, faint(0xffffff, .9));
        paper.setColorAt(1, faint(paints[1], .5));
        painter.setBrush(paper);
        painter.drawRect(QRectF(-24, 0, 48, 196));
    });
}

// A tall cloud above the sea
void paintSummer(QPainter &painter, const QList<QRgb> &paints) {
    const double sea = H * .74;
    const auto cloud = [&](double strength, double shift, quint32 seed, QRgb colour) {
        soft(painter, 7, [&](QPainter &p) {
            QRandomGenerator dice(seed);
            QPainterPath all;
            all.setFillRule(Qt::WindingFill);
            for (int i = 0; i < 90; ++i) {
                const double high = std::pow(dice.generateDouble(), 1.3);
                const double across = (dice.generateDouble() - .5) * (1 - high * .62) * 620;
                const double radius = 74 - 34 * high + 16 * dice.generateDouble();
                all.addEllipse(QPointF(W * .82 + across + shift, sea - 30 - high * 420 + shift * .5),
                               radius, radius);
            }
            p.setClipRect(QRectF(0, 0, W, sea));
            p.setBrush(faint(colour, strength));
            p.drawPath(all);
        });
    };
    cloud(.35, 22, 3, paints[1]);
    cloud(.88, 0, 3, 0xffffff);
    QLinearGradient water(0, sea, 0, H);
    water.setColorAt(0, faint(paints[0], .5));
    water.setColorAt(1, faint(paints[0], .16));
    painter.fillRect(QRectF(0, sea, W, H - sea), water);
}

void paintCosmos(QPainter &painter, const QList<QRgb> &paints) {
    const auto one = [&](QPainter &p, double x, double y, double size, int kind, double strength) {
        const QPointF at(x * W, y * H);
        QPainterPath stem(at);
        stem.quadTo(at + QPointF(26, 160), {at.x() - 30, H + 20});
        p.setBrush(Qt::NoBrush);
        p.setPen(line(paints[2], strength * .7, 3));
        p.drawPath(stem);
        p.setPen(Qt::NoPen);
        flower(p, at, size, kind * 17, 8, .36, faint(paints[kind % 2], strength), faint(0xf2d58a, .8));
    };
    soft(painter, 11, [&](QPainter &p) {
        one(p, .62, .5, 90, 0, .55);
        one(p, .98, .2, 110, 1, .55);
    });
    one(painter, .82, .3, 104, 1, .7);
    one(painter, .92, .58, 78, 2, .66);
    one(painter, .7, .2, 60, 3, .62);
    one(painter, .75, .62, 48, 4, .55);
}

QPainterPath mapleLeaf() {
    QPolygonF shape;
    const auto add = [&](double degrees, double length) {
        shape << way((degrees - 90) * pi / 180, length);
    };
    constexpr std::array turns{-128., -84., -41., 0., 41., 84., 128.};
    constexpr std::array lengths{.5, .82, .98, 1.1, .98, .82, .5};
    for (size_t i = 0; i < turns.size(); ++i) {
        for (const auto &[aside, part] :
             {std::pair{-11., .56}, {-9.5, .72}, {-4., .74}, {0., 1.}, {4., .74}, {9.5, .72}, {11., .56}})
            add(turns[i] + aside, lengths[i] * part);
        if (i + 1 < turns.size())
            add((turns[i] + turns[i + 1]) / 2, .3);
    }
    shape << QPointF(.03, .12) << QPointF(.05, .62) << QPointF(0, .62) << QPointF(-.03, .12);
    QPainterPath path;
    path.addPolygon(shape);
    path.closeSubpath();
    return path;
}

void paintMaple(QPainter &painter, const QList<QRgb> &paints) {
    static const auto shape = mapleLeaf();
    const auto one = [&](QPainter &p, double x, double y, double size, double turn, int kind,
                         double strength) {
        placed(p, {x * W, y * H}, turn, size, [&] {
            p.setBrush(faint(paints[kind], strength));
            p.drawPath(shape);
        });
    };
    soft(painter, 11, [&](QPainter &p) {
        one(p, .98, .52, 150, 40, 0, .5);
        one(p, .58, .06, 110, -60, 1, .5);
    });
    one(painter, .85, .24, 128, -24, 0, .6);
    one(painter, .7, .36, 74, 50, 1, .62);
    one(painter, .95, .1, 70, 110, 1, .55);
    one(painter, .78, .62, 46, 165, 0, .5);
    one(painter, .6, .22, 38, 20, 0, .5);
}

// The moon of autumn behind pampas grass
void paintPampas(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF moon(W * .74, H * .34);
    glow(painter, moon, 380, faint(paints[0], .5), .2);
    ball(painter, moon, 150, paints[0], .85);
    QRandomGenerator dice(12);
    for (const auto &[x, high, lean] : {std::array{.8, .62, -120.},
                                        {.9, .74, -170.},
                                        {.97, .55, -110.},
                                        {1.02, .8, -150.},
                                        {.86, .44, 60.}}) {
        const QPointF top(x * W + lean, H * (1 - high));
        QPainterPath stem(QPointF(x * W, H + 20));
        stem.cubicTo({x * W, H * (1 - high * .5)}, {x * W + lean * .2, top.y() - 30}, top);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(line(paints[1], .55, 3));
        painter.drawPath(stem);
        for (int i = 0; i < 70; ++i) {
            const double t = 1 - .3 * dice.generateDouble();
            const auto at = stem.pointAtPercent(t);
            const double turn = -stem.angleAtPercent(t) * pi / 180 + (dice.generateDouble() - .5) * 1.1;
            QPainterPath hair(at);
            const auto end = at + way(turn, 62 + 26 * dice.generateDouble());
            hair.quadTo(at + way(turn, 34), end + QPointF(0, 16));
            painter.setPen(line(paints[1], .3, 2));
            painter.drawPath(hair);
        }
    }
}

// Crystals of snow, each with branches of its own
void paintCrystals(QPainter &painter, const QList<QRgb> &paints) {
    const auto one = [&](QPainter &p, double x, double y, double size, int kind, double strength) {
        placed(p, {x * W, y * H}, kind * 13, size, [&] {
            p.setBrush(Qt::NoBrush);
            p.setPen(line(paints[0], strength, .035));
            for (int arm = 0; arm < 6; ++arm) {
                p.drawLine(QPointF(0, 0), QPointF(0, -1));
                for (const auto &[from, length] : {std::pair{.4, .2}, {.6, .3}, {.8, .17}})
                    for (int side : {-1, 1})
                        p.drawLine(QPointF(0, -from),
                                   QPointF(0, -from) + way(-pi / 2 + side * pi / 3,
                                                           length * ((kind % 2) ? 1 : 1.25 - from * .5)));
                p.rotate(60);
            }
            QPolygonF core;
            for (int i = 0; i < 6; ++i)
                core << way(-pi / 2 + i * pi / 3 + ((kind % 2) ? 0 : pi / 6), .24);
            p.drawPolygon(core);
        });
    };
    soft(painter, 10, [&](QPainter &p) { one(p, .62, .12, 90, 1, .8); });
    one(painter, .83, .34, 178, 2, .55);
    one(painter, .66, .46, 62, 3, .5);
    one(painter, .97, .08, 84, 4, .45);
    one(painter, .95, .66, 50, 5, .45);
}

// Balls that hang from a tree at Christmas
void paintOrnaments(QPainter &painter, const QList<QRgb> &paints) {
    for (const auto &[x, y, radius, kind] : {std::array{.62, .2, 34., 1.},
                                             {.71, .42, 50., 0.},
                                             {.81, .24, 66., 2.},
                                             {.9, .5, 44., 1.},
                                             {.975, .18, 54., 0.}}) {
        const QPointF at(x * W, y * H);
        painter.setPen(line(paints[3], .6, 1.8));
        painter.drawLine(QPointF(at.x(), -10), at - QPointF(0, radius + 8));
        painter.setPen(Qt::NoPen);
        ball(painter, at, radius, paints[int(kind)], .85);
        painter.setBrush(faint(paints[3], .8));
        painter.drawRoundedRect(QRectF(at.x() - 8, at.y() - radius - 10, 16, 13), 3, 3);
    }
}

// ------------------------------------------------------------ Places

// Mountains and what the water shows of them
void paintLake(QPainter &painter, const QList<QRgb> &paints) {
    const double shore = H * .5;
    const auto range = [&](double sign) {
        for (int i = 0; i < 2; ++i) {
            QPolygonF ridge{{W * .3, shore}};
            const QList<QPointF> tops =
                i ? QList<QPointF>{{.5, .07}, {.62, .15}, {.7, .1}, {.82, .24}, {.93, .13}, {1.02, .2}}
                  : QList<QPointF>{{.52, .12}, {.6, .2},   {.66, .17}, {.76, .36},
                                   {.83, .27}, {.92, .33}, {1.02, .22}};
            for (const auto &top : tops)
                ridge << QPointF(top.x() * W, shore - sign * top.y() * H);
            ridge << QPointF(W * 1.02, shore);
            QLinearGradient mist(0, shore - sign * H * .36, 0, shore);
            const double strength = (sign > 0 ? .5 : .26) * (i ? 1.2 : 1);
            mist.setColorAt(0, faint(paints[0], strength));
            mist.setColorAt(1, faint(paints[0], strength * .35));
            painter.setBrush(mist);
            painter.drawPolygon(ridge);
        }
    };
    range(1);
    range(-1);
    QRandomGenerator dice(4);
    for (int i = 0; i < 26; ++i) {
        const double y = shore + 6 + 240 * std::pow(dice.generateDouble(), 1.4);
        const double x = W * (.42 + .58 * dice.generateDouble());
        painter.fillRect(QRectF(x, y, 60 + 150 * dice.generateDouble(), 2.4), faint(0xffffff, .55));
    }
}

// One tree on rolling fields
void paintMeadow(QPainter &painter, const QList<QRgb> &paints) {
    const auto field = [&](double base, double high, double phase, double strength) {
        painter.setBrush(faint(paints[0], strength));
        painter.drawPath(
            ground([=](double x) { return H * base - high * std::sin(x / W * 3.4 + phase); }));
    };
    field(.74, 46, .3, .3);
    const QPointF foot(W * .8, H * .72);
    painter.setPen(line(paints[1], .6, 13));
    painter.drawLine(foot + QPointF(0, 60), foot - QPointF(0, 90));
    painter.setPen(Qt::NoPen);
    soft(painter, 3, [&](QPainter &p) {
        QPainterPath crown;
        crown.setFillRule(Qt::WindingFill);
        QRandomGenerator dice(18);
        for (int i = 0; i < 34; ++i)
            crown.addEllipse(foot + QPointF(0, -185) +
                                 way(i * 2.4, 98 * std::sqrt(i / 34.)) * (1 + .2 * dice.generateDouble()),
                             34, 30);
        p.setBrush(faint(paints[0], .78));
        p.drawPath(crown);
    });
    field(.82, 40, 1.9, .34);
    field(.94, 34, 3.6, .4);
}

// Roofs of a small town
void paintTown(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(26);
    for (int row = 0; row < 3; ++row)
        for (double x = W * (.36 + row * .05); x < W + 40;) {
            const double wide = 66 + 64 * dice.generateDouble();
            const double rise = qMin(1., (x - W * .3) / (W * .5)); // higher towards the right
            const double top =
                H * (.98 + row * .06) - (330 - row * 96) * rise * (.7 + .4 * dice.generateDouble());
            const double roof = dice.bounded(3) ? 20 + 26 * dice.generateDouble() : 0;
            QPolygonF house{{x, H}, {x, top}, {x + wide / 2, top - roof}, {x + wide, top}, {x + wide, H}};
            painter.setBrush(faint(paints[dice.bounded(3)], .5 + row * .15));
            painter.drawPolygon(house);
            painter.setBrush(faint(0xffffff, .5));
            for (double y = top + 18; y < H - 10; y += 36)
                for (double at = x + 13; at + 13 < x + wide - 8; at += 27)
                    if (dice.bounded(5) > 1)
                        painter.drawRect(QRectF(at, y, 11, 17));
            x += wide + 3;
        }
}

void paintRainbow(QPainter &painter, const QList<QRgb> &paints) {
    soft(painter, 7, [&](QPainter &p) {
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < paints.size(); ++i) {
            QLinearGradient fades(W * .3, 0, W, 0);
            fades.setColorAt(0, faint(paints[i], 0));
            fades.setColorAt(.5, faint(paints[i], .62));
            fades.setColorAt(1, faint(paints[i], .62));
            p.setPen(QPen(fades, 23));
            const double radius = 610 - i * 22;
            p.drawEllipse(QPointF(W * .86, H * .98), radius, radius);
        }
    });
}

// ------------------------------------------------------------ Things and music

// The cylinder of a music box and the comb that it plucks
void paintComb(QPainter &painter, const QList<QRgb> &paints) {
    const QRectF drum(W * .56, H * .33, W * .5, 170);
    painter.setBrush(faint(paints[1], .55));
    painter.drawRect(QRectF(drum.left() + 14, -10, drum.width(), 74));
    for (int i = 0; i * 26 < drum.width(); ++i) // the longer the lower
        painter.drawRect(QRectF(drum.left() + 20 + i * 26, 60, 18, drum.top() - 66 - i * 1.2));
    QLinearGradient round(0, drum.top(), 0, drum.bottom());
    round.setColorAt(0, faint(paints[0], .55));
    round.setColorAt(.3, faint(0xffffff, .9));
    round.setColorAt(1, faint(paints[0], .8));
    painter.setBrush(round);
    painter.drawRoundedRect(drum, 12, 12);
    QRandomGenerator dice(16);
    painter.setBrush(faint(paints[2], .7));
    for (int i = 0; i * 26 < drum.width(); ++i)
        for (int row = 0; row < 6; ++row)
            if (dice.bounded(10) < 4)
                painter.drawEllipse(QPointF(drum.left() + 29 + i * 26, drum.top() + 18 + row * 27), 4, 4);
}

// The sound hole of a guitar below its strings
void paintGuitar(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .82, H * .38);
    for (const auto &[radius, width, strength] :
         {std::array{236., 5., .35}, {222., 14., .3}, {206., 4., .45}, {192., 8., .25}}) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(faint(paints[0], strength), width));
        painter.drawEllipse(at, radius, radius);
    }
    painter.setPen(Qt::NoPen);
    QRadialGradient hole(at + QPointF(20, 26), 200);
    hole.setColorAt(0, faint(paints[0], .4));
    hole.setColorAt(1, faint(paints[0], .75));
    painter.setBrush(hole);
    painter.drawEllipse(at, 176, 176);
    placed(painter, at, -24, 1, [&] {
        for (int i = 0; i < 6; ++i) {
            const double y = -80 + i * 32, thick = 1.6 + i * .5;
            painter.fillRect(QRectF(-900, y + 7, 1900, thick), faint(paints[0], .25));
            painter.fillRect(QRectF(-900, y, 1900, thick), faint(paints[1], .95));
        }
    });
}

// Notes, a heart and a cloud as in an old game
void paintPixels(QPainter &painter, const QList<QRgb> &paints) {
    static constexpr std::array note{"...#######", "...#######", "...#.....#", "...#.....#", "...#.....#",
                                     ".###...###", "####..####", "####..####", ".##....##."};
    static constexpr std::array heart{".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
    static constexpr std::array cloud{"....###.....", "..######.##.", ".###########", "############"};
    const auto draw = [&](const auto &rows, double x, double y, double cell, QRgb colour,
                          double strength) {
        painter.setBrush(faint(colour, strength));
        for (size_t row = 0; row < rows.size(); ++row)
            for (int column = 0; rows[row][column]; ++column)
                if (rows[row][column] == '#')
                    painter.drawRect(
                        QRectF(x * W + column * cell, y * H + double(row) * cell, cell - 2, cell - 2));
    };
    draw(note, .7, .16, 30, paints[0], .62);
    draw(heart, .58, .42, 13, paints[1], .7);
    draw(cloud, .5, .1, 14, 0xffffff, .9);
    draw(cloud, .84, .62, 18, 0xffffff, .9);
    draw(heart, .93, .08, 11, paints[1], .6);
}

// The way of a skirt that turns
void paintSwirl(QPainter &painter, const QList<QRgb> &paints) {
    painter.setBrush(Qt::NoBrush);
    for (int i = 0; i < 46; ++i)
        placed(painter, {W * .82, H * .38}, i * 7.4 - 30, 1, [&] {
            const double part = i / 45.;
            painter.setPen(line(paints[i % 2], .18 + .3 * part, 1.6));
            painter.drawEllipse(QPointF(26 * part, 0), 90 + 190 * part, 40 + 92 * part);
        });
    painter.setPen(Qt::NoPen);
}

// Hills, a house and the moon, cut from paper
void paintStorybook(QPainter &painter, const QList<QRgb> &paints) {
    const auto sheet = [&](const QPainterPath &shape, QRgb colour) {
        soft(painter, 9, [&](QPainter &p) {
            p.translate(4, 9);
            p.setBrush(faint(0x4a4a5a, .2));
            p.drawPath(shape);
        });
        painter.setBrush(QColor(colour));
        painter.drawPath(shape);
    };
    const auto hill = [](double left, double top, double phase) {
        QPainterPath path(QPointF(left, H + 20));
        for (double x = left; x <= W + 20; x += 10)
            path.lineTo(x, H + 20 - (H - top) * std::sin(qMin(1., (x - left) / 420) * pi / 2) -
                               22 * std::sin(x / 120 + phase));
        path.lineTo(W + 20, H + 20);
        path.closeSubpath();
        return path;
    };
    QPainterPath disc, bite;
    const QPointF moon(W * .92, H * .4);
    disc.addEllipse(moon, 70, 70);
    bite.addEllipse(moon - QPointF(34, 14), 63, 63);
    sheet(disc - bite, paints[2]);
    sheet(hill(W * .4, H * .6, 0), paints[0]);
    QPainterPath house;
    house.addPolygon(QPolygonF({{W * .74, H * .68},
                                {W * .74, H * .54},
                                {W * .72, H * .54},
                                {W * .775, H * .43},
                                {W * .83, H * .54},
                                {W * .81, H * .54},
                                {W * .81, H * .68}}));
    house.closeSubpath();
    sheet(house, paints[3]);
    painter.setBrush(QColor(paints[2]));
    painter.drawRect(QRectF(W * .763, H * .555, 28, 30));
    sheet(hill(W * .48, H * .74, 2), paints[1]);
}

// An envelope that has come by air
void paintLetter(QPainter &painter, const QList<QRgb> &paints) {
    const QRectF body(-230, -150, 460, 300);
    const QPointF at(W * .81, H * .37);
    soft(painter, 18, [&](QPainter &p) {
        placed(p, at + QPointF(6, 20), -11, 1, [&] {
            p.setBrush(faint(0x50505c, .22));
            p.drawRect(body);
        });
    });
    placed(painter, at, -11, 1, [&] {
        painter.setBrush(QColor(0xfffefb));
        painter.drawRect(body);
        QPainterPath rim;
        rim.addRect(body);
        rim.addRect(body.adjusted(15, 15, -15, -15));
        painter.setClipPath(rim);
        for (int i = 0; i < 40; ++i) {
            const double x = body.left() - 300 + i * 30;
            painter.setBrush(faint(paints[i % 2], .6));
            painter.drawPolygon(QPolygonF({{x, 150}, {x + 17, 150}, {x + 317, -150}, {x + 300, -150}}));
        }
        painter.setClipping(false);
        painter.setBrush(faint(paints[2], .5));
        painter.drawRect(QRectF(130, -118, 66, 80)); // the stamp
        painter.setBrush(Qt::NoBrush);
        painter.setPen(line(paints[1], .5, 2.6));
        painter.drawEllipse(QPointF(98, -74), 36, 36);
        for (double y : {-92., -78., -64.})
            painter.drawLine(QPointF(10, y), QPointF(62, y));
        painter.setPen(line(paints[1], .32, 3));
        for (const auto &[y, right] : {std::pair{10., 120.}, {42., 90.}, {74., 40.}})
            painter.drawLine(QPointF(-90, y), QPointF(right, y));
    });
}

// Double lines with curls in the corners, as on old printed music
void paintFrame(QPainter &painter, const QList<QRgb> &paints) {
    painter.setBrush(Qt::NoBrush);
    painter.setPen(line(paints[0], .6, 3));
    painter.drawRoundedRect(QRectF(22, 22, W - 44, H - 44), 4, 4);
    painter.setPen(line(paints[0], .45, 1.4));
    painter.drawRoundedRect(QRectF(31, 31, W - 62, H - 62), 3, 3);
    for (int right : {0, 1})
        for (int low : {0, 1}) {
            if (low && !right)
                continue; // the texts are there
            painter.save();
            painter.translate(right ? W - 40 : 40, low ? H - 40 : 40);
            painter.scale(right ? -1 : 1, low ? -1 : 1);
            for (bool turned : {false, true}) {
                if (turned)
                    painter.setTransform(QTransform(0, 1, 1, 0, 0, 0), true);
                for (const auto &[length, size, width] :
                     {std::array{210., 34., 4.}, {120., 24., 3.}, {300., 20., 2.4}}) {
                    QPainterPath curl(QPointF(8, 8));
                    curl.cubicTo(length * .35, 4, length * .6, size * 1.7, length, size);
                    for (int i = 0; i <= 40; ++i) { // rolls up
                        const double t = i / 40.;
                        curl.lineTo(QPointF(length, size * .45) +
                                    way(pi / 2 - t * 9, size * .55 * (1 - t * .8)));
                    }
                    painter.setPen(line(paints[0], .55, width));
                    painter.drawPath(curl);
                }
            }
            painter.restore();
        }
}

// A shelf in a library
void paintBooks(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(33);
    const double shelf = H * .56;
    for (double x = W * .5; x < W;) {
        const double wide = 30 + 34 * dice.generateDouble(), high = 205 + 95 * dice.generateDouble();
        const QRectF spine(x, shelf - high, wide, high);
        QLinearGradient round(x, 0, x + wide, 0);
        const auto colour = paints[dice.bounded(4)];
        round.setColorAt(0, faint(colour, .7));
        round.setColorAt(.4, faint(colour, .5));
        round.setColorAt(1, faint(colour, .82));
        painter.setBrush(round);
        const bool leans = dice.bounded(9) == 0;
        placed(painter, spine.bottomLeft(), leans ? 7 : 0, 1, [&] {
            painter.drawRoundedRect(QRectF(0, -high, wide, high), 3, 3);
            painter.setBrush(faint(0xffffff, .5));
            painter.drawRect(QRectF(0, -high + 26, wide, 4));
            painter.drawRect(QRectF(0, -40, wide, 4));
        });
        x += wide + (leans ? 40 : 3);
    }
    painter.fillRect(QRectF(W * .48, shelf, W, 12), faint(paints[4], .5));
}

void paintClock(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .84, H * .38);
    painter.setBrush(faint(0xffffff, .5));
    painter.setPen(line(paints[0], .5, 7));
    painter.drawEllipse(at, 236, 236);
    painter.setPen(line(paints[0], .35, 2));
    painter.drawEllipse(at, 218, 218);
    placed(painter, at, 0, 1, [&] {
        for (int i = 0; i < 60; ++i) {
            const bool hour = i % 5 == 0;
            painter.setPen(line(paints[0], hour ? .6 : .35, hour ? 6 : 2));
            painter.drawLine(QPointF(0, -204), QPointF(0, hour ? -172 : -194));
            painter.rotate(6);
        }
        for (const auto &[turn, length, width] : {std::array{-52., 104., 9.}, {58., 160., 6.}}) {
            painter.save();
            painter.rotate(turn);
            painter.setPen(line(paints[1], .7, width));
            painter.drawLine(QPointF(0, 26), QPointF(0, -length));
            painter.restore();
        }
    });
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(paints[1]));
    painter.drawEllipse(at, 10, 10);
}

void paintBalloons(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF hand(W * .82, H * 1.02);
    int kind = 0;
    for (const auto &[x, y, size] :
         {std::array{.92, .3, 74.}, {.68, .26, 66.}, {.86, .14, 62.}, {.76, .4, 80.}, {.8, .13, 48.}}) {
        const QPointF at(x * W, y * H);
        QPainterPath string(at + QPointF(0, size * 1.2));
        string.quadTo(at + QPointF(10, 200), hand);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(line(paints[3], .4, 1.6));
        painter.drawPath(string);
        painter.setPen(Qt::NoPen);
        const auto colour = paints[kind++ % 3];
        painter.setBrush(faint(colour, .8));
        painter.drawPolygon(QPolygonF(
            {at + QPointF(0, size * 1.1), at + QPointF(-8, size * 1.28), at + QPointF(8, size * 1.28)}));
        placed(painter, at, 0, 1, [&] {
            painter.scale(1, 1.17);
            ball(painter, {}, size, colour, .68);
        });
    }
}

// ------------------------------------------------------------ Lights at night

// Windows that are still lit
void paintSkyline(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(41);
    glow(painter, {W * .8, H * 1.05}, 640, faint(paints[1], .2));
    for (int row = 0; row < 2; ++row)
        for (double x = -20; x < W;) {
            const double wide = 54 + 70 * dice.generateDouble();
            const double high =
                (row ? 130 : 230) * (.55 + .8 * dice.generateDouble()) * (.6 + .7 * qMax(0., x) / W);
            painter.setBrush(faint(paints[0], row ? .8 : .45));
            painter.drawRect(QRectF(x, H - high, wide, high));
            for (double y = H - high + 14; y < H - 8; y += 20)
                for (double at = x + 10; at + 7 < x + wide - 6; at += 16)
                    if (dice.bounded(10) < 3)
                        painter.fillRect(QRectF(at, y, 6, 9),
                                         faint(paints[1], .25 + .45 * dice.generateDouble()));
            x += wide + 4;
        }
}

// Light that sinks into deep water
void paintDepths(QPainter &painter, const QList<QRgb> &paints) {
    for (const auto &[x, wide, spread] : {std::array{.9, 170., 22.}, {.7, 90., 16.}, {.56, 46., 12.}})
        soft(painter, spread, [&, x = x, wide = wide](QPainter &p) {
            QLinearGradient light(0, 0, 0, H * .95);
            light.setColorAt(0, faint(paints[0], .3));
            light.setColorAt(1, faint(paints[0], 0));
            p.setBrush(light);
            p.drawPolygon(
                QPolygonF({{x * W, -40}, {x * W + wide, -40}, {x * W + wide - 90, H}, {x * W - 260, H}}));
        });
    QRandomGenerator dice(22);
    for (int i = 0; i < 34; ++i) {
        const double high = dice.generateDouble(), radius = 3 + 15 * std::pow(dice.generateDouble(), 3);
        const QPointF at(W * (.8 + .06 * std::sin(high * 9) + .12 * (dice.generateDouble() - .5)),
                         H * high);
        painter.setBrush(faint(paints[0], .08));
        painter.setPen(line(paints[0], .4, 1.6));
        painter.drawEllipse(at, radius, radius);
    }
    painter.setPen(Qt::NoPen);
}

// Fireflies above the grass of a river
void paintFireflies(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(24);
    painter.setBrush(faint(paints[0], .55));
    for (int i = 0; i < 120; ++i) {
        const double x = W * (.3 + .72 * dice.generateDouble()), lean = 90 * (dice.generateDouble() - .5);
        const double high = (60 + 190 * dice.generateDouble()) * qMin(1., (x / W - .25) * 2);
        QPainterPath blade(QPointF(x, H + 5));
        blade.quadTo({x + 2, H - high * .6}, {x + lean, H - high});
        blade.quadTo({x + 9, H - high * .6}, {x + 9, H + 5});
        painter.drawPath(blade);
    }
    for (int i = 0; i < 24; ++i) {
        const QPointF at(W * (.42 + .56 * dice.generateDouble()), H * (.36 + .5 * dice.generateDouble()));
        const double size = 2.5 + 3 * dice.generateDouble();
        glow(painter, at, size * 9, faint(paints[1], .42));
        painter.setBrush(faint(0xffffff, .8));
        painter.drawEllipse(at, size * .7, size * .7);
    }
}

void paintFireworks(QPainter &painter, const QList<QRgb> &paints) {
    int kind = 0;
    for (const auto &[x, y, radius, rays] :
         {std::array{.82, .34, 235., 46.}, {.6, .18, 112., 30.}, {.96, .68, 96., 26.}}) {
        const QPointF at(x * W, y * H);
        const auto colour = paints[kind++];
        glow(painter, at, radius * 1.2, faint(colour, .12));
        for (int ring = 0; ring < 2; ++ring)
            for (int i = 0; i < int(rays); ++i) {
                const double turn = (i + ring * .5) * 2 * pi / rays, far = radius * (ring ? .62 : 1);
                const QPointF fall(0, far * .1);
                const auto end = at + way(turn, far) + fall;
                QPainterPath ray(at + way(turn, far * .32));
                ray.quadTo(at + way(turn, far * .75), end);
                QRadialGradient fades(at, far);
                fades.setColorAt(.3, faint(colour, 0));
                fades.setColorAt(1, faint(colour, .6));
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(fades, 1.8, Qt::SolidLine, Qt::RoundCap));
                painter.drawPath(ray);
                painter.setPen(Qt::NoPen);
                painter.setBrush(faint(0xffffff, .6));
                painter.drawEllipse(end, 2.2, 2.2);
            }
    }
}

// Curtains of light in the northern sky
void paintVeil(QPainter &painter, const QList<QRgb> &paints) {
    for (int curtain = 0; curtain < 2; ++curtain)
        soft(painter, 9, [&](QPainter &p) {
            for (double x = W * .22; x < W + 20; x += 7) {
                const double u = x / W;
                const double foot =
                    H * (.52 + curtain * .14 - u * .2) + 54 * std::sin(u * 9 + curtain * 2);
                const double high = 250 + 90 * std::sin(u * 23 + curtain) + 50 * std::sin(u * 61);
                const double strength = .3 * qMin(1., (u - .2) * 2.4) * (.7 + .3 * std::sin(u * 47));
                QLinearGradient light(0, foot, 0, foot - high);
                light.setColorAt(0, faint(paints[0], 0));
                light.setColorAt(.1, faint(paints[0], strength));
                light.setColorAt(1, faint(paints[1], 0));
                p.fillRect(QRectF(x, foot - high, 7, high), light);
            }
        });
}

void paintCandle(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .9, H * .5); // where the flame begins
    glow(painter, at - QPointF(0, 60), 430, faint(paints[0], .26));
    glow(painter, at - QPointF(0, 60), 170, faint(paints[0], .3));
    QLinearGradient wax(at.x() - 52, 0, at.x() + 52, 0);
    wax.setColorAt(0, faint(paints[1], .55));
    wax.setColorAt(.45, faint(paints[1], .85));
    wax.setColorAt(1, faint(paints[1], .45));
    painter.setBrush(wax);
    painter.drawRoundedRect(QRectF(at.x() - 52, at.y() + 28, 104, H), 12, 12);
    painter.setPen(line(0x2a221c, .7, 4));
    painter.drawLine(at + QPointF(0, 30), at + QPointF(1, -4));
    painter.setPen(Qt::NoPen);
    const auto flame = [&](QPainter &p, double size, const QColor &colour) {
        QPainterPath path(at + QPointF(0, -140 * size));
        path.cubicTo(at + QPointF(12, -90) * size, at + QPointF(36, -50) * size,
                     at + QPointF(22, -10) * size);
        path.quadTo(at + QPointF(0, 14) * size, at + QPointF(-22, -10) * size);
        path.cubicTo(at + QPointF(-34, -46) * size, at + QPointF(-8, -80) * size,
                     at + QPointF(0, -140) * size);
        p.setBrush(colour);
        p.drawPath(path);
    };
    soft(painter, 7, [&](QPainter &p) { flame(p, 1.15, faint(paints[0], .7)); });
    soft(painter, 2, [&](QPainter &p) { flame(p, .85, faint(0xfff8e6, .95)); });
}

// A planet with a ring, half of which is behind it
void paintPlanet(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(29);
    for (int i = 0; i < 90; ++i) {
        painter.setBrush(faint(0xffffff, .1 + .4 * dice.generateDouble()));
        painter.drawEllipse(QPointF(W * dice.generateDouble(), H * dice.generateDouble()), 1.6, 1.6);
    }
    const QPointF at(W * .81, H * .36);
    glow(painter, at, 330, faint(paints[0], .14));
    const auto rings = [&](double from) {
        placed(painter, at, -18, 1, [&] {
            painter.setBrush(Qt::NoBrush);
            for (const auto &[radius, width, strength] :
                 {std::array{216., 16., .34}, {240., 22., .46}, {264., 9., .28}}) {
                painter.setPen(QPen(faint(paints[1], strength), width, Qt::SolidLine, Qt::FlatCap));
                painter.drawArc(QRectF(-radius, -radius * .27, 2 * radius, radius * .54), int(from * 16),
                                180 * 16);
            }
            painter.setPen(Qt::NoPen);
        });
    };
    rings(0);
    QLinearGradient shade(at - QPointF(110, 110), at + QPointF(120, 120));
    shade.setColorAt(0, QColor(paints[0]));
    shade.setColorAt(1, QColor(paints[2]));
    painter.setBrush(shade);
    painter.drawEllipse(at, 144, 144);
    rings(180);
}
} // namespace

Paint Motifs::vignette(Motif motif) {
    static const QHash<Motif, Paint> all{
        {Motif::Swell, paintSwell},         {Motif::Shell, paintShell},
        {Motif::Bamboo, paintBamboo},       {Motif::Lavender, paintLavender},
        {Motif::Citrus, paintCitrus},       {Motif::Beads, paintBeads},
        {Motif::Plum, paintPlum},           {Motif::Fluff, paintFluff},
        {Motif::Sprouts, paintSprouts},     {Motif::Hydrangea, paintHydrangea},
        {Motif::Chime, paintChime},         {Motif::Summer, paintSummer},
        {Motif::Cosmos, paintCosmos},       {Motif::Maple, paintMaple},
        {Motif::Pampas, paintPampas},       {Motif::Crystals, paintCrystals},
        {Motif::Ornaments, paintOrnaments}, {Motif::Lake, paintLake},
        {Motif::Meadow, paintMeadow},       {Motif::Town, paintTown},
        {Motif::Rainbow, paintRainbow},     {Motif::Comb, paintComb},
        {Motif::Guitar, paintGuitar},       {Motif::Pixels, paintPixels},
        {Motif::Swirl, paintSwirl},         {Motif::Storybook, paintStorybook},
        {Motif::Letter, paintLetter},       {Motif::Frame, paintFrame},
        {Motif::Books, paintBooks},         {Motif::Clock, paintClock},
        {Motif::Balloons, paintBalloons},   {Motif::Skyline, paintSkyline},
        {Motif::Depths, paintDepths},       {Motif::Fireflies, paintFireflies},
        {Motif::Fireworks, paintFireworks}, {Motif::Veil, paintVeil},
        {Motif::Candle, paintCandle},       {Motif::Planet, paintPlanet}};
    return all.value(motif);
}
