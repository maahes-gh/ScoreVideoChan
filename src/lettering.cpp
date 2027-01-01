// Letters of two fonts in one text, and what makes them readable on a picture.
#include "lettering.h"
#include <QCoreApplication>
#include <QFontDatabase>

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

QImage emptyLayer(QSize size) {
    QImage layer(size, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    return layer;
}

namespace {
struct Lines {
    QStringList text;
    Fonts fonts;
};

// One line that was already cut to fit.
std::unique_ptr<QTextLayout> layOut(const QString &text, const Fonts &fonts) {
    auto layout = std::make_unique<QTextLayout>(text);
    layout->setFormats(fonts.parts(text));
    layout->beginLayout();
    layout->createLine().setLineWidth(1e5);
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
} // namespace

Fonts::Fonts(const Wording &words)
    : japanese(strong(words.japanese.isEmpty() ? japaneseFont : words.japanese)),
      latin(strong(words.latin.isEmpty() ? latinFont : words.latin)) {}

Text setText(const QString &words, const Fonts &fonts, int usual, int zoom, int align, int width) {
    const int wanted = usual * zoom / 100;
    const auto [parts, used] = fit(words, fonts, wanted, width, 2);
    Text text{{}, used.ascent(), used.height(), {{}, zoom, align}};
    if (parts.isEmpty())
        return text;
    double widest = 0;
    for (const auto &part : parts) {
        auto layout = layOut(part, used);
        auto ink = inkOf(*layout);
        ink.translate(0, text.ascent - layout->lineAt(0).ascent());
        widest = qMax(widest, ink.width());
        text.lines.push_back({std::move(layout), ink});
    }
    const double top = text.lines.front().ink.top();
    const double bottom = text.lines.back().ink.bottom() + text.height * double(parts.size() - 1);
    text.spot.area = QRectF(0, 0, widest, bottom - top);
    if (const int size = used.japanese.pixelSize(); size < wanted)
        text.spot.zoom = size * 100 / usual;
    return text;
}

QImage textLayer(const std::array<Text, 2> &texts, const QColor &ink, QSize size, double fine) {
    auto layer = emptyLayer(size);
    QPainter painter(&layer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(fine, fine);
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

QList<QTextLayout::FormatRange> Fonts::parts(const QString &text) const {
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

void paintText(QPainter &painter, const QImage &text, const QColor &paper, double halo, double fine) {
    // A tight and a wide glow lift the letters from the notes.
    painter.setOpacity(halo);
    for (double radius : {26., 9.}) {
        const auto glow = shadowOf(text, paper, radius * fine);
        painter.drawImage(0, 0, glow);
        painter.drawImage(QPointF(0, 2 * fine), glow);
    }
    painter.setOpacity(1);
    painter.drawImage(0, 0, text);
}

const QString japaneseFont = "Shippori Mincho B1", latinFont = "Palatino Linotype";

// These come with the program, except for the usual Western one, which is part of
// Windows.
void addFonts() {
    static const bool added = [] {
        const QDir folder(QCoreApplication::applicationDirPath() + "/fonts");
        for (const auto &file : folder.entryInfoList({"*.ttf"}, QDir::Files))
            QFontDatabase::addApplicationFont(file.filePath());
        return true;
    }();
    Q_UNUSED(added)
}
