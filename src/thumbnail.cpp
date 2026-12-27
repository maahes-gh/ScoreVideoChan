#include "score.h"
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

// Makes text as large as wanted, or smaller until it fits into the given width.
Lines fit(const QString &text, Fonts fonts, int wanted, int width, int most) {
    const auto words = text.simplified();
    Lines result{{}, fonts};
    if (words.isEmpty())
        return result;
    for (int lines = 1; lines <= most; ++lines) {
        // Rather a little smaller on one line than large on two.
        const int smallest = lines == most ? 14 : wanted * 6 / 10;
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

// Strongest behind the text, which is at the bottom beside a character (low)
// and otherwise at the top left.
QLinearGradient behindText(bool low, double strength, double middle, QColor color) {
    QLinearGradient gradient(low ? QPointF(0, H) : QPointF(0, 0),
                             low ? QPointF(0, H * .3) : QPointF(W * .42, H * 1.05));
    for (auto [at, part] : {std::pair{0., 1.}, {.45, middle}, {1., 0.}}) {
        color.setAlphaF(float(strength * part));
        gradient.setColorAt(at, color);
    }
    return gradient;
}

// Fades from calm, blurred notes behind the text to clear ones.
void paintNotes(QPainter &painter, const QImage &notes, const QColor &ink, double blur, bool low) {
    auto clear = shadowOf(notes, ink, blur * 5), calm = shadowOf(notes, ink, blur * 44);
    for (auto [layer, mode] : {std::pair{&clear, QPainter::CompositionMode_DestinationOut},
                               {&calm, QPainter::CompositionMode_DestinationIn}}) {
        QPainter part(layer);
        part.setCompositionMode(mode);
        part.fillRect(layer->rect(), behindText(low, 1, .9, Qt::black));
    }
    painter.drawImage(0, 0, clear);
    painter.drawImage(0, 0, calm);
}

// About half as wide as the picture. A standing character is cut below.
QImage figureLayer(const QImage &figure, const Cover &cover) {
    const double scale =
        qMax(H * .96 / figure.height(), W * .40 / figure.width()) * cover.figureZoom / 100.;
    const QSizeF shown = QSizeF(figure.size()) * scale;
    const QRectF place(W * (.63 + cover.figureX / 100.) - shown.width() / 2,
                       qMax(H * .04, H - shown.height()) + H * cover.figureY / 100., shown.width(),
                       shown.height());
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

QImage textLayer(const Cover &cover, const QColor &ink, bool low) {
    Fonts fonts{QFont(cover.japanese.isEmpty() ? japaneseFont : cover.japanese),
                QFont(cover.latin.isEmpty() ? latinFont : cover.latin)};
    for (auto *font : {&fonts.japanese, &fonts.latin}) {
        font->setHintingPreference(QFont::PreferNoHinting);
        font->setBold(true);
    }
    constexpr int margin = 60, width = W - 2 * margin;
    const auto title = fit(cover.title, fonts, (low ? 88 : 112) * cover.textZoom / 100, width, 2);
    const auto subtitle = fit(cover.subtitle, fonts, (low ? 44 : 62) * cover.textZoom / 100, width, 2);
    auto layer = emptyLayer();
    QPainter part(&layer);
    part.setRenderHint(QPainter::Antialiasing);
    part.setPen(ink);
    const double between = title.text.isEmpty() || subtitle.text.isEmpty() ? 0 : low ? 4 : 8;
    const double height = title.text.size() * title.fonts.height() + between +
                          subtitle.text.size() * subtitle.fonts.height();
    double y = low ? H - 44 - height : 40;
    for (const auto *lines : {&title, &subtitle}) {
        for (const auto &text : lines->text) {
            QTextLayout layout(text);
            layout.setFormats(lines->fonts.parts(text));
            layout.beginLayout();
            auto line = layout.createLine();
            line.setLineWidth(2 * W); // it was already cut to fit
            layout.endLayout();
            line.draw(&part, QPointF(margin, y + lines->fonts.ascent() - line.ascent()));
            y += lines->fonts.height();
        }
        y += between;
    }
    return layer;
}
} // namespace

const QString japaneseFont = "Shippori Mincho B1", latinFont = "Palatino Linotype";

// The Japanese font comes with the program, the Western one with Windows.
static void addFont() {
    static const int added = QFontDatabase::addApplicationFont(QCoreApplication::applicationDirPath() +
                                                               "/fonts/ShipporiMinchoB1-Bold.ttf");
    Q_UNUSED(added)
}

Thumbnail::Thumbnail(Data d) : data(d), renderer(*d) { addFont(); }

const QList<Mesh> &meshes() {
    // Points are given in hundredths of the picture. Projects store the index,
    // so new ones go to the end.
    static const QList<Mesh> all{
        {"夕焼け",
         "Sunset",
         true,
         {{5, 5, 0xc4566a},
          {55, 0, 0xd98b7b},
          {100, 20, 0xc9a15a},
          {20, 70, 0x6e3440},
          {75, 100, 0x3d2620}}},
        {"夜空",
         "Night sky",
         true,
         {{0, 0, 0x16223f},
          {60, 10, 0x3a4c78},
          {100, 0, 0x9c8a5c},
          {10, 100, 0x0e1424},
          {85, 90, 0x342f4d}}},
        {"海",
         "Sea",
         true,
         {{0, 10, 0x0f5c78},
          {55, 0, 0x2fa3a0},
          {100, 15, 0x86c9b0},
          {15, 100, 0x0a2c4a},
          {80, 90, 0x14506e}}},
        {"森",
         "Forest",
         true,
         {{0, 0, 0x2c5b3f},
          {60, 5, 0x7d9a4b},
          {100, 25, 0xc7b768},
          {10, 95, 0x12291f},
          {80, 100, 0x24483c}}},
        {"すみれ",
         "Violet",
         true,
         {{0, 5, 0x5a3f8f},
          {50, 0, 0xa66bb0},
          {100, 15, 0xe39aa8},
          {10, 100, 0x231a45},
          {85, 95, 0x4a2f6b}}},
        {"琥珀",
         "Amber",
         true,
         {{0, 0, 0xb98d5b},
          {55, 10, 0xd8b483},
          {100, 15, 0xe0763c},
          {15, 95, 0x2a1b14},
          {80, 100, 0x4d2415}}},
        {"桜",
         "Cherry blossom",
         false,
         {{0, 5, 0xfbe3e6},
          {50, 0, 0xfff6ee},
          {100, 20, 0xf6c3cf},
          {15, 100, 0xe7d9f2},
          {85, 95, 0xf9d9c6}}},
        {"朝の空",
         "Morning sky",
         false,
         {{0, 0, 0xf4f8fd},
          {55, 10, 0xffffff},
          {100, 5, 0xcfe3f5},
          {10, 100, 0xdde9ee},
          {90, 95, 0xf8ecd4}}},
        {"若葉",
         "Fresh leaves",
         false,
         {{0, 5, 0xd9efc4},
          {55, 0, 0xfbfbe6},
          {100, 15, 0xa9d8a0},
          {10, 100, 0xc6e6cf},
          {88, 95, 0xf3efc0}}},
        {"レモン",
         "Lemon",
         false,
         {{0, 5, 0xfff3a8},
          {55, 0, 0xfffdf0},
          {100, 15, 0xffe07a},
          {10, 100, 0xf4f3d0},
          {88, 95, 0xffd9a6}}},
        {"藤",
         "Wisteria",
         false,
         {{0, 5, 0xddd3f5},
          {55, 0, 0xf8f4ff},
          {100, 15, 0xb9b4ea},
          {10, 100, 0xcfe0f7},
          {88, 95, 0xf0d3ea}}},
        {"桃",
         "Peach",
         false,
         {{0, 5, 0xffd9c2},
          {55, 0, 0xfff3ea},
          {100, 15, 0xffb59e},
          {10, 100, 0xfde0e4},
          {88, 95, 0xffe3ad}}},
        {"ソーダ",
         "Soda",
         false,
         {{0, 5, 0xbfeff0},
          {55, 0, 0xf4fffd},
          {100, 15, 0x86d3ea},
          {10, 100, 0xcbe9fb},
          {88, 95, 0xd2f5dc}}},
        {"シャーベット",
         "Sherbet",
         false,
         {{0, 5, 0xffcfe0},
          {55, 0, 0xfff3c9},
          {100, 15, 0xbfe6ff},
          {10, 100, 0xd8f3d6},
          {88, 95, 0xe3d2fb}}},
        {"薔薇",
         "Rose",
         true,
         {{0, 5, 0x8e2f4f},
          {55, 0, 0xc9607d},
          {100, 15, 0xe0a08f},
          {10, 100, 0x2a0f1f},
          {88, 95, 0x571c38}}},
        {"オーロラ",
         "Aurora",
         true,
         {{0, 5, 0x123a4a},
          {55, 0, 0x2fa58a},
          {100, 15, 0x8fd6a0},
          {10, 100, 0x0f1433},
          {88, 95, 0x5a3a8a}}},
    };
    return all;
}

// Every pixel is a mixture of the colours, weighted by the distance to their points.
QImage Mesh::draw(QSize size) const {
    QImage image(size, QImage::Format_RGB32);
    struct Colour {
        double x, y, part[3];
    };
    QVector<Colour> colours;
    for (const auto &p : points) {
        const QColor c(p.colour);
        // Mixing light instead of colour numbers keeps the transitions clean.
        colours.append({p.x / 100. * 16 / 9,
                        p.y / 100.,
                        {std::pow(c.redF(), 2.2), std::pow(c.greenF(), 2.2), std::pow(c.blueF(), 2.2)}});
    }
    QRandomGenerator noise(1);
    for (int y = 0; y < size.height(); ++y) {
        auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const double u = (x + .5) / size.width() * 16 / 9, v = (y + .5) / size.height();
            double sum[3]{}, total = 0;
            for (const auto &c : colours) {
                const double d = (u - c.x) * (u - c.x) + (v - c.y) * (v - c.y);
                const double weight = std::exp(-d / .30);
                total += weight;
                for (int k = 0; k < 3; ++k)
                    sum[k] += weight * c.part[k];
            }
            // A trace of noise hides the steps between neighbouring colours.
            const double grain = noise.generateDouble();
            int out[3];
            for (int k = 0; k < 3; ++k)
                out[k] = qBound(0, int(std::pow(sum[k] / total, 1 / 2.2) * 255 + grain), 255);
            row[x] = qRgb(out[0], out[1], out[2]);
        }
    }
    return image;
}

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

QImage readBackground(const QString &path) {
    const auto image =
        readPicture(path,
                    say("背景の画像を読み込めません。\n", "The background image could not be read.\n"))
            .scaled(Thumbnail::size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QImage result(Thumbnail::size, QImage::Format_RGB32);
    result.fill(Qt::white);
    QPainter(&result).drawImage((W - image.width()) / 2, (H - image.height()) / 2, image);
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
QImage Renderer::slanted(int first, QSize size) {
    // The pages are white, so the darkness is taken as the ink afterwards.
    QImage layer(size, QImage::Format_ARGB32);
    layer.fill(Qt::white);
    const int all = int(data.systems.size());
    if (!all)
        return {};
    constexpr double angle = 14, gap = 1.5; // gap in staff spaces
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

QImage Thumbnail::draw(const Cover &cover) {
    const int first =
        cover.first >= 0 && cover.first < data->systems.size() ? cover.first : busiest(*data);
    if (first != notesFirst) {
        notes = renderer.slanted(first, size);
        notesFirst = first;
    }
    if (cover.mesh != meshIndex || cover.picture != backgroundPath) {
        if (cover.picture.isEmpty()) {
            const auto &mesh = meshes()[qBound(0, cover.mesh, int(meshes().size()) - 1)];
            background = mesh.draw(size);
            dark = mesh.dark;
        } else {
            background = readBackground(cover.picture);
            dark = qGray(background.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .pixel(0, 0)) < 128;
        }
        meshIndex = cover.mesh;
        backgroundPath = cover.picture;
    }
    if (cover.figure != figurePath) {
        figure = cover.figure.isEmpty() ? QImage() : readFigure(cover.figure);
        figurePath = cover.figure;
    }
    QImage image = background;
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const QColor paper = dark ? Qt::black : Qt::white, ink = dark ? Qt::white : QColor("#241a20");
    const bool low = !figure.isNull();
    painter.setOpacity(dark ? .5 : .4);
    paintNotes(painter, notes, ink, cover.blur / 100., low);
    painter.setOpacity(1);
    painter.fillRect(image.rect(), behindText(low, .78, .62, paper));
    if (low) {
        const auto layer = figureLayer(figure, cover);
        painter.setOpacity(.55);
        painter.drawImage(QPoint(12, 10), shadowOf(layer, "#140c14", 20));
        painter.setOpacity(1);
        painter.drawImage(0, 0, layer);
        // The text may reach over the character.
        painter.fillRect(image.rect(), behindText(low, .6, .4, paper));
    }
    const auto text = textLayer(cover, ink, low);
    // A tight and a wide glow lift the letters from the notes.
    for (double radius : {26., 9.}) {
        const auto halo = shadowOf(text, paper, radius);
        painter.drawImage(0, 0, halo);
        painter.drawImage(0, 2, halo);
    }
    painter.drawImage(0, 0, text);
    return image;
}
