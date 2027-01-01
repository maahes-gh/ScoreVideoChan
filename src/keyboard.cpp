// The light of the notes above the piano, see keys.cpp for the piano itself. Lengths are in pixels of
// the room, times are in seconds.
#include "stage.h"
#include <cmath>
#include <emmintrin.h>
#include <numbers>

namespace {
constexpr double reach = 330, spill = 64; // of the light, above and below the edge of the keys
constexpr double lasting = 1.9;           // from the end of a note until its last trace is gone
constexpr double usual = 60;              // percent, the strength for which the effects are made
constexpr int puffSize = 96, puffKinds = 4;

// A number from 0 to 1 that looks random but is always the same.
double chance(int a, int b, int c) {
    quint32 n = quint32(a) * 0x9e3779b1u ^ quint32(b) * 0x85ebca77u ^ quint32(c) * 0xc2b2ae3du;
    n = (n ^ n >> 15) * 0x2c1b3c6du;
    n = (n ^ n >> 12) * 0x297a2d39u;
    return double(n ^ n >> 15) / 4294967296.;
}

// A place between two of the hills, along one direction. Rows and columns of a picture
// share theirs, so it is worth keeping.
struct Slope {
    Slope(double at = 0) : first(int(std::floor(at))) {
        const double t = at - std::floor(at);
        part = t * t * (3 - 2 * t);
    }
    int first;
    double part;
};

// Hills and valleys from 0 to 1 whose tops are about one apart.
double hills(const Slope &x, const Slope &y) {
    static const auto heights = [] {
        std::vector<float> table(65536);
        for (int i = 0; i < int(table.size()); ++i)
            table[size_t(i)] = float(chance(i, 1, 2));
        return table;
    }();
    const auto at = [&, all = heights.data()](int i, int k) {
        return double(all[((x.first + i) & 255) | ((y.first + k) & 255) << 8]);
    };
    const double above = at(0, 0) + (at(1, 0) - at(0, 0)) * x.part;
    const double below = at(0, 1) + (at(1, 1) - at(0, 1)) * x.part;
    return above + (below - above) * y.part;
}

// How loud a note is, 1 for one of the usual loudness (mf).
double force(const Note &note) { return note.loud / 80.; }
} // namespace

// A note is struck hard, rings and stops soon after the key is let go.
double Keyboard::ringing(double since, double over) const {
    if (since < 0)
        return 0;
    const double rise = qMin(1., since / .025), fall = .4 + .6 * std::exp(-since / .35);
    return rise * fall * (over > 0 ? std::exp(-over / .11) : 1);
}

double Keyboard::strength(const Note &note) const {
    if (piano.brighter) // from a glimmer to a flash
        return qBound(.12, .9 * std::pow(force(note), 1.7), 1.6);
    return .55 + .45 * qMin(1., note.loud / 100.);
}

double Keyboard::height(const Note &note) const {
    return piano.taller ? qBound(.25, std::pow(force(note), 1.4), 1.75) : 1;
}

Keyboard::Colour Keyboard::lightOf(const QColor &color) {
    const double parts[]{std::pow(color.redF(), 2.2), std::pow(color.greenF(), 2.2),
                         std::pow(color.blueF(), 2.2)};
    const double most = std::max({parts[0], parts[1], parts[2], .001});
    return {{float(parts[0] / most), float(parts[1] / most), float(parts[2] / most)}};
}

Keyboard::Keyboard(const Piano &p, const QList<Note> &n, Ground &ground, const Room &r)
    : piano(p), notes(n), room(r), white(room.white()), unit(ground.image.width() / room.wide),
      bare(qMax(0., 1 - p.bar / usual)), width(ground.image.width()), accent(ground.accent) {
    auto &image = ground.image;
    top = qRound((room.high - p.rows()) * unit);
    from = qMax(0, top - qRound(reach * unit));
    to = p.solid ? image.height() : qMin(image.height(), top + qRound(spill * unit));
    // One more, because pixels are read four numbers at a time
    light.resize(qsizetype(width) * (to - from) * 3 + 1);
    haze.resize(qsizetype(width / 2 + 1) * ((to - from) / 2 + 1) * 3 + 1);
    for (const auto &note : notes)
        longest = qMax(longest, note.end - note.ms);
    mixColours(0);
    darken(ground);
    placeKeys();
    if (piano.solid)
        paintSolid(ground);
    else
        paintKeys(ground);
    settle(ground);
    makePuffs();
}

