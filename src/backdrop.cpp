// What lies behind the score in the video.
#include "hues.h"
#include "overlay.h"
#include "stage.h"
#include <QCache>
#include <QFileInfo>
#include <QMutex>
#include <cmath>
#include <deque>
#include <emmintrin.h>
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
    const auto parts = field.parts.data();
    for (int time = 0; radius > 0 && time < 3; ++time) {
        inParts(0, field.height, [&](int from, int to) {
            QVector<float> copy;
            for (int y = from; y < to; ++y)
                smooth(parts + qsizetype(y) * field.width * 3, field.width, 3, radius, copy);
        });
        inParts(0, field.width, [&](int from, int to) {
            QVector<float> copy;
            for (int x = from; x < to; ++x)
                smooth(parts + x * 3, field.height, field.width * 3, radius, copy);
        });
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
    // The noise is one long series, and every row can begin at its place in it.
    const auto next = [](quint32 noise) { return noise * 1664525 + 1013904223; };
    quint32 factor = 1, summand = 0;
    for (int x = 0; x < size.width(); ++x) {
        factor *= 1664525;
        summand = next(summand);
    }
    QVector<quint32> seeds(size.height(), 1);
    for (int y = 1; y < size.height(); ++y)
        seeds[y] = seeds[y - 1] * factor + summand;
    const auto pixels = image.bits();
    const auto rows = [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            quint32 noise = seeds[y];
            const auto at = placed(y, size.height(), field.height);
            const float *upper = field.row(at.low), *lower = field.row(at.high);
            auto out = reinterpret_cast<QRgb *>(pixels + y * image.bytesPerLine());
            for (int x = 0; x < size.width(); ++x) {
                const auto [low, high, part] = columns[x];
                // A trace of noise hides the steps between neighbouring colours.
                noise = next(noise);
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
    };
    inParts(0, size.height(), rows);
    return image;
}

// Oklab, in which mixtures of two colours look as one expects.
// The shares of four neighbours in a smooth curve near the middle two.
std::array<double, 4> shares(double t) {
    const double rest = 1 - t;
    return {rest * rest * rest / 6, (3 * t * t * t - 6 * t * t + 4) / 6,
            (3 * rest * rest * rest - 6 * rest * rest + 4) / 6, t * t * t / 6};
}
} // namespace

Lab labOf(QRgb colour) {
    const auto tint = tintOf(QColor(colour));
    const double turn = tint.hue * std::numbers::pi / 180;
    return {tint.light, tint.chroma * std::cos(turn), tint.chroma * std::sin(turn)};
}

QColor colourFrom(const Lab &lab) {
    const double light = qBound(0., lab.light, 1.);
    // Most colours can be shown, so there is no need to look for a paler one.
    if (const auto colour = shownAs(light, lab.a, lab.b))
        return *colour;
    const double hue = std::atan2(lab.b, lab.a) * 180 / std::numbers::pi;
    return colourOf(Tint{light, std::hypot(lab.a, lab.b), hue < 0 ? hue + 360 : hue});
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
    // The numbers come one after the other, the rows do not have to.
    QVector<double> grains(qsizetype(size.width()) * size.height());
    for (auto &grain : grains)
        grain = random.generateDouble() - .5;
    // Each wave runs across the picture at an angle: the sine of a sum of one part that only
    // depends on the column and one that only depends on the row.
    struct Wave {
        double sine, cosine;
    };
    using Waves = std::array<Wave, 4>;
    const auto waves = [](double at, const std::array<double, 4> &speed,
                          const std::array<double, 4> &from) {
        Waves all;
        for (size_t i = 0; i < 4; ++i)
            all[i] = {std::sin(speed[i] * at + from[i]), std::cos(speed[i] * at + from[i])};
        return all;
    };
    const auto along = [&](int x) { return (x + .5) / size.width() * 16 / 9; };
    QVector<Waves> columnWaves(size.width());
    for (int x = 0; x < size.width(); ++x)
        columnWaves[x] = waves(along(x), {1.3, -2.2, 2.9, 4.7}, {turn[0], turn[1], turn[2], turn[3]});
    QImage image(size, QImage::Format_RGB32);
    const Rows lines(image);
    const auto line = [&](int y) {
        const auto out = lines[y];
        const double v = (y + .5) / size.height();
        const auto rowWaves = waves(v, {2.6, 5.1, -1.1, 3.1}, {});
        for (int x = 0; x < size.width(); ++x) {
            const double grain =
                grains[qsizetype(y) * size.width() + x]; // hides steps between the colours
            const double u = along(x);
            const auto wave = [&, &own = columnWaves[x]](size_t i) {
                return own[i].sine * rowWaves[i].cosine + own[i].cosine * rowWaves[i].sine;
            };
            // Slow waves pull the net about, and smaller ones follow the first.
            const double a = u + bend * wave(0) + bend * .5 * wave(1);
            const double b = v + bend * .8 * wave(2) + bend * .4 * wave(3);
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
            const auto pixel = pixelOf(sum.light, sum.a, sum.b);
            out[x] = pixel ? *pixel : colourFrom(sum).rgb();
        }
    };
    inParts(0, size.height(), [&](int from, int to) {
        for (int y = from; y < to; ++y)
            line(y);
    });
    return image;
}

