// The backgrounds of the thumbnail and the colours that follow from them.
#include "motifs.h"
#include "parts.h"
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

static std::array<double, 3> linearOf(double light, double x, double y) {
    const auto cube = [](double v) { return v * v * v; };
    const double l = cube(light + .3963377774 * x + .2158037573 * y);
    const double m = cube(light - .1055613458 * x - .0638541728 * y);
    const double s = cube(light - .0894841775 * x - 1.2914855480 * y);
    return {4.0767416621 * l - 3.3077115913 * m + .2309699292 * s,
            -1.2684380046 * l + 2.6097574011 * m - .3413193965 * s,
            -.0041960863 * l - .7034186147 * m + 1.7076147010 * s};
}

std::optional<QColor> shownAs(double light, double x, double y, bool always) {
    const auto parts = linearOf(light, x, y);
    if (!always && std::ranges::any_of(parts, [](double p) { return p < -.0005 || p > 1.0005; }))
        return {};
    const auto part = [&](size_t i) { return float(fromLinear(qBound(0., parts[i], 1.))); };
    return QColor::fromRgbF(part(0), part(1), part(2));
}

std::optional<QRgb> pixelOf(double light, double a, double b) {
    // The curve rises, so where both ends of a step have the same number, all between them has it.
    constexpr int steps = 4096;
    static const auto numbers = [] {
        std::array<int, steps + 1> all;
        for (int i = 0; i <= steps; ++i)
            all[size_t(i)] = QColor::fromRgbF(float(fromLinear(double(i) / steps)), 0, 0).red();
        return all;
    }();
    const auto parts = linearOf(light, a, b);
    std::array<int, 3> pixel;
    for (size_t i = 0; i < 3; ++i) {
        const auto step = size_t(qBound(0., parts[i], 1.) * steps);
        pixel[i] = numbers[step];
        if (parts[i] < 0 || parts[i] > 1 || pixel[i] != numbers[qMin(step + 1, size_t(steps))]) {
            const auto colour = shownAs(light, a, b);
            return colour ? std::optional(colour->rgb()) : std::nullopt;
        }
    }
    return qRgb(pixel[0], pixel[1], pixel[2]);
}

