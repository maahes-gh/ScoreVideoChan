// What lies behind the score in the video.
#include "stage.h"
#include <cmath>
#include <numbers>

namespace {
// A picture with more than 256 steps, so that blurred colours have no edges.
struct Field {
    int width, height;
    QVector<float> parts; // red, green and blue from 0 to 255
    Field(int w, int h) : width(w), height(h), parts(qsizetype(w) * h * 3) {}
    float *row(int y) { return parts.data() + qsizetype(y) * width * 3; }
    const float *row(int y) const { return parts.constData() + qsizetype(y) * width * 3; }
};

// The average of every square with this many pixels on a side.
Field reduced(const QImage &image, int side) {
    Field result((image.width() + side - 1) / side, (image.height() + side - 1) / side);
    QVector<int> counts(result.width);
    for (int y = 0; y < result.height; ++y) {
        counts.fill(0);
        auto out = result.row(y);
        for (int k = y * side; k < qMin((y + 1) * side, image.height()); ++k) {
            const auto in = reinterpret_cast<const QRgb *>(image.constScanLine(k));
            for (int x = 0; x < image.width(); ++x) {
                const int at = x / side;
                out[at * 3] += float(qRed(in[x]));
                out[at * 3 + 1] += float(qGreen(in[x]));
                out[at * 3 + 2] += float(qBlue(in[x]));
                ++counts[at];
            }
        }
        for (int x = 0; x < result.width * 3; ++x)
            out[x] /= float(counts[x / 3]);
    }
    return result;
}

// Averages along one line. What lies beyond an end looks like the end.
void smooth(float *line, int count, int step, int radius, QVector<float> &copy) {
    copy.resize(count);
    for (int part = 0; part < 3; ++part) {
        for (int i = 0; i < count; ++i)
            copy[i] = line[qsizetype(i) * step + part];
        double sum = double(copy[0]) * (radius + 1);
        for (int i = 1; i <= radius; ++i)
            sum += copy[qMin(i, count - 1)];
        for (int i = 0; i < count; ++i) {
            line[qsizetype(i) * step + part] = float(sum / (2 * radius + 1));
            sum += copy[qMin(i + radius + 1, count - 1)] - copy[qMax(i - radius, 0)];
        }
    }
}

// Three averages in both directions come close to a lens. The spread is the standard
// deviation in pixels of the field.
void blur(Field &field, double spread) {
    const int radius = qRound((std::sqrt(4 * spread * spread + 1) - 1) / 2);
    QVector<float> copy;
    for (int time = 0; radius > 0 && time < 3; ++time) {
        for (int y = 0; y < field.height; ++y)
            smooth(field.row(y), field.width, 3, radius, copy);
        for (int x = 0; x < field.width; ++x)
            smooth(field.parts.data() + x * 3, field.height, field.width * 3, radius, copy);
    }
}

// Brings the parts of an image nearer to paper that are as light or as dark as the
// notes. The full strength leaves the image as it is.
void quieten(Field &field, const Tone &tone, double strength) {
    constexpr double calm = 60, most = 108; // distances from black on a dark image, from white otherwise
    const double much = qMin(1., (1 - strength) / .35);
    const auto distance = [&](double red, double green, double blue) {
        const double grey = red * .299 + green * .587 + blue * .114;
        return tone.dark ? grey : 255 - grey;
    };
    const double paper[]{double(tone.paper.red()), double(tone.paper.green()), double(tone.paper.blue())};
    const double nearest = distance(paper[0], paper[1], paper[2]);
    for (qsizetype i = 0; i < field.parts.size(); i += 3) {
        auto parts = field.parts.data() + i;
        const double now =
            nearest + (distance(parts[0], parts[1], parts[2]) - nearest) * strength; // when mixed
        if (now <= calm || now <= nearest)
            continue;
        const double wanted = calm + (most - calm) * (1 - std::exp((calm - now) / (most - calm)));
        const double share = 1 - (1 - (wanted - nearest) / (now - nearest)) * much;
        for (int k = 0; k < 3; ++k)
            parts[k] = float(paper[k] + (parts[k] - paper[k]) * share);
    }
}

// Enlarges a field and mixes in a colour.
QImage spread(const Field &field, QSize size, const QColor &paper, double veil) {
    QImage image(size, QImage::Format_RGB32);
    const float mixed[]{float(paper.red() * veil), float(paper.green() * veil),
                        float(paper.blue() * veil)};
    struct Place {
        int low, high;
        float part;
    };
    const auto placed = [](int i, int count, int cells) {
        const double at = qBound(0., (i + .5) * cells / count - .5, cells - 1.);
        const int low = int(at);
        return Place{low, qMin(low + 1, cells - 1), float(at - low)};
    };
    QVector<Place> columns(size.width());
    for (int x = 0; x < size.width(); ++x)
        columns[x] = placed(x, size.width(), field.width);
    quint32 noise = 1;
    for (int y = 0; y < size.height(); ++y) {
        const auto at = placed(y, size.height(), field.height);
        const float *upper = field.row(at.low), *lower = field.row(at.high);
        auto out = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const auto [low, high, part] = columns[x];
            // A trace of noise hides the steps between neighbouring colours.
            noise = noise * 1664525 + 1013904223;
            const float grain = float(noise >> 8) / float(1 << 24);
            int parts[3];
            for (int k = 0; k < 3; ++k) {
                const float above =
                    upper[low * 3 + k] + (upper[high * 3 + k] - upper[low * 3 + k]) * part;
                const float below =
                    lower[low * 3 + k] + (lower[high * 3 + k] - lower[low * 3 + k]) * part;
                const float value = above + (below - above) * at.part;
                parts[k] = qBound(0, int(value * float(1 - veil) + mixed[k] + grain), 255);
            }
            out[x] = qRgb(parts[0], parts[1], parts[2]);
        }
    }
    return image;
}

