#include "board.h"
#include "lettering.h"
#include <QImageReader>

namespace {
QFont fontOf(const QString &family, const Face &face, double size) {
    QFont font(family);
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setWeight(QFont::Weight(face.weight));
    font.setPixelSize(qMax(1, qRound(size)));
    if (face.spacing != 0)
        font.setLetterSpacing(QFont::AbsoluteSpacing, face.spacing * size);
    return font;
}

struct Family {
    QString japanese, latin;
    Family(const Opening &o, const Face &face)
        : japanese(o.japanese.isEmpty() ? face.japanese : o.japanese),
          latin(o.latin.isEmpty() ? face.latin : o.latin) {}
};

Fonts fontsOf(const Family &family, const Face &face, double size) {
    Fonts fonts{Wording{}};
    fonts.japanese = fontOf(family.japanese, face, size);
    fonts.latin = fontOf(family.latin, face, size);
    return fonts;
}

// Breaks the text into lines and tells how wide the widest is.
double breakLines(QTextLayout &layout, double width) {
    double widest = 0;
    layout.beginLayout();
    for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(width);
        widest = qMax(widest, line.naturalTextWidth());
    }
    layout.endLayout();
    return widest;
}

// As large as wanted, or smaller until the lines are enough. One line may be a little
// smaller than two would be. The lines of a longer text have about the same length.
Shape setLevel(const QString &text, const Family &family, const Face &face, double wanted, double width,
               int most, double align) {
    Shape shape;
    QTextLayout layout(text);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    double size = wanted;
    const auto fits = [&](double room, int lines) {
        return breakLines(layout, room) <= room + 1 && layout.lineCount() <= lines;
    };
    const auto resize = [&](double to) {
        size = to;
        layout.setFormats(fontsOf(family, face, size).parts(text));
    };
    for (int lines = 1; lines <= most; ++lines) {
        const double smallest = lines == most ? 12 : wanted * .62;
        for (resize(wanted); size > smallest && !fits(width, lines);)
            resize(size * .95);
        if (fits(width, lines))
            break;
    }
    const int lines = layout.lineCount();
    double room = width;
    if (lines > 1)
        while (room > size && fits(room * .96, lines))
            room *= .96;
    breakLines(layout, room);
    const auto fonts = fontsOf(family, face, size);
    const double step = qMax(fonts.height(), size * 1.18);
    for (int i = 0; i < layout.lineCount(); ++i) {
        auto line = layout.lineAt(i);
        line.setPosition(QPointF(0, i * step + fonts.ascent() - line.ascent()));
        QRectF ink;
        const auto first = shape.letters.size();
        for (const auto &run : line.glyphRuns()) {
            const auto glyphs = run.glyphIndexes();
            const auto places = run.positions();
            for (int k = 0; k < glyphs.size(); ++k) {
                auto path = run.rawFont().pathForGlyph(glyphs[k]);
                if (path.isEmpty())
                    continue;
                path.translate(places[k]);
                const auto box = path.boundingRect();
                ink |= box;
                shape.letters.append(Letter(path, box, i));
            }
        }
        std::sort(shape.letters.begin() + first, shape.letters.end(),
                  [](const Letter &a, const Letter &b) { return a.box.left() < b.box.left(); });
        shape.lines.append(ink);
        shape.area |= ink;
    }
    const auto corner = shape.area.topLeft();
    const double broad = shape.area.width();
    for (int i = 0; i < shape.lines.size(); ++i) {
        const double x = (broad - shape.lines[i].width()) * align - shape.lines[i].left();
        for (auto &letter : shape.letters)
            if (letter.line == i) {
                letter.path.translate(x, -corner.y());
                letter.box.translate(x, -corner.y());
            }
        shape.lines[i].translate(x, -corner.y());
    }
    shape.area.moveTo(0, 0);
    shape.size = size;
    return shape;
}

