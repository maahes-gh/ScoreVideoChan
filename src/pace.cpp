#include "pace.h"
#include <array>
#include <cmath>
#include <numbers>

namespace {
// The curve of cubic-bezier() in CSS from (0, 0) to (1, 1), as a table: finding the time on
// it takes a search, which every letter of every frame would repeat.
class Curve {
  public:
    Curve(double x1, double y1, double x2, double y2) {
        const auto along = [](double a, double b, double s) {
            return 3 * (1 - s) * (1 - s) * s * a + 3 * (1 - s) * s * s * b + s * s * s;
        };
        double s = 0;
        for (int i = 0; i <= steps; ++i) {
            const double x = double(i) / steps;
            double low = s, high = 1; // x only grows with s
            for (int turn = 0; turn < 40; ++turn) {
                s = (low + high) / 2;
                (along(x1, x2, s) < x ? low : high) = s;
            }
            points[size_t(i)] = along(y1, y2, s);
        }
        points.front() = 0;
        points.back() = 1;
    }
    double at(double part) const {
        const double x = qBound(0., part, 1.) * steps;
        const int i = qMin(int(x), steps - 1);
        return points[size_t(i)] + (points[size_t(i) + 1] - points[size_t(i)]) * (x - i);
    }

  private:
    static constexpr int steps = 512;
    std::array<double, steps + 1> points;
};
} // namespace

double Pace::arrive(double part) {
    static const Curve curve(.08, .72, .12, 1);
    return curve.at(part);
}
double Pace::leave(double part) {
    static const Curve curve(.66, .04, .95, .75);
    return curve.at(part);
}
double Pace::rush(double part) {
    static const Curve curve(.74, .03, .14, 1);
    return curve.at(part);
}
double Pace::calm(double part) {
    static const Curve curve(.45, .05, .3, 1);
    return curve.at(part);
}
double Pace::spring(double part) {
    part = qBound(0., part, 1.) - 1;
    return 1 + 2.4 * part * part * part + 1.4 * part * part;
}

double Pace::swing(double part) {
    part = qBound(0., part, 1.);
    return 1.4 * std::sin(3 * std::numbers::pi * part) * (1 - part) * (1 - part);
}

Pace::Size Pace::jelly(double part) {
    struct Key {
        double at, wide, high;
    };
    static constexpr std::array<Key, 6> keys{
        {{0, .35, .2}, {.32, .86, 1.2}, {.54, 1.1, .88}, {.74, .96, 1.05}, {.9, 1.01, .985}, {1, 1, 1}}};
    part = qBound(0., part, 1.);
    size_t i = 1;
    while (i + 1 < keys.size() && part > keys[i].at)
        ++i;
    const auto &a = keys[i - 1], &b = keys[i];
    double t = (part - a.at) / (b.at - a.at);
    // It is thrown up at first and then swings.
    t = i == 1 ? 1 - (1 - t) * (1 - t) : t * t * (3 - 2 * t);
    return {a.wide + (b.wide - a.wide) * t, a.high + (b.high - a.high) * t};
}