// Both hands have the same colour, or they are neighbours on the colour wheel, or the two hues
// of glows that go together.
void Keyboard::mixColours(double turn) {
    keyTurn = turn;
    paints.clear();
    lights.clear();
    int count = 1;
    for (const auto &note : notes)
        count = qMax(count, note.hand + 1);
    const bool colourless = piano.keys && glowOf(piano.colour, accent).chroma < .012;
    for (int i = 0; i < count; ++i) {
        const int hand = piano.hands ? i : 0;
        auto tint = glowOf(piano.colour, accent, hand);
        if (colourless)
            tint = {.82, .05, hueOfGrey - 32. * (hand % 3)};
        const double hue = std::fmod(tint.hue + turn + 720, 360);
        paints.append(colourOf(Tint{.7, qMin(tint.chroma * .95, .13), hue}));
        lights.append(lightOf(colourOf(Tint{.86, tint.chroma * .85, hue})));
    }
}

// Light cannot be seen on white, so a pale ground gets darker towards the keys.
void Keyboard::darken(Ground &ground) const {
    auto &image = ground.image;
    // Without any light there is still the shade that every object throws.
    const double most =
        qBound(.3, std::max({piano.bar, piano.beam, piano.sparks, piano.smoke}) / usual, 1.);
    // Weak light needs less than its share, which keeps pale colours clean.
    const double shaded = std::pow(most, 1.4) * (ground.tone.dark ? .4 : .62);
    // Grey would look like dust on a pale colour, so the shade keeps its hue.
    const auto mean = tintOf(ground.mean);
    const QColor shade = ground.tone.dark || greyness(ground.mean) == 1
                             ? ground.tone.shade
                             : colourOf(Tint{.64, qBound(.045, mean.chroma * 6, .085), mean.hue});
    quint32 noise = 1; // hides steps between neighbouring shades
    for (int y = 0; y < top; ++y) {
        const double part = shaded * std::exp(-std::pow((top - y) / unit / 170, 1.4));
        if (part < .002)
            continue;
        int factors[3];
        for (int k = 0; k < 3; ++k) {
            const double value = (k == 0 ? shade.redF() : k == 1 ? shade.greenF() : shade.blueF());
            factors[k] = qRound(65536 * (1 - part * (1 - value)));
        }
        auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < width; ++x) {
            noise = noise * 1664525 + 1013904223;
            const int grain = int(noise >> 16);
            row[x] = qRgb((qRed(row[x]) * factors[0] + grain) >> 16,
                          (qGreen(row[x]) * factors[1] + grain) >> 16,
                          (qBlue(row[x]) * factors[2] + grain) >> 16);
        }
    }
}

// Smoke is a hill of small hills, so it falls to pieces as it gets thinner.
void Keyboard::makePuffs() {
    puffs.resize(puffSize * puffSize * puffKinds);
    for (int kind = 0, i = 0; kind < puffKinds; ++kind)
        for (int y = 0; y < puffSize; ++y)
            for (int x = 0; x < puffSize; ++x) {
                const double u = (x + .5) / puffSize * 2 - 1, v = (y + .5) / puffSize * 2 - 1;
                const double bent = hills(u * 1.7 + 40 + kind * 9, v * 1.7 + 7) * 1.6;
                const double cloud = .6 * hills(u * 2.6 + bent + kind * 17, v * 1.5 - bent + 30) +
                                     .28 * hills(u * 5.6 - bent + kind * 5, v * 3 + bent + 60) +
                                     .12 * hills(u * 11 + kind * 3, v * 6 + bent * 2 + 90);
                const double inside = qMax(0., 1 - u * u - v * v);
                puffs[i++] = float(inside * inside * (.25 + 1.1 * cloud));
            }
}

