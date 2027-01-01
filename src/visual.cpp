#include "visual.h"
#include "pace.h"
#include <cmath>
#include <numbers>

namespace {
constexpr double tau = 2 * std::numbers::pi;
constexpr double sparkling = 1.1, rippling = 2.6, twinkling = 2.4, bursting = 1.9; // seconds

// A number from 0 to 1 that looks random but is always the same.
double chance(int a, int b, int c) {
    quint32 n = quint32(a) * 0x9e3779b1u ^ quint32(b) * 0x85ebca77u ^ quint32(c) * 0xc2b2ae3du;
    n = (n ^ n >> 15) * 0x2c1b3c6du;
    n = (n ^ n >> 12) * 0x297a2d39u;
    return double(n ^ n >> 15) / 4294967296.;
}
double loudOf(const Note &note) { return qBound(.35, note.loud / 90., 1.3); }
double part(double value, double from, double to) { return qBound(0., (value - from) / (to - from), 1.); }
// How far the light of a note that was struck is still there
double flash(double since) { return since < 0 ? 0 : std::exp(-since / .32); }
} // namespace

const QList<VisualKind> &visuals() {
    using enum VisualKind::Uses;
    static const QList<VisualKind> all{
        {"使わない", "None", "", "", "音を図形で表示しません。", "The notes are not shown as shapes.", 0},
        {"流れ落ちる帯", "Falling bars", "帯", "Bars",
         "音の長さの帯が上から落ち、鍵盤に届いたときに鳴ります。どの音を弾くかが分かりやすい定番です。",
         "Bars as long as their notes fall onto the keys. The classic that shows what to play.",
         Width | Round | Lead | Surface},
        {"光る帯", "Glowing bars", "帯", "Bars",
         "落ちてくる帯が柔らかく光り、鍵盤に届くと細かい粒が上へ舞います。",
         "The falling bars glow softly, and fine sparks fly up where they meet the keys.",
         Width | Round | Lead | Surface},
        {"縁取りの帯", "Outlined bars", "帯", "Bars",
         "中が透けたガラスのような帯です。縁だけが光り、背景がよく見えます。",
         "Bars like glass: only their edges shine, and the background stays in sight.",
         Width | Round | Lead | Surface},
        {"立ちのぼる帯", "Rising bars", "帯", "Bars",
         "弾いた音が鍵盤から帯になって伸び、上へ昇って消えます。",
         "What is played grows out of the keys as a bar, rises and fades.",
         Width | Round | Lead | Surface},
        {"ピアノロール", "Piano roll", "帯", "Bars",
         "帯が右から左へ流れます。高い音ほど上に並び、旋律の形が見えます。",
         "The bars run from right to left, high notes above low ones, so the tune has a shape.",
         Width | Round | Lead | Surface},
        {"波紋", "Ripples", "光と図形", "Light and shapes",
         "しずくが落ち、音が鳴ると水面に波紋が広がります。静かな曲に合います。",
         "A drop falls, and a ripple spreads on the water as the note sounds. For quiet pieces.", 0},
        {"星と光の柱", "Stars and beams", "光と図形", "Light and shapes",
         "鍵盤から淡い光の柱が立ち、音の高さに星がまたたきます。",
         "Pale beams rise from the keys, and stars twinkle above them.", 0},
        {"星座", "Constellation", "光と図形", "Light and shapes",
         "音が星になって流れ、次の音と線で結ばれます。",
         "The notes become stars that drift away, each joined to the next by a line.", 0},
        {"花火", "Fireworks", "光と図形", "Light and shapes",
         "光の玉が昇り、音が鳴る瞬間に開きます。はなやかな曲に合います。",
         "A light climbs and opens at the moment of the note. For brilliant pieces.", 0},
        {"五度の輪", "Circle of fifths", "光と図形", "Light and shapes",
         "12の音を五度圏の順に並べた輪です。鳴っている音が結ばれ、和音の形が見えます。",
         "The twelve notes in the order of the circle of fifths. Those that sound are joined, which "
         "shows the shape of a chord.",
         0}};
    return all;
}

const std::array<KeyPlace, 88> &keyPlaces() {
    static const auto places = [] {
        constexpr double white = 1920 / 52.;
        // The black ones do not sit in the middle between the white ones.
        constexpr std::array<double, 12> aside{2, -.12, 2, .12, 2, 2, -.15, 2, 0, 2, .15, 2};
        std::array<KeyPlace, 88> all{};
        for (int key = 0, place = 0; key < 88; ++key) {
            const double shift = aside[size_t(key + Note::lowest) % 12];
            const bool black = shift < 1;
            all[size_t(key)] = black ? KeyPlace{(place + shift) * white, white * .62, true}
                                     : KeyPlace{(place + .5) * white, white, false};
            place += !black;
        }
        return all;
    }();
    return places;
}
// What goes with the movement of a kind and can be seen on its ground
static Finish::Kind finishOf(const Visual &visual, bool dark) {
    if (visual.finish)
        return Finish::Kind(visual.finish);
    switch (visual.kind) {
    case 2:
    case 4:
        return dark ? Finish::Light : Finish::Wash;
    case 3:
        return Finish::Glass;
    case 5:
        return dark ? Finish::Satin : Finish::Wash;
    default:
        return Finish::Satin;
    }
}
static const KeyPlace &placeOf(const Note &note) { return keyPlaces()[size_t(note.key - Note::lowest)]; }