// In columns from the right to the left. Western words lie on their side.
Shape setUpright(const QString &text, const Family &family, const Face &face, double wanted,
                 double height, int most) {
    struct Cell {
        QString text;
        bool lying;
    };
    QList<Cell> cells;
    for (const QChar c : text) {
        const bool western = c.unicode() < 0x2000;
        if (western && !cells.isEmpty() && cells.last().lying)
            cells.last().text += c;
        else
            cells.append({QString(c), western});
    }
    static const QString turned("ー〜～…‥―−（）「」『』【】〈〉《》［］｛｝：；＝→←"), corner("、。，．"),
        small("ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ");
    Shape shape;
    // Breaks into columns of a height and tells how many there are and how far they reach.
    const auto arrange = [&](double size, double height) {
        shape = {};
        const QFontMetricsF metrics(fontOf(family.latin, face, size));
        const double step = size * (1.04 + face.spacing), apart = size * 1.45;
        const double rise = metrics.capHeight() / 2;
        double y = 0;
        int column = 0;
        for (const auto &[words, lying] : cells) {
            const double length = lying ? metrics.horizontalAdvance(words) + size * .1 : step;
            if (y > 0 && y + length > height) {
                y = 0;
                ++column;
            }
            QPainterPath path;
            QTransform place;
            if (lying) {
                path.addText(0, rise, fontOf(family.latin, face, size), words);
                place.translate(-column * apart, y);
                place.rotate(90);
            } else {
                path.addText(-size / 2, size * .38, fontOf(family.japanese, face, size), words);
                place.translate(-column * apart, y + step / 2);
                if (turned.contains(words))
                    place.rotate(90);
                else if (corner.contains(words))
                    place.translate(size * .58, -size * .58);
                else if (small.contains(words))
                    place.translate(size * .09, -size * .09);
            }
            path = place.map(path);
            if (!path.isEmpty())
                shape.letters.append(Letter(path, path.boundingRect(), column));
            y += length;
        }
        shape.size = size;
        double lowest = 0;
        for (const auto &letter : shape.letters)
            lowest = qMax(lowest, letter.box.bottom());
        return std::pair{column + 1, lowest};
    };
    const auto fits = [&](double size, double room, int columns) {
        const auto [used, lowest] = arrange(size, room);
        return used <= columns && lowest <= room * 1.02;
    };
    double size = wanted;
    for (int columns = 1; columns <= most; ++columns) {
        const double smallest = columns == most ? 14 : wanted * .62;
        for (size = wanted; size > smallest && !fits(size, height, columns);)
            size *= .95;
        if (fits(size, height, columns)) {
            // Columns of about the same length
            double room = height;
            while (columns > 1 && room > size * 2 && fits(size, room * .95, columns))
                room *= .95;
            arrange(size, room);
            break;
        }
    }
    for (const auto &letter : shape.letters)
        shape.area |= letter.box;
    for (auto &letter : shape.letters) {
        letter.path.translate(-shape.area.topLeft());
        letter.box.translate(-shape.area.topLeft());
    }
    shape.area.moveTo(0, 0);
    shape.lines = {shape.area};
    return shape;
}
} // namespace

double even(double part) {
    part = qBound(0., part, 1.);
    return part * part * (3 - 2 * part);
}
QColor faint(QColor colour, double part) {
    colour.setAlphaF(float(colour.alphaF() * qBound(0., part, 1.)));
    return colour;
}

Colours::Colours(const Tone &tone, const QColor &light, int chosen) {
    auto tint = glowOf(chosen, light);
    double other = tint.hue - 48; // of the second colour
    double pale = .65;            // how light the marks are on a pale ground
    if (chosen == Glows::Beside) {
        tint.chroma = .13; // few marks, unlike the wide light of the keys
        other = glowOf(chosen, light, 1).hue;
        pale = .61; // a contrast of 3 on every background
    } else if (!chosen && !tone.dark && tint.chroma < .1) {
        tint = {.82, .1, 268}; // on white, where the warm light would be brown
        other = tint.hue - 48;
    }
    dark = tone.dark;
    ink = tone.ink;
    paper = tone.paper;
    soft = faint(ink, .72);
    accent = colourOf({dark ? .8 : pale, tint.chroma * .85, tint.hue});
    second = colourOf({dark ? .78 : pale + .01, tint.chroma * (dark ? .8 : .85), other});
    field = colourOf({dark ? .36 : .925, tint.chroma * (dark ? .42 : .3), tint.hue});
    if (dark) { // yellow and orange would be a muddy brown, so it is mostly a lighter ground
        const auto ground = tintOf(paper);
        field = mixOf(colourOf({.34, qMin(ground.chroma * 2, .075), ground.hue}), field, .15);
    }
}

