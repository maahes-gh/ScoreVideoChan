#include "overlay.h"
#include "lettering.h"
#include "pace.h"
#include "parts.h"
#include "stage.h"
#include <QCache>
#include <QFileInfo>
#include <QMutex>
#include <QPainter>
#include <array>
#include <bit>
#include <cmath>

const QList<Blend> &blends() {
    static const QList<Blend> all{
        {"通常", "Normal", "画像の色のまま重ねます。", "The image keeps its colours."},
        {"背景の色に染める", "In the colours below",
         "画像の明暗だけを使い、色は下の背景に合わせます。写真でも配色が乱れません。",
         "Takes only light and shade from the image and the colours from the background, which even "
         "photographs cannot spoil."},
        {"ソフトライト", "Soft light", "画像の明暗で、下の背景を少し明るく、少し暗くします。",
         "The image makes the background a little lighter and a little darker."},
        {"オーバーレイ", "Overlay", "ソフトライトより、明暗の差がはっきり出ます。",
         "The same with more contrast."},
        {"乗算", "Multiply", "重ねるほど暗くなります。白い部分は消えます。線画や紙の質感に合います。",
         "Gets darker, and white disappears. For drawings and the texture of paper."},
        {"スクリーン", "Screen", "重ねるほど明るくなります。黒い部分は消えます。光や星の画像に合います。",
         "Gets lighter, and black disappears. For lights and stars."},
        {"比較 (暗)", "Darken", "画像と背景のうち、暗いほうの色を残します。",
         "Keeps whichever is darker, the image or the background."},
        {"比較 (明)", "Lighten", "画像と背景のうち、明るいほうの色を残します。",
         "Keeps whichever is lighter, the image or the background."},
        {"カラー", "Colour", "明暗は下の背景のまま、画像の色だけを重ねます。",
         "Takes only the colours from the image and keeps the light and shade below."}};
    return all;
}

namespace {
// Whoever moves a slider needs the same one again and again.
QImage pictureOf(const QString &path) {
    const auto key = path + '/' + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
    static QMutex mutex;
    static QCache<QString, QImage> known(48 << 20); // bytes
    {
        QMutexLocker lock(&mutex);
        if (const auto image = known.object(key))
            return *image;
    }
    const auto image = readOverlay(path);
    QMutexLocker lock(&mutex);
    known.insert(key, new QImage(image), image.sizeInBytes());
    return image;
}

// Draws it into a rectangle. Only what can be seen costs anything, however large that is.
void place(QPainter &painter, const QImage &picture, const QRectF &spot) {
    // Enlarged, it is bounded by the picture that it is drawn into.
    const auto size = spot.size().toSize().expandedTo({1, 1});
    if (size.width() < picture.width()) // a painter would leave pixels out
        painter.drawImage(spot, picture.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    else
        painter.drawImage(spot, picture);
}

// As large as the ground, with what it covers
QImage layerOf(const Overlay &over, QSize size) {
    const auto picture = pictureOf(over.picture);
    auto layer = emptyLayer(size);
    const QRectF all({0, 0}, QSizeF(size));
    const double zoom = over.zoom / 100.;
    // Tiles have the size of their image in a picture that is 1920 wide.
    auto scaled = over.fit == Overlay::Tiles
                      ? QSizeF(picture.size()) * size.width() / 1920.
                      : QSizeF(picture.size())
                            .scaled(all.size(), over.fit == Overlay::Fill ? Qt::KeepAspectRatioByExpanding
                                                                          : Qt::KeepAspectRatio);
    scaled *= zoom;
    QRectF spot({0, 0}, scaled);
    spot.moveCenter(all.center() + QPointF(over.x * all.width(), over.y * all.height()) / 200);
    QPainter painter(&layer);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (over.fit == Overlay::Tiles) {
        // Whole pixels, or there would be seams. Very small ones would take forever.
        const auto tile = scaled.toSize().expandedTo({8, 8});
        const QPoint corner(qRound(spot.left()), qRound(spot.top()));
        if (qint64(tile.width()) * tile.height() > qint64(size.width()) * size.height()) {
            // A few that are larger than what can be seen of them
            const auto before = [](int at, int step) {
                return at > 0 ? at - (at + step - 1) / step * step : at % step;
            };
            for (int y = before(corner.y(), tile.height()); y < size.height(); y += tile.height())
                for (int x = before(corner.x(), tile.width()); x < size.width(); x += tile.width())
                    place(painter, picture, QRect({x, y}, tile));
        } else {
            auto one = emptyLayer(tile);
            QPainter own(&one);
            own.setRenderHint(QPainter::SmoothPixmapTransform);
            place(own, picture, QRect({0, 0}, tile));
            own.end();
            QBrush brush(one);
            brush.setTransform(QTransform::fromTranslate(corner.x(), corner.y()));
            painter.fillRect(layer.rect(), brush);
        }
        spot = all;
    } else {
        place(painter, picture, spot);
    }
    painter.end();
    if (over.blur)
        layer = blurred(layer, over.blur / 100. * .08 * size.width());
    const auto seen = spot & all;
    if (!over.rim || seen.isEmpty())
        return layer;
    // Fainter towards the edges of what is seen of it
    const double soft = over.rim / 200. * qMin(seen.width(), seen.height());
    const auto shareOf = [soft](double at, double from, double to) {
        return Pace::calm(qBound(0., qMin(at - from, to - at) / soft, 1.));
    };
    QVector<double> columns(size.width());
    for (int x = 0; x < size.width(); ++x)
        columns[x] = shareOf(x + .5, seen.left(), seen.right());
    const Rows rows(layer);
    inParts(0, size.height(), [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const double down = 256 * shareOf(y + .5, seen.top(), seen.bottom());
            for (int x = 0; x < size.width(); ++x) {
                const int share = qRound(down * columns[x]);
                const auto part = [share](int value) { return value * share >> 8; };
                const auto old = rows[y][x];
                rows[y][x] =
                    qRgba(part(qRed(old)), part(qGreen(old)), part(qBlue(old)), part(qAlpha(old)));
            }
        }
    });
    return layer;
}

// The same as labOf() without the angle, which costs more than the rest and is not needed here.
Lab quickLab(QRgb colour) {
    static const auto linear = [] {
        std::array<double, 256> all;
        for (int i = 0; i < 256; ++i)
            all[size_t(i)] = i <= 10 ? i / 255. / 12.92 : std::pow((i / 255. + .055) / 1.055, 2.4);
        return all;
    }();
    // A good guess from the bits of the number, and two steps towards the root
    const auto root = [](double value) {
        const float v = float(value);
        float y = std::bit_cast<float>(std::bit_cast<quint32>(v) / 3 + 709921077);
        for (int i = 0; i < 2; ++i) {
            const float cube = y * y * y;
            y *= (cube + 2 * v) / (2 * cube + v);
        }
        return double(y);
    };
    const double r = linear[size_t(qRed(colour))], g = linear[size_t(qGreen(colour))],
                 b = linear[size_t(qBlue(colour))];
    const double l = root(.4122214708 * r + .5363325363 * g + .0514459929 * b);
    const double m = root(.2119034982 * r + .6806995451 * g + .1073969566 * b);
    const double s = root(.0883024619 * r + .2817188376 * g + .6299787005 * b);
    return {.2104542553 * l + .7936177850 * m - .0040720468 * s,
            1.9779984951 * l - 2.4285922050 * m + .4505937099 * s,
            .0259040371 * l + .7827717662 * m - .8086757660 * s};
}

// The light of one colour with the colour of the other
QRgb woven(int kind, QRgb below, QRgb on) {
    const auto under = quickLab(below), top = quickLab(on);
    const auto &light = kind == Blend::Tinted ? top : under;
    const auto &colour = kind == Blend::Tinted ? under : top;
    // What is close to black or white has little colour. The backgrounds are pale or deep, so
    // what lies between has to have more of theirs, or it would look grey.
    const double middle = 4 * light.light * (1 - light.light), chroma = std::hypot(colour.a, colour.b);
    double room =
        kind == Blend::Tinted ? qMin(.4 + 3.2 * middle, .1 / qMax(1e-6, chroma)) : qMin(1., middle + .15);
    for (; room * chroma > .004; room *= .93) // paler until it can be shown
        if (const auto pixel = pixelOf(light.light, colour.a * room, colour.b * room))
            return *pixel;
    return colourFrom({light.light, 0, 0}).rgb();
}

// For one part of a colour: below, then on top, both from 0 to 1. As in the W3C's
// "Compositing and Blending Level 1".
double mixed(int kind, double below, double on) {
    switch (kind) {
    case Blend::Soft: {
        if (on <= .5)
            return below - (1 - 2 * on) * below * (1 - below);
        const double root = below <= .25 ? ((16 * below - 12) * below + 4) * below : std::sqrt(below);
        return below + (2 * on - 1) * (root - below);
    }
    case Blend::Contrast:
        return below <= .5 ? 2 * below * on : 1 - 2 * (1 - below) * (1 - on);
    case Blend::Multiply:
        return below * on;
    case Blend::Screen:
        return below + on - below * on;
    case Blend::Darken:
        return qMin(below, on);
    case Blend::Lighten:
        return qMax(below, on);
    default:
        return on;
    }
}
} // namespace

