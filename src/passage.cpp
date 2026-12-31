#include "passage.h"
#include "pace.h"
#include "stage.h"
#include <cmath>
#include <emmintrin.h>
#include <numbers>

namespace {
enum Way { None, Left, Up, Drift, Rise, Nearer, Farther, Strips, Spring, Curtain, Turn };

double lively(int pace, double part) {
    return pace == Edit::Steady ? part : pace == Edit::Gentle ? Pace::calm(part) : Pace::rush(part);
}

// The coming and the going screen at their places.
class Stage {
  public:
    // Ink on paper is multiplied, so that the screens may lie over each other.
    Stage(const QImage &like, int rows)
        : image(like), notes(like.format() != QImage::Format_ARGB32_Premultiplied), w(like.width()),
          h(rows) {
        painter.begin(&image);
        painter.setClipRect(QRectF(0, 0, w, h));
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(QRectF(0, 0, w, h), notes ? Qt::white : Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        if (notes)
            painter.setCompositionMode(QPainter::CompositionMode_Multiply);
    }
    // Moved by parts of the picture and scaled around its middle
    void put(const QImage &screen, double x, double y, double opacity = 1, double wide = 1,
             double high = 1, const QRectF &part = {}) {
        if (opacity <= 0 || wide <= 0 || high <= 0)
            return;
        painter.save();
        painter.setOpacity(qMin(1., opacity));
        painter.translate(w * (.5 + x), h * (.5 + y));
        painter.scale(wide, high);
        painter.translate(-w / 2., -h / 2.);
        const auto area = part.isNull()
                              ? QRectF(0, 0, w, h)
                              : QRectF(part.x() * w, part.y() * h, part.width() * w, part.height() * h);
        painter.drawImage(area, screen, area);
        painter.restore();
    }
    QImage finish() {
        painter.end();
        return image;
    }

  private:
    QImage image;
    const bool notes;
    const double w, h;
    QPainter painter;
};

// Mixes two pixels, "part" goes from 0 to 256.
QRgb mixed(QRgb a, QRgb b, int part) {
    const auto mix = [part](int l, int r) { return (l * (256 - part) + r * part) >> 8; };
    return qRgba(mix(qRed(a), qRed(b)), mix(qGreen(a), qGreen(b)), mix(qBlue(a), qBlue(b)),
                 mix(qAlpha(a), qAlpha(b)));
}

// How much of the new is there where the mask has a brightness. The edge is a little soft.
std::array<int, 256> shares(double head, bool reverse) {
    std::array<int, 256> table;
    for (int n = 0; n < 256; ++n)
        table[size_t(n)] = qBound(0, qRound((head * 271 - (reverse ? 255 - n : n)) * 16), 256);
    return table;
}
} // namespace

const QList<Travel> &travels() {
    static const QList<Travel> all{
        {"なし", "None", "", ""},
        {"横へ送る", "Push sideways", "今の画面を左へ押し出し、次の画面が右から続きます。",
         "The next screen comes from the right and pushes the old one out."},
        {"上へ送る", "Push up", "巻物をめくるように、次の画面が下から続きます。",
         "The next screen comes from below, like a scroll."},
        {"流れる", "Drift", "前の画面が左へ流れて消え、少し遅れて次の画面が右から着きます。",
         "The old screen drifts off to the left, and the next one arrives a moment later."},
        {"浮き上がる", "Float", "前の画面が上へ抜け、次の画面が下から静かに浮かびます。",
         "The old screen leaves upwards, and the next one floats in from below."},
        {"近づく", "Closer", "前の画面を通り抜けて、次の画面へ近づきます。",
         "Moves through the old screen towards the next one."},
        {"遠ざかる", "Farther", "前の画面が奥へ下がり、手前から次の画面が落ち着きます。",
         "The old screen moves away while the next one settles from the front."},
        {"帯ごとに送る", "Staggered strips", "横に5つに分けた帯が、少しずつずれて左へ進みます。",
         "Five strips move to the left, each at its own moment."},
        {"はずむ", "Springy", "横へ送ったあと、少し行き過ぎてから止まります。",
         "Pushes sideways, goes a little too far and settles."},
        {"幕が開く", "Curtain", "前の画面が中央から左右に分かれ、奥から次の画面が出ます。",
         "The old screen parts in the middle and shows the next one behind it."},
        {"裏返す", "Turn over", "カードを裏返すように、次の画面へ変わります。",
         "Turns the screen over like a card."}};
    return all;
}

Passage::Passage(const Crossing &c, const QImage &m, double p, int r)
    : way(c), mask(m), progress(p), rows(r) {}

double Passage::paced(double part) const { return lively(way.pace, part); }

void Passage::draw(QImage &next, const QImage &previous) const {
    if (way.travel)
        travel(next, previous, false);
    else if (way.maskPath.isEmpty())
        fade(next, previous, 0);
    else
        wipe(next, previous);
}

bool Passage::floats() const {
    return (way.travel >= Drift && way.travel <= Farther) || way.travel == Turn;
}

void Passage::drawWhole(QImage &next, const QImage &previous) const {
    if (floats()) {
        fade(next, previous, 0);
    } else if (way.travel) {
        fade(next, previous, rows);
        travel(next, previous, true);
    } else {
        draw(next, previous);
    }
}

void Passage::fade(QImage &next, const QImage &previous, int first) const {
    // A rush would look like a cut.
    const double part = way.pace == Edit::Steady ? progress : Pace::calm(progress);
    const int share = qRound(part * 256);
    const auto before = _mm_set1_epi16(short(256 - share)), after = _mm_set1_epi16(short(share));
    const Rows lines(next);
    inParts(first, next.height(), [&](int from, int to) {
        for (int y = from; y < to; ++y) {
            const auto out = lines[y];
            const auto old = reinterpret_cast<const QRgb *>(previous.constScanLine(y));
            int x = 0;
            for (; x + 4 <= next.width(); x += 4) { // most of them are the same in both
                const auto a = _mm_loadu_si128(reinterpret_cast<const __m128i *>(old + x)),
                           b = _mm_loadu_si128(reinterpret_cast<const __m128i *>(out + x));
                if (_mm_movemask_epi8(_mm_cmpeq_epi32(a, b)) == 0xffff)
                    continue;
                const auto half = [&](auto unpack) {
                    const auto l = unpack(a, _mm_setzero_si128()), r = unpack(b, _mm_setzero_si128());
                    return _mm_srli_epi16(
                        _mm_add_epi16(_mm_mullo_epi16(l, before), _mm_mullo_epi16(r, after)), 8);
                };
                const auto low = half([](auto p, auto q) { return _mm_unpacklo_epi8(p, q); }),
                           high = half([](auto p, auto q) { return _mm_unpackhi_epi8(p, q); });
                _mm_storeu_si128(reinterpret_cast<__m128i *>(out + x), _mm_packus_epi16(low, high));
            }
            for (; x < next.width(); ++x)
                if (out[x] != old[x])
                    out[x] = mixed(old[x], out[x], share);
        }
    });
}

// The new screen follows behind the sheets, each a little later than the one before.
double Passage::head(int sheet) const {
    constexpr double apart = .14;
    const double last = 1 - apart * way.sheets;
    return paced(qBound(0., (progress - apart * (way.sheets - sheet)) / last, 1.));
}

void Passage::wipe(QImage &next, const QImage &previous) const {
    const auto table = shares(sheets() ? head(0) : paced(progress), way.reverse);
    const Rows lines(next);
    inParts(0, next.height(), [&](int from, int to) {
        for (int y = from; y < to; ++y) {
            const auto out = lines[y];
            const auto old = reinterpret_cast<const QRgb *>(previous.constScanLine(y));
            const auto light = mask.constScanLine(y);
            for (int x = 0; x < next.width(); ++x)
                if (const int part = table[light[x]]; part < 256)
                    out[x] = part ? mixed(old[x], out[x], part) : old[x];
        }
    });
}

void Passage::drawSheets(QImage &over, const QColor &paper, const QColor &accent) const {
    const auto base = tintOf(paper), light = tintOf(accent);
    const bool dark = base.light < .6;
    // On a grey ground, a trace of colour would look like dust.
    const double colourful = 1 - .75 * greyness(paper);
    const auto gone = shares(head(0), way.reverse);
    std::array<QRgb, 2> colours;
    std::array<std::array<int, 256>, 2> tables;
    for (int i = 0; i < way.sheets; ++i) {
        // The first one is close to the paper, the second one a little farther from it.
        const double step = way.sheets - i == 1 ? 1 : 2;
        colours[size_t(i)] = colourOf({base.light + step * (dark ? .055 : -.045),
                                       colourful * qMin(light.chroma, .01 + .01 * step), light.hue})
                                 .rgb();
        tables[size_t(i)] = shares(head(way.sheets - i), way.reverse);
    }
    const Rows lines(over);
    inParts(0, qMin(rows, over.height()), [&](int from, int to) {
        for (int y = from; y < to; ++y) {
            const auto out = lines[y];
            const auto at = mask.constScanLine(y);
            for (int x = 0; x < over.width(); ++x) {
                const auto n = size_t(at[x]);
                const int left = 256 - gone[n];
                if (!left || !tables[0][n])
                    continue;
                const auto below = out[x];
                auto colour = mixed(below, colours[0], tables[0][n]);
                if (way.sheets > 1)
                    colour = mixed(colour, colours[1], tables[1][n]);
                out[x] = mixed(below, colour, left);
            }
        }
    });
}

void Passage::travel(QImage &next, const QImage &previous, bool whole) const {
    const auto format = next.format();
    if (whole) // for the stage, which would take them for ink on paper
        next = std::move(next).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    Stage stage(next, rows);
    if (whole) // or a line would be seen between the two
        stage.put(way.travel == Curtain ? next : previous, 0, 0);
    const double side = way.reverse ? -1 : 1;
    // The old one leaves quickly, the new one takes its time to arrive.
    const double out = qBound(0., progress / .48, 1.), in = qBound(0., (progress - .34) / .66, 1.);
    const bool steady = way.pace == Edit::Steady;
    const double gone = steady ? out : Pace::leave(out), here = steady ? in
                                                                : way.pace == Edit::Gentle
                                                                    ? Pace::calm(in)
                                                                    : Pace::arrive(in);
    const double part = paced(progress);
    switch (way.travel) {
    case Left:
        stage.put(previous, -side * part, 0);
        stage.put(next, side * (1 - part), 0);
        break;
    case Up:
        stage.put(previous, 0, -side * part);
        stage.put(next, 0, side * (1 - part));
        break;
    case Drift:
        stage.put(previous, -side * .14 * gone, 0, 1 - gone);
        stage.put(next, side * .14 * (1 - here), 0, here);
        break;
    case Rise:
        stage.put(previous, 0, -side * .08 * gone, 1 - gone);
        stage.put(next, 0, side * .08 * (1 - here), here);
        break;
    case Nearer:
    case Farther: {
        const double sign = side * (way.travel == Nearer ? 1 : -1);
        const double old = 1 + sign * .12 * gone, fresh = 1 - sign * .1 * (1 - here);
        stage.put(previous, 0, 0, 1 - gone, old, old);
        stage.put(next, 0, 0, here, fresh, fresh);
        break;
    }
    case Strips: {
        static constexpr std::array late{.5, 1., 0., .75, .25};
        constexpr double most = .3, count = late.size();
        for (size_t i = 0; i < late.size(); ++i) {
            const double at = paced(qBound(0., (progress - late[i] * most) / (1 - most), 1.));
            const QRectF strip(0, double(i) / count, 1, 1 / count);
            stage.put(previous, -side * at, 0, 1, 1, 1, strip);
            stage.put(next, side * (1 - at), 0, 1, 1, 1, strip);
        }
        break;
    }
    case Spring: {
        // Arrives after two thirds of the time, 2.5 % too far.
        const double first = paced(qMin(1., progress / .66)),
                     swing = progress <= .5
                                 ? 0
                                 : .025 * std::sin((progress - .5) / .5 * 1.5 * std::numbers::pi) *
                                       std::pow(1 - (progress - .5) / .5, 1.2);
        const double at = first + swing;
        stage.put(previous, -side * at, 0);
        stage.put(next, side * (1 - at), 0);
        break;
    }
    case Curtain: {
        const double fresh = whole ? 1 : 1 - .06 * (1 - here);
        stage.put(next, 0, 0, whole ? 0 : here, fresh, fresh);
        const double open = .5 * part, shown = whole ? 1 : 1 - out * out;
        stage.put(previous, -open, 0, shown, 1, 1, {0, 0, .5, 1});
        stage.put(previous, open, 0, shown, 1, 1, {.5, 0, .5, 1});
        break;
    }
    case Turn: {
        const double turned = std::cos(part * std::numbers::pi);
        const auto &face = turned > 0 ? previous : next;
        stage.put(face, 0, 0, 1, qMax(.002, std::abs(turned)), 1 - .04 * (1 - std::abs(turned)));
        break;
    }
    default:
        break;
    }
    next = stage.finish();
    if (whole)
        next = std::move(next).convertToFormat(format);
}

// Two systems on a sheet of a colour
static QImage screen(QSize size, const QColor &paper, const QColor &ink) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(paper);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / 160., size.height() / 90.);
    painter.setPen(QPen(ink, .7));
    for (const double top : {20., 54.}) {
        for (int i = 0; i < 5; ++i)
            painter.drawLine(QPointF(16, top + i * 4), QPointF(144, top + i * 4));
        painter.setBrush(ink);
        for (int i = 0; i < 9; ++i) {
            const QPointF at(28 + i * 13, top + (i * 5 + int(top)) % 7 * 2 + 2);
            painter.drawEllipse(at, 2.3, 1.7);
            painter.drawLine(at + QPointF(2.1, 0), at + QPointF(2.1, -11));
        }
    }
    return image;
}

