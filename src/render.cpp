#include "score.h"
#include <QPainter>
#include <QImageReader>

QImage readMask(const QString &path) {
    const auto unreadable = [&] {
        return say("トランジション画像を読み込めません。\n",
                   "The transition image could not be read.\n") +
               path;
    };
    QImageReader reader(path);
    auto size = reader.size();
    if (!size.isValid() || size.width() > 8192 || size.height() > 8192 ||
        (reader.format() != "png" && reader.format() != "jpeg" && reader.format() != "jpg"))
        throw unreadable();
    const auto img = reader.read();
    if (img.isNull())
        throw unreadable();
    return img.convertToFormat(QImage::Format_Grayscale8);
}

static void wipe(QImage &dest, const QImage &old, const QImage &mask, double t, bool reverse) {
    int table[256];
    for (int n = 0; n < 256; ++n)
        table[n] = qBound(0, qRound((t * 271 - (reverse ? 255 - n : n)) * 16), 256);
    for (int y = 0; y < dest.height(); ++y) {
        auto dst = reinterpret_cast<QRgb *>(dest.scanLine(y));
        auto src = reinterpret_cast<const QRgb *>(old.constScanLine(y));
        auto m = mask.constScanLine(y);
        for (int x = 0; x < dest.width(); ++x) {
            int a = table[m[x]];
            if (!a)
                dst[x] = src[x];
            else if (a != 256) {
                auto mix = [a](int l, int r) { return (l * (256 - a) + r * a) >> 8; };
                dst[x] = qRgb(mix(qRed(src[x]), qRed(dst[x])), mix(qGreen(src[x]), qGreen(dst[x])),
                              mix(qBlue(src[x]), qBlue(dst[x])));
            }
        }
    }
}

// Finds the lines of text in the header and groups those with the same
// alignment. Each group can then grow around its own centre or edge.
static QList<TitleBlock> findTitle(const QImage &ink, const QRectF &area) {
    const int width = ink.width();
    constexpr int wordGap = 18, lineGap = 3; // in thousandths of the page width
    QList<QRect> pieces;
    auto absorb = [&](QRect box, auto touches) {
        for (int i = int(pieces.size()) - 1; i >= 0; --i)
            if (touches(pieces[i], box)) {
                box |= pieces.takeAt(i);
                i = int(pieces.size());
            }
        pieces.append(box);
    };
    for (int y = 0; y < ink.height(); ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(ink.constScanLine(y));
        int from = -1, last = -1;
        for (int x = 0; x <= width + wordGap; ++x) {
            const bool dark = x < width && qGray(row[x]) <= 200;
            if (from >= 0 && x - last > wordGap) {
                absorb(QRect(QPoint(from, y), QPoint(last, y)), [](const QRect &a, const QRect &b) {
                    return b.top() - a.bottom() <= lineGap && a.left() <= b.right() &&
                           b.left() <= a.right();
                });
                from = -1;
            }
            if (dark) {
                from = from < 0 ? x : from;
                last = x;
            }
        }
    }
    // Words of one line whose spaces are wide because the text is large.
    for (const auto &box : QList(std::exchange(pieces, {})))
        absorb(box, [](const QRect &a, const QRect &b) {
            const int shared = qMin(a.bottom(), b.bottom()) - qMax(a.top(), b.top());
            const int apart = qMax(a.left(), b.left()) - qMin(a.right(), b.right());
            return shared * 2 > qMin(a.height(), b.height()) &&
                   apart <= qMax(wordGap, qMin(a.height(), b.height()) * 3 / 5);
        });
    std::sort(pieces.begin(), pieces.end(), [](const QRect &a, const QRect &b) {
        return a.top() != b.top() ? a.top() < b.top() : a.left() < b.left();
    });

    const double unit = area.width() / width;
    QList<TitleBlock> blocks;
    for (const auto &piece : pieces) {
        const auto padded = piece.adjusted(-2, -1, 2, 1);
        const QRectF line(area.x() + padded.x() * unit, area.y() + padded.y() * unit,
                          padded.width() * unit, padded.height() * unit);
        const double side = (piece.left() + piece.right() + 1) / 2. - width / 2.;
        const int align = qAbs(side) < width * .03 ? 0 : side > 0 ? 1 : -1;
        const auto n = blocks.size();
        TitleBlock *same =
            n && blocks[n - 1].align == align ? &blocks[n - 1]
            : n > 1 && blocks[n - 2].align == align && line.top() < blocks[n - 1].box.bottom()
                ? &blocks[n - 2]
                : nullptr;
        if (same) {
            same->box |= line;
            same->lines.append(line);
            continue;
        }
        const bool beside = n && line.top() < blocks[n - 1].box.bottom() - line.height() * .3;
        blocks.append({line, align, {line}, beside});
    }
    return blocks;
}

