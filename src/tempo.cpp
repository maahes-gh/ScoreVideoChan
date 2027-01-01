#include "tempo.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

// ---------------------------------------------------------------- Times

static double along(const QList<QPair<int, int>> &points, double ms, int QPair<int, int>::*from,
                    int QPair<int, int>::*to) {
    if (points.isEmpty())
        return ms;
    const auto next = std::ranges::upper_bound(points, ms, {}, from);
    if (next == points.begin())
        return ms - points.first().*from + points.first().*to;
    const auto &a = *(next - 1);
    if (next == points.end())
        return ms - a.*from + a.*to;
    return a.*to + (ms - a.*from) * (*next.*to - a.*to) / (*next.*from - a.*from);
}

double Timing::at(double ms) const {
    return along(points, ms, &QPair<int, int>::first, &QPair<int, int>::second);
}
double Timing::back(double ms) const {
    return along(points, ms, &QPair<int, int>::second, &QPair<int, int>::first);
}

// ---------------------------------------------------------------- What both sounds have in common
namespace {
constexpr int hop = 20; // ms between two moments

// Of one moment: how strong the twelve pitch classes are, and which of them begin. The sound of
// the instruments and the volume hardly change them.
struct Sign {
    std::array<float, 24> parts{};
    float power = 0; // half the sum of their squares, 1 for a clear sound and 0 for silence
    void measure() {
        power = 0;
        for (float part : parts)
            power += part * part / 2;
    }
};
using Signs = std::vector<Sign>;

void scale(float *parts, float least) {
    float power = 0;
    for (int k = 0; k < 12; ++k)
        power += parts[k] * parts[k];
    const float by = 1 / std::sqrt(qMax(power, least));
    for (int k = 0; k < 12; ++k)
        parts[k] *= by;
}

void transform(std::vector<std::complex<float>> &v) {
    const size_t n = v.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(v[i], v[j]);
    }
    static thread_local std::vector<std::complex<float>> turns;
    if (turns.size() != n / 2) {
        turns.resize(n / 2);
        for (size_t i = 0; i < n / 2; ++i)
            turns[i] = std::polar(1.f, float(-2 * std::numbers::pi * double(i) / double(n)));
    }
    for (size_t size = 2; size <= n; size *= 2)
        for (size_t i = 0; i < n; i += size)
            for (size_t k = 0; k < size / 2; ++k) {
                const auto a = v[i + k], b = v[i + k + size / 2] * turns[k * (n / size)];
                v[i + k] = a + b;
                v[i + k + size / 2] = a - b;
            }
}

Signs signsOf(const QVector<qint16> &pcm, int rate, const Progress &prog) {
    constexpr int size = 1024; // about an eighth of a second at 8 kHz
    const int step = rate * hop / 1000;
    const auto count = size_t(pcm.size() / step + 1);
    std::vector<float> window(size);
    for (int i = 0; i < size; ++i)
        window[size_t(i)] = float(.5 - .5 * std::cos(2 * std::numbers::pi * i / size));
    std::array<int, size / 2> classes{}; // of a bin, -1 if it is too low to tell or too high
    for (int i = 0; i < size / 2; ++i) {
        const double pitch = i ? 69 + 12 * std::log2(i * double(rate) / size / 440) : 0;
        classes[size_t(i)] = pitch > 50 && pitch < 104 ? qRound(pitch) % 12 : -1;
    }
    Signs signs(count);
    std::vector<std::array<float, 12>> strengths(count);
    std::vector<std::complex<float>> two(size);
    // A transform takes two moments at once, one of them as the imaginary part.
    for (size_t at = 0; at < count; at += 2) {
        if (!(at & 1023))
            prog.check();
        const auto sample = [&](size_t moment, int i) {
            const auto where = qsizetype(moment) * step + i - size / 2;
            return where >= 0 && where < pcm.size() ? pcm[where] * window[size_t(i)] : 0.f;
        };
        for (int i = 0; i < size; ++i)
            two[size_t(i)] = {sample(at, i), sample(at + 1, i)};
        transform(two);
        std::array<std::array<float, 12>, 2> sums{};
        for (size_t i = 1; i < size / 2; ++i)
            if (const int k = classes[i]; k >= 0) {
                const auto a = two[i], b = std::conj(two[size - i]);
                sums[0][size_t(k)] += std::norm(a + b);
                sums[1][size_t(k)] += std::norm(a - b);
            }
        for (size_t side = 0; side < 2 && at + side < count; ++side)
            for (size_t k = 0; k < 12; ++k)
                strengths[at + side][k] = std::sqrt(sums[side][k]);
    }
    float loudest = 1;
    for (const auto &each : strengths)
        loudest = qMax(loudest, *std::ranges::max_element(each));
    for (auto &each : strengths)
        for (auto &part : each)
            part = std::log1p(300 * part / loudest);
    for (size_t i = 0; i < count; ++i) {
        auto &parts = signs[i].parts;
        for (size_t k = 0; k < 12; ++k) {
            parts[k] = strengths[i][k];
            // An attack is remembered for a moment, or those that are not quite at the same time
            // would not meet.
            const float rise = i > 1 ? qMax(0.f, strengths[i][k] - strengths[i - 2][k]) : 0;
            parts[k + 12] = i ? qMax(rise, signs[i - 1].parts[k + 12] * .75f) : rise;
        }
    }
    for (auto &sign : signs) {
        scale(sign.parts.data(), .3f);
        scale(sign.parts.data() + 12, 1.f);
        sign.measure();
    }
    return signs;
}