QList<Keyboard::Sounding> Keyboard::around(int ms) const {
    QList<Sounding> result;
    const int tail = int(lasting * 1000);
    const auto first = std::ranges::lower_bound(notes, ms - longest - tail, {}, &Note::ms);
    for (auto it = first; it != notes.end() && it->ms <= ms; ++it)
        if (it->end + tail > ms)
            result.append({int(it - notes.begin()), (ms - it->ms) / 1000., (ms - it->end) / 1000.});
    return result;
}

// Adds a round light with a soft edge.
void Keyboard::spot(double x, double y, double radius, const Colour &colour, double power) {
    x *= unit;
    y = y * unit - from;
    radius = qMax(.6, radius * unit);
    if (power < .01)
        return;
    const int left = qMax(0, int(x - radius * 2.4)), right = qMin(width - 1, int(x + radius * 2.4) + 1);
    const int up = qMax(0, int(y - radius * 2.4)), low = qMin(to - from - 1, int(y + radius * 2.4) + 1);
    if (left > right)
        return;
    // A round hill is the product of a hill across and one downwards.
    const auto hill = [radius](double away) { return std::exp(-away * away / (radius * radius)); };
    QVarLengthArray<double, 256> across(right - left + 1);
    for (int column = left; column <= right; ++column)
        across[column - left] = hill(column + .5 - x);
    const auto lit = light.data();
    for (int row = up; row <= low; ++row) {
        auto out = lit + (qsizetype(row) * width + left) * 3;
        const double most = power * hill(row + .5 - y);
        for (const double part : across) {
            const auto value = float(most * part);
            for (int k = 0; k < 3; ++k)
                out[k] += value * colour.part[k];
            out += 3;
        }
    }
}