// The picture behind the score before anything is done to it. Whoever moves a slider needs
// the same one again and again.
static QImage plainGround(const Backdrop &drop, QSize size) {
    const QFileInfo file(drop.picture);
    const bool own = !drop.picture.isEmpty();
    const auto key = QString("%1x%2/%3/%4")
                         .arg(size.width())
                         .arg(size.height())
                         .arg(own ? drop.picture : QString::number(drop.mesh))
                         .arg(own ? file.lastModified().toMSecsSinceEpoch() : 0);
    static QMutex mutex;
    static QCache<QString, QImage> known(48 << 20); // bytes
    {
        QMutexLocker lock(&mutex);
        if (const auto image = known.object(key))
            return *image;
    }
    const auto image = own ? readBackground(drop.picture, size)
                           : gradients()[qBound(0, drop.mesh, int(gradients().size()) - 1)].draw(size);
    QMutexLocker lock(&mutex);
    known.insert(key, new QImage(image), image.sizeInBytes());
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
     {"緑", "Green", .14, 150},
     {"淡い橙", "Pale orange", .06, 62},
     {"淡い桃", "Pale pink", .06, 5},
     {"淡い紫", "Pale violet", .06, 300},
     {"淡い青", "Pale blue", .055, 240},
     {"淡い緑", "Pale green", .055, 150},
     {"淡い黄", "Pale yellow", .06, 95},
     {"淡い水色", "Pale light blue", .055, 205},
     {"淡い藍", "Pale indigo", .055, 270},
     {"分裂補色 (背景に合わせる)", "Split complement (to the background)", .06, 0}}};

// The light on a background without a colour of its own
static QColor neutralLight() { return colourOf(Tint{.82, .085, 70}); }

Tint glowOf(int colour, const QColor &accent, int hand) {
    const auto own = tintOf(accent);
    if (colour != Glows::Beside) {
        const auto &glow = glows[size_t(qBound(0, colour, Piano::colours - 1))];
        const auto tint = colour ? Tint{.82, glow.chroma, glow.hue} : own;
        return {tint.light, tint.chroma, std::fmod(tint.hue + 720 - 32 * (hand % 3), 360)};
    }
    // Gold leads on what is across from it, from blue to purple, and where nothing does. The two
    // hues of the windows go with it, the one first that is further from the background.
    const auto between = [](double a, double b) { return std::abs(std::remainder(a - b, 360)); };
    const bool grey = accent.rgb() == neutralLight().rgb();
    std::array hues{Hues::lead, Hues::sky, Hues::wisteria};
    if (!grey) {
        const auto strange = [&](double hue) {
            return qMin(between(hue, Hues::lead),
                        qMin(between(hue, Hues::sky), between(hue, Hues::wisteria)));
        };
        if (between(own.hue, Hues::lead) < 124) {
            // Of the two hues beside the complement, that comes first which the windows know.
            hues = {own.hue + 150, own.hue + 210, own.hue};
            if (strange(hues[1]) < strange(hues[0]))
                std::swap(hues[0], hues[1]);
        } else {
            if (between(own.hue, hues[1]) < between(own.hue, hues[2]))
                std::swap(hues[1], hues[2]);
            hues[2] = own.hue;
        }
    }
    return {.82, glows[Glows::Beside].chroma, std::fmod(hues[size_t(hand % 3)], 360)};
}

// A smaller picture has other roundings, which must not decide about a colour.
static QColor averageOf(const Field &field, const QColor &paper = Qt::black, double veil = 0) {
    std::array<double, 3> sums{};
    for (qsizetype i = 0; i < field.parts.size(); ++i)
        sums[size_t(i % 3)] += double(field.parts[i]);
    const double part = (1 - veil) / (255. * field.width * field.height);
    return QColor::fromRgbF(float(sums[0] * part + paper.redF() * veil),
                            float(sums[1] * part + paper.greenF() * veil),
                            float(sums[2] * part + paper.blueF() * veil));
}