// Half as many moments
Signs halved(const Signs &all) {
    Signs half((all.size() + 1) / 2);
    for (size_t i = 0; i < half.size(); ++i) {
        const auto &a = all[2 * i], &b = all[qMin(2 * i + 1, all.size() - 1)];
        for (size_t k = 0; k < 24; ++k)
            half[i].parts[k] = (a.parts[k] + b.parts[k]) / 2;
        scale(half[i].parts.data(), .1f);
        scale(half[i].parts.data() + 12, .1f);
        half[i].measure();
    }
    return half;
}

// Half the square of it: nothing for the same sounds and for two silences
float distance(const Sign &a, const Sign &b) {
    float lanes[4]{};
    for (size_t i = 0; i < 24; i += 4)
        for (size_t k = 0; k < 4; ++k)
            lanes[k] += a.parts[i + k] * b.parts[i + k];
    return a.power + b.power - (lanes[0] + lanes[1] + lanes[2] + lanes[3]);
}

// ---------------------------------------------------------------- The way through both of them

// The moments of the other sound that belong to each one of the first.
struct Stretch {
    int from, to; // both belong to it
};
using Way = std::vector<Stretch>;

// Dynamic time warping within some columns of every row. It may begin and end anywhere in the
// other sound, which can have silence or something else around the music.
Way warp(const Signs &a, const Signs &b, const Way &band, const Progress &prog) {
    enum Step : quint8 { Begin, Both, Down, Along };
    // A moment that stands still in one of them costs a little more than one that goes on in both.
    constexpr float still = .1f, far = 1e30f;
    std::vector<std::vector<quint8>> steps(a.size());
    std::vector<float> before, now;
    for (size_t i = 0; i < a.size(); ++i) {
        if (!(i & 255))
            prog.check();
        const auto [from, to] = band[i];
        const int shift = i ? from - band[i - 1].from : 0;
        now.assign(size_t(to - from + 1), far);
        steps[i].resize(now.size());
        for (size_t j = 0; j < now.size(); ++j) {
            const float cost = distance(a[i], b[size_t(from) + j]);
            const auto above = [&](int k) {
                return k >= 0 && k < int(before.size()) ? before[size_t(k)] : far;
            };
            float best = i ? above(int(j) + shift - 1) : 0;
            quint8 step = i ? Both : Begin;
            if (const float down = above(int(j) + shift) + still; i && down < best) {
                best = down;
                step = Down;
            }
            if (const float along = j ? now[j - 1] + still : far; along < best) {
                best = along;
                step = Along;
            }
            now[j] = qMin(far, best + cost);
            steps[i][j] = step;
        }
        before.swap(now);
    }
    Way way(a.size());
    int j = int(std::ranges::min_element(before) - before.begin());
    for (size_t i = a.size(); i--;) {
        way[i].to = band[i].from + j;
        while (steps[i][size_t(j)] == Along)
            --j;
        way[i].from = band[i].from + j;
        if (i)
            j += band[i].from - band[i - 1].from - (steps[i][size_t(j)] == Both);
    }
    return way;
}

// The columns around a way through half as many moments
Way around(const Way &half, size_t rows, int columns) {
    constexpr int reach = 14;
    Way band(rows);
    for (size_t i = 0; i < rows; ++i) {
        const auto &each = half[i / 2];
        band[i] = {qBound(0, each.from * 2 - reach, columns - 1),
                   qBound(0, each.to * 2 + 1 + reach, columns - 1)};
    }
    return band;
}

Way follow(const Signs &a, const Signs &b, const Progress &prog) {
    constexpr double most = 1.2e7; // pairs of moments that are tried without knowing more
    if (double(a.size()) * double(b.size()) <= most || a.size() < 64 || b.size() < 64)
        return warp(a, b, Way(a.size(), {0, int(b.size()) - 1}), prog);
    return warp(a, b, around(follow(halved(a), halved(b), prog), a.size(), int(b.size())), prog);
}