QImage showPassage(const Crossing &look, QSize size, int ms) {
    const auto old = screen(size, 0xf1f3f8, 0x8a93ab);
    auto next = screen(size, 0xa9b6d4, 0xf7f9fd);
    const bool still = ms < 0;
    if (look.fade <= 0) { // a cut
        if (still) {
            QPainter(&next).drawImage(QRect(0, 0, size.width() / 2, size.height()), old,
                                      QRect(0, 0, size.width() / 2, size.height()));
            return next;
        }
        return ms < passageLoop / 2 ? old : next;
    }
    auto shown = look;
    double progress = qBound(0., (ms - 450) / double(passageLasts), 1.);
    if (still) { // half of the way, whatever its pace
        shown.pace = Edit::Steady;
        progress = !look.travel                                                                 ? .5
                   : (look.travel >= Drift && look.travel <= Farther) || look.travel == Curtain ? .68
                                                                                                : .42;
    }
    QImage mask;
    if (!look.maskPath.isEmpty())
        mask = readMask(look.maskPath).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const Passage passage(shown, mask, progress, size.height());
    passage.draw(next, old);
    if (passage.sheets())
        passage.drawSheets(next, 0xd3dbea, 0x7f93c4);
    QImage shot(size, QImage::Format_RGB32); // where neither of them is
    shot.fill(0xdfe4ee);
    QPainter(&shot).drawImage(0, 0, next);
    return shot;
}
