#include "flow.h"
#include "lettering.h"
#include "parts.h"
#include "thumbnail.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double gap = 4;           // between systems whose staves are not alike
constexpr int fine = 64;            // places in one space
constexpr int always = 0;           // the place of what does not wait for the music
constexpr quint16 silent = 1 << 15; // what appears without a light, alone: a clef and the like
constexpr int largest = silent - 2;
constexpr int beat = 20;                    // ms between two places of the camera
constexpr double calm = 420;                // ms over which it is averaged, twice
constexpr double appears = 110;             // ms
constexpr double rests = 900, fades = 1800; // ms until a note goes back, and how long that takes
constexpr int quarter = 4;                  // the light is drawn with fewer pixels
constexpr double usualSize = 28;            // pixels for one space at 100%, if there is room
constexpr int block = 32;                   // pixels of a row that are looked at together
constexpr double lead = 30;                 // spaces by which a word or a line may begin earlier

double between(double low, double high, double part) { return low + (high - low) * part; }

// A part of a colour that is multiplied with its alpha
QRgb weaker(QRgb pixel, float part) {
    const auto less = [part](int value) { return int(float(value) * part + .5f); };
    return qRgba(less(qRed(pixel)), less(qGreen(pixel)), less(qBlue(pixel)), less(qAlpha(pixel)));
}

double eased(double part) {
    part = qBound(0., part, 1.);
    return part * part * (3 - 2 * part);
}

// The larger of the two, without a corner where they meet
double softMax(double a, double b, double soft) {
    return (a + b + std::sqrt((a - b) * (a - b) + soft * soft)) / 2;
}

// Averages a row or a column of numbers. Beyond the ends there is nothing.
void smooth(float *line, int count, qsizetype step, int radius, QVector<float> &copy) {
    copy.resize(count);
    for (int i = 0; i < count; ++i)
        copy[i] = line[i * step];
    float sum = 0;
    for (int i = 0; i < qMin(radius, count); ++i)
        sum += copy[i];
    const float share = 1.f / float(2 * radius + 1);
    for (int i = 0; i < count; ++i) {
        if (i + radius < count)
            sum += copy[i + radius];
        line[i * step] = sum * share;
        if (i - radius >= 0)
            sum -= copy[i - radius];
    }
}

void spread(QVector<float> &field, int width, int radius) {
    const int height = int(field.size() / width);
    if (radius < 1)
        return;
    const auto parts = field.data();
    for (int time = 0; time < 3; ++time) {
        inParts(0, height, [&](int from, int to) {
            QVector<float> copy;
            for (int y = from; y < to; ++y)
                smooth(parts + qsizetype(y) * width, width, 1, radius, copy);
        });
        inParts(0, width, [&](int from, int to) {
            QVector<float> copy;
            for (int x = from; x < to; ++x)
                smooth(parts + x, height, width, radius, copy);
        });
    }
}

// The size in which the systems are drawn. One of its own for every step of the zoom would
// take too long.
double stepped(double scale) {
    const double steps = std::log2(scale / usualSize) * 4, whole = std::round(steps);
    const double rounded = qAbs(steps - whole) < 1e-9 ? whole : std::ceil(steps);
    const double enough = usualSize * std::pow(2, rounded / 4);
    return enough * qBound(1., 64 / enough, 2.); // large ones need too much memory
}

// Lays the light around the notes that have just sounded: below the ink on paper, or onto a
// layer of its own. It is given with fewer pixels than the picture.
void shineOver(Sheet &sheet, const Ribbon::View &view, int light, QVector<float> glow) {
    const int width = sheet.notes.width(), height = sheet.notes.height();
    const int across = width / quarter + 1, down = height / quarter + 1;
    const Rows rows(sheet.notes);
    // A small bright light and a wide one
    auto far = glow;
    spread(glow, across, qRound(view.scale * .32 / quarter));
    spread(far, across, qRound(view.scale * 1.1 / quarter));
    const float strength = float(light) / 100 * (view.dark ? 1.15f : 1.5f);
    for (qsizetype i = 0; i < glow.size(); ++i) {
        const float power = strength * (.75f * glow[i] + 1.9f * far[i]);
        glow[i] = power < .002f ? 0 : 1 - std::exp(-power * 1.7f);
    }
    const int colour[]{view.light.red(), view.light.green(), view.light.blue()};
    const bool layered = !sheet.pictures.isNull();
    const Rows layer(layered ? sheet.pictures : sheet.notes);
    inParts(0, height, [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const float v = qBound(0.f, (float(y) + .5f) / quarter - .5f, float(down - 1));
            const int up = qMin(int(v), down - 2);
            const float low = v - float(up);
            const auto near = glow.constData() + qsizetype(up) * across;
            if (std::all_of(near, near + 2 * across, [](float value) { return value <= 0; }))
                continue;
            const auto out = layer[y];
            const auto ink = rows[y];
            for (int x = 0; x < width; ++x) {
                const float u = qMax(0.f, (float(x) + .5f) / quarter - .5f);
                const int at = qMin(int(u), across - 2);
                const float right = u - float(at);
                const float above = near[at] + (near[at + 1] - near[at]) * right,
                            below =
                                near[at + across] + (near[at + across + 1] - near[at + across]) * right;
                const float part = above + (below - above) * low;
                if (part < .003f)
                    continue;
                if (!layered) { // below the ink
                    const auto under = [&](int value, int k) {
                        return qRound(float(value) * (1 - part * float(255 - colour[k]) / 255.f));
                    };
                    out[x] =
                        qRgb(under(qRed(out[x]), 0), under(qGreen(out[x]), 1), under(qBlue(out[x]), 2));
                    continue;
                }
                // The notes stay clear in it.
                const float cover = 1 - .7f * float(255 - qGray(ink[x])) / 255.f;
                const int alpha = qRound(255 * part * cover);
                const int left = 255 - alpha;
                const QRgb old = out[x];
                const auto over = [&](int k, int value) {
                    return (colour[k] * alpha + value * left) / 255;
                };
                out[x] = qRgba(over(0, qRed(old)), over(1, qGreen(old)), over(2, qBlue(old)),
                               alpha + qAlpha(old) * left / 255);
            }
        }
    });
}
} // namespace