Visualizer::Visualizer(const Visual &v, const Piano &p, const QList<Note> &n, const Music &music,
                       const Ground &ground, int upper, int lower)
    : visual(v), piano(p), notes(n), bars(music.bars), accent(ground.accent), tone(ground.tone),
      unit(ground.image.width() / 1920.), top(upper), bottom(lower),
      works(std::make_unique<BarPainter>(finishOf(visual, tone.dark), tone, unit, visual.round / 100.,
                                         visual.glow / 50.)) {
    ends.reserve(notes.size());
    for (const auto &note : notes)
        ends.append(qMax(note.end, ends.isEmpty() ? 0 : ends.last()));
    if (!notes.isEmpty()) {
        const auto [low, high] = std::ranges::minmax(notes, {}, &Note::key);
        // At least two octaves, so that a few notes do not fill everything.
        const int spare = qMax(2, (24 - (high.key - low.key) + 1) / 2);
        lowest = low.key - spare;
        highest = high.key + spare;
    }
    mixColours(0);
}

void Visualizer::mixColours(double turn) {
    keyTurn = turn;
    paints.clear();
    spots.clear();
    int count = 1;
    for (const auto &note : notes)
        count = qMax(count, note.hand + 1);
    QList<Tint> tints;
    QList<double> shades;
    for (int i = 0; i < count; ++i) {
        const auto tint = glowOf(piano.colour, accent, piano.hands ? i : 0);
        const double hue = std::fmod(tint.hue + turn + 720, 360);
        // The left hand is darker as well, because to some eyes the two hues look the same.
        const double darker = piano.hands && i % 2 ? .12 : 0;
        tints.append({tint.light, qMin(tint.chroma * 1.25, .115), hue});
        shades.append(darker);
        const auto mix = [&](double light, double chroma) {
            return colourOf(Tint{light - darker, qMin(tint.chroma * 1.25, chroma), hue});
        };
        if (tone.dark) // light on a dark ground, colour on a pale one
            paints.append({mix(.76, .115), mix(.64, .12), mix(.91, .07), mix(.72, .13)});
        else
            paints.append({mix(.75, .105), mix(.62, .115), mix(.66, .14), mix(.8, .11)});
    }
    works->mixColours(tints, shades);
}

// Those of which something is heard between two times, in the order of their beginnings.
QList<Visualizer::Moment> Visualizer::between(double from, double to) const {
    QList<Moment> result;
    const auto first = std::ranges::lower_bound(ends, int(std::floor(from)));
    for (auto i = first - ends.begin(); i < notes.size() && notes[i].ms <= to; ++i)
        if (notes[i].end >= from)
            result.append({int(i), 0, 0});
    return result;
}

QColor Visualizer::lineColour(double strength) const {
    auto colour = tone.dark ? QColor(Qt::white) : colourOf(Tint{.45, .03, tintOf(accent).hue});
    colour.setAlphaF(float(qBound(0., visual.lines / 100. * strength, 1.)));
    return colour;
}

// A round light with a soft edge. On a dark ground it is added to what is there.
const QImage &Visualizer::spotOf(int hand, double radius) {
    // Few sizes are enough, and they are only as far apart as nobody sees.
    const int size = qMax(1, qRound(8 * std::log2(qMax(1., radius))));
    auto &image = spots[quint64(hand) << 32 | quint64(size)];
    if (!image.isNull())
        return image;
    const double wide = std::exp2(size / 8.);
    const int side = 2 * qCeil(wide * 2.1) + 1;
    image = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
    // A small one is a grain of colour where light cannot be seen.
    const bool grain = !tone.dark && radius < 7 * unit;
    const auto colour = (grain ? paints[hand].bright : paints[hand].light).rgb();
    const double middle = side / 2., edge = std::exp(-2.1 * 2.1);
    for (int y = 0; y < side; ++y) {
        auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < side; ++x) {
            const double far = std::hypot(x + .5 - middle, y + .5 - middle) / wide;
            const double value = qMax(0., std::exp(-far * far) - edge);
            row[x] =
                qPremultiply(qRgba(qRed(colour), qGreen(colour), qBlue(colour), qRound(255 * value)));
        }
    }
    return image;
}

void Visualizer::spot(double x, double y, double radius, int hand, double power) {
    if (power < .01 || radius * unit < .3)
        return;
    const double small = qMin(1., radius * unit); // less than a pixel gets weaker instead
    const auto &image = spotOf(hand, radius * unit);
    painter->setCompositionMode(tone.dark ? QPainter::CompositionMode_Plus
                                          : QPainter::CompositionMode_SourceOver);
    for (; power > .01; power -= 1) { // as far as the painter can go at once
        painter->setOpacity(qMin(1., power * small));
        painter->drawImage(
            QPoint(qRound(x * unit - image.width() / 2.), qRound(y * unit - image.height() / 2.)), image);
    }
    painter->setOpacity(1);
    painter->setCompositionMode(QPainter::CompositionMode_SourceOver);
}

