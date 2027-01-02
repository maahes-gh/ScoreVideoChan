// What makes a flat shape look like a thing, and where it is from:
//
// Gloss: bright lines with sharp edges that lie where the shading is bright, and dark ones
// beside them (Kim, Marlow and Anderson 2011 and 2012; Marlow, Kim and Anderson 2012). When
// the thing moves, what it reflects stays where it is.
// Glass: sharp lights on a faint shading that is brighter on the side away from the light
// (Motoyoshi 2010), and a background that is bent at the edges.
// Light: a white centre whose surroundings get darker little by little (Keil 2007 and the
// glare effect). It is blurred in a small picture, with a narrow peak on a broad base (James
// and O'Rorke, GPU Gems 21).
// Textures: noise whose places are moved by more noise (Quilez, "domain warping"). Two
// layers of it run at different speeds, so that nothing seems to repeat.
// Water colour: pigment takes light away, most of it at the edge where the water dried and
// in the hollows of the paper.
#include "bars.h"
#include <cmath>
#include <numbers>

const QList<Finish> &finishes() {
    static const QList<Finish> all{
        {"自動 (種類と背景に合わせる)", "Automatic (from the kind and the background)", "", ""},
        {"サテン", "Satin", "なめらかな面に、細いつやが走ります。",
         "A smooth surface with a thin line of gloss."},
        {"光", "Light", "中で光が流れ、芯が白く輝きます。",
         "Light flows inside, around a core that is almost white.", false},
        {"ガラス", "Glass", "背景が透けて、縁で曲がって見えます。",
         "The background shows through and is bent at the edges."},
        {"金属", "Metal", "細かい磨き跡があり、映り込みが動きます。",
         "Finely brushed, with reflections that glide along."},
        {"水彩", "Water colour", "紙に染みた絵の具のような、にじみとむらがあります。",
         "Like paint on paper, darker at its edges and a little uneven.", false}};
    return all;
}

