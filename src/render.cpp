#include "lettering.h"
#include "ending.h"
#include "flow.h"
#include "passage.h"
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

Renderer::Renderer(const Assets &a) : data(a) {}
Renderer::~Renderer() = default;

QSvgRenderer *Renderer::page(int n) {
    const auto &all = data.pages[n];
    const Layer wanted = all.pictures.isEmpty() ? All : shown;
    const int key = n * 3 + wanted;
    if (!cache.contains(key))
        cache.insert(key, new QSvgRenderer(wanted == All     ? all.svg
                                           : wanted == Notes ? all.notes
                                                             : all.pictures));
    return cache.object(key);
}

// Draws the source rectangle of a page into target. The mask covers maskArea in
// page coordinates and hides everything that belongs elsewhere.
void Renderer::region(QPainter &painter, int n, QRectF source, QRectF target, const QImage &hidden,
                      QRectF maskArea) {
    if (shown == Pictures && data.pages[n].pictures.isEmpty())
        return;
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
        const auto before = std::exchange(shown, All);
        region(part, 0, area, QRectF(ink.rect()), data.titleMask, data.titleArea);
        shown = before;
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
    const double base = qMin(1792 / area.width(), (p.stage - 128) / height);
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
    const double fit = qMin(1., (p.stage - 80) / bottom);
    for (int i = 0; i < title.size(); ++i) {
        const auto &b = title[i];
        const double scale = scales[i] * fit, width = b.box.width() * scale;
        const double x = qBound(64., anchor(b) - width * (b.align + 1) / 2, 1856 - width + .001);
        const double y = p.stage / 2. + (tops[i] - bottom / 2) * fit;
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
    double y = p.stage / 2. - total * zoom / 2 + pose.y * 10.8;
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

QImage Renderer::part(Layer wanted, QSize size, const Plan &p, int idx, int ms) {
    QImage image(size, wanted == Pictures ? QImage::Format_ARGB32_Premultiplied : QImage::Format_ARGB32);
    image.fill(wanted == Pictures ? Qt::transparent : Qt::white);
    if (idx == Change::Blank)
        return image;
    shown = wanted;
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / 1920., size.height() / 1080.);
    if (idx == Change::Title)
        drawTitle(painter, p);
    else
        drawScene(painter, p, idx, ms);
    shown = All;
    return image;
}

// On its own layer, which keeps all of its colours. A plain video has no layers.
Sheet Renderer::designed(QSize size, const Plan &p, int idx, int ms) {
    if (!card)
        card = std::make_unique<TitleCard>();
    static const auto paper = groundOf(Backdrop{}, {16, 9});
    const auto &behind = p.edit.plain() ? paper : *bare;
    Sheet result{part(Notes, size, p, Change::Blank, ms), {}};
    if (!p.edit.plain())
        result.pictures = part(Pictures, size, p, Change::Blank, ms);
    QPainter painter(p.edit.plain() ? &result.notes : &result.pictures);
    painter.scale(size.width() / 1920., size.width() / 1920.);
    if (idx == Change::Title)
        card->paint(painter, wordsOf(data, p.edit.opening),
                    {ms / 1000., p.intro / 1000., p.stage, p.edit.titleZoom}, behind.tone, behind.accent);
    else
        card->paint(painter, p.edit.ending, p.edit.opening,
                    {p.closingTime(ms) / 1000., (p.outro - p.closingLead()) / 1000., p.stage},
                    behind.tone, behind.accent);
    return result;
}

// The score as one line at one moment.
Sheet Renderer::running(QSize size, const Plan &p, int ms) {
    if (!ribbon)
        ribbon = Ribbon::of(data);
    const bool plain = p.edit.plain();
    Sheet result{QImage(size, QImage::Format_RGB32), {}};
    result.notes.fill(Qt::white);
    if (!plain)
        result.pictures = emptyLayer(size);
    const bool dark = !plain && bare->tone.dark;
    // The light has the colour of that of the keys.
    auto tint = plain ? Tint{.82, .1, 268} : tintOf(bare->accent);
    if (const auto &glow = glows[size_t(p.edit.piano.colour)]; p.edit.piano.on && p.edit.piano.colour)
        tint = {.82, glow.chroma, glow.hue};
    // The notes themselves need more contrast than what lies around them.
    const auto ink = colourOf(dark ? Tint{.87, qMin(tint.chroma, .085), tint.hue}
                                   : Tint{.55, qBound(.08, tint.chroma * 1.5, .12), tint.hue});
    if (!dark)
        tint = {.8, qMax(.09, tint.chroma), tint.hue};
    const auto pose = poseAt(p, ms);
    const double pixels = size.width() / 1920.;
    ribbon->draw(result,
                 {p.scenes.first().scale * pose.zoom / 100 * pixels,
                  (p.stage / 2. + pose.y * 10.8) * pixels, pose.x * 19.2 * pixels, p.edit.margin * pixels,
                  colourOf(tint), ink, dark},
                 p.edit.flow, ms - p.intro);
    return result;
}

Sheet Renderer::scene(QSize size, const Plan &p, int idx, int ms) {
    if (idx == Change::Closing || (idx == Change::Title && !p.edit.opening.printed()))
        return designed(size, p, idx, ms);
    if (idx >= 0 && p.edit.flow.on)
        return running(size, p, ms);
    bool pictures = idx == Change::Title && !data.pages[0].pictures.isEmpty();
    for (int k = 0; idx >= 0 && k < p.scenes[idx].count; ++k)
        pictures |=
            !data.pages[data.systems[data.runs[p.scenes[idx].first + k].system].page].pictures.isEmpty();
    if (p.edit.plain() || !pictures)
        return {part(All, size, p, idx, ms), {}};
    return {part(Notes, size, p, idx, ms), part(Pictures, size, p, idx, ms)};
}

// Until a title or an end card has settled, every moment of it looks different, and so does
// a score that runs.
static int momentOf(const Plan &plan, int index, int ms) {
    return index == Change::Title ? qMin(ms, TitleCard::settled(plan.edit.opening, plan.intro))
           : index == Change::Closing
               ? qMin(plan.closingTime(ms), TitleCard::settled(plan.edit.ending, plan.outro))
           : index >= 0 && plan.edit.flow.on ? ms
                                             : 0;
}

// Draws a screen unless that is what the last drawing shows.
const Sheet &Renderer::keep(Screen &screen, QSize size, const Plan &plan, int index, int ms) {
    const std::array what{size.width(), index, momentOf(plan, index, ms)};
    const auto pose = index < 0 ? Pose{} : poseAt(plan, ms);
    const auto shows = [&](const Screen &s) {
        return s.what == what && s.pose == pose && s.edit == plan.edit;
    };
    // What came in last is what leaves next.
    if (&screen == &outgoing && !shows(outgoing) && shows(incoming))
        std::swap(incoming, outgoing);
    if (!shows(screen)) {
        screen.what = {}; // in case it cannot be drawn
        screen.sheet = scene(size, plan, index, ms);
        screen.edit = plan.edit;
        screen.pose = pose;
        screen.what = what;
    }
    return screen.sheet;
}

void Renderer::blend(Sheet &next, Sheet previous, const Plan &plan, const Change &change, int ms) {
    const auto &edit = plan.edit;
    const auto size = next.notes.size();
    if (!edit.travel && !edit.maskPath.isEmpty() &&
        (loadedPath != edit.maskPath || mask.size() != size)) {
        mask = readMask(edit.maskPath).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        loadedPath = edit.maskPath;
    }
    // The very last frame has to be blank, not almost blank.
    const bool closing = change.to == Change::Blank;
    const int length = closing ? qMax(1, change.length - 1000 / edit.fps) : change.length;
    const Passage passage(edit, mask, qMin(1., double(ms - change.start) / length),
                          qRound(plan.stage * size.height() / 1080.));
    passage.draw(next.notes, previous.notes);
    if (!next.pictures.isNull() || !previous.pictures.isNull()) {
        for (auto image : {&next.pictures, &previous.pictures})
            if (image->isNull())
                *image = part(Pictures, size, plan, Change::Blank, ms);
        passage.draw(next.pictures, previous.pictures);
    }
    if (!passage.sheets())
        return;
    if (!ground || edit.plain()) {
        passage.drawSheets(next.notes, Qt::white, colourOf({.7, .06, hueOfGrey}));
        return;
    }
    if (next.pictures.isNull())
        next.pictures = emptyLayer(size);
    passage.drawSheets(next.pictures, ground->mean, ground->accent);
}

bool Renderer::drawSheet(QSize size, const Plan &plan, int ms) {
    const auto change = plan.change(ms);
    const int index = plan.index(ms);
    const std::array moment{size.width(), index, change ? ms : -1 - momentOf(plan, index, ms), plan.from,
                            plan.to};
    const auto pose = poseAt(plan, ms);
    if (moment == sheetMoment && pose == sheetPose && plan.edit == sheetEdit)
        return false;
    sheetMoment = {}; // in case the transition cannot be drawn
    if (!change) {
        sheet = keep(incoming, size, plan, index, ms);
    } else {
        const auto previous = keep(outgoing, size, plan, change.from, qMax(0, change.start - 1));
        auto next = keep(incoming, size, plan, change.to, ms);
        blend(next, previous, plan, change, ms);
        sheet = next;
    }
    sheetMoment = moment;
    sheetPose = pose;
    sheetEdit = plan.edit;
    return true;
}

bool Renderer::prepareGround(QSize size, const Edit &edit) {
    const bool same = bare && bare->image.size() == size && groundEdit.backdrop == edit.backdrop;
    const auto &notes = edit.piano.midi.isEmpty() ? data.notes : data.midis[edit.piano.midi];
    if (same && groundEdit.piano == edit.piano && played.isSharedWith(notes))
        return false;
    if (!same)
        bare = std::make_unique<Ground>(groundOf(edit.backdrop, size));
    ground = std::make_unique<Ground>(*bare);
    keyboard.reset();
    // Both follow the key, so they begin with the same colour.
    if (edit.piano.keys && edit.backdrop.keys && greyness(ground->mean) > .5)
        ground->accent = colourOf(Tint{.82, .1, hueOfGrey});
    if (edit.piano.on)
        keyboard = std::make_unique<Keyboard>(edit.piano, notes, *ground);
    played = notes;
    groundEdit = edit;
    rest = ground->image;
    mood = {};
    return true;
}

bool Renderer::follow(const Plan &plan, int ms) {
    const auto &drop = plan.edit.backdrop;
    const auto now = drop.moving() ? moodOf(data.music, drop, ground->tone.dark, ms) : Mood{};
    if (now == mood)
        return false;
    mood = now;
    ground->image = rest;
    ::follow(ground->image, ground->mean, mood, qRound(plan.stage * rest.height() / 1080.));
    return true;
}

QImage Renderer::frame(const Plan &plan, int ms, int width) {
    const QSize size(width, width * 9 / 16);
    if (plan.edit.plain()) {
        drawSheet(size, plan, ms);
        return sheet.notes;
    }
    const bool prepared = prepareGround(size, plan.edit), turned = drawSheet(size, plan, ms);
    const bool moved = follow(plan, ms - plan.intro);
    if (prepared || moved || turned || stage.isNull()) {
        stage = ground->image;
        print(stage, sheet, ground->tone, 0, size.height());
    }
    if (!keyboard)
        return stage;
    auto image = stage;
    keyboard->paint(image, *ground, sheet, ms, ms - plan.intro,
                    plan.edit.piano.keys ? turnAt(data.music, ms - plan.intro) : 0);
    return image;
}