void Visualizer::ring(QPointF middle, double across, double down, double line, QColor colour) {
    const double x = middle.x() * unit, y = middle.y() * unit, half = line * unit / 2 + .5;
    const double wide = across * unit, high = down * unit;
    const int alpha = qRound(256 * colour.alphaF());
    if (wide < 1 || high < 1 || alpha < 1)
        return;
    const int red = colour.red(), green = colour.green(), blue = colour.blue();
    const double farWide = wide + half + 1, farHigh = high + half + 1;
    const double nearWide = wide - half - 1, nearHigh = high - half - 1;
    const int first = qMax(qRound(top * unit), qFloor(y - farHigh));
    const int last = qMin(qRound(bottom * unit) - 1, qCeil(y + farHigh));
    for (int row = first; row <= last; ++row) {
        const double dy = row + .5 - y, rest = 1 - dy * dy / (farHigh * farHigh);
        if (rest <= 0)
            continue;
        const double outer = farWide * std::sqrt(rest);
        const double hole = nearHigh > 0 && nearWide > 0 ? 1 - dy * dy / (nearHigh * nearHigh) : 0;
        const double inner = hole > 0 ? nearWide * std::sqrt(hole) : 0;
        auto pixels = (*canvas)[row];
        const double upward = dy / (high * high), share = dy * upward;
        const auto run = [&](double from, double to) {
            const int end = qMin(columns - 1, qCeil(to));
            for (int column = qMax(0, qFloor(from)); column <= end; ++column) {
                // How far the pixel is from the ellipse, by the slope of its equation
                const double dx = column + .5 - x, sideward = dx / (wide * wide);
                const double value = std::sqrt(dx * sideward + share);
                const double slope = std::sqrt(sideward * sideward + upward * upward) / value;
                const double cover = half - qAbs(value - 1) / slope;
                if (!(cover > 0))
                    continue;
                const int now = int(alpha * qMin(1., cover));
                const auto old = pixels[column];
                const auto mix = [now](int a, int b) { return a + ((b - a) * now >> 8); };
                pixels[column] =
                    qRgb(mix(qRed(old), red), mix(qGreen(old), green), mix(qBlue(old), blue));
            }
        };
        if (inner > 1) {
            run(x - outer, x - inner);
            run(qMax(x + inner, std::floor(x - inner) + 2), x + outer);
        } else {
            run(x - outer, x + outer);
        }
    }
}

// It gets narrower and fainter towards its upper end.
void Visualizer::beam(double x, double wide, double tall, int hand, double power) {
    if (power < .01 || tall * unit < 1)
        return;
    const auto colour = paints[hand].light;
    const int red = colour.red(), green = colour.green(), blue = colour.blue();
    const int last = qRound(bottom * unit) - 1;
    for (int row = qMax(qRound(top * unit), qFloor((bottom - tall) * unit)); row <= last; ++row) {
        const double at = qBound(0., (bottom * unit - row - .5) / (tall * unit), 1.);
        const double clear = 256 * qMin(1., power * std::pow(1 - at, 1.8));
        const double half = wide * std::lerp(.5, .16, at) * unit;
        auto pixels = (*canvas)[row];
        const int end = qMin(columns - 1, qCeil(x * unit + half));
        for (int column = qMax(0, qFloor(x * unit - half)); column <= end; ++column) {
            const double cover = qMin(1., half + .5 - qAbs(column + .5 - x * unit));
            const int now = int(clear * qMax(0., cover));
            const auto old = pixels[column];
            if (tone.dark)
                pixels[column] = qRgb(qMin(255, qRed(old) + (red * now >> 8)),
                                      qMin(255, qGreen(old) + (green * now >> 8)),
                                      qMin(255, qBlue(old) + (blue * now >> 8)));
            else
                pixels[column] = qRgb(qRed(old) + ((red - qRed(old)) * now >> 8),
                                      qGreen(old) + ((green - qGreen(old)) * now >> 8),
                                      qBlue(old) + ((blue - qBlue(old)) * now >> 8));
        }
    }
}

// Grains that fly up where a note was struck. Most are fine, a few are embers that live longer.
void Visualizer::sparksOf(const Moment &moment, double x, double y) {
    const auto &[index, since, over] = moment;
    if (!visual.trace || since < 0 || since > sparkling)
        return;
    const auto &note = notes[index];
    const double loud = loudOf(note);
    const int count = qRound(13 * visual.trace / 50. * loud);
    for (int i = 0; i < count; ++i) {
        const bool ember = i % 5 == 0;
        const double lasts =
            sparkling * (ember ? .7 + .3 * chance(index, i, 1) : .3 + .5 * chance(index, i, 1));
        if (since >= lasts)
            continue;
        const double angle = (chance(index, i, 2) - .5) * (ember ? 1.1 : 1.9);
        const double far = (60 + 190 * chance(index, i, 3) * chance(index, i, 5)) * loud;
        // The air turns them, neighbours alike. It is the slope of a field of waves, turned by
        // a quarter, so they swirl without ever gathering anywhere (Bridson and others 2007).
        const auto placed = [&](double when) {
            const double at = qBound(0., when / lasts, 1.), way = Pace::arrive(at);
            const QPointF calm(x + std::sin(angle) * far * way,
                               y - std::cos(angle) * far * way + 40 * at * at);
            const double u = calm.x() / 47 + when * 1.3, v = calm.y() / 39 - when * 1.7;
            const double drift = 26 * at;
            return calm + QPointF(std::cos(v) * std::sin(u) + .5 * std::cos(2.1 * v + u),
                                  -std::cos(u) * std::sin(v) - .5 * std::cos(1.9 * u - v)) *
                              drift;
        };
        const double at = since / lasts, left = 1 - at;
        const double twinkle = .75 + .25 * std::sin(since * 31 + i * 2.4);
        const auto here = placed(since);
        works->sparks.append({here, here - placed(since - .022),
                              ember ? 1.7 + 1.3 * chance(index, i, 4) : .8 + .7 * chance(index, i, 4),
                              2.6 * left * std::sqrt(left) * twinkle, note.hand});
    }
}