namespace {
float clamped(float value) { return qBound(0.f, value, 1.f); }
float smooth(float from, float to, float value) {
    const float part = clamped((value - from) / (to - from));
    return part * part * (3 - 2 * part);
}
float bump(float value, float middle, float width) {
    const float far = (value - middle) / width;
    return far * far > 9 ? 0 : std::exp(-far * far);
}

// Noise that can be laid side by side without a seam, from 0 to 1
struct Tile {
    static constexpr int across = 256, along = 512;
    QVector<float> values = QVector<float>(across * along);
    float at(float x, float y) const {
        const float left = std::floor(x), upper = std::floor(y), dx = x - left, dy = y - upper;
        const int column = int(left) & (across - 1), row = int(upper) & (along - 1);
        const int right = (column + 1) & (across - 1), lower = (row + 1) & (along - 1);
        const float *const all = values.constData();
        const float *const a = all + row * across, *const b = all + lower * across;
        const float above = a[column] + (a[right] - a[column]) * dx;
        return above + (b[column] + (b[right] - b[column]) * dx - above) * dy;
    }
};
// Between random slopes at the corners of a net with some cells, from about -.7 to .7
float netted(float x, float y, int columns, int rows, quint32 seed) {
    const float left = std::floor(x), upper = std::floor(y), dx = x - left, dy = y - upper;
    const auto slope = [&](int column, int row, float across, float down) {
        quint32 n = quint32((column % columns + columns) % columns) * 0x9e3779b1u ^
                    quint32((row % rows + rows) % rows) * 0x85ebca77u ^ seed * 0xc2b2ae3du;
        n = (n ^ n >> 15) * 0x2c1b3c6du;
        n = (n ^ n >> 12) * 0x297a2d39u;
        const float angle = float(n ^ n >> 15) * float(2 * std::numbers::pi / 4294967296.);
        return std::cos(angle) * across + std::sin(angle) * down;
    };
    const auto ease = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    const int i = int(left), k = int(upper);
    const float a = std::lerp(slope(i, k, dx, dy), slope(i + 1, k, dx - 1, dy), ease(dx));
    const float b = std::lerp(slope(i, k + 1, dx, dy - 1), slope(i + 1, k + 1, dx - 1, dy - 1), ease(dx));
    return std::lerp(a, b, ease(dy));
}
// Several nets, each twice as fine and half as strong as the one before. Every net has a seed
// of its own, or their corners would lie on each other.
float layered(float x, float y, int columns, int rows, int count, quint32 seed) {
    float sum = 0, strength = 1;
    for (int i = 0; i < count; ++i, strength /= 2, columns *= 2, rows *= 2)
        sum += strength * netted(x * columns, y * rows, columns, rows, seed + quint32(i));
    return sum;
}
template <class F> Tile tileOf(F value) {
    Tile tile;
    auto *const all = tile.values.data();
    inParts(0, Tile::along, [&](int first, int last) {
        for (int y = first; y < last; ++y)
            for (int x = 0; x < Tile::across; ++x)
                all[y * Tile::across + x] =
                    clamped(.5f + value(float(x) / Tile::across, float(y) / Tile::along));
    });
    return tile;
}
const Tile &flowing() {
    static const auto tile = tileOf([](float x, float y) {
        const float aside = layered(x, y, 4, 8, 3, 11), down = layered(x, y, 4, 8, 3, 23);
        return .85f * layered(x + .16f * aside, y + .12f * down, 6, 12, 4, 37);
    });
    return tile;
}
const Tile &brushed() { // long and thin
    static const auto tile = tileOf([](float x, float y) {
        return .55f * netted(x * 64, y * 3, 64, 3, 5) + .55f * netted(x * 128, y * 7, 128, 7, 6) +
               .3f * netted(x * 32, y * 2, 32, 2, 7);
    });
    return tile;
}
const Tile &paper() {
    static const auto tile = tileOf([](float x, float y) { return .9f * layered(x, y, 48, 96, 3, 71); });
    return tile;
}

// What is left dark by some light: 1 - exp(-light)
struct Exposure {
    static constexpr int steps = 1024;
    static constexpr float most = 7;
    std::array<float, steps + 2> values;
    Exposure() {
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = 1 - std::exp(-float(i) * most / steps);
    }
    float operator()(float light) const {
        const float place = qBound(0.f, light, most) * (steps / most);
        const int i = int(place);
        return values[size_t(i)] + (values[size_t(i) + 1] - values[size_t(i)]) * (place - float(i));
    }
};
const Exposure exposed;

// In place of 0, from which a blur would make numbers so small that processors are slow with them
constexpr float nearlyNothing = 1e-12f;

int whole(float value) { return qBound(0, int(value + .5f), 255); }

// A blur whose width costs nothing: each pixel keeps a part of the one before, in both
// directions and twice, which makes its shape round. What lies at an edge goes on behind it.
void blur(QVector<float> &picture, int wide, int high, double width) {
    if (width < .2)
        return;
    // Each of the four runs spreads by keep / (1 - keep)^2
    const double spread = width * width / 4, root = std::sqrt(4 * spread + 1);
    const float keep = float((2 * spread + 1 - root) / (2 * spread)), take = 1 - keep;
    float *const all = picture.data();
    const int step = wide * 3;
    inParts(0, high, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            float *const row = all + y * step;
            for (int turn = 0; turn < 2; ++turn) {
                for (int i = 3; i < step; ++i)
                    row[i] = row[i] * take + row[i - 3] * keep;
                for (int i = step - 4; i >= 0; --i)
                    row[i] = row[i] * take + row[i + 3] * keep;
            }
        }
    });
    inParts(0, step, [&](int first, int last) {
        for (int turn = 0; turn < 2; ++turn) {
            for (int y = 1; y < high; ++y) {
                float *const row = all + y * step, *const before = row - step;
                for (int i = first; i < last; ++i)
                    row[i] = row[i] * take + before[i] * keep;
            }
            for (int y = high - 2; y >= 0; --y) {
                float *const row = all + y * step, *const after = row + step;
                for (int i = first; i < last; ++i)
                    row[i] = row[i] * take + after[i] * keep;
            }
        }
    });
}
// Takes every pixel between two rows a part of the way to black or to white, as far as a blurred
// picture with fewer pixels says. Most of a frame has no light at all, and where there is less
// than a shade, nothing is done.
void spread(const QVector<float> &picture, int wide, int high, int coarse, QImage &image, int upper,
            int lower, int goal) {
    constexpr int whole = 1 << 16, least = whole / 600;
    const float *const all = picture.constData();
    const Rows rows(image);
    const int width = image.width(), half = coarse / 2;
    inParts(upper, lower, [&](int first, int last) {
        QVarLengthArray<int, 1536> line(wide * 3);
        for (int y = first; y < last; ++y) {
            const float place = (float(y - upper) + .5f) / float(coarse) - .5f;
            const int row = qBound(0, int(std::floor(place)), high - 1), next = qMin(row + 1, high - 1);
            const float down = clamped(place - float(row));
            const float *const a = all + row * wide * 3, *const b = all + next * wide * 3;
            int *const now = line.data();
            for (int i = 0; i < wide * 3; ++i)
                now[i] = int((a[i] + (b[i] - a[i]) * down) * float(whole));
            QRgb *const pixels = rows[y];
            // From the middle of each small pixel to that of the next one
            for (int column = -1; column < wide; ++column) {
                const int *const left = now + qMax(0, column) * 3;
                const int *const right = now + qMin(wide - 1, column + 1) * 3;
                if (qMax(qMax(left[0], left[1]), left[2]) < least &&
                    qMax(qMax(right[0], right[1]), right[2]) < least)
                    continue;
                const int from = column * coarse + half, end = qMin(width, from + coarse);
                std::array<int, 3> part, step;
                for (size_t i = 0; i < 3; ++i) {
                    step[i] = (right[i] - left[i]) / coarse;
                    part[i] = left[i] + ((coarse % 2) ? 0 : step[i] / 2) + step[i] * qMax(0, -from);
                }
                for (int x = qMax(0, from); x < end; ++x) {
                    const auto old = pixels[x];
                    // A pattern that is finer than a shade hides the steps between two of them.
                    const int even = (((x * 5 + y * 3) & 7) * 2 + ((x ^ y) & 1)) * (whole / 16);
                    const auto mix = [&](int value, int share) {
                        return qBound(0, value + (((goal - value) * share + even) >> 16), 255);
                    };
                    pixels[x] = qRgb(mix(qRed(old), part[0]), mix(qGreen(old), part[1]),
                                     mix(qBlue(old), part[2]));
                    for (size_t i = 0; i < 3; ++i)
                        part[i] += step[i];
                }
            }
        }
    });
}
} // namespace

