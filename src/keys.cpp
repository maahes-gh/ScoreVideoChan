// The keys of the piano below the score, flat or with a height. Lengths are in pixels of the room.
#include "parts.h"
#include "stage.h"
#include <cmath>
#include <emmintrin.h>
#include <numbers>

namespace {
constexpr double blackPart = .66; // the length of a black key, as a part of that of a white one
constexpr double settled = 34;    // below the edge of the keys, see settle
// Keys with a height. The light of a note is a small lamp behind its key, so the black ones
// throw long shadows on the white ones.
constexpr double nosePart = .1;       // that is seen of a black key, as a part of its length
constexpr double lip = .065;          // that is seen of the front of a white key, the same
constexpr double sunkLip = lip * .45; // the same while it is held down
constexpr double behind = 26;         // from the lamp to the edge of the keys
constexpr double lean = .23;          // the height of a black key, as a part of that of the lamp
constexpr int cell = 2, across = 340; // the light is kept in cells, up to this distance

// The light that arrives when nothing is in its way.
double falloff(double x, double y) {
    const double part = 1 - x * x / (across * across);
    return part <= 0 ? 0 : part * part / std::pow(1 + x * x / (62. * 62), 1.1) / (1 + y * y / 9e4);
}

// Whether the way from one point to another goes through a box.
bool meets(QPointF from, QPointF to, const QRectF &box) {
    double enter = 0, leave = 1;
    const auto between = [&](double a, double b, double low, double high) {
        const double way = b - a;
        if (std::abs(way) < 1e-9)
            return a > low && a < high;
        const double one = (low - a) / way, two = (high - a) / way;
        enter = std::max(enter, std::min(one, two));
        leave = std::min(leave, std::max(one, two));
        return enter < leave;
    };
    return between(from.x(), to.x(), box.left(), box.right()) &&
           between(from.y(), to.y(), box.top(), box.bottom());
}

// The colours of the keys have a trace of the light around them, but no more than their
// ground: on grey they would look muddy.
struct Shades {
    double chroma, hue;
    QColor operator()(double lightness, double more = 1) const {
        return colourOf(Tint{lightness, chroma * more, hue});
    }
};
Shades shadesOf(const Ground &ground, const Piano &piano) {
    if (!ground.tone.dark)
        return {.008, tintOf(ground.tone.paper).hue};
    const auto paper = tintOf(ground.tone.paper);
    if (piano.colour == 1 && paper.chroma < .008) // nor with white light
        return {0, 0};
    const double grey = greyness(ground.mean);
    return {.022 * (1 - grey) + qMin(paper.chroma, .01) * grey,
            tintOf(grey < 1 ? ground.accent : ground.tone.paper).hue};
}

// The upper face of a black key and its front, where it catches the light of the room. The
// sides slope, so both are narrower than the key.
std::pair<QRectF, QPainterPath> facesOf(double middle, double width, double edge, double end) {
    const double bend = end - (end - edge) * nosePart;
    const QRectF face(middle - width / 2 + 3.2, edge - 6, width - 6.4, bend - edge + 6);
    QPainterPath nose;
    nose.moveTo(face.left(), end - 2.5);
    nose.lineTo(face.left(), bend + 5);
    nose.quadTo(face.left(), bend - 2, middle, bend - 2);
    nose.quadTo(face.right(), bend - 2, face.right(), bend + 5);
    nose.lineTo(face.right(), end - 2.5);
    nose.closeSubpath();
    return {face, nose};
}

// The upper face of a white key, which is round where it ends, and the front below it.
struct Ivory {
    QRectF box, front;
    QPainterPath face;
};
Ivory ivoryOf(double middle, double white, double edge, double low, double high) {
    const QRectF box(middle - white / 2 + .9, edge - 8, white - 1.8, low - edge + 8);
    QPainterPath face;
    face.addRoundedRect(box, 3, 3);
    return {box, {box.left() + .6, low - 4, box.width() - 1.2, high + 4 - low}, face};
}
// The light that a key sends back: all of it from above, less from the front.
void answerWith(QPainter &surface, const Ivory &key) {
    surface.fillRect(key.front, QColor(90, 0, 0));
    surface.fillPath(key.face, QColor(255, 0, 0));
}

// Shades from one row or column to another
QLinearGradient down(double from, double to, const QGradientStops &stops) {
    QLinearGradient shades(0, from, 0, to);
    shades.setStops(stops);
    return shades;
}
QLinearGradient along(double from, double to, const QGradientStops &stops) {
    QLinearGradient shades(from, 0, to, 0);
    shades.setStops(stops);
    return shades;
}

// The room is darker towards its sides.
void shadeSides(QPainter &painter, double wide, double edge, double height, int shade) {
    const double deep = wide * 31 / 96;
    for (const bool left : {true, false}) {
        QLinearGradient side(left ? 0 : wide, 0, left ? deep : wide - deep, 0);
        side.setColorAt(0, QColor(0, 0, 0, shade));
        side.setColorAt(1, Qt::transparent);
        painter.fillRect(QRectF(left ? 0 : wide - deep, edge, deep, height), side);
    }
}

QColor mixed(const QColor &a, const QColor &b, double part) {
    const auto mix = [part](int x, int y) { return qBound(0, qRound(x + (y - x) * part), 255); };
    return {mix(a.red(), b.red()), mix(a.green(), b.green()), mix(a.blue(), b.blue())};
}
} // namespace