QColor colourOf(Tint tint) {
    const double turn = tint.hue * std::numbers::pi / 180;
    for (double chroma = tint.chroma;; chroma = qMax(0., chroma - .005))
        if (const auto colour =
                shownAs(tint.light, chroma * std::cos(turn), chroma * std::sin(turn), chroma <= 0))
            return *colour;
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
    static const QList<Mesh> first{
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
        {"等高線",
         "Contour lines",
         false,
         {{0, 0, 0xf7f5f2},
          {55, 0, 0xf7f5f2},
          {100, 10, 0xf2edea},
          {10, 100, 0xf4f2f0},
          {90, 95, 0xf2eeeb}},
         Motif::Contours,
         {0xb3a192, 0x997866}},
        {"糸",
         "Threads",
         false,
         {{0, 0, 0xf7f6f3},
          {55, 0, 0xf7f6f3},
          {100, 10, 0xf3f0ec},
          {10, 100, 0xf4f3f0},
          {90, 95, 0xf2f0ec}},
         Motif::Threads,
         {0x97a7b7, 0xcfa69e}},
        {"製図",
         "Drafting",
         false,
         {{0, 0, 0xf7f9fc},
          {55, 0, 0xf7fafc},
          {100, 10, 0xeef4fa},
          {10, 100, 0xf4f7f9},
          {90, 95, 0xeff4f9}},
         Motif::Grid,
         {0x8fb0c8}},
        {"磨りガラス",
         "Frosted glass",
         false,
         {{0, 0, 0xeef7fd},
          {55, 0, 0xeef7fd},
          {100, 10, 0xdbeffe},
          {10, 100, 0xebf4fa},
          {90, 95, 0xe1f1fb}},
         Motif::Panes,
         {0xa6cae0, 0xc2dde2}},
        {"モザイク",
         "Mosaic",
         false,
         {{0, 0, 0xf9f6ee},
          {55, 0, 0xfaf7ee},
          {100, 10, 0xf5efe6},
          {10, 100, 0xf7f4eb},
          {90, 95, 0xf5f0e6}},
         Motif::Mosaic,
         {0xd9c099, 0xe8c0b2, 0xaad0d1}},
        {"階段",
         "Stairs",
         false,
         {{0, 0, 0xf5eef1},
          {55, 0, 0xf5eff1},
          {100, 10, 0xefe7ee},
          {10, 100, 0xf2ecee},
          {90, 95, 0xf0e8ed}},
         Motif::Steps,
         {0xc3b1c1, 0xccc8d6}},
        {"折り紙",
         "Folded paper",
         false,
         {{0, 0, 0xfef0ed},
          {55, 0, 0xfff0ee},
          {100, 10, 0xfee4e3},
          {10, 100, 0xfcedeb},
          {90, 95, 0xfde7e4}},
         Motif::Facets,
         {0xefbcba, 0xf1d8cf, 0xd8b1c2}},
        {"霧雨",
         "Drizzle",
         false,
         {{0, 0, 0xeef3f6},
          {55, 0, 0xeef4f7},
          {100, 10, 0xe4ebf1},
          {10, 100, 0xebf1f4},
          {90, 95, 0xe6edf1}},
         Motif::Rays,
         {0xc4d4dc}},
        {"五線紙",
         "Music paper",
         false,
         {{0, 0, 0xf6f7e5},
          {55, 0, 0xf6f7e5},
          {100, 10, 0xedf0d9},
          {10, 100, 0xf4f4e2},
          {90, 95, 0xeff1db}},
         Motif::Ribbon,
         {0xafb68b, 0xcec4a0}},
        {"額縁",
         "Picture frame",
         false,
         {{0, 0, 0xf7ede3},
          {55, 0, 0xf7eee3},
          {100, 10, 0xf3e3d7},
          {10, 100, 0xf4ebe1},
          {90, 95, 0xf3e6da}},
         Motif::Frame,
         {0xa68d71}},
        {"朝焼け",
         "Sunrise",
         false,
         {{0, 0, 0xfdf2e6},
          {55, 0, 0xfdf2e6},
          {100, 10, 0xfde5e4},
          {10, 100, 0xfaefe3},
          {90, 95, 0xfee8de}},
         Motif::Horizon,
         {0xfec2a1, 0xe1c8de}},
        {"凪",
         "Dead calm",
         false,
         {{0, 0, 0xf9f0e5},
          {55, 0, 0xf9f1e5},
          {100, 10, 0xe9e8f8},
          {10, 100, 0xf6eee2},
          {90, 95, 0xf4eadc}},
         Motif::Moonpath,
         {0xfff4e2, 0xb1c7de}},
        {"シャボン玉",
         "Soap bubbles",
         false,
         {{0, 0, 0xfaf4fa},
          {55, 0, 0xfaf4fa},
          {100, 10, 0xe3f5f3},
          {10, 100, 0xf7f2f8},
          {90, 95, 0xf6edf7}},
         Motif::Bubbles,
         {0xb8e9eb, 0xe9b8e4, 0x89dbdf}},
        {"プリズム",
         "Prism",
         false,
         {{0, 0, 0xfdf2f2},
          {55, 0, 0xfdf2f2},
          {100, 10, 0xe1f5f6},
          {10, 100, 0xfdeeee},
          {90, 95, 0xfeebeb}},
         Motif::Rainbow,
         {0xfcbfbe, 0xfed0b2, 0xf6e8b3, 0xbce7ca, 0xaed7f5, 0xcdbfe9}},
        {"泉",
         "Spring water",
         false,
         {{0, 0, 0xeef9fa},
          {55, 0, 0xeff9fa},
          {100, 10, 0xdbf2f7},
          {10, 100, 0xecf6f7},
          {90, 95, 0xe1f3f6}},
         Motif::Ripples,
         {0x8eb9c7}},
        {"氷河",
         "Glacier",
         false,
         {{0, 0, 0xeff7fa},
          {55, 0, 0xeff7fa},
          {100, 10, 0xdaecf6},
          {10, 100, 0xecf4f7},
          {90, 95, 0xe0eff6}},
         Motif::Crystals,
         {0x99bdd3}},
        {"若葉影",
         "Shade of new leaves",
         false,
         {{0, 0, 0xf3f8ec},
          {55, 0, 0xf3f8ec},
          {100, 10, 0xe4f1dd},
          {10, 100, 0xf0f5e9},
          {90, 95, 0xe9f2e1}},
         Motif::Leaves,
         {0x89a17c}},
        {"藤の雨",
         "Rain of wisteria",
         false,
         {{0, 0, 0xf5f2fc},
          {55, 0, 0xf5f2fc},
          {100, 10, 0xf0e7fc},
          {10, 100, 0xf2eff9},
          {90, 95, 0xf0eafa}},
         Motif::Petals,
         {0xbda5da, 0xc9c6ea}},
        {"抹茶",
         "Matcha",
         false,
         {{0, 0, 0xf1f4e2},
          {55, 0, 0xf1f4e2},
          {100, 10, 0xe4edd4},
          {10, 100, 0xeef1df},
          {90, 95, 0xe8eed7}},
         Motif::Steam,
         {0xa9b987}},
        {"蜂蜜",
         "Honey",
         false,
         {{0, 0, 0xfbf3e1},
          {55, 0, 0xfbf4e1},
          {100, 10, 0xf9e9cd},
          {10, 100, 0xf8f1de},
          {90, 95, 0xf8ebd2}},
         Motif::Disc,
         {0xf2cb83}},
        {"麦畑",
         "Wheat field",
         false,
         {{0, 0, 0xfaf5e6},
          {55, 0, 0xfbf5e7},
          {100, 10, 0xf7ebd7},
          {10, 100, 0xf8f2e4},
          {90, 95, 0xf6eedb}},
         Motif::Pampas,
         {0xfef5d9, 0xc29e61}},
        {"桃の花",
         "Peach blossom",
         false,
         {{0, 0, 0xfef2f1},
          {55, 0, 0xfef2f2},
          {100, 10, 0xfde6e9},
          {10, 100, 0xfbefef},
          {90, 95, 0xfce9ea}},
         Motif::Cosmos,
         {0xfbbfc6, 0xf9d1e3, 0xe3c78e}},
        {"綿菓子",
         "Cotton candy",
         false,
         {{0, 0, 0xfef1f6},
          {55, 0, 0xfef1f7},
          {100, 10, 0xe2f1fc},
          {10, 100, 0xfbeff4},
          {90, 95, 0xf0edfb}},
         Motif::Clouds,
         {0xfcfbff}},
        {"薔薇水",
         "Rose water",
         false,
         {{0, 0, 0xfdf2f6},
          {55, 0, 0xfef2f6},
          {100, 10, 0xfbe9f2},
          {10, 100, 0xfbeff3},
          {90, 95, 0xfaeaf1}},
         Motif::Beads,
         {0xedcddb}},
        {"珊瑚",
         "Coral",
         false,
         {{0, 0, 0xfef2ee},
          {55, 0, 0xfef2ef},
          {100, 10, 0xfee2dc},
          {10, 100, 0xfcefec},
          {90, 95, 0xfee7e1}},
         Motif::Swell,
         {0xf19f91}},
        {"露草",
         "Dayflower",
         false,
         {{0, 0, 0xecf2ff},
          {55, 0, 0xecf3ff},
          {100, 10, 0xdfe9fc},
          {10, 100, 0xe9f0fc},
          {90, 95, 0xe1ebfd}},
         Motif::Fluff,
         {0xfbfcfc, 0x95abd8}},
        {"石墨",
         "Graphite",
         true,
         {{0, 0, 0x2b2d30},
          {55, 0, 0x2e2f32},
          {100, 10, 0x45494e},
          {10, 100, 0x232527},
          {90, 95, 0x33363a}},
         Motif::Contours,
         {0x89939e, 0xb3c7d6}},
        {"黒曜石",
         "Obsidian",
         true,
         {{0, 0, 0x202024},
          {55, 0, 0x222327},
          {100, 10, 0x403f4a},
          {10, 100, 0x18181c},
          {90, 95, 0x2b2b33}},
         Motif::Facets,
         {0x7f7d97, 0xa3aabe, 0x666072}},
        {"スレート",
         "Slate",
         true,
         {{0, 0, 0x353d43},
          {55, 0, 0x384045},
          {100, 10, 0x515b60},
          {10, 100, 0x2d343a},
          {90, 95, 0x3e474d}},
         Motif::Panes,
         {0x8da9ba, 0xa9c3ca}},
        {"黒檀",
         "Ebony",
         true,
         {{0, 0, 0x292421},
          {55, 0, 0x2c2724},
          {100, 10, 0x493e38},
          {10, 100, 0x211c19},
          {90, 95, 0x352d28}},
         Motif::Strings,
         {0xc8ab90, 0xdbbea3}},
        {"真夜中",
         "Midnight",
         true,
         {{0, 0, 0x1a2234},
          {55, 0, 0x1d2537},
          {100, 10, 0x324259},
          {10, 100, 0x131b2b},
          {90, 95, 0x212d43}},
         Motif::Mosaic,
         {0x708dbd, 0x8fb0c8, 0x7c7ca3}},
        {"群青",
         "Ultramarine",
         true,
         {{0, 0, 0x263255},
          {55, 0, 0x283558},
          {100, 10, 0x384b6e},
          {10, 100, 0x1e2a4c},
          {90, 95, 0x2a3a5f}},
         Motif::Threads,
         {0x92aade, 0xa4cbdf}},
        {"藍染",
         "Indigo dye",
         true,
         {{0, 0, 0x2b2e4d},
          {55, 0, 0x2e3150},
          {100, 10, 0x39465f},
          {10, 100, 0x232644},
          {90, 95, 0x2d3653}},
         Motif::Waves,
         {0x9aaccb}},
        {"苔石",
         "Mossy stone",
         true,
         {{0, 0, 0x34392f},
          {55, 0, 0x363b32},
          {100, 10, 0x4d5444},
          {10, 100, 0x2b3027},
          {90, 95, 0x3c4234}},
         Motif::Rings,
         {0xaab795}},
        {"胡桃",
         "Walnut",
         true,
         {{0, 0, 0x3e3128},
          {55, 0, 0x41342b},
          {100, 10, 0x5b4b3d},
          {10, 100, 0x362920},
          {90, 95, 0x49392d}},
         Motif::Books,
         {0xa47c66, 0xb19b7c, 0x906a63, 0x8f967b, 0xb78e77}},
        {"煤桃",
         "Dusky pink",
         true,
         {{0, 0, 0x4d3c3f},
          {55, 0, 0x503f42},
          {100, 10, 0x6a5252},
          {10, 100, 0x443337},
          {90, 95, 0x584244}},
         Motif::Arcs,
         {0xdcb1b6}},
        {"黒絹",
         "Black silk",
         true,
         {{0, 0, 0x292a2d},
          {55, 0, 0x2c2d30},
          {100, 10, 0x3a3b3f},
          {10, 100, 0x212225},
          {90, 95, 0x2d2e32}},
         Motif::Line,
         {0xd8d0c3}},
        {"紫紺",
         "Deep violet",
         true,
         {{0, 0, 0x25243d},
          {55, 0, 0x282740},
          {100, 10, 0x473e58},
          {10, 100, 0x1e1c34},
          {90, 95, 0x322c47}},
         Motif::Bars,
         {0xc4b4e5, 0x7c81b6}},
        {"夜の海",
         "Sea at night",
         true,
         {{0, 0, 0x152a36},
          {55, 0, 0x182d39},
          {100, 10, 0x2a4f58},
          {10, 100, 0x0d222e},
          {90, 95, 0x193844}},
         Motif::Moonpath,
         {0xf5ebce, 0x3a6b7d}},
        {"冬の夜",
         "Winter night",
         true,
         {{0, 0, 0x26303a},
          {55, 0, 0x29333c},
          {100, 10, 0x47575d},
          {10, 100, 0x1e2831},
          {90, 95, 0x313f47}},
         Motif::Snow,
         {0xecf3f8}},
        {"雨の街",
         "Town in the rain",
         true,
         {{0, 0, 0x2f383d},
          {55, 0, 0x323b40},
          {100, 10, 0x5b4a3d},
          {10, 100, 0x273035},
          {90, 95, 0x314049}},
         Motif::Lights,
         {0xdfb585, 0xce9d95, 0x91b8cb, 0xf3c898}},
        {"夜のプール",
         "Pool at night",
         true,
         {{0, 0, 0x19333b},
          {55, 0, 0x1c363e},
          {100, 10, 0x3d6062},
          {10, 100, 0x112b33},
          {90, 95, 0x24454b}},
         Motif::Bubbles,
         {0x71aab0, 0x88cdc8, 0xaad1e5}},
        {"深い森",
         "Deep forest",
         true,
         {{0, 0, 0x1e2e25},
          {55, 0, 0x203128},
          {100, 10, 0x384c3c},
          {10, 100, 0x16261d},
          {90, 95, 0x25392c}},
         Motif::Woods,
         {0x8da59b}},
        {"蛍火",
         "Glow of a firefly",
         true,
         {{0, 0, 0x1c2823},
          {55, 0, 0x1f2b25},
          {100, 10, 0x45492f},
          {10, 100, 0x14201b},
          {90, 95, 0x283525}},
         Motif::Fireflies,
         {0x536a57, 0xd5e182}},
        {"夜桜",
         "Cherries at night",
         true,
         {{0, 0, 0x2c2735},
          {55, 0, 0x2f2a38},
          {100, 10, 0x664e59},
          {10, 100, 0x241f2c},
          {90, 95, 0x443645}},
         Motif::Petals,
         {0xf9c8d9, 0xd9afca}},
        {"銀河",
         "Galaxy",
         true,
         {{0, 0, 0x1d1f2f},
          {55, 0, 0x202231},
          {100, 10, 0x544158},
          {10, 100, 0x161726},
          {90, 95, 0x332b41}},
         Motif::Comet,
         {0xddd9fe, 0xa383bc}},
        {"黄昏",
         "Twilight",
         true,
         {{0, 0, 0x302f43},
          {55, 0, 0x323246},
          {100, 10, 0x705048},
          {10, 100, 0x27273a},
          {90, 95, 0x3e3d56}},
         Motif::Horizon,
         {0xf9a782, 0x454462}},
        {"夜明け前",
         "Before dawn",
         true,
         {{0, 0, 0x1e2839},
          {55, 0, 0x212a3c},
          {100, 10, 0x695042},
          {10, 100, 0x162030},
          {90, 95, 0x2f3a4f}},
         Motif::Steps,
         {0xe0b491, 0x556380}},
        {"北の空",
         "Northern sky",
         true,
         {{0, 0, 0x172732},
          {55, 0, 0x1a2a35},
          {100, 10, 0x365a4a},
          {10, 100, 0x101f2a},
          {90, 95, 0x173d40}},
         Motif::Veil,
         {0x82d9b4, 0x4fa1a5}},
        {"藤の夜",
         "Wisteria at night",
         true,
         {{0, 0, 0x3b3647},
          {55, 0, 0x3e394a},
          {100, 10, 0x58566c},
          {10, 100, 0x332d3e},
          {90, 95, 0x464156}},
         Motif::Lavender,
         {0xbface4, 0x768d7a}},
        {"銀幕",
         "Silver screen",
         true,
         {{0, 0, 0x2e2c2c},
          {55, 0, 0x312f2f},
          {100, 10, 0x5b5859},
          {10, 100, 0x262424},
          {90, 95, 0x403d3e}},
         Motif::Projector,
         {0xe7e4dd}},
        {"洋灯",
         "Oil lamp",
         true,
         {{0, 0, 0x302823},
          {55, 0, 0x332b25},
          {100, 10, 0x65533a},
          {10, 100, 0x28211b},
          {90, 95, 0x473829}},
         Motif::Lamp,
         {0xf4c98e, 0x9b785c, 0xfddfb7}},
        {"止まり木",
         "Late at the bar",
         true,
         {{0, 0, 0x2f2121},
          {55, 0, 0x322423},
          {100, 10, 0x5c4231},
          {10, 100, 0x271919},
          {90, 95, 0x432c25}},
         Motif::Record,
         {0x372a28, 0xa57260, 0xd3b99b}},
        {"葡萄酒",
         "Wine",
         true,
         {{0, 0, 0x452429},
          {55, 0, 0x48272c},
          {100, 10, 0x603a3b},
          {10, 100, 0x3b1c21},
          {90, 95, 0x4f2a2d}},
         Motif::Swirl,
         {0xd68d98, 0xa7758c}},
        {"天鵞絨",
         "Velvet",
         true,
         {{0, 0, 0x3f2230},
          {55, 0, 0x422433},
          {100, 10, 0x593842},
          {10, 100, 0x361a28},
          {90, 95, 0x482837}},
         Motif::Curtain,
         {0xe8acab}},
        {"舞台照明",
         "Stage lights",
         true,
         {{0, 0, 0x401f1f},
          {55, 0, 0x432221},
          {100, 10, 0x603b35},
          {10, 100, 0x371717},
          {90, 95, 0x4c2825}},
         Motif::Spots,
         {0xf2daba, 0x442321}},
        {"夜の薔薇",
         "Rose at night",
         true,
         {{0, 0, 0x392632},
          {55, 0, 0x3b2835},
          {100, 10, 0x67474d},
          {10, 100, 0x301e2a},
          {90, 95, 0x493141}},
         Motif::Ribbon,
         {0xe3a2b5, 0xb88fb3}},
        {"珈琲",
         "Coffee",
         true,
         {{0, 0, 0x382c26},
          {55, 0, 0x3b2f29},
          {100, 10, 0x53463a},
          {10, 100, 0x2f241e},
          {90, 95, 0x42342b}},
         Motif::Steam,
         {0xa79d91}},
        {"琥珀の月",
         "Amber moon",
         true,
         {{0, 0, 0x372a1d},
          {55, 0, 0x3a2c1f},
          {100, 10, 0x624d2e},
          {10, 100, 0x2f2115},
          {90, 95, 0x49361f}},
         Motif::Disc,
         {0xdca55e}},
        {"残り灯",
         "Last lights",
         true,
         {{0, 0, 0x242431},
          {55, 0, 0x262634},
          {100, 10, 0x5c4253},
          {10, 100, 0x1c1c29},
          {90, 95, 0x3a2e42}},
         Motif::Lanterns,
         {0xf6b575, 0xda8f74}},
        {"煉瓦",
         "Brick",
         true,
         {{0, 0, 0x492f29},
          {55, 0, 0x4c322b},
          {100, 10, 0x614338},
          {10, 100, 0x402720},
          {90, 95, 0x51342b}},
         Motif::Guitar,
         {0xbc8369, 0xc4a582}},
        {"柘榴",
         "Pomegranate",
         true,
         {{0, 0, 0x3b1e20},
          {55, 0, 0x3e2123},
          {100, 10, 0x643b43},
          {10, 100, 0x321619},
          {90, 95, 0x4c272c}},
         Motif::Shell,
         {0xd5848a, 0xb36f84}},
        {"青い炎",
         "Blue flame",
         true,
         {{0, 0, 0x1d2534},
          {55, 0, 0x202837},
          {100, 10, 0x2f5368},
          {10, 100, 0x161d2c},
          {90, 95, 0x22374b}},
         Motif::Eclipse,
         {0x76bbe2, 0x131b29}},
        {"孔雀",
         "Peacock",
         true,
         {{0, 0, 0x153838},
          {55, 0, 0x183b3b},
          {100, 10, 0x2b4f5a},
          {10, 100, 0x0c2f2f},
          {90, 95, 0x183f45}},
         Motif::Panes,
         {0x63b5b4, 0x6aa1bb}},
        {"松葉",
         "Pine needles",
         true,
         {{0, 0, 0x243026},
          {55, 0, 0x263329},
          {100, 10, 0x354841},
          {10, 100, 0x1c281e},
          {90, 95, 0x27382f}},
         Motif::Bamboo,
         {0x638b71, 0x85a27f}},
        {"翡翠",
         "Jade",
         true,
         {{0, 0, 0x172d27},
          {55, 0, 0x1a2f29},
          {100, 10, 0x355347},
          {10, 100, 0x0f241f},
          {90, 95, 0x203b32}},
         Motif::Facets,
         {0x71ad98, 0xa5c8b0, 0x4f867f}},
        {"橄欖",
         "Olive grove",
         true,
         {{0, 0, 0x3a3b2a},
          {55, 0, 0x3d3e2d},
          {100, 10, 0x56513d},
          {10, 100, 0x313222},
          {90, 95, 0x44412e}},
         Motif::Leaves,
         {0x0a0a03}},
        {"菫",
         "Violets",
         true,
         {{0, 0, 0x362f4b},
          {55, 0, 0x39324e},
          {100, 10, 0x544764},
          {10, 100, 0x2e2642},
          {90, 95, 0x413654}},
         Motif::Hydrangea,
         {0xa293d1, 0xa4aede, 0xa583b4}},
        {"夢の入口",
         "Edge of a dream",
         true,
         {{0, 0, 0x343145},
          {55, 0, 0x363448},
          {100, 10, 0x425a6b},
          {10, 100, 0x2b293c},
          {90, 95, 0x364056}},
         Motif::Clouds,
         {0x7a7d9e}},
        {"嵐の前",
         "Before the storm",
         true,
         {{0, 0, 0x313740},
          {55, 0, 0x333a43},
          {100, 10, 0x545549},
          {10, 100, 0x282f37},
          {90, 95, 0x3a414b}},
         Motif::Bars,
         {0xbec0aa, 0x738292}},
        {"紺の絹",
         "Navy silk",
         true,
         {{0, 0, 0x242f43},
          {55, 0, 0x273246},
          {100, 10, 0x324256},
          {10, 100, 0x1c273b},
          {90, 95, 0x263449}},
         Motif::Rays,
         {0x6c829e}},
        {"緑の絹",
         "Green silk",
         true,
         {{0, 0, 0x20342b},
          {55, 0, 0x23372e},
          {100, 10, 0x30463e},
          {10, 100, 0x182c23},
          {90, 95, 0x233930}},
         Motif::Clock,
         {0x445f50, 0xe2d8b3}},
        // Those that flow: almost grey, with one colour on one note
        {"小川",
         "Brook",
         false,
         {{0, 0, 0xf4f8fa},
          {55, 0, 0xf1f6f8},
          {100, 10, 0xe4edf1},
          {10, 100, 0xf6f8f8},
          {90, 95, 0xe6edf0}},
         Motif::Level,
         {0x71838c, 0x3f8790}},
        {"花筏",
         "Petals on water",
         false,
         {{0, 0, 0xfaf7f8},
          {55, 0, 0xf8f4f6},
          {100, 10, 0xeee6ea},
          {10, 100, 0xfaf7f5},
          {90, 95, 0xf0e9ec}},
         Motif::Curve,
         {0x9b858d, 0xb0697b}},
        {"白い道",
         "White path",
         false,
         {{0, 0, 0xfcfcfd},
          {55, 0, 0xf8f9fa},
          {100, 10, 0xeff0f3},
          {10, 100, 0xfafafa},
          {90, 95, 0xf1f2f4}},
         Motif::Stream,
         {0x868b96, 0x5a6da6}},
        {"朝の道",
         "Morning path",
         false,
         {{0, 0, 0xfaf8f4},
          {55, 0, 0xf8f5ef},
          {100, 10, 0xeee9df},
          {10, 100, 0xf9f8f5},
          {90, 95, 0xf0ece4}},
         Motif::Stream,
         {0x948b7c, 0x4f7a9e}},
        {"流星",
         "Shooting star",
         true,
         {{0, 0, 0x151b28},
          {55, 0, 0x182030},
          {100, 10, 0x222c40},
          {10, 100, 0x10151f},
          {90, 95, 0x1c2535}},
         Motif::Level,
         {0x8d98ad, 0xbcd6ea}},
        {"夜行列車",
         "Night train",
         true,
         {{0, 0, 0x17181b},
          {55, 0, 0x1b1c1f},
          {100, 10, 0x28292d},
          {10, 100, 0x121315},
          {90, 95, 0x1f2023}},
         Motif::Stream,
         {0x9a9ca3, 0xe6d9ab}},
        {"灯籠流し",
         "Lanterns on the river",
         true,
         {{0, 0, 0x1b1816},
          {55, 0, 0x1f1b19},
          {100, 10, 0x2c2623},
          {10, 100, 0x151311},
          {90, 95, 0x231f1c}},
         Motif::Curve,
         {0xa39992, 0xe8c3a0}},
        {"光の帯",
         "Ribbon of light",
         true,
         {{0, 0, 0x141c1d},
          {55, 0, 0x172122},
          {100, 10, 0x203031},
          {10, 100, 0x0f1617},
          {90, 95, 0x1b2829}},
         Motif::Stream,
         {0x8ea09f, 0xb4dcc4}},
    };
    // The same pictures with a second colour from the other side of the wheel in the light of
    // their upper right corner.
    struct Duo {
        int first;
        const char *japanese, *inEnglish;
        double hue;
    };
    static constexpr std::array duos{
        Duo{64, "白藍と杏", "Pale indigo and apricot", 62},
        Duo{65, "桜貝と海", "Pink shell and sea", 225},
        Duo{52, "藤と月", "Lilac and moon", 95},
        Duo{55, "薄荷と桃", "Mint and peach", 10},
        Duo{60, "雨と紫陽花", "Rain and hydrangea", 320},
        Duo{58, "霧と朝日", "Mist and first light", 70},
        Duo{109, "霧雨と若葉", "Drizzle and young leaves", 140},
        Duo{110, "五線紙と花", "Music paper and blossom", 20},
        Duo{117, "氷河と菫", "Glacier and violet", 310},
        Duo{116, "泉と光", "Spring water and light", 85},
        Duo{126, "珊瑚と空", "Coral and sky", 240},
        Duo{120, "抹茶と小豆", "Matcha and red beans", 25},
        Duo{107, "階段と灯り", "Stairs and a lamp", 80},
        Duo{108, "折り紙の緑", "Green origami", 150},
        Duo{104, "製図と朱", "Drafting and vermilion", 40},
        Duo{130, "スレートと夕日", "Slate and sunset", 50},
        Duo{138, "黒絹と金", "Black silk and gold", 82},
        Duo{135, "苔石と日差し", "Mossy stone and sunlight", 95},
        Duo{166, "松葉と朝日", "Pine needles and sunrise", 70},
        Duo{142, "雨の街と青", "Rainy town and blue", 250},
    };
    // Pictures from above in the hues of a split-complementary scheme
    struct Tuned {
        int first;
        const char *japanese, *inEnglish;
        std::array<QRgb, 5> points;
        QList<QRgb> paints;
    };
    static const QList<Tuned> tuned{
        {52, "藤と金", "Lilac and gold", {0xf6f6fd, 0xf9f9fe, 0xf1ecd1, 0xf2f2fc, 0xe5e5f9}, {0x9a97ce}},
        {59,
         "空色の波打ち際",
         "Sky blue water's edge",
         {0xe2f1fa, 0xecf5fc, 0xd7ebf8, 0xf9f0e6, 0xf6ebdf},
         {0xffffff, 0xb4d5e9}},
        {62,
         "三色の淡彩",
         "Pale wash of three",
         {0xfafcfd, 0xfcfdfe, 0xf8fbfc, 0xf8fafc, 0xf5f9fb},
         {0xcbe4f4, 0xdbd7f0, 0xf1e1c6, 0xcae2f1}},
        {89,
         "月夜の切り絵",
         "Cut paper by moonlight",
         {0xe8f2f8, 0xf2f8fc, 0xdeeef8, 0xf8f3eb, 0xf3e8d7},
         {0xcee3f1, 0xbad6e7, 0xfee6aa, 0xeacba6}},
        {116,
         "泉と金",
         "Spring water and gold",
         {0xeef8fc, 0xeff8fc, 0xfce5d2, 0xecf6fa, 0xdff2f9},
         {0x8bbaca}},
        {148,
         "黄金の黄昏",
         "Golden twilight",
         {0x2d2f41, 0x303246, 0x6b5335, 0x25273a, 0x3d3d55},
         {0xf0be72, 0x434664}},
        {161,
         "藍と灯り",
         "Indigo and lanterns",
         {0x212434, 0x232637, 0x42425d, 0x1a1d2c, 0x313248},
         {0xefb970, 0xd89c67}},
    };
    static const QList<Mesh> all = [] {
        auto both = first;
        for (const auto &duo : duos) {
            auto mesh = first[duo.first];
            mesh.japanese = duo.japanese;
            mesh.inEnglish = duo.inEnglish;
            mesh.points[2].colour =
                colourOf(mesh.dark ? Tint{.43, .055, duo.hue} : Tint{.93, .04, duo.hue}).rgb();
            both.append(mesh);
        }
        for (const auto &picture : tuned) {
            auto mesh = first[picture.first];
            mesh.japanese = picture.japanese;
            mesh.inEnglish = picture.inEnglish;
            for (size_t i = 0; i < picture.points.size(); ++i)
                mesh.points[qsizetype(i)].colour = picture.points[i];
            mesh.paints = picture.paints;
            both.append(mesh);
        }
        return both;
    }();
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
    // The numbers come one after the other, the rows do not have to.
    QRandomGenerator noise(1);
    QVector<double> grains(qsizetype(size.width()) * size.height());
    for (auto &grain : grains)
        grain = noise.generateDouble();
    // The weight of a colour is a product of what the column and what the row makes of it.
    const auto weights = [&](int count, auto place, auto at) {
        QVector<double> all(count * colours.size());
        for (int i = 0; i < count; ++i)
            for (int k = 0; k < colours.size(); ++k) {
                const double away = place(i) - at(colours[k]);
                all[i * colours.size() + k] = std::exp(-away * away / .30);
            }
        return all;
    };
    const auto across = weights(
        size.width(), [&](int x) { return (x + .5) / size.width() * 16 / 9; },
        [](const Colour &c) { return c.x; });
    const auto down = weights(
        size.height(), [&](int y) { return (y + .5) / size.height(); },
        [](const Colour &c) { return c.y; });
    // The curve back to colour numbers rises. Where both ends of a step lead to the same number,
    // everything between them does, and only the rest needs the curve itself.
    constexpr int steps = 4096;
    const auto curve = [](double light) { return std::pow(light, 1 / 2.2) * 255; };
    static const auto known = [&curve] {
        std::array<double, steps + 1> all;
        for (int i = 0; i <= steps; ++i)
            all[size_t(i)] = curve(double(i) / steps);
        return all;
    }();
    const auto numberOf = [&](double light, double grain) {
        const auto step = size_t(qBound(0., light, 1.) * steps);
        const int number = int(known[step] - 1e-9 + grain);
        return number == int(known[qMin(step + 1, size_t(steps))] + 1e-9 + grain)
                   ? number
                   : int(curve(light) + grain);
    };
    const Rows lines(image);
    const auto line = [&](int y) {
        const auto row = lines[y];
        const auto rowWeights = down.constData() + y * colours.size();
        for (int x = 0; x < size.width(); ++x) {
            const auto columnWeights = across.constData() + x * colours.size();
            double sum[3]{}, total = 0;
            for (int i = 0; i < colours.size(); ++i) {
                const double weight = columnWeights[i] * rowWeights[i];
                total += weight;
                for (int k = 0; k < 3; ++k)
                    sum[k] += weight * colours.at(i).part[k];
            }
            // A trace of noise hides the steps between neighbouring colours.
            const double grain = grains.at(qsizetype(y) * size.width() + x);
            int out[3];
            for (int k = 0; k < 3; ++k)
                out[k] = qBound(0, numberOf(sum[k] / total, grain), 255);
            row[x] = qRgb(out[0], out[1], out[2]);
        }
    };
    inParts(0, size.height(), [&](int from, int to) {
        for (int y = from; y < to; ++y)
            line(y);
    });
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / W, size.height() / H);
    paintMotif(painter, *this);
    painter.end();
    return image;
}