// One place of a bar: how much of the pixel it covers, and where its surface looks
struct BarPainter::Spot {
    float cover, edge; // 1 at the edge, 0 where it is level
    float right, down; // the slope, which is as steep as it is close to the edge
};
struct BarPainter::Canvas {
    Rows rows;
    const QImage *behind; // what was there before, only for glass
    int width, upper, lower;
    float *source; // what shines
    int wide, coarse;
    double seconds;
};

BarPainter::BarPainter(const Look &l, const Tone &t, double u)
    : look(l), tone(t), unit(u), coarse(qMax(1, qRound(5 * u))) {}

void BarPainter::mixColours(const QList<Tint> &ofHands, const QList<double> &darker) {
    struct Step {
        double at, light, chroma;
    };
    // From the shadow to the gloss. Without much colour in the middle, gold would be mustard.
    static constexpr std::array dark{Step{0, .3, .045},  Step{.25, .52, .085}, Step{.5, .73, .108},
                                     Step{.7, .835, .1}, Step{.88, .93, .062}, Step{1, .985, .02}};
    static constexpr std::array pale{Step{0, .56, .085},   Step{.25, .67, .105}, Step{.5, .78, .1},
                                     Step{.7, .855, .078}, Step{.88, .94, .04},  Step{1, .985, .012}};
    const auto &steps = tone.dark ? dark : pale;
    const auto parts = [](const QColor &colour) {
        return Colour{{colour.redF(), colour.greenF(), colour.blueF()}};
    };
    paints.clear();
    for (qsizetype i = 0; i < ofHands.size(); ++i) {
        const auto &tint = ofHands[i];
        const double much = qMin(1.15, tint.chroma * 10);
        // Shadows lean away from yellow and lights towards it, as they do in paintings.
        const double lean = 7 * std::sin((100 - tint.hue) * std::numbers::pi / 180);
        const auto mixed = [&](double at) {
            size_t k = 1;
            while (k + 1 < steps.size() && steps[k].at < at)
                ++k;
            const auto &a = steps[k - 1], &b = steps[k];
            const double part = qBound(0., (at - a.at) / (b.at - a.at), 1.);
            return colourOf({std::lerp(a.light, b.light, part) - darker[i] * 4 * at * (1 - at),
                             std::lerp(a.chroma, b.chroma, part) * much,
                             std::fmod(tint.hue + lean * (1.6 * at - 1) + 720, 360)});
        };
        Paint paint{};
        for (int k = 0; k <= shades; ++k) {
            paint.white[size_t(k)] = parts(mixed(double(k) / shades));
            paint.black[size_t(k)] = parts(mixed(.88 * std::pow(double(k) / shades, 1.12)));
        }
        // Strong light of this colour becomes white through yellow, so it begins a little redder.
        paint.light =
            parts(colourOf({.78 - darker[i], .095 * much, std::fmod(tint.hue - 2 * lean + 720, 360)}));
        const auto deep = parts(mixed(.5));
        for (int k = 0; k < 3; ++k)
            paint.swallowed.part[k] = -std::log(qMax(.02f, deep.part[k]));
        paint.sent = tone.dark ? paint.light : paint.swallowed;
        paints.append(paint);
    }
}