// A system in a fixed size: what is always there, and what appears together with the place
// at which every pixel does.
struct Ribbon::Raster {
    int width = 0, height = 0;
    double scale = 0; // pixels for one space
    double left = 0;  // on the page
    double start = 0; // the same for the first of its places
    double unit = 1;  // of the page for one space
    int ticks = fine; // places in one space
    QVector<uchar> base, ink;
    QVector<quint16> places;
    QImage colours;       // of what is not black, on white, null without any
    QImage pictures;      // null without any
    int blocks = 0;       // in a row
    QVector<char> filled; // whether there is anything at all in each of them
    qint64 bytes() const {
        return qint64(base.size()) * 4 + colours.sizeInBytes() + pictures.sizeInBytes();
    }
};

std::shared_ptr<Ribbon> Ribbon::of(const Assets &a, Kind kind) {
    const std::lock_guard lock(a.ribbonGuard);
    auto &ribbon = a.ribbons[size_t(kind)];
    if (!ribbon)
        ribbon = std::make_shared<Ribbon>(a, kind);
    return ribbon;
}

// The one without line breaks if it is there
static const Engraving &lineOf(const Assets &a) {
    return a.line ? static_cast<const Engraving &>(*a.line) : a;
}

Ribbon::Ribbon(const Assets &a, Kind k)
    : data(k == Running ? lineOf(a) : a), bars(k == Running && a.line ? a.line->bars : a.music.bars),
      runs(a.runs), duration(a.duration), kind(k), room(roomOf(a)) {
    placeSystems();
    placePieces();
    placeTimes();
    smoothCamera();
}
Ribbon::~Ribbon() { idle.acquire(); }

Ribbon::Room Ribbon::roomOf(const Assets &a) {
    Room room;
    for (const auto &s : lineOf(a).systems) {
        room.above = qMax(room.above, (s.staves.top() - s.bounds.top()) / s.space);
        room.below = qMax(room.below, (s.bounds.bottom() - s.staves.top()) / s.space);
    }
    return room;
}

Ribbon::Room Ribbon::roomOf(int system) const {
    const auto &s = data.systems[system];
    return kind == Running ? room
                           : Room{(s.staves.top() - s.bounds.top()) / s.space,
                                  (s.bounds.bottom() - s.staves.top()) / s.space};
}

// How many places there are in one space of a staff
int Ribbon::ticksOf(int system) const {
    const auto &s = data.systems[system];
    return qMin(fine, int(largest / qMax(1., s.bounds.width() / s.space + lead)));
}

double Ribbon::usualScale(const Room &room, double height) {
    return qMin(usualSize, height / qMax(1., room.height()));
}

// Finds the staves of every system and those that most of them have.
void Ribbon::placeSystems() {
    QHash<qsizetype, QList<QList<double>>> all;
    for (int i = 0; i < data.systems.size(); ++i) {
        const auto &s = data.systems[i];
        QList<double> lines;
        for (const auto &d : data.pages[s.page].drawn)
            if (d.system == i && d.kind == Drawn::Fixed && d.box.width() > 8 * s.space &&
                d.box.height() < s.space / 2)
                lines.append((d.box.center().y() - s.staves.top()) / s.space);
        std::ranges::sort(lines);
        QList<double> found;
        for (double y : lines)
            if (found.isEmpty() || y - found.last() > 1.6) {
                found.append(y);
                found.append(y);
            } else {
                found.last() = y;
            }
        if (found.isEmpty())
            found = {0, s.staves.height() / s.space};
        staves.append(found);
        all[found.size()].append(found);
    }
    for (auto it = all.begin(); it != all.end(); ++it) {
        // The middle one by its height is one that really exists.
        std::ranges::sort(*it, {}, [](const QList<double> &s) { return s.last(); });
        usual[it.key()] = it->at(it->size() / 2);
    }
    spots.resize(data.systems.size());
    QList<int> heads(data.systems.size()); // the first part of the line that each belongs to
    for (int i = 0; i < heads.size(); ++i)
        heads[i] = data.systems[i].follows ? heads[i - 1] : i;
    for (const auto &step : data.steps)
        spots[heads[step.system]].append(step.x);
    for (int i = 0; i < heads.size(); ++i) {
        auto &row = spots[i];
        if (heads[i] != i) {
            row = spots[heads[i]]; // shares its memory
            continue;
        }
        std::ranges::sort(row);
        row.erase(std::ranges::unique(row).begin(), row.end());
    }
}