// Oklab, in which mixtures of two colours look as one expects.
struct Lab {
    double light = 0, a = 0, b = 0;
};

Lab labOf(QRgb colour) {
    const auto tint = tintOf(QColor(colour));
    const double turn = tint.hue * std::numbers::pi / 180;
    return {tint.light, tint.chroma * std::cos(turn), tint.chroma * std::sin(turn)};
}

QColor colourOf(const Lab &lab) {
    const double hue = std::atan2(lab.b, lab.a) * 180 / std::numbers::pi;
    return colourOf(Tint{qBound(0., lab.light, 1.), std::hypot(lab.a, lab.b), hue < 0 ? hue + 360 : hue});
}

// The shares of four neighbours in a smooth curve near the middle two.
std::array<double, 4> shares(double t) {
    const double rest = 1 - t;
    return {rest * rest * rest / 6, (3 * t * t * t - 6 * t * t + 4) / 6,
            (3 * rest * rest * rest - 6 * rest * rest + 4) / 6, t * t * t / 6};
}
} // namespace

const QList<Gradient> &gradients() {
    // Projects store the index, so new ones go to the end.
    static const QList<Gradient> all{
        {"朝霧",
         "Morning mist",
         false,
         {0xf6f8fa, 0xe9eff3, 0xf9f7f2, 0xfdf3e4, 0xf8e9d9, //
          0xdfe8ee, 0xf7fafb, 0xe3ecf1, 0xfbf7ef, 0xf3e6da, //
          0xcfdce5, 0xe4edf1, 0xf8fafa, 0xdce7ed, 0xe9eceb, //
          0xbccdd9, 0xd3dfe6, 0xe2eaee, 0xc8d7e1, 0xd9e3e8},
         .16,
         .05,
         3},
        {"桜霞",
         "Cherry haze",
         false,
         {0xfff5f3, 0xfde4e8, 0xfff9f6, 0xf9d5df, 0xfbe6ec, //
          0xfbdbe3, 0xfff6f4, 0xfadfe6, 0xfff4ee, 0xf4c8d6, //
          0xf5cbd8, 0xfbe4ea, 0xfff7f4, 0xf6d3de, 0xf1dcec, //
          0xe9b7cb, 0xf3cfdc, 0xf6dfe8, 0xe6c3da, 0xd9c5e4},
         .2,
         .055,
         7},
        {"若葉風",
         "Spring breeze",
         false,
         {0xfafbe8, 0xe9f4cf, 0xfbfcf0, 0xd9edc0, 0xf4f6cf, //
          0xdcefc6, 0xf8fbea, 0xe2f2cf, 0xf9fbe4, 0xc4e3b4, //
          0xb9dcb0, 0xdaeecb, 0xf3f9e4, 0xc9e6bd, 0xb4dabb, //
          0x8fc4a0, 0xb5dab4, 0xcfe8c5, 0xa2cfae, 0x8cc3ad},
         .22,
         .06,
         11},
        {"檸檬",
         "Lemon",
         false,
         {0xfffbe2, 0xfff3b4, 0xfffdf0, 0xffeb94, 0xfff6cd, //
          0xfff0a6, 0xfffcec, 0xfff2b2, 0xfffbe6, 0xffe284, //
          0xffe07c, 0xfff0ac, 0xfffbe4, 0xffe698, 0xfbd98a, //
          0xf5c65e, 0xfbdb85, 0xfde8a9, 0xf4cb74, 0xeec27a},
         .2,
         .05,
         5},
        {"藤波",
         "Wisteria waves",
         false,
         {0xf8f5fd, 0xe6dff6, 0xfaf8fe, 0xd8d0f2, 0xeae6fa, //
          0xddd5f3, 0xf7f4fd, 0xe2dcf6, 0xf6f2fb, 0xc4c2ec, //
          0xc3b9e7, 0xdfd8f4, 0xf6f4fd, 0xccc6ee, 0xb9c4ec, //
          0xa394d3, 0xc2b8e6, 0xd3cff1, 0xaaa6de, 0x9db2e2},
         .24,
         .065,
         13},
        {"珊瑚",
         "Coral",
         false,
         {0xfff4ea, 0xffdfd0, 0xfff8f0, 0xffcdbd, 0xffe6d2, //
          0xffd6c6, 0xfff5ec, 0xffdccd, 0xfff1e2, 0xfdbcae, //
          0xfbb7a6, 0xffd8c8, 0xfff2e6, 0xfcc4b2, 0xf6b9b8, //
          0xe98f86, 0xf6b4a5, 0xfbcdb9, 0xea9f97, 0xdb95a2},
         .21,
         .06,
         17},
        {"月白",
         "Moon white",
         false,
         {0xf7fafc, 0xe3edf4, 0xfbfdfd, 0xd3e3ee, 0xe9f2f6, //
          0xdce9f2, 0xf8fbfd, 0xe0ecf3, 0xf6fafb, 0xbdd5e6, //
          0xbcd3e4, 0xdbe8f1, 0xf6fafc, 0xc6daea, 0xb0cfe0, //
          0x90b3cf, 0xb7d0e2, 0xcbdeea, 0x9fc0d8, 0x8fbcd0},
         .2,
         .055,
         19},
        {"砂丘",
         "Dunes",
         false,
         {0xfbf6ec, 0xf1e5d0, 0xfdf9f1, 0xe8d6b9, 0xf5ead8, //
          0xecdcc1, 0xfbf6ec, 0xefe1ca, 0xfaf3e6, 0xdcc4a0, //
          0xdac19b, 0xecdcc2, 0xfaf4e8, 0xe0caa8, 0xd3b798, //
          0xbd9b73, 0xd8bf9b, 0xe4d2b5, 0xc3a37d, 0xb89782},
         .26,
         .075,
         23},
        {"宵の口",
         "Nightfall",
         true,
         {0x1b2450, 0x2c3a72, 0x1f2857, 0x4a4a86, 0x2f3568, //
          0x2a3368, 0x1d2550, 0x55508c, 0x2b3266, 0x7a5d8f, //
          0x3d3f78, 0x6b578e, 0x33386e, 0x9a6a8f, 0x4c4578, //
          0x8d6389, 0x4a4478, 0xb77a86, 0x5b4a7c, 0xc48a80},
         .24,
         .06,
         29},
        {"深海",
         "Deep sea",
         true,
         {0x1f7f93, 0x0f5674, 0x2a93a0, 0x0c4767, 0x15617c, //
          0x0d4a69, 0x1a7189, 0x0a3a59, 0x176982, 0x08304d, //
          0x082c49, 0x0d4664, 0x072742, 0x0c405e, 0x06223b, //
          0x051b31, 0x08304c, 0x04182c, 0x0a3553, 0x041629},
         .26,
         .055,
         31},
        {"夜桜",
         "Cherry night",
         true,
         {0x2a1a3c, 0x432450, 0x23183a, 0x6b3260, 0x3a2149, //
          0x4d2853, 0x281a3d, 0x8a4070, 0x35204a, 0x5a2d59, //
          0x33204a, 0xa3527c, 0x3e244f, 0x74386a, 0x2c1c41, //
          0x7f4070, 0x3b234d, 0xb8678a, 0x43274f, 0x8b4a78},
         .27,
         .06,
         37},
        {"極光",
         "Northern lights",
         true,
         {0x0d1c3a, 0x12314f, 0x0f2443, 0x1c4a63, 0x142a50, //
          0x155464, 0x2f9c86, 0x1a6470, 0x52bd92, 0x1e6a78, //
          0x123554, 0x1f6c78, 0x3a8f8c, 0x2b5b86, 0x4b4f96, //
          0x0c1a36, 0x182c54, 0x2d3570, 0x1b2750, 0x3a3272},
         .32,
         .07,
         41},
        {"熾火",
         "Embers",
         true,
         {0x24130f, 0x3c1c14, 0x1f110e, 0x55271a, 0x2e1711, //
          0x4a2217, 0x29150f, 0x7c3a20, 0x351a12, 0x63301c, //
          0x3a1c13, 0x99512a, 0x46210f, 0xb46a34, 0x502817, //
          0x7f4122, 0x4c2414, 0xc98344, 0x5c2e18, 0x8c4a26},
         .26,
         .06,
         43},
        {"墨流し",
         "Floating ink",
         true,
         {0x1c2024, 0x33393f, 0x181b1f, 0x474f56, 0x262b30, //
          0x3c444a, 0x1b1f23, 0x59626a, 0x22272b, 0x353c42, //
          0x20252a, 0x4e575e, 0x191d21, 0x3f474e, 0x1e2327, //
          0x2e343a, 0x16191d, 0x3a4248, 0x1a1e22, 0x2a3035},
         .36,
         .1,
         47},
    };
    return all;
}