template <Finish::Kind made>
void BarPainter::surface(const Bar &bar, const Canvas &to, int first, int last) const {
    const auto u = float(unit);
    const auto left = float(bar.box.left()) * u, right = float(bar.box.right()) * u;
    const auto top = float(bar.box.top()) * u, bottom = float(bar.box.bottom()) * u;
    first = qMax(first, int(std::floor(top)) - 1);
    last = qMin(last, int(std::ceil(bottom)) + 1);
    const int from = qMax(0, int(std::floor(left)) - 1);
    const int end = qMin(to.width, int(std::ceil(right)) + 1);
    if (first >= last || from >= end)
        return;
    const float halfWide = (right - left) / 2, halfHigh = (bottom - top) / 2;
    const float middle = (left + right) / 2, centre = (top + bottom) / 2;
    const float less = qMin(halfWide, halfHigh), round = float(look.corners) * less;
    constexpr bool tube = made == Finish::Light || made == Finish::Metal;
    const float bevel = qMax(.75f, tube ? less : qMin(less, (made == Finish::Glass ? 9 : 7) * u));
    const auto &paint = paints[bar.hand];
    const auto &ramp = bar.black ? paint.black : paint.white;
    const auto colour = [&ramp](float shade) -> const Colour & {
        return ramp[size_t(clamped(shade) * shades + .5f)];
    };
    const auto &pure = ramp[shades];
    const auto clear = float(bar.clear), loud = float(bar.loud), held = float(bar.held);
    const auto since = float(bar.since), eaten = float(bar.eaten);
    const float flash = since < 0 ? 0 : std::exp(-since / .3f);
    // The fine parts of a texture are left out where a pixel is larger than they are.
    const float fine = clamped(u * 1.6f - .25f);
    const float aside = float(bar.seed * 37 % 251), along = float(bar.seed * 101 % 509);
    const auto time = float(to.seconds), pattern = float(look.pattern), glossy = float(look.gloss);
    const auto &flow = flowing(), &lines = brushed(), &fibres = paper();

    const auto spotAt = [&](float x, float y) {
        const float across = x - middle, down = y - centre;
        const float dx = qAbs(across) - (halfWide - round), dy = qAbs(down) - (halfHigh - round);
        const float distance = (dx > 0 && dy > 0 ? std::sqrt(dx * dx + dy * dy) : qMax(dx, dy)) - round;
        // Both slopes meet like those of a cushion. A crease at the corners would look cut.
        float right = clamped(1 - (halfWide - qAbs(across)) / bevel);
        float below = clamped(1 - (halfHigh - qAbs(down)) / bevel);
        const float steep = std::sqrt(right * right + below * below);
        const float edge = qMin(1.f, qMax(steep, 1 + distance / bevel));
        if (steep > 0) {
            right *= edge / steep;
            below *= edge / steep;
        }
        return Spot{clamped(.5f - distance), edge, across < 0 ? -right : right,
                    down < 0 ? -below : below};
    };
    // How hot it is some way from the place where it is struck. Before that only its tip warms
    // up. A wave runs along it from there.
    const auto heatAt = [&](float place) {
        if (since < 0) {
            const float soon = clamped(1 + since / .4f);
            return .4f * soon * soon * std::exp(-qAbs(place - float(bar.contact)) / 60);
        }
        const float far = qAbs(place - float(bar.contact));
        return loud * (held * (.24f + .5f * flash) * std::exp(-far / 75) +
                       .34f * std::exp(-since / .4f) * bump(far, since * 950, 60)) +
               .1f * held;
    };
    QVarLengthArray<Spot, 256> level; // of every row that is far enough from both ends
    QVarLengthArray<float, 256> warmth, strength;
    for (int x = from; x < end; ++x) {
        level.append(spotAt(float(x) + .5f, centre));
        if (bar.flat) {
            warmth.append(heatAt((float(x) + .5f) / u));
            strength.append(float(bar.limit.share((x + .5) / unit)));
        }
    }
    const float ends = qMax(round, bevel) + 1;
    for (int y = first; y < last; ++y) {
        const float row = float(y) + .5f, down = row / u;
        const bool usual = qAbs(row - centre) < halfHigh - ends;
        const float rowHeat = bar.flat ? 0 : heatAt(down);
        const float rowStrength = bar.flat ? 1 : float(bar.limit.share((y + .5) / unit));
        if (rowStrength <= 0)
            continue;
        const float fading = .22f + .78f * std::exp((top - row) / (70 * u));
        QRgb *const pixels = to.rows[y];
        float *const shining = to.source + (y - to.upper) / to.coarse * to.wide * 3;
        for (int x = from; x < end; ++x) {
            const float column = float(x) + .5f, over = column / u;
            const auto spot = usual ? level[x - from] : spotAt(column, row);
            float cover = spot.cover * clear * (bar.flat ? strength[x - from] : rowStrength);
            if (cover <= 0)
                continue;
            const float heat = bar.flat ? warmth[x - from] : rowHeat;
            // Across and along the bar, from its own corner
            const float across = (bar.flat ? row - centre : column - middle) / u + aside;
            const float way = (bar.flat ? over : down) - float(bar.tip) + along;
            if (eaten > 0) {
                const float crumb = flow.at(across * 1.1f + 31, way * .6f);
                cover *= smooth(eaten * 1.45f - .45f, eaten * 1.45f, crumb);
                if (cover <= .004f)
                    continue;
            }
            const float bent = std::sqrt(1 - .86f * spot.edge * spot.edge);
            // The light comes from the upper left.
            const float lit = .62f * bent - .5f * spot.right - .58f * spot.down;
            // The line of gloss is clearest at the corner that is closest to the light.
            const float gloss =
                glossy *
                (bump(spot.right, -.52f, .22f) * (1 - qAbs(spot.down)) * (bar.flat ? .6f : fading) +
                 bump(spot.down, -.52f, .24f) * (1 - qAbs(spot.right)) *
                     (bar.flat ? .25f + .75f * std::exp((left - column) / (70 * u)) : .8f));
            const float gloom = bump(spot.right, .68f, .24f) + .8f * bump(spot.down, .68f, .26f);
            // What it reflects stays in the room while the bar moves through it.
            const float room = glossy * (flow.at(over * .11f + 90, down * .33f + 40) - .5f);
            const auto old = pixels[x];
            const std::array under{float(qRed(old)) / 255, float(qGreen(old)) / 255,
                                   float(qBlue(old)) / 255};
            std::array<float, 3> now;
            float shine = 0;
            if constexpr (made == Finish::Satin) {
                const float thread = pattern * (lines.at(across * 1.2f, way * .5f) - .5f) * fine;
                const float shade = .2f + .56f * lit + .1f * thread + .22f * room * (1 - spot.edge) +
                                    .34f * gloss - .15f * gloom + .3f * heat;
                const auto &c = colour(shade);
                now = {c.part[0], c.part[1], c.part[2]};
                shine = .1f + 1.3f * heat;
            } else if constexpr (made == Finish::Metal) {
                const float line = pattern * (lines.at(across * 2.1f, way * .8f) - .5f) * fine;
                const float turn = (bar.flat ? spot.down : spot.right) + .16f * line;
                const float bands = glossy * (.46f * bump(turn, -.42f, .3f) +
                                              .2f * bump(turn, .5f, .17f) - .2f * bump(turn, .12f, .2f)) -
                                    .3f * smooth(.72f, 1, qAbs(turn));
                const float shade = .46f + bands + .3f * line + .6f * room + .3f * heat;
                const auto &c = colour(shade);
                now = {c.part[0], c.part[1], c.part[2]};
                shine = .05f + .4f * qMax(0.f, shade - .75f) + 1.3f * heat;
            } else if constexpr (made == Finish::Light) {
                // Threads of light appear where two layers of noise are equal.
                const float one = flow.at(across * 1.25f, way * .55f + time * 46);
                const float two = flow.at(across * .9f + 77, way * .38f - time * 29 + 133);
                const float thread = qMax(0.f, 1 - qAbs(one - two) * 5) * qMin(1.5f, pattern);
                const float cloud = pattern * ((one + two) / 2 - .5f);
                const float core = 1 - spot.edge * spot.edge;
                const float shade =
                    .24f + .5f * core * core + .46f * cloud + .16f * thread * thread * core + .3f * heat;
                const auto &c = colour(shade);
                now = {c.part[0], c.part[1], c.part[2]};
                shine = .3f + .5f * core * (.5f + cloud) + .3f * thread * thread * core + 1.4f * heat;
            } else if constexpr (made == Finish::Glass) {
                const float bend = spot.edge * spot.edge * 13 * u;
                const int sideways = qBound(0, int(column + spot.right * bend), to.width - 1);
                const int upright = qBound(to.upper, int(row + spot.down * bend), to.lower - 1);
                const auto seen = reinterpret_cast<const QRgb *>(
                    to.behind->constScanLine(upright - to.upper))[sideways];
                const float rim = spot.edge * spot.edge * spot.edge;
                const float gathered =
                    clamped(.6f * spot.right + .75f * spot.down) * (1 - .35f * rim) + .5f * heat;
                const float body = .17f + .1f * room + .36f * gathered + .36f * rim + .32f * heat;
                const float sharp =
                    .6f * smooth(.3f, 1, gloss) + .07f * smooth(.02f, .1f, room) * (1 - spot.edge);
                const auto &c = colour(.5f + .22f * rim + .4f * heat);
                const std::array behind{float(qRed(seen)) / 255, float(qGreen(seen)) / 255,
                                        float(qBlue(seen)) / 255};
                for (size_t i = 0; i < 3; ++i) {
                    const float stained =
                        tone.dark ? behind[i]
                                  : behind[i] * (1 - .35f * (1 - std::exp(-paint.swallowed.part[i])));
                    const float value = stained + (c.part[i] - stained) * clamped(body);
                    now[i] = value + (1 - value) * clamped(sharp);
                }
                shine = .05f + .22f * rim + .2f * gathered + 1.2f * heat;
            } else {
                const float wet = pattern * (flow.at(across * .42f, way * .3f) - .5f);
                const float fibre = pattern * (fibres.at(over * .9f, down * .9f) - .5f) * fine;
                // The edge is not straight, and the paint is thickest just inside of it.
                cover *= smooth(-.02f, .12f, 1 - spot.edge + .3f * wet + .2f * fibre);
                const float dried = bump(spot.edge, .8f, .2f);
                const float thick = .46f + .42f * dried + .75f * wet + .22f * fibre + .4f * heat;
                const auto &c = colour(.58f + .24f * wet + .4f * heat);
                for (size_t i = 0; i < 3; ++i)
                    now[i] = tone.dark ? under[i] + (c.part[i] - under[i]) * clamped(thick)
                                       : under[i] * std::exp(-paint.swallowed.part[i] * qMax(.1f, thick));
                shine = .03f + .7f * heat;
            }
            // Where it is hottest, all colours run to white.
            const float hot = clamped(tone.dark ? heat * .28f : heat * .2f);
            std::array<int, 3> mixed;
            for (size_t i = 0; i < 3; ++i) {
                const float value = now[i] + (pure.part[i] - now[i]) * hot;
                mixed[i] = whole(255 * (under[i] + (value - under[i]) * qMin(cover, 1.f)));
            }
            pixels[x] = qRgb(mixed[0], mixed[1], mixed[2]);
            float *const light = shining + x / to.coarse * 3;
            shine *= cover;
            for (int i = 0; i < 3; ++i) // what lies behind it is hidden
                light[i] += shine * paint.sent.part[i];
        }
    }
}