void TitleCard::Store::tidy() {
    if (shapes.size() > 200) {
        shapes.clear();
        halo = {}; // names one of them
    }
    if (icons.size() > 4)
        icons.clear();
}

TitleCard::Store &TitleCard::prepared() {
    store->tidy();
    return *store;
}

const Shape &TitleCard::Store::shape(const QString &key, const std::function<Shape()> &make) {
    const auto found = shapes.find(key);
    return found != shapes.end() ? found->second : shapes.emplace(key, make()).first->second;
}

const QImage &TitleCard::Store::icon(const QString &path) {
    const auto key = path + QFileInfo(path).lastModified().toString(Qt::ISODateWithMs);
    auto &image = icons[key];
    if (image.isNull()) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        auto all = reader.read();
        if (all.isNull()) {
            icons.erase(key);
            throw say("アイコンの画像を読み込めません。\n",
                      "The image of the icon could not be read.\n") +
                QDir::toNativeSeparators(path);
        }
        const int most = qMin(all.width(), all.height());
        all = all.copy((all.width() - most) / 2, (all.height() - most) / 2, most, most);
        image = all.scaled(QSize(960, 960).boundedTo(all.size()), Qt::KeepAspectRatio,
                           Qt::SmoothTransformation)
                    .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    return image;
}

const Shape &Board::shape(const QString &text, const Face &face, double size, double width, int lines,
                          double align) {
    const auto family = Family(opening, face);
    const auto key = QStringList{text,
                                 family.japanese,
                                 family.latin,
                                 QString::number(face.weight),
                                 QString::number(face.spacing),
                                 QString::number(size),
                                 QString::number(width),
                                 QString::number(lines),
                                 QString::number(align)}
                         .join('\n');
    return store.shape(key, [&] { return setLevel(text, family, face, size, width, lines, align); });
}

const Shape &Board::upright(const QString &text, const Face &face, double size, double height, int most) {
    const auto family = Family(opening, face);
    const auto key = QStringList{"|",
                                 text,
                                 family.japanese,
                                 family.latin,
                                 QString::number(size),
                                 QString::number(height),
                                 QString::number(face.spacing),
                                 QString::number(most)}
                         .join('\n');
    return store.shape(key, [&] { return setUpright(text, family, face, size, height, most); });
}

double Board::signWidth(double size) {
    const double name = opening.maker.isEmpty()
                            ? 0
                            : maker(size).area.width() + (opening.icon.isEmpty() ? 0 : size * .32);
    return name + (opening.icon.isEmpty() ? 0 : size);
}

void Board::sign(double x, double y, double align, double size, double delay) {
    if (!signs())
        return;
    x -= signWidth(size) * align;
    const double part = near(delay, .7);
    if (!opening.icon.isEmpty()) {
        picture(QRectF(x, y, size, size), part, part);
        x += size * 1.32;
    }
    if (opening.maker.isEmpty())
        return;
    const auto &name = maker(size);
    write(name, QPointF(x, y + (size - name.area.height()) / 2), colours.ink, delay + .1, false);
}

void Board::halo(const Shape &text, QPointF at, const QColor &colour, double part) {
    const auto transform = p.transform();
    const TitleCard::Store::Halo wanted{&text, at, colour, transform,
                                        QSize(p.device()->width(), p.device()->height())};
    if (!(store.halo == wanted)) {
        auto layer = emptyLayer(wanted.size);
        QPainter painter(&layer);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setTransform(transform);
        painter.translate(at);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colour);
        for (const auto &letter : text.letters)
            painter.drawPath(letter.path);
        painter.end();
        store.halos = {blurred(layer, 44 * transform.m11()), blurred(layer, 16 * transform.m11())};
        store.halo = wanted;
    }
    p.save();
    p.resetTransform();
    p.setOpacity(part);
    for (const auto &image : store.halos)
        p.drawImage(0, 0, image);
    p.restore();
}