// The light at the edge of the keys while a note sounds
void Visualizer::glimmer(const Moment &moment, double x, double y, double width) {
    const auto &[index, since, over] = moment;
    if (!visual.glow || since < 0)
        return;
    const double rings = (.45 + .55 * flash(since)) * (over > 0 ? std::exp(-over / .12) : 1);
    const double power = visual.glow / 50. * loudOf(notes[index]) * rings;
    spot(x, y, width * 1.5, notes[index].hand, .5 * power);
    spot(x, y, width * .55, notes[index].hand, .65 * power);
}

// Where a bar is struck: a flat flare that opens at once and trembles while the note sounds
void Visualizer::contact(const Moment &moment, double x, double y, double width) {
    const auto &[index, since, over] = moment;
    if (!visual.glow || since < 0 || over > .6)
        return;
    const double fresh = flash(since);
    const double rings = (.4 + .9 * fresh) * (over > 0 ? std::exp(-over / .12) : 1);
    const double tremble =
        1 + .09 * std::sin(since * 23 + index) + .06 * std::sin(since * 37 + 2 * index);
    const double power = visual.glow / 50. * loudOf(notes[index]) * rings * tremble;
    if (power < .02)
        return;
    const double reach = width * (.55 + 1.5 * Pace::arrive(part(since, 0, .16)) * (.35 + .65 * fresh));
    for (const double side : {-1., 1.})
        works->sparks.append({{x + side * reach, y},
                              {side * reach, 0},
                              2.2 + 1.6 * fresh,
                              1.1 * power,
                              notes[index].hand,
                              true});
}

double Visualizer::lengthOf(double seconds) const {
    return seconds * (bottom - top) / (visual.lead / 1000.);
}
double Visualizer::heightOf(int key) const {
    const double margin = qMin(40., (bottom - top) * .06);
    return std::lerp(bottom - margin, top + margin, (key - lowest + .5) / (highest - lowest + 1));
}

// Thin lines at every C and F, and where a measure begins. They get fainter with the distance
// from the place where the notes are struck, which gives the space behind them a depth.
void Visualizer::grid(double ms) {
    if (!visual.lines)
        return;
    const bool across = visual.kind == 5;
    const double near = across ? 960 : bottom, far = across ? 1920 : top;
    const auto colour = lineColour(1);
    const int thick = qMax(1, qRound(1.2 * unit));
    const QRect all(0, qRound(top * unit), columns, qRound(bottom * unit) - qRound(top * unit));
    // A painter would be slow with lines that change on their way.
    const auto line = [&](double place, bool upright, double strength) {
        const int first = qRound(place * unit - thick / 2.);
        const auto box =
            (upright ? QRect(first, all.top(), thick, all.height()) : QRect(0, first, columns, thick))
                .intersected(all);
        const auto clear = [&](int pixel) {
            const double away = qBound(0., qAbs((pixel + .5) / unit - near) / qAbs(far - near), 1.);
            return int(256 * qMin(1., colour.alphaF() * strength * (1.35 - 1.1 * Pace::calm(away))));
        };
        for (int y = box.top(); y <= box.bottom(); ++y) {
            auto row = (*canvas)[y];
            int now = across ? 0 : clear(y);
            for (int x = box.left(); x <= box.right(); ++x) {
                if (across)
                    now = clear(x);
                const auto old = row[x];
                const auto mix = [now](int a, int b) { return a + ((b - a) * now >> 8); };
                row[x] = qRgb(mix(qRed(old), colour.red()), mix(qGreen(old), colour.green()),
                              mix(qBlue(old), colour.blue()));
            }
        }
    };
    for (int key = Note::lowest; key <= Note::highest; ++key) {
        const int step = key % 12;
        if (step != 0 && (step != 5 || across))
            continue;
        const auto &place = keyPlaces()[size_t(key - Note::lowest)];
        if (!across)
            line(place.middle - place.width / 2, true, step ? .2 : .42);
        else if (key >= lowest && key <= highest)
            line((heightOf(key) + heightOf(key - 1)) / 2, false, .42);
    }
    const double lead = visual.lead;
    const double from = visual.kind == 4 || across ? ms - lead : ms,
                 to = visual.kind == 4 ? ms : ms + lead;
    const auto first = std::ranges::lower_bound(bars, int(from), {}, &Music::Bar::ms);
    for (auto bar = first; bar != bars.end() && bar->ms <= to; ++bar) {
        const double away = (bar->ms - ms) / 1000.;
        if (across)
            line(960 + away * 1920 / (2 * lead / 1000), true, .5);
        else
            line(bottom - lengthOf(visual.kind == 4 ? -away : away), false, .5);
    }
}