// Round, or long where it has moved while the picture was taken
void BarPainter::grain(const Spark &spark, const Canvas &to, int first, int last) const {
    const auto u = float(unit);
    const float size = qMax(.55f, float(spark.size) * u);
    const float power = float(spark.power) * qMin(1.f, float(spark.size) * u / .55f);
    const float x = float(spark.at.x()) * u, y = float(spark.at.y()) * u;
    const float across = float(spark.streak.x()) * u, down = float(spark.streak.y()) * u;
    const float length = across * across + down * down, reach = 2.6f * size;
    const int from = qMax(0, int(std::floor(qMin(x, x - across) - reach)));
    const int end = qMin(to.width, int(std::ceil(qMax(x, x - across) + reach)) + 1);
    first = qMax(first, int(std::floor(qMin(y, y - down) - reach)));
    last = qMin(last, int(std::ceil(qMax(y, y - down) + reach)) + 1);
    const auto &paint = paints[spark.hand];
    const auto &speck = paint.white[shades * 2 / 5]; // of a grain on paper, however many lie there
    for (int row = first; row < last; ++row) {
        QRgb *const pixels = to.rows[row];
        float *const shining = to.source + (row - to.upper) / to.coarse * to.wide * 3;
        for (int column = from; column < end; ++column) {
            const float dx = float(column) + .5f - x, dy = float(row) + .5f - y;
            const float back = length > 0 ? clamped(-(dx * across + dy * down) / length) : 0;
            const float far = std::hypot(dx + across * back, dy + down * back) / size;
            if (far > 2.6f)
                continue;
            const float light =
                power * std::exp(-far * far) * (spark.flare ? back * back * back : 1 - .8f * back);
            const auto old = pixels[column];
            std::array parts{float(qRed(old)), float(qGreen(old)), float(qBlue(old))};
            for (size_t i = 0; i < 3; ++i)
                parts[i] = tone.dark ? parts[i] + (255 - parts[i]) * exposed(light * paint.light.part[i])
                                     : parts[i] + (255 * speck.part[i] - parts[i]) * exposed(.8f * light);
            pixels[column] = qRgb(whole(parts[0]), whole(parts[1]), whole(parts[2]));
            float *const sent = shining + column / to.coarse * 3;
            for (int i = 0; i < 3; ++i)
                sent[i] += .6f * light * paint.sent.part[i];
        }
    }
}

