// The backgrounds of the thumbnail and the colours that follow from them.
#include "motifs.h"
#include <QPainterPath>
#include <cmath>
#include <numbers>

// ---------------------------------------------------------------- Colours

static double toLinear(double part) {
    return part <= .04045 ? part / 12.92 : std::pow((part + .055) / 1.055, 2.4);
}

static double fromLinear(double light) {
    return light <= .0031308 ? 12.92 * light : 1.055 * std::pow(light, 1 / 2.4) - .055;
}

// Bjorn Ottosson's Oklab, in which equal distances look equal.
Tint tintOf(const QColor &color) {
    const double r = toLinear(color.redF()), g = toLinear(color.greenF()), b = toLinear(color.blueF());
    const double l = std::cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b);
    const double m = std::cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b);
    const double s = std::cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
    const double x = 1.9779984951 * l - 2.4285922050 * m + .4505937099 * s;
    const double y = .0259040371 * l + .7827717662 * m - .8086757660 * s;
    const double hue = std::atan2(y, x) * 180 / std::numbers::pi;
    return {.2104542553 * l + .7936177850 * m - .0040720468 * s, std::hypot(x, y),
            hue < 0 ? hue + 360 : hue};
}

QColor colourOf(Tint tint) {
    const double turn = tint.hue * std::numbers::pi / 180;
    for (double chroma = tint.chroma;; chroma = qMax(0., chroma - .005)) {
        const double x = chroma * std::cos(turn), y = chroma * std::sin(turn);
        const double l = std::pow(tint.light + .3963377774 * x + .2158037573 * y, 3);
        const double m = std::pow(tint.light - .1055613458 * x - .0638541728 * y, 3);
        const double s = std::pow(tint.light - .0894841775 * x - 1.2914855480 * y, 3);
        const std::array parts{4.0767416621 * l - 3.3077115913 * m + .2309699292 * s,
                               -1.2684380046 * l + 2.6097574011 * m - .3413193965 * s,
                               -.0041960863 * l - .7034186147 * m + 1.7076147010 * s};
        if (chroma > 0 && std::ranges::any_of(parts, [](double p) { return p < -.0005 || p > 1.0005; }))
            continue;
        const auto part = [&](int i) { return float(fromLinear(qBound(0., parts[i], 1.))); };
        return QColor::fromRgbF(part(0), part(1), part(2));
    }
}

