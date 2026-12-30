// What the designs of the title look like. Their clock runs faster if the title is short.
#include "designs.h"
#include "lettering.h"

using namespace Faces;
using Column = Board::Column;

namespace Ornaments {
void edges(Board &b) {
    const QRectF box = QRectF(0, 0, W, b.H).adjusted(72, 72, -72, -72);
    QPainterPath half, other; // from the middle of the upper edge to that of the lower one
    for (auto [path, x] : {std::pair{&half, box.left()}, {&other, box.right()}}) {
        path->moveTo(W / 2, box.top());
        path->lineTo(x, box.top());
        path->lineTo(x, box.bottom());
        path->lineTo(W / 2, box.bottom());
        b.trace(*path, b.colours.accent, 3, b.in(0, 1.5));
    }
}

void doubleEdges(Board &b) {
    const QRectF outer = QRectF(0, 0, W, b.H).adjusted(64, 58, -64, -58);
    const double part = b.in(0, 1.4);
    for (const auto &[inset, wide] : {std::pair{0., 3.}, {14., 1.4}}) {
        QPainterPath path;
        path.addRect(outer.adjusted(inset, inset, -inset, -inset));
        b.trace(path, faint(b.colours.ink, .5), wide, part);
    }
}

void suns(Board &b) {
    b.p.save();
    b.p.setClipRect(QRectF(0, 0, W, b.H), Qt::IntersectClip);
    b.p.setPen(Qt::NoPen);
    const double part = b.in(0, 1.3), high = b.H * .36;
    const std::array<std::pair<double, QColor>, 4> rings{{{1., b.colours.field},
                                                          {.76, faint(b.colours.accent, .38)},
                                                          {.52, faint(b.colours.second, .38)},
                                                          {.28, b.colours.field}}};
    for (int i = 0; i < int(rings.size()); ++i) {
        const double r = high * 1.5 * rings[size_t(i)].first * b.in(.08 * i, 1.2);
        b.p.setBrush(rings[size_t(i)].second);
        b.p.setOpacity(part);
        b.p.drawEllipse(QPointF(W / 2, b.H + high * .25), r, r);
    }
    b.p.restore();
}

void moonlight(Board &b) {
    const double part = b.near(0, 2.1), r = b.H * .3;
    const QPointF at(W * .74, b.H * (.62 - .2 * part));
    b.p.save();
    b.p.setClipRect(QRectF(0, 0, W, b.H), Qt::IntersectClip);
    QRadialGradient around(at, r * 1.9);
    around.setColorAt(.5, faint(b.colours.accent, .2 * part));
    around.setColorAt(1, faint(b.colours.accent, 0));
    b.disc(at, r * 1.9, around);
    QLinearGradient face(at - QPointF(r, r), at + QPointF(r, r));
    face.setColorAt(0, faint(b.colours.accent, (b.colours.dark ? .62 : .42) * part));
    face.setColorAt(1, faint(b.colours.second, (b.colours.dark ? .3 : .16) * part));
    b.disc(at, r, face);
    b.p.restore();
}

void octaves(Board &b, double y, int count) {
    const double wide = 58 * b.scale, high = 176 * b.scale, top = y - high / 2;
    const auto key = [&](double x, double width, double height, double delay, const QColor &colour) {
        const double part = b.near(delay, .8);
        b.p.setOpacity(even((b.time - delay) / .3));
        b.p.setBrush(colour);
        b.p.drawRoundedRect(QRectF(x, top + 46 * (1 - part), width, height), 5, 5);
    };
    b.p.save();
    b.p.setPen(Qt::NoPen);
    const double left = W / 2 - count * wide / 2, later = qMin(.035, 1. / count); // than the one before
    const auto white = b.colours.dark ? faint(b.colours.ink, .82) : faint(b.colours.ink, .13);
    for (int i = 0; i < count; ++i)
        key(left + i * wide + 2, wide - 4, high, .2 + i * later, i == 9 ? b.colours.accent : white);
    const auto black =
        b.colours.dark ? mixOf(b.colours.paper, b.colours.ink, .1) : faint(b.colours.ink, .78);
    for (int i = 0; i + 1 < count; ++i)
        if (const int tone = i % 7; tone != 2 && tone != 6)
            key(left + (i + 1) * wide - wide * .3, wide * .6, high * .6, .32 + i * later, black);
    b.p.restore();
}

void lines(Board &b, double y) {
    const double gap = 19 * b.scale;
    for (int i = 0; i < 5; ++i)
        b.line({0, y + (i - 2) * gap}, {W, y + (i - 2) * gap}, faint(b.colours.ink, .45), 1.8,
               b.in(i * .07, 1.25));
    // A few notes on it, the last one in the colour of the light
    static constexpr std::array places{-1, 0, 2, 1, 3, 2};
    for (int i = 0; i < int(places.size()); ++i) {
        const double part = Pace::spring((b.time - .5 - i * .1) / .5);
        if (b.time < .5 + i * .1)
            continue;
        const QPointF at(W / 2 + (i - 2.5) * 118 * b.scale, y - places[size_t(i)] * gap / 2);
        const auto colour = i + 1 == int(places.size()) ? b.colours.accent : b.colours.ink;
        b.p.save();
        b.p.translate(at);
        b.p.scale(qMax(.01, part), qMax(.01, part));
        const bool up = places[size_t(i)] < 1;
        b.p.fillRect(
            QRectF(up ? gap * .52 : -gap * .62, up ? -gap * 3.3 : gap * .1, gap * .11, gap * 3.2),
            colour);
        b.p.rotate(-22);
        b.p.setPen(Qt::NoPen);
        b.p.setBrush(colour);
        b.p.drawEllipse(QPointF(), gap * .66, gap * .48);
        b.p.restore();
    }
}

void rings(Board &b, QPointF centre) {
    b.p.save();
    b.p.setClipRect(QRectF(0, 0, W, b.H), Qt::IntersectClip);
    b.p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 6; ++i) {
        const double part = b.near(i * .11, 1.6);
        const double r = b.H * (.2 + .15 * i) * part + 7 * b.swing(7, -i * .12);
        b.p.setPen(QPen(faint(b.colours.accent, part * (.62 - i * .095)), 3.2 - i * .3));
        b.p.drawEllipse(centre, r * 1.12, r);
    }
    b.p.restore();
}

