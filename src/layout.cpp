#include "layout.h"
#include <QPainter>
#include <cmath>

namespace {
// About six pixels per staff space on A4, enough to tell neighbouring marks apart.
constexpr double rasterWidth = 1100, rasterHeight = 2000;
constexpr int unassigned = -1, pageText = -2;

struct Raster {
    int width = 0, height = 0;
    std::vector<char> ink, solid; // solid also fills the gaps inside words
    std::vector<qint16> owner;
    int at(int x, int y) const { return y * width + x; }
};

// The most common brightness is the paper; everything else counts as ink.
Raster readInk(QSvgRenderer &svg, QSize size) {
    QImage img(size, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing);
    svg.render(&painter, QRectF(QPointF(), QSizeF(size)));
    painter.end();
    img = img.convertToFormat(QImage::Format_Grayscale8);
    Raster r{size.width(), size.height(), {}, {}, {}};
    const size_t total = size_t(r.width) * size_t(r.height);
    r.ink.resize(total);
    r.owner.assign(total, unassigned);
    std::array<qint64, 256> histogram{};
    for (int y = 0; y < r.height; ++y) {
        const uchar *row = img.constScanLine(y);
        for (int x = 0; x < r.width; ++x)
            ++histogram[row[x]];
    }
    const int paper = int(std::max_element(histogram.begin(), histogram.end()) - histogram.begin());
    for (int y = 0; y < r.height; ++y) {
        const uchar *row = img.constScanLine(y);
        for (int x = 0; x < r.width; ++x)
            r.ink[size_t(r.at(x, y))] = std::abs(row[x] - paper) > 13;
    }
    return r;
}

// Floods outwards from every staff at once. Crossing ink is free and crossing
// paper costs one step per pixel, so a note stays with the staff its stem or
// ledger lines lead to, and a slur or fingering stays with the closest note.
void flood(Raster &r, std::vector<std::pair<int, qint16>> current, int limit) {
    std::vector<std::pair<int, qint16>> next;
    for (int distance = 0; distance <= limit && !current.empty(); ++distance) {
        while (!current.empty()) {
            const auto [p, id] = current.back();
            current.pop_back();
            auto &owner = r.owner[size_t(p)];
            if (owner != unassigned)
                continue;
            owner = id;
            const int x = p % r.width, y = p / r.width;
            auto visit = [&](int q) {
                if (r.owner[size_t(q)] == unassigned)
                    (r.solid[size_t(q)] ? current : next).emplace_back(q, id);
            };
            if (x > 0)
                visit(p - 1);
            if (x + 1 < r.width)
                visit(p + 1);
            if (y > 0)
                visit(p - r.width);
            if (y + 1 < r.height)
                visit(p + r.width);
        }
        current.swap(next);
    }
}
} // namespace