bool Room::black(int key) { return (0b010101001010 >> key % 12) & 1; }

int Room::whites() const {
    int count = 0;
    for (int key = lowest; key <= highest; ++key)
        count += !black(key);
    return count;
}

std::array<KeyPlace, 88> Room::places() const {
    // The black ones do not sit in the middle between the white ones.
    constexpr std::array<double, 12> aside{0, -.12, 0, .12, 0, 0, -.15, 0, 0, 0, .15, 0};
    const double each = white();
    int place = 0; // of the next white one
    for (int key = Note::lowest; key < lowest; ++key)
        place -= !black(key);
    std::array<KeyPlace, 88> all{};
    for (int key = Note::lowest; key <= Note::highest; ++key) {
        const bool raised = black(key);
        all[size_t(key - Note::lowest)] =
            raised ? KeyPlace{(place + aside[size_t(key % 12)]) * each, each * .62, true}
                   : KeyPlace{(place + .5) * each, each, false};
        place += !raised;
    }
    return all;
}

void Keyboard::placeKeys() {
    const double height = piano.rows(), edge = room.high - height, deep = height * blackPart;
    const double low = room.high - height * sunkLip;
    const auto places = room.places();
    for (size_t key = 0; key < keys.size(); ++key) {
        auto &k = keys[key];
        static_cast<KeyPlace &>(k) = places[key];
        QPainterPath shape;
        if (k.black)
            shape.addRoundedRect(QRectF(k.middle - k.width / 2, edge - 6, k.width, deep + 6), 2.5, 2.5);
        else if (piano.solid)
            shape = ivoryOf(k.middle, white, edge, low, room.high).face;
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
    const double height = piano.rows(), edge = room.high - height, deep = height * blackPart;
    QPainter painter(&ground.image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(unit, unit);
    painter.setClipRect(QRectF(0, edge, room.wide, height));
    const auto tinted = shadesOf(ground, piano);
    const double body = ground.tone.dark ? .86 : .985;
    QLinearGradient ivory(0, edge, 0, room.high);
    ivory.setColorAt(0, tinted(body - .1));
    ivory.setColorAt(.09, tinted(body));
    ivory.setColorAt(.6, tinted(body - .01));
    ivory.setColorAt(1, tinted(body - .27));
    painter.fillRect(QRectF(0, edge, room.wide, height), ivory);
    for (int i = 1; i < room.whites(); ++i) {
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
    shadeSides(painter, room.wide, edge, height, ground.tone.dark ? 110 : 52);
}

// The keys seen from above and slightly from the front: the white ones are rounded, the
// black ones stand on them. They are darker than flat ones, or no light could be seen.
void Keyboard::paintSolid(Ground &ground) {
    const double height = piano.rows(), edge = room.high - height, deep = height * blackPart;
    const double low = room.high - height * lip;
    const auto tinted = shadesOf(ground, piano);
    const bool dark = ground.tone.dark;
    const double body = dark ? .54 : .88;
    surface = QImage(ground.image.size(), QImage::Format_RGB32);
    surface.fill(Qt::black);
    QPainter painter(&ground.image), answer(&surface);
    const auto prepare = [&](QPainter &p) {
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(unit, unit);
        p.setClipRect(QRectF(0, edge, room.wide, height));
        p.setPen(Qt::NoPen);
    };
    prepare(painter);
    prepare(answer);
    const QColor none(0, 0, 0, 0), bright(255, 255, 255, dark ? 60 : 130);
    painter.fillRect(QRectF(0, edge, room.wide, height), tinted(dark ? .1 : .3, 1.5));
    const auto ivory = down(edge, low,
                            {{0, tinted(body - .16)},
                             {.2, tinted(body - .03)},
                             {.75, tinted(body)},
                             {1, tinted(body + .03)}});
    const auto apron = down(low, room.high, {{0, tinted(body - .16)}, {1, tinted(body - .36)}});
    for (int i = 0; i < room.whites(); ++i) {
        const auto key = ivoryOf((i + .5) * white, white, edge, low, room.high);
        const double left = key.box.left(), wide = key.box.width();
        painter.fillRect(key.front, apron);
        painter.fillPath(key.face, ivory);
        painter.fillPath(
            key.face,
            along(left, left + wide, {{0, bright}, {.07, none}, {.88, none}, {1, QColor(0, 0, 0, 46)}}));
        painter.fillRect(QRectF(left + 3, low - 1.6, wide - 6, 1.2), bright);
        answerWith(answer, key);
    }
    answer.end();
    // Below the black keys, a white one is there in both of its positions.
    const int first = qFloor((low - 6) * unit);
    ends[0] = surface.copy(0, first, width, surface.height() - first);
    ends[1] = QImage(ends[0].size(), QImage::Format_RGB32);
    ends[1].fill(Qt::black);
    QPainter lower(&ends[1]);
    lower.setRenderHint(QPainter::Antialiasing);
    lower.translate(0, -first);
    lower.scale(unit, unit);
    for (int i = 0; i < room.whites(); ++i)
        answerWith(lower,
                   ivoryOf((i + .5) * white, white, edge, room.high - height * sunkLip, room.high));
    answer.begin(&surface);
    prepare(answer);
    for (const auto &key : keys) {
        if (!key.black)
            continue;
        const double left = key.middle - key.width / 2, right = left + key.width, end = edge + deep;
        const double bend = end - deep * nosePart;
        // It keeps the light of the room from the keys around it.
        const QColor shade(0, 0, 0, dark ? 120 : 80);
        painter.fillRect(QRectF(right, edge, 13, deep - 3),
                         along(right, right + 13, {{0, shade}, {1, none}}));
        painter.fillRect(QRectF(left - 5, edge, 5, deep - 3),
                         along(left - 5, left, {{0, none}, {1, shade}}));
        QPainterPath below;
        below.addRoundedRect(QRectF(left + 1, end - 8, key.width + 6, 19), 7, 7);
        painter.fillPath(below, down(end, end + 11, {{0, shade}, {1, none}}));
        painter.setBrush(tinted(.07, 1.5));
        painter.drawPath(key.shape);
        const auto [face, nose] = facesOf(key.middle, key.width, edge, end);
        painter.fillRect(QRectF(left + .8, edge, 2.4, bend - edge), tinted(dark ? .24 : .34, 1.6));
        painter.setBrush(
            down(edge, bend, {{0, tinted(.13, 1.6)}, {.7, tinted(.19, 1.6)}, {1, tinted(.25, 1.6)}}));
        painter.drawRoundedRect(face, 2, 2);
        painter.fillRect(face, along(face.left(), face.right(),
                                     {{0, QColor(255, 255, 255, 26)}, {.3, none}, {1, none}}));
        painter.fillPath(
            nose,
            down(bend - 2, end, {{0, tinted(.48, 1.6)}, {.35, tinted(.34, 1.6)}, {1, tinted(.2, 1.6)}}));
        answer.fillPath(key.shape, QColor(0, 30, 0));
        answer.fillRect(face, QColor(0, 46, 0));
        answer.fillPath(nose, QColor(0, 110, 0));
    }
    shadeSides(painter, room.wide, edge, height, dark ? 90 : 52);
}

// How much light of a key arrives in every cell of the white ones around it.
const QVector<float> &Keyboard::raysOf(int which) {
    auto &cells = rays[size_t(which)];
    if (!cells.isEmpty())
        return cells;
    const double edge = room.high - piano.rows(), end = edge + piano.rows() * blackPart;
    const double middle = keys[size_t(which)].middle, left = std::floor(middle / cell) * cell - across;
    const int rows = piano.rows() / cell + 1;
    constexpr int columns = 2 * across / cell;
    QList<QRectF> boxes;
    for (const auto &key : keys)
        if (key.black && std::abs(key.middle - middle) < across) {
            // Three of them make the corners in front round.
            const double half = key.width / 2;
            for (const auto &[in, less] : {std::pair(0., 9.), {2.2, 4.}, {5., 0.}})
                boxes.append({key.middle - half + in, edge, key.width - 2 * in, end - edge - less});
        }
    QVector<float> sharp(columns * rows);
    auto out = sharp.data();
    inParts(0, rows, [&](int first, int last) {
        for (int row = first; row < last; ++row)
            for (int column = 0; column < columns; ++column) {
                QPointF at(left + (column + .5) * cell, edge + (row + .5) * cell);
                // Below a black key goes on what is beside it, or its edge would be dark.
                for (const auto &box : boxes)
                    if (box.contains(at) && at.y() < end - 9)
                        at.setX(at.x() < box.center().x() ? box.left() - .1 : box.right() + .1);
                int open = 0;
                constexpr int lamps = 5; // side by side, they make the shadows soft
                for (int i = 0; i < lamps; ++i) {
                    const QPointF lamp(middle + (i - lamps / 2) * 3.5, edge - behind);
                    const auto above = at + (lamp - at) * lean; // here the light is above the keys
                    open += std::ranges::none_of(boxes, [&](auto &box) { return meets(at, above, box); });
                }
                out[row * columns + column] =
                    float(falloff(at.x() - middle, at.y() - edge) * (.1 + .9 * open / lamps));
            }
    });
    // The average of the neighbours hides the cells.
    cells.resize(sharp.size());
    for (int row = 0; row < rows; ++row)
        for (int column = 0; column < columns; ++column) {
            float sum = 0;
            for (int y : {row - 1, row, row + 1})
                for (int x : {column - 1, column, column + 1})
                    sum += out[qBound(0, y, rows - 1) * columns + qBound(0, x, columns - 1)];
            cells[row * columns + column] = sum / 9;
        }
    return cells;
}

// A key that is held down ends lower, and so does the light on it.
void Keyboard::sink(const std::array<Held, 88> &held) {
    for (size_t i = 0; i < keys.size(); ++i) {
        const bool now = held[i].level > .5;
        if (keys[i].black || now == sunk[i] || !room.shows(int(i) + Note::lowest))
            continue;
        sunk[i] = now;
        const auto &rows = ends[now];
        const int left = qRound((keys[i].middle - white / 2) * unit);
        const int right = qRound((keys[i].middle + white / 2) * unit);
        for (int y = 0, first = surface.height() - rows.height(); y < rows.height(); ++y)
            std::copy_n(reinterpret_cast<const QRgb *>(rows.constScanLine(y)) + left, right - left,
                        reinterpret_cast<QRgb *>(surface.scanLine(first + y)) + left);
    }
}

// The light of the keys that sound falls on the others.
void Keyboard::illuminate(const QList<Sounding> &sounding) {
    const int columns = qCeil(room.wide / cell), rows = piano.rows() / cell + 1;
    constexpr int wide = 2 * across / cell;
    const double edge = room.high - piano.rows();
    const double much = 2.1 * qMax(.4, qMax(piano.bar, piano.beam) / 60.);
    struct Lamp {
        const float *rays;
        double middle;
        int left;
        float part[3];
    };
    QList<Lamp> lamps;
    for (const auto &[index, since, over] : sounding) {
        const auto &note = notes[index];
        const double power = much * ringing(since, over) * strength(note);
        if (power < .01)
            continue;
        const int key = note.key - Note::lowest;
        const double middle = keys[size_t(key)].middle;
        Lamp lamp{raysOf(key).constData(), middle, int(std::floor(middle / cell)) - across / cell, {}};
        for (int k = 0; k < 3; ++k)
            lamp.part[k] = float(power * (.25 + .75 * lights[note.hand].part[k]));
        lamps.append(lamp);
    }
    if (lamps.isEmpty())
        return;
    shone.resize(qsizetype(columns) * rows * 3);
    const auto on = shone.data();
    inParts(0, rows, [&](int first, int last) {
        std::fill(on + qsizetype(first) * columns * 3, on + qsizetype(last) * columns * 3, 0.f);
        for (const auto &lamp : lamps)
            for (int row = first; row < last; ++row) {
                const int begin = qMax(0, lamp.left), end = qMin(columns, lamp.left + wide);
                auto in = lamp.rays + qsizetype(row) * wide + begin - lamp.left;
                auto out = on + (qsizetype(row) * columns + begin) * 3;
                for (int x = begin; x < end; ++x, ++in, out += 3)
                    for (int k = 0; k < 3; ++k)
                        out[k] += *in * lamp.part[k];
            }
    });
    // Where a pixel is between the cells
    struct Between {
        int first, second;
        float share;
    };
    const auto between = [](double at, int count) {
        at = qBound(0., at / cell - .5, count - 1.);
        const int first = int(at);
        return Between{first, qMin(first + 1, count - 1), float(at - first)};
    };
    std::vector<Between> places(size_t(qMax(0, width)));
    for (int x = 0; x < width; ++x)
        places[size_t(x)] = between((x + .5) / unit, columns);
    const auto lit = light.data();
    inParts(top, to, [&](int first, int last) {
        std::vector<float> line(size_t(columns) * 3 + 1); // four numbers are read at a time
        const auto rgb = _mm_castsi128_ps(_mm_setr_epi32(-1, -1, -1, 0));
        for (int y = first; y < last; ++y) {
            const double down = (y + .5) / unit - edge;
            const auto [upper, lower, share] = between(down, rows);
            const auto above = on + qsizetype(upper) * columns * 3,
                       below = on + qsizetype(lower) * columns * 3;
            for (int i = 0; i < columns * 3; ++i)
                line[size_t(i)] = above[i] + (below[i] - above[i]) * share;
            const auto answer = reinterpret_cast<const QRgb *>(surface.constScanLine(y));
            const auto out = lit + qsizetype(y - from) * width * 3;
            for (int x = 0; x < width; ++x)
                if (const int back = qRed(answer[x])) {
                    const auto &at = places[size_t(x)];
                    const auto a = _mm_loadu_ps(&line[size_t(at.first) * 3]),
                               b = _mm_loadu_ps(&line[size_t(at.second) * 3]);
                    const auto falls = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), _mm_set1_ps(at.share)));
                    const auto sent =
                        _mm_div_ps(_mm_mul_ps(falls, _mm_set1_ps(float(back))), _mm_set1_ps(255));
                    if (x + 1 < width) {
                        _mm_storeu_ps(out + x * 3,
                                      _mm_add_ps(_mm_loadu_ps(out + x * 3), _mm_and_ps(sent, rgb)));
                        continue;
                    }
                    alignas(16) float three[4]; // the next number belongs to another row
                    _mm_store_ps(three, sent);
                    for (int k = 0; k < 3; ++k)
                        out[x * 3 + k] += three[k];
                }
            // Nothing is in the way of the light above the black keys.
            if (down > piano.rows() * blackPart)
                continue;
            for (const auto &key : keys) {
                if (!key.black)
                    continue;
                float sum[3]{};
                for (const auto &lamp : lamps) {
                    const auto near = float(falloff(key.middle - lamp.middle, down) / 255);
                    for (int k = 0; k < 3; ++k)
                        sum[k] += near * lamp.part[k];
                }
                const int begin = qMax(0, int((key.middle - key.width / 2) * unit));
                const int end = qMin(width, int((key.middle + key.width / 2) * unit) + 1);
                for (int x = begin; x < end; ++x)
                    for (int k = 0; k < 3; ++k)
                        out[x * 3 + k] += sum[k] * float(qGreen(answer[x]));
            }
        }
    });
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

std::array<Keyboard::Held, 88> Keyboard::heldBy(const QList<Sounding> &sounding) const {
    std::array<Held, 88> held{};
    for (const auto &[index, since, over] : sounding) {
        const auto &note = notes[index];
        const double level = qMin(1., (since + .012) / .035) * (over > 0 ? qMax(0., 1 - over / .11) : 1);
        if (auto &key = held[size_t(note.key - Note::lowest)]; level > 0 && level >= key.level)
            key = {level, note.hand};
    }
    return held;
}

void Keyboard::press(QImage &image, const std::array<Held, 88> &held) const {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(unit, unit);
    painter.setPen(Qt::NoPen);
    const double edge = top / unit, height = piano.rows();
    painter.setClipRect(QRectF(0, edge, room.wide, room.high - edge));
    for (size_t i = 0; i < keys.size(); ++i) {
        if (!(held[i].level > 0))
            continue;
        const auto &key = keys[i];
        const auto paint = paints[held[i].hand];
        const double end = key.shape.boundingRect().bottom();
        auto far = mixed(paint, Qt::white, key.black ? .45 : .8);
        far.setAlphaF(float(1 - bare * .7)); // see settle
        const auto fill = down(edge, end,
                               {{0, far},
                                {.35, mixed(paint, Qt::white, key.black ? .05 : .3)},
                                {1, mixed(paint, Qt::black, key.black ? .3 : .22)}});
        painter.setOpacity(held[i].level);
        if (piano.solid && !key.black) { // its end covers where it was at rest
            const double rest = room.high - height * lip - 4;
            painter.fillRect(QRectF(key.middle - white / 2, rest, white, room.high - rest),
                             mixed(paint, Qt::black, .8));
            painter.fillRect(
                ivoryOf(key.middle, white, edge, end, room.high).front,
                down(end, room.high,
                     {{0, mixed(paint, Qt::black, .42)}, {1, mixed(paint, Qt::black, .62)}}));
        }
        painter.setBrush(fill);
        painter.drawPath(key.shape);
        if (key.black && piano.solid) {
            // It shines from inside, less at its sloping sides and at the front.
            const auto [face, nose] = facesOf(key.middle, key.width, edge, end);
            painter.fillPath(key.shape, QColor(0, 0, 0, 70));
            painter.setBrush(fill);
            painter.drawRoundedRect(face, 2, 2);
            painter.fillPath(nose, mixed(paint, Qt::white, .45));
        } else if (key.black) // the front is lower and catches less light
            painter.fillRect(QRectF(key.middle - key.width / 2 + 3, end - 6, key.width - 6, 4),
                             mixed(paint, Qt::black, .55));
        else // it has sunk between its neighbours
            for (const double side : {-1., 1.}) {
                const double x = key.middle + side * key.width / 2;
                painter.fillPath(
                    key.shape, along(x, x - side * 7, {{0, QColor(0, 0, 0, 95)}, {1, Qt::transparent}}));
            }
        if (piano.solid && !key.black)
            painter.fillRect(QRectF(key.middle - white / 2 + 4, end - 1.6, white - 8, 1.2),
                             QColor(255, 255, 255, 110));
    }
}