Tone toneOf(const QImage &background, bool dark) {
    const auto small = background.scaled(32, 18, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    double light = 0, x = 0, y = 0;
    QList<double> lights;
    for (int row = 0; row < small.height(); ++row)
        for (int column = 0; column < small.width(); ++column) {
            const auto tint = tintOf(small.pixelColor(column, row));
            const double turn = tint.hue * std::numbers::pi / 180;
            lights.append(tint.light);
            light += tint.light;
            x += tint.chroma * std::cos(turn);
            y += tint.chroma * std::sin(turn);
        }
    const auto count = double(lights.size());
    light /= count;
    const double chroma = std::hypot(x, y) / count;
    const double hue = std::fmod(std::atan2(y, x) * 180 / std::numbers::pi + 360, 360);
    // The middle of what is brighter than the rest
    double total = 0;
    QPointF centre;
    for (int i = 0; i < lights.size(); ++i) {
        const double more = qMax(0., lights[i] - light);
        total += more * more;
        centre += more * more * QPointF((i % 32 + .5) / 32, (i / 32 + .5) / 18);
    }
    centre = total > 1e-6 ? centre / total : QPointF(.2, 0);
    // Shadows outdoors lean towards blue, the colour of the sky.
    const double turn = std::remainder(265 - hue, 360);
    const double cool = hue + qBound(-25., turn, 25.);
    return {dark,
            colourOf(dark ? Tint{.975, qMin(.018, chroma), hue}
                          : Tint{.29, qMin(.085, chroma * 1.3 + .015), hue}),
            colourOf(dark ? Tint{.17, qMin(.05, chroma), hue} : Tint{.99, qMin(.012, chroma), hue}),
            colourOf({dark ? .32 : .55, qBound(.03, chroma * 1.3, .11), cool}), centre};
}

// How far two hues are apart, 0-180.
static double apart(double a, double b) { return std::abs(std::remainder(a - b, 360)); }

Mesh matching(const QImage &figure, int scheme) {
    // Lively colours count most. Skin and lines are much the same in every picture.
    const auto small = figure.scaled(120, 120, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                           .convertToFormat(QImage::Format_ARGB32);
    std::array<double, 36> amount{};
    double light = 0, seen = 0, colour = 0;
    for (int y = 0; y < small.height(); ++y)
        for (int x = 0; x < small.width(); ++x) {
            const auto pixel = small.pixelColor(x, y);
            if (pixel.alpha() < 200)
                continue;
            const auto tint = tintOf(pixel);
            light += tint.light;
            ++seen;
            const bool skin = tint.light > .72 && tint.chroma < .11 && apart(tint.hue, 60) < 25;
            const double weight = tint.chroma < .03 ? 0 : tint.chroma * (skin ? .15 : 1);
            amount[size_t(tint.hue / 10) % 36] += weight;
            colour += weight;
        }
    light = seen ? light / seen : .5;
    const auto around = [&](size_t i) {
        return amount[(i + 35) % 36] + 2 * amount[i] + amount[(i + 1) % 36];
    };
    size_t best = 0;
    for (size_t i = 0; i < 36; ++i)
        if (around(i) > around(best))
            best = i;
    const bool grey = !seen || colour / seen < .008; // black and white goes with a calm blue
    const double own = grey ? 80 : double(best) * 10 + 5;
    double first = own + 180, second = own + 180;
    if (scheme == SplitComplement)
        first = own + 150, second = own + 210;
    else if (scheme == Analogous)
        first = own - 30, second = own + 30;
    const bool dark = light > .6;
    // Dark yellow looks like mud. Bronze and green are its neighbours.
    for (double *hue : {&first, &second})
        if (const double at = std::fmod(*hue + 720, 360); dark && at > 68 && at < 142)
            *hue = at < 112 ? 62 : 150;
    const double lively = grey ? .4 : 1;
    const auto point = [&](int x, int y, double l, double chroma, double hue) {
        return Mesh::Point{x, y, colourOf({l, chroma * lively, std::fmod(hue + 720, 360)}).rgb()};
    };
    // One corner repeats the colour of the character, which ties both together.
    if (dark)
        return {"立ち絵に合わせる",
                "Matching the character",
                true,
                {point(0, 5, .36, .10, first), point(55, 0, .52, .13, second),
                 point(100, 10, .70, .09, own), point(10, 100, .24, .08, first),
                 point(88, 95, .40, .11, second)},
                Motif::Sunbeams,
                {point(0, 0, .8, .1, second).colour, point(0, 0, .82, .09, own).colour}};
    return {"立ち絵に合わせる",
            "Matching the character",
            false,
            {point(0, 5, .93, .055, first), point(55, 0, .985, .012, second),
             point(100, 15, .84, .10, second), point(10, 100, .89, .065, first),
             point(88, 95, .92, .05, own)},
            Motif::Sunbeams,
            {0xffffff, point(0, 0, .8, .1, second).colour}};
}

// ---------------------------------------------------------------- Motifs
// Painted in the coordinates of the whole thumbnail, whatever size is drawn.

using namespace Motifs;

QColor Motifs::faint(QRgb colour, double strength) {
    QColor result(colour);
    result.setAlphaF(float(strength));
    return result;
}

void Motifs::glow(QPainter &painter, QPointF at, double radius, const QColor &color, double solid) {
    QRadialGradient light(at, radius);
    auto none = color;
    none.setAlpha(0);
    light.setColorAt(0, color);
    light.setColorAt(solid, color);
    light.setColorAt(1, none);
    painter.fillRect(QRectF(at.x() - radius, at.y() - radius, 2 * radius, 2 * radius), light);
}

namespace {
void paintStars(QPainter &painter, const QList<QRgb> &paints, int count) {
    QRandomGenerator dice(7);
    for (int i = 0; i < count; ++i) {
        const QPointF at(dice.generateDouble() * W, dice.generateDouble() * H);
        const double size = .8 + 2.6 * std::pow(dice.generateDouble(), 5);
        const auto colour = paints[dice.bounded(int(paints.size()))];
        if (size > 1.6)
            glow(painter, at, size * 7, faint(colour, .4));
        painter.setBrush(faint(colour, .35 + .6 * dice.generateDouble()));
        painter.drawEllipse(at, size, size);
    }
}

void paintMoon(QPainter &painter, const QList<QRgb> &paints) {
    paintStars(painter, {0xffffff}, 260);
    const QPointF at(W * .86, H * .2);
    glow(painter, at, 420, faint(paints[0], .34));
    glow(painter, at, 170, faint(paints[0], .5));
    painter.setBrush(faint(paints[0], .96));
    painter.drawEllipse(at, 74, 74);
}

// Lights out of focus. Lower ones are larger if they fall.
void paintLights(QPainter &painter, const QList<QRgb> &paints, int count,
                 std::pair<double, double> radius, double strength, QPointF centre, double spread) {
    QRandomGenerator dice(11);
    for (int i = 0; i < count; ++i) {
        const double way = std::sqrt(dice.generateDouble()) * spread,
                     turn = dice.generateDouble() * 6.2832;
        const QPointF at(centre.x() * W + way * W * std::cos(turn),
                         centre.y() * H + way * W * std::sin(turn));
        const double r =
            radius.first + (radius.second - radius.first) * std::pow(dice.generateDouble(), 2);
        const double alpha = strength * (.35 + .65 * dice.generateDouble());
        const auto colour = paints[dice.bounded(int(paints.size()))];
        painter.setBrush(faint(colour, alpha));
        painter.setPen(QPen(faint(colour, qMin(1., alpha * 1.5)), 1.5));
        painter.drawEllipse(at, r, r);
    }
    painter.setPen(Qt::NoPen);
}

// Thin washes that are darker at the edge, like paint that dried on paper.
void paintWatercolour(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(5);
    const QList<QPointF> places{{.95, .05}, {.72, .16}, {1.0, .5}, {.05, .95}, {.32, 1.02},
                                {.85, .92}, {.6, .98},  {.02, .5}, {.5, .02}};
    for (int k = 0; k < places.size(); ++k) {
        const double size = 170 + 130 * dice.generateDouble();
        for (double part : {1., .9, .66}) {
            std::array<double, 7> phase; // every wash runs in its own way
            for (auto &p : phase)
                p = dice.generateDouble() * 6.2832;
            QPainterPath blot;
            for (int step = 0; step <= 180; ++step) {
                const double turn = step * 2 * std::numbers::pi / 180;
                double r = size * part;
                for (int wave = 0; wave < 7; ++wave)
                    r += size * .1 / (1 + wave * .5) * std::sin((wave + 2) * turn + phase[size_t(wave)]);
                const QPointF at(places[k].x() * W + r * 1.25 * std::cos(turn),
                                 places[k].y() * H + r * std::sin(turn));
                step ? blot.lineTo(at) : blot.moveTo(at);
            }
            const auto colour = paints[k % paints.size()];
            painter.setPen(QPen(faint(colour, .1), 2.5));
            painter.setBrush(faint(colour, .19));
            painter.drawPath(blot);
        }
    }
    painter.setPen(Qt::NoPen);
}

// Long fibres in the paper and flakes of gold.
void paintWashi(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(3);
    painter.setBrush(Qt::NoBrush);
    for (int i = 0; i < 420; ++i) {
        const QPointF at(dice.generateDouble() * W, dice.generateDouble() * H);
        const double turn = dice.generateDouble() * 6.2832, length = 25 + 90 * dice.generateDouble();
        const QPointF way(std::cos(turn) * length, std::sin(turn) * length);
        QPainterPath fibre(at);
        fibre.quadTo(at + way / 2 + QPointF(way.y(), -way.x()) * (dice.generateDouble() - .5) * .7,
                     at + way);
        painter.setPen(
            QPen(faint(paints[(i % 3) ? 1 : 0], (i % 3) ? .55 : .2), .8 + dice.generateDouble()));
        painter.drawPath(fibre);
    }
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < 110; ++i) {
        // More of them towards the upper right
        const QPointF at(W * (1 - std::pow(dice.generateDouble(), 1.8)),
                         H * std::pow(dice.generateDouble(), 1.5));
        QPolygonF flake;
        const double size = 2 + 8 * std::pow(dice.generateDouble(), 2);
        for (int k = 0; k < 5; ++k) {
            const double turn = k * 1.2566 + dice.generateDouble();
            flake << at + QPointF(std::cos(turn), std::sin(turn)) * size * (.5 + dice.generateDouble());
        }
        painter.setBrush(faint(paints[2], .35 + .4 * dice.generateDouble()));
        painter.drawPolygon(flake);
    }
}

// Each scale hides a part of those above it, so they need a layer of their own.
void paintWaves(QPainter &painter, QRgb colour) {
    constexpr double r = 80;
    QImage layer(Thumbnail::size, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    QPainter scales(&layer);
    scales.setRenderHint(QPainter::Antialiasing);
    for (int row = 0; row * r / 2 < H + r; ++row)
        for (int k = 0; k * 2 * r < W + 2 * r; ++k) {
            const QPointF at(k * 2 * r + row % 2 * r, row * r / 2);
            scales.setCompositionMode(QPainter::CompositionMode_Clear);
            scales.setPen(Qt::NoPen);
            scales.setBrush(Qt::black);
            scales.drawEllipse(at, r, r);
            scales.setCompositionMode(QPainter::CompositionMode_SourceOver);
            scales.setBrush(Qt::NoBrush);
            scales.setPen(QPen(faint(colour, .3), 3));
            for (double part : {.97, .72, .47, .22})
                scales.drawEllipse(at, r * part, r * part);
        }
    scales.end();
    painter.drawImage(QRectF(0, 0, W, H), layer);
}

void paintDots(QPainter &painter, const Mesh &mesh) {
    const bool half = mesh.motif == Motif::Halftone;
    const double gap = half ? 26 : 88;
    painter.setBrush(faint(mesh.paints[0], .55));
    for (int row = 0; row * gap / 2 < H + gap; ++row)
        for (int k = 0; k * gap < W + gap; ++k) {
            const QPointF at(k * gap + row % 2 * gap / 2, row * gap / 2);
            if (!half) {
                painter.drawEllipse(at, 19, 19);
                continue;
            }
            // One colour grows towards the lower right, the other to the upper right.
            const double low = qBound(0., (at.x() / W * .8 + at.y() / H - .85) / .95, 1.);
            const double high = qBound(0., (at.x() / W * .8 - at.y() / H + .05) / .85, 1.);
            painter.setBrush(faint(mesh.paints[low > high ? 0 : 1], .5));
            const double size = qMax(low, high) * gap * .46;
            if (size > .8)
                painter.drawEllipse(at, size, size);
        }
}

void paintStripes(QPainter &painter, QRgb colour) {
    painter.setBrush(faint(colour, .6));
    for (double x = -H; x < W + H; x += 84)
        painter.drawPolygon(QPolygonF({{x, H}, {x + 42, H}, {x + 42 + H * .6, 0}, {x + H * .6, 0}}));
}

// Coloured glass in lead that a lamp shines through
void paintGlass(QPainter &painter, const QList<QRgb> &paints) {
    QRandomGenerator dice(21);
    constexpr double w = 64, h = 96;
    const QPointF lamp(W * .9, H * .12);
    for (int row = -1; row * h / 2 < H + h; ++row)
        for (int k = -1; k * w < W + w; ++k) {
            const QPointF at(k * w + row % 2 * w / 2, row * h / 2);
            const double away = std::hypot(at.x() - lamp.x(), (at.y() - lamp.y()) * 1.2) / 900;
            const double light = std::exp(-away * away * 2.2);
            painter.setPen(QPen(faint(0x120a06, .25 + .45 * light), 3));
            painter.setBrush(faint(paints[dice.bounded(int(paints.size()))],
                                   (.12 + .5 * light) * (.55 + .45 * dice.generateDouble())));
            painter.drawPolygon(QPolygonF({at - QPointF(0, h / 2), at + QPointF(w / 2, 0),
                                           at + QPointF(0, h / 2), at - QPointF(w / 2, 0)}));
        }
    painter.setPen(Qt::NoPen);
    glow(painter, lamp, 620, faint(0xffc46b, .5));
}

void paintCurtain(QPainter &painter, QRgb lamp) {
    for (int x = 0; x < W; x += 2) {
        // Folds of different width
        const double at = x / 46. + .8 * std::sin(x / 170.) + .35 * std::sin(x / 61.);
        const double fold = std::sin(at * 2);
        painter.fillRect(QRectF(x, 0, 2, H), fold > 0 ? faint(0xffb0a0, .17 * fold * fold)
                                                      : faint(0x000000, .5 * fold * fold));
    }
    glow(painter, {W * .64, H * .42}, 620, faint(lamp, .32));
    QLinearGradient floor(0, H * .55, 0, H);
    floor.setColorAt(0, faint(0, 0));
    floor.setColorAt(1, faint(0, .55));
    painter.fillRect(QRectF(0, 0, W, H), floor);
}

void paintGrid(QPainter &painter, QRgb colour) {
    for (int k = 0; k * 20 < W; ++k) {
        const bool strong = k % 4 == 0;
        painter.setPen(QPen(faint(colour, strong ? .4 : .16), strong ? 1.4 : 1));
        painter.drawLine(QLineF(k * 20, 0, k * 20, H));
        painter.drawLine(QLineF(0, k * 20, W, k * 20));
    }
    painter.setPen(Qt::NoPen);
}

void paintMotif(QPainter &painter, const Mesh &mesh) {
    painter.setPen(Qt::NoPen);
    switch (mesh.motif) {
    case Motif::None:
        break;
    case Motif::Moon:
        return paintMoon(painter, mesh.paints);
    case Motif::Stars:
        return paintStars(painter, mesh.paints, 900);
    case Motif::Lights:
        return paintLights(painter, mesh.paints, 190, {8, 80}, .42, {.62, .95}, .72);
    case Motif::Sunbeams:
        return paintLights(painter, mesh.paints, 110, {12, 120}, mesh.dark ? .2 : .5, {.88, .15}, .75);
    case Motif::Snow:
        return paintLights(painter, mesh.paints, 520, {1.5, 15}, .7, {.5, .5}, .8);
    case Motif::Watercolour:
        return paintWatercolour(painter, mesh.paints);
    case Motif::Washi:
        return paintWashi(painter, mesh.paints);
    case Motif::Waves:
        return paintWaves(painter, mesh.paints[0]);
    case Motif::Dots:
    case Motif::Halftone:
        return paintDots(painter, mesh);
    case Motif::Stripes:
        return paintStripes(painter, mesh.paints[0]);
    case Motif::Glass:
        return paintGlass(painter, mesh.paints);
    case Motif::Curtain:
        return paintCurtain(painter, mesh.paints[0]);
    case Motif::Grid:
        return paintGrid(painter, mesh.paints[0]);
    default:
        return paintScenery(painter, mesh);
    }
}
} // namespace

// ---------------------------------------------------------------- Backgrounds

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
        {"月夜",
         "Moonlit night",
         true,
         {{0, 0, 0x101a38},
          {55, 5, 0x2b4272},
          {85, 20, 0x5f7ba6},
          {10, 100, 0x0b1022},
          {90, 100, 0x25305a}},
         Motif::Moon,
         {0xfff3cf}},
        {"星空",
         "Starry sky",
         true,
         {{0, 0, 0x0d1230},
          {45, 30, 0x35306e},
          {100, 0, 0x14224d},
          {20, 100, 0x3c2a5e},
          {95, 95, 0x7a4a78}},
         Motif::Stars,
         {0xffffff, 0xffe9c0, 0xc9dcff}},
        {"夜の街",
         "City lights",
         true,
         {{0, 0, 0x0b0d1c},
          {50, 20, 0x17193a},
          {100, 5, 0x10203a},
          {15, 100, 0x2a1238},
          {85, 95, 0x3b1a3f}},
         Motif::Lights,
         {0xff5fa2, 0x4fd2ff, 0xffb45c, 0x9d7bff}},
        {"緞帳",
         "Stage curtain",
         true,
         {{0, 0, 0x5c0f1b},
          {50, 10, 0xa32433},
          {100, 0, 0x6a1220},
          {10, 100, 0x2c070f},
          {90, 100, 0x3d0a14}},
         Motif::Curtain,
         {0xffd9a0}},
        {"青海波",
         "Blue waves",
         true,
         {{0, 0, 0x16324f},
          {55, 0, 0x24507a},
          {100, 10, 0x3a6f92},
          {10, 100, 0x0e2138},
          {90, 95, 0x1c3f60}},
         Motif::Waves,
         {0xdfeaf2}},
        {"雪の夜",
         "Snowy night",
         true,
         {{0, 0, 0x22344f},
          {55, 0, 0x47648a},
          {100, 15, 0x8aa6c2},
          {10, 100, 0x18243a},
          {90, 95, 0x3a5272}},
         Motif::Snow,
         {0xffffff}},
        {"墨",
         "Ink black",
         true,
         {{0, 0, 0x1b1b1f},
          {55, 0, 0x2b2b31},
          {100, 15, 0x3a3a42},
          {10, 100, 0x101013},
          {90, 95, 0x222227}}},
        {"木漏れ日",
         "Sunbeams",
         false,
         {{0, 0, 0xeef6dc},
          {55, 0, 0xfcfdf0},
          {100, 0, 0xfff4bd},
          {10, 100, 0xcfe6c4},
          {90, 100, 0xdcecbc}},
         Motif::Sunbeams,
         {0xffffff, 0xfff7c9, 0xb8dba0}},
        {"水彩",
         "Watercolour",
         false,
         {{0, 0, 0xf6fafb},
          {55, 0, 0xffffff},
          {100, 10, 0xf3f4fb},
          {10, 100, 0xf4f9f8},
          {90, 95, 0xfbf5f8}},
         Motif::Watercolour,
         {0x7fb8d6, 0x9fd3c7, 0xb7a7dc, 0xe9b3c6}},
        {"和紙",
         "Washi paper",
         false,
         {{0, 0, 0xf7f1e3},
          {55, 0, 0xfcf8ee},
          {100, 10, 0xf3e9d4},
          {10, 100, 0xefe4cd},
          {90, 95, 0xf6ecd9}},
         Motif::Washi,
         {0xa58b5f, 0xffffff, 0xc9a24b}},
        {"水玉",
         "Polka dots",
         false,
         {{0, 0, 0xffe45c},
          {55, 0, 0xfff0a0},
          {100, 10, 0xffd23f},
          {10, 100, 0xffdf6b},
          {90, 95, 0xffc94a}},
         Motif::Dots,
         {0xffffff}},
        {"網点",
         "Halftone",
         false,
         {{0, 0, 0xd6f5f7},
          {55, 0, 0xf4fdff},
          {100, 10, 0xa9e6f0},
          {10, 100, 0xc4eef5},
          {90, 95, 0xffd3e4}},
         Motif::Halftone,
         {0xff6fa5, 0x28b7d3}},
        {"ストライプ",
         "Stripes",
         false,
         {{0, 0, 0xffe3ea},
          {55, 0, 0xfff6f4},
          {100, 10, 0xffcfdc},
          {10, 100, 0xffeadf},
          {90, 95, 0xffd8d0}},
         Motif::Stripes,
         {0xffffff}},
        {"ステンドグラス",
         "Stained glass",
         true,
         {{0, 0, 0x2a1710},
          {55, 0, 0x4a2818},
          {100, 5, 0x8a4f24},
          {10, 100, 0x1c0f0c},
          {90, 95, 0x3a1d14}},
         Motif::Glass,
         {0xe8a03c, 0xf0c260, 0xb8402c, 0x3f8f6a, 0xd9742e}},
        {"方眼紙",
         "Graph paper",
         false,
         {{0, 0, 0xfbfdff},
          {55, 0, 0xffffff},
          {100, 10, 0xf3f8fd},
          {10, 100, 0xf5f9fd},
          {90, 95, 0xeef4fa}},
         Motif::Grid,
         {0x7aa7d0}},
        {"白紙",
         "White paper",
         false,
         {{0, 0, 0xfdfdfc},
          {55, 0, 0xffffff},
          {100, 10, 0xf6f6f5},
          {10, 100, 0xf7f7f6},
          {90, 95, 0xf0f0ef}}},
        {"白磁",
         "Porcelain",
         false,
         {{0, 0, 0xf8f9fa},
          {55, 0, 0xfbfbfc},
          {100, 10, 0xf1f3f5},
          {10, 100, 0xf4f6f7},
          {90, 95, 0xeaedf0}}},
        {"窓明かり",
         "Window light",
         false,
         {{0, 0, 0xe3dfda},
          {55, 0, 0xe7e4df},
          {100, 10, 0xe9e5e0},
          {10, 100, 0xddd9d4},
          {90, 95, 0xe1ddd7}},
         Motif::Window,
         {0xfffcf5}},
        {"葉影",
         "Leaf shadows",
         false,
         {{0, 0, 0xeaefe9},
          {55, 0, 0xeff3ed},
          {100, 10, 0xe6ece4},
          {10, 100, 0xe3eae2},
          {90, 95, 0xdfe7df}},
         Motif::Leaves,
         {0x7f9788}},
        {"音の帯",
         "Ribbon of sound",
         false,
         {{0, 0, 0xf4f6fc},
          {55, 0, 0xf8f9fd},
          {100, 10, 0xecf0fa},
          {10, 100, 0xf0f3fa},
          {90, 95, 0xe8eaf8}},
         Motif::Ribbon,
         {0xa3b6e2, 0xa49cda}},
        {"遠山",
         "Distant hills",
         false,
         {{0, 0, 0xf4f3f0},
          {55, 0, 0xf8f7f4},
          {100, 10, 0xf1f0ed},
          {10, 100, 0xeeefee},
          {90, 95, 0xe8ebec}},
         Motif::Hills,
         {0x7b909e, 0xe6aea4}},
        {"図形",
         "Shapes",
         false,
         {{0, 0, 0xf5f1e9},
          {55, 0, 0xf7f4ed},
          {100, 10, 0xf5f1e9},
          {10, 100, 0xf3eee5},
          {90, 95, 0xf4f0e7}},
         Motif::Shapes,
         {0xf1e4c9, 0xd1dfda, 0xf0d9d0, 0xcdd7df}},
        {"色紙",
         "Cut paper",
         false,
         {{0, 0, 0xfcfcfb},
          {55, 0, 0xfffffe},
          {100, 10, 0xfbfcfc},
          {10, 100, 0xfafbfb},
          {90, 95, 0xfcfbfb}},
         Motif::Paper,
         {0xffe9e5, 0xdff1f6, 0xfff5d8}},
        {"黒鍵",
         "Black keys",
         true,
         {{0, 0, 0x46484c},
          {55, 0, 0x4b4d51},
          {100, 10, 0x47494d},
          {10, 100, 0x38393c},
          {90, 95, 0x404246}},
         Motif::Keys,
         {0xffffff, 0x303135, 0x393a3e}},
        {"弦",
         "Strings",
         false,
         {{0, 0, 0xeff2f3},
          {55, 0, 0xf5f7f7},
          {100, 10, 0xedf0f1},
          {10, 100, 0xe9edee},
          {90, 95, 0xe4e9eb}},
         Motif::Strings,
         {0x8fa2ab, 0xc4a873}},
        {"レコード",
         "Record",
         false,
         {{0, 0, 0xf2eceb},
          {55, 0, 0xf6f1f0},
          {100, 10, 0xeee7e6},
          {10, 100, 0xebe4e3},
          {90, 95, 0xe6dedd}},
         Motif::Record,
         {0xecd0b6, 0xcfc5c5, 0xffffff}},
        {"朧月",
         "Hazy moon",
         true,
         {{0, 0, 0x3a465d},
          {55, 0, 0x424f68},
          {100, 10, 0x4a5872},
          {10, 100, 0x343f55},
          {90, 95, 0x3b475f}},
         Motif::Hills,
         {0x242d3f, 0xe6e0d0}},
        {"夕凪",
         "Evening calm",
         false,
         {{0, 0, 0xe6ebf4},
          {55, 0, 0xf0ecf2},
          {100, 10, 0xf7ebea},
          {10, 100, 0xdfe5f0},
          {90, 95, 0xe8e6ef}},
         Motif::Sunset,
         {0xfbdcc8, 0xf4c6bd, 0xc5cfe0}},
        {"灯り",
         "Lamplight",
         false,
         {{0, 0, 0xeee4d8},
          {55, 0, 0xf2e9de},
          {100, 10, 0xf3e9db},
          {10, 100, 0xe8ddd0},
          {90, 95, 0xebe0d3}},
         Motif::Lamp,
         {0xfffaee, 0xb7a08b, 0xd0bba6}},
        {"ネオン管",
         "Neon tube",
         true,
         {{0, 0, 0x3d394b},
          {55, 0, 0x444054},
          {100, 10, 0x474258},
          {10, 100, 0x343040},
          {90, 95, 0x3c3849}},
         Motif::Tube,
         {0xe6b3c8, 0xb3bfe8}},
        {"映写",
         "Projector",
         true,
         {{0, 0, 0x35403e},
          {55, 0, 0x3b4745},
          {100, 10, 0x424f4c},
          {10, 100, 0x2b3432},
          {90, 95, 0x333d3b}},
         Motif::Projector,
         {0xdbe6e0}},
        {"生成り",
         "Unbleached cloth",
         false,
         {{0, 0, 0xf8f5ef},
          {55, 0, 0xfbf9f4},
          {100, 10, 0xf5f1e9},
          {10, 100, 0xf5f1ea},
          {90, 95, 0xeee8dd}}},
        {"淡墨",
         "Pale ink",
         false,
         {{0, 0, 0xf6f6f4},
          {55, 0, 0xfaf9f8},
          {100, 10, 0xf1f1ef},
          {10, 100, 0xf2f2f0},
          {90, 95, 0xebebe9}},
         Motif::Wash,
         {0x8b8f92}},
        {"一本線",
         "One line",
         false,
         {{0, 0, 0xf7f8fa},
          {55, 0, 0xfbfbfd},
          {100, 10, 0xf4f5f9},
          {10, 100, 0xf5f6f9},
          {90, 95, 0xeff1f6}},
         Motif::Line,
         {0x9aa3b4}},
        {"花びら",
         "Petals",
         false,
         {{0, 0, 0xfef8f8},
          {55, 0, 0xfffafa},
          {100, 10, 0xfcf0f2},
          {10, 100, 0xfcf2f3},
          {90, 95, 0xf8e6ea}},
         Motif::Petals,
         {0xf3c3cf, 0xfbe1e6}},
        {"光の筋",
         "Rays",
         false,
         {{0, 0, 0xf1f5e8},
          {55, 0, 0xf5f8ee},
          {100, 10, 0xeaf1de},
          {10, 100, 0xedf3e2},
          {90, 95, 0xe2ebd3}},
         Motif::Rays,
         {0xfffff6}},
        {"弧",
         "Arcs",
         false,
         {{0, 0, 0xf8f6fc},
          {55, 0, 0xfbf9fd},
          {100, 10, 0xf1eef9},
          {10, 100, 0xf3f0fa},
          {90, 95, 0xe9e4f5}},
         Motif::Arcs,
         {0xa99bd0}},
        {"陽だまり",
         "Patch of sun",
         false,
         {{0, 0, 0xfef8f1},
          {55, 0, 0xfffbf6},
          {100, 10, 0xfdf0e4},
          {10, 100, 0xfdf1e6},
          {90, 95, 0xfae6d6}},
         Motif::Disc,
         {0xf8cfae}},
        {"すだれ",
         "Blind",
         false,
         {{0, 0, 0xf9f6e9},
          {55, 0, 0xfbf9ee},
          {100, 10, 0xf8f4e5},
          {10, 100, 0xf7f3e3},
          {90, 95, 0xf4eedb}},
         Motif::Slats,
         {0xfffef6}},
        {"輪",
         "Rings",
         false,
         {{0, 0, 0xf3fbf8},
          {55, 0, 0xf7fcfb},
          {100, 10, 0xe9f6f2},
          {10, 100, 0xecf7f3},
          {90, 95, 0xdff1eb}},
         Motif::Rings,
         {0x8cc3b3}},
        {"湯気",
         "Steam",
         false,
         {{0, 0, 0xf0e7dc},
          {55, 0, 0xf4ece3},
          {100, 10, 0xede2d5},
          {10, 100, 0xebdfd2},
          {90, 95, 0xe6d8c8}},
         Motif::Steam,
         {0xfffdf9}},
        {"雲",
         "Clouds",
         false,
         {{0, 0, 0xe4f0f8},
          {55, 0, 0xe9f4fa},
          {100, 10, 0xddecf6},
          {10, 100, 0xeef6fa},
          {90, 95, 0xe8f2f8}},
         Motif::Clouds,
         {0xffffff}},
        {"朝霧",
         "Morning mist",
         false,
         {{0, 0, 0xeef2f3},
          {55, 0, 0xf4f7f7},
          {100, 10, 0xe9eeef},
          {10, 100, 0xf3f5f5},
          {90, 95, 0xeef1f2}},
         Motif::Woods,
         {0x8ba0a0}},
        {"波打ち際",
         "Water's edge",
         false,
         {{0, 0, 0xe3f1f1},
          {55, 0, 0xeaf5f4},
          {100, 10, 0xd9ecee},
          {10, 100, 0xf5f1e7},
          {90, 95, 0xf3ede0}},
         Motif::Shore,
         {0xffffff, 0xb9dadd}},
        {"雨",
         "Rain",
         false,
         {{0, 0, 0xedf1f5},
          {55, 0, 0xf1f4f7},
          {100, 10, 0xe6ebf1},
          {10, 100, 0xe8edf2},
          {90, 95, 0xdee5ec}},
         Motif::Ripples,
         {0x8fa3b8}},
        {"淡雪",
         "Light snow",
         false,
         {{0, 0, 0xe9f0f6},
          {55, 0, 0xeff4f9},
          {100, 10, 0xe4ecf4},
          {10, 100, 0xedf2f8},
          {90, 95, 0xe2eaf3}},
         Motif::Flakes,
         {0xffffff}},
        {"淡彩",
         "Pale wash of colours",
         false,
         {{0, 0, 0xfbfcfd},
          {55, 0, 0xfdfdfd},
          {100, 10, 0xf8fafc},
          {10, 100, 0xf9fafc},
          {90, 95, 0xf6f8fb}},
         Motif::Watercolour,
         {0xcfe3f0, 0xdcd6ee, 0xcfeae2, 0xf6dbe2}},
        {"星座",
         "Constellation",
         true,
         {{0, 0, 0x38455d},
          {55, 0, 0x3f4d67},
          {100, 10, 0x445370},
          {10, 100, 0x313c51},
          {90, 95, 0x384459}},
         Motif::Constellation,
         {0xe9edf6}},
        {"白藍",
         "Pale indigo",
         false,
         {{0, 0, 0xf3f8fb},
          {55, 0, 0xf8fbfd},
          {100, 10, 0xebf3f9},
          {10, 100, 0xedf4f9},
          {90, 95, 0xdfebf4}},
         Motif::Swell,
         {0xa9c6dd}},
        {"桜貝",
         "Pink shell",
         false,
         {{0, 0, 0xfdf6f3},
          {55, 0, 0xfefaf8},
          {100, 10, 0xfbefeb},
          {10, 100, 0xfbf1ed},
          {90, 95, 0xf7e4df}},
         Motif::Shell,
         {0xf6d3cc, 0xfbe6df}},
        {"竹林",
         "Bamboo",
         false,
         {{0, 0, 0xf3f7ee},
          {55, 0, 0xf8faf4},
          {100, 10, 0xebf2e4},
          {10, 100, 0xedf3e6},
          {90, 95, 0xe0ebd8}},
         Motif::Bamboo,
         {0xa9c3a0, 0x8fb08c}},
        {"ラベンダー",
         "Lavender",
         false,
         {{0, 0, 0xf7f5fb},
          {55, 0, 0xfbf9fd},
          {100, 10, 0xf1eef8},
          {10, 100, 0xf2eff8},
          {90, 95, 0xe7e2f2}},
         Motif::Lavender,
         {0xb8abd9, 0xa9bba4}},
        {"輪切り",
         "Slices of lemon",
         false,
         {{0, 0, 0xfdfbea},
          {55, 0, 0xfefdf3},
          {100, 10, 0xfbf8dd},
          {10, 100, 0xfbf8e2},
          {90, 95, 0xf7f2cd}},
         Motif::Citrus,
         {0xf5e294, 0xf8ecab}},
        {"首飾り",
         "String of pearls",
         false,
         {{0, 0, 0xf6f5f6},
          {55, 0, 0xfaf9fa},
          {100, 10, 0xf0eef1},
          {10, 100, 0xf2f0f2},
          {90, 95, 0xe9e6eb}},
         Motif::Beads,
         {0xd9d3dc}},
        {"梅の枝",
         "Branch of plum",
         false,
         {{0, 0, 0xfbf7f3},
          {55, 0, 0xfdfbf8},
          {100, 10, 0xf8f1ec},
          {10, 100, 0xf7f1ec},
          {90, 95, 0xf2e7e1}},
         Motif::Plum,
         {0xf3c9cf, 0xb7a097, 0xefd9a0}},
        {"綿毛",
         "Dandelion",
         false,
         {{0, 0, 0xf1f7ef},
          {55, 0, 0xf7faf3},
          {100, 10, 0xe8f2ea},
          {10, 100, 0xf7f7e6},
          {90, 95, 0xeff2d9}},
         Motif::Fluff,
         {0xa9bfa0, 0xa5b996}},
        {"若葉の光",
         "Leaves in the light",
         false,
         {{0, 0, 0xf3f9e9},
          {55, 0, 0xf8fbf1},
          {100, 10, 0xe9f4da},
          {10, 100, 0xecf5df},
          {90, 95, 0xdfeecb}},
         Motif::Sprouts,
         {0xa9cf86}},
        {"紫陽花",
         "Hydrangea",
         false,
         {{0, 0, 0xeef2f9},
          {55, 0, 0xf4f6fb},
          {100, 10, 0xe8ecf7},
          {10, 100, 0xe9eef6},
          {90, 95, 0xdfe4f1}},
         Motif::Hydrangea,
         {0xb4c6e8, 0xc9bbe6, 0xafc6ae}},
        {"風鈴",
         "Wind chime",
         false,
         {{0, 0, 0xecf6f8},
          {55, 0, 0xf4fafb},
          {100, 10, 0xe3f1f5},
          {10, 100, 0xe8f3f6},
          {90, 95, 0xd9ebf0}},
         Motif::Chime,
         {0x86b6c6, 0xf1b3ac}},
        {"入道雲",
         "Summer cloud",
         false,
         {{0, 0, 0xd9ebf7},
          {55, 0, 0xe1f0f9},
          {100, 10, 0xcfe5f4},
          {10, 100, 0xe6f2f9},
          {90, 95, 0xdfeef7}},
         Motif::Summer,
         {0xa3cce3, 0xc3d9ea}},
        {"秋桜",
         "Cosmos",
         false,
         {{0, 0, 0xfbf5f8},
          {55, 0, 0xfdf9fa},
          {100, 10, 0xf8eef4},
          {10, 100, 0xf8f1f3},
          {90, 95, 0xf3e6ec}},
         Motif::Cosmos,
         {0xefb9cf, 0xf8dce6, 0xa9bc9e}},
        {"紅葉",
         "Autumn leaves",
         false,
         {{0, 0, 0xfcf6ef},
          {55, 0, 0xfdfaf5},
          {100, 10, 0xfaeee3},
          {10, 100, 0xf9f0e6},
          {90, 95, 0xf4e3d5}},
         Motif::Maple,
         {0xe9ac94, 0xeecb94}},
        {"すすき",
         "Pampas grass",
         false,
         {{0, 0, 0xf3f1ef},
          {55, 0, 0xf7f5f3},
          {100, 10, 0xefecec},
          {10, 100, 0xf0ecea},
          {90, 95, 0xe7e2e4}},
         Motif::Pampas,
         {0xfbeec6, 0xbba98f}},
        {"雪の結晶",
         "Snow crystals",
         false,
         {{0, 0, 0xedf3f9},
          {55, 0, 0xf4f8fb},
          {100, 10, 0xe5edf6},
          {10, 100, 0xe9f0f7},
          {90, 95, 0xdde7f2}},
         Motif::Crystals,
         {0x8fb0d0}},
        {"飾り玉",
         "Baubles",
         false,
         {{0, 0, 0xf5f6f1},
          {55, 0, 0xf9faf6},
          {100, 10, 0xeff2eb},
          {10, 100, 0xf0f2ec},
          {90, 95, 0xe6ebe2}},
         Motif::Ornaments,
         {0xe9b8ad, 0xb5cbb4, 0xf0dcab, 0xb9aa8c}},
        {"湖面",
         "Lake",
         false,
         {{0, 0, 0xeaf1f4},
          {55, 0, 0xf1f6f7},
          {100, 10, 0xe3ecf0},
          {10, 100, 0xe6eef1},
          {90, 95, 0xdae5ea}},
         Motif::Lake,
         {0x8fabb8}},
        {"丘の木",
         "Tree on a hill",
         false,
         {{0, 0, 0xe9f3f5},
          {55, 0, 0xf0f7f7},
          {100, 10, 0xe3eff3},
          {10, 100, 0xeef4e4},
          {90, 95, 0xe4eed6}},
         Motif::Meadow,
         {0xa9c791, 0xa8957d}},
        {"街並み",
         "Town",
         false,
         {{0, 0, 0xf4f1ef},
          {55, 0, 0xf8f6f4},
          {100, 10, 0xf0ebe9},
          {10, 100, 0xf0ebe8},
          {90, 95, 0xe8e0de}},
         Motif::Town,
         {0xdcc9c2, 0xcfcbd2, 0xe4d6c4}},
        {"虹",
         "Rainbow",
         false,
         {{0, 0, 0xf0f5f9},
          {55, 0, 0xf6f9fb},
          {100, 10, 0xe9f1f7},
          {10, 100, 0xeef4f8},
          {90, 95, 0xe6edf4}},
         Motif::Rainbow,
         {0xf6c3c0, 0xf8dcb4, 0xf7efb6, 0xc6e5c3, 0xb7d8ee, 0xcdc3e8}},
        {"櫛歯",
         "Music box",
         false,
         {{0, 0, 0xf8f3ec},
          {55, 0, 0xfbf8f3},
          {100, 10, 0xf4ece3},
          {10, 100, 0xf3ebe2},
          {90, 95, 0xece1d5}},
         Motif::Comb,
         {0xdcc49c, 0xc9bfb4, 0xb08f5f}},
        {"響孔",
         "Sound hole",
         false,
         {{0, 0, 0xf8f0e5},
          {55, 0, 0xfbf6ee},
          {100, 10, 0xf4e9da},
          {10, 100, 0xf3e8d9},
          {90, 95, 0xecdcc8}},
         Motif::Guitar,
         {0xc39e76, 0xfffaf0}},
        {"ドット絵",
         "Pixels",
         false,
         {{0, 0, 0xeaf4f6},
          {55, 0, 0xf1f8f9},
          {100, 10, 0xe4eff5},
          {10, 100, 0xeaf0f7},
          {90, 95, 0xe4e6f4}},
         Motif::Pixels,
         {0xa9b4e0, 0xf2b3bf}},
        {"回転",
         "Turning",
         false,
         {{0, 0, 0xfaf4f6},
          {55, 0, 0xfcf9fa},
          {100, 10, 0xf5ecf1},
          {10, 100, 0xf6eef3},
          {90, 95, 0xefe3ec}},
         Motif::Swirl,
         {0xd29db8, 0xb3a3d2}},
        {"切り絵",
         "Cut paper scene",
         false,
         {{0, 0, 0xedf4f6},
          {55, 0, 0xf5f9f8},
          {100, 10, 0xe6f0f4},
          {10, 100, 0xf6f4ea},
          {90, 95, 0xefeadb}},
         Motif::Storybook,
         {0xcfe0c9, 0xb4cfb8, 0xfbe7ae, 0xf3cdbf}},
        {"航空便",
         "Air mail",
         false,
         {{0, 0, 0xeef1f4},
          {55, 0, 0xf4f6f8},
          {100, 10, 0xe7ebf0},
          {10, 100, 0xeae9e6},
          {90, 95, 0xe2e0dc}},
         Motif::Letter,
         {0xe39a96, 0x8fa6cb, 0xc9d8c5}},
        {"飾り枠",
         "Ornamental frame",
         false,
         {{0, 0, 0xfaf7f0},
          {55, 0, 0xfcfaf5},
          {100, 10, 0xf7f2e8},
          {10, 100, 0xf6f1e7},
          {90, 95, 0xf0e8da}},
         Motif::Frame,
         {0xbfa676}},
        {"本棚",
         "Bookshelf",
         false,
         {{0, 0, 0xf5f0e8},
          {55, 0, 0xf9f5ef},
          {100, 10, 0xf0e9df},
          {10, 100, 0xf0e9de},
          {90, 95, 0xe8dece}},
         Motif::Books,
         {0xc5b8a2, 0xb3bfae, 0xd3b3a4, 0xc2c3cc, 0xa48f74}},
        {"文字盤",
         "Clock face",
         false,
         {{0, 0, 0xf6f3ed},
          {55, 0, 0xfaf8f3},
          {100, 10, 0xf1ece3},
          {10, 100, 0xf1ece2},
          {90, 95, 0xe9e1d3}},
         Motif::Clock,
         {0xb39c74, 0x8b7a62}},
        {"風船",
         "Balloons",
         false,
         {{0, 0, 0xf4f7fb},
          {55, 0, 0xf9fafc},
          {100, 10, 0xeef3f9},
          {10, 100, 0xfbf4f3},
          {90, 95, 0xf8ecec}},
         Motif::Balloons,
         {0xf3b5b5, 0xf6dc9c, 0xa8cdea, 0xa8a8b4}},
        {"夜景",
         "City at night",
         true,
         {{0, 0, 0x39425a},
          {55, 0, 0x414a63},
          {100, 10, 0x464a66},
          {10, 100, 0x31394f},
          {90, 95, 0x4a4660}},
         Motif::Skyline,
         {0x20273a, 0xf6dca8}},
        {"水底",
         "Under the sea",
         true,
         {{0, 0, 0x2f4c5c},
          {55, 0, 0x375767},
          {100, 10, 0x3b5d6c},
          {10, 100, 0x243c4a},
          {90, 95, 0x294553}},
         Motif::Depths,
         {0xcfeaf0}},
        {"蛍",
         "Fireflies",
         true,
         {{0, 0, 0x2f423f},
          {55, 0, 0x374b47},
          {100, 10, 0x3a4c4a},
          {10, 100, 0x24332f},
          {90, 95, 0x2b3d38}},
         Motif::Fireflies,
         {0x17231f, 0xe9f0a4}},
        {"花火",
         "Fireworks",
         true,
         {{0, 0, 0x3c4059},
          {55, 0, 0x444862},
          {100, 10, 0x484a66},
          {10, 100, 0x323549},
          {90, 95, 0x3d3b52}},
         Motif::Fireworks,
         {0xf3d6a6, 0xe6b3c4, 0xb4cbec}},
        {"光の幕",
         "Curtain of light",
         true,
         {{0, 0, 0x2e4252},
          {55, 0, 0x354b5a},
          {100, 10, 0x37475f},
          {10, 100, 0x263644},
          {90, 95, 0x313553}},
         Motif::Veil,
         {0x9fdcc4, 0xa7a5dc}},
        {"ろうそく",
         "Candle",
         true,
         {{0, 0, 0x4b4038},
          {55, 0, 0x544840},
          {100, 10, 0x564a40},
          {10, 100, 0x3a312b},
          {90, 95, 0x463b33}},
         Motif::Candle,
         {0xf7d59c, 0xe9dfcf}},
        {"惑星",
         "Planet",
         true,
         {{0, 0, 0x3e3b52},
          {55, 0, 0x46425b},
          {100, 10, 0x4a4560},
          {10, 100, 0x32303f},
          {90, 95, 0x3f394f}},
         Motif::Planet,
         {0xd8b9a8, 0xe6d8c4, 0x7d6a86}},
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
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / W, size.height() / H);
    paintMotif(painter, *this);
    painter.end();
    return image;
}