void meter(Board &b, double y) {
    const int count = 57;
    const double step = 15 * b.scale;
    b.p.setPen(Qt::NoPen);
    b.p.setBrush(b.colours.accent);
    for (int i = 0; i < count; ++i) {
        const double from = i - (count - 1) / 2., near = std::exp(-from * from / 260);
        const double sway = .55 + .45 * std::sin(i * 1.9) * std::cos(i * .7 + 1);
        const double alive = 1 + .35 * b.swing(1.1 + i % 5 * .17, i * .37);
        const double high =
            (6 + 92 * near * sway * alive * Pace::spring((b.time - .25 - qAbs(from) * .012) / .8)) *
            b.scale * b.in(.2);
        b.p.drawRoundedRect(QRectF(W / 2 + from * step - 3, y - high / 2, 6 * b.scale, qMax(0., high)), 3,
                            3);
    }
}

void ribbons(Board &b) {
    static constexpr std::array<std::pair<double, double>, 5> all{
        {{.36, .1}, {.27, .3}, {.41, 0}, {.23, .4}, {.32, .2}}}; // length and delay
    const double high = b.H / double(all.size());
    for (size_t i = 0; i < all.size(); ++i) {
        const double part = b.in(all[i].second, 1), x = W * (1 - all[i].first * part);
        b.p.fillRect(QRectF(x, double(i) * high, W - x, high + 1),
                     faint(b.colours.field, (i % 2) ? .62 : .9));
        b.p.fillRect(QRectF(x, double(i) * high, 6 * part, high + 1), b.colours.accent);
    }
}

void leaning(Board &b) {
    const double part = b.in(0, 1.2);
    b.p.save();
    b.p.setClipRect(QRectF(0, 0, W, b.H), Qt::IntersectClip);
    b.p.setPen(Qt::NoPen);
    const auto band = [&](double x, double wide, const QColor &colour, double shown) {
        const double lean = b.H * .55;
        QPolygonF shape({{x + lean, 0}, {x + lean + wide, 0}, {x + wide, b.H}, {x, b.H}});
        shape.translate((1 - shown) * 900, 0);
        b.p.setBrush(colour);
        b.p.drawPolygon(shape);
    };
    band(1130, 900, faint(b.colours.field, .75), part);
    band(1070, 14, b.colours.accent, b.in(.15, 1.2));
    band(1030, 5, faint(b.colours.accent, .6), b.in(.3, 1.2));
    b.p.restore();
}