// A soft shadow lifts them off a pale ground.
void BarPainter::cast(QImage &image, int upper, int lower) {
    if (tone.dark || look.kind == Finish::Wash)
        return;
    shadow.fill(nearlyNothing, qsizetype(wide) * high * 3);
    const double scale = unit / coarse;
    for (const auto &bar : std::as_const(bars)) {
        const auto box = bar.box.translated(2.5, 4.5);
        const double left = box.left() * scale, right = box.right() * scale;
        const double top = box.top() * scale - double(upper) / coarse;
        const double bottom = box.bottom() * scale - double(upper) / coarse;
        for (int y = qMax(0, qFloor(top)); y < qMin(high, qCeil(bottom)); ++y)
            for (int x = qMax(0, qFloor(left)); x < qMin(wide, qCeil(right)); ++x)
                shadow[(y * wide + x) * 3] +=
                    float(bar.clear * (1 - bar.eaten) *
                          bar.limit.share(bar.flat ? (x + .5) / scale
                                                   : (y + .5 + double(upper) / coarse) / scale) *
                          (qMin(x + 1., right) - qMax(double(x), left)) *
                          (qMin(y + 1., bottom) - qMax(double(y), top)));
    }
    blur(shadow, wide, high, 5 * scale);
    const float strength = look.kind == Finish::Glass ? .1f : .17f;
    for (qsizetype i = 0; i < shadow.size(); i += 3) { // a little blue stays in it
        const float dark = qMin(1.f, shadow[i]) * strength;
        shadow[i] = shadow[i + 1] = dark;
        shadow[i + 2] = .8f * dark;
    }
    spread(shadow, wide, high, coarse, image, upper, lower, 0);
}