double Ribbon::level(int system, double y) const {
    const auto &from = staves[system], &to = usual[from.size()];
    const auto &s = data.systems[system];
    y = (y - s.staves.top()) / s.space;
    if (kind == Paged) // every screen shows them as they are printed
        return y;
    if (y <= from.first())
        return y - from.first() + to.first();
    for (int i = 1; i < from.size(); ++i)
        if (y <= from[i])
            return between(to[i - 1], to[i], (y - from[i - 1]) / qMax(1e-6, from[i] - from[i - 1]));
    return y - from.last() + to.last();
}

// Where the clef and the signatures at the start of a system end.
double Ribbon::headerOf(int system) const {
    const auto &s = data.systems[system];
    const double first = spots[system].isEmpty() ? s.staves.left() + 12 * s.space : spots[system].first();
    double end = s.staves.left();
    for (const auto &d : data.pages[s.page].drawn)
        if (d.system == system && d.kind == Drawn::Header && d.box.center().x() < first &&
            d.box.right() < first && d.box.bottom() > s.staves.top() && d.box.top() < s.staves.bottom())
            end = qMax(end, d.box.right());
    return end > s.staves.left() ? qMin(end + .3 * s.space, first) : end;
}

void Ribbon::placePieces() {
    int last = -2; // measure
    QList<int> endings(data.systems.size(), -1);
    for (int i = 0; i < data.measures.size(); ++i)
        endings[data.measures[i].system] = i;
    for (const auto &bar : bars) {
        const auto &m = data.measures[bar.index];
        const auto &s = data.systems[m.system];
        const bool other = bar.index == 0 || data.measures[bar.index - 1].system != m.system;
        const bool first = other && !s.follows;
        const auto now = std::ranges::upper_bound(runs, bar.ms, {}, &Run::ms);
        const int run = qMax(0, int(now - runs.begin()) - 1);
        // The last measure of a system ends with its staves, which may tell what comes next.
        const bool ends = endings[m.system] == bar.index &&
                          (m.system + 1 == data.systems.size() || !data.systems[m.system + 1].follows);
        const double right = ends ? qMax(m.right, s.staves.right()) : m.right;
        if (bar.index == last + 1 && !other && !pieces.isEmpty()) {
            pieces.last().to = right;
        } else {
            const auto before = pieces.isEmpty() ? nullptr : &pieces.last();
            const bool alike = before && staves[before->system].size() == staves[m.system].size();
            double from = m.left, at = 0;
            if (before)
                at = before->at + (before->to - before->from) / data.systems[before->system].space +
                     (alike ? 0 : gap);
            if (first && alike && kind == Running) {
                from = headerOf(m.system);
                cut.insert(m.system);
            } else if (first) {
                from = s.bounds.left();
            }
            pieces.append({m.system, run, from, right, at, {}});
        }
        last = bar.index;
    }
    const auto &end = pieces.last();
    reach = end.at + (end.to - end.from) / data.systems[end.system].space;
}

void Ribbon::placeTimes() {
    const auto add = [&](double ms, double place) {
        if (points.isEmpty() || (ms > points.last().x() && place > points.last().y()))
            points.append({ms, place});
    };
    // The pieces and the bars are in the same order.
    int piece = -1, last = -2, step = 0;
    for (int i = 0; i < bars.size(); ++i) {
        const auto &m = data.measures[bars[i].index];
        if (bars[i].index != last + 1 || data.measures[qMax(0, last)].system != m.system)
            ++piece;
        last = bars[i].index;
        const auto &p = pieces[piece];
        const double space = data.systems[p.system].space;
        const int end = i + 1 < bars.size() ? bars[i + 1].ms : duration;
        bool any = false;
        for (; step < data.steps.size() && data.steps[step].ms < end; ++step) {
            const auto &here = data.steps[step];
            if (here.system != p.system || here.x < m.left - space || here.x > m.right + space)
                continue;
            add(here.ms, p.at + (here.x - p.from) / space);
            any = true;
        }
        if (!any) // without the places of the notes it moves evenly through each measure
            add(bars[i].ms, p.at + (qMax(m.left, p.from) - p.from) / space);
    }
    add(qMax(double(duration), points.last().x() + 1), reach);
    for (auto &p : pieces) {
        const auto &s = data.systems[p.system];
        const int ticks = ticksOf(p.system);
        const int count = qCeil((lead + (p.to - p.from) / s.space) * ticks) + 2;
        p.times.resize(count);
        for (int i = 0; i < count; ++i)
            p.times[i] = float(timeAt(p.at - lead + double(i) / ticks));
    }
}

double Ribbon::placeAt(double ms) const {
    const auto next = std::ranges::upper_bound(points, ms, {}, &QPointF::x);
    if (next == points.begin())
        return points.first().y();
    if (next == points.end())
        return points.last().y();
    const auto before = std::prev(next);
    return between(before->y(), next->y(), (ms - before->x()) / (next->x() - before->x()));
}

double Ribbon::timeAt(double place) const {
    const auto next = std::ranges::upper_bound(points, place, {}, &QPointF::y);
    if (next == points.begin())
        return points.first().x();
    if (next == points.end())
        return points.last().x();
    const auto before = std::prev(next);
    return between(before->x(), next->x(), (place - before->y()) / (next->y() - before->y()));
}