// What is the same for every kind of bar
Bar Visualizer::barOf(const Moment &moment) const {
    const auto &note = notes[moment.index];
    return {.hand = note.hand,
            .black = visual.kind != 5 && placeOf(note).black,
            .clear = .86 + .14 * qMin(1., loudOf(note)),
            .since = moment.since,
            .held = moment.since < 0  ? 0.
                    : moment.over > 0 ? std::exp(-moment.over / .16)
                                      : 1.,
            .loud = .7 + .3 * loudOf(note),
            .seed = moment.index};
}

void Visualizer::falling(double ms) {
    grid(ms);
    auto seen = between(ms - 1000 * sparkling - 400, ms + visual.lead);
    // The black keys lie above the white ones, and so do their bars.
    for (const bool black : {false, true})
        for (auto &moment : seen) {
            const auto &note = notes[moment.index];
            const auto &place = placeOf(note);
            if (place.black != black)
                continue;
            moment.since = (ms - note.ms) / 1000;
            moment.over = (ms - note.end) / 1000;
            if (moment.over >= 0)
                continue;
            const double swell = moment.since < 0 ? 0 : .12 * Pace::swing(part(moment.since, 0, .4));
            const double wide = place.width * visual.width / 100. * (1 + swell);
            // A gap keeps repeated notes apart. What sounds goes on a little behind the edge,
            // where its corners cannot be seen.
            const double low = bottom + lengthOf(qMin(moment.since, .2)),
                         high = bottom + lengthOf(moment.over) + 2.5;
            if (low - high < 1)
                continue;
            auto bar = barOf(moment);
            bar.box = {place.middle - wide / 2, high, wide, low - high};
            bar.contact = bottom;
            bar.tip = bottom + lengthOf(moment.since);
            works->bars.append(bar);
        }
    for (const auto &moment : std::as_const(seen)) {
        const auto &place = placeOf(notes[moment.index]);
        contact(moment, place.middle, bottom, place.width);
        if (visual.kind != 1)
            sparksOf(moment, place.middle, bottom);
    }
}

void Visualizer::rising(double ms) {
    grid(ms);
    auto seen = between(ms - visual.lead, ms);
    for (const bool black : {false, true})
        for (auto &moment : seen) {
            const auto &note = notes[moment.index];
            const auto &place = placeOf(note);
            if (place.black != black)
                continue;
            moment.since = (ms - note.ms) / 1000;
            moment.over = (ms - note.end) / 1000;
            const double wide = place.width * visual.width / 100.;
            const double high = bottom - lengthOf(moment.since),
                         low = bottom - lengthOf(qMax(0., moment.over)) - 2.5;
            // On its way up it dissolves.
            const double way = part(bottom - (high + low) / 2, 0, bottom - top);
            auto bar = barOf(moment);
            bar.box = {place.middle - wide / 2, high, wide, qMax(2., low - high)};
            bar.contact = bottom;
            bar.tip = high;
            bar.clear *= 1 - .5 * Pace::leave(way);
            bar.eaten = moment.over > 0 ? .85 * part(way, .25, 1) : 0;
            works->bars.append(bar);
        }
    for (const auto &moment : std::as_const(seen)) {
        const auto &place = placeOf(notes[moment.index]);
        contact(moment, place.middle, bottom, place.width);
        sparksOf(moment, place.middle, bottom);
    }
}

void Visualizer::roll(double ms) {
    grid(ms);
    const double lead = visual.lead, speed = 1920 / (2 * lead); // pixels in a ms
    const double row = (bottom - top) / (highest - lowest + 1);
    auto seen = between(ms - lead, ms + lead);
    for (auto &moment : seen) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        moment.over = (ms - note.end) / 1000;
        const double left = 960 + (note.ms - ms) * speed, right = 960 + (note.end - ms) * speed - 2;
        // A note that is struck swells for a moment.
        const double swell = moment.since < 0 ? 0 : .35 * Pace::swing(part(moment.since, 0, .5));
        const double high = qBound(3., row * visual.width / 80., 46.) * (1 + swell);
        const double y = heightOf(note.key);
        auto bar = barOf(moment);
        bar.box = {left, y - high / 2, qMax(4., right - left), high};
        bar.flat = true;
        bar.contact = 960;
        bar.tip = left;
        bar.clear *= (.5 + .5 * part(moment.since, -.02, .05)) *
                     (moment.over > 0 ? 1 - .35 * Pace::calm(part(moment.over, 0, 1.2)) : 1);
        works->bars.append(bar);
    }
    for (const auto &moment : std::as_const(seen)) {
        const double y = heightOf(notes[moment.index].key);
        contact(moment, 960, y, 22);
        sparksOf(moment, 960, y);
    }
}