void BarPainter::bloom(QImage &image, int upper, int lower) {
    if (look.glow <= 0)
        return;
    const double scale = unit / coarse;
    std::swap(narrow, source); // which is emptied anyway
    blur(narrow, wide, high, 5 * scale);
    broad = narrow;
    blur(broad, wide, high, 26 * scale);
    // How much of the way to white, or to the paint on paper, goes each colour? That is smooth as
    // well, so the small picture is enough for it.
    const auto power = float(look.glow / (coarse * coarse)); // the average of those that were added
    const float sharp = power * (tone.dark ? .75f : .3f), soft = power * (tone.dark ? 1.5f : .8f);
    float *const all = narrow.data();
    const float *const around = broad.constData();
    inParts(0, high, [&](int first, int last) {
        for (int i = first * wide * 3; i < last * wide * 3; ++i)
            all[i] = (tone.dark ? 1 : .5f) * exposed(sharp * all[i] + soft * around[i]);
    });
    spread(narrow, wide, high, coarse, image, upper, lower, tone.dark ? 255 : 0);
}

void BarPainter::paint(QImage &image, int upper, int lower, double seconds) {
    if (!bars.isEmpty() || !sparks.isEmpty()) {
        wide = (image.width() + coarse - 1) / coarse;
        high = (lower - upper + coarse - 1) / coarse;
        source.fill(nearlyNothing, qsizetype(wide) * high * 3);
        cast(image, upper, lower);
        const auto behind =
            look.kind == Finish::Glass ? image.copy(0, upper, image.width(), lower - upper) : QImage();
        const Canvas canvas{Rows(image),   &behind, image.width(), upper,  lower,
                            source.data(), wide,    coarse,        seconds};
        // Everyone has whole rows of the small picture, so that nobody adds to those of another.
        inParts(0, high, [&](int from, int to) {
            const int first = upper + from * coarse, last = qMin(lower, upper + to * coarse);
            for (const auto &bar : std::as_const(bars))
                switch (look.kind) {
                case Finish::Light:
                    surface<Finish::Light>(bar, canvas, first, last);
                    break;
                case Finish::Glass:
                    surface<Finish::Glass>(bar, canvas, first, last);
                    break;
                case Finish::Metal:
                    surface<Finish::Metal>(bar, canvas, first, last);
                    break;
                case Finish::Wash:
                    surface<Finish::Wash>(bar, canvas, first, last);
                    break;
                default:
                    surface<Finish::Satin>(bar, canvas, first, last);
                }
            for (const auto &spark : std::as_const(sparks))
                grain(spark, canvas, first, last);
        });
        if (!bars.isEmpty()) // a few grains of light would not be worth it
            bloom(image, upper, lower);
    }
    bars.clear();
    sparks.clear();
}