void Ribbon::smoothCamera() {
    const int count = duration / beat + 2, radius = int(calm / beat);
    camera.resize(count);
    for (int i = 0; i < count; ++i)
        camera[i] = float(placeAt(i * beat));
    for (int time = 0; time < 2; ++time) {
        const auto copy = camera;
        double sum = 0;
        const auto at = [&](int i) { return double(copy[qBound(0, i, count - 1)]); };
        for (int i = -radius; i <= radius; ++i)
            sum += at(i);
        for (int i = 0; i < count; ++i) {
            camera[i] = float(sum / (2 * radius + 1));
            sum += at(i + radius + 1) - at(i - radius);
        }
    }
}

double Ribbon::cameraAt(double ms) const {
    const double at = qBound(0., ms / beat, camera.size() - 1.);
    const int low = qMin(int(at), int(camera.size()) - 2);
    return between(camera[low], camera[low + 1], at - low);
}

// The place on the page at which the note of each element sounds. Those that reach across
// several notes are left out.
QHash<int, double> Ribbon::soundsOf(int system, const QList<const Drawn *> &all) const {
    const auto &row = spots[system];
    const double space = data.systems[system].space;
    QHash<int, double> result;
    if (row.isEmpty())
        return result;
    const auto nearest = [&](double x) {
        const auto next = std::ranges::lower_bound(row, x);
        if (next == row.begin())
            return row.first();
        if (next == row.end() || x - *std::prev(next) < *next - x)
            return *std::prev(next);
        return *next;
    };
    QList<double> widths;
    for (const auto d : all)
        if (d->kind == Drawn::Head)
            widths.append(d->box.width());
    std::ranges::sort(widths);
    const double head = widths.isEmpty() ? 1.2 * space : widths[widths.size() / 2];
    // The notes of a chord share a stem, and some of them may stand on its other side.
    QList<int> stems;
    for (int i = 0; i < all.size(); ++i)
        if (all[i]->kind == Drawn::Stem)
            stems.append(i);
    std::ranges::sort(stems, {}, [&](int i) { return all[i]->box.left(); });
    const auto stemAt = [&](const QRectF &box, std::initializer_list<double> sides) {
        for (double x : sides) {
            auto it = std::ranges::lower_bound(stems, x - .3 * space, {},
                                               [&](int i) { return all[i]->box.center().x(); });
            for (; it != stems.end() && all[*it]->box.center().x() < x + .3 * space; ++it)
                if (const auto &stem = all[*it]->box;
                    stem.top() < box.bottom() + .3 * space && stem.bottom() > box.top() - .3 * space)
                    return *it;
        }
        return -1;
    };
    struct Chord {
        double far = 1e9, x = 0;
    };
    QHash<int, Chord> chords;
    QList<QPair<int, int>> members;
    for (int i = 0; i < all.size(); ++i) {
        if (all[i]->kind != Drawn::Head)
            continue;
        const auto &box = all[i]->box;
        // Small notes sound just before the next one.
        const double x = box.width() < head * .85 ? box.left() : nearest(box.left());
        result[i] = x;
        const int stem = stemAt(box, {box.left(), box.right()});
        if (stem < 0)
            continue;
        members.append({i, stem});
        auto &chord = chords[stem];
        if (const double far = qAbs(x - box.left()); far < chord.far)
            chord = {far, x};
    }
    for (const auto &[note, stem] : members)
        result[note] = chords[stem].x;
    for (int i : stems)
        result[i] = chords.contains(i) ? chords[i].x : nearest(all[i]->box.left());
    for (int i = 0; i < all.size(); ++i) {
        const auto &box = all[i]->box;
        const auto after = [&](double x) {
            const auto next = std::ranges::lower_bound(row, x);
            return next != row.end() && *next - x < 6 * space ? *next : nearest(x);
        };
        const auto before = [&](double x) {
            const auto next = std::ranges::upper_bound(row, x);
            return next == row.begin() ? *next : *std::prev(next);
        };
        switch (all[i]->kind) {
        case Drawn::Hook: {
            const int stem = stemAt(box, {box.left()});
            result[i] = stem < 0 ? nearest(box.left()) : result[stem];
            break;
        }
        case Drawn::Before:
            result[i] = after(box.center().x());
            break;
        case Drawn::After:
            result[i] = before(box.center().x());
            break;
        case Drawn::Silent:
            result[i] = nearest(box.center().x() - head / 2);
            break;
        case Drawn::Words: // begin at their note
            if (const auto last = i ? all[i - 1]->box : QRectF();
                i && all[i - 1]->kind == Drawn::Words && box.top() < last.bottom() &&
                box.bottom() > last.top() && box.left() - last.right() < 1.5 * space &&
                box.right() > last.left())
                result[i] = result[i - 1];
            else
                result[i] = nearest(box.left());
            break;
        default:
            break;
        }
    }
    return result;
}