void Visualizer::ripples(double ms) {
    constexpr double drop = .55; // seconds that a drop falls
    const double high = bottom - top;
    for (auto &moment : between(ms - 1000 * rippling, ms + 1000 * drop)) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        const double x = placeOf(note).middle;
        // Somewhere on the water, whose far side is higher up and smaller
        const double depth = chance(moment.index, 1, 9);
        const double y = bottom - high * (.1 + .62 * depth), near = 1 - .45 * depth;
        if (moment.since < 0) {
            const double way = 1 + moment.since / drop, fall = way * way;
            const double from = y - high * .45;
            const double at = std::lerp(from, y, fall);
            painter->setPen(Qt::NoPen);
            auto colour = paints[note.hand].bright;
            colour.setAlphaF(float(.75 * part(way, 0, .3)));
            painter->setBrush(colour);
            painter->drawEllipse(QPointF(x, at) * unit, 2.6 * near * unit,
                                 (3.2 + 5 * fall) * near * unit);
            continue;
        }
        if (moment.since > rippling)
            continue;
        // Where many drops fall, each leaves fewer rings for a shorter time. The water stays calm.
        const int before = qMax(0, moment.index - 12),
                  after = qMin(int(notes.size()) - 1, moment.index + 12);
        const double crowd =
            after - before < 24 ? 0 : 1 - part(notes[after].ms - notes[before].ms, 1200, 3200);
        for (int count = 0; count < (crowd > .5 ? 2 : 3); ++count) {
            const double at = (moment.since - count * .2) / (rippling - .5 - .8 * crowd);
            if (at <= 0 || at >= 1)
                continue;
            const double far = Pace::arrive(at) * (150 + 150 * loudOf(note)) * near * (1 - count * .16);
            auto colour = count ? paints[note.hand].base : paints[note.hand].bright;
            const double clear = (1 - at) * (1 - at) * (.95 - .22 * count);
            colour.setAlphaF(float(clear));
            ring({x, y}, far, far * .3, qMax(1 / unit, (3.4 - 2.2 * at) * near), colour);
        }
        spot(x, y, 34 * near, note.hand, .9 * visual.glow / 50. * std::exp(-moment.since / .5));
        sparksOf(moment, x, y);
    }
}

void Visualizer::stars(double ms) {
    const double high = bottom - top, time = ms / 1000;
    // Some that are always there and glimmer
    for (int i = 0; i < visual.lines * 2; ++i) {
        const double glimmers = .5 + .5 * std::sin(time * (.5 + chance(i, 1, 21)) + i);
        spot(chance(i, 2, 21) * 1920, top + chance(i, 3, 21) * high * .85, .7 + chance(i, 4, 21), 0,
             .12 + .4 * glimmers * glimmers);
    }
    for (auto &moment : between(ms - 1000 * twinkling, ms)) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        moment.over = (ms - note.end) / 1000;
        const auto &place = placeOf(note);
        const double rings =
            part(moment.since, 0, .05) * (moment.over > 0 ? std::exp(-moment.over / .45) : 1);
        if (visual.glow && rings > .01) {
            const double tall =
                high * (.55 + .4 * loudOf(note)) * Pace::arrive(part(moment.since, 0, .5));
            beam(place.middle, place.width * 1.1, tall, note.hand, rings * visual.glow / 100. * .85);
        }
        glimmer(moment, place.middle, bottom, place.width);
        if (moment.since > twinkling)
            continue;
        // A star with four points opens, turns a little and goes out.
        const double x = place.middle + (chance(moment.index, 1, 22) - .5) * 60;
        const double y = bottom - high * (.28 + .5 * chance(moment.index, 2, 22));
        const double at = moment.since / twinkling;
        const double size = (13 + 15 * loudOf(note)) * Pace::spring(part(at, 0, .18)) * (1 - .6 * at);
        const double clear = (1 - at) * (.75 + .25 * std::sin(moment.since * 17 + moment.index));
        QPainterPath star;
        for (int i = 0; i < 8; ++i) {
            const double angle = i * tau / 8 + at * .5, far = (i % 2) ? size * .16 : size;
            const auto point = (QPointF(x, y) + QPointF(std::sin(angle), -std::cos(angle)) * far) * unit;
            i ? star.lineTo(point) : star.moveTo(point);
        }
        auto colour = paints[note.hand].bright;
        colour.setAlphaF(float(clear));
        painter->fillPath(star, colour);
        spot(x, y, size * .9, note.hand, .8 * clear * visual.glow / 50.);
        sparksOf(moment, x, y);
    }
}

void Visualizer::constellation(double ms) {
    constexpr double seconds = 7, start = 1340; // that a star needs for its way, and where it begins
    const double speed = start / seconds;
    auto seen = between(ms - 1000 * seconds - 4000, ms);
    const auto placed = [&](int index) {
        const double since = (ms - notes[index].ms) / 1000;
        const double sway = std::sin(since * .6 + index) * 5;
        return QPointF(start - since * speed, heightOf(notes[index].key) + sway);
    };
    const auto clearAt = [&](double x) { return Pace::calm(part(x, -20, 420)); };
    QHash<int, int> last; // star of every hand
    for (auto &moment : seen) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        const auto here = placed(moment.index);
        const int before = last.value(note.hand, -1);
        last[note.hand] = moment.index;
        if (before < 0 || note.ms - notes[before].ms > 2500)
            continue;
        const auto there = placed(before);
        if (here.x() < 0)
            continue;
        auto colour = paints[note.hand].base;
        colour.setAlphaF(float(clearAt(there.x()) * qMin(1., .3 + .5 * visual.lines / 50.)));
        painter->setPen(QPen(colour, qMax(1., 2 * unit), Qt::SolidLine, Qt::RoundCap));
        // The line grows from the star before.
        painter->drawLine(there * unit,
                          (there + (here - there) * Pace::arrive(part(moment.since, 0, .35))) * unit);
    }
    for (const auto &moment : std::as_const(seen)) {
        const auto &note = notes[moment.index];
        const auto at = placed(moment.index);
        if (at.x() < -20)
            continue;
        const double clear = clearAt(at.x()), pulse = flash(moment.since);
        const double size =
            (4 + 4.5 * loudOf(note)) * Pace::spring(part(moment.since, 0, .3)) * (1 + .5 * pulse);
        spot(at.x(), at.y(), size * 2.6, note.hand, (.35 + .8 * pulse) * clear * visual.glow / 50.);
        auto colour = paints[note.hand].bright;
        colour.setAlphaF(float(clear));
        painter->setPen(Qt::NoPen);
        painter->setBrush(colour);
        painter->drawEllipse(at * unit, size * unit, size * unit);
        sparksOf(moment, at.x(), at.y());
    }
}

