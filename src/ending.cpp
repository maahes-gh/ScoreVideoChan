#include "ending.h"
#include "designs.h"

// How an end card is laid out, and its designs. Every design names a layout, draws its
// ornaments and leaves the rest to the layout.
namespace {
using namespace Faces;
using namespace Ornaments;

constexpr QChar joiner(0x2060); // cannot be seen and keeps a line from breaking

enum Edge { Thin, Round, Shifted, Marks, Brackets, Twofold, Print, Shining, Open };

struct Layout {
    enum Way { Beside, Mirrored, Below }; // where the message is, seen from the videos
    Way way = Below;
    Face face = clear, small = clear;
    double size = 84;
    Edge edge = Thin;
    double left = side, right = side, top = 78, low = 78; // margins
    double align = .5;                                    // of the message above the videos
    double rule = 0;                                      // room for a line below the message
    double around = 0;                                    // more room above and below the videos
    double text = W;                                      // how wide the message may be
    double delay = .1;
};

// An end card at one moment.
class Closing {
  public:
    Closing(Board &board, const Ending &ending) : b(board), e(ending) {}

    struct Placed {
        Board::Placed words;
        const Shape *heading = nullptr;
        QPointF headingAt;
        QList<QRectF> videos;
        QRectF button, sign;        // the place of the icon, alone and with the name
        QRectF message, frames;     // the message with the button, and all videos
        double rule = 0, named = 0; // named is how wide the name of the maker may be
        Layout layout;
    };
    Placed place(const Layout &);
    void write(const Placed &);
    void video(const QRectF &box, Edge edge, double delay);

    Board &b;
    const Ending &e;