std::shared_ptr<Ribbon::Raster> Ribbon::make(int system, double scale) {
    const auto &s = data.systems[system];
    const auto &page = data.pages[s.page];
    auto result = std::make_shared<Raster>();
    auto &r = *result;
    const auto own = roomOf(system);
    r.left = s.bounds.left();
    r.start = r.left - lead * s.space;
    r.unit = s.space;
    r.ticks = ticksOf(system);
    r.scale = scale;
    r.width = qCeil(s.bounds.width() / s.space * scale) + 2;
    r.height = qCeil(own.height() * scale) + 2;
    const qsizetype total = qsizetype(r.width) * r.height;
    r.base.resize(total);
    r.ink.resize(total);
    r.places.resize(total);
    r.blocks = (r.width + block - 1) / block;
    r.filled.resize(qsizetype(r.blocks) * r.height);
    if (!documents.contains(s.page))
        documents.insert(s.page, new QSvgRenderer(page.svg));
    auto &svg = *documents.object(s.page);
    QList<const Drawn *> all;
    for (const auto &d : page.drawn)
        if (d.system == system)
            all.append(&d);
    const auto sounds = soundsOf(system, all);
    // Words above the clef belong to the first note, which stays when the clef goes. All parts
    // of them move by the same amount.
    const double header = cut.contains(system) ? headerOf(system) : -1e9;
    const double first = spots[system].isEmpty() ? 0 : spots[system].first();
    double aside = 0;
    for (const auto d : all)
        if (d->kind == Drawn::Words)
            aside = qMax(aside, header + .2 * s.space - d->box.left());

    // One element after the other is drawn onto a sheet and taken over from there.
    QImage scratch(r.width, r.height, QImage::Format_ARGB32_Premultiplied);
    scratch.fill(Qt::transparent);
    QPainter painter(&scratch);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto tick = [&](double x) {
        return quint16(qBound(1, qRound((x - r.start) / r.unit * r.ticks) + 1, largest));
    };
    for (int i = 0; i < all.size(); ++i) {
        const auto &d = *all[i];
        auto box = d.box;
        if (aside > 0 && d.kind == Drawn::Words && sounds.value(i) <= first)
            box.translate(aside, 0);
        const double middle = level(system, box.center().y());
        double upper = middle - box.height() / s.space / 2, lower = upper + box.height() / s.space;
        if (d.kind == Drawn::Fixed || d.kind == Drawn::Header || d.kind == Drawn::Stem) {
            // What joins two staves becomes longer or shorter with their distance.
            const double top = level(system, box.top()), bottom = level(system, box.bottom());
            if (qAbs((bottom - top) - (lower - upper)) > .01) {
                upper = top;
                lower = bottom;
            }
        }
        const QRectF target((box.left() - r.left) / s.space * scale, (upper + own.above) * scale,
                            box.width() / s.space * scale, (lower - upper) * scale);
        const QRect rect = target.toAlignedRect().adjusted(-1, -1, 1, 1) & scratch.rect();
        if (rect.isEmpty())
            continue;
        svg.render(&painter, d.id, target);
        const bool waits = d.kind != Drawn::Fixed && d.kind != Drawn::Header && d.kind != Drawn::Picture;
        const quint16 quiet = d.kind == Drawn::Silent || d.kind == Drawn::Words ? silent : 0;
        // What is long begins together with its first note.
        double late = 0;
        if (d.kind == Drawn::Long && box.width() > 2 * s.space && !spots[system].isEmpty()) {
            const auto &row = spots[system];
            const auto next = std::ranges::upper_bound(row, box.left());
            if (next != row.begin())
                if (const double far = box.left() - *std::prev(next); far < 2.5 * s.space)
                    late = far;
        }
        const quint16 fixed = waits && sounds.contains(i) ? tick(sounds[i]) : 0;
        if (d.kind == Drawn::Picture && r.pictures.isNull()) {
            r.pictures = QImage(r.width, r.height, QImage::Format_ARGB32_Premultiplied);
            r.pictures.fill(Qt::transparent);
        }
        for (int y = rect.top(); y <= rect.bottom(); ++y) {
            auto in = reinterpret_cast<QRgb *>(scratch.scanLine(y));
            const qsizetype row = qsizetype(y) * r.width;
            for (int x = rect.left(); x <= rect.right(); ++x) {
                const QRgb pixel = std::exchange(in[x], 0);
                const int alpha = qAlpha(pixel);
                if (!alpha)
                    continue;
                r.filled[qsizetype(y) * r.blocks + x / block] = 1;
                if (d.kind == Drawn::Picture) {
                    auto &old = reinterpret_cast<QRgb *>(r.pictures.scanLine(y))[x];
                    const int left = 255 - alpha;
                    old = qRgba(qRed(pixel) + qRed(old) * left / 255,
                                qGreen(pixel) + qGreen(old) * left / 255,
                                qBlue(pixel) + qBlue(old) * left / 255, alpha + qAlpha(old) * left / 255);
                    continue;
                }
                if (qRed(pixel) + qGreen(pixel) + qBlue(pixel) > alpha / 4 + 6) {
                    if (r.colours.isNull()) {
                        r.colours = QImage(r.width, r.height, QImage::Format_RGB32);
                        r.colours.fill(Qt::black);
                    }
                    reinterpret_cast<QRgb *>(r.colours.scanLine(y))[x] =
                        qUnpremultiply(pixel) | 0xff000000;
                }
                if (d.kind == Drawn::Header && !r.ink[row + x])
                    r.places[row + x] = silent;
                auto &ink = (waits ? r.ink : r.base)[row + x];
                if (waits) {
                    const quint16 now = fixed ? fixed : tick(r.left + (x + .5) / scale * r.unit - late);
                    auto &place = r.places[row + x];
                    // Where two meet, the one that shows more decides, or the earlier one.
                    if (!ink || alpha > ink + 40 || (alpha > ink - 40 && now < (place & ~silent)))
                        place = now | quiet;
                }
                ink = uchar(qMax<int>(ink, alpha));
            }
        }
    }
    return result;
}

