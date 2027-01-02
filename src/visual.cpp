#include "visual.h"
#include "lettering.h"
#include "pace.h"
#include <cmath>
#include <numbers>

namespace {
constexpr double tau = 2 * std::numbers::pi;
constexpr double smallest = 6.5; // pixels of letters that can be read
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
bool across(const Visual &visual) { // from side to side instead of up or down
    return visual.kind == Visuals::Roll || visual.kind == Visuals::Ribbons;
}
bool uses(const Visual &visual, VisualKind::Uses what) { return visuals()[visual.kind].uses & what; }

// The bars end where they are struck or some way behind that. Where they just fall onto the keys
// or leave the picture, nothing has to be done.
Limit limitOf(const Visual &visual, double top, double edge, double now) {
    constexpr double least = 50; // nothing ends at a hard edge in the middle of the picture
    const double faint = visual.fade / 100.;
    if (uses(visual, VisualKind::Strike))
        return visual.strike || visual.fade ? Limit{edge, faint * (edge - top), -1} : Limit{};
    if (!uses(visual, VisualKind::Reach) || (visual.reach == 100 && !visual.fade))
        return {};
    const double from = across(visual) ? now : edge, to = across(visual) ? 0 : top;
    const double at = std::lerp(from, to, visual.reach / 100.);
    return {at, qMax(visual.reach < 100 ? least : 0, faint * (from - at)), 1};
}
} // namespace

const QList<VisualKind> &visuals() {
    using enum VisualKind::Uses;
    static const QList<VisualKind> all{
        {"使わない", "None", "", "", "音を図形で表示しません。", "The notes are not shown as shapes.", 0},
        {"流れ落ちる帯", "Falling bars", "帯", "Bars",
         "音の長さの帯が上から落ち、鍵盤に届いたときに鳴ります。どの音を弾くかが分かりやすい定番です。",
         "Bars as long as their notes fall onto the keys. The classic that shows what to play.",
         Width | Round | Lead | Surface | Strike},
        {"光る帯", "Glowing bars", "帯", "Bars",
         "落ちてくる帯が柔らかく光り、鍵盤に届くと細かい粒が上へ舞います。",
         "The falling bars glow softly, and fine sparks fly up where they meet the keys.",
         Width | Round | Lead | Surface | Strike},
        {"縁取りの帯", "Outlined bars", "帯", "Bars",
         "中が透けたガラスのような帯です。縁だけが光り、背景がよく見えます。",
         "Bars like glass: only their edges shine, and the background stays in sight.",
         Width | Round | Lead | Surface | Strike},
        {"立ちのぼる帯", "Rising bars", "帯", "Bars",
         "弾いた音が鍵盤から帯になって伸び、上へ昇って消えます。",
         "What is played grows out of the keys as a bar, rises and fades.",
         Width | Round | Lead | Surface | Reach},
        {"ピアノロール", "Piano roll", "帯", "Bars",
         "帯が右から左へ流れます。高い音ほど上に並び、旋律の形が見えます。",
         "The bars run from right to left, high notes above low ones, so the tune has a shape.",
         Width | Round | Lead | Surface | Reach | Now},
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
         0},
        {"水面に映る帯", "Bars over water", "帯", "Bars",
         "落ちてくる帯が水面に届き、ゆらめく姿が下に映ります。",
         "The falling bars meet a sheet of water, where their reflections waver.",
         Width | Round | Lead | Surface | Strike},
        {"桜の花びら", "Cherry blossoms", "光と図形", "Light and shapes",
         "音が鳴ると花が開き、花びらが風に乗って散ります。",
         "A blossom opens with every note, and the wind carries its petals away.", Clear},
        {"リボン", "Ribbons", "光と図形", "Light and shapes",
         "細い糸を束ねたリボンが、旋律と低音の動きをなぞって流れます。",
         "Ribbons of fine threads follow the tune and the bass.", Width | Lead | Clear | Reach | Now}};
    return all;
}

// What goes with the movement of a kind and can be seen on its ground
Finish::Kind finishOf(const Visual &visual, bool dark) {
    if (visual.finish)
        return Finish::Kind(visual.finish);
    switch (visual.kind) {
    case Visuals::Glowing:
    case Visuals::Rising:
    case Visuals::Mirrored:
        return dark ? Finish::Light : Finish::Wash;
    case Visuals::Outlined:
        return Finish::Glass;
    case Visuals::Roll:
        return dark ? Finish::Satin : Finish::Wash;
    default:
        return Finish::Satin;
    }
}