void Board::shade(const QRectF &box, double corner, double part) {
    constexpr int edges = 22; // many faint ones look soft
    p.setPen(Qt::NoPen);
    p.setBrush(faint(QColor(0, 0, 0, 2), part));
    for (int i = edges; i > 0; --i) {
        const double far = 46 * std::pow(double(i) / edges, 1.5);
        p.drawRoundedRect(box.adjusted(-far, 14 - far, far, 14 + far), corner + far, corner + far);
    }
}

void Board::picture(QRectF box, double part, double opacity, bool ring) {
    const auto &image = store.icon(opening.icon);
    const auto grown =
        move == Bounce ? Pace::jelly(part) : Pace::Size{.82 + .18 * part, .82 + .18 * part};
    const auto centre = box.center();
    box.setSize({box.width() * grown.wide, box.height() * grown.high});
    box.moveCenter(centre);
    p.save();
    p.setOpacity(p.opacity() * qBound(0., opacity, 1.));
    // The painter's own scaling skips pixels, which shows on small icons.
    const auto device = p.transform().mapRect(box);
    const int pixels = qMax(1, qRound(device.width()));
    QBrush brush(pixels < image.width()
                     ? image.scaled(pixels, pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     : image);
    const double unit = box.width() / brush.textureImage().width();
    brush.setTransform(QTransform::fromTranslate(box.x(), box.y()).scale(unit, unit));
    p.setPen(Qt::NoPen);
    p.setBrush(brush);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawRoundedRect(box, corner(box.width()), corner(box.width()));
    if (ring) {
        const double wide = box.width() * .03;
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(colours.accent, wide));
        const auto around = box.adjusted(-2.2 * wide, -2.2 * wide, 2.2 * wide, 2.2 * wide);
        p.drawRoundedRect(around, corner(around.width()), corner(around.width()));
    }
    p.restore();
}

Board::Placed Board::place(const Column &c) {
    small = c.small;
    Placed result;
    const double room = c.room > 0 ? c.room : H - 150;
    for (double shrink = 1;; shrink *= .93) {
        const double unit = scale * shrink;
        result = {};
        double y = 0;
        const auto add = [&](const QString &text, const Face &face, double size, int lines, double gap,
                             const QColor &colour, double delay, bool title) {
            if (text.isEmpty())
                return;
            const auto &words = shape(text, face, size * unit, c.width, lines, c.align);
            if (y > 0)
                y += gap * unit;
            result.words.append({&words, {c.x - words.area.width() * c.align, y}, colour, delay, title});
            result.area |= words.area.translated(result.words.last().at);
            y += words.area.height();
        };
        add(opening.title, c.face, c.size, c.lines, 0, colours.ink, c.delay, true);
        result.title = result.area;
        add(opening.subtitle, c.small, c.minor * 1.12, 2, c.minor * .95, colours.soft, c.delay + .3,
            false);
        result.rule = y + (c.rule / 2 + c.minor * .5) * unit;
        const bool upper = y > 0;
        result.lower = !opening.credit.isEmpty() || (c.sign && signs());
        if (result.lower && upper)
            y += c.rule * unit;
        add(opening.credit, c.small, c.minor, 2, c.minor * 1.15, colours.soft, c.delay + .45, false);
        if (c.sign && signs()) {
            result.signSize = c.minor * 2.1 * unit;
            if (y > 0)
                y += c.minor * 1.25 * unit;
            result.sign = {c.x, y};
            const double wide = signWidth(result.signSize);
            result.area |= QRectF(c.x - wide * c.align, y, wide, result.signSize);
            y += result.signSize;
        }
        const double top = H * c.y - y * c.anchor;
        for (auto &words : result.words)
            words.at.ry() += top;
        result.area.translate(0, top);
        result.title.translate(0, top);
        result.rule += top;
        result.sign.ry() += top;
        column = c;
        if (y <= room || shrink < .3)
            return result;
    }
}