void Visualizer::fireworks(double ms) {
    constexpr double climb = .7;
    const double high = bottom - top;
    for (auto &moment : between(ms - 1000 * bursting, ms + 1000 * climb)) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        if (moment.since > bursting)
            continue;
        const double middle = placeOf(note).middle;
        const double x = middle + (chance(moment.index, 1, 31) - .5) * 120;
        const double y = bottom - high * (.38 + .44 * chance(moment.index, 2, 31));
        if (moment.since < 0) {
            const double way = 1 + moment.since / climb;
            for (int i = 0; i < 6; ++i) { // with a tail
                const double at = way - i * .035;
                if (at <= 0)
                    continue;
                const double up = Pace::arrive(at);
                spot(std::lerp(middle, x, up), std::lerp(bottom, y, up), 2.4 - i * .25, note.hand,
                     (.9 - .14 * i) * (1 - .55 * way));
            }
            continue;
        }
        const double loud = loudOf(note),
                     size = (70 + 130 * loud) * (.75 + .5 * chance(moment.index, 3, 31));
        const int count = qRound((14 + 16 * loud) * (.5 + visual.trace / 100.));
        const double at = moment.since / bursting, out = Pace::arrive(part(at, 0, .8));
        for (int i = 0; i < count; ++i) {
            // Even directions of a ball that is seen from the side
            const double angle = i * tau * .381966, depth = std::sqrt((i + .5) / count);
            const double far = size * depth * out * (.9 + .2 * chance(moment.index, i, 32));
            const double twinkle = .7 + .3 * std::sin(moment.since * 21 + i * 2.4);
            spot(x + std::cos(angle) * far, y + std::sin(angle) * far + 95 * at * at, 3.9 - 2 * at,
                 note.hand, 2.2 * (1 - at) * (1 - at * at) * twinkle);
        }
        spot(x, y, 46, note.hand, visual.glow / 50. * std::exp(-moment.since / .16));
    }
}

void Visualizer::wheel(double ms) {
    const QPointF middle(960, (top + bottom) / 2);
    const double radius = (bottom - top) * .4;
    const auto placed = [&](int key) {
        const double angle = (key * 7 % 12) * tau / 12;
        // Low notes lie further inside.
        const double far = radius * std::lerp(.62, 1., (key - Note::lowest) / 87.);
        return middle + QPointF(std::sin(angle), -std::cos(angle)) * far;
    };
    for (const double far : {.62, 1.})
        ring(middle, radius * far, radius * far, qMax(1 / unit, 1.4), lineColour(.5));
    QFont font("Questrial");
    font.setPixelSize(qMax(6, qRound(radius * .075 * unit)));
    painter->setFont(font);
    static constexpr std::array names{"C", "G", "D", "A", "E", "B", "F♯", "D♭", "A♭", "E♭", "B♭", "F"};
    if (visual.lines) {
        painter->setPen(lineColour(1.6));
        for (size_t i = 0; i < names.size(); ++i) {
            const double angle = double(i) * tau / 12;
            const auto at = middle + QPointF(std::sin(angle), -std::cos(angle)) * radius * 1.13;
            painter->drawText(QRectF((at.x() - 60) * unit, (at.y() - 40) * unit, 120 * unit, 80 * unit),
                              Qt::AlignCenter, QString::fromUtf8(names[i]));
        }
    }
    auto seen = between(ms - 1600, ms);
    for (auto &moment : seen) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        moment.over = (ms - note.end) / 1000;
    }
    const auto rings = [](const Moment &m) {
        return Pace::arrive(part(m.since, 0, .2)) * (m.over > 0 ? std::exp(-m.over / .3) : 1);
    };
    // Every two that sound together are joined.
    QList<Moment> sounding;
    for (const auto &moment : std::as_const(seen))
        if (rings(moment) > .05 && sounding.size() < 14)
            sounding.append(moment);
    for (qsizetype i = 0; i < sounding.size(); ++i)
        for (qsizetype k = 0; k < i; ++k) {
            const auto &a = notes[sounding[i].index], &b = notes[sounding[k].index];
            if (a.key % 12 == b.key % 12)
                continue;
            // Old ones get fainter, or a held chord would end up as a tangle.
            const double clear = rings(sounding[i]) * rings(sounding[k]) *
                                 std::exp(-(sounding[i].since + sounding[k].since) / 2.4);
            if (clear < .06)
                continue;
            auto colour = paints[a.hand].base;
            colour.setAlphaF(float(.8 * clear));
            painter->setPen(QPen(colour, 2 * unit));
            painter->drawLine(placed(a.key) * unit, placed(b.key) * unit);
        }
    for (const auto &moment : std::as_const(seen)) {
        const auto &note = notes[moment.index];
        const auto at = placed(note.key);
        const double clear = rings(moment), pulse = flash(moment.since);
        const double size = (8 + 9 * loudOf(note)) * Pace::spring(part(moment.since, 0, .3));
        spot(at.x(), at.y(), size * 2.4, note.hand, clear * (.5 + pulse) * visual.glow / 50.);
        auto colour = paints[note.hand].bright;
        colour.setAlphaF(float(clear));
        painter->setPen(Qt::NoPen);
        painter->setBrush(colour);
        painter->drawEllipse(at * unit, size * unit, size * unit);
        // A ring that leaves it
        const double away = part(moment.since, 0, .9);
        if (away < 1) {
            colour.setAlphaF(float(.7 * (1 - away) * (1 - away)));
            const double far = size + 46 * Pace::arrive(away);
            ring(at, far, far, 2, colour);
        }
        sparksOf(moment, at.x(), at.y());
    }
}

