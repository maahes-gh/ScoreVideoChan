// The piano below the score and the light of its notes. Lengths are in pixels of
// a picture that is 1920 wide, times are in seconds.
#include "stage.h"
#include <cmath>
#include <numbers>

namespace {
constexpr double reach = 330, spill = 64; // of the light, above and below the edge of the keys
constexpr double lasting = 1.9;           // from the end of a note until its last trace is gone
constexpr double settled = 34;            // below the edge of the keys, see settle
constexpr double usual = 60;              // percent, the strength for which the effects are made
constexpr int puffSize = 96, puffKinds = 4;
constexpr double white = 1920 / 52., blackPart = .66; // width of a white key, length of a black one

// A number from 0 to 1 that looks random but is always the same.
double chance(int a, int b, int c) {
    quint32 n = quint32(a) * 0x9e3779b1u ^ quint32(b) * 0x85ebca77u ^ quint32(c) * 0xc2b2ae3du;
    n = (n ^ n >> 15) * 0x2c1b3c6du;
    n = (n ^ n >> 12) * 0x297a2d39u;
    return double(n ^ n >> 15) / 4294967296.;
}

// Hills and valleys from 0 to 1 whose tops are about one apart.
double hills(double x, double y) {
    static const auto heights = [] {
        QVector<float> table(65536);
        for (int i = 0; i < table.size(); ++i)
            table[i] = float(chance(i, 1, 2));
        return table;
    }();
    const double left = std::floor(x), up = std::floor(y);
    const int column = int(left), row = int(up);
    const auto at = [&](int i, int k) {
        return double(heights[((column + i) & 255) | ((row + k) & 255) << 8]);
    };
    const auto eased = [](double t) { return t * t * (3 - 2 * t); };
    const double u = eased(x - left), v = eased(y - up);
    const double above = at(0, 0) + (at(1, 0) - at(0, 0)) * u;
    const double below = at(0, 1) + (at(1, 1) - at(0, 1)) * u;
    return above + (below - above) * v;
}

QColor mixed(const QColor &a, const QColor &b, double part) {
    const auto mix = [part](int x, int y) { return qBound(0, qRound(x + (y - x) * part), 255); };
    return {mix(a.red(), b.red()), mix(a.green(), b.green()), mix(a.blue(), b.blue())};
}

// A note is struck hard, rings and stops soon after the key is let go.
double ringing(double since, double over) {
    if (since < 0)
        return 0;
    const double rise = qMin(1., since / .025), fall = .4 + .6 * std::exp(-since / .35);
    return rise * fall * (over > 0 ? std::exp(-over / .11) : 1);
}

// How loud a note is, 1 for one of the usual loudness (mf).
double force(const Note &note) { return note.loud / 80.; }
} // namespace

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

Keyboard::Keyboard(const Piano &p, const QList<Note> &n, Ground &ground)
    : piano(p), notes(n), unit(ground.image.width() / 1920.), bare(qMax(0., 1 - p.bar / usual)),
      width(ground.image.width()), accent(ground.accent) {
    auto &image = ground.image;
    top = qRound((1080 - p.rows()) * unit);
    from = qMax(0, top - qRound(reach * unit));
    to = qMin(image.height(), top + qRound(spill * unit));
    light.resize(qsizetype(width) * (to - from) * 3);
    haze.resize(qsizetype(width / 2 + 1) * ((to - from) / 2 + 1) * 3);
    for (const auto &note : notes)
        longest = qMax(longest, note.end - note.ms);
    mixColours(0);
    darken(ground);
    placeKeys();
    paintKeys(ground);
    settle(ground);
    makePuffs();
}