// The bar along the keys and the beams that rise from it.
void Keyboard::shine(const QList<Sounding> &sounding, double time) {
    const double edge = top / unit, bar = piano.bar / usual, beam = piano.beam / usual;
    QVector<float> glow(width * 3), core(width), rise(width);
    const auto &own = lights.first();
    const auto lit = light.data();
    for (const auto &[index, since, over] : sounding) {
        const auto &note = notes[index];
        const auto &key = keys[size_t(note.key - Note::lowest)];
        const auto &colour = lights[note.hand];
        const double power = ringing(since, over) * strength(note);
        if (power < .01)
            continue;
        for (int x = 0; bar > 0 && x < width; ++x) {
            const double away = ((x + .5) / unit - key.middle) / 58;
            if (std::abs(away) > 3)
                continue;
            const double near = power * std::exp(-away * away);
            for (int k = 0; k < 3; ++k)
                glow[x * 3 + k] += float(near * colour.part[k] * 1.1);
            rise[x] += float(near);
        }
        if (beam <= 0)
            continue;
        spot(key.middle, edge - 3, 15, colour, power * 1.5 * beam);
        const double half = key.width * .46;
        const int left = qMax(0, int((key.middle - half * 3.2) * unit));
        const int right = qMin(width, int((key.middle + half * 3.2) * unit) + 1);
        struct Across { // the beam at a column
            double inner, outer;
            Slope flicker;
        };
        std::vector<Across> beams;
        beams.reserve(size_t(qMax(0, right - left)));
        for (int x = left; x < right; ++x) {
            const double away = std::abs((x + .5) / unit - key.middle) / half;
            beams.push_back({std::exp(-away * away * away), .22 * std::exp(-away * away * .45),
                             (x + .5) / unit / 9 + index * 3});
        }
        // Light travels upwards when the key is struck.
        const double high = (95 + 95 * qMin(1., since / .16)) * height(note);
        const auto row = [&](int y) {
            const double up = edge - (y + .5) / unit;
            const double fades =
                (std::exp(-up / high * 1.5) + .9 * std::exp(-up / 17)) * qMin(1., (reach - up) / 90);
            const double most = power * beam * fades;
            const Slope flicker = up / 46 - time * 3.2;
            auto out = lit + (qsizetype(y - from) * width + left) * 3;
            for (const auto &at : beams) {
                double bright = at.outer;
                if (at.inner > .02)
                    bright += at.inner * (.72 + .56 * hills(at.flicker, flicker));
                const auto value = float(most * bright);
                for (int k = 0; k < 3; ++k)
                    out[k] += value * (.45f + .55f * colour.part[k]);
                out += 3;
            }
        };
        inParts(from, top, [&](int first, int last) {
            for (int y = first; y < last; ++y)
                row(y);
        });
    }
    if (bar <= 0)
        return;
    // The bar is a thin thread of white heat that never stands still.
    QVector<double> offset(width), thick(width), flare(width);
    for (int x = 0; x < width; ++x) {
        const double at = (x + .5) / unit;
        offset[x] = (hills(at / 24, time * .8) - .5) * 3.4;
        thick[x] = 1.2 + 1.3 * hills(at / 11, time * 1.3 + 50) + qMin(1.f, rise[x]) * 1.6;
        core[x] = float(bar * (2.4 + 1.6 * hills(at / 60, time * .7 + 20)));
        const double spike = hills(at / 13, time * 1.6 + 90);
        flare[x] = 1 + 20 * std::pow(spike, 6) + rise[x] * 26 * std::pow(hills(at / 8, time * 5), 2);
        const double calm = bar * (.5 + .7 * hills(at / 130, time * .35 + 130));
        for (int k = 0; k < 3; ++k)
            glow[x * 3 + k] = float(bar * glow[x * 3 + k] + calm * own.part[k]);
    }
    const auto rows = [&, shining = glow.constData()](int first, int last) {
        for (int y = first; y < last; ++y) {
            const double up = edge - (y + .5) / unit, far = std::abs(up);
            const auto wide = float((up > 0 ? .5 : .75) * std::exp(-far / (up > 0 ? 9 : 7)) +
                                    (up > 0 ? .3 : .22) * std::exp(-far / (up > 0 ? 44 : 20)));
            auto out = lit + qsizetype(y - from) * width * 3;
            for (int x = 0; x < width * 3; ++x)
                out[x] += wide * shining[x];
            if (up < -7 || up > 60)
                continue;
            for (int x = 0; x < width; ++x) {
                const double line = (up - 1 - offset[x]) / thick[x];
                double hot = line * line < 9 ? core[x] * std::exp(-line * line) : 0;
                if (up > 0 && up < flare[x] * 2)
                    hot += bar * 1.6 * std::exp(-up / flare[x] * 2.2) * (1 - up / (flare[x] * 2));
                for (int k = 0; k < 3; ++k)
                    out[x * 3 + k] += float(hot) * (.6f + .4f * own.part[k]);
            }
        }
    };
    inParts(from, qMin(to, top + qRound(spill * unit)), rows);
}

// Every note sends up puffs that grow, drift and fall to pieces.
void Keyboard::smoke(const QList<Sounding> &sounding, int first, int last) {
    const double much = piano.smoke / usual, edge = top / unit, half = unit / 2;
    const int columns = width / 2 + 1;
    const auto hazy = haze.data();
    std::vector<int> places; // in the picture of the smoke, by the columns
    for (const auto &[index, since, over] : sounding) {
        const auto &note = notes[index];
        const auto &key = keys[size_t(note.key - Note::lowest)];
        const auto &colour = lights[note.hand];
        const double held = since - qMax(0., over);
        for (int j = 0; j < 40; ++j) {
            const double born = j * .1;
            if (born > since || (j > 2 && born > held))
                break;
            const auto any = [&](int which) { return chance(index, j, which); };
            const double age = since - born, part = age / (1.1 + .7 * any(1));
            if (part >= 1)
                continue;
            const double power = much * strength(note) * (j ? .5 : .75) * qMin(1., age / .07) *
                                 std::pow(1 - part, 1.6) * std::exp(-born / 1.6);
            const double sway = (hills(index * .37 + j * .3, age * 1.1) - .5) * 130 * part;
            const double x = (key.middle + (any(2) - .5) * key.width * .7 + sway) * half;
            const double climb = (150 + 110 * any(3)) * std::sqrt(height(note));
            const double y = (edge - 14 - climb * std::pow(part, .75)) * half - from / 2.;
            const double across = (17 + 46 * part + 10 * any(4)) * half;
            const double high = across * (2.3 - .8 * part), worn = part * .3 + .08;
            const int left = qMax(0, int(x - across)), right = qMin(columns - 1, int(x + across));
            const int up = qMax(first, int(y - high)), low = qMin(last - 1, int(y + high));
            if (up > low)
                continue;
            const float *puff = puffs.constData() + int(any(5) * puffKinds) * puffSize * puffSize;
            const double turned = any(6) < .5 ? -1 : 1;
            float shares[3];
            for (int k = 0; k < 3; ++k)
                shares[k] = .55f + .45f * colour.part[k];
            places.clear();
            for (int column = left; column <= right; ++column) {
                const double u = turned * (column - x) / across;
                places.push_back(qBound(0, int((u + 1) * puffSize / 2), puffSize - 1));
            }
            for (int row = up; row <= low; ++row) {
                const int v = qBound(0, int(((row - y) / high + 1) * puffSize / 2), puffSize - 1);
                auto out = hazy + (qsizetype(row) * columns + left) * 3;
                const auto line = puff + v * puffSize;
                for (const int at : places) {
                    if (const double value = line[at] - worn; value > 0)
                        for (int k = 0; k < 3; ++k)
                            out[k] += float(value * power * 1.75) * shares[k];
                    out += 3;
                }
            }
        }
    }
}