std::shared_ptr<const Ribbon::Raster> Ribbon::rasterOf(int system, double scale) {
    constexpr qint64 most = 260000000;
    const auto known = [&]() -> std::shared_ptr<const Raster> {
        const std::lock_guard lock(guard);
        const auto found = std::ranges::find_if(
            kept, [&](const Kept &k) { return k.system == system && qAbs(k.scale - scale) < 1e-6; });
        if (found == kept.end())
            return {};
        const auto same = *found;
        kept.erase(found);
        kept.append(same);
        return same.raster;
    };
    if (auto raster = known())
        return raster;
    // Nobody who only needs those that exist has to wait for a new one.
    const std::lock_guard alone(making);
    if (auto raster = known())
        return raster;
    const auto made = make(system, scale);
    const std::lock_guard lock(guard);
    kept.append({system, scale, made});
    qint64 bytes = 0;
    for (const auto &k : kept)
        bytes += k.raster->bytes();
    while (kept.size() > 3 && bytes > most)
        bytes -= kept.takeFirst().raster->bytes();
    return made;
}

// The part of a system that can be seen
struct Ribbon::Part {
    std::shared_ptr<const Raster> raster;
    double at, from, to; // columns: of the picture where it starts, and of the raster
    int first, last;     // columns of the raster that can be seen
    double top;          // the row of the picture where it starts
    // How clear and how bright everything is that waits for the music, by its place
    QVector<uchar> shown, lit;
    // Every column of a raster lies on one column of the picture or on two.
    struct Column {
        int x;
        float near, far; // how much of it is on the one and on the next
    };
    QVector<Column> columns;
};

// The left end of the picture on the line
double Ribbon::leftOf(const View &view, int place, int ms, double wide) const {
    // It begins at the left edge and ends at the right one.
    const double free = view.margin / view.scale;
    double left = cameraAt(ms) - wide * place / 100.;
    if (reach + 2 * free <= wide)
        left = (reach - wide) / 2;
    else
        left = -softMax(-softMax(left, -free, 3), wide - reach - free, 3);
    return left - view.shift / view.scale;
}

// How clear and how bright a note is some time after it sounded
struct Fresh {
    uchar shown, lit;
};
static Fresh freshness(double since, const Flow &flow) {
    const double clear = eased(since / appears + .5);
    const double over = eased((since - rests) / fades);
    return {
        uchar(qRound(255 * between(flow.ahead / 100., 1, clear) * between(1, flow.past / 100., over))),
        uchar(qRound(255 * clear * std::exp(-qMax(0., since) / 620)))};
}

// Finds the columns of the picture for those of the raster.
void Ribbon::spreadColumns(Part &part, int width, double ratio) const {
    const auto &r = *part.raster;
    part.first = qBound(0, qFloor(part.from + qMax(0., -part.at) * ratio), r.width - 1);
    part.last = qBound(0, qCeil(qMin(part.to, part.from + (width - part.at) * ratio)), r.width - 1);
    part.columns.fill({-1, 0, 0}, r.width);
    for (int i = qMax(0, qFloor(part.from)); i < qMin(r.width, qCeil(part.to)); ++i) {
        const double from = part.at + (qMax(part.from, double(i)) - part.from) / ratio;
        const double to = part.at + (qMin(part.to, i + 1.) - part.from) / ratio;
        const int x = qFloor(from);
        if (x < 0 || x >= width)
            continue;
        const double near = qMin(to, x + 1.) - from;
        part.columns[i] = {x, float(near), float(qMax(0., to - from - near))};
    }
}

Ribbon::Part Ribbon::partOf(const Piece &p, double left, double wide, double scale, const View &view,
                            const Flow &flow, int ms) {
    Part part{rasterOf(p.system, scale), (p.at - left) * view.scale, 0, 0, 0, 0, 0, {}, {}, {}};
    const auto &r = *part.raster;
    part.top = view.centre - room.height() / 2 * view.scale;
    part.from = (p.from - r.left) / r.unit * r.scale;
    part.to = (p.to - r.left) / r.unit * r.scale;
    spreadColumns(part, qRound(wide * view.scale), scale / view.scale);
    part.shown.fill(255, largest + 1);
    part.lit.fill(0, largest + 1);
    // The place of the first of the times
    const int first = qRound((p.from - r.left) / r.unit * r.ticks);
    const int begin = int(qMax(0., (left - p.at) * r.ticks)),
              stop = int((left + wide - p.at + lead + 6) * r.ticks);
    for (int i = 1; i <= largest; ++i) {
        const int k = i - 1 - first;
        if (k > p.times.size() || k > stop)
            break;
        if (k < begin)
            continue;
        const auto [shown, lit] =
            freshness(ms - double(p.times[qBound(0, k, int(p.times.size()) - 1)]), flow);
        part.shown[i] = shown;
        part.lit[i] = lit;
    }
    return part;
}