double greyness(const QColor &colour) {
    constexpr double none = .008, some = .016; // chroma
    return qBound(0., (some - tintOf(colour).chroma) / (some - none), 1.);
}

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
        return neutralLight();
    const double hue = std::fmod(std::atan2(y, x) * 180 / std::numbers::pi + 360, 360);
    return colourOf(Tint{.82, .125, hue});
}

// Without the image on top
static Ground lowerGround(const Backdrop &drop, QSize size) {
    if (drop.bare()) {
        QImage paper(size, QImage::Format_RGB32);
        paper.fill(Qt::white);
        return {paper,
                {false, Qt::black, Qt::white, colourOf(Tint{.6, .012, 70}), {.5, 0}},
                accentOf(paper),
                Qt::white};
    }
    const bool own = !drop.picture.isEmpty();
    const auto &gradient = gradients()[qBound(0, drop.mesh, int(gradients().size()) - 1)];
    const auto fieldOf = [&](QSize whole) {
        const double softness = drop.blur / 100. * .04 * whole.width();
        // What is blurred needs fewer pixels. The nets of colours are smooth anyway.
        const int side = qBound(1, int(softness / 6), 8);
        auto made = own ? reduced(plainGround(drop, whole), side)
                        : reduced(plainGround(drop, {whole.width() / 3, whole.height() / 3}), 1);
        blur(made, softness * made.width / whole.width());
        return made;
    };
    const auto smallOf = [](const auto &made) { return spread(made, {64, 36}, Qt::white, 0); };
    auto field = fieldOf(size);
    // What the background decides has to be the same in every size: in the preview, in the
    // video and in a Short, whose video can have any width. A small picture is enough.
    constexpr QSize usual(480, 270);
    const auto fixed = own ? plainGround(drop, usual) : smallOf(fieldOf(usual));
    bool dark = own ? tintOf(averageOf(reduced(fixed, 1))).light < .6 : gradient.dark;
    if (drop.ink != Backdrop::Automatic)
        dark = drop.ink == Backdrop::White;
    const auto tone = toneOf(own ? smallOf(field) : fixed, dark);
    if (own)
        quieten(field, tone, drop.strength / 100.);
    const double veil = 1 - drop.strength / 100.;
    Ground ground{
        spread(field, size, tone.paper, veil), {}, accentOf(fixed), averageOf(field, tone.paper, veil)};
    ground.tone = toneOf(ground.image, dark);
    if (drop.ink != Backdrop::Automatic)
        ground.tone.ink = dark ? Qt::white : Qt::black;
    return ground;
}

Ground groundOf(const Backdrop &drop, QSize size) {
    auto ground = lowerGround(drop, size);
    if (!drop.over.on() || !drop.over.opacity)
        return ground;
    lay(ground.image, drop.over);
    // Again a small picture decides for every size. Black letters turn white, or white ones
    // black, only if the image is what makes the difference.
    auto fixed = lowerGround(drop, {480, 270}).image;
    const auto before = averageOf(reduced(fixed, 1));
    lay(fixed, drop.over);
    ground.mean = averageOf(reduced(fixed, 1));
    ground.accent = accentOf(fixed);
    const auto pale = [](const QColor &colour) { return tintOf(colour).light >= .6; };
    bool dark = ground.tone.dark;
    if (drop.ink != Backdrop::Automatic)
        dark = drop.ink == Backdrop::White;
    else if (pale(before) != pale(ground.mean))
        dark = !pale(ground.mean);
    ground.tone = toneOf(ground.image, dark);
    if (drop.ink != Backdrop::Automatic)
        ground.tone.ink = dark ? Qt::white : Qt::black;
    return ground;
}

QImage softened(const QImage &image, QSize size, double softness, const QColor &colour, double veil) {
    // What is blurred needs fewer pixels.
    const double scale = double(image.width()) / size.width();
    auto field = reduced(image, qBound(1, int(softness * scale / 4), 8));
    blur(field, softness * field.width / size.width());
    return spread(field, size, colour, veil);
}

static double rounded(double value, double step) { return std::round(value / step) * step; }

double turnAt(const Music &music, int ms) {
    return music.keys.isEmpty() ? 0 : rounded(music.turnAt(ms) * 30, .5);
}