QSvgRenderer *Renderer::page(int n) {
    if (!cache.contains(n))
        cache.insert(n, new QSvgRenderer(data.pages[n].svg));
    return cache.object(n);
}

// Draws the source rectangle of a page into target. The mask covers maskArea in
// page coordinates and hides everything that belongs elsewhere.
void Renderer::region(QPainter &painter, int n, QRectF source, QRectF target, const QImage &hidden,
                      QRectF maskArea) {
    auto *svg = page(n);
    svg->setViewBox(source);
    painter.save();
    painter.setClipRect(target);
    if (hidden.isNull()) {
        svg->render(&painter, target);
    } else {
        QImage layer(painter.device()->width(), painter.device()->height(),
                     QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        QPainter part(&layer);
        part.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        part.setTransform(painter.transform());
        part.setClipRect(target);
        svg->render(&part, target);
        const double fx = target.width() / source.width(), fy = target.height() / source.height();
        part.setRenderHint(QPainter::Antialiasing, false);
        part.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        part.drawImage(QRectF(target.x() + (maskArea.x() - source.x()) * fx,
                              target.y() + (maskArea.y() - source.y()) * fy, maskArea.width() * fx,
                              maskArea.height() * fy),
                       hidden);
        part.end();
        painter.resetTransform();
        painter.drawImage(0, 0, layer);
    }
    painter.restore();
}

void Renderer::drawTitle(QPainter &painter, const Plan &p) {
    auto area = data.pages[0].box;
    area.setBottom(p.cut);
    if (titleCut != p.cut) {
        QImage ink(1000, qBound(1, qRound(1000 * area.height() / area.width()), 4000),
                   QImage::Format_ARGB32_Premultiplied);
        ink.fill(Qt::white);
        QPainter part(&ink);
        part.setRenderHint(QPainter::Antialiasing);
        region(part, 0, area, QRectF(ink.rect()), data.titleMask, data.titleArea);
        part.end();
        title = findTitle(ink, area);
        titleCut = p.cut;
    }
    if (title.isEmpty())
        return;
    // 100% shows the page at the width of the picture.
    double height = 0;
    for (const auto &block : title)
        height = qMax(height, block.box.bottom() - title.first().box.top());
    const double base = qMin(1792 / area.width(), 952 / height);
    // The point of a block that stays in place while its size changes.
    const auto anchor = [&](const TitleBlock &b) {
        const double at = b.align < 0 ? b.box.left() : b.align > 0 ? b.box.right() : b.box.center().x();
        return 960 + (at - area.center().x()) * base;
    };
    QList<double> scales, tops;
    double bottom = 0, sourceBottom = 0;
    for (const auto &b : title)
        scales.append(qMin(base * p.edit.titleZoom / 100., 1792 / b.box.width()));
    for (int i = 0; i < title.size(); ++i) {
        const auto &b = title[i];
        if (b.beside) {
            // Texts on the same row may only grow until they meet.
            const auto &other = title[i - 1];
            const double used =
                b.box.width() / (b.align ? 1 : 2) + other.box.width() / (other.align ? 1 : 2);
            const double limit = qMax(base, (qAbs(anchor(b) - anchor(other)) - 24) / used);
            scales[i] = qMin(scales[i], limit);
            tops.append(tops[i - 1] + (b.box.top() - other.box.top()) * scales[i]);
        } else {
            tops.append(!i ? 0
                           : bottom + qMax(b.lines.first().height() * .4, b.box.top() - sourceBottom) *
                                          qMin(scales[i - 1], scales[i]));
        }
        bottom = qMax(bottom, tops[i] + b.box.height() * scales[i]);
        sourceBottom = qMax(sourceBottom, b.box.bottom());
    }
    const double fit = qMin(1., 1000 / bottom);
    for (int i = 0; i < title.size(); ++i) {
        const auto &b = title[i];
        const double scale = scales[i] * fit, width = b.box.width() * scale;
        const double x = qBound(64., anchor(b) - width * (b.align + 1) / 2, 1856 - width + .001);
        const double y = 540 + (tops[i] - bottom / 2) * fit;
        for (const auto &line : b.lines)
            region(painter, 0, line,
                   QRectF(x + (line.x() - b.box.x()) * scale, y + (line.y() - b.box.y()) * scale,
                          line.width() * scale, line.height() * scale),
                   data.titleMask, data.titleArea);
    }
}

void Renderer::drawScene(QPainter &painter, const Plan &p, int idx, int ms) {
    const Scene s = p.scenes[idx];
    const auto pose = poseAt(p, ms);
    const double zoom = pose.zoom / 100.;
    constexpr double gap = 48;
    double total = (s.count - 1) * gap;
    for (int k = 0; k < s.count; ++k) {
        const auto &sys = data.systems[data.runs[s.first + k].system];
        total += sys.bounds.height() * s.scale / sys.space;
    }
    double y = 540 - total * zoom / 2 + pose.y * 10.8;
    const auto &top = data.systems[data.runs[s.first].system];
    for (int k = 0; k < s.count; ++k) {
        const auto &sys = data.systems[data.runs[s.first + k].system];
        const double factor = s.scale * zoom / sys.space;
        double x = 960 - sys.bounds.width() * factor / 2 + pose.x * 19.2;
        if (k > 0 && sys.shortLine)
            x += top.indent * s.scale * zoom / top.space - sys.indent * factor;
        region(painter, sys.page, sys.bounds,
               QRectF(x, y, sys.bounds.width() * factor, sys.bounds.height() * factor), sys.mask,
               sys.maskArea);
        y += sys.bounds.height() * factor + gap * zoom;
    }
}

QImage Renderer::scene(QSize size, const Plan &p, int idx, int ms) {
    QImage image(size, QImage::Format_ARGB32);
    image.fill(Qt::white);
    if (idx == Change::Blank)
        return image;
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / 1920., size.height() / 1080.);
    if (idx == Change::Title)
        drawTitle(painter, p);
    else
        drawScene(painter, p, idx, ms);
    return image;
}