// A whole system on a screen. What is repeated within it is played by several pieces. Every
// place belongs to the nearest ones, and what was seen once stays.
Ribbon::Part Ribbon::partOf(const Placed &place, int width, double scale, const View &view,
                            const Flow &flow, int ms) {
    const auto before = [](const Piece &p, int run) { return p.run < run; };
    const auto first = std::lower_bound(pieces.cbegin(), pieces.cend(), place.run, before);
    const auto last = std::lower_bound(first, pieces.cend(), place.run + 1, before);
    Part part{
        rasterOf(runs[place.run].system, scale), place.at.x(), 0, 0, 0, 0, place.at.y(), {}, {}, {}};
    const auto &r = *part.raster;
    part.to = r.width;
    spreadColumns(part, width, scale / view.scale);
    part.shown.fill(uchar(qRound(flow.ahead * 2.55)), largest + 1);
    part.lit.fill(0, largest + 1);
    const int count = qMin(largest, qCeil(double(r.width) / r.scale * r.ticks + lead * r.ticks) + 1);
    QVarLengthArray<std::pair<int, int>, 8> spans; // of places, from the first of its times on
    for (auto p = first; p != last; ++p)
        spans.append({qRound((p->from - r.start) / r.unit * r.ticks) + 1,
                      qRound((p->to - r.start) / r.unit * r.ticks) + 1});
    for (int i = 1; i <= count; ++i) {
        const auto far = [&](const std::pair<int, int> &span) {
            return std::max({0, span.first - i, i - span.second});
        };
        int nearest = INT_MAX;
        for (const auto &span : spans)
            nearest = qMin(nearest, far(span));
        for (int n = 0; n < spans.size(); ++n) {
            if (far(spans[n]) != nearest)
                continue;
            const auto &times = first[n].times;
            const int k = i - spans[n].first + int(lead * r.ticks);
            const auto [shown, lit] =
                freshness(ms - double(times[qBound(0, k, int(times.size()) - 1)]), flow);
            part.shown[i] = qMax(part.shown[i], shown);
            part.lit[i] = qMax(part.lit[i], lit);
        }
    }
    return part;
}

// How the notes and the staves are drawn
struct Ribbon::Look {
    int lines;                 // how clear the staves are, up to 255
    std::array<float, 3> tint; // what the notes give up of their ink while they sound
    QVector<float> veil;       // how clear every column of the picture is, empty for all of them
    static float at(int x, int width, int edges) { // the same from both ends
        const double wide = width * edges / 100.;
        return edges ? float(eased((qMin(x, width - 1 - x) + .5) / wide)) : 1;
    }
};

// Draws the notes and collects the light, unless there is no room for it.
void Ribbon::gather(QImage &notes, const QList<Part> &parts, double ratio, const Look &look,
                    QVector<float> &glow) {
    const int width = notes.width(), height = notes.height();
    const int across = width / quarter + 1, down = height / quarter + 1;
    const bool light = !glow.isEmpty();
    const bool tinted = std::ranges::any_of(look.tint, [](float part) { return part > 0; });
    const bool coloured =
        std::ranges::any_of(parts, [](const Part &p) { return !p.raster->colours.isNull(); });
    const auto shine = glow.data();
    const Rows rows(notes);
    inParts(0, down, [&](int first, int last) {
        // How much of the paper is taken away: black and the part of it that sounds, or red,
        // green and blue. The colour of what sounds comes last, once for every pixel.
        QVector<float> sums(qsizetype(width) * 4 + 4), lit(width);
        for (int y = first * quarter; y < qMin(height, last * quarter); ++y) {
            bool any = false;
            for (int n = 0; n < parts.size(); ++n) {
                const auto &r = *parts[n].raster;
                const double top = parts[n].top, from = qMax(0., (y - top) * ratio),
                             to = qMin(double(r.height), (y + 1 - top) * ratio);
                const auto colours =
                    r.colours.isNull() ? nullptr : reinterpret_cast<const QRgb *>(r.colours.constBits());
                const auto shown = parts[n].shown.constData(), bright = parts[n].lit.constData();
                const auto places = parts[n].columns.constData();
                for (int line = int(from); line < to; ++line) {
                    const float heavy = float((qMin(to, line + 1.) - qMax(from, double(line))) / ratio);
                    const qsizetype row = qsizetype(line) * r.width;
                    const auto filled = r.filled.constData() + qsizetype(line) * r.blocks;
                    for (int k = parts[n].first / block; k <= parts[n].last / block; ++k) {
                        if (!filled[k])
                            continue;
                        if (!any) {
                            sums.fill(0);
                            lit.fill(0);
                            any = true;
                        }
                        const qsizetype end = row + qMin(r.width, (k + 1) * block);
                        for (qsizetype at = row + k * block; at < end; ++at) {
                            const int waiting = r.ink[at], fixed = r.base[at];
                            const auto &[x, near, far] = places[at - row];
                            if ((!waiting && !fixed) || x < 0)
                                continue;
                            int dark = fixed * (!waiting && r.places[at] == silent ? 255 : look.lines);
                            float sounds = 0;
                            if (waiting) {
                                const int place = r.places[at] & ~silent;
                                if (const int clear = waiting * shown[place]; clear > dark) {
                                    dark = clear;
                                    if (tinted && !(r.places[at] & silent))
                                        sounds = float(bright[place]) / 255.f;
                                }
                                if (light && !(r.places[at] & silent))
                                    lit[x] +=
                                        heavy * (near + far) * float(waiting * bright[place]) / 65025.f;
                            }
                            const float amount = heavy * float(dark) / 255.f;
                            if (!coloured) {
                                sums[x * 4] += amount * near;
                                sums[x * 4 + 4] += amount * far;
                                if (sounds > 0) {
                                    sums[x * 4 + 1] += amount * sounds * near;
                                    sums[x * 4 + 5] += amount * sounds * far;
                                }
                                continue;
                            }
                            const QRgb colour = colours ? colours[at] : 0;
                            const int takes[]{255 - qRed(colour), 255 - qGreen(colour),
                                              255 - qBlue(colour)};
                            for (int i = 0; i < 3; ++i) {
                                const float share = amount * float(takes[i]) / 255.f *
                                                    (1 - sounds * look.tint[size_t(i)]);
                                sums[x * 4 + 1 + i] += share * near;
                                sums[x * 4 + 5 + i] += share * far;
                            }
                        }
                    }
                }
            }
            if (!any)
                continue;
            const auto out = rows[y];
            if (!look.veil.isEmpty())
                for (int x = 0; x < width; ++x) {
                    const float clear = look.veil[x];
                    if (clear >= 1)
                        continue;
                    for (int i = 0; i < 4; ++i)
                        sums[x * 4 + i] = qMin(sums[x * 4 + i], 255.f) * clear;
                    lit[x] *= clear;
                }
            for (int x = 0; x < width; ++x) {
                const float *sum = sums.constData() + qsizetype(x) * 4;
                const auto left = [](float taken) { return 255 - qMin(255, int(taken + .5f)); };
                if (coloured) {
                    out[x] = qRgb(left(sum[1]), left(sum[2]), left(sum[3]));
                } else if (sum[1] > 0) {
                    const auto of = [&](size_t i) { return left(sum[0] - sum[1] * look.tint[i]); };
                    out[x] = qRgb(of(0), of(1), of(2));
                } else {
                    const int grey = left(sum[0]);
                    out[x] = qRgb(grey, grey, grey);
                }
                if (light && lit[x] > 0)
                    shine[qsizetype(y / quarter) * across + x / quarter] += lit[x] / (quarter * quarter);
            }
        }
    });
}