// Every note adds a hill that is the difference of two curves that fall, a quick one and a slow
// one. Each of them goes on from one value to the next by a factor, so the time does not
// depend on how many notes sound together.
QList<float> Breath::swells(const QList<Note> &notes) {
    int last = 0;
    for (const auto &note : notes)
        last = qMax(last, note.ms);
    QList<float> values;
    if (notes.isEmpty())
        return values;
    values.resize(last / step + int(8000 * goes) / step);
    const double less = std::exp(-step / 1000. / goes), lesser = std::exp(-step / 1000. / comes);
    double slow = 0, quick = 0;
    auto next = notes.begin(); // they are in order
    for (qsizetype i = 0; i < values.size(); ++i) {
        slow *= less;
        quick *= lesser;
        for (; next != notes.end() && next->ms <= i * step; ++next) {
            const double since = (i * step - next->ms) / 1000., loud = next->loud / 80.;
            const double power = loud * loud * std::lerp(2.2, 1., qBound(0., (next->key - 40) / 32., 1.));
            slow += power * std::exp(-since / goes);
            quick += power * std::exp(-since / comes);
        }
        values[i] = float(slow - quick);
    }
    return values;
}

// The largest value up to some places away on both sides, then the mean of that over as many.
// Every one of those windows holds the place in the middle, so the result is never below it.
// A queue of those that can still be the largest makes the time independent of the width.
static QList<double> roof(const QList<float> &values, qsizetype reach, float sign) {
    const auto size = values.size();
    const auto value = [&](qsizetype i) { return i < 0 || i >= size ? 0. : double(sign * values[i]); };
    std::deque<qsizetype> best;
    QList<double> sums{0}; // of the largest ones, from `reach` before the first place on
    for (auto i = -2 * reach; i < size + 2 * reach; ++i) {
        while (!best.empty() && value(best.back()) <= value(i))
            best.pop_back();
        best.push_back(i);
        if (best.front() < i - 2 * reach)
            best.pop_front();
        if (i >= 0)
            sums.append(sums.last() + value(best.front()));
    }
    QList<double> result(size);
    for (qsizetype i = 0; i < size; ++i)
        result[i] = (sums[i + 2 * reach + 1] - sums[i]) / double(2 * reach + 1);
    return result;
}

// A moment counts as loud if it is so among the seconds around it, so a quiet part and one that
// never rests breathe like any other.
Breath::Breath(const QList<Note> &notes) : values(swells(notes)) {
    constexpr auto reach = qsizetype(1000 * around / step);
    const auto high = roof(values, reach, 1), low = roof(values, reach, -1);
    for (qsizetype i = 0; i < values.size(); ++i) {
        // Where hardly anything changes, neither does this.
        const double range = qMax(high[i] + low[i], .4 * high[i]);
        values[i] = range > 1e-3 ? float(qBound(0., (values[i] + low[i]) / range, 1.)) : 0;
    }
}

double Breath::at(double ms) const {
    const double place = ms / step;
    if (place < 0 || place >= values.size() - 1)
        return 0;
    const auto i = qsizetype(place);
    return std::lerp(double(values[i]), double(values[i + 1]), place - double(i));
}

Mood moodOf(const Music &music, const Backdrop &drop, bool dark, int ms, double sound) {
    Mood mood;
    // A pale ground is as light as it can be where the music is loudest.
    if (drop.dynamics && !music.loudness.isEmpty())
        mood.light = rounded((music.loudnessAt(ms) - (dark ? 0 : 1)) * .0015 * drop.sway, .001);
    if (drop.sounds)
        mood.light += rounded((dark ? .0012 * sound : .0008 * (sound - 1)) * drop.breath, .001);
    if (drop.keys && !music.keys.isEmpty()) {
        mood.turn = turnAt(music, ms);
        mood.tint = drop.sway * .0005;
    }
    return mood;
}

