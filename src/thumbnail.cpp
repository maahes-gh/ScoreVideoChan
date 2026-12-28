#include "thumbnail.h"
#include <QCoreApplication>
#include <QFontDatabase>
#include <QImageReader>
#include <QTextLayout>
#include <cmath>
#include <numbers>

namespace {
constexpr int W = Thumbnail::size.width(), H = Thumbnail::size.height();

// Shrinking and enlarging again blurs quickly. Two steps hide the pattern of one.
QImage blurred(const QImage &image, double radius) {
    QImage result = image;
    for (double factor : {radius * .5, radius * .35})
        if (factor > 1)
            result = result
                         .scaled(qMax(1, qRound(image.width() / factor)),
                                 qMax(1, qRound(image.height() / factor)), Qt::IgnoreAspectRatio,
                                 Qt::SmoothTransformation)
                         .scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return result;
}

// The shape of a layer in one colour, blurred.
QImage shadowOf(QImage layer, const QColor &color, double blur) {
    QPainter painter(&layer);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(layer.rect(), color);
    painter.end();
    return blurred(layer, blur);
}

QImage emptyLayer() {
    QImage layer(W, H, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    return layer;
}

// The fonts for Japanese and for Western letters in one size.
struct Fonts {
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
    QList<QTextLayout::FormatRange> parts(const QString &text) const {
        QList<QTextLayout::FormatRange> result;
        bool western = true;
        for (int i = 0; i < text.size(); ++i) {
            const int c = text[i].unicode();
            const bool before = western;
            if (c < 0x2000 || c > 0x206f) // quotes, dashes and dots go with their neighbour
                western = c < 0x2000;
            if (result.isEmpty() || western != before) {
                QTextCharFormat format;
                format.setFont(western ? latin : japanese);
                result.append({i, 0, format});
            }
            ++result.last().length;
        }
        return result;
    }
};

struct Lines {
    QStringList text;
    Fonts fonts;
};

// One line that was already cut to fit.
std::unique_ptr<QTextLayout> layOut(const QString &text, const Fonts &fonts) {
    auto layout = std::make_unique<QTextLayout>(text);
    layout->setFormats(fonts.parts(text));
    layout->beginLayout();
    layout->createLine().setLineWidth(2 * W);
    layout->endLayout();
    return layout;
}

// Makes text as large as wanted, or smaller until it fits into the given width.
Lines fit(const QString &text, Fonts fonts, int wanted, int width, int most) {
    const auto words = text.simplified();
    Lines result{{}, fonts};
    if (words.isEmpty())
        return result;
    for (int lines = 1; lines <= most; ++lines) {
        // Rather a little smaller on one line than large on two.
        const int smallest = lines == most ? qMin(14, wanted) : wanted * 6 / 10;
        for (int size = wanted; size >= smallest; size -= 2) {
            fonts.setSize(size);
            QTextLayout layout(words);
            layout.setFormats(fonts.parts(words));
            QTextOption option;
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            layout.setTextOption(option);
            QStringList parts;
            layout.beginLayout();
            double widest = 0;
            for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
                line.setLineWidth(width);
                widest = qMax(widest, line.naturalTextWidth());
                parts.append(words.mid(line.textStart(), line.textLength()).trimmed());
            }
            layout.endLayout();
            if ((parts.size() <= lines && widest <= width) || (lines == most && size - 2 < smallest))
                return {parts.mid(0, most), fonts};
        }
    }
    return result;
}

// What lies around the texts, so that notes and a character are calm there. It
// ends so gently that no edge is seen.
QImage aroundTexts(const Thumbnail::Spots &spots) {
    QImage small(W / 8, H / 8, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < small.height(); ++y) {
        auto row = reinterpret_cast<QRgb *>(small.scanLine(y));
        for (int x = 0; x < small.width(); ++x) {
            const QPointF at(x * 8 + 4, y * 8 + 4);
            double clear = 1;
            for (auto part : {Thumbnail::Title, Thumbnail::Subtitle}) {
                const auto &area = spots[part].area;
                if (area.isEmpty())
                    continue;
                const double across = qMax(0., qMax(area.left() - at.x(), at.x() - area.right())) / 230;
                const double down = qMax(0., qMax(area.top() - at.y(), at.y() - area.bottom())) / 150;
                clear *= 1 - std::exp(-across * across - down * down);
            }
            row[x] = qRgba(0, 0, 0, qRound(255 * (1 - clear)));
        }
    }
    return small.scaled(W, H, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// One colour in the shape of a mask.
QImage tinted(QImage mask, const QColor &color) {
    QPainter painter(&mask);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(mask.rect(), color);
    return mask;
}

// Fades from calm, blurred notes behind the texts to clear ones.
void paintNotes(QPainter &painter, const QImage &notes, const QColor &ink, double blur,
                const QImage &around) {
    auto clear = shadowOf(notes, ink, blur * 5), calm = shadowOf(notes, ink, blur * 44);
    for (auto [layer, mode] : {std::pair{&clear, QPainter::CompositionMode_DestinationOut},
                               {&calm, QPainter::CompositionMode_DestinationIn}}) {
        QPainter part(layer);
        part.setCompositionMode(mode);
        part.drawImage(0, 0, around);
    }
    painter.drawImage(0, 0, clear);
    painter.drawImage(0, 0, calm);
}

// Hides the feet: nearly nothing is left at the lower edge, everything higher up.
void fadeBelow(QImage &layer, const QRectF &place, double strength, double height) {
    const double bottom = qMin(place.bottom(), double(H)), top = qMax(place.top(), 0.);
    if (strength <= 0 || height <= 0 || bottom <= top)
        return;
    QLinearGradient gradient(0, bottom, 0, bottom - (bottom - top) * height);
    for (int step = 0; step <= 10; ++step) {
        const double at = step / 10., soft = at * at * (3 - 2 * at);
        gradient.setColorAt(at, QColor::fromRgbF(0, 0, 0, float(1 - strength * (1 - soft))));
    }
    QPainter painter(&layer);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    painter.fillRect(layer.rect(), gradient);
}

// Falls away from the brightest part of the background and takes its colour.
void paintShadow(QPainter &painter, const QImage &layer, const QRectF &place, const Cover &cover,
                 const Tone &tone) {
    if (cover.shadow <= 0)
        return;
    QPointF way = place.center() - QPointF(tone.light.x() * W, tone.light.y() * H);
    way.setY(qMax(way.y(), H * .25)); // light from below would look eerie
    way *= cover.shadowFar * 1.1 / std::hypot(way.x(), way.y());
    painter.save();
    painter.setCompositionMode(QPainter::CompositionMode_Multiply);
    // A wide one tells the distance and a close one keeps the outline clear.
    for (auto [part, blur, strength] : {std::tuple{1., 18 + cover.shadowFar * .5, 1.}, {.25, 9., .6}}) {
        auto shadow = shadowOf(layer, tone.shade, blur);
        QImage moved = emptyLayer();
        QPainter cutter(&moved);
        cutter.setRenderHint(QPainter::SmoothPixmapTransform);
        cutter.drawImage(way * part, shadow);
        cutter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        cutter.drawImage(0, 0, layer); // must not shine through a faded character
        cutter.end();
        painter.setOpacity(strength * cover.shadow / 100.);
        painter.drawImage(0, 0, moved);
    }
    painter.restore();
}

// About half as wide as the picture. A standing character is cut below.
QImage figureLayer(const QImage &figure, const Pose &pose, QRectF &place) {
    const double scale = qMax(H * .96 / figure.height(), W * .40 / figure.width()) * pose.zoom / 100.;
    const QSizeF shown = QSizeF(figure.size()) * scale;
    place = QRectF(W * (Thumbnail::figureCentre + pose.x) / 100. - shown.width() / 2,
                   qMax(H * .04, H - shown.height()) + H * pose.y / 100., shown.width(), shown.height());
    auto layer = emptyLayer();
    QPainter part(&layer);
    part.setRenderHint(QPainter::SmoothPixmapTransform);
    if (scale < .5) // plain smoothing would skip pixels
        part.drawImage(place, figure.scaled(shown.toSize().expandedTo({1, 1}), Qt::IgnoreAspectRatio,
                                            Qt::SmoothTransformation));
    else
        part.drawImage(place, figure);
    return layer;
}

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

QRectF inkOf(const QTextLayout &layout) {
    QRectF ink;
    for (const auto &run : layout.glyphRuns()) {
        const auto glyphs = run.glyphIndexes();
        const auto places = run.positions();
        for (int i = 0; i < glyphs.size(); ++i)
            if (const auto box = run.rawFont().boundingRect(glyphs[i]); !box.isEmpty())
                ink |= box.translated(places[i]);
    }
    return ink.isEmpty() ? layout.lineAt(0).naturalTextRect() : ink;
}

// Bold letters, unless the font has only one weight. Those are strong as they are.
QFont strong(const QString &family) {
    QFont font(family);
    font.setHintingPreference(QFont::PreferNoHinting);
    const auto styles = QFontDatabase::styles(family);
    if (styles.isEmpty() || std::ranges::any_of(styles, [&](const QString &style) {
            return QFontDatabase::weight(family, style) >= QFont::DemiBold;
        }))
        font.setBold(true);
    return font;
}

Text setText(const QString &words, const Fonts &fonts, int usual, int zoom, int align) {
    const int wanted = usual * zoom / 100;
    const auto [parts, used] = fit(words, fonts, wanted, W - 2 * Thumbnail::margin, 2);
    Text text{{}, used.ascent(), used.height(), {{}, zoom, align}};
    if (parts.isEmpty())
        return text;
    double width = 0;
    for (const auto &part : parts) {
        auto layout = layOut(part, used);
        auto ink = inkOf(*layout);
        ink.translate(0, text.ascent - layout->lineAt(0).ascent());
        width = qMax(width, ink.width());
        text.lines.push_back({std::move(layout), ink});
    }
    const double top = text.lines.front().ink.top();
    const double bottom = text.lines.back().ink.bottom() + text.height * double(parts.size() - 1);
    text.spot.area = QRectF(0, 0, width, bottom - top);
    if (const int size = used.japanese.pixelSize(); size < wanted)
        text.spot.zoom = size * 100 / usual;
    return text;
}

// Automatic texts lie one below the other. The place of one that was moved does
// not depend on anything else, except that the whole text stays visible.
std::array<Text, 2> placeTexts(const Cover &cover) {
    const Fonts fonts{strong(cover.japanese.isEmpty() ? japaneseFont : cover.japanese),
                      strong(cover.latin.isEmpty() ? latinFont : cover.latin)};
    std::array<Text, 2> texts{
        setText(cover.title, fonts, 112, cover.titlePose.zoom, cover.titleAlign),
        setText(cover.subtitle, fonts, 62, cover.subtitlePose.zoom, cover.subtitleAlign)};
    auto &title = texts[0].spot.area, &subtitle = texts[1].spot.area;
    const double between = title.isEmpty() || subtitle.isEmpty() ? 0 : Thumbnail::between;
    constexpr int margin = Thumbnail::margin;
    double y = cover.low ? H - margin - (title.height() + between + subtitle.height()) : margin;
    for (auto [text, pose] : {std::pair{&texts[0], &cover.titlePose}, {&texts[1], &cover.subtitlePose}}) {
        auto &area = text->spot.area;
        const double left = pose->x == Cover::automatic
                                ? margin
                                : W * pose->x / 1000. - area.width() * text->spot.align / 2;
        const double top = pose->y == Cover::automatic ? y : H * pose->y / 1000.;
        if (pose->x == Cover::automatic)
            text->spot.align = Cover::Left;
        y += area.height() + between;
        area.moveTo(qMax(0., qMin(left, W - area.width())), qMax(0., qMin(top, H - area.height())));
    }
    return texts;
}

QImage textLayer(const std::array<Text, 2> &texts, const QColor &ink) {
    auto layer = emptyLayer();
    QPainter painter(&layer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(ink);
    for (const auto &text : texts) {
        if (text.lines.empty())
            continue;
        const auto &area = text.spot.area;
        double y = area.top() - text.lines.front().ink.top();
        for (const auto &[layout, covered] : text.lines) {
            const auto line = layout->lineAt(0);
            const double x =
                area.left() - covered.left() + (area.width() - covered.width()) * text.spot.align / 2;
            line.draw(&painter, QPointF(x, y + text.ascent - line.ascent()));
            y += text.height;
        }
    }
    return layer;
}
} // namespace

const QString japaneseFont = "Shippori Mincho B1", latinFont = "Palatino Linotype";

// These come with the program, except for the usual Western one, which is part of
// Windows.
static void addFonts() {
    static const bool added = [] {
        const QDir folder(QCoreApplication::applicationDirPath() + "/fonts");
        for (const auto &file : folder.entryInfoList({"*.ttf"}, QDir::Files))
            QFontDatabase::addApplicationFont(file.filePath());
        return true;
    }();
    Q_UNUSED(added)
}

Thumbnail::Thumbnail(Data d) : data(d), renderer(*d) { addFonts(); }

int busiest(const Assets &a, int count) {
    int best = 0;
    qint64 most = -1;
    for (int first = 0; first + qMin(count, int(a.systems.size())) <= a.systems.size(); ++first) {
        qint64 sum = 0;
        for (int k = 0; k < qMin(count, int(a.systems.size())); ++k)
            sum += a.systems[first + k].density;
        if (sum > most) {
            most = sum;
            best = first;
        }
    }
    return best;
}

static QImage readPicture(const QString &path, const QString &message) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const auto size = reader.size();
    if (!size.isValid() || size.width() > 12000 || size.height() > 12000)
        throw message + path;
    // More pixels than the thumbnail can show would only cost time.
    if (size.width() > 3000 || size.height() > 3000)
        reader.setScaledSize(size.scaled(3000, 3000, Qt::KeepAspectRatio));
    const auto image = reader.read();
    if (image.isNull())
        throw message + path;
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage readBackground(const QString &path, QSize size) {
    const auto image = readPicture(path, say("背景の画像を読み込めません。\n",
                                             "The background image could not be read.\n"))
                           .scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QImage result(size, QImage::Format_RGB32);
    result.fill(Qt::white);
    QPainter(&result).drawImage((size.width() - image.width()) / 2, (size.height() - image.height()) / 2,
                                image);
    return result;
}

QImage readFigure(const QString &path) {
    const auto image = readPicture(
        path, say("立ち絵の画像を読み込めません。\n", "The character image could not be read.\n"));
    // Leave out the transparent border.
    int left = image.width(), right = -1, top = image.height(), bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        auto row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(row[x]) > 8) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = y;
            }
    }
    if (right < 0)
        throw say("立ち絵の画像に何も描かれていません。\n", "The character image is empty.\n") + path;
    return image.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
}