// The hands are neighbours on the colour wheel.
void Keyboard::mixColours(double turn) {
    keyTurn = turn;
    paints.clear();
    lights.clear();
    int hands = 1;
    for (const auto &note : notes)
        hands = qMax(hands, note.hand + 1);
    auto tint = tintOf(accent);
    if (const auto &glow = glows[size_t(qBound(0, piano.colour, Piano::colours - 1))]; piano.colour)
        tint = {.82, glow.chroma, glow.hue};
    if (piano.keys && tint.chroma < .012) // white light
        tint = {.82, .05, hueOfGrey};
    for (int hand = 0; hand < hands; ++hand) {
        const double hue = std::fmod(tint.hue + turn + 720 - 32 * (hand % 3), 360);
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
    const QColor shade = ground.tone.shade;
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

void Keyboard::placeKeys() {
    // The black ones do not sit in the middle between the white ones.
    static const QHash<int, double> aside{{1, -.12}, {3, .12}, {6, -.15}, {8, 0}, {10, .15}};
    const double height = piano.rows(), edge = 1080 - height, deep = height * blackPart;
    for (int key = 0, place = 0; key < 88; ++key) {
        const int step = (key + Note::lowest) % 12;
        auto &k = keys[size_t(key)];
        k.black = aside.contains(step);
        k.width = k.black ? white * .62 : white;
        k.middle = k.black ? (place + aside[step]) * white : (place++ + .5) * white;
        QPainterPath shape;
        if (k.black)
            shape.addRoundedRect(QRectF(k.middle - k.width / 2, edge - 6, k.width, deep + 6), 2.5, 2.5);
        else
            shape.addRect(QRectF(k.middle - white / 2, edge, white, height));
        k.shape = shape;
    }
    for (size_t key = 0; key < keys.size(); ++key)
        for (size_t other : {key - 1, key + 1})
            if (!keys[key].black && other < keys.size() && keys[other].black)
                keys[key].shape -= keys[other].shape;
}

void Keyboard::paintKeys(Ground &ground) const {
    const double height = piano.rows(), edge = 1080 - height, deep = height * blackPart;
    QPainter painter(&ground.image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(unit, unit);
    painter.setClipRect(QRectF(0, edge, 1920, height));
    const auto cast = tintOf(ground.tone.dark ? ground.accent : ground.tone.paper);
    // White light on a grey ground leaves the keys without a colour, too.
    const bool colourless =
        ground.tone.dark && piano.colour == 1 && tintOf(ground.tone.paper).chroma < .008;
    const double body = ground.tone.dark ? .86 : .985;
    const double colour = colourless ? 0 : ground.tone.dark ? .022 : .008;
    const auto tinted = [&](double lightness, double more = 1) {
        return colourOf(Tint{lightness, colour * more, cast.hue});
    };
    QLinearGradient ivory(0, edge, 0, 1080);
    ivory.setColorAt(0, tinted(body - .1));
    ivory.setColorAt(.09, tinted(body));
    ivory.setColorAt(.6, tinted(body - .01));
    ivory.setColorAt(1, tinted(body - .27));
    painter.fillRect(QRectF(0, edge, 1920, height), ivory);
    for (int i = 1; i < 52; ++i) {
        painter.fillRect(QRectF(i * white - .75, edge, 1.5, height), tinted(.2, 1.5));
        painter.fillRect(QRectF(i * white + .75, edge, 1.2, height), QColor(255, 255, 255, 90));
    }
    painter.setPen(Qt::NoPen);
    for (const auto &key : keys) {
        if (!key.black)
            continue;
        const QRectF box(key.middle - key.width / 2, edge, key.width, deep);
        QLinearGradient shadow(box.right(), 0, box.right() + 9, 0);
        shadow.setColorAt(0, QColor(0, 0, 0, 80));
        shadow.setColorAt(1, Qt::transparent);
        painter.fillRect(QRectF(box.right(), edge, 9, deep - 2), shadow);
        QLinearGradient below(0, box.bottom(), 0, box.bottom() + 7);
        below.setColorAt(0, QColor(0, 0, 0, 90));
        below.setColorAt(1, Qt::transparent);
        painter.fillRect(QRectF(box.left(), box.bottom(), key.width, 7), below);
        painter.setBrush(tinted(.13, 1.5));
        painter.drawPath(key.shape);
        // The upper face, and the front that slopes towards the player
        QLinearGradient face(0, edge, 0, box.bottom());
        face.setColorAt(0, tinted(.2, 1.6));
        face.setColorAt(1, tinted(.27, 1.6));
        painter.setBrush(face);
        painter.drawRoundedRect(box.adjusted(3, -6, -3, -deep * .11), 2, 2);
        QLinearGradient front(0, box.bottom() - deep * .1, 0, box.bottom());
        front.setColorAt(0, tinted(.42, 1.6));
        front.setColorAt(1, tinted(.24, 1.6));
        painter.setBrush(front);
        painter.drawRoundedRect(
            QRectF(box.left() + 3, box.bottom() - deep * .1, key.width - 6, deep * .085), 2, 2);
    }
    // The room is darker towards its sides.
    for (const bool left : {true, false}) {
        QLinearGradient side(left ? 0 : 1920, 0, left ? 620 : 1300, 0);
        side.setColorAt(0, QColor(0, 0, 0, ground.tone.dark ? 110 : 52));
        side.setColorAt(1, Qt::transparent);
        painter.fillRect(QRectF(left ? 0 : 1300, edge, 620, height), side);
    }
}

// The bar of light hides where the keys end. The weaker it is, the more of the ground
// lies over their upper ends, or they would look cut out.
void Keyboard::settle(Ground &ground) const {
    auto &image = ground.image;
    const int deep = qRound(settled * unit);
    for (int y = 0; top > 0 && bare > 0 && y < deep; ++y) {
        const double left = 1 - (y + .5) / deep;
        const int share = qRound(256 * bare * .7 * left * left);
        const auto above = reinterpret_cast<const QRgb *>(image.constScanLine(top - 1));
        auto row = reinterpret_cast<QRgb *>(image.scanLine(top + y));
        const auto mix = [share](int key, int wall) { return key + (wall - key) * share / 256; };
        for (int x = 0; x < width; ++x)
            row[x] = qRgb(mix(qRed(row[x]), qRed(above[x])), mix(qGreen(row[x]), qGreen(above[x])),
                          mix(qBlue(row[x]), qBlue(above[x])));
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

void Keyboard::press(QImage &image, const QList<Sounding> &sounding) const {
    std::array<double, 88> down{};
    std::array<int, 88> hands{};
    for (const auto &[index, since, over] : sounding) {
        const auto &note = notes[index];
        const double level = qMin(1., (since + .012) / .035) * (over > 0 ? qMax(0., 1 - over / .11) : 1);
        const auto key = size_t(note.key - Note::lowest);
        if (level > 0 && level >= down[key]) {
            down[key] = level;
            hands[key] = note.hand;
        }
    }
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(unit, unit);
    painter.setPen(Qt::NoPen);
    const double edge = top / unit;
    painter.setClipRect(QRectF(0, edge, 1920, 1080 - edge));
    for (size_t i = 0; i < keys.size(); ++i) {
        if (!(down[i] > 0))
            continue;
        const auto &key = keys[i];
        const auto paint = paints[hands[i]];
        const double end = key.shape.boundingRect().bottom();
        QLinearGradient fill(0, edge, 0, end);
        auto far = mixed(paint, Qt::white, key.black ? .45 : .8);
        far.setAlphaF(float(1 - bare * .7)); // see settle
        fill.setColorAt(0, far);
        fill.setColorAt(.35, mixed(paint, Qt::white, key.black ? .05 : .3));
        fill.setColorAt(1, mixed(paint, Qt::black, key.black ? .3 : .22));
        painter.setOpacity(down[i]);
        painter.setBrush(fill);
        painter.drawPath(key.shape);
        if (key.black) // the front is lower and catches less light
            painter.fillRect(QRectF(key.middle - key.width / 2 + 3, end - 6, key.width - 6, 4),
                             mixed(paint, Qt::black, .55));
        else // it has sunk between its neighbours
            for (const double side : {-1., 1.}) {
                const double x = key.middle + side * key.width / 2;
                QLinearGradient shadow(x, 0, x - side * 7, 0);
                shadow.setColorAt(0, QColor(0, 0, 0, 95));
                shadow.setColorAt(1, Qt::transparent);
                painter.setBrush(shadow);
                painter.drawPath(key.shape);
            }
    }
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
    for (int row = up; row <= low; ++row) {
        auto out = light.data() + (qsizetype(row) * width + left) * 3;
        const double dy = (row + .5 - y) / radius;
        for (int column = left; column <= right; ++column, out += 3) {
            const double dx = (column + .5 - x) / radius;
            const auto value = float(power * std::exp(-(dx * dx + dy * dy)));
            for (int k = 0; k < 3; ++k)
                out[k] += value * colour.part[k];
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
        QVector<double> inner(qMax(0, right - left)), outer(inner.size());
        for (int x = left; x < right; ++x) {
            const double away = std::abs((x + .5) / unit - key.middle) / half;
            inner[x - left] = std::exp(-away * away * away);
            outer[x - left] = .22 * std::exp(-away * away * .45);
        }
        // Light travels upwards when the key is struck.
        const double high = (95 + 95 * qMin(1., since / .16)) * height(note);
        const auto row = [&](int y) {
            const double up = edge - (y + .5) / unit;
            const double fades =
                (std::exp(-up / high * 1.5) + .9 * std::exp(-up / 17)) * qMin(1., (reach - up) / 90);
            auto out = lit + (qsizetype(y - from) * width + left) * 3;
            for (int x = left; x < right; ++x, out += 3) {
                double bright = outer[x - left];
                if (const double middle = inner[x - left]; middle > .02)
                    bright += middle *
                              (.72 + .56 * hills((x + .5) / unit / 9 + index * 3, up / 46 - time * 3.2));
                const auto value = float(power * beam * fades * bright);
                for (int k = 0; k < 3; ++k)
                    out[k] += value * (.45f + .55f * colour.part[k]);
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
    const auto rows = [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const double up = edge - (y + .5) / unit, far = std::abs(up);
            const auto wide = float((up > 0 ? .5 : .75) * std::exp(-far / (up > 0 ? 9 : 7)) +
                                    (up > 0 ? .3 : .22) * std::exp(-far / (up > 0 ? 44 : 20)));
            auto out = lit + qsizetype(y - from) * width * 3;
            for (int x = 0; x < width * 3; ++x)
                out[x] += wide * glow[x];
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
    inParts(from, to, rows);
}

// Every note sends up puffs that grow, drift and fall to pieces.
void Keyboard::smoke(const QList<Sounding> &sounding) {
    const double much = piano.smoke / usual, edge = top / unit, half = unit / 2;
    const int columns = width / 2 + 1, rows = (to - from) / 2 + 1;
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
            const int up = qMax(0, int(y - high)), low = qMin(rows - 1, int(y + high));
            const float *puff = puffs.constData() + int(any(5) * puffKinds) * puffSize * puffSize;
            const double turned = any(6) < .5 ? -1 : 1;
            for (int row = up; row <= low; ++row) {
                const int v = qBound(0, int(((row - y) / high + 1) * puffSize / 2), puffSize - 1);
                auto out = haze.data() + (qsizetype(row) * columns + left) * 3;
                for (int column = left; column <= right; ++column, out += 3) {
                    const double u = turned * (column - x) / across;
                    const int at = qBound(0, int((u + 1) * puffSize / 2), puffSize - 1);
                    const double value = puff[v * puffSize + at] - worn;
                    if (value <= 0)
                        continue;
                    for (int k = 0; k < 3; ++k)
                        out[k] += float(value * power * 1.75) * (.55f + .45f * colour.part[k]);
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
        spot(any(2) * 1920 + sway, top / unit - 12 - part * (120 + 180 * any(3)), .8 + .9 * any(4),
             lights[i % lights.size()], 1.1 * std::sin(part * std::numbers::pi) * shimmer);
    }
}

void Keyboard::paint(QImage &image, const Ground &ground, const Sheet &score, int ms, int scoreMs,
                     double turn) {
    if (turn != keyTurn)
        mixColours(turn);
    const auto sounding = around(scoreMs - piano.shift);
    press(image, sounding);
    light.fill(0);
    haze.fill(0);
    shine(sounding, ms / 1000.);
    if (piano.smoke)
        smoke(sounding);
    if (piano.sparks) {
        sparks(sounding);
        motes(ms / 1000.);
    }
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
        QVector<float> veil(columns * 3);
        for (int y = first; y < last; ++y) {
            auto out = reinterpret_cast<QRgb *>(pixels + y * image.bytesPerLine());
            if (y < top) // the score is printed again on top of the light
                std::memcpy(out, ground.image.constScanLine(y), size_t(width) * sizeof(QRgb));
            const double at = qMax(0., (y - from) / 2. - .25);
            const int upper = int(at), lower = qMin(upper + 1, (to - from) / 2);
            const auto share = float(at - upper);
            const float *above = haze.constData() + qsizetype(upper) * columns * 3;
            const float *below = haze.constData() + qsizetype(lower) * columns * 3;
            for (int i = 0; i < columns * 3; ++i)
                veil[i] = above[i] + (below[i] - above[i]) * share;
            const float *in = light.constData() + qsizetype(y - from) * width * 3;
            for (int x = 0; x < width; ++x, in += 3) {
                const int left = x / 2, right = qMin(left + 1, columns - 1);
                int dim[3];
                for (int k = 0; k < 3; ++k) {
                    const float a = veil[left * 3 + k], b = veil[right * 3 + k];
                    const float sum = in[k] + (x & 1 ? (a + b) / 2 : a);
                    dim[k] = dims[size_t(qMin(int(sum * steps + .5f), bright))];
                }
                if ((dim[0] & dim[1] & dim[2]) == 65536)
                    continue;
                const auto lit = [](int part, int left) {
                    return 255 - (((255 - part) * left + 32768) >> 16);
                };
                out[x] = qRgb(lit(qRed(out[x]), dim[0]), lit(qGreen(out[x]), dim[1]),
                              lit(qBlue(out[x]), dim[2]));
            }
        }
    };
    inParts(from, to, rows);
    print(image, score, ground.tone, from, top);
}