void Visualizer::paint(QImage &image, int ms, double turn, double share) {
    if (share <= 0 || bottom - top < 8)
        return;
    if (qAbs(turn - keyTurn) >= .5 || (turn == 0 && keyTurn != 0))
        mixColours(turn);
    const int upper = qRound(top * unit), lower = qMin(image.height(), qRound(bottom * unit));
    // Everything appears softly below the upper edge, so some rows are mixed with what was there.
    const int soft = share < 1 ? lower - upper : qMin(lower - upper, qRound(90 * unit));
    const auto before = image.copy(0, upper, image.width(), soft);
    const Rows rows(image);
    QPainter own(&image);
    own.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    own.setClipRect(0, upper, image.width(), lower - upper);
    painter = &own;
    canvas = &rows;
    columns = image.width();
    const double at = ms - piano.shift;
    switch (visual.kind) {
    case 1:
    case 2:
    case 3:
        falling(at);
        break;
    case 4:
        rising(at);
        break;
    case 5:
        roll(at);
        break;
    case 6:
        ripples(at);
        break;
    case 7:
        stars(at);
        break;
    case 8:
        constellation(at);
        break;
    case 9:
        fireworks(at);
        break;
    default:
        wheel(at);
    }
    own.end();
    painter = nullptr;
    canvas = nullptr;
    works->paint(image, upper, lower, at / 1000);
    inParts(0, soft, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const int now = qRound(256 * share * Pace::calm(qMin(1., (y + .5) / qMax(1., 90 * unit))));
            const auto old = reinterpret_cast<const QRgb *>(before.constScanLine(y));
            auto row = rows[upper + y];
            for (int x = 0; x < image.width(); ++x) {
                if (row[x] == old[x])
                    continue;
                const auto mix = [now](int a, int b) { return (a * (256 - now) + b * now) >> 8; };
                row[x] = qRgb(mix(qRed(old[x]), qRed(row[x])), mix(qGreen(old[x]), qGreen(row[x])),
                              mix(qBlue(old[x]), qBlue(row[x])));
            }
        }
    });
}

// Broken chords with a tune above them
QImage showVisual(const Visual &visual, const Piano &piano, const Backdrop &drop, QSize size, int ms) {
    static const auto notes = [] {
        QList<Note> all;
        constexpr int beat = 375, count = visualLoop / beat;
        constexpr std::array low{36, 43, 48, 52, 41, 48, 53, 57, 43, 50, 55, 59, 36, 43, 48, 52};
        constexpr std::array high{76, 79, 84, 83, 81, 0, 77, 81, 79, 0, 74, 77, 76, 0, 72, 0};
        for (int round = -1; round < 2; ++round)
            for (int i = 0; i < count; ++i) {
                const int at = round * visualLoop + i * beat;
                if (high[size_t(i)])
                    all.append({at, at + beat * (i % 4 == 3 ? 1 : 2) - 40, high[size_t(i)], 96, 0});
                all.append({at, at + beat * 2, low[size_t(i)] + 12, 70, 1});
            }
        std::ranges::stable_sort(all, {}, &Note::ms);
        return all;
    }();
    Music music;
    for (int i = -4; i < 8; ++i)
        music.bars.append({i * visualLoop / 4, i + 4, i + 5});
    auto ground = groundOf(drop, size);
    const int floor = 1080 - (piano.on ? piano.rows() : 0);
    std::unique_ptr<Keyboard> keys;
    if (piano.on)
        keys = std::make_unique<Keyboard>(piano, notes, ground);
    auto image = ground.image;
    Visualizer(visual, piano, notes, music, ground, 0, floor).paint(image, ms % visualLoop, 0, 1);
    if (keys) {
        QImage blank(size, QImage::Format_ARGB32);
        blank.fill(Qt::white);
        const auto behind = image;
        keys->paint(image, behind, ground.tone, {blank, {}}, ms, ms % visualLoop);
    }
    return image;
}