// Sparks fly up, get slower in the air and fall a little.
void Keyboard::sparks(const QList<Sounding> &sounding) {
    const double much = piano.sparks / usual, edge = top / unit;
    for (const auto &[index, since, over] : sounding) {
        const auto &note = notes[index];
        const auto &key = keys[size_t(note.key - Note::lowest)];
        const auto &colour = lights[note.hand];
        const double held = since - qMax(0., over);
        const int burst = qRound((4 + 10 * strength(note)) * much), most = burst + int(40 * much);
        for (int j = 0; j < most; ++j) {
            const auto any = [&](int which) { return chance(index, j, which + 20); };
            const double born = j < burst ? .06 * any(0) : .1 + (j - burst) * .11 / much;
            if (j >= burst && born > held)
                break;
            const double age = since - born, life = .4 + .8 * any(1);
            if (age <= 0 || age >= life)
                continue;
            const double vx = (any(2) - .5) * 260;
            const double vy = (210 + 430 * std::pow(any(3), 1.6)) * std::sqrt(height(note));
            const double size = 1.1 + 2.6 * std::pow(any(4), 3), start = (any(5) - .5) * key.width * .8;
            const double fade = std::pow(1 - age / life, .8) * (.75 + .25 * std::sin(age * 45 + j));
            constexpr double air = 2.3;
            for (int step = 0; step < 6; ++step) { // the head and its tail
                const double t = age - step * .0065;
                if (t <= 0)
                    break;
                const double gone = (1 - std::exp(-air * t)) / air;
                const double wind = (hills(index + j * .7, t * 1.8) - .5) * 60 * t;
                spot(key.middle + start + vx * gone + wind, edge - 2 - vy * gone + 85 * t * t,
                     size * (1 - step * .12), colour, 2.6 * fade * (1 - step * .15));
            }
        }
    }
}

// Dust that floats in the light, whether anything sounds or not.
void Keyboard::motes(double time) {
    const int count = qRound(30 * piano.sparks / usual);
    for (int i = 0; i < count; ++i) {
        const double turn = time / (6 + 8 * chance(i, 1, 50)) + chance(i, 2, 50);
        const int cycle = int(turn);
        const double part = turn - cycle;
        const auto any = [&](int which) { return chance(i, cycle, which + 60); };
        const double sway = (hills(i * 3.7, time * .22) - .5) * 90;
        const double shimmer = .6 + .4 * std::sin(time * (2 + 3 * any(1)) + i);
        spot(any(2) * room.wide + sway, top / unit - 12 - part * (120 + 180 * any(3)), .8 + .9 * any(4),
             lights[i % lights.size()], 1.1 * std::sin(part * std::numbers::pi) * shimmer);
    }
}