QImage Gradient::draw(QSize size) const {
    std::array<Lab, columns * rows> colours;
    std::ranges::transform(net, colours.begin(), labOf);
    const auto colour = [&](int column, int row) {
        return colours[size_t(qBound(0, row, rows - 1) * columns + qBound(0, column, columns - 1))];
    };
    QRandomGenerator random{quint32(seed)};
    std::array<double, 8> turn;
    for (auto &value : turn)
        value = random.generateDouble() * 2 * std::numbers::pi;
    QImage image(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); ++y) {
        auto out = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const double grain = random.generateDouble() - .5; // hides steps between the colours
            const double u = (x + .5) / size.width() * 16 / 9, v = (y + .5) / size.height();
            // Slow waves pull the net about, and smaller ones follow the first.
            const double a = u + bend * std::sin(2.6 * v + 1.3 * u + turn[0]) +
                             bend * .5 * std::sin(5.1 * v - 2.2 * u + turn[1]);
            const double b = v + bend * .8 * std::sin(2.9 * u - 1.1 * v + turn[2]) +
                             bend * .4 * std::sin(4.7 * u + 3.1 * v + turn[3]);
            const double column = qBound(0., a * 9 / 16, 1.) * (columns - 1);
            const double row = qBound(0., b, 1.) * (rows - 1);
            const int left = qMin(int(column), columns - 2), up = qMin(int(row), rows - 2);
            const auto across = shares(column - left), down = shares(row - up);
            Lab sum;
            for (int k = 0; k < 4; ++k)
                for (int i = 0; i < 4; ++i) {
                    const auto &part = colour(left + i - 1, up + k - 1);
                    const double share = across[size_t(i)] * down[size_t(k)];
                    sum.light += part.light * share;
                    sum.a += part.a * share;
                    sum.b += part.b * share;
                }
            // The light lies on one side of every fold and fades towards the next.
            const double fold =
                std::sin(3.4 * a + 5.2 * b + 1.4 * std::sin(2.1 * a - 1.7 * b + turn[4]) + turn[5]);
            const double fine = std::sin(8.3 * a - 6.1 * b + 1.2 * std::sin(3.3 * b + turn[6]) + turn[7]);
            const double before = sum.light;
            sum.light += folds * (fold * std::abs(fold) + .3 * fine * std::abs(fine) - (dark ? 0 : .35));
            sum.light = qBound(.05, sum.light + grain / 200, .995);
            for (double *part : {&sum.a, &sum.b}) // shadows are paler, or they would glow
                *part *= qMin(1., sum.light / before);
            out[x] = colourOf(sum).rgb();
        }
    }
    return image;
}