  private:
    // The icon and the name beside it. YouTube lays its button over the icon.
    const Shape &name(const Face &face, double width) {
        const auto text =
            b.opening.maker.isEmpty() ? say("チャンネル登録", "Subscribe") : b.opening.maker;
        return b.shape(text, face, 40 * b.scale, width, 1, 0);
    }
    void sign(const Placed &);
    void bell(const QRectF &box, double part);
};

Closing::Placed Closing::place(const Layout &l) {
    Placed result;
    result.layout = l;
    const bool marked = l.edge == Marks || l.edge == Brackets, sheet = l.edge == Print;
    const double unit = b.scale, apart = 52 * unit;
    const double between = (marked ? 76 : sheet ? 112 : l.edge == Twofold ? 64 : 40) * unit;
    const double around = l.around * unit, above = around + (marked ? 26 : sheet ? 28 : 0) * unit;
    const int count = e.videos;
    const QRectF room(l.left, l.top * unit, W - l.left - l.right, b.H - (l.top + l.low) * unit);
    const bool below = l.way == Layout::Below || !count;
    // Without videos the message stays at its side, where the ornaments leave room for it.
    const double align = !below || (!count && l.way == Layout::Beside) ? 0 : l.align;
    if (count && !e.heading.isEmpty())
        result.heading = &b.shape(e.heading, l.small, 34 * unit, 900, 1, align);
    const double over = result.heading ? result.heading->area.height() + 24 * unit + above : 0;
    const double round = e.button ? 132 * unit : 0;

    // How wide one video is, and what is left for the message
    double wide = 0;
    double width = room.width(), x = room.left() + room.width() * align;
    if (count && !below) {
        wide = ((room.height() - over - (count - 1) * between) / count) * 16 / 9;
        wide = qMin(wide, room.width() * (count > 1 ? .43 : .52));
        width -= wide + 100;
        x = l.way == Layout::Beside ? room.left() : room.left() + wide + 100;
    }
    result.named = qMin(700., width - round - 30 * unit);
    const double beside = round > 0 ? round + 30 * unit + name(l.small, result.named).area.width() : 0;
    Board::Column wanted{.x = x,
                         .align = align,
                         .y = 0,
                         .anchor = 0,
                         .width = qMin(width, count ? l.text : W * .62),
                         .face = l.face,
                         .small = l.small,
                         .size = count ? l.size : l.size * 1.2,
                         .lines = count && below ? 1 : 2,
                         .sign = false,
                         .minor = 34,
                         .room = count && below ? room.height() * .36 : room.height() - round - apart,
                         .delay = l.delay};
    const double said = b.place(wanted).area.height() + l.rule * unit;
    const double text = said + (round > 0 ? (said > 0 ? apart : 0) + round : 0);
    double top = room.top() + (room.height() - text) / 2, sign = 0;
    if (count && below) {
        const double gaps = (said > 0 ? apart : 0) + (round > 0 ? apart : 0) + around;
        const double free = room.height() - said - round - over - gaps;
        wide = qMin(qMin((room.width() - (count - 1) * between) / count, free * 16 / 9), 800 * unit);
        const double high = wide * 9 / 16, all = said + round + over + gaps + high;
        top = room.top() + (room.height() - all) / 2;
        const double y = top + said + (said > 0 ? apart : 0) + over;
        const double across = count * wide + (count - 1) * between;
        for (int i = 0; i < count; ++i)
            result.videos.append(QRectF(
                room.left() + (room.width() - across) * align + i * (wide + between), y, wide, high));
        sign = y + high + around + apart;
    } else {
        sign = top + said + (said > 0 ? apart : 0);
        const double high = wide * 9 / 16, all = over + count * high + (count - 1) * between;
        const double left = l.way == Layout::Beside ? room.right() - wide : room.left();
        for (int i = 0; i < count; ++i)
            result.videos.append(
                QRectF(left, room.center().y() - all / 2 + over + i * (high + between), wide, high));
    }
    wanted.y = top / b.H;
    result.words = b.place(wanted);
    result.rule = result.words.area.bottom() + l.rule * unit / 2 + 8 * unit;
    result.message = result.words.area;
    if (round > 0) {
        result.button = QRectF(x - beside * align, sign, round, round);
        result.sign = QRectF(result.button.topLeft(), QSizeF(beside, round));
        if (!count || !below)
            result.message |= result.sign;
    }
    for (const auto &box : result.videos)
        result.frames |= box;
    if (result.heading) {
        const auto &size = result.heading->area;
        result.headingAt = {result.frames.left() + (result.frames.width() - size.width()) * align,
                            result.frames.top() - over};
    }
    return result;
}

void Closing::write(const Placed &all) {
    const auto &l = all.layout;
    for (int i = 0; i < all.videos.size(); ++i)
        video(all.videos[i], l.edge, l.delay + .3 + i * .15);
    if (all.heading)
        b.write(*all.heading, all.headingAt, b.colours.soft, l.delay + .45, false);
    b.write(all.words);
    if (!all.button.isEmpty())
        sign(all);
}

void Closing::sign(const Placed &all) {
    const auto &box = all.button;
    const double delay = all.layout.delay + .7;
    const double part = b.near(delay, .7);
    if (b.opening.icon.isEmpty())
        bell(box, part);
    else
        b.picture(box, part, part, true);
    const auto &text = name(all.layout.small, all.named);
    b.write(text, {box.right() + 30 * b.scale, box.center().y() - text.area.height() / 2}, b.colours.ink,
            delay + .1, false);
}

void Closing::bell(const QRectF &box, double part) {
    const double r = box.width() / 2 * (.82 + .18 * part);
    const QPointF at = box.center();
    b.p.save();
    b.p.setOpacity(b.p.opacity() * qBound(0., part, 1.));
    b.disc(at, r, faint(b.colours.accent, .24));
    b.p.setPen(QPen(b.colours.accent, r * .05));
    b.p.setBrush(Qt::NoBrush);
    b.p.drawEllipse(at, r, r);
    b.p.translate(at);
    b.p.rotate(11 * b.swing(1.1) * qBound(0., 1 - b.time / finished, 1.)); // rings at the beginning
    b.p.scale(r / 50, r / 50);
    b.p.setPen(Qt::NoPen);
    b.p.setBrush(b.colours.ink);
    QPainterPath shape(QPointF(-23, 13));
    shape.cubicTo(-15, 6, -17, -3, -15, -11);
    shape.cubicTo(-12, -25, 12, -25, 15, -11);
    shape.cubicTo(17, -3, 15, 6, 23, 13);
    shape.closeSubpath();
    b.p.drawPath(shape);
    b.p.drawEllipse(QPointF(0, -23), 4, 4);
    b.p.drawPie(QRectF(-7, 10, 14, 14), 180 * 16, 180 * 16);
    b.p.restore();
}

void Closing::video(const QRectF &box, Edge edge, double delay) {
    const double part = b.near(delay, .9), line = 2.2;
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
    // Until something lies over it, it tells that a video goes here.
    const double r = box.height() * .085;
    const QPointF at = box.center();
    b.p.setPen(Qt::NoPen);
    b.p.setBrush(faint(c.ink, .22));
    b.p.drawPolygon(QPolygonF({at + QPointF(-r * .7, -r), at + QPointF(r, 0), at + QPointF(-r * .7, r)}));
    b.p.restore();
}

// Two columns for a text that is too long for one. They break between phrases.
QStringList halves(const QString &text, int most) {
    if (text.isEmpty())
        return {};
    if (text.size() <= most)
        return {text};
    const auto marked = phrased(text);
    qsizetype best = -1, at = 0;
    for (qsizetype i = 0; i < marked.size(); ++i) {
        if (marked[i] == joiner)
            continue;
        if (at > 0 && marked[i - 1] != joiner &&
            qAbs(2 * at - text.size()) < qAbs(2 * best - text.size()))
            best = at;
        ++at;
    }
    return best > 0 ? QStringList{text.left(best).trimmed(), text.mid(best).trimmed()}
                    : QStringList{text};
}

// ---------------------------------------------------------------- Designs

using L = Layout;

void centre(Closing &c) {
    const auto all = c.place({.rule = 34});
    if (!all.words.area.isEmpty())
        c.b.rule(all.words.area.center().x(), all.rule, 120 * c.b.scale, c.b.colours.accent, 4,
                 c.b.in(.4));
    c.write(all);
}

void small(Closing &c) {
    const auto all = c.place({.way = L::Beside, .size = 54, .edge = Open});
    if (!all.message.isEmpty())
        c.b.disc(all.message.topLeft() + QPointF(8, -40 * c.b.scale), 8 * c.b.in(0), c.b.colours.accent);
    c.write(all);
}

void gentle(Closing &c) {
    c.write(c.place({.way = L::Mirrored, .face = rounded, .small = plex, .size = 72, .edge = Round}));
}

void upright(Closing &c) {
    const auto all = c.place(
        {.way = L::Beside, .face = heavy, .small = plex, .size = 88, .left = side + 46, .delay = .2});
    if (!all.message.isEmpty()) {
        const auto box = all.message.adjusted(0, -14, 0, 14);
        c.b.line({side + 5, box.top()}, {side + 5, box.bottom()}, c.b.colours.accent, 10, c.b.in(0));
    }
    c.write(all);
}

void underline(Closing &c) {
    const auto all = c.place(
        {.way = L::Beside, .face = heavy, .small = plex, .size = 88, .edge = Shifted, .rule = 40});
    if (!all.words.area.isEmpty())
        c.b.line({0, all.rule}, {all.words.area.right() + 40, all.rule}, c.b.colours.accent, 7,
                 c.b.in(0, 1.1));
    c.write(all);
}

void marker(Closing &c) {
    const auto all = c.place({.face = rounded, .small = rounded, .size = 80, .edge = Round});
    highlight(c.b, all.words);
    c.write(all);
}

void gradient(Closing &c) {
    auto all = c.place({.way = L::Mirrored, .face = heavy, .small = clear, .size = 100, .edge = Round});
    twoColours(c.b, all.words);
    c.write(all);
}

void large(Closing &c) {
    ghost(c.b, c.e.title);
    c.write(c.place({.way = L::Beside, .face = heavy, .small = plex, .size = 84, .edge = Shifted}));
}

void slant(Closing &c) {
    leaning(c.b);
    c.write(c.place({.way = L::Beside, .face = heavy, .small = plex, .size = 88, .delay = .25}));
}

void shapes(Closing &c) {
    confetti(c.b);
    c.write(c.place({.face = rounded,
                     .small = rounded,
                     .size = 76,
                     .edge = Round,
                     .left = 330,
                     .right = 330,
                     .text = 860,
                     .delay = .2}));
}

void band(Closing &c) {
    auto all = c.place({.face = heavy, .small = plex, .size = 84, .edge = Shifted, .top = 104});
    if (const auto area = all.words.area; !area.isEmpty()) {
        const auto box =
            QRectF(0, area.top() - 40 * c.b.scale, W * c.b.in(0, 1), area.height() + 66 * c.b.scale);
        c.b.p.fillRect(box, c.b.colours.field);
        c.b.p.fillRect(QRectF(0, box.bottom(), W * c.b.in(.2, 1), 5), c.b.colours.accent);
    }
    c.write(all);
}

void sheets(Closing &c) {
    passing(c.b);
    c.write(c.place(
        {.way = L::Mirrored, .face = heavy, .small = plex, .size = 84, .right = side + 50, .delay = .4}));
}

void strips(Closing &c) {
    ribbons(c.b);
    c.write(c.place({.way = L::Beside, .face = heavy, .small = plex, .edge = Round, .delay = .4}));
}

void split(Closing &c) {
    const auto all =
        c.place({.way = L::Mirrored, .face = heavy, .small = plex, .size = 80, .left = 90, .delay = .4});
    const double edge = c.e.videos ? all.frames.right() + 50 : W * .05, part = c.b.in(0, 1);
    c.b.p.fillRect(QRectF(0, 0, edge * part, c.b.H), c.b.colours.field);
    c.b.p.fillRect(QRectF(edge * part - 8, 0, 8, c.b.H), c.b.colours.accent);
    c.write(all);
}

void framed(Closing &c) {
    edges(c.b);
    c.write(c.place({.face = serif,
                     .small = serif,
                     .size = 78,
                     .left = 220,
                     .right = 220,
                     .top = 126,
                     .low = 126,
                     .delay = .3}));
}

void corners(Closing &c) { c.write(c.place({.face = clear, .small = clear, .size = 78, .edge = Marks})); }

void brackets(Closing &c) {
    c.write(c.place({.way = L::Mirrored,
                     .face = serif,
                     .small = serif,
                     .size = 80,
                     .edge = Brackets,
                     .left = side + 30}));
}

void thread(Closing &c) {
    const auto all = c.place({.way = L::Beside, .face = serif, .small = serif, .size = 72, .edge = Open});
    const double x = c.e.videos ? all.frames.left() - 50 : side - 50;
    c.b.line({x, 0}, {x, c.b.H}, c.b.colours.accent, 2.4, c.b.in(0, 1.4));
    c.write(all);
}

void staff(Closing &c) {
    lines(c.b, c.b.H - 100 * c.b.scale);
    c.write(c.place({.face = serif, .small = serif, .size = 74, .low = 196, .delay = .25}));
}

void ripples(Closing &c) {
    const auto all = c.place({.way = L::Beside, .edge = Round});
    rings(c.b, c.e.videos ? all.frames.center() : QPointF(W * .72, c.b.H / 2));
    c.write(all);
}

void cinema(Closing &c) {
    const auto all = c.place(
        {.face = spaced(clear, .16), .small = spaced(clear, .1), .size = 66, .edge = Open, .rule = 34});
    if (!all.words.area.isEmpty())
        c.b.rule(W / 2, all.rule, W - 2 * side, c.b.colours.accent, 2, c.b.in(0, 1.2));
    c.write(all);
}

// The videos are pictures on a strip of film that runs through the card.
void film(Closing &c) {
    const auto all =
        c.place({.face = spaced(clear, .08), .small = clear, .size = 72, .around = 56, .delay = .3});
    if (c.e.videos) {
        const double high = 52 * c.b.scale, hole = 22 * c.b.scale, step = 58 * c.b.scale;
        const auto strip =
            QRectF(0, all.frames.top() - high, W * c.b.in(0, 1.1), all.frames.height() + 2 * high);
        c.b.p.save();
        c.b.p.setClipRect(strip, Qt::IntersectClip);
        c.b.p.fillRect(strip, faint(c.b.colours.ink, c.b.colours.dark ? .16 : .11));
        c.b.p.setPen(Qt::NoPen);
        c.b.p.setBrush(faint(c.b.colours.paper, c.b.colours.dark ? .7 : .95));
        const double run = c.b.move == Still ? 0 : std::fmod(c.b.seconds * 20, step);
        for (double x = -step + run; x < W + step; x += step)
            for (const double y : {strip.top(), strip.bottom() - high})
                c.b.p.drawRoundedRect(QRectF(x, y + (high - hole) / 2, hole * 1.4, hole), 4, 4);
        c.b.p.restore();
    }
    c.write(all);
}

void glow(Closing &c) {
    const auto all = c.place({.way = L::Mirrored,
                              .face = spaced(broad, .04),
                              .small = spaced(clear, .08),
                              .size = 74,
                              .edge = Shining});
    shine(c.b, all.words);
    c.write(all);
}

void ornament(Closing &c) {
    doubleEdges(c.b);
    c.write(c.place({.face = carved,
                     .small = serif,
                     .size = 76,
                     .edge = Twofold,
                     .left = 230,
                     .right = 230,
                     .top = 128,
                     .low = 128,
                     .delay = .3}));
}

void retro(Closing &c) {
    suns(c.b);
    const auto all =
        c.place({.face = spaced(deco, .06), .small = plex, .size = 82, .edge = Shifted, .delay = .2});
    if (!all.sign.isEmpty()) { // the name would be hard to read on the discs
        const auto box = all.sign.adjusted(-12, -12, 44, 12);
        c.b.p.setPen(Qt::NoPen);
        c.b.p.setBrush(faint(c.b.colours.paper, .72 * c.b.in(.8)));
        c.b.p.drawRoundedRect(box, box.height() / 2, box.height() / 2);
    }
    c.write(all);
}

void moon(Closing &c) {
    moonlight(c.b);
    c.write(c.place({.way = L::Beside, .face = serif, .small = serif, .size = 80, .delay = .4}));
}

void keys(Closing &c) {
    octaves(c.b, c.b.H - 88 * c.b.scale, 34);
    c.write(c.place({.way = L::Beside, .face = rounded, .small = clear, .edge = Round, .low = 222}));
}

void magazine(Closing &c) {
    const double top = 88 * c.b.scale;
    c.b.line({side, top}, {W - side, top}, c.b.colours.ink, 5, c.b.in(0, 1.1));
    c.b.line({side, top + 14}, {W - side, top + 14}, c.b.colours.ink, 1.4, c.b.in(.1, 1.1));
    c.write(c.place({.way = L::Beside,
                     .face = printed,
                     .small = serif,
                     .size = 112,
                     .edge = Open,
                     .top = 150,
                     .delay = .2}));
}

void vertical(Closing &c) {
    // The words stand in columns at the right, the layout has everything else.
    auto rest = c.b.opening;
    rest.title.clear();
    rest.subtitle.clear();
    const double top = c.b.H * .13, room = c.b.H * .74;
    double x = c.e.videos || c.e.button ? W - side : W * .6;
    const auto put = [&](const QString &text, double size, const QColor &colour, double delay,
                         bool title) {
        const auto columns = halves(text, title ? 9 : 26);
        qsizetype most = 1;
        for (const auto &column : columns)
            most = qMax(most, column.size());
        size = qMin(size * c.b.scale, room / (double(most) * 1.12));
        for (int i = 0; i < columns.size(); ++i) {
            const auto &words = c.b.upright(columns[i], spaced(brushed, .06), size, room * 1.1, 1);
            x -= words.area.width();
            c.b.write(words, {x, top + i * size * .5}, colour, delay + i * .15, title);
            x -= size * .5;
        }
        x -= 24;
    };
    put(c.e.title, 104, c.b.colours.ink, .2, true);
    c.b.line({x, top}, {x, top + room}, c.b.colours.accent, 2.4, c.b.in(0, 1.4));
    x -= 40;
    put(c.e.subtitle, 34, c.b.colours.soft, .5, false);
    Board board(c.b, rest);
    Closing others(board, c.e);
    others.write(others.place({.small = brushed, .right = W - x + 40, .delay = .3}));
}

// Everything lies on a card like frosted glass.
void card(Closing &c) {
    const auto all = c.place({.way = c.e.videos ? L::Beside : L::Below,
                              .face = rounded,
                              .small = plex,
                              .size = 70,
                              .left = 230,
                              .right = 230,
                              .top = 170,
                              .low = 170,
                              .delay = .35});
    const auto &tone = c.b.colours;
    const auto box = (all.message | all.frames |
                      (all.heading ? all.heading->area.translated(all.headingAt) : QRectF()))
                         .adjusted(-84, -76, 84, 76);
    const double part = c.b.near(0, 1);
    c.b.p.save();
    c.b.p.setOpacity(part);
    c.b.p.translate(0, 70 * (1 - part));
    c.b.shade(box, 30, 1);
    c.b.p.setBrush(faint(tone.dark ? tone.field : QColor(Qt::white), tone.dark ? .55 : .9));
    c.b.p.setPen(QPen(faint(tone.dark ? QColor(Qt::white) : tone.accent, .35), 1.6));
    c.b.p.drawRoundedRect(box, 30, 30);
    c.b.p.restore();
    c.write(all);
}

void prints(Closing &c) {
    c.write(c.place({.way = L::Mirrored,
                     .face = brushed,
                     .small = plex,
                     .size = 84,
                     .edge = Print,
                     .left = side + 20,
                     .top = 96,
                     .low = 120}));
}

void level(Closing &c) {
    const auto all = c.place({.face = clear, .small = clear, .size = 72, .edge = Round, .low = 210});
    meter(c.b, c.b.H - 106 * c.b.scale);
    c.write(all);
}

// The bar at the lower edge tells how much of the video is left.
void player(Closing &c) {
    const auto all = c.place(
        {.way = L::Mirrored, .face = rounded, .small = plex, .size = 78, .edge = Round, .low = 170});
    const double y = c.b.H - 92 * c.b.scale, wide = W - 2 * side;
    const double played = c.b.move == Still ? .3 : qBound(0., c.b.seconds / c.b.lasts, 1.);
    c.b.p.save();
    c.b.p.setOpacity(c.b.in(.4));
    c.b.p.setPen(Qt::NoPen);
    c.b.p.setBrush(faint(c.b.colours.ink, .16));
    c.b.p.drawRoundedRect(QRectF(side, y - 3, wide, 6), 3, 3);
    c.b.p.setBrush(c.b.colours.accent);
    c.b.p.drawRoundedRect(QRectF(side, y - 3, qMax(6., wide * played), 6), 3, 3);
    c.b.disc({side + wide * played, y}, 11, c.b.colours.accent);
    c.b.p.restore();
    c.write(all);
}

struct Entry {
    Design words;
    Move move;
    bool endless; // something in it never stops
    void (*draw)(Closing &);
};
constexpr const char *plainGroup = "シンプル", *plainGroupE = "Simple", *boldGroup = "モダン",
                     *boldGroupE = "Modern", *lineGroup = "線と枠", *lineGroupE = "Lines and frames",
                     *styleGroup = "雰囲気", *styleGroupE = "Styles";

// Those with the name of a title go with it.
const QList<Entry> &entries() {
    static const QList<Entry> all{
        {{"なし", "None", "エンドカードを付けません。動画は曲の終わりで終わります。",
          "No end card. The video ends with the music.", plainGroup, plainGroupE},
         Still,
         false,
         nullptr},
        {{"センター", "Centred",
          "細い書体のメッセージを上に、動画の枠を下に並べます。どの曲にも合います。",
          "A message in light letters above the videos. Fits every piece.", plainGroup, plainGroupE},
         Rise,
         false,
         centre},
        {{"ミニマル", "Minimal", "左に小さな文字と点を1つ。動画の枠は上下の線だけです。",
          "Small letters and one dot at the left. The videos have a line above and below.", plainGroup,
          plainGroupE},
         Fade,
         false,
         small},
        {{"やわらか", "Gentle", "角の丸い動画の枠を左に、丸みのある文字を右に置きます。",
          "Videos with round corners at the left, round letters at the right.", plainGroup, plainGroupE},
         Rise,
         false,
         gentle},
        {{"レフト", "Left", "左に色の線を立て、太い文字をそろえます。動画の枠は右です。",
          "Heavy letters beside an upright line of colour, videos at the right.", boldGroup, boldGroupE},
         Slide,
         false,
         upright},
        {{"アンダーライン", "Underline", "左端から長い線が伸び、動画の枠にはずらした色の影が付きます。",
          "A long line runs in from the left. The videos have a solid shadow.", boldGroup, boldGroupE},
         Rise,
         false,
         underline},
        {{"マーカー", "Highlighter", "丸みのある太い文字に、マーカーを引きます。",
          "Round, bold letters with the stroke of a highlighter.", boldGroup, boldGroupE},
         Letters,
         false,
         marker},
        {{"グラデーション", "Gradient", "太い文字の中を、2つの色がゆっくり移ります。",
          "Two colours flow through heavy letters.", boldGroup, boldGroupE},
         Focus,
         true,
         gradient},
        {{"ビッグ", "Oversized", "画面に収まらないほど大きな輪郭の文字が、うしろをゆっくり流れます。",
          "The outline of the message drifts behind it, too large for the picture.", boldGroup,
          boldGroupE},
         Rise,
         true,
         large},
        {{"ダイアゴナル", "Diagonal", "斜めの色の面が右から入り、その上に動画の枠が乗ります。",
          "A slanted field comes in from the right and carries the videos.", boldGroup, boldGroupE},
         Slide,
         false,
         slant},
        {{"シェイプ", "Shapes", "丸や四角の図形が、まわりで軽くはずみます。",
          "Circles, squares and waves bounce in around the card.", boldGroup, boldGroupE},
         Bounce,
         true,
         shapes},
        {{"バンド", "Band", "淡い色の帯が画面を横切り、その上にメッセージを置きます。",
          "A pale band crosses the picture and carries the message.", boldGroup, boldGroupE},
         Wipe,
         false,
         band},
        {{"パネル", "Panels", "淡い2枚の面が続けて通り過ぎ、右端に細い帯が残ります。",
          "Two pale sheets pass one after the other and leave a strip at the right.", boldGroup,
          boldGroupE},
         Rise,
         false,
         sheets},
        {{"段違い", "Staggered", "長さの違う5本の帯が右から入り、動画の枠のうしろに並びます。",
          "Five strips of different lengths come in from the right behind the videos.", boldGroup,
          boldGroupE},
         Stretch,
         false,
         strips},
        {{"スプリット", "Split", "左の色の面に動画の枠、右に太い文字を置きます。",
          "Videos on a field of colour at the left, heavy letters at the right.", boldGroup, boldGroupE},
         Wipe,
         false,
         split},
        {{"細枠", "Thin frame", "画面の縁に沿って細い枠が描かれます。",
          "A thin frame is drawn along the edges.", lineGroup, lineGroupE},
         Letters,
         false,
         framed},
        {{"コーナー", "Corners", "動画の枠の四隅に印が寄ります。カメラのファインダーのように。",
          "Four corners close in on each video, as in a viewfinder.", lineGroup, lineGroupE},
         Focus,
         false,
         corners},
        {{"かぎ括弧", "Brackets", "大きなかぎ括弧が開き、動画の枠を挟みます。",
          "Large Japanese brackets open around each video.", lineGroup, lineGroupE},
         Scatter,
         false,
         brackets},
        {{"一筋", "Thread", "メッセージと動画の枠の間に、上から細い線が下ります。静かな曲に。",
          "A thin line comes down between the message and the videos. For quiet pieces.", lineGroup,
          lineGroupE},
         Gather,
         false,
         thread},
        {{"五線", "Staff", "下を五線が横切り、その上に音符が並びます。",
          "Five lines cross the lower part and gather a few notes.", lineGroup, lineGroupE},
         Letters,
         false,
         staff},
        {{"波紋", "Ripples", "動画の枠のうしろに細い輪が広がり、ゆっくり揺れます。",
          "Thin rings spread behind the videos and keep swaying.", lineGroup, lineGroupE},
         Focus,
         true,
         ripples},
        {{"シネマ", "Cinema", "字間を広く取った文字の下に、長い線を引きます。映画の終わりのように。",
          "Widely spaced letters above a long line, like the end of a film.", styleGroup, styleGroupE},
         Gather,
         false,
         cinema},
        {{"フィルム", "Film", "動画の枠が、横に流れるフィルムのコマになります。",
          "The videos are pictures on a strip of film that runs along.", styleGroup, styleGroupE},
         Fade,
         true,
         film},
        {{"グロー", "Glow", "横に広い文字と動画の枠が、ほのかに光ります。暗い背景に合います。",
          "Wide letters and videos with a faint glow. Made for dark backgrounds.", styleGroup,
          styleGroupE},
         Focus,
         true,
         glow},
        {{"飾り罫", "Ornamental", "二重の枠で囲みます。古い楽譜の裏表紙のように。",
          "Double frames, like the back cover of old printed music.", styleGroup, styleGroupE},
         Fade,
         false,
         ornament},
        {{"レトロ", "Retro", "下から重なる円が昇り、古い看板のような文字を照らします。",
          "Discs rise from below under letters like those on an old sign.", styleGroup, styleGroupE},
         Gather,
         false,
         retro},
        {{"月", "Moon", "右に淡い円がゆっくり昇ります。夜の背景に合います。",
          "A pale disc rises at the right. Made for nights.", styleGroup, styleGroupE},
         Focus,
         false,
         moon},
        {{"鍵盤", "Keys", "下に鍵盤が並び、1つだけ色が付きます。ピアノ曲に。",
          "A row of keys at the lower edge, one of them in colour. For the piano.", styleGroup,
          styleGroupE},
         Letters,
         false,
         keys},
        {{"マガジン", "Magazine", "雑誌の1ページのように、罫線の下へ大きな文字を置きます。",
          "Large letters below a rule, like a page of a magazine.", styleGroup, styleGroupE},
         Rise,
         false,
         magazine},
        {{"縦書き", "Vertical", "右端にメッセージを縦に組みます。和の曲に。",
          "The message stands in Japanese columns at the right.", styleGroup, styleGroupE},
         Letters,
         false,
         vertical},
        {{"カード", "Card", "すりガラスのような1枚のカードに、すべてをまとめます。",
          "Everything on one card like frosted glass.", styleGroup, styleGroupE},
         Fade,
         false,
         card},
        {{"写真", "Photographs", "動画の枠を、白い縁の写真のように並べます。",
          "The videos look like photographs with a white rim.", styleGroup, styleGroupE},
         Rise,
         false,
         prints},
        {{"レベルメーター", "Level meter", "音に合わせて動く波形のような線を、下に並べます。",
          "Bars like those of a level meter at the lower edge.", styleGroup, styleGroupE},
         Rise,
         true,
         level},
        {{"ジャケット", "Now playing", "下の再生バーが、動画の終わりまで進みます。",
          "A bar at the lower edge runs until the end of the video.", styleGroup, styleGroupE},
         Rise,
         true,
         player},
    };
    return all;
}
} // namespace