void assignInk(Assets &a, int page, QSvgRenderer &svg, const QList<QRectF> &staves, const Marks &marks,
               QList<Drawn> &drawn) {
    const auto view = svg.viewBoxF();
    const double scale = qMin(rasterWidth / view.width(), rasterHeight / view.height());
    const QSize size(qCeil(view.width() * scale), qCeil(view.height() * scale));
    if (size.width() < 8 || size.height() < 8)
        throw badScore("page shape");
    auto r = readInk(svg, size);
    auto pixels = [&](const QRectF &box) {
        QRect rect(
            QPoint(qFloor((box.left() - view.left()) * scale), qFloor((box.top() - view.top()) * scale)),
            QPoint(qCeil((box.right() - view.left()) * scale),
                   qCeil((box.bottom() - view.top()) * scale)));
        return rect & QRect(QPoint(), size);
    };
    r.solid = r.ink;
    for (const auto &word : marks.words) {
        const auto rect = pixels(word);
        for (int y = rect.top(); y <= rect.bottom(); ++y)
            for (int x = rect.left(); x <= rect.right(); ++x)
                r.solid[size_t(r.at(x, y))] = 1;
    }
    for (const auto &link : marks.links) {
        const QPointF from = (link.p1() - view.topLeft()) * scale, step = (link.p2() - link.p1()) * scale;
        const int count = qMax(1, qCeil(2 * qMax(qAbs(step.x()), qAbs(step.y()))));
        for (int k = 0; k <= count; ++k) {
            const QPoint pt = (from + step * k / count).toPoint();
            for (int dx = 0; dx < 2; ++dx)
                if (QRect(QPoint(), size).contains(pt.x() + dx, pt.y()))
                    r.solid[size_t(r.at(pt.x() + dx, pt.y()))] = 1;
        }
    }
    for (const auto &text : marks.pageTexts) {
        const auto rect = pixels(text);
        for (int y = rect.top(); y <= rect.bottom(); ++y)
            for (int x = rect.left(); x <= rect.right(); ++x)
                r.owner[size_t(r.at(x, y))] = pageText;
    }
    std::vector<std::pair<int, qint16>> seeds;
    double space = 0;
    for (int i = 0; i < a.systems.size(); ++i) {
        if (a.systems[i].page != page)
            continue;
        space = qMax(space, a.systems[i].space);
        const auto rect = pixels(staves[i]);
        for (int y = rect.top(); y <= rect.bottom(); ++y)
            for (int x = rect.left(); x <= rect.right(); ++x)
                seeds.emplace_back(r.at(x, y), qint16(i));
    }
    if (seeds.empty())
        return;
    flood(r, std::move(seeds), qRound(space * 15 * scale));

    // An element belongs to the system that has most of its ink.
    for (auto &item : drawn) {
        const auto rect = pixels(item.box);
        QHash<int, int> votes;
        for (int y = rect.top(); y <= rect.bottom(); ++y)
            for (int x = rect.left(); x <= rect.right(); ++x)
                if (const auto p = size_t(r.at(x, y)); r.ink[p] && r.owner[p] != unassigned)
                    ++votes[r.owner[p]];
        int most = 0;
        for (auto it = votes.cbegin(); it != votes.cend(); ++it)
            if (it.value() > most) {
                most = it.value();
                item.system = it.key();
            }
    }

    QHash<int, QRect> found;
    for (int y = 0; y < r.height; ++y) {
        for (int x = 0; x < r.width; ++x) {
            const auto p = size_t(r.at(x, y));
            if (!r.ink[p] || r.owner[p] < 0)
                continue;
            auto &box = found[r.owner[p]];
            box = box.isNull() ? QRect(x, y, 1, 1) : box | QRect(x, y, 1, 1);
        }
    }
    auto alpha = [&](QRect rect, auto visible, bool &needed) {
        QImage mask(rect.size(), QImage::Format_Alpha8);
        for (int y = 0; y < rect.height(); ++y) {
            uchar *row = mask.scanLine(y);
            for (int x = 0; x < rect.width(); ++x) {
                const auto p = size_t(r.at(rect.left() + x, rect.top() + y));
                const bool show = visible(r.owner[p]);
                row[x] = show ? 255 : 0;
                needed |= !show && r.ink[p];
            }
        }
        return mask;
    };
    auto toPage = [&](QRect rect) {
        return QRectF(view.left() + rect.left() / scale, view.top() + rect.top() / scale,
                      rect.width() / scale, rect.height() / scale);
    };
    // Masks reach a little past the visible area so that their own edge never shows.
    auto wider = [&](QRect rect) { return rect.adjusted(-3, -3, 3, 3) & QRect(QPoint(), size); };
    const int air = qMax(2, qRound(space * .5 * scale));
    for (int i = 0; i < a.systems.size(); ++i) {
        auto &s = a.systems[i];
        if (s.page != page)
            continue;
        const auto box = pixels(staves[i]) | found.value(i);
        // Keep both side margins equal so that consecutive systems line up.
        const int side =
            qMax(0, qMin(pixels(s.bounds).left(), qMin(box.left(), r.width - 1 - box.right()) - air));
        const QRect rect =
            QRect(QPoint(side, box.top() - air), QPoint(r.width - 1 - side, box.bottom() + air)) &
            QRect(QPoint(), size);
        s.bounds = toPage(rect);
        s.maskArea = toPage(wider(rect));
        bool needed = false;
        auto mask = alpha(wider(rect), [i](int owner) { return owner == i; }, needed);
        s.mask = needed ? mask : QImage();
    }
    if (page == 0) {
        const QRect rect = wider(pixels(QRectF(view.topLeft(), QPointF(view.right(), a.firstStaff))));
        bool needed = false;
        const auto mask = alpha(rect, [](int owner) { return owner < 0; }, needed);
        a.titleMask = needed ? mask : QImage();
        a.titleArea = toPage(rect);
    }
}