// How fast the sound gets louder, every few ms
constexpr int close = 4;
std::vector<float> risesOf(const QVector<qint16> &pcm, int rate) {
    const int step = rate * close / 1000, window = 4 * step;
    const auto count = size_t(pcm.size() / step);
    std::vector<float> level(count), rise(count);
    double most = 1;
    for (size_t i = 0; i < count; ++i) {
        double sum = 0;
        const auto at = qsizetype(i) * step;
        for (auto k = at; k < qMin(pcm.size(), at + window); ++k)
            sum += double(pcm[k]) * pcm[k];
        level[i] = float(sum / window);
        most = qMax(most, sum / window);
    }
    for (auto &each : level)
        each = float(std::log1p(1000 * each / most));
    for (size_t i = 3; i < count; ++i)
        rise[i] = qMax(0.f, level[i] - level[i - 3]);
    return rise;
}

// Chooses for every time where within its stretch, or close to it, the attacks around it fit best.
// They follow the tempo that the times beside it tell.
QList<QPair<int, int>> sharpened(const QList<QPair<int, Stretch>> &rough, const std::vector<float> &a,
                                 const std::vector<float> &b) {
    constexpr int reach = 60 / close, before = 60 / close, after = 360 / close;
    QList<QPair<int, int>> points;
    for (qsizetype p = 0; p < rough.size(); ++p) {
        const auto &[ms, stretch] = rough[p];
        const auto &left = rough[qMax<qsizetype>(0, p - 1)],
                   &right = rough[qMin(rough.size() - 1, p + 1)];
        const double speed =
            right.first > left.first
                ? qBound(.5, double(right.second.from - left.second.from) / (right.first - left.first),
                         2.)
                : 1;
        const int from = ms / close, low = stretch.from / close, high = stretch.to / close;
        double best = 0;
        int place = low;
        for (int at = low - reach; at <= high + reach; ++at) {
            double sum = 0, power = 1e-3;
            for (int i = -before; i < after; ++i) {
                const int x = from + i, y = at + qRound(i * speed);
                if (x < 0 || y < 0 || x >= int(a.size()) || y >= int(b.size()))
                    continue;
                // What is near the point says the most about it.
                const double weight = i < 0 ? 1 + double(i) / before : 1 - double(i) / after;
                sum += weight * a[size_t(x)] * b[size_t(y)];
                power += weight * b[size_t(y)] * b[size_t(y)];
            }
            const double out = qMax(0, qMax(low - at, at - high)) / double(reach);
            if (const double fit = sum / std::sqrt(power) * (1 - .15 * out); fit > best) {
                best = fit;
                place = at;
            }
        }
        points.append({ms, place * close});
    }
    return points;
}

// Leaves out points that stand alone. One that took the attack of another note is too late or too
// early for both of its neighbours, whereas the music that holds on moves all that comes after it.
void tidy(QList<QPair<int, int>> &points) {
    constexpr double least = 90; // ms
    const auto away = [&](qsizetype i) {
        if (i < 1 || i + 1 >= points.size())
            return 0.;
        const auto &[a, x] = points[i - 1];
        const auto &[b, y] = points[i];
        const auto &[c, z] = points[i + 1];
        return y - x - double(z - x) * (b - a) / (c - a);
    };
    QList<QPair<int, int>> kept;
    for (qsizetype i = 0; i < points.size(); ++i) {
        const double own = away(i), before = away(i - 1), after = away(i + 1);
        const bool alone = std::abs(own) > least && own * before < 0 && own * after < 0 &&
                           qMin(std::abs(before), std::abs(after)) > .25 * std::abs(own);
        // The times have to rise, and no tempo is that far from the one of the score.
        const bool rises = kept.isEmpty() || (points[i].second - kept.last().second) * 5 >
                                                 points[i].first - kept.last().first;
        if (!alone && rises)
            kept.append(points[i]);
    }
    points = kept;
    // At both ends there is only one neighbour. They go on with the tempo of what is next to them.
    const auto end = [&](qsizetype i, qsizetype next, qsizetype third) {
        auto &[a, x] = points[i];
        const auto &[b, y] = points[next];
        const auto &[c, z] = points[third];
        const double wanted = y + double(z - y) * (a - b) / (c - b);
        if (std::abs(wanted - x) > 4 * least)
            x = qRound(wanted);
    };
    if (const auto count = points.size(); count > 3) {
        end(0, 1, 2);
        end(count - 1, count - 2, count - 3);
    }
}