void lay(QImage &ground, const Overlay &over) {
    if (!over.on() || over.opacity <= 0)
        return;
    const auto layer = layerOf(over, ground.size());
    const bool whole = over.blend == Blend::Tinted || over.blend == Blend::Colour;
    // Two parts of a colour have only so many pairs.
    QVector<uchar> pairs(whole ? 0 : 256 * 256);
    for (int i = 0; i < pairs.size(); ++i)
        pairs[i] =
            uchar(qBound(0, qRound(255 * mixed(over.blend, (i >> 8) / 255., (i & 255) / 255.)), 255));
    const auto *const table = pairs.constData();
    const Rows rows(ground);
    inParts(0, ground.height(), [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const auto on = reinterpret_cast<const QRgb *>(layer.constScanLine(y));
            auto out = rows[y];
            QRgb lastBelow = 0, lastOn = 0, lastMixed = 0; // neighbours are often alike
            for (int x = 0; x < ground.width(); ++x) {
                const int alpha = qAlpha(on[x]);
                if (!alpha)
                    continue;
                const auto top = qUnpremultiply(on[x]) | 0xff000000, below = out[x] | 0xff000000;
                QRgb now;
                if (!whole) {
                    now =
                        qRgb(table[qRed(below) << 8 | qRed(top)], table[qGreen(below) << 8 | qGreen(top)],
                             table[qBlue(below) << 8 | qBlue(top)]);
                } else {
                    if (below != lastBelow || top != lastOn) {
                        lastBelow = below;
                        lastOn = top;
                        lastMixed = woven(over.blend, below, top);
                    }
                    now = lastMixed;
                }
                const int share = alpha * over.opacity;
                const auto part = [share](int a, int b) { return a + qRound((b - a) * share / 25500.); };
                out[x] = qRgb(part(qRed(below), qRed(now)), part(qGreen(below), qGreen(now)),
                              part(qBlue(below), qBlue(now)));
            }
        }
    });
}