void Board::write(const Placed &placed) {
    for (const auto &[words, at, brush, delay, title] : placed.words)
        write(*words, at, brush, delay, title);
    if (placed.signSize > 0)
        sign(placed.sign.x(), placed.sign.y(), column.align, placed.signSize, column.delay + .6);
}

// How long the letters of a text need until all of them have arrived.
static double lengthOf(Move way, int count, qsizetype lines, double each) {
    const double after = count * each;
    switch (way) {
    case Rise:
        return .95 + after * .5 + double(lines - 1) * .1;
    case Bounce:
        return .75 + after * 1.2;
    case Slide:
        return .85 + after * .7;
    case Gather:
        return 1.7;
    case Wipe:
        return 1.2;
    case Halves:
        return 1.05 + double(lines - 1) * .12;
    case Block:
        return 1.23 + double(lines - 1) * .14;
    case Scatter:
    case Type:
        return 1.45;
    default:
        return 1.1 + after;
    }
}

void Board::write(const Shape &text, QPointF at, const QBrush &brush, double delay, bool title) {
    if (text.letters.isEmpty())
        return;
    const auto way = title || move == Still || move == Rise || move == Wipe || move == Type ? move : Fade;
    if (time >= finished || way == Still) {
        fill(text, at, brush);
        return;
    }
    if (time <= delay)
        return;
    const int count = int(text.letters.size());
    const double each = qMin(.05, .7 / count); // between two letters
    // What comes late and is long hurries, or its last letters would jump to their places.
    const double hurry = lengthOf(way, count, text.lines.size(), each) / qMax(.1, finished - delay);
    const double since = (time - delay) * qMax(1., hurry);
    p.save();
    const double before = p.opacity();
    // A letter may be scaled and turned around the middle of its foot.
    const auto one = [&](const Letter &letter, QPointF shift, double opacity, Pace::Size grown = {1, 1},
                         double turn = 0) {
        if (opacity <= 0 || grown.wide <= 0 || grown.high <= 0)
            return;
        p.setOpacity(before * qMin(1., opacity));
        QTransform place;
        place.translate(at.x() + shift.x(), at.y() + shift.y());
        if (turn != 0 || grown.wide != 1 || grown.high != 1) {
            const auto foot = QPointF(letter.box.center().x(), text.lines[letter.line].bottom());
            place.translate(foot.x(), foot.y());
            place.rotate(turn);
            place.scale(grown.wide, grown.high);
            place.translate(-foot.x(), -foot.y());
        }
        p.setBrush(brush.style() == Qt::SolidPattern ? brush : along(brush, at));
        p.drawPath(place.map(letter.path));
    };
    p.setPen(Qt::NoPen);
    switch (way) {
    case Rise: // out of a slit below each line, as a wave
        for (int i = 0, n = 0; i < text.lines.size(); ++i) {
            const auto line = text.lines[i].translated(at);
            const double far = line.height() * 1.15 + 12;
            p.save();
            p.setClipRect(line.adjusted(-20, -12, 20, 10), Qt::IntersectClip);
            for (const auto &letter : text.letters)
                if (letter.line == i)
                    one(letter, {0, far * (1 - Pace::arrive((since - i * .1 - n++ * each * .5) / .95))},
                        1);
            p.restore();
        }
        break;
    case Letters:
        for (int i = 0; i < count; ++i) {
            const double now = since - i * each;
            one(text.letters[i], {0, text.size * .34 * (1 - Pace::arrive(now / .85))}, even(now / .3));
        }
        break;
    case Slide: // The first ones are the farthest ahead and stretch as they run.
        for (int i = 0; i < count; ++i) {
            const double now = since - i * each * .7, part = Pace::arrive(now / .85);
            one(text.letters[i], {-text.size * 1.1 * (1 - part), 0}, even(now / .28),
                {1 + .5 * (1 - part), 1});
        }
        break;
    case Bounce:
        for (int i = 0; i < count; ++i) {
            const double now = since - i * each * 1.2;
            one(text.letters[i], {}, now / .08, Pace::jelly(now / .75));
        }
        break;
    case Stretch: // grows out of the line it stands on
        for (int i = 0; i < count; ++i) {
            const double now = since - i * each;
            one(text.letters[i], {}, now / .05, {1, Pace::rush(now / .8)});
        }
        break;
    case Tilt:
        for (int i = 0; i < count; ++i) {
            const double now = since - i * each, part = Pace::arrive(now / .9);
            one(text.letters[i], {0, text.size * .3 * (1 - part)}, even(now / .3), {1, 1},
                -24 * (1 - part));
        }
        break;
    case Scatter: // in an order of their own, which is the same every time
        for (int i = 0; i < count; ++i) {
            const double turn = std::fmod(i * .618034 + .31, 1) * qMin(.75, count * .07);
            const double now = since - turn, grown = .86 + .14 * Pace::arrive(now / .7);
            one(text.letters[i], {}, even(now / .55), {grown, grown});
        }
        break;
    case Halves: // The upper half comes from the left and the lower one from the right.
        for (int i = 0; i < text.lines.size(); ++i) {
            const auto line = text.lines[i].translated(at);
            const double now = since - i * .12, far = text.size * 1.4 * (1 - Pace::rush(now / 1.05));
            for (const double sign : {-1., 1.}) {
                auto half = line.adjusted(-200, -14, 200, 14);
                (sign < 0 ? half.setBottom(line.center().y()) : half.setTop(line.center().y()));
                p.save();
                p.setClipRect(half, Qt::IntersectClip);
                for (const auto &letter : text.letters)
                    if (letter.line == i)
                        one(letter, {sign * far, 0}, even(now / .5));
                p.restore();
            }
        }
        break;
    case Gather: {
        const double part = Pace::arrive(since / 1.7), middle = text.area.width() * column.align;
        for (const auto &letter : text.letters)
            one(letter, {(letter.box.center().x() - middle) * .3 * (1 - part), 0}, even(since / .9));
        break;
    }
    case Wipe: {
        const double part = Pace::rush(since / 1.2);
        const auto area = text.area.translated(at).adjusted(-20, -20, 20, 20);
        p.setClipRect(QRectF(area.x(), area.y(), area.width() * part, area.height()), Qt::IntersectClip);
        fill(text, at, brush);
        break;
    }
    case Block: // Two bars pass each line, and the second one leaves the text behind.
        for (int i = 0; i < text.lines.size(); ++i) {
            const auto line = text.lines[i].translated(at).adjusted(-14, -10, 14, 10);
            const double now = since - i * .14;
            const double first = Pace::rush(now / .75), second = Pace::rush((now - .14) / .75),
                         tail = Pace::rush((now - .38) / .85);
            p.save();
            p.setClipRect(QRectF(line.x(), line.y(), line.width() * tail, line.height()),
                          Qt::IntersectClip);
            for (const auto &letter : text.letters)
                if (letter.line == i)
                    one(letter, {}, 1);
            p.restore();
            p.setOpacity(before);
            const auto bar = [&](double from, double to, const QColor &colour) {
                p.fillRect(QRectF(line.x() + line.width() * from, line.y(),
                                  line.width() * qMax(0., to - from), line.height()),
                           colour);
            };
            bar(qMax(second, tail), first, colours.field);
            bar(tail, second, colours.accent);
        }
        break;
    case Type: {
        const double pace = qMin(.09, 1.3 / count);
        const int shown = qMin(count, int(since / pace) + 1);
        for (int i = 0; i < shown; ++i)
            one(text.letters[i], {}, 1);
        if (title && int(since * 2.6) % 2 == 0) {
            const auto &last = text.letters[shown - 1];
            const auto line = text.lines[last.line].translated(at);
            p.setOpacity(before);
            p.fillRect(QRectF(at.x() + last.box.right() + text.size * .1, line.y(), text.size * .06,
                              line.height()),
                       colours.accent);
        }
        break;
    }
    case Focus:
        blur(text, at, brush, since);
        break;
    case Trace:
        for (int i = 0; i < count; ++i) {
            const double now = since - i * each;
            if (now <= 0)
                continue;
            // The line gives way to the letter, so that nothing is left to vanish at the end.
            p.setOpacity(before * (1 - even((now - .5) / .6)));
            trace(text.letters[i].outline().translated(at), brush.color(), qMax(1.6, text.size * .02),
                  even(now / .7));
            one(text.letters[i], {}, even((now - .4) / .5));
            p.setBrush(Qt::NoBrush);
        }
        break;
    default:
        p.setOpacity(before * even(since / .8));
        fill(text, at + QPointF(0, 16 * (1 - Pace::arrive(since / .9))), brush);
    }
    p.restore();
}