const QList<Design> &endings() {
    static const auto all = [] {
        QList<Design> result;
        for (const auto &entry : entries())
            result.append(entry.words);
        return result;
    }();
    return all;
}

Ending wordsOf(const Ending &ending) {
    auto result = ending;
    if (ending.named)
        return result;
    result.title = say("ご視聴ありがとうございました", "Thank you for watching");
    result.subtitle =
        say("チャンネル登録と高評価をよろしくお願いします", "Please like the video and subscribe");
    result.heading = say("おすすめの動画", "Watch next");
    return result;
}

QString phrased(const QString &text) {
    static const QRegularExpression kana("[ぁ-ゖ]"),
        begins("[\\s　]|(?<=[、。,.!?！？・」』）)])|(?<=[をはがにともへで])(?=[一-龠ァ-ヶA-Za-z])"
               "|(?=ありがと|ございま|くださ|よろし|お願い|お待ち|また)");
    if (!text.contains(kana))
        return text;
    QSet<qsizetype> gaps;
    for (auto it = begins.globalMatch(text); it.hasNext();) {
        const auto match = it.next();
        gaps.insert(match.capturedStart());
        gaps.insert(match.capturedEnd());
    }
    QString result;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (i > 0 && !gaps.contains(i) && !text[i].isLowSurrogate() && text[i].unicode() > 0x2000)
            result += joiner;
        result += text[i];
    }
    return result;
}

int TitleCard::settled(const Ending &ending, int lasts) {
    return ending.on() && ending.motion != Still && entries()[ending.design].endless
               ? never
               : complete(ending, lasts);
}

void TitleCard::paint(QPainter &painter, const Ending &ending, const Opening &maker, const Moment &moment,
                      const Tone &tone, const QColor &accent) {
    const auto &entry = entries()[ending.design];
    if (!entry.draw)
        return;
    const auto words = wordsOf(ending);
    Opening texts;
    texts.motion = ending.motion;
    texts.japanese = ending.japanese;
    texts.latin = ending.latin;
    texts.title = phrased(words.title);
    texts.subtitle = phrased(words.subtitle);
    texts.maker = maker.maker;
    texts.icon = maker.icon; // round, like the button that lies over it
    const Colours colours(tone, accent, ending.colour);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    Board board(painter, prepared(), texts, moment, colours, entry.move);
    Closing closing(board, words);
    entry.draw(closing);
    painter.restore();
}