Ribbon::Look Ribbon::lookOf(const View &view, const Flow &flow) {
    Look look{qRound(flow.lines * 2.55), {}, {}};
    // On a dark ground black and white change places when the sheet is printed.
    const int tint[]{view.tint.red(), view.tint.green(), view.tint.blue()};
    const int ends = view.dark ? 255 - std::ranges::max(tint) - std::ranges::min(tint) : 0;
    for (size_t i = 0; i < 3; ++i)
        look.tint[i] = float((tint[i] + ends) * flow.tint) / 25500.f;
    return look;
}

// Draws the parts with their light and the images in them.
void Ribbon::finish(Sheet &sheet, const QList<Part> &parts, double ratio, const View &view,
                    const Flow &flow, const Look &look) {
    const int width = sheet.notes.width(), height = sheet.notes.height();
    QVector<float> glow;
    if (flow.light > 0)
        glow.resize(qsizetype(width / quarter + 1) * (height / quarter + 1));
    gather(sheet.notes, parts, ratio, look, glow);
    for (const auto &part : parts) {
        const auto &r = *part.raster;
        if (r.pictures.isNull())
            continue;
        QPainter painter(sheet.pictures.isNull() ? &sheet.notes : &sheet.pictures);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF place(part.at, part.top, (part.to - part.from) / ratio, r.height / ratio);
        const QRectF from(part.from, 0, part.to - part.from, r.height);
        if (look.veil.isEmpty()) {
            painter.drawImage(place, r.pictures, from);
            continue;
        }
        auto layer = emptyLayer(sheet.notes.size());
        QPainter over(&layer);
        over.setRenderHint(QPainter::SmoothPixmapTransform);
        over.drawImage(place, r.pictures, from);
        over.end();
        inParts(0, height, [&, rows = Rows(layer)](int first, int last) {
            for (int y = first; y < last; ++y)
                for (int x = 0; x < width; ++x)
                    rows[y][x] = weaker(rows[y][x], look.veil[x]);
        });
        painter.drawImage(0, 0, layer);
    }
    if (std::ranges::any_of(glow, [](float value) { return value > 0; }))
        shineOver(sheet, view, flow.light, std::move(glow));
}

// Makes a system while there is time.
void Ribbon::prepare(int system, double scale) {
    if (idle.tryAcquire())
        QThreadPool::globalInstance()->start([this, system, scale] {
            const QSemaphoreReleaser done(idle);
            rasterOf(system, scale);
        });
}

void Ribbon::draw(Sheet &sheet, const View &view, const Flow &flow, int ms) {
    const int width = sheet.notes.width();
    const double wide = width / view.scale; // spaces in the picture
    const double left = leftOf(view, flow.place, ms, wide), scale = stepped(view.scale);
    QList<Part> parts;
    for (const auto &p : pieces)
        if (p.at < left + wide && p.at + (p.to - p.from) / data.systems[p.system].space > left)
            parts.append(partOf(p, left, wide, scale, view, flow, ms));
    auto look = lookOf(view, flow);
    if (flow.edges > 0) {
        look.veil.resize(width);
        for (int x = 0; x < width; ++x)
            look.veil[x] = Look::at(x, width, flow.edges);
    }
    finish(sheet, parts, scale / view.scale, view, flow, look);
    const auto next = std::ranges::find_if(pieces, [&](const Piece &p) { return p.at >= left + wide; });
    if (next != pieces.end() && next->at < left + 2.5 * wide)
        prepare(next->system, scale);
}

void Ribbon::draw(Sheet &sheet, const View &view, const Flow &flow, const QList<Placed> &placed, int ms) {
    const double scale = stepped(view.scale);
    QList<Part> parts;
    for (const auto &place : placed)
        parts.append(partOf(place, sheet.notes.width(), scale, view, flow, ms));
    finish(sheet, parts, scale / view.scale, view, flow, lookOf(view, flow));
    // The next screen has other systems.
    if (const int next = placed.isEmpty() ? 0 : placed.last().run + 1; next < runs.size())
        prepare(runs[next].system, scale);
}