// The systems from first on, slanted, as black ink on a transparent layer.
QImage Renderer::slanted(int first, QSize size, double angle) {
    // The pages are white, so the darkness is taken as the ink afterwards.
    QImage layer(size, QImage::Format_ARGB32);
    layer.fill(Qt::white);
    const int all = int(data.systems.size());
    if (!all)
        return {};
    constexpr double gap = 1.5; // in staff spaces
    const double turn = angle * std::numbers::pi / 180;
    const double width = size.width() * std::cos(turn) + size.height() * std::sin(turn);
    const double height = size.height() * std::cos(turn) + size.width() * std::sin(turn);
    const auto system = [&](int k) -> const System & { return data.systems[(first + k) % all]; };
    double widest = 0, total = 0;
    for (int k = 0; k < qMin(4, all); ++k) {
        widest = qMax(widest, system(k).bounds.width() / system(k).space);
        total += system(k).bounds.height() / system(k).space + gap;
    }
    // Wide enough for the corners. Low systems grow, but not beyond twice that size.
    const double scale = qBound(width / widest, height / total, 2 * width / widest);
    int rows = 0;
    double used = 0;
    while (rows < 4 || (used < height && rows < 24))
        used += (system(rows).bounds.height() / system(rows).space + gap) * scale, ++rows;
    QPainter painter(&layer);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.translate(size.width() / 2., size.height() / 2.);
    painter.rotate(-angle);
    double y = -qMin(used, qMax(height, total * scale)) / 2;
    for (int k = 0; k < rows; ++k) {
        const auto &sys = system(k);
        const double factor = scale / sys.space;
        region(painter, sys.page, sys.bounds,
               QRectF(-sys.bounds.width() * factor / 2, y, sys.bounds.width() * factor,
                      sys.bounds.height() * factor),
               sys.mask, sys.maskArea);
        y += sys.bounds.height() * factor + gap * scale;
    }
    painter.end();
    for (int row = 0; row < layer.height(); ++row) {
        auto pixels = reinterpret_cast<QRgb *>(layer.scanLine(row));
        for (int x = 0; x < layer.width(); ++x)
            pixels[x] = qRgba(0, 0, 0, 255 - qGray(pixels[x]));
    }
    return layer.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

// Reads and draws again what has changed since the last picture.
void Thumbnail::prepare(const Cover &cover) {
    const int first =
        cover.first >= 0 && cover.first < data->systems.size() ? cover.first : busiest(*data);
    if (first != notesFirst || cover.tilt != notesTilt) {
        notes = renderer.slanted(first, size, cover.tilt);
        notesFirst = first;
        notesTilt = cover.tilt;
    }
    const bool other = cover.figure != figurePath;
    if (other) {
        figure = cover.figure.isEmpty() ? QImage() : readFigure(cover.figure);
        figurePath = cover.figure;
        for (int k = 0; k < 3; ++k)
            samples[size_t(k)] = figure.isNull() ? QImage() : matching(figure, -1 - k).draw({128, 72});
    }
    if (!background.isNull() && cover.mesh == meshIndex && cover.picture == backgroundPath &&
        !(other && cover.mesh < 0))
        return;
    if (!cover.picture.isEmpty()) {
        background = readBackground(cover.picture);
        const auto whole = background.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        tone = toneOf(background, tintOf(whole.pixelColor(0, 0)).light < .62);
    } else {
        const auto mesh =
            cover.mesh < 0 && !figure.isNull()
                ? matching(figure, cover.mesh)
                : meshes().value(cover.mesh < 0 ? Cover{}.mesh : cover.mesh, meshes().first());
        background = mesh.draw(size);
        tone = toneOf(background, mesh.dark);
    }
    meshIndex = cover.mesh;
    backgroundPath = cover.picture;
}

QImage Thumbnail::draw(const Cover &cover) {
    prepare(cover);
    const auto texts = placeTexts(cover);
    found = {texts[0].spot, texts[1].spot, {}};
    const auto around = aroundTexts(found);
    QImage image = background;
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.setOpacity(qMin(1., (tone.dark ? .5 : .4) * cover.strength / 100));
    paintNotes(painter, notes, tone.ink, cover.blur / 100., around);
    const auto calm = tinted(around, tone.paper);
    // Behind pale notes, the texts need less help.
    const double help = qMin(1., .3 + .7 * cover.strength / 100);
    painter.setOpacity((tone.dark ? .5 : .72) * help);
    painter.drawImage(0, 0, calm);
    painter.setOpacity(1);
    if (!figure.isNull()) {
        auto layer = figureLayer(figure, cover.figurePose, found[Figure].area);
        found[Figure].zoom = cover.figurePose.zoom;
        fadeBelow(layer, found[Figure].area, cover.fade / 100., cover.fadeHeight / 100.);
        paintShadow(painter, layer, found[Figure].area, cover, tone);
        painter.drawImage(0, 0, layer);
        painter.setOpacity(.16); // a text may reach over the character
        painter.drawImage(0, 0, calm);
        painter.setOpacity(1);
    }
    const auto text = textLayer(texts, tone.ink);
    // A tight and a wide glow lift the letters from the notes.
    painter.setOpacity(figure.isNull() ? help : 1);
    for (double radius : {26., 9.}) {
        const auto halo = shadowOf(text, tone.paper, radius);
        painter.drawImage(0, 0, halo);
        painter.drawImage(0, 2, halo);
    }
    painter.setOpacity(1);
    painter.drawImage(0, 0, text);
    return image;
}

Snap snapTo(const QList<Guide> &guides, double low, double length, int side, double reach) {
    Snap best{qRound(low + length * side / 2), side, -1};
    double nearest = reach;
    for (int other : {side, (side + 1) % 3, (side + 2) % 3})
        for (const auto &guide : guides) {
            const double away = std::abs(low + length * other / 2 - guide.at);
            // The same distance is no reason to take another side.
            if ((guide.sides & 1 << other) && away <= (best.line < 0 ? reach : nearest - .01)) {
                nearest = away;
                best = {guide.at, other, guide.at};
            }
        }
    return best;
}