void Board::fill(const Shape &text, QPointF at, const QBrush &brush) {
    p.save();
    p.translate(at);
    p.setPen(Qt::NoPen);
    p.setBrush(brush);
    for (const auto &letter : text.letters)
        p.drawPath(letter.path);
    p.restore();
}

void Board::trace(const QPainterPath &path, const QColor &colour, double wide, double part) {
    if (part <= 0)
        return;
    p.save();
    p.setBrush(Qt::NoBrush);
    QPen pen(colour, wide, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
    // Every closed line of a letter is drawn at the same time.
    for (const auto &each : part < 1 ? path.toSubpathPolygons() : QList<QPolygonF>{}) {
        QPainterPath line;
        line.addPolygon(each);
        const double length = line.length() / wide;
        pen.setDashPattern({qMax(.001, length * part), length + 10});
        p.setPen(pen);
        p.drawPath(line);
    }
    if (part >= 1) {
        p.setPen(pen);
        p.drawPath(path);
    }
    p.restore();
}

void Board::line(QPointF from, QPointF to, const QColor &colour, double wide, double part) {
    if (part > 0)
        p.fillRect(QRectF(from, from + (to - from) * part)
                       .normalized()
                       .adjusted(from.x() == to.x() ? -wide / 2 : 0, from.y() == to.y() ? -wide / 2 : 0,
                                 from.x() == to.x() ? wide / 2 : 0, from.y() == to.y() ? wide / 2 : 0),
                   colour);
}

void Board::artwork(const QRectF &box, double part) {
    p.save();
    p.setOpacity(p.opacity() * part);
    QLinearGradient sky(box.topLeft(), box.bottomRight());
    sky.setColorAt(0, colours.field);
    sky.setColorAt(1, faint(colours.second, .75));
    p.setPen(Qt::NoPen);
    p.setBrush(sky);
    p.drawRoundedRect(box, box.width() * .04, box.width() * .04);
    const auto centre = box.center();
    const double r = box.width() * .36;
    p.setBrush(faint(colours.paper, .55));
    p.drawEllipse(centre, r, r);
    p.setBrush(Qt::NoBrush);
    for (double k : {.92, .8, .68, .56}) {
        p.setPen(QPen(faint(colours.ink, .12), box.width() * .004));
        p.drawEllipse(centre, r * k, r * k);
    }
    disc(centre, r * .36, colours.accent);
    disc(centre, r * .06, colours.paper);
    p.restore();
}

void Board::blur(const Shape &text, QPointF at, const QBrush &brush, double since) {
    const double radius = 26 * (1 - Pace::arrive(since / 1.3));
    const auto device = p.transform();
    if (radius * device.m11() < 1) {
        p.setOpacity(p.opacity() * even(since / .7));
        fill(text, at, brush);
        return;
    }
    auto layer = emptyLayer(QSize(p.device()->width(), p.device()->height()));
    QPainter painter(&layer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setTransform(device);
    painter.translate(at);
    painter.setPen(Qt::NoPen);
    painter.setBrush(brush);
    for (const auto &letter : text.letters)
        painter.drawPath(letter.path);
    painter.end();
    layer = blurred(layer, radius * device.m11());
    p.save();
    p.setOpacity(p.opacity() * even(since / .7));
    p.resetTransform();
    p.drawImage(0, 0, layer);
    p.restore();
}