const std::array<Glow, Piano::colours> glows{
    {{"自動 (背景に合わせる)", "Automatic (from the background)", 0, 0},
     {"白", "White", 0, 0},
     {"金", "Gold", .12, 82},
     {"橙", "Orange", .15, 55},
     {"赤", "Red", .17, 25},
     {"桃", "Pink", .15, 355},
     {"紫", "Violet", .15, 305},
     {"青", "Blue", .14, 260},
     {"水色", "Light blue", .11, 220},
     {"緑", "Green", .14, 150}}};

// The hue that most of the lively parts share, as light.
static QColor accentOf(const QImage &image) {
    const auto small = image.scaled(48, 27, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    double x = 0, y = 0, total = 0;
    for (int row = 0; row < small.height(); ++row)
        for (int column = 0; column < small.width(); ++column) {
            const auto tint = tintOf(small.pixelColor(column, row));
            const double turn = tint.hue * std::numbers::pi / 180, weight = tint.chroma * tint.chroma;
            x += weight * std::cos(turn);
            y += weight * std::sin(turn);
            total += tint.chroma;
        }
    // Without a colour of its own, a warm light goes with everything.
    if (total / (small.width() * small.height()) < .008)
        return colourOf(Tint{.82, .085, 70});
    const double hue = std::fmod(std::atan2(y, x) * 180 / std::numbers::pi + 360, 360);
    return colourOf(Tint{.82, .125, hue});
}

Ground groundOf(const Backdrop &drop, QSize size) {
    if (drop.blank()) {
        QImage paper(size, QImage::Format_RGB32);
        paper.fill(Qt::white);
        return {
            paper, {false, Qt::black, Qt::white, colourOf(Tint{.6, .012, 70}), {.5, 0}}, accentOf(paper)};
    }
    const bool own = !drop.picture.isEmpty();
    const double softness = drop.blur / 100. * .04 * size.width();
    // What is blurred needs fewer pixels. The nets of colours are smooth anyway.
    const int side = qBound(1, int(softness / 6), 8);
    const auto &gradient = gradients()[qBound(0, drop.mesh, int(gradients().size()) - 1)];
    auto field = own ? reduced(readBackground(drop.picture, size), side)
                     : reduced(gradient.draw({size.width() / 3, size.height() / 3}), 1);
    blur(field, softness * field.width / size.width());
    const auto small = spread(field, {64, 36}, Qt::white, 0);
    bool dark =
        own ? tintOf(small.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixelColor(0, 0))
                      .light < .6
            : gradient.dark;
    if (drop.ink != Backdrop::Automatic)
        dark = drop.ink == Backdrop::White;
    const auto tone = toneOf(small, dark);
    if (own)
        quieten(field, tone, drop.strength / 100.);
    Ground ground{spread(field, size, tone.paper, 1 - drop.strength / 100.), {}, accentOf(small)};
    ground.tone = toneOf(ground.image, dark);
    if (drop.ink != Backdrop::Automatic)
        ground.tone.ink = dark ? Qt::white : Qt::black;
    return ground;
}

void print(QImage &picture, const Sheet &score, const Tone &tone, int from, int to) {
    const int ink[]{tone.ink.red(), tone.ink.green(), tone.ink.blue()};
    // Products of two parts from 0 to 255
    const auto times = [](int a, int b) { return (a * b + 127) / 255; };
    for (int y = qMax(0, from); y < qMin(to, picture.height()); ++y) {
        auto out = reinterpret_cast<QRgb *>(picture.scanLine(y));
        const auto in = reinterpret_cast<const QRgb *>(score.notes.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x) {
            if ((in[x] & RGB_MASK) == RGB_MASK)
                continue;
            int parts[]{qRed(in[x]), qGreen(in[x]), qBlue(in[x])};
            const int below[]{qRed(out[x]), qGreen(out[x]), qBlue(out[x])};
            const int ends = std::max({parts[0], parts[1], parts[2]}) + //
                             std::min({parts[0], parts[1], parts[2]});
            for (int k = 0; k < 3; ++k)
                parts[k] = tone.dark
                               ? 255 - times(255 - below[k], 255 - times(parts[k] + 255 - ends, ink[k]))
                               : times(below[k], ink[k] + times(255 - ink[k], parts[k]));
            out[x] = qRgb(parts[0], parts[1], parts[2]);
        }
        if (score.pictures.isNull())
            continue;
        const auto over = reinterpret_cast<const QRgb *>(score.pictures.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x)
            if (const int left = 255 - qAlpha(over[x]); left < 255)
                out[x] = qRgb(qRed(over[x]) + times(qRed(out[x]), left),
                              qGreen(over[x]) + times(qGreen(out[x]), left),
                              qBlue(over[x]) + times(qBlue(out[x]), left));
    }
}