void follow(QImage &image, const QColor &mean, const Mood &mood, int rows) {
    if (mood == Mood{} || rows <= 0)
        return;
    // The change of the middle colour and of its neighbours stands for all others. It
    // is a mixture of the three parts, which is quick to calculate.
    constexpr int near = 20;
    std::array<double, 3> middle{mean.red() * 1., mean.green() * 1., mean.blue() * 1.};
    for (auto &part : middle)
        part = qBound(near * 1., part, 255. - near);
    const double turn = mood.turn * std::numbers::pi / 180;
    const double tint = mood.tint * greyness(mean);
    const double blue = hueOfGrey * std::numbers::pi / 180;
    const auto changed = [&](std::array<double, 3> parts) {
        const auto lab = labOf(qRgb(qRound(parts[0]), qRound(parts[1]), qRound(parts[2])));
        const double a = lab.a + tint * std::cos(blue), b = lab.b + tint * std::sin(blue);
        // White has no room for a colour.
        const auto colour =
            colourFrom(Lab{lab.light + mood.light - tint * 1.2, a * std::cos(turn) - b * std::sin(turn),
                           a * std::sin(turn) + b * std::cos(turn)});
        return std::array<double, 3>{colour.redF() * 255., colour.greenF() * 255., colour.blueF() * 255.};
    };
    const auto centre = changed(middle);
    int factors[3][3], sums[3]; // in parts of 65536
    std::array<std::array<double, 3>, 3> slopes;
    for (size_t k = 0; k < 3; ++k) {
        auto less = middle, more = middle;
        less[k] -= near;
        more[k] += near;
        const auto low = changed(less), high = changed(more);
        for (size_t i = 0; i < 3; ++i)
            slopes[i][k] = (high[i] - low[i]) / (2 * near);
    }
    for (size_t i = 0; i < 3; ++i) {
        double sum = centre[i];
        for (size_t k = 0; k < 3; ++k) {
            factors[i][k] = qRound(slopes[i][k] * 65536);
            sum -= slopes[i][k] * middle[k];
        }
        sums[i] = qRound((sum + .5) * 65536);
    }
    const auto pixels = image.bits();
    inParts(0, rows, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            auto row = reinterpret_cast<QRgb *>(pixels + y * image.bytesPerLine());
            for (int x = 0; x < image.width(); ++x) {
                const int red = qRed(row[x]), green = qGreen(row[x]), other = qBlue(row[x]);
                const auto part = [&](int i) {
                    const int value =
                        (factors[i][0] * red + factors[i][1] * green + factors[i][2] * other + sums[i]) >>
                        16;
                    return qBound(0, value, 255);
                };
                row[x] = qRgb(part(0), part(1), part(2));
            }
        }
    });
}

void print(QImage &picture, const Sheet &score, const Tone &tone, int from, int to) {
    if (score.notes.isNull())
        return;
    const int ink[]{tone.ink.red(), tone.ink.green(), tone.ink.blue()};
    // Products of two parts from 0 to 255
    const auto times = [](int a, int b) { return (a * b + 127) / 255; };
    std::array<std::array<int, 256>, 3> inked; // what the ink leaves of the ground
    for (size_t k = 0; k < 3; ++k)
        for (int i = 0; i < 256; ++i)
            inked[k][size_t(i)] = tone.dark ? 255 - times(i, ink[k]) : ink[k] + times(255 - ink[k], i);
    // Four pixels at once: most of a score is white, and most of its pictures are empty.
    const auto all = [](const QRgb *pixels, __m128i bits, __m128i wanted) {
        const auto four = _mm_loadu_si128(reinterpret_cast<const __m128i *>(pixels));
        return _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_and_si128(four, bits), wanted)) == 0xffff;
    };
    const auto colours = _mm_set1_epi32(RGB_MASK), alpha = _mm_set1_epi32(int(0xff000000));
    const Rows lines(picture);
    const auto line = [&](int y) {
        const auto out = lines[y];
        const auto in = reinterpret_cast<const QRgb *>(score.notes.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x) {
            if ((in[x] & RGB_MASK) == RGB_MASK) {
                while (x + 5 <= picture.width() && all(in + x + 1, colours, colours))
                    x += 4;
                continue;
            }
            int parts[]{qRed(in[x]), qGreen(in[x]), qBlue(in[x])};
            const int below[]{qRed(out[x]), qGreen(out[x]), qBlue(out[x])};
            const int ends = std::max({parts[0], parts[1], parts[2]}) + //
                             std::min({parts[0], parts[1], parts[2]});
            for (int k = 0; k < 3; ++k)
                parts[k] = tone.dark ? 255 - times(255 - below[k],
                                                   inked[size_t(k)][size_t(parts[k] + 255 - ends)])
                                     : times(below[k], inked[size_t(k)][size_t(parts[k])]);
            out[x] = qRgb(parts[0], parts[1], parts[2]);
        }
        if (score.pictures.isNull())
            return;
        const auto over = reinterpret_cast<const QRgb *>(score.pictures.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x)
            if (const int left = 255 - qAlpha(over[x]); left < 255)
                out[x] = qRgb(qRed(over[x]) + times(qRed(out[x]), left),
                              qGreen(over[x]) + times(qGreen(out[x]), left),
                              qBlue(over[x]) + times(qBlue(out[x]), left));
            else
                while (x + 5 <= picture.width() && all(over + x + 1, alpha, _mm_setzero_si128()))
                    x += 4;
    };
    inParts(qMax(0, from), qMin(to, picture.height()), [&](int first, int last) {
        for (int y = first; y < last; ++y)
            line(y);
    });
}