void Renderer::blend(QImage &image, const QImage &previous, const Edit &edit, double progress) {
    if (edit.maskPath.isEmpty()) {
        QPainter painter(&image);
        painter.setOpacity(1. - progress);
        painter.drawImage(0, 0, previous);
        return;
    }
    if (loadedPath != edit.maskPath || mask.size() != image.size()) {
        mask =
            readMask(edit.maskPath).scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        loadedPath = edit.maskPath;
    }
    wipe(image, previous, mask, progress, edit.reverse);
}

QImage Renderer::frame(const Plan &plan, int ms, int width) {
    const QSize size(width, width * 9 / 16);
    const auto change = plan.change(ms);
    if (!change)
        return scene(size, plan, plan.index(ms), ms);
    if (outgoingStart != change.start || outgoing.size() != size || !(outgoingEdit == plan.edit)) {
        outgoing = scene(size, plan, change.from, qMax(0, change.start - 1));
        outgoingStart = change.start;
        outgoingEdit = plan.edit;
    }
    auto image = scene(size, plan, change.to, ms);
    // The very last frame has to be blank, not almost blank.
    const bool closing = change.to == Change::Blank;
    const int length = closing ? qMax(1, change.length - 1000 / plan.edit.fps) : change.length;
    blend(image, outgoing, plan.edit, qMin(1., double(ms - change.start) / length));
    return image;
}