void Keyboard::paint(QImage &image, const QImage &behind, const Tone &tone, const Sheet &score, int ms,
                     int scoreMs, double turn) {
    if (turn != keyTurn)
        mixColours(turn);
    const auto sounding = around(scoreMs - piano.shift);
    const auto held = heldBy(sounding);
    // The keys, the smoke and the light have a picture each and do not need to wait for
    // the others.
    each(3, 3, [&](int part) {
        if (part == 2)
            press(image, held);
        if (part == 1 && piano.smoke) {
            haze.fill(0);
            inParts(0, (to - from) / 2 + 1, [&](int first, int last) { smoke(sounding, first, last); });
        }
        if (part)
            return;
        inParts(from, to, [&, lit = light.data()](int first, int last) {
            std::fill(lit + qsizetype(first - from) * width * 3, lit + qsizetype(last - from) * width * 3,
                      0.f);
        });
        shine(sounding, ms / 1000.);
        if (piano.solid) {
            sink(held);
            illuminate(sounding);
        }
        if (piano.sparks) {
            sparks(sounding);
            motes(ms / 1000.);
        }
    });
    // Much light turns every colour to white, as in a photograph.
    constexpr int steps = 512, bright = 6 * steps;
    static const auto dims = [] {
        std::array<int, bright + 1> table;
        for (int i = 0; i <= bright; ++i)
            table[size_t(i)] = qRound(65536 * std::exp(-double(i) / steps));
        table[bright] = 0;
        return table;
    }();
    const int columns = width / 2 + 1;
    const auto pixels = image.bits(); // makes a copy if needed, before there are helpers
    const auto rows = [&](int first, int last) {
        std::vector<float> veil(size_t(columns) * 4);
        for (int y = first; y < last; ++y) {
            auto out = reinterpret_cast<QRgb *>(pixels + y * image.bytesPerLine());
            if (y < top) // the score is printed again on top of the light
                std::memcpy(out, behind.constScanLine(y), size_t(width) * sizeof(QRgb));
            if (piano.smoke) {
                const double at = qMax(0., (y - from) / 2. - .25);
                const int upper = int(at), lower = qMin(upper + 1, (to - from) / 2);
                const auto share = _mm_set1_ps(float(at - upper));
                const float *above = haze.constData() + qsizetype(upper) * columns * 3;
                const float *below = haze.constData() + qsizetype(lower) * columns * 3;
                for (int i = 0; i < columns; ++i) {
                    const auto a = _mm_loadu_ps(above + i * 3), b = _mm_loadu_ps(below + i * 3);
                    _mm_storeu_ps(&veil[size_t(i) * 4],
                                  _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), share)));
                }
            }
            const float *in = light.constData() + qsizetype(y - from) * width * 3;
            for (int x = 0; x < width; ++x, in += 3) {
                auto sum = _mm_loadu_ps(in); // red, green, blue and something else
                if (piano.smoke) {
                    const int left = x / 2, right = qMin(left + 1, columns - 1);
                    auto smoky = _mm_loadu_ps(&veil[size_t(left) * 4]);
                    if (x & 1)
                        smoky = _mm_mul_ps(_mm_add_ps(smoky, _mm_loadu_ps(&veil[size_t(right) * 4])),
                                           _mm_set1_ps(.5f));
                    sum = _mm_add_ps(sum, smoky);
                }
                sum = _mm_add_ps(_mm_mul_ps(sum, _mm_set1_ps(steps)), _mm_set1_ps(.5f));
                const auto step = _mm_cvttps_epi32(_mm_min_ps(sum, _mm_set1_ps(bright)));
                if ((_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(step, _mm_setzero_si128()))) & 7) ==
                    7)
                    continue; // no light
                alignas(16) int at[4];
                _mm_store_si128(reinterpret_cast<__m128i *>(at), step);
                const auto lit = [](int part, int left) {
                    return 255 - (((255 - part) * left + 32768) >> 16);
                };
                const QRgb dark = out[x];
                out[x] =
                    qRgb(lit(qRed(dark), dims[size_t(at[0])]), lit(qGreen(dark), dims[size_t(at[1])]),
                         lit(qBlue(dark), dims[size_t(at[2])]));
            }
        }
    };
    inParts(from, to, rows);
    print(image, score, tone, from, top);
}