// How much both have in common along the way, 1 for the same sound. What is silent in both does
// not count.
double likeness(const Signs &a, const Signs &b, const Way &way) {
    double sum = 0, weights = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const auto &other = b[size_t(way[i].from)];
        const double weight = a[i].power + other.power;
        sum += weight - distance(a[i], other);
        weights += weight;
    }
    return weights > 0 ? sum / weights : 0;
}
} // namespace

Trail trace(const QVector<qint16> &reference, const QVector<qint16> &other, int rate,
            const QList<int> &times, const Progress &prog) {
    Trail result;
    if (reference.size() < rate || other.size() < rate)
        return result;
    // A little silence before both lets the first note begin like any other.
    constexpr int lead = 25; // moments
    const auto signs = [&](const QVector<qint16> &pcm) {
        auto all = signsOf(pcm, rate, prog);
        all.insert(all.begin(), lead, Sign{});
        return all;
    };
    const auto first = signs(reference), second = signs(other);
    const auto way = follow(first, second, prog);
    result.score = likeness(first, second, way);
    QList<QPair<int, Stretch>> rough;
    for (int ms : times)
        if (const auto i = size_t(ms / hop + lead);
            i < way.size() && (rough.isEmpty() || ms > rough.last().first))
            rough.append(
                {ms, {(way[i].from - lead) * hop + ms % hop, (way[i].to - lead) * hop + ms % hop}});
    const auto a = risesOf(reference, rate), b = risesOf(other, rate);
    result.timing.points = sharpened(rough, a, b);
    tidy(result.timing.points);
    return result;
}

// ---------------------------------------------------------------- Moving the times

// Notes of a MIDI file begin later than those of the score by the shift.
static QList<Note> moved(QList<Note> notes, const Timing &timing, int shift = 0) {
    for (auto &note : notes) {
        note.ms = qRound(timing.at(note.ms + shift)) - shift;
        note.end = qRound(timing.at(note.end + shift)) - shift;
    }
    return notes;
}

QList<Note> notesOf(const Assets &data, const Piano &piano) {
    if (piano.midi.isEmpty())
        return data.notes;
    const auto notes = data.midis[piano.midi];
    return data.timing.isEmpty() ? notes : moved(notes, data.timing, piano.shift);
}

Data retimed(const Data &data, const Timing &timing) {
    if (data->timing == timing)
        return data;
    const auto original = data->original ? data->original : data;
    if (timing.isEmpty())
        return original;
    auto result = std::make_shared<Assets>();
    static_cast<Piece &>(*result) = *original;
    const auto move = [&](int &ms) { ms = qRound(timing.at(ms)); };
    const auto moveAll = [&](auto &list) {
        for (auto &each : list)
            move(each.ms);
    };
    result->original = original;
    result->timing = timing;
    moveAll(result->runs);
    moveAll(result->steps);
    moveAll(result->music.bars);
    moveAll(result->music.marks);
    moveAll(result->music.keys);
    for (auto &sign : result->music.loudness)
        sign.setX(timing.at(sign.x()));
    for (int &beat : result->beats)
        move(beat);
    move(result->duration);
    result->notes = moved(original->notes, timing);
    if (original->line) {
        auto line = std::make_shared<Unbroken>(*original->line);
        moveAll(line->steps);
        moveAll(line->bars);
        result->line = line;
    }
    return result;
}

void addSound(Assets &data, const QString &file, const QString &wav) {
    data.sounds[file] = wav;
    if (data.original)
        data.original->sounds[file] = wav;
}

void addNotes(Assets &data, const QString &file, const QList<Note> &notes) {
    data.midis[file] = notes;
    if (data.original)
        data.original->midis[file] = notes;
}

Edit retimed(Edit edit, const Timing &timing, int intro) {
    const auto before = edit.timing;
    if (before == timing)
        return edit;
    const auto move = [&](int ms) { return qRound(timing.at(before.back(ms))); };
    const auto moveExtent = [&](Extent &extent) { // in ms of the video
        for (int *ms : {&extent.from, &extent.to})
            if (*ms > intro)
                *ms = intro + move(*ms - intro);
    };
    QMap<int, Pose> keys;
    for (auto it = edit.keys.cbegin(); it != edit.keys.cend(); ++it)
        keys.insert(move(it.key()), it.value());
    edit.keys = keys;
    for (auto &act : edit.acts)
        act.ms = move(act.ms);
    moveExtent(edit.extent);
    moveExtent(edit.shorts.extent);
    edit.timing = timing;
    return edit;
}

void dropAudio(Edit &edit, int intro) {
    edit = retimed(edit, {}, intro);
    edit.audioPath.clear();
    edit.audioStart = edit.audioEnd = 0;
}