void confetti(Board &b) {
    const auto &c = b.colours;
    b.p.save();
    const auto put = [&](double x, double y, double delay, double turn, auto draw) {
        const double part = Pace::spring((b.time - delay) / .7);
        if (b.time <= delay)
            return;
        b.p.save();
        b.p.translate(W * x, b.H * y + 9 * b.swing(5.5, x + y));
        b.p.rotate(turn + 5 * b.swing(8, x));
        b.p.scale(qMax(.01, part), qMax(.01, part));
        draw();
        b.p.restore();
    };
    const auto solid = [&](const QColor &colour) {
        b.p.setPen(Qt::NoPen);
        b.p.setBrush(colour);
    };
    const auto hollow = [&](const QColor &colour, double wide) {
        b.p.setPen(QPen(colour, wide, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        b.p.setBrush(Qt::NoBrush);
    };
    put(.13, .2, 0, 0, [&] {
        solid(faint(c.accent, .55));
        b.p.drawEllipse(QPointF(), 74, 74);
    });
    put(.215, .13, .1, 0, [&] {
        hollow(c.second, 9);
        b.p.drawEllipse(QPointF(), 34, 34);
    });
    put(.88, .22, .15, 18, [&] {
        solid(faint(c.second, .5));
        b.p.drawRoundedRect(QRectF(-58, -58, 116, 116), 14, 14);
    });
    put(.1, b.H > W ? .87 : .8, .2, -12, [&] { // below the arrow of an upright card
        hollow(c.accent, 9);
        QPolygonF wave;
        for (int i = 0; i <= 60; ++i)
            wave.append(QPointF(i * 3 - 90, 16 * std::sin(i / 60. * 6 * std::numbers::pi)));
        b.p.drawPolyline(wave);
    });
    put(.9, .78, .25, 0, [&] {
        solid(faint(c.accent, .5));
        b.p.drawPie(QRectF(-86, -86, 172, 172), 0, 180 * 16);
    });
    put(.8, .86, .35, 0, [&] {
        solid(faint(c.second, .8));
        for (int i = 0; i < 9; ++i)
            b.p.drawEllipse(QPointF(i % 3 * 26 - 26, i / 3 * 26 - 26), 5, 5);
    });
    put(.76, .13, .3, 30, [&] {
        hollow(c.accent, 8);
        b.p.drawPolygon(QPolygonF({{0, -30}, {28, 20}, {-28, 20}}));
    });
    b.p.restore();
}

void shine(Board &b, const Board::Placed &all) {
    for (const auto &[words, at, brush, delay, title] : all.words) {
        if (!title)
            continue;
        b.halo(*words, at, b.colours.dark ? b.colours.accent : b.colours.field,
               b.in(.5, 1.2) * (.8 + .2 * b.swing(3.4)));
    }
}

void passing(Board &b) {
    if (b.move != Still) {
        const double tail = b.in(.55, .95);
        for (const auto &[head, colour] :
             {std::pair{b.in(0, .85), b.colours.field}, {b.in(.16, .85), faint(b.colours.accent, .55)}})
            b.p.fillRect(QRectF(W * tail, 0, W * qMax(0., head - tail), b.H), colour);
    }
    const double stay = b.in(.75, .8);
    b.p.fillRect(QRectF(W - 40 * stay, 0, 40 * stay, b.H), b.colours.field);
    b.p.fillRect(QRectF(W - 40 * stay - 6, 0, 6, b.H * stay), b.colours.accent);
}

void highlight(Board &b, const Board::Placed &all) {
    if (!all.words.isEmpty() && all.words.first().title) {
        const auto &[words, at, brush, delay, title] = all.words.first();
        for (int i = 0; i < words->lines.size(); ++i) {
            const auto line = words->lines[i].translated(at);
            const QRectF stroke(line.left() - 22, line.bottom() - words->size * .36, line.width() + 44,
                                words->size * .44);
            b.p.fillRect(
                QRectF(stroke.x(), stroke.y(), stroke.width() * b.in(.45 + i * .15, .9), stroke.height()),
                faint(b.colours.accent, b.colours.dark ? .45 : .42));
        }
    }
}

void twoColours(Board &b, Board::Placed &all) {
    if (!all.words.isEmpty() && all.words.first().title) {
        auto &words = all.words.first();
        QLinearGradient shades(0, 0, words.shape->area.width(), words.shape->area.height());
        const double drift = .06 * b.swing(9);
        shades.setColorAt(0, b.colours.accent);
        shades.setColorAt(qBound(0., .55 + drift, 1.), b.colours.second);
        shades.setColorAt(1, b.colours.accent);
        words.brush = shades;
    }
}

void ghost(Board &b, const QString &text) {
    if (!text.isEmpty()) {
        // An outline of the same words, far too large for the picture
        const auto &ghost = b.shape(text, heavy, qMin(520., b.H * .52), 1e5, 1, 0);
        const double x = 40 - 26 * b.seconds * (b.move == Still ? 0 : 1);
        b.p.save();
        b.p.setOpacity(b.near(0, 1.4) * (b.colours.dark ? .3 : .34));
        b.p.translate(x, b.H * .1);
        b.p.setBrush(Qt::NoBrush);
        b.p.setPen(QPen(b.colours.accent, 2.4));
        for (const auto &letter : ghost.letters)
            if (letter.box.left() + x < W)
                b.p.drawPath(letter.outline());
        b.p.restore();
    }
}
void screen(Board &b, const QRectF &box, Edge edge, double delay, const QImage &picture) {
    const double part = b.near(delay, .9), line = 2.2 * qMax(1., b.scale);
    const auto &c = b.colours;
    if (part <= 0)
        return;
    const auto paper = c.dark ? faint(c.field, .6) : faint(Qt::white, .66);
    const double corner = edge == Round || edge == Shining ? 22 * b.scale : 0;
    const auto place = [&](const QRectF &r, double round) { b.p.drawRoundedRect(r, round, round); };
    b.p.save();
    b.p.setOpacity(even((b.time - delay) / .45));
    b.p.translate(0, 44 * (1 - part));
    if (edge == Shifted) // a solid shadow
        b.p.fillRect(box.translated(18 * b.scale * part, 18 * b.scale * part), faint(c.accent, .42));
    if (edge == Print) {
        const auto sheet = box.adjusted(-20 * b.scale, -20 * b.scale, 20 * b.scale, 58 * b.scale);
        b.shade(sheet, 0, .8);
        b.p.fillRect(sheet, c.dark ? mixOf(c.paper, c.ink, .84) : QColor(Qt::white));
    } else if (edge == Round) {
        b.shade(box, corner, .7);
    } else if (edge == Shining) {
        b.p.setBrush(Qt::NoBrush);
        for (int i = 1; i <= 9; ++i) {
            const double far = i * 3.2;
            b.p.setPen(QPen(faint(c.accent, .13 * (1 - i / 10.) * (.85 + .15 * b.swing(3.4))), 6.4));
            place(box.adjusted(-far, -far, far, far), corner + far);
        }
    }
    b.p.setPen(Qt::NoPen);
    b.p.setBrush(edge == Print || edge == Shifted ? mixOf(c.paper, c.field, .85) : paper);
    place(box, corner);
    if (!picture.isNull()) {
        QBrush brush(picture);
        brush.setTransform(QTransform::fromTranslate(box.x(), box.y())
                               .scale(box.width() / picture.width(), box.height() / picture.height()));
        b.p.setRenderHint(QPainter::SmoothPixmapTransform);
        b.p.setBrush(brush);
        place(box, corner);
    }
    b.p.setBrush(Qt::NoBrush);
    b.p.setPen(QPen(faint(c.accent, .85), line, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    if (edge == Thin || edge == Round || edge == Shining || edge == Shifted)
        place(box, corner);
    if (edge == Twofold) {
        place(box, 0);
        b.p.setPen(QPen(faint(c.ink, .5), 1.4));
        place(box.adjusted(-11, -11, 11, 11), 0);
    }
    if (edge == Open)
        for (const double y : {box.top(), box.bottom()})
            b.rule(box.center().x(), y, box.width(), c.accent, 3, b.in(delay + .1, .9));
    if (edge == Marks || edge == Brackets) {
        const double open = b.in(delay, 1), arm = (edge == Marks ? 46 : 74) * b.scale;
        const double far = 16 * b.scale + 60 * (1 - open);
        const auto around = box.adjusted(-far, -far, far, far);
        b.p.setPen(QPen(c.accent, edge == Marks ? 5 : 7, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        for (const double x : {1., -1.})
            for (const double y : {1., -1.}) {
                if (edge == Brackets && x != y)
                    continue;
                const QPointF at(x > 0 ? around.left() : around.right(),
                                 y > 0 ? around.top() : around.bottom());
                b.p.drawPolyline(QPolygonF({at + QPointF(0, y * arm), at, at + QPointF(x * arm, 0)}));
            }
    }
    // It tells that a video goes here, or that the picture belongs to one.
    const double r = box.height() * .085;
    const QPointF at = box.center();
    if (!picture.isNull())
        b.disc(at, r * 1.9, faint(Qt::white, .82));
    b.p.setPen(Qt::NoPen);
    b.p.setBrush(picture.isNull() ? faint(c.ink, .22) : QColor(40, 40, 46));
    b.p.drawPolygon(QPolygonF({at + QPointF(-r * .7, -r), at + QPointF(r, 0), at + QPointF(-r * .7, r)}));
    b.p.restore();
}
} // namespace Ornaments
using namespace Ornaments;

namespace Designs {
void centre(Board &b) {
    const auto all = b.place({.rule = 44});
    if (all.lower)
        b.rule(W / 2, all.rule, 120 * b.scale, b.colours.accent, 4, b.in(.5));
    b.write(all);
}

void small(Board &b) {
    const auto all = b.place(
        {.x = side + 40, .align = 0, .y = .86, .anchor = 1, .width = 1100, .size = 62, .minor = 28});
    b.disc({side + 8, all.words.isEmpty() ? all.area.center().y() : all.title.center().y()},
           9 * b.near(.05, .5), b.colours.accent);
    b.write(all);
}

void left(Board &b) {
    const auto all = b.place({.x = side + 64,
                              .align = 0,
                              .width = W - 2 * side - 64,
                              .face = heavy,
                              .small = plex,
                              .size = 116});
    b.line({side + 16, all.area.top() - 10}, {side + 16, all.area.bottom() + 10}, b.colours.accent, 10,
           b.in(0, .7));
    b.write(all);
}

void underline(Board &b) {
    const auto all = b.place({.x = side,
                              .align = 0,
                              .y = .84,
                              .anchor = 1,
                              .face = heavy,
                              .small = clear,
                              .size = 100,
                              .rule = 40,
                              .sign = false});
    b.line({0, all.rule}, {W - side, all.rule}, b.colours.ink, 3, b.in(0, 1.3));
    b.line({0, all.rule}, {side + 220 * b.scale, all.rule}, b.colours.accent, 9, b.in(.35, .9));
    b.write(all);
    b.sign(W - side, all.rule + 34 * b.scale, 1, 72 * b.scale);
}

void cinema(Board &b) {
    const auto all = b.place(
        {.face = spaced(carved, .3), .small = spaced(serif, .16), .size = 84, .minor = 28, .delay = .3});
    const double wide = qMin(W - 2 * side, qMax(420., all.area.width() * .6));
    for (const double y : {all.area.top() - 62 * b.scale, all.area.bottom() + 62 * b.scale})
        b.rule(W / 2, y, wide, faint(b.colours.ink, .5), 1.6, b.in(0, 1.6));
    b.write(all);
}

void frame(Board &b) {
    edges(b);
    b.write(b.place(
        {.width = W - 480, .face = serif, .small = serif, .size = 98, .room = b.H - 260, .delay = .5}));
}

void corners(Board &b) {
    const auto all = b.place({.width = W - 460, .size = 100, .room = b.H - 280});
    const double open = 1 - b.in(0, 1);
    const auto box =
        all.area.adjusted(-90, -70, 90, 70).adjusted(-160 * open, -110 * open, 160 * open, 110 * open);
    const double arm = 54;
    b.p.setPen(QPen(faint(b.colours.accent, 1 - open), 5, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    b.p.setBrush(Qt::NoBrush);
    for (const double x : {1., -1.})
        for (const double y : {1., -1.}) {
            const QPointF at(x > 0 ? box.left() : box.right(), y > 0 ? box.top() : box.bottom());
            b.p.drawPolyline(QPolygonF({at + QPointF(0, y * arm), at, at + QPointF(x * arm, 0)}));
        }
    b.write(all);
}

void split(Board &b) {
    const double edge = W * .36, part = b.in(0, 1);
    b.p.fillRect(QRectF(0, 0, edge * part, b.H), b.colours.field);
    b.p.fillRect(QRectF(edge * part - 8, 0, 8, b.H), b.colours.accent);
    const double size = qMin(380., b.H * .44);
    const QRectF box(edge / 2 - size / 2 - 4, (b.H - size) / 2, size, size);
    b.p.save();
    b.p.setClipRect(QRectF(0, 0, edge * part, b.H), Qt::IntersectClip);
    if (b.opening.icon.isEmpty())
        b.artwork(box, b.near(.35));
    else
        b.picture(box, b.near(.35), b.near(.35));
    b.p.restore();
    auto rest = b.opening;
    rest.icon.clear();
    Board texts(b, rest);
    texts.write(texts.place({.x = edge + 110,
                             .align = 0,
                             .width = W - edge - 110 - side,
                             .face = heavy,
                             .small = plex,
                             .size = 92,
                             .delay = .45}));
}

void blocks(Board &b) {
    const auto all =
        b.place({.x = side, .align = 0, .y = .8, .anchor = 1, .face = heavy, .small = plex, .size = 124});
    b.p.fillRect(QRectF(side, all.area.top() - 58 * b.scale, 150 * b.scale * b.in(.9, .7), 16 * b.scale),
                 b.colours.accent);
    b.write(all);
}

void large(Board &b) {
    ghost(b, b.opening.title);
    b.write(b.place({.x = side,
                     .align = 0,
                     .y = .88,
                     .anchor = 1,
                     .face = heavy,
                     .small = plex,
                     .size = 104,
                     .room = b.H * .6,
                     .delay = .3}));
}

void marker(Board &b) {
    const auto all = b.place({.face = rounded, .small = rounded, .size = 100});
    highlight(b, all);
    b.write(all);
}

void gradient(Board &b) {
    auto all = b.place({.face = heavy, .small = clear, .size = 128});
    twoColours(b, all);
    b.write(all);
}

void outline(Board &b) {
    const auto all =
        b.place({.x = side, .align = 0, .face = heavy, .small = clear, .size = 132, .rule = 36});
    b.line({side, all.rule}, {side + 300 * b.scale, all.rule}, b.colours.accent, 5, b.in(.8));
    b.write(all);
}

void card(Board &b) {
    const double icon = b.opening.icon.isEmpty() ? 0 : 190 * b.scale;
    const double beside = icon > 0 ? icon + 60 : 0;
    auto rest = b.opening;
    rest.icon.clear();
    Board texts(b, rest);
    auto wanted = Column{.x = 0,
                         .align = 0,
                         .width = 1240 - beside,
                         .face = rounded,
                         .small = plex,
                         .size = 76,
                         .minor = 30,
                         .room = b.H - 340,
                         .delay = .4};
    auto all = texts.place(wanted);
    const double wide = all.area.width() + beside;
    const QRectF box(W / 2 - wide / 2 - 80, b.H / 2 - qMax(icon, all.area.height()) / 2 - 70, wide + 160,
                     qMax(icon, all.area.height()) + 140);
    const double part = b.near(0, 1);
    b.p.save();
    b.p.setOpacity(part);
    b.p.translate(0, 70 * (1 - part));
    b.shade(box, 30, 1);
    b.p.setBrush(faint(b.colours.dark ? b.colours.field : QColor(Qt::white), b.colours.dark ? .55 : .94));
    b.p.setPen(QPen(faint(b.colours.dark ? QColor(Qt::white) : b.colours.accent, .35), 1.6));
    b.p.drawRoundedRect(box, 30, 30);
    b.p.restore();
    if (icon > 0)
        b.picture(QRectF(box.x() + 80, b.H / 2 - icon / 2, icon, icon), b.near(.25), b.near(.25));
    wanted.x = box.x() + 80 + beside;
    texts.write(texts.place(wanted));
}

void jacket(Board &b) {
    const double size = qMin(500., b.H * .56), apart = 100;
    const double width = W - 2 * side - size - apart;
    auto rest = b.opening;
    rest.icon.clear();
    Board texts(b, rest);
    auto wanted = Column{.x = 0,
                         .align = 0,
                         .width = width,
                         .face = rounded,
                         .small = plex,
                         .size = 84,
                         .minor = 32,
                         .room = size - 80,
                         .delay = .35};
    auto all = texts.place(wanted);
    const double wide = qMax(all.area.width(), 560.), start = W / 2 - (size + apart + wide) / 2;
    const QRectF box(start, (b.H - size) / 2 - 10, size, size);
    const double part = b.near(0, 1.1);
    b.p.save();
    b.p.translate(-110 * (1 - part), 0);
    b.shade(box, b.opening.icon.isEmpty() ? size * .04 : b.corner(size), part);
    if (b.opening.icon.isEmpty())
        b.artwork(box, part);
    else
        b.picture(box, 1, part);
    b.p.restore();
    wanted.x = start + size + apart;
    wanted.y = (b.H / 2 - 40) / b.H;
    texts.write(texts.place(wanted));
    // The bar of a player runs for as long as the title is there.
    const double y = box.bottom() - 6,
                 played = b.move == Still ? .3 : qBound(0., b.seconds / b.lasts, 1.);
    b.p.save();
    b.p.setOpacity(b.in(.6));
    b.p.setPen(Qt::NoPen);
    b.p.setBrush(faint(b.colours.ink, .16));
    b.p.drawRoundedRect(QRectF(wanted.x, y - 3, wide, 6), 3, 3);
    b.p.setBrush(b.colours.accent);
    b.p.drawRoundedRect(QRectF(wanted.x, y - 3, qMax(6., wide * played), 6), 3, 3);
    b.disc({wanted.x + wide * played, y}, 10, b.colours.accent);
    b.p.restore();
}

void circle(Board &b) {
    const double radius = b.H * .41, part = b.in(0, 1.5);
    QPainterPath ring;
    ring.arcMoveTo(QRectF(W / 2 - radius, b.H / 2 - radius, 2 * radius, 2 * radius), 90);
    ring.arcTo(QRectF(W / 2 - radius, b.H / 2 - radius, 2 * radius, 2 * radius), 90, -359.99);
    b.trace(ring, faint(b.colours.accent, .75), 3, part);
    const double turn = (part + (b.move == Still ? 0 : b.seconds / 24)) * 2 * std::numbers::pi;
    b.disc({W / 2 + radius * std::sin(turn), b.H / 2 - radius * std::cos(turn)}, 13, b.colours.accent);
    b.write(b.place({.width = radius * 1.76,
                     .face = serif,
                     .small = serif,
                     .size = 100,
                     .lines = 3,
                     .room = radius * 1.45,
                     .delay = .35}));
}

void slant(Board &b) {
    leaning(b);
    const auto all = b.place({.x = side,
                              .align = 0,
                              .y = .2,
                              .anchor = 0,
                              .width = 1150,
                              .face = heavy,
                              .small = plex,
                              .size = 116,
                              .sign = false,
                              .room = b.H * .56,
                              .delay = .3});
    b.write(all);
    b.sign(W - side, b.H - 170 * b.scale, 1, 84 * b.scale);
}

void shapes(Board &b) {
    confetti(b);
    b.write(b.place({.width = W - 760, .face = rounded, .small = rounded, .size = 104, .delay = .25}));
}

void level(Board &b) {
    const auto all = b.place({.face = clear, .small = clear, .size = 100, .rule = 170});
    meter(b, all.rule);
    b.write(all);
}

void staff(Board &b) {
    const auto all = b.place({.face = serif, .small = serif, .size = 104, .rule = 190});
    lines(b, all.rule);
    b.write(all);
}

void typing(Board &b) {
    b.write(b.place({.x = side, .align = 0, .face = plex, .small = plex, .size = 96, .delay = .1}));
}

void magazine(Board &b) {
    const double top = qMax(96., b.H * .13);
    b.line({side, top}, {W - side, top}, b.colours.ink, 5, b.in(0, 1.1));
    b.line({side, top + 14}, {W - side, top + 14}, b.colours.ink, 1.4, b.in(.1, 1.1));
    const auto all = b.place({.x = side,
                              .align = 0,
                              .y = (top + 78) / b.H,
                              .anchor = 0,
                              .face = printed,
                              .small = serif,
                              .size = 168,
                              .sign = false,
                              .minor = 36,
                              .room = b.H - top - 260 * b.scale,
                              .delay = .2});
    b.write(all);
    const double low = b.H - 84;
    b.line({side, low - 96 * b.scale}, {W - side, low - 96 * b.scale}, b.colours.accent, 3,
           b.in(.4, 1.1));
    b.sign(side, low - 72 * b.scale, 0, 76 * b.scale);
}

void band(Board &b) {
    auto all =
        b.place({.width = W - 2 * side, .face = heavy, .small = plex, .size = 108, .room = b.H - 260});
    // What follows keeps away from the band.
    const double apart = all.title.isEmpty() ? 0 : 58 * b.scale;
    for (auto &words : all.words)
        words.at.ry() += words.title ? -apart / 2 : apart / 2;
    all.sign.ry() += apart / 2;
    if (const auto title = all.title.translated(0, -apart / 2); apart > 0) {
        const double part = b.in(0, 1);
        const QRectF box(0, title.top() - 54 * b.scale, W * part, title.height() + 108 * b.scale);
        b.p.fillRect(box, b.colours.field);
        b.p.fillRect(QRectF(0, box.bottom(), W * b.in(.2, 1), 6), b.colours.accent);
    }
    b.write(all);
}

void glow(Board &b) {
    const auto all = b.place({.face = spaced(broad, .04), .small = spaced(clear, .1), .size = 92});
    shine(b, all);
    b.write(all);
}

void profile(Board &b) {
    auto rest = b.opening;
    rest.icon.clear();
    Board texts(b, rest);
    const double size = b.opening.icon.isEmpty() ? 0 : qMin(250., b.H * .27) * b.scale,
                 gap = 62 * b.scale;
    const auto wanted = [&](double y) {
        return Column{.y = y,
                      .anchor = 0,
                      .face = rounded,
                      .small = plex,
                      .size = 88,
                      .room = b.H - size - gap - 170,
                      .delay = .4};
    };
    const double high = texts.place(wanted(0)).area.height();
    const double top = (b.H - (size > 0 ? size + gap : 0) - high) / 2;
    if (size > 0)
        b.picture(QRectF(W / 2 - size / 2, top, size, size), b.near(.05), b.near(.05, .5), true);
    texts.write(texts.place(wanted((top + (size > 0 ? size + gap : 0)) / b.H)));
}

void vertical(Board &b) {
    const double top = b.H * .13, room = b.H * .74;
    double x = W * .8;
    if (!b.opening.title.isEmpty()) {
        const auto &title = b.upright(b.opening.title, spaced(brushed, .06), 118 * b.scale, room, 2);
        x -= title.area.width();
        b.write(title, {x, top}, b.colours.ink, .25, true);
    }
    x -= 58;
    b.line({x, top}, {x, top + room}, b.colours.accent, 2.4, b.in(0, 1.4));
    x -= 48;
    double low = top;
    for (const auto &text : {b.opening.subtitle, b.opening.credit}) {
        if (text.isEmpty())
            continue;
        const auto &words = b.upright(text, spaced(brushed, .1), 34 * b.scale, room * .8, 2);
        x -= words.area.width();
        b.write(words, {x, top + 6}, b.colours.soft, .6, false);
        low = qMax(low, top + words.area.height());
        x -= 40;
    }
    b.sign(side, b.H - 84 - 84 * b.scale, 0, 84 * b.scale);
}

void ornament(Board &b) {
    doubleEdges(b);
    const auto all = b.place({.width = W - 520,
                              .face = printed,
                              .small = serif,
                              .size = 108,
                              .rule = 78,
                              .room = b.H - 270,
                              .delay = .4});
    if (all.lower) {
        const double grown = b.in(.7);
        for (const double way : {-1., 1.})
            b.line({W / 2 + way * 26, all.rule}, {W / 2 + way * (26 + 170 * b.scale), all.rule},
                   b.colours.ink, 1.8, grown);
        b.p.save();
        b.p.translate(W / 2, all.rule);
        b.p.rotate(45);
        const double half = 8 * grown;
        b.p.fillRect(QRectF(-half, -half, 2 * half, 2 * half), b.colours.accent);
        b.p.restore();
    }
    b.write(all);
}

void retro(Board &b) {
    suns(b);
    b.write(b.place({.y = .12,
                     .anchor = 0,
                     .face = spaced(deco, .06),
                     .small = plex,
                     .size = 116,
                     .room = b.H * .41, // the largest ring begins below it
                     .delay = .3}));
}

// Two sheets pass, and a stripe of the last one stays at the edge.
void sheets(Board &b) {
    const auto all = b.place({.x = side + 20,
                              .align = 0,
                              .width = W - 2 * side - 120,
                              .face = heavy,
                              .small = plex,
                              .size = 120,
                              .delay = .62});
    passing(b);
    b.write(all);
}

void thread(Board &b) {
    const auto all = b.place({.y = .54,
                              .face = spaced(serif, .06),
                              .small = serif,
                              .size = 92,
                              .room = b.H - 360,
                              .delay = .6});
    const auto colour = faint(b.colours.ink, .55);
    b.line({W / 2, 0}, {W / 2, all.area.top() - 52}, colour, 1.8, b.in(0, 1.1));
    b.line({W / 2, all.area.bottom() + 52}, {W / 2, b.H}, colour, 1.8, b.in(.7, 1.1));
    b.disc({W / 2, all.area.top() - 52}, 6 * b.near(.75, .6), b.colours.accent);
    b.write(all);
}

void opposite(Board &b) {
    auto title = b.opening, names = b.opening;
    title.credit.clear();
    title.maker.clear();
    title.icon.clear();
    names.title.clear();
    names.subtitle.clear();
    QPainterPath line;
    line.moveTo(side, b.H * .5);
    line.lineTo(W - side, b.H * .36);
    b.trace(line, faint(b.colours.accent, .9), 2.4, b.in(0, 1.4));
    Board upper(b, names), lower(b, title);
    upper.write(upper.place({.x = W - side,
                             .align = 1,
                             .y = .1,
                             .anchor = 0,
                             .small = clear,
                             .minor = 32,
                             .room = b.H * .24,
                             .delay = .2}));
    lower.write(lower.place({.x = side,
                             .align = 0,
                             .y = .9,
                             .anchor = 1,
                             .face = heavy,
                             .small = clear,
                             .size = 124,
                             .room = b.H * .36,
                             .delay = .4}));
}

// A row of keys, one of which is held.
void keys(Board &b) {
    const auto all = b.place({.face = rounded, .small = clear, .size = 100, .rule = 230});
    octaves(b, all.rule, 14);
    b.write(all);
}

void ripples(Board &b) {
    rings(b, {W / 2, b.H / 2});
    b.write(b.place(
        {.width = W - 700, .face = spaced(serif, .04), .small = serif, .size = 96, .delay = .35}));
}

// Two columns under their own rules, like the programme of a concert.
void programme(Board &b) {
    auto title = b.opening, names = b.opening;
    title.credit.clear();
    title.maker.clear();
    title.icon.clear();
    names.title.clear();
    names.subtitle.clear();
    const double top = b.H * .3, second = side + 520;
    b.line({side, top}, {second - 70, top}, b.colours.ink, 3, b.in(0, .9));
    b.line({second, top}, {W - side, top}, b.colours.ink, 3, b.in(.14, .9));
    b.fillSquare({side, top - 34}, 14 * b.near(.5, .6), b.colours.accent);
    Board left(b, names), right(b, title);
    left.write(left.place({.x = side,
                           .align = 0,
                           .y = (top + 44) / b.H,
                           .anchor = 0,
                           .width = 450,
                           .small = plex,
                           .minor = 30,
                           .room = b.H - top - 110,
                           .delay = .25}));
    right.write(right.place({.x = second,
                             .align = 0,
                             .y = (top + 40) / b.H,
                             .anchor = 0,
                             .width = W - side - second,
                             .face = heavy,
                             .small = plex,
                             .size = 120,
                             .lines = 3,
                             .room = b.H - top - 110,
                             .delay = .3}));
}

// A line across the middle opens to a field.
void window(Board &b) {
    const auto all = b.place({.width = W - 560, .size = 96, .room = b.H - 280, .delay = .7});
    const double wide = qMax(900., all.area.width() + 260), high = all.area.height() + 170;
    const double along = b.in(0, .8), open = b.in(.4, .9);
    const QRectF box(W / 2 - wide * along / 2, all.area.center().y() - qMax(3., high * open) / 2,
                     wide * along, qMax(3., high * open));
    b.p.fillRect(box, open > 0 ? faint(b.colours.field, .86) : b.colours.accent);
    for (const double y : {box.top(), box.bottom()})
        b.rule(W / 2, y, wide, b.colours.accent, 3, along);
    b.p.save();
    b.p.setClipRect(box, Qt::IntersectClip);
    b.write(all);
    b.p.restore();
}

// The paper band around a record, with the title in a column.
void obi(Board &b) {
    const double wide = 330 * b.scale, x = W - side - wide, down = b.in(0, 1);
    b.p.fillRect(QRectF(x, 0, wide, b.H * down), b.colours.field);
    b.p.fillRect(QRectF(x - 9, 0, 9, b.H * b.in(.12, 1)), b.colours.accent);
    if (!b.opening.title.isEmpty()) {
        const auto &title = b.upright(b.opening.title, spaced(brushed, .05), 104 * b.scale, b.H * .8, 2);
        b.write(title, {x + (wide - title.area.width()) / 2, b.H * .1}, b.colours.ink, .45, true);
    }
    auto names = b.opening;
    names.title.clear();
    Board rest(b, names);
    rest.write(rest.place({.x = side,
                           .align = 0,
                           .y = .88,
                           .anchor = 1,
                           .width = x - 2 * side,
                           .small = serif,
                           .minor = 40,
                           .delay = .35}));
}

void moon(Board &b) {
    moonlight(b);
    b.write(b.place({.x = side,
                     .align = 0,
                     .y = .84,
                     .anchor = 1,
                     .width = W * .62,
                     .face = spaced(serif, .04),
                     .small = serif,
                     .size = 104,
                     .delay = .45}));
}

// Five strips of different lengths, each at its own moment.
void strips(Board &b) {
    ribbons(b);
    b.write(b.place({.x = side,
                     .align = 0,
                     .width = W * .56,
                     .face = heavy,
                     .small = plex,
                     .size = 104,
                     .lines = 3,
                     .delay = .5}));
}

void quotes(Board &b) {
    const auto all = b.place(
        {.width = W - 640, .face = serif, .small = serif, .size = 100, .room = b.H - 300, .delay = .35});
    const double open = b.in(0, 1), arm = 96 * b.scale;
    const auto box = all.area.adjusted(-110, -74, 110, 74);
    b.p.save();
    b.p.setPen(
        QPen(faint(b.colours.accent, even(b.time / .3)), 7, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    b.p.setBrush(Qt::NoBrush);
    for (const double way : {1., -1.}) {
        const auto corner = way > 0 ? box.topLeft() : box.bottomRight();
        const auto at = all.area.center() + (corner - all.area.center()) * open;
        b.p.drawPolyline(QPolygonF({at + QPointF(way * arm, 0), at, at + QPointF(0, way * arm * 1.25)}));
    }
    b.p.restore();
    b.write(all);
}

// With a stub to tear off, which carries the maker.
void ticket(Board &b) {
    auto rest = b.opening;
    rest.icon.clear();
    rest.maker.clear();
    Board texts(b, rest);
    const double wide = 1480, stub = 350, high = qMin(560., b.H * .62), notch = 26;
    const QRectF box((W - wide) / 2, (b.H - high) / 2, wide, high);
    const double cut = box.right() - stub;
    QPainterPath paper;
    paper.addRoundedRect(box, 22, 22);
    for (const double y : {box.top(), box.bottom()}) {
        QPainterPath hole;
        hole.addEllipse(QPointF(cut, y), notch, notch);
        paper -= hole;
    }
    const double part = b.near(0, 1);
    b.p.save();
    b.p.setOpacity(even(b.time / .4));
    b.p.translate(0, 90 * (1 - part));
    b.p.save();
    b.p.setClipPath(paper, Qt::IntersectClip);
    b.p.fillRect(box, b.colours.dark ? b.colours.field : mixOf(Qt::white, b.colours.field, .25));
    b.p.fillRect(QRectF(cut, box.top(), stub, high), faint(b.colours.accent, .3));
    b.p.restore();
    b.p.setPen(QPen(faint(b.colours.accent, .7), 2));
    b.p.setBrush(Qt::NoBrush);
    b.p.drawPath(paper);
    b.p.setPen(QPen(faint(b.colours.ink, .45), 3, Qt::CustomDashLine, Qt::FlatCap));
    auto dashes = b.p.pen();
    dashes.setDashPattern({4, 4});
    b.p.setPen(dashes);
    const double low = box.top() + notch + 14;
    b.p.drawLine(QPointF(cut, low), QPointF(cut, low + (high - 2 * notch - 28) * b.in(.45, .8)));
    b.p.restore();
    texts.write(texts.place({.x = box.left() + 80,
                             .align = 0,
                             .width = wide - stub - 150,
                             .face = heavy,
                             .small = plex,
                             .size = 84,
                             .minor = 30,
                             .room = high - 110,
                             .delay = .45}));
    const QPointF middle(cut + stub / 2, b.H / 2);
    const double icon = qMin(210., high * .4);
    if (!b.opening.icon.isEmpty())
        b.picture(QRectF(middle.x() - icon / 2, middle.y() - icon / 2 - 26, icon, icon), b.near(.5),
                  b.near(.5));
    if (!b.opening.maker.isEmpty()) {
        const auto &name = b.shape(b.opening.maker, plex, 34, stub - 60, 2, .5);
        b.write(name,
                {middle.x() - name.area.width() / 2, b.opening.icon.isEmpty()
                                                         ? middle.y() - name.area.height() / 2
                                                         : middle.y() + icon / 2 + 6},
                b.colours.ink, .7, false);
    }
}
} // namespace Designs
