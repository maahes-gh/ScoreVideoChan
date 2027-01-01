#include "highlights.h"
#include <algorithm>

// The values of all measures as distances from their mean, in parts of their usual distance. Then
// sums from the beginning on, so that the mean of any part takes two of them.
static QList<double> summed(QList<double> values, const QList<int> &starts) {
    const int count = int(values.size());
    const double whole = qMax(1, starts.last() - starts.first());
    double mean = 0, spread = 0;
    for (int i = 0; i < count; ++i)
        mean += values[i] * (starts[i + 1] - starts[i]) / whole;
    for (int i = 0; i < count; ++i)
        spread += (values[i] - mean) * (values[i] - mean) * (starts[i + 1] - starts[i]) / whole;
    spread = std::sqrt(spread);
    QList<double> sums{0};
    for (int i = 0; i < count; ++i)
        sums.append(sums.last() + (spread > 1e-9 ? qBound(-2.5, (values[i] - mean) / spread, 2.5) : 0) *
                                      (starts[i + 1] - starts[i]));
    return sums;
}

Highlights::Highlights(const Music &music, const QList<Note> &notes, int duration) {
    for (const auto &bar : music.bars)
        if (bar.ms < duration && (starts.isEmpty() || bar.ms > starts.last())) {
            starts.append(bar.ms);
        }
    if (starts.isEmpty())
        starts.append(0);
    starts.append(qMax(duration, starts.last() + 1));
    const int count = int(starts.size()) - 1;
    const auto barAt = [&](int ms) {
        return qBound(0, int(std::ranges::upper_bound(starts, ms) - starts.begin()) - 1, count - 1);
    };
    // How loud the notes of a measure are, and how many of them there are in a second
    QList<double> force(count), crowd(count);
    for (const auto &note : notes)
        if (note.ms < duration) {
            const int bar = barAt(note.ms);
            force[bar] += note.loud;
            crowd[bar] += 1;
        }
    for (int i = 0; i < count; ++i) {
        force[i] /= qMax(1., crowd[i]);
        crowd[i] *= 1000. / (starts[i + 1] - starts[i]);
    }
    forces = summed(force, starts);
    crowds = summed(crowd, starts);
    for (const auto &mark : music.marks)
        marks.insert(barAt(mark.ms), mark.text);
}

double Highlights::mean(const QList<double> &sums, int first, int end) const {
    return (sums[end] - sums[first]) / (starts[end] - starts[first]);
}

std::optional<Highlights::Part> Highlights::part(int first, int end) const {
    const int length = starts[end] - starts[first];
    if (length < shortest || length > longest)
        return {};
    const double force = mean(forces, first, end), crowd = mean(crowds, first, end);
    // What the first two measures are more than the two before them
    const int before = qMax(0, first - 2), after = qMin(end, first + 2);
    const double rise = first ? (mean(forces, first, after) + mean(crowds, first, after) -
                                 mean(forces, before, first) - mean(crowds, before, first)) /
                                    2
                              : 0;
    const double worth = (force + crowd) / 2 + .6 * marks.contains(first) +
                         .3 * (marks.contains(end) || end == bars()) + .3 * qBound(0., rise, 2.) -
                         .35 * std::abs(std::log2(double(length) / usual));
    return Part{first,       end,         starts[first], starts[end], worth, marks.value(first),
                force > .25, crowd > .25, rise > .6};
}

// The best one first, and then again the best one of those that do not overlap any before it. A sum
// of several would rather cut the climax of a piece in two. A part is at most a minute long, so few
// measures have to be tried for its end.
QList<Highlights::Part> Highlights::best(int most) const {
    QList<Part> all, result;
    for (int first = 0; first < bars(); ++first)
        for (int end = first + 1; end <= bars() && starts[end] - starts[first] <= longest; ++end)
            if (const auto made = part(first, end))
                all.append(*made);
    while (!all.isEmpty() && result.size() < most) {
        const auto next = *std::ranges::max_element(all, {}, &Part::worth);
        result.append(next);
        all.removeIf([&](const Part &each) { return each.first < next.end && each.end > next.first; });
    }
    return result;
}