Visualizer::Visualizer(const Visual &v, const Piano &p, const QList<Note> &n, const Music &music,
                       const Ground &ground, int upper, int lower, const Room &r)
    : visual(v), piano(p), notes(n), bars(music.bars), signatures(music.keys), accent(ground.accent),
      tone(ground.tone), room(r), places(room.places()), unit(ground.image.width() / room.wide),
      top(upper), bottom(lower),
      floor(visual.kind == Visuals::Mirrored ? std::lerp(top, bottom, .74) : bottom),
      edge(uses(visual, VisualKind::Strike) ? std::lerp(floor, top, visual.strike / 100.) : floor),
      present(room.wide * (across(visual) ? visual.now : 50) / 100),
      limit(limitOf(visual, top, edge, present)),
      works(std::make_unique<BarPainter>(BarPainter::Look{finishOf(visual, tone.dark),
                                                          visual.round / 100., visual.glow / 50.,
                                                          visual.pattern / 100., visual.gloss / 100.},
                                         tone, unit)) {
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
    if (visual.kind == Visuals::Ribbons)
        makeThreads();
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
        auto tint = glowOf(piano.colour, accent, piano.hands ? i : 0);
        if (visual.kind == Visuals::Petals && !piano.colour) // those of cherries, unless told otherwise
            tint = {.82, .1, piano.hands && i % 2 ? 335. : 5.};
        const double hue = std::fmod(tint.hue + turn + 720, 360);
        // The left hand is darker as well, because to some eyes the two hues look the same.
        const double darker = piano.hands && i % 2 ? .12 : 0;
        tints.append({tint.light, qMin(tint.chroma * 1.25, .115), hue});
        shades.append(darker);
        const auto mix = [&](double light, double chroma) {
            return colourOf(Tint{light - darker, qMin(tint.chroma * 1.25, chroma), hue});
        };
        if (tone.dark) // light on a dark ground, colour on a pale one
            paints.append({mix(.76, .115), mix(.64, .12), mix(.91, .07), mix(.72, .13), mix(.95, .04)});
        else
            paints.append({mix(.75, .105), mix(.62, .115), mix(.66, .14), mix(.8, .11), mix(.88, .07)});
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

bool hasRule(const Visual &visual) {
    return visual.place != Visual::Behind && visual.kind != Visuals::Mirrored &&
           (uses(visual, VisualKind::Strike) || uses(visual, VisualKind::Now));
}

QColor Visualizer::lineColour(int percent, double strength) const {
    auto colour = tone.dark ? QColor(Qt::white) : colourOf(Tint{.45, .03, tintOf(accent).hue});
    colour.setAlphaF(float(qBound(0., percent / 100. * strength, 1.)));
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
    const double middle = side / 2., rim = std::exp(-2.1 * 2.1);
    for (int y = 0; y < side; ++y) {
        auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < side; ++x) {
            const double far = std::hypot(x + .5 - middle, y + .5 - middle) / wide;
            const double value = qMax(0., std::exp(-far * far) - rim);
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
    const int first = qMax(upper, qFloor(y - farHigh)), last = qMin(lower - 1, qCeil(y + farHigh));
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
    for (int row = qMax(upper, qFloor((bottom - tall) * unit)); row < lower; ++row) {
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

// The speed does not depend on where they are struck.
double Visualizer::lengthOf(double seconds) const {
    return seconds * (floor - top) / (visual.lead / 1000.);
}
double Visualizer::heightOf(int key) const {
    const double margin = qMin(40., (bottom - top) * .06);
    return std::lerp(bottom - margin, top + margin, (key - lowest + .5) / (highest - lowest + 1));
}

// Thin lines at every C and F, and where a measure begins. They get fainter with the distance
// from the place where the notes are struck, which gives the space behind them a depth.
void Visualizer::grid(double ms) {
    const bool across = ::across(visual);
    const double near = across ? present : edge;
    const int thick = qMax(1, qRound(1.2 * unit));
    const double low = visual.kind == Visuals::Mirrored ? edge : bottom;
    const QRect all(0, upper, columns, qMin(lower, qRound(low * unit)) - upper);
    // A painter would be slow with lines that change on their way.
    const auto line = [&](double place, bool upright, const QColor &colour, double strength) {
        if (strength <= 0)
            return;
        const int first = qRound(place * unit - thick / 2.);
        const auto box =
            (upright ? QRect(first, all.top(), thick, all.height()) : QRect(0, first, columns, thick))
                .intersected(all);
        const auto clear = [&](int pixel) {
            const double at = (pixel + .5) / unit;
            const double far = !across ? top : at < near ? 0 : room.wide;
            const double away = qBound(0., qAbs(at - near) / qAbs(far - near), 1.);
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
    const auto pitch = lineColour(visual.lines, 1), measure = lineColour(visual.bars, 1);
    for (int key = visual.lines ? Note::lowest : Note::highest + 1; key <= Note::highest; ++key) {
        const int step = key % 12;
        if (step != 0 && (step != 5 || across))
            continue;
        const auto &place = places[size_t(key - Note::lowest)];
        if (!across)
            line(place.middle - place.width / 2, true, pitch, step ? .2 : .42);
        else if (key >= lowest && key <= highest)
            line((heightOf(key) + heightOf(key - 1)) / 2, false, pitch, .42);
    }
    const auto [from, to] = shown(ms);
    const auto first = std::ranges::lower_bound(bars, int(from), {}, &Music::Bar::ms);
    for (auto bar = first; visual.bars && bar != bars.end() && bar->ms <= to; ++bar) {
        const double place = lineOf(*bar, ms);
        line(place, across, measure, .5 * limit.share(place));
    }
    if (!visual.rule || !hasRule(visual))
        return;
    // Where the notes sound, fading towards both of its ends
    const auto colour = paints[0].bright;
    const int broad = qMax(1, qRound(2.4 * unit)), begins = qRound((across ? present : edge) * unit);
    const QRect box = QRect(across ? QPoint(begins - broad / 2, upper) : QPoint(0, begins - broad),
                            across ? QSize(broad, lower - upper) : QSize(columns, broad))
                          .intersected(QRect(0, upper, columns, lower - upper));
    const auto clear = [&](double part) {
        return int(256 * visual.rule / 100. * Pace::calm(qMin(1., 5 * (1 - std::abs(2 * part - 1)))));
    };
    for (int y = box.top(); y <= box.bottom(); ++y)
        for (int x = box.left(); x <= box.right(); ++x) {
            const int much = clear(across ? (y - upper + .5) / (lower - upper) : (x + .5) / columns);
            auto &out = (*canvas)[y][x];
            const auto mix = [much](int a, int b) { return a + ((b - a) * much >> 8); };
            out = qRgb(mix(qRed(out), colour.red()), mix(qGreen(out), colour.green()),
                       mix(qBlue(out), colour.blue()));
        }
}

std::pair<double, double> Visualizer::shown(double ms) const {
    const double lead = visual.lead;
    if (across(visual))
        return {ms - lead * (visual.now / 50.), ms + lead * (2 - visual.now / 50.)};
    return visual.kind == Visuals::Rising ? std::pair{ms - lead, ms} : std::pair{ms, ms + lead};
}

double Visualizer::lineOf(const Music::Bar &bar, double ms) const {
    const double away = (bar.ms - ms) / 1000.;
    if (across(visual))
        return present + away * room.wide / (2. * visual.lead / 1000);
    return edge - lengthOf(visual.kind == Visuals::Rising ? -away : away);
}

// ---------------------------------------------------------------- Numbers and names

const QImage &Visualizer::label(const QString &text, double size, const QFont &face, const QColor &ink,
                                const QColor &rim) {
    const int pixels = qMax(1, qRound(size * unit));
    const auto key = QString("%1/%2/%3").arg(text).arg(pixels).arg(ink.rgb());
    if (const auto known = labels.object(key))
        return *known;
    auto font = face;
    font.setPixelSize(pixels);
    const QFontMetricsF metrics(font);
    const int spare = qCeil(pixels * .4) + 1;
    auto letters = emptyLayer(
        {qCeil(metrics.horizontalAdvance(text)) + 2 * spare, qCeil(metrics.capHeight()) + 2 * spare});
    QPainter pen(&letters);
    pen.setFont(font);
    pen.setPen(ink);
    pen.drawText(QPointF(spare, letters.height() - spare), text);
    pen.end();
    auto image = new QImage(shadowOf(letters, rim, qMax(4.5, pixels * .3)));
    QPainter own(image);
    own.drawImage(0, 0, QImage(*image)); // twice as strong
    own.drawImage(0, 0, letters);
    own.end();
    labels.insert(key, image);
    return *image;
}

// The name stands at the end of the bar that comes first and stays there while the note sounds.
void Visualizer::nameBar(const Bar &bar, double whole, double visible) {
    if (!visual.names)
        return;
    const double wide = bar.flat ? whole : bar.box.width();
    const double size = qMin(bar.flat ? bar.box.height() * .8 : qMin(wide * .62, whole * .9), 24.);
    const double clear = bar.clear * (1 - bar.eaten) * Pace::calm(part(visible, .5 * size, 1.1 * size));
    if (size * unit < smallest || clear < .02)
        return;
    const double far = qMin(.95 * size, whole / 2);
    const auto at = bar.flat ? QPointF(bar.box.left() + far, bar.box.center().y())
                    : visual.kind == Visuals::Rising
                        ? QPointF(bar.box.center().x(), bar.box.top() + far)
                        : QPointF(bar.box.center().x(), qMin(bar.box.bottom(), edge) - far);
    const double left = clear * bar.limit.share(bar.flat ? at.x() : at.y());
    tags.append({at, bar.seed, bar.flat ? qMin(2 * far, wide) : wide, size, left});
}

void Visualizer::write(QImage &image, double ms) {
    if (!uses(visual, VisualKind::Lead) || (!visual.numbers && tags.isEmpty()))
        return;
    QPainter own(&image);
    const auto put = [&](const QImage &picture, double left, double top, double clear) {
        own.setOpacity(clear);
        own.drawImage(QPoint(qRound(left), qRound(top)), picture);
    };
    own.setClipRect(0, upper, image.width(), lower - upper);
    static constexpr std::array<std::array<const char *, 7>, 3> natural{
        {{"C", "D", "E", "F", "G", "A", "B"},
         {"ド", "レ", "ミ", "ファ", "ソ", "ラ", "シ"},
         {"Do", "Re", "Mi", "Fa", "Sol", "La", "Si"}}};
    static constexpr std::array steps{0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6}; // of the white key below
    static constexpr std::array black{0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    // White letters on what is dark in its middle, dark ones on the rest
    const auto made = finishOf(visual, tone.dark);
    const bool pale = tone.dark && (made == Finish::Light || made == Finish::Glass);
    const QColor ink = pale ? QColor(255, 255, 255) : colourOf(Tint{.25, .03, tintOf(accent).hue});
    const QColor rim = pale ? QColor(0, 0, 0, 150) : QColor(255, 255, 255, 130);
    QFont bold("Zen Kaku Gothic New");
    bold.setWeight(QFont::Bold);
    for (const auto &tag : std::as_const(tags)) {
        const auto &note = notes[tag.index];
        const auto key = std::ranges::upper_bound(signatures, note.ms, {}, &Music::Key::ms);
        const bool flat = key != signatures.begin() && (key - 1)->fifths < 0;
        const auto step = size_t(note.key % 12);
        const bool between = black[step];
        auto name =
            QString::fromUtf8(natural[size_t(visual.names - 1)][size_t(steps[step] + (between && flat))]);
        if (between)
            name += flat ? u'♭' : u'♯';
        auto &width = widths[name];
        if (width <= 0) {
            auto large = bold;
            large.setPixelSize(64);
            width = QFontMetricsF(large).horizontalAdvance(name) / 64;
        }
        const double size = qMin(tag.size, .96 * tag.room / width);
        if (size * unit < smallest)
            continue;
        const auto &picture = label(name, size, bold, ink, rim);
        put(picture, tag.at.x() * unit - picture.width() / 2., tag.at.y() * unit - picture.height() / 2.,
            tag.clear);
    }
    tags.clear();
    if (!visual.numbers)
        return;
    const bool sideways = across(visual), up = visual.kind == Visuals::Rising;
    const double size = 25. * visual.numberSize / 100, gap = .3 * size, high = .72 * size + 2 * gap;
    if (!sideways) // it goes on behind the edge, like the bars
        own.setClipRect(0, upper, image.width(), qRound(edge * unit) - upper);
    auto [from, to] = shown(ms);
    if (!sideways && !up)
        from -= 1000 * high / qMax(1., lengthOf(1));
    const auto first = std::ranges::lower_bound(bars, int(from), {}, &Music::Bar::ms);
    for (auto bar = first; bar != bars.end() && bar->ms <= to; ++bar) {
        const bool wanted = visual.numbers == Visual::Every   ? true
                            : visual.numbers == Visual::Fours ? bar->number % 4 == 1
                                                              : bar->number % 5 == 0;
        if (bar->number <= 0 || !wanted)
            continue;
        const double place = lineOf(*bar, ms);
        const auto &picture = label(QString::number(bar->number), size, QFont("Questrial"), tone.ink,
                                    tone.dark ? QColor(0, 0, 0, 170) : QColor(255, 255, 255, 190));
        const double spare = qCeil(qMax(1, qRound(size * unit)) * .4) + 1; // the rim around it
        // As deep as the lines, and gone when the bars are
        const double far = sideways ? (place < present ? place : room.wide - place) /
                                          qMax(1., place < present ? present : room.wide - present)
                                    : 1 - qBound(0., (edge - place) / (edge - top), 1.);
        double clear = std::lerp(.5, .95, Pace::calm(qBound(0., far, 1.))) *
                       limit.share(sideways ? place : qMin(place, edge));
        if (up)
            clear *= Pace::calm(part(edge - place, 0, high));
        else if (!sideways)
            clear *= 1 - Pace::calm(part(place - edge, 0, high));
        // It stands in the corner of its own measure.
        if (sideways)
            put(picture, (place + gap + 4) * unit - spare,
                (bottom - gap - 4) * unit + spare - picture.height(), clear);
        else
            put(picture, 16 * unit - spare,
                qRound(place * unit) + (up ? gap * unit - spare : spare - gap * unit - picture.height()),
                clear);
    }
}

// What is the same for every kind of bar
Bar Visualizer::barOf(const Moment &moment) const {
    const auto &note = notes[moment.index];
    return {.hand = note.hand,
            .black = !across(visual) && placeOf(note).black,
            .clear = (.86 + .14 * qMin(1., loudOf(note))) * (1 - .8 * visual.clear / 100),
            .since = moment.since,
            .held = moment.since < 0  ? 0.
                    : moment.over > 0 ? std::exp(-moment.over / .16)
                                      : 1.,
            .loud = .7 + .3 * loudOf(note),
            .seed = moment.index,
            .limit = limit};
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
            const double low = edge + lengthOf(qMin(moment.since, .2)),
                         high = edge + lengthOf(moment.over) + 2.5;
            if (low - high < 1)
                continue;
            auto bar = barOf(moment);
            bar.box = {place.middle - wide / 2, high, wide, low - high};
            bar.contact = edge;
            bar.tip = edge + lengthOf(moment.since);
            nameBar(bar, lengthOf((note.end - note.ms) / 1000.) - 2.5, qMin(low, edge) - qMax(high, top));
            works->bars.append(bar);
        }
    for (const auto &moment : std::as_const(seen)) {
        const auto &place = placeOf(notes[moment.index]);
        contact(moment, place.middle, edge, place.width);
        if (visual.kind != Visuals::Falling)
            sparksOf(moment, place.middle, edge);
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
            const double way = part(bottom - (high + low) / 2, 0, (bottom - top) * visual.reach / 100.);
            auto bar = barOf(moment);
            bar.box = {place.middle - wide / 2, high, wide, qMax(2., low - high)};
            bar.contact = bottom;
            bar.tip = high;
            bar.clear *= 1 - .5 * Pace::leave(way);
            bar.eaten = moment.over > 0 ? .85 * part(way, .25, 1) : 0;
            nameBar(bar, lengthOf((note.end - note.ms) / 1000.) - 2.5, qMin(low, bottom) - high);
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
    const double speed = room.wide / (2. * visual.lead); // pixels in a ms
    const double row = (bottom - top) / (highest - lowest + 1);
    const auto [from, to] = shown(ms);
    auto seen = between(from, to);
    for (auto &moment : seen) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        moment.over = (ms - note.end) / 1000;
        const double left = present + (note.ms - ms) * speed,
                     right = present + (note.end - ms) * speed - 2;
        // A note that is struck swells for a moment.
        const double swell = moment.since < 0 ? 0 : .35 * Pace::swing(part(moment.since, 0, .5));
        const double high = qBound(3., row * visual.width / 80., 46.) * (1 + swell);
        const double y = heightOf(note.key);
        auto bar = barOf(moment);
        bar.box = {left, y - high / 2, qMax(4., right - left), high};
        bar.flat = true;
        bar.contact = present;
        bar.tip = left;
        bar.clear *= (.5 + .5 * part(moment.since, -.02, .05)) *
                     (moment.over > 0 ? 1 - .35 * Pace::calm(part(moment.over, 0, 1.2)) : 1);
        nameBar(bar, right - left, right - left);
        works->bars.append(bar);
    }
    for (const auto &moment : std::as_const(seen)) {
        const double y = heightOf(notes[moment.index].key);
        contact(moment, present, y, 22);
        sparksOf(moment, present, y);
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
        spot(chance(i, 2, 21) * room.wide, top + chance(i, 3, 21) * high * .85, .7 + chance(i, 4, 21), 0,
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
    const QPointF middle(room.wide / 2, (top + bottom) / 2);
    const double radius = qMin(bottom - top, room.wide) * .4;
    const auto placed = [&](int key) {
        const double angle = (key * 7 % 12) * tau / 12;
        // Low notes lie further inside.
        const double far = radius * std::lerp(.62, 1., (key - Note::lowest) / 87.);
        return middle + QPointF(std::sin(angle), -std::cos(angle)) * far;
    };
    for (const double far : {.62, 1.})
        ring(middle, radius * far, radius * far, qMax(1 / unit, 1.4), lineColour(visual.lines, .5));
    QFont font("Questrial");
    font.setPixelSize(qMax(6, qRound(radius * .075 * unit)));
    painter->setFont(font);
    static constexpr std::array names{"C", "G", "D", "A", "E", "B", "F♯", "D♭", "A♭", "E♭", "B♭", "F"};
    if (visual.lines) {
        painter->setPen(lineColour(visual.lines, 1.6));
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

// ---------------------------------------------------------------- Water

// Where a bar arrives, rings run over the water. They are flat, because it is seen from the side.
void Visualizer::water(double ms) {
    constexpr double lasts = 1.7;
    falling(ms);
    for (auto &moment : between(ms - 1000 * lasts, ms)) {
        const auto &note = notes[moment.index];
        const double since = (ms - note.ms) / 1000, deep = (bottom - edge) * .36;
        for (int count = 0; count < 2; ++count) {
            const double at = (since - count * .24) / (lasts - .24);
            if (at <= 0 || at >= 1)
                continue;
            const double far = Pace::arrive(at) * (70 + 60 * loudOf(note));
            auto colour = paints[note.hand].bright;
            colour.setAlphaF(float((1 - at) * (1 - at) * (.6 - .25 * count)));
            ring({placeOf(note).middle, edge + deep}, far, qMin(far * .2, deep - 2),
                 qMax(1 / unit, 2.2 - 1.2 * at), colour);
        }
    }
}

// What is above the water appears in it again, upside down and shaken by waves. Waves that are
// closer look larger, so their lengths grow with the distance from the far shore. Only what
// was painted is added, or the background would be there twice.
void Visualizer::reflect(QImage &image, const QImage &before, double seconds) const {
    const int shore = qRound(edge * unit), last = upper + before.height(), width = image.width();
    if (last - shore < 2)
        return;
    const double deep = (last - shore) / unit;
    const Rows rows(image); // those above the water are only read from here on
    inParts(shore, last, [&](int first, int end) {
        for (int y = first; y < end; ++y) {
            const double far = (y - shore + .5) / unit, part = far / deep;
            const double phase = 9 * std::log1p(far / 14);
            const double lift = (1.5 + 7 * part) * std::sin(phase * 1.3 - seconds * 1.9);
            const double row = (shore - upper) - 1 - (far * 1.55 + lift) * unit;
            if (row < 0 || row >= shore - upper)
                continue;
            const int at = int(row), down = int((row - at) * 256),
                      below = qMin(at + 1, shore - upper - 1);
            const std::array<const QRgb *, 2> now{rows[upper + at], rows[upper + below]};
            const std::array was{reinterpret_cast<const QRgb *>(before.constScanLine(at)),
                                 reinterpret_cast<const QRgb *>(before.constScanLine(below))};
            const int share = qRound(256 * (.14 + .56 * std::pow(1 - part, 1.4)));
            const double sway = (1.5 + 9 * part) * unit * 256;
            // Two waves along the row, each turned on by a small step
            struct Wave {
                double sine, cosine, turn, more;
                Wave(double start, double step)
                    : sine(std::sin(start)), cosine(std::cos(start)), turn(std::cos(step)),
                      more(std::sin(step)) {}
                double next() {
                    const double value = sine;
                    sine = value * turn + cosine * more;
                    cosine = cosine * turn - value * more;
                    return value;
                }
            } slow(phase - seconds * 1.6, .0042 / unit), quick(phase * 2.3 + seconds * 2.2, -.011 / unit);
            auto out = rows[y];
            for (int x = 0; x < width; ++x) {
                const int place = qBound(0, x * 256 + int(sway * (slow.next() + .45 * quick.next())),
                                         (width - 1) * 256 - 1);
                const int column = place >> 8, right = place & 255;
                // The same four pixels with and without what was painted
                const std::array fresh{now[0][column], now[0][column + 1], now[1][column],
                                       now[1][column + 1]};
                const std::array old{was[0][column], was[0][column + 1], was[1][column],
                                     was[1][column + 1]};
                if (fresh == old)
                    continue;
                const auto added = [&](int bits) {
                    const auto change = [&](size_t i) {
                        return int(fresh[i] >> bits & 255) - int(old[i] >> bits & 255);
                    };
                    const int above = change(0) * (256 - right) + change(1) * right,
                              under = change(2) * (256 - right) + change(3) * right;
                    return ((above * (256 - down) + under * down) >> 16) * share >> 8;
                };
                const auto own = out[x];
                out[x] =
                    qRgb(qBound(0, qRed(own) + added(16), 255), qBound(0, qGreen(own) + added(8), 255),
                         qBound(0, qBlue(own) + added(0), 255));
            }
        }
    });
    // The far shore is a thin line that fades towards both sides.
    const auto line = lineColour(visual.lines, 1.6);
    for (int y = shore; y < qMin(last, shore + qMax(1, qRound(1.5 * unit))); ++y)
        for (int x = 0; x < width; ++x) {
            const double side = 1 - std::abs(2. * x / width - 1);
            const int now = int(256 * line.alphaF() * Pace::calm(qMin(1., side * 2.5)));
            const auto old = rows[y][x];
            const auto mix = [now](int a, int b) { return a + ((b - a) * now >> 8); };
            rows[y][x] = qRgb(mix(qRed(old), line.red()), mix(qGreen(old), line.green()),
                              mix(qBlue(old), line.blue()));
        }
}

// ---------------------------------------------------------------- Petals

// Petals have the notch of a cherry blossom, and what is in the middle of one is round. Smooth
// shapes take long, so several processors share the picture. Each has some rows of it.
void Visualizer::scatter() {
    static const auto shape = [] {
        QPainterPath path;
        path.cubicTo(-.46, -.2, -.5, -.76, -.15, -1);
        path.lineTo(0, -.86);
        path.lineTo(.15, -1);
        path.cubicTo(.5, -.76, .46, -.2, 0, 0);
        return path;
    }();
    QList<QBrush> brushes; // of the hands, for petals and for middles
    for (const auto &paint : std::as_const(paints)) {
        QLinearGradient shades(0, 0, 0, -1); // deeper where it grew
        shades.setColorAt(0, paint.bright);
        shades.setColorAt(.45, paint.base);
        shades.setColorAt(1, paint.pale);
        brushes << shades << paint.bright;
    }
    const double opaque = 1 - .7 * visual.clear / 100;
    inParts(upper, lower, [&](int first, int last) {
        QImage band(canvas->first + first * canvas->step, columns, last - first, canvas->step,
                    QImage::Format_RGB32);
        QPainter own(&band);
        own.setRenderHint(QPainter::Antialiasing);
        own.setPen(Qt::NoPen);
        for (const auto &petal : std::as_const(loose)) {
            const auto at = petal.at * unit - QPointF(0, first);
            const double size = petal.size * unit;
            if (petal.clear < .01 || size < .3 || at.y() + size < -1 || at.y() - size > last - first + 1)
                continue;
            own.resetTransform();
            own.translate(at);
            own.setOpacity(petal.clear * opaque);
            own.setBrush(brushes[2 * petal.hand + petal.round]);
            if (petal.round) {
                own.drawEllipse(QPointF(), size, size);
                continue;
            }
            own.rotate(petal.angle * 360 / tau);
            own.scale(size * (.2 + .8 * std::abs(petal.turned)), size);
            own.drawPath(shape);
        }
    });
    loose.clear();
}

void Visualizer::petals(double ms) {
    constexpr double stays = .55, flies = 3.6; // seconds until the first petal leaves, and that it flies
    const double high = bottom - top, time = ms / 1000;
    // A few are always in the air.
    for (int i = 0; i < visual.trace * 2 / 5; ++i) {
        const double way = time / (9 + 7 * chance(i, 1, 41)) + chance(i, 2, 41);
        const int round = int(std::floor(way));
        const double at = way - round, turn = time * (.8 + chance(i, 3, 41)) + i;
        const double x =
            (chance(i, round, 42) * 1.3 - .3 + .3 * at) * room.wide + 30 * std::sin(turn * .9);
        loose.append({{x, top + high * (1.1 * at - .05)},
                      8 + 7 * chance(i, 4, 41),
                      turn * .8,
                      std::cos(turn * 1.3),
                      0,
                      .55 * qMin(1., 8 * qMin(at, 1 - at))});
    }
    for (auto &moment : between(ms - 1000 * (stays + flies + 1) - 4000, ms)) {
        const auto &note = notes[moment.index];
        const double since = (ms - note.ms) / 1000, held = qMin(4., (note.end - note.ms) / 1000.);
        const auto any = [&](int which) { return chance(moment.index, which, 43); };
        const double left = qMax(stays, held); // while the note sounds, the blossom stays whole
        if (since > left + flies + .5)
            continue;
        const double x = placeOf(note).middle + (any(1) - .5) * 50,
                     y = bottom - high * (.14 + .62 * any(2));
        const double size = (15 + 15 * loudOf(note)) * (.85 + .3 * any(3));
        const double open = Pace::spring(part(since, 0, .45)), turn = any(4) * tau + .5 * open;
        const double whole = 1 - part(since, left, left + .5);
        spot(x, y, size * 1.7, note.hand, .7 * flash(since) * visual.glow / 50.);
        for (int i = 0; i < 5; ++i) {
            const double angle = turn + i * tau / 5, away = since - left - .09 * i;
            if (away <= 0) {
                loose.append({{x, y}, size * open, angle, 1, note.hand, 1});
                continue;
            }
            const double at = part(away, 0, flies);
            if (at >= 1)
                continue;
            // It lets go slowly and sways in the wind while it falls.
            const double phase = tau * chance(moment.index, i, 44),
                         blown = Pace::leave(qMin(1., away / 1.2));
            const QPointF drift(
                blown * (52 * away + 26 * (std::sin(away * 2.1 + phase) - std::sin(phase))),
                blown * (48 * away + 9 * (std::sin(away * 3.3 + phase) - std::sin(phase))));
            loose.append({QPointF(x, y) + drift, size * open,
                          angle + blown * (away * .9 + .5 * std::sin(away * 2.1)),
                          std::cos(blown * (away * 2.2 + phase * .3)), note.hand, 1 - Pace::calm(at)});
        }
        // What is in the middle stays a little longer.
        if (whole > .01) {
            loose.append({{x, y}, size * .1, 0, 1, note.hand, whole * open, true});
            for (int i = 0; i < 5; ++i) {
                const double angle = turn + (i + .5) * tau / 5, far = size * .27 * open;
                loose.append({{x + std::sin(angle) * far, y - std::cos(angle) * far},
                              size * .045,
                              0,
                              1,
                              note.hand,
                              whole * open,
                              true});
            }
        }
    }
    scatter();
}

// ---------------------------------------------------------------- Ribbons

// The highest and the lowest notes, or those of both hands. Between them runs a curve that
// never goes beyond the two pitches beside it (Fritsch and Carlson 1980).
void Visualizer::makeThreads() {
    const bool both = std::ranges::any_of(notes, [](const Note &note) { return note.hand % 2; });
    for (const bool low : {true, false}) {
        QList<Thread> line;
        // Those that are close together would only make it shake, so the outer one of them counts.
        const double close = qMax(45., 60 * 2. * visual.lead / room.wide);
        double first = 0; // of those that are close together
        for (const auto &note : notes) {
            if (both && (note.hand % 2 == 1) != low)
                continue;
            const Thread next{double(note.ms), double(note.key), loudOf(note), double(note.end)};
            if (line.isEmpty() || note.ms - first >= close) {
                line.append(next);
                first = note.ms;
            } else if (low ? next.key < line.last().key : next.key > line.last().key) {
                line.last() = next;
            }
        }
        for (qsizetype i = 1; i + 1 < line.size(); ++i) {
            const auto steep = [&](qsizetype k) {
                return (line[k + 1].key - line[k].key) / (line[k + 1].ms - line[k].ms);
            };
            const double a = steep(i - 1), b = steep(i);
            line[i].slope = a * b <= 0 ? 0 : 2 * a * b / (a + b);
        }
        if (!line.isEmpty())
            threads.append({both && low ? 1 : 0, line});
    }
}

void Visualizer::ribbons(double ms) {
    grid(ms);
    constexpr int fibres = 26;
    const double speed = room.wide / (2. * visual.lead);
    // -1 where it ends on the left, 0 where it sounds and 1 at the right end
    const double behind = present * visual.reach / 100., ahead = room.wide - present;
    const auto sideOf = [&](double x) { return (x - present) / (x < present ? behind : ahead); };
    const double row = (bottom - top) / (highest - lowest + 1);
    const double broad = qBound(24., row * 3.4, 84.) * visual.width / 80.;
    for (const auto &[hand, line] : std::as_const(threads)) {
        const auto &paint = paints[hand];
        const double opaque = (tone.dark ? .28 : .32) * (1 - .8 * visual.clear / 100);
        inParts(0, columns, [&](int first, int last) {
            auto at = std::ranges::upper_bound(line, ms + ((first + .5) / unit - present) / speed, {},
                                               &Thread::ms);
            for (int x = first; x < last; ++x) {
                const double place = (x + .5) / unit, time = ms + (place - present) / speed;
                while (at != line.end() && at->ms <= time)
                    ++at;
                // It comes out of nothing before the first note and ends behind the last one.
                const auto &before = at == line.begin() ? *at : *(at - 1),
                           &after = at == line.end() ? before : *at;
                const double lasts = after.ms - before.ms;
                double key = before.key, slope = 0;
                if (lasts > 0) {
                    const double t = (time - before.ms) / lasts, u = 1 - t;
                    key = before.key * (1 + 2 * t) * u * u + after.key * (1 + 2 * u) * t * t +
                          lasts * (before.slope * t * u * u - after.slope * u * t * t);
                    slope = (6 * t * u * (after.key - before.key) / lasts +
                             before.slope * u * (1 - 3 * t) + after.slope * t * (3 * t - 2));
                }
                const double since = (time - before.ms) / 1000, quiet = (time - before.end) / 1000;
                const double soon = at == line.end() ? 9 : (after.ms - time) / 1000;
                const double heard = at == line.begin() ? 0 : 1 - Pace::calm(part(quiet, .6, 1.8));
                const double strength = qMax(heard, 1 - Pace::calm(part(soon, .2, 1)));
                const double side = sideOf(place);
                const double coming = .62 * (1 - Pace::calm(qMax(0., side))) + .05,
                             gone = 1 - Pace::leave(qBound(0., -side, 1.));
                const double clear =
                    strength * opaque * std::lerp(gone, coming, Pace::calm(part(side, -.03, .03)));
                if (clear < .01)
                    continue;
                // Wider where it is loud, and a little wider where the note has just begun. What is
                // left of the one before goes as the new one comes, or there would be a step.
                const double come = since < 0 ? 0 : Pace::calm(part(since, 0, .14));
                const auto left = [&](const Thread &note) {
                    return note.loud * std::exp(-qMax(0., time - note.ms) / 500);
                };
                const double swell = since < 0 ? 0
                                               : std::lerp(at - line.begin() > 1 ? left(*(at - 2)) : 0,
                                                           left(before), come);
                const double loud = std::lerp(
                    before.loud, after.loud, lasts > 0 ? Pace::calm(part(time, before.ms, after.ms)) : 0);
                const double half = broad * (.55 + .35 * loud + .4 * swell) / 2;
                const double y = heightOf(0) + (heightOf(1) - heightOf(0)) * key;
                const double steep = std::hypot(1, slope * row / speed),
                             thick = steep * qMax(1.15, 2.6 * half / fibres) * unit;
                const double twist = time * .0019 + ms * .00032,
                             balance = .78 * std::cos(twist + 1.1), // keeps it around the pitch
                    hot = side < 0 && since >= 0 ? .5 * std::exp(side * 9) : 0;
                for (int i = 0; i < fibres; ++i) {
                    const double across = double(i) / (fibres - 1);
                    const double turn = twist + across * 2.2;
                    const double middle =
                        (y + half * steep * (std::cos(turn) * (.55 + .45 * across) - .775 * balance)) *
                        unit;
                    // Its front is bright, and its back is in the shade.
                    const double lit = .5 + .5 * std::sin(turn + .6);
                    const auto &from = paint.black, &to = lit > .5 ? paint.pale : paint.base;
                    const double mix = lit > .5 ? 2 * lit - 1 : 2 * lit;
                    const auto &start = lit > .5 ? paint.base : from;
                    const int red = int(std::lerp(start.red(), to.red(), mix)),
                              green = int(std::lerp(start.green(), to.green(), mix)),
                              blue = int(std::lerp(start.blue(), to.blue(), mix));
                    const double power = qMin(1., clear * (.45 + .8 * lit + hot));
                    for (int pixel = qMax(upper, qFloor(middle - thick));
                         pixel <= qMin(lower - 1, qCeil(middle + thick)); ++pixel) {
                        const double cover =
                            qBound(0., thick / 2 + .5 - std::abs(pixel + .5 - middle), 1.);
                        const int share = int(256 * power * cover);
                        if (share <= 0)
                            continue;
                        auto &out = (*canvas)[pixel][x];
                        const auto blend = [share](int a, int b) { return a + ((b - a) * share >> 8); };
                        out = qRgb(blend(qRed(out), red), blend(qGreen(out), green),
                                   blend(qBlue(out), blue));
                    }
                }
            }
        });
    }
    // Every note is a bead, also those between the two ribbons.
    auto seen = between(shown(ms).first, std::lerp(ms, shown(ms).second, .8));
    for (auto &moment : seen) {
        const auto &note = notes[moment.index];
        moment.since = (ms - note.ms) / 1000;
        moment.over = (ms - note.end) / 1000;
        const double x = present + (note.ms - ms) * speed, y = heightOf(note.key), side = sideOf(x);
        if (x < present - behind - 20 || x > room.wide)
            continue;
        const double clear = side > 0 ? .5 * (1 - Pace::calm(side)) : 1 - Pace::calm(-side);
        const double size = (moment.since < 0 ? 2.4
                                              : 2.4 + (1.6 + 2.6 * loudOf(note)) *
                                                          Pace::spring(part(moment.since, 0, .3)));
        spot(x, y, size * 2.6, note.hand, (.2 + .9 * flash(moment.since)) * clear * visual.glow / 50.);
        auto colour = tone.dark ? paints[note.hand].pale : paints[note.hand].bright;
        colour.setAlphaF(float(clear));
        painter->setPen(Qt::NoPen);
        painter->setBrush(colour);
        painter->drawEllipse(QPointF(x, y) * unit, size * unit, size * unit);
        sparksOf(moment, x, y);
    }
}

void Visualizer::paint(QImage &image, int ms, double turn, double share) {
    if (share <= 0 || bottom - top < 8)
        return;
    if (qAbs(turn - keyTurn) >= .5 || (turn == 0 && keyTurn != 0))
        mixColours(turn);
    // A small picture can have a row less than its width tells.
    upper = qRound(top * unit);
    lower = qMin(image.height(), qRound(bottom * unit));
    // Everything appears softly below the upper edge, so some rows are mixed with what was there.
    const int soft = share < 1 ? lower - upper : qMin(lower - upper, qRound(90 * unit));
    const bool wet = visual.kind == Visuals::Mirrored;
    const auto before = image.copy(0, upper, image.width(), wet ? lower - upper : soft);
    const Rows rows(image);
    QPainter own(&image);
    own.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    own.setClipRect(0, upper, image.width(), lower - upper);
    painter = &own;
    canvas = &rows;
    columns = image.width();
    const double at = ms - piano.shift;
    switch (visual.kind) {
    case Visuals::Falling:
    case Visuals::Glowing:
    case Visuals::Outlined:
        falling(at);
        break;
    case Visuals::Rising:
        rising(at);
        break;
    case Visuals::Roll:
        roll(at);
        break;
    case Visuals::Ripples:
        ripples(at);
        break;
    case Visuals::Stars:
        stars(at);
        break;
    case Visuals::Constellation:
        constellation(at);
        break;
    case Visuals::Fireworks:
        fireworks(at);
        break;
    case Visuals::Circle:
        wheel(at);
        break;
    case Visuals::Mirrored:
        water(at);
        break;
    case Visuals::Petals:
        petals(at);
        break;
    default:
        ribbons(at);
    }
    own.end();
    painter = nullptr;
    canvas = nullptr;
    works->paint(image, upper, wet ? qRound(edge * unit) : lower, at / 1000);
    if (wet)
        reflect(image, before, at / 1000);
    write(image, at);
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
