// Quiet pictures without a thing in them: lines, planes and lights at the right of the
// thumbnail. They go with dark colours as well as with pale ones.
#include "motifs.h"
#include <cmath>

using namespace Motifs;

namespace {
QPen line(QRgb colour, double strength, double width) {
    return QPen(faint(colour, strength), width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

// A dark disc with the light behind it
void paintEclipse(QPainter &painter, const QList<QRgb> &paints) {
    const QPointF at(W * .79, H * .4);
    constexpr double radius = 176;
    glow(painter, at, 520, faint(paints[0], .3));
    soft(painter, 16, [&](QPainter &p) {
        p.setBrush(faint(paints[0], .6));
        p.drawEllipse(at + QPointF(10, -10), radius + 8, radius + 8);
    });
    painter.setBrush(QColor(paints[1]));
    painter.drawEllipse(at, radius, radius);
    QConicalGradient rim(at, -10);
    rim.setColorAt(0, faint(paints[0], .1));
    rim.setColorAt(.18, faint(0xffffff, .85));
    rim.setColorAt(.4, faint(paints[0], .1));
    rim.setColorAt(1, faint(paints[0], .1));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(rim, 3));
    painter.drawEllipse(at, radius, radius);
}

// The lines of the same height on a map
void paintContours(QPainter &painter, const QList<QRgb> &paints) {
    painter.setBrush(Qt::NoBrush);
    const QPointF at(W * .84, H * .4);
    for (int i = 0; i < 13; ++i) {
        const double size = 34 + i * 40;
        QPainterPath path;
        for (int k = 0; k <= 180; ++k) {
            const double a = k * pi / 90;
            const double r = size * (1 + .13 * std::sin(2 * a + i * .16) +
                                     .08 * std::sin(3 * a - i * .21) + .04 * std::sin(5 * a + 1));
            const auto to = at + QPointF(std::cos(a) * r * 1.15, std::sin(a) * r * .86);
            k ? path.lineTo(to) : path.moveTo(to);
        }
        painter.setPen(
            line(paints[(i % 4) ? 0 : 1], ((i % 4) ? .34 : .6) * (1 - i / 17.), (i % 4) ? 1.6 : 2.6));
        painter.drawPath(path);
    }
}

// Many thin threads that turn around each other
void paintThreads(QPainter &painter, const QList<QRgb> &paints) {
    painter.setBrush(Qt::NoBrush);
    constexpr int count = 34;
    for (int i = 0; i < count; ++i) {
        const double part = double(i) / (count - 1), away = part - .5;
        QPainterPath path;
        for (double x = W * .3; x <= W + 10; x += 10) {
            const double t = x / W;
            const double y =
                H * (.4 + .16 * std::sin(t * 5.2 + .4)) + 330 * away * std::sin(t * 4.4 - 1.1);
            path.elementCount() ? path.lineTo(x, y) : path.moveTo(x, y);
        }
        QLinearGradient along(W * .3, 0, W, 0);
        along.setColorAt(0, faint(paints[0], 0));
        along.setColorAt(.5, faint(paints[0], .5));
        along.setColorAt(1, faint(paints[1], .55));
        painter.setPen(QPen(along, 1.5));
        painter.drawPath(path);
    }
}

// The bars of a meter, with their reflection
void paintBars(QPainter &painter, const QList<QRgb> &paints) {
    constexpr int count = 22;
    const double floor = H * .58;
    for (int i = 0; i < count; ++i) {
        const double x = W * .5 + i * W * .5 / count, t = double(i) / count;
        const double high = 40 + 250 * std::pow(std::sin(t * pi * .95 + .1), 2) *
                                     (.62 + .38 * std::sin(i * 1.9) * std::cos(i * .7));
        QLinearGradient light(0, floor - high, 0, floor);
        light.setColorAt(0, faint(paints[0], .85));
        light.setColorAt(1, faint(paints[1], .4));
        painter.setBrush(light);
        painter.drawRoundedRect(QRectF(x, floor - high, 15, high), 7, 7);
        QLinearGradient below(0, floor + 8, 0, floor + 8 + high * .5);
        below.setColorAt(0, faint(paints[1], .24));
        below.setColorAt(1, faint(paints[1], 0));
        painter.setBrush(below);
        painter.drawRoundedRect(QRectF(x, floor + 8, 15, high * .5), 7, 7);
    }
}

// Upright glass, one pane behind the other
void paintPanes(QPainter &painter, const QList<QRgb> &paints) {
    for (int i = 0; i < 5; ++i) {
        const double x = W * (.5 + i * .1), top = H * (.3 - i * .075);
        const QPolygonF pane({{x + 90, top}, {x + 260, top - 40}, {x + 200, H + 20}, {x + 30, H + 20}});
        QLinearGradient face(x, top, x + 200, H);
        face.setColorAt(0, faint(paints[i % 2], .42));
        face.setColorAt(1, faint(paints[i % 2], .04));
        painter.setPen(Qt::NoPen);
        painter.setBrush(face);
        painter.drawPolygon(pane);
        painter.setPen(line(0xffffff, .3, 1.6));
        painter.drawLine(pane[0], pane[1]);
        painter.drawLine(pane[0], pane[3]);
    }
}

// Rounded tiles, brighter where the light falls
void paintMosaic(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(6);
    constexpr double side = 74;
    for (int row = 0; row * side < H; ++row)
        for (int column = 0; column * side < W * .62; ++column) {
            const QPointF at(W - (column + 1) * side, row * side);
            const double away = std::hypot(at.x() - W * .84, at.y() - H * .3) / 520;
            const double light = std::exp(-away * away * 1.8) * (.35 + .65 * dice.generateDouble());
            painter.setBrush(faint(paints[dice.bounded(int(paints.size()))], .62 * light));
            painter.drawRoundedRect(QRectF(at, QSizeF(side - 8, side - 8)), 9, 9);
        }
}

// The moon and its path on the water
void paintMoonpath(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(19);
    const double x = W * .78, shore = H * .52;
    glow(painter, {x, H * .24}, 420, faint(paints[0], .26));
    painter.setBrush(faint(paints[0], .92));
    painter.drawEllipse(QPointF(x, H * .24), 62, 62);
    QLinearGradient water(0, shore, 0, H);
    water.setColorAt(0, faint(paints[1], .55));
    water.setColorAt(1, faint(paints[1], .05));
    painter.fillRect(QRectF(0, shore, W, H - shore), water);
    for (int i = 0; i < 74; ++i) {
        const double t = i / 74., y = shore + 6 + t * t * (H - shore);
        const double wide = (24 + 170 * t) * (.35 + .65 * dice.generateDouble());
        const double off = (dice.generateDouble() - .5) * (40 + 150 * t);
        painter.setBrush(faint(paints[0], .5 * (1 - .75 * t)));
        painter.drawRoundedRect(QRectF(x + off - wide / 2, y, wide, 2.5 + 3 * t), 2, 2);
    }
}

// Paper lanterns on their way up
void paintLanterns(QPainter &painter, const QList<QRgb> &paints) {
    const auto lantern = [&](QPainter &p, double x, double y, double size, double strength) {
        placed(p, {x * W, y * H}, (x - .7) * 14, size, [&] {
            QPainterPath body(QPointF(-.42, -.5));
            body.quadTo(QPointF(0, -.72), QPointF(.42, -.5));
            body.lineTo(.32, .5);
            body.lineTo(-.32, .5);
            body.closeSubpath();
            QLinearGradient light(0, -.6, 0, .5);
            light.setColorAt(0, faint(paints[1], strength * .55));
            light.setColorAt(1, faint(paints[0], strength));
            p.setBrush(light);
            p.drawPath(body);
        });
    };
    soft(painter, 10, [&](QPainter &p) {
        for (const auto &[x, y, size] :
             {std::array{.6, .2, 60.}, {.95, .12, 74.}, {.68, .5, 44.}, {.97, .56, 60.}, {.5, .4, 34.}})
            lantern(p, x, y, size, .55);
    });
    for (const auto &[x, y, size] : {std::array{.8, .34, 150.}, {.9, .62, 96.}, {.69, .18, 70.}}) {
        glow(painter, {x * W, y * H}, size * 1.6, faint(paints[0], .22));
        lantern(painter, x, y, size, .9);
    }
}

// Planes that meet at sharp edges
void paintFacets(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(33);
    constexpr int columns = 7, rows = 6;
    QPointF net[rows][columns];
    for (int row = 0; row < rows; ++row)
        for (int column = 0; column < columns; ++column)
            net[row][column] = {W * (.42 + column * .11) + 60 * (dice.generateDouble() - .5),
                                H * (row * .24 - .06) + 70 * (dice.generateDouble() - .5)};
    painter.setRenderHint(QPainter::Antialiasing);
    for (int row = 0; row + 1 < rows; ++row)
        for (int column = 0; column + 1 < columns; ++column)
            for (int half : {0, 1}) {
                const auto &one = net[row + half][column + half];
                const QPolygonF face({one, net[row][column + 1], net[row + 1][column]});
                const double part = (column + half * .5) / columns;
                painter.setBrush(faint(paints[dice.bounded(int(paints.size()))],
                                       part * (.12 + .5 * dice.generateDouble())));
                painter.drawPolygon(face);
            }
}

// The first light along the horizon
void paintHorizon(QPainter &painter, const QList<QRgb> &paints) {
    const double y = H * .56;
    const QPointF at(W * .76, y);
    painter.save();
    painter.setClipRect(QRectF(0, 0, W, y));
    glow(painter, at, 560, faint(paints[0], .42));
    glow(painter, at, 200, faint(paints[0], .5));
    painter.restore();
    QLinearGradient along(0, 0, W, 0);
    along.setColorAt(.1, faint(paints[0], 0));
    along.setColorAt(.76, faint(0xffffff, .95));
    along.setColorAt(1, faint(paints[0], .35));
    painter.fillRect(QRectF(0, y - 1.5, W, 3), along);
    QLinearGradient below(0, y, 0, H);
    below.setColorAt(0, faint(paints[1], .5));
    below.setColorAt(1, faint(paints[1], .1));
    painter.fillRect(QRectF(0, y, W, H - y), below);
}

void paintBubbles(QPainter &painter, const QList<QRgb> &paints) {
    for (const auto &[x, y, radius] : {std::array{.8, .34, 150.},
                                       {.62, .17, 62.},
                                       {.94, .66, 84.},
                                       {.67, .58, 40.},
                                       {.955, .13, 46.},
                                       {.56, .42, 24.},
                                       {.735, .74, 26.}}) {
        const QPointF at(x * W, y * H);
        QRadialGradient skin(at, radius);
        skin.setColorAt(0, faint(paints[0], .03));
        skin.setColorAt(.72, faint(paints[0], .12));
        skin.setColorAt(.93, faint(paints[1], .42));
        skin.setColorAt(1, faint(paints[2], .55));
        painter.setPen(Qt::NoPen);
        painter.setBrush(skin);
        painter.drawEllipse(at, radius, radius);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(line(0xffffff, .8, radius * .035 + 1));
        painter.drawArc(QRectF(at.x() - radius * .8, at.y() - radius * .8, radius * 1.6, radius * 1.6),
                        115 * 16, 44 * 16);
    }
}

// Beams from above on an empty stage
void paintSpots(QPainter &painter, const QList<QRgb> &paints) {
    soft(painter, 9, [&](QPainter &p) {
        for (const auto &[top, foot, wide, strength] :
             {std::array{.62, .8, 150., .3}, {.8, .8, 130., .36}, {.99, .8, 150., .3}}) {
            QLinearGradient light(0, -20, 0, H * .84);
            light.setColorAt(0, faint(paints[0], strength));
            light.setColorAt(1, faint(paints[0], strength * .22));
            p.setBrush(light);
            p.drawPolygon(QPolygonF({{top * W - 9, -20},
                                     {top * W + 9, -20},
                                     {foot * W + wide, H * .82},
                                     {foot * W - wide, H * .82}}));
        }
        p.setBrush(faint(paints[0], .4));
        p.drawEllipse(QPointF(W * .8, H * .82), 190, 26);
    });
    QLinearGradient floor(0, H * .8, 0, H);
    floor.setColorAt(0, faint(paints[1], 0));
    floor.setColorAt(1, faint(paints[1], .45));
    painter.fillRect(QRectF(0, H * .8, W, H * .2), floor);
}

// Steps that lead up into the light
void paintSteps(QPainter &painter, const QList<QRgb> &paints) {
    glow(painter, {W * .95, H * .08}, 520, faint(paints[0], .3));
    constexpr int count = 8;
    for (int i = 0; i < count; ++i) {
        const double x = W * (.47 + i * .068), y = H * (.94 - i * .105);
        QLinearGradient face(0, y, 0, H);
        face.setColorAt(0, faint(paints[0], .16 + i * .045));
        face.setColorAt(1, faint(paints[1], .05));
        painter.fillRect(QRectF(x, y, W * .068, H - y), face);
        painter.fillRect(QRectF(x, y, W * .068, 3), faint(0xffffff, .3 + i * .06));
    }
}

// A comet with its tail
void paintComet(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(8);
    for (int i = 0; i < 80; ++i) {
        painter.setBrush(faint(0xffffff, .1 + .35 * dice.generateDouble()));
        painter.drawEllipse(QPointF(W * dice.generateDouble(), H * .8 * dice.generateDouble()), 1.5, 1.5);
    }
    const QPointF head(W * .66, H * .5);
    const auto tail = [&](QPainter &p, double turn, double length, double wide, double strength) {
        const auto along = way(turn, length), side = way(turn + pi / 2, wide);
        QLinearGradient light(head, head + along);
        light.setColorAt(0, faint(paints[0], strength));
        light.setColorAt(1, faint(paints[1], 0));
        p.setBrush(light);
        p.drawPolygon(QPolygonF({head - way(turn, 6), head + along + side, head + along - side}));
    };
    soft(painter, 8, [&](QPainter &p) {
        tail(p, -.62, 760, 100, .6);
        tail(p, -.5, 560, 46, .5);
    });
    tail(painter, -.62, 520, 16, .5);
    glow(painter, head, 90, faint(paints[0], .6));
    painter.setBrush(faint(0xffffff, .95));
    painter.drawEllipse(head, 9, 9);
}

// Fine lines that become clear from left to right and fade again at the right edge
QLinearGradient staffInk(QRgb colour) {
    QLinearGradient along(W * .34, 0, W, 0);
    along.setColorAt(0, faint(colour, 0));
    along.setColorAt(.5, faint(colour, .5));
    along.setColorAt(1, faint(colour, .12));
    return along;
}

// One note. Those that have sounded are pale, and the one that sounds has the only colour.
void paintNote(QPainter &painter, QPointF head, double size, double lean, const QColor &colour,
               bool sounds) {
    if (sounds)
        glow(painter, head, size * 3.4, faint(colour.rgb(), .2));
    painter.setPen(QPen(colour, size * .17, Qt::SolidLine, Qt::FlatCap));
    painter.drawLine(head + QPointF(size * .98, -size * .3), head + QPointF(size * .98, -size * 5));
    painter.setPen(Qt::NoPen);
    painter.setBrush(colour);
    placed(painter, head, lean, size, [&] { painter.drawEllipse(QPointF(), 1.12, .78); });
}

// How clear the notes of a tune are, before the one that sounds and after it
QColor inkOf(const QList<QRgb> &paints, int i, int sounding) {
    return i == sounding ? faint(paints[1], .95)
                         : faint(paints[0], i < sounding ? .22 + .3 * i / qMax(1, sounding) : .2);
}

// Five lines that flow through the picture and carry a tune
void paintStream(QPainter &painter, const QList<QRgb> &paints) {
    const auto at = [](double x, double line) {
        const double t = x / W;
        return QPointF(x, H * (.42 - .075 * std::sin(t * 5.4 - .6) - .08 * t) + line * (12 + 7 * t));
    };
    constexpr double from = W * .34;
    painter.setBrush(Qt::NoBrush);
    for (int line = -2; line <= 2; ++line) {
        QPainterPath path(at(from, line));
        for (double x = from + 10; x <= W + 10; x += 10)
            path.lineTo(at(x, line));
        painter.setPen(QPen(QBrush(staffInk(paints[0])), 1.5));
        painter.drawPath(path);
    }
    static constexpr std::array tune{1., .5, -.5, 0., -1., -1.5, -.5};
    for (int i = 0; i < int(tune.size()); ++i) {
        const double x = W * (.52 + i * .066);
        paintNote(painter, at(x, tune[size_t(i)]), 11 + 7 * x / W, -18 - 7 * std::cos(x / W * 5.4 - .6),
                  inkOf(paints, i, 5), i == 5);
    }
}

// Level staves as in a video that scrolls: what has sounded on the left, nothing on the right
void paintLevel(QPainter &painter, const QList<QRgb> &paints) {
    constexpr double space = 21, middle = H * .36;
    painter.setPen(QPen(QBrush(staffInk(paints[0])), 1.5));
    for (int line = -2; line <= 2; ++line)
        painter.drawLine(QPointF(W * .34, middle + line * space), QPointF(W, middle + line * space));
    static constexpr std::array tune{1.5, .5, 1., 0., .5, -.5};
    for (int i = 0; i < int(tune.size()); ++i)
        paintNote(painter, {W * (.46 + i * .062), middle + tune[size_t(i)] * space}, space * .56, -20,
                  inkOf(paints, i, 5), i == 5);
}

// Dots on an arc, one for every note
void paintCurve(QPainter &painter, const QList<QRgb> &paints) {
    constexpr int count = 13, sounding = 8;
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < count; ++i) {
        const double t = double(i) / (count - 1), size = i == sounding ? 15 : 8;
        const QPointF place(W * (.42 + .52 * t), H * (.5 - .3 * std::sin(t * 2.5 + .25)));
        const auto colour = inkOf(paints, i, sounding);
        if (i == sounding)
            glow(painter, place, 70, faint(paints[1], .22));
        painter.setBrush(colour);
        painter.drawEllipse(place, size, size);
    }
}
} // namespace

Paint Motifs::abstraction(Motif motif) {
    static const QHash<Motif, Paint> all{
        {Motif::Eclipse, paintEclipse},   {Motif::Contours, paintContours},
        {Motif::Threads, paintThreads},   {Motif::Bars, paintBars},
        {Motif::Panes, paintPanes},       {Motif::Mosaic, paintMosaic},
        {Motif::Moonpath, paintMoonpath}, {Motif::Lanterns, paintLanterns},
        {Motif::Facets, paintFacets},     {Motif::Horizon, paintHorizon},
        {Motif::Bubbles, paintBubbles},   {Motif::Spots, paintSpots},
        {Motif::Steps, paintSteps},       {Motif::Comet, paintComet},
        {Motif::Stream, paintStream},     {Motif::Level, paintLevel},
        {Motif::Curve, paintCurve}};
    return all.value(motif);
}
