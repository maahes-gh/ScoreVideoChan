#include "lettering.h"
#include "ending.h"
#include "flow.h"
#include "info.h"
#include "passage.h"
#include "visual.h"
#include <QImageReader>
#include "pace.h"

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
    const int stage = p.edit.floor();
    const double base = qMin(1792 / area.width(), (stage - 128) / height);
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
    const double fit = qMin(1., (stage - 80) / bottom);
    for (int i = 0; i < title.size(); ++i) {
        const auto &b = title[i];
        const double scale = scales[i] * fit, width = b.box.width() * scale;
        const double x = qBound(64., anchor(b) - width * (b.align + 1) / 2, 1856 - width + .001);
        const double y = stage / 2. + (tops[i] - bottom / 2) * fit;
        for (const auto &line : b.lines)
            region(painter, 0, line,
                   QRectF(x + (line.x() - b.box.x()) * scale, y + (line.y() - b.box.y()) * scale,
                          line.width() * scale, line.height() * scale),
                   data.titleMask, data.titleArea);
    }
}

QList<Renderer::Placed> Renderer::placed(const Plan &p, int idx, int ms) const {
    const Scene s = p.scenes[idx];
    QList<Placed> result;
    if (!s.count)
        return result;
    const auto pose = poseOf(p, idx, ms);
    const double zoom = pose.zoom / 100.;
    constexpr double gap = 48;
    double total = (s.count - 1) * gap;
    for (int k = 0; k < s.count; ++k) {
        const auto &sys = data.systems[data.runs[s.first + k].system];
        total += sys.bounds.height() * s.scale / sys.space;
    }
    double y = p.middle() - total * zoom / 2 + pose.y * 10.8;
    const auto &top = data.systems[data.runs[s.first].system];
    for (int k = 0; k < s.count; ++k) {
        const auto &sys = data.systems[data.runs[s.first + k].system];
        const double factor = s.scale * zoom / sys.space;
        double x = 960 - sys.bounds.width() * factor / 2 + pose.x * 19.2;
        if (k > 0 && sys.shortLine)
            x += top.indent * s.scale * zoom / top.space - sys.indent * factor;
        result.append({s.first + k, {x, y}, factor});
        y += sys.bounds.height() * factor + gap * zoom;
    }
    return result;
}

void Renderer::drawScene(QPainter &painter, const Plan &p, int idx, int ms) {
    for (const auto &[run, at, factor] : placed(p, idx, ms)) {
        const auto &sys = data.systems[data.runs[run].system];
        region(painter, sys.page, sys.bounds, QRectF(at, sys.bounds.size() * factor), sys.mask,
               sys.maskArea);
    }
}

QImage Renderer::part(Layer wanted, QSize size, const Plan &p, int idx, int ms) {
    const auto fresh = [&] {
        QImage image(size,
                     wanted == Pictures ? QImage::Format_ARGB32_Premultiplied : QImage::Format_ARGB32);
        image.fill(wanted == Pictures ? Qt::transparent : Qt::white);
        return image;
    };
    if (idx == Change::Blank) { // is only copied where something is drawn on it
        auto &kept = blanks[wanted == Pictures];
        if (kept.size() != size)
            kept = fresh();
        return kept;
    }
    auto image = fresh();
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
    const auto &behind = p.edit.plain() ? paper : *on->bare;
    Sheet result{part(Notes, size, p, Change::Blank, ms), {}};
    if (!p.edit.plain())
        result.pictures = part(Pictures, size, p, Change::Blank, ms);
    QPainter painter(p.edit.plain() ? &result.notes : &result.pictures);
    painter.scale(size.width() / 1920., size.width() / 1920.);
    if (idx == Change::Title)
        card->paint(painter, wordsOf(data, p.edit.opening),
                    {ms / 1000., p.intro / 1000., p.edit.floor(), p.edit.titleZoom}, behind.tone,
                    behind.accent);
    else
        card->paint(painter, p.edit.ending, p.edit.opening,
                    {p.closingTime(ms) / 1000., (p.outro - p.closingLead()) / 1000., p.edit.floor()},
                    behind.tone, behind.accent);
    return result;
}

// The score at one moment if its notes wait for the music, as one line or on its screen.
Sheet Renderer::waiting(QSize size, const Plan &p, int idx, int ms) {
    const auto kind = p.edit.flow.on ? Ribbon::Running : Ribbon::Paged;
    auto &ribbon = ribbons[kind];
    if (!ribbon)
        ribbon = Ribbon::of(data, kind);
    const bool plain = p.edit.plain();
    Sheet result{QImage(size, QImage::Format_RGB32), {}};
    result.notes.fill(Qt::white);
    if (!plain)
        result.pictures = emptyLayer(size);
    const bool dark = !plain && on->bare->tone.dark;
    // The light has the colour of that of the keys.
    auto tint = plain ? Tint{.82, .1, 268} : tintOf(on->bare->accent);
    if (p.edit.piano.on && p.edit.piano.colour)
        tint = glowOf(p.edit.piano.colour, on->bare->accent);
    // The notes themselves need more contrast than what lies around them.
    const auto ink = colourOf(dark ? Tint{.87, qMin(tint.chroma, .085), tint.hue}
                                   : Tint{.55, qBound(.08, tint.chroma * 1.5, .12), tint.hue});
    if (!dark)
        tint = {.8, qMax(.09, tint.chroma), tint.hue};
    const auto pose = poseOf(p, idx, ms);
    const double pixels = size.width() / 1920.;
    const Ribbon::View view{p.scenes[idx].scale * pose.zoom / 100 * pixels,
                            (p.middle() + pose.y * 10.8) * pixels,
                            pose.x * 19.2 * pixels,
                            p.edit.margin * pixels,
                            colourOf(tint),
                            ink,
                            dark};
    if (kind == Ribbon::Running) {
        ribbon->draw(result, view, p.edit.flow, ms - p.intro);
        return result;
    }
    QList<Ribbon::Placed> systems;
    for (const auto &[run, at, factor] : placed(p, idx, ms))
        systems.append({run, at * pixels});
    ribbon->draw(result, view, p.edit.flow, systems, ms - p.intro);
    return result;
}

Sheet Renderer::scene(QSize size, const Plan &p, int idx, int ms) {
    if (idx == Change::Closing || (idx == Change::Title && !p.edit.opening.printed()))
        return designed(size, p, idx, ms);
    if (idx >= 0 && !p.scenes[idx].count)
        return {part(Notes, size, p, Change::Blank, ms), {}};
    if (idx >= 0 && p.edit.flow.waits())
        return waiting(size, p, idx, ms);
    bool pictures = idx == Change::Title && !data.pages[0].pictures.isEmpty();
    for (int k = 0; idx >= 0 && k < p.scenes[idx].count; ++k)
        pictures |=
            !data.pages[data.systems[data.runs[p.scenes[idx].first + k].system].page].pictures.isEmpty();
    if (p.edit.plain() || !pictures)
        return {part(All, size, p, idx, ms), {}};
    return {part(Notes, size, p, idx, ms), part(Pictures, size, p, idx, ms)};
}

// Until a title or an end card has settled, every moment of it looks different, and so does
// a score whose notes wait for the music.
static int momentOf(const Plan &plan, int index, int ms) {
    return index == Change::Title ? qMin(ms, TitleCard::settled(plan.edit.opening, plan.intro))
           : index == Change::Closing
               ? qMin(plan.closingTime(ms), TitleCard::settled(plan.edit.ending, plan.outro))
           : index >= 0 && plan.edit.flow.waits() ? ms
                                                  : 0;
}

// Draws a screen unless that is what the last drawing shows.
const Sheet &Renderer::keep(Screen &screen, QSize size, const Plan &plan, int index, int ms) {
    const std::array what{size.width(), index, momentOf(plan, index, ms)};
    const auto pose = poseOf(plan, index, ms);
    const auto shows = [&](const Screen &s) {
        return s.what == what && s.pose == pose && s.scenes == plan.scenes && s.edit == plan.edit;
    };
    // What came in last is what leaves next.
    if (&screen == &on->outgoing && !shows(on->outgoing) && shows(on->incoming))
        std::swap(on->incoming, on->outgoing);
    if (!shows(screen)) {
        screen.what = {}; // in case it cannot be drawn
        screen.sheet = scene(size, plan, index, ms);
        screen.edit = plan.edit;
        screen.scenes = plan.scenes;
        screen.pose = pose;
        screen.what = what;
    }
    return screen.sheet;
}

void Renderer::loadMask(const Crossing &way, QSize size) {
    if (way.travel || way.maskPath.isEmpty() || (loadedPath == way.maskPath && mask.size() == size))
        return;
    mask = readMask(way.maskPath).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    loadedPath = way.maskPath;
}

// What takes part in a transition. A title also covers the place of the moving notes.
static int rowsOf(const Plan &plan, const Change &change) {
    return change.from >= 0 && change.to >= 0 ? plan.stage : plan.edit.floor();
}

void Renderer::blend(Sheet &next, Sheet previous, const Plan &plan, const Change &change, int ms) {
    const auto &edit = plan.edit;
    const auto size = next.notes.size();
    loadMask(edit, size);
    // The very last frame has to be blank, not almost blank.
    const bool closing = change.to == Change::Blank;
    const int length = closing ? qMax(1, change.length - 1000 / edit.fps) : change.length;
    const Passage passage(edit, mask, qMin(1., double(ms - change.start) / length),
                          qRound(rowsOf(plan, change) * size.height() / 1080.));
    passage.draw(next.notes, previous.notes);
    if (!next.pictures.isNull() || !previous.pictures.isNull()) {
        for (auto image : {&next.pictures, &previous.pictures})
            if (image->isNull())
                *image = part(Pictures, size, plan, Change::Blank, ms);
        passage.draw(next.pictures, previous.pictures);
    }
    if (!passage.sheets())
        return;
    if (edit.plain()) {
        passage.drawSheets(next.notes, Qt::white, colourOf({.7, .06, hueOfGrey}));
        return;
    }
    if (next.pictures.isNull())
        next.pictures = emptyLayer(size);
    passage.drawSheets(next.pictures, on->ground->mean, on->ground->accent);
}

bool Renderer::drawSheet(QSize size, const Plan &plan, const Moment &now) {
    const auto &[time, index, change, ms] = now;
    const std::array moment{size.width(), index, change ? ms : -1 - momentOf(plan, index, ms), plan.from,
                            plan.to};
    const auto pose = poseOf(plan, index, ms);
    if (moment == on->sheetMoment && pose == on->sheetPose && plan.scenes == on->sheetScenes &&
        plan.edit == on->sheetEdit)
        return false;
    on->sheetMoment = {}; // in case the transition cannot be drawn
    if (!change) {
        on->sheet = keep(on->incoming, size, plan, index, ms);
    } else {
        const auto previous = keep(on->outgoing, size, plan, change.from, qMax(0, change.start - 1));
        auto next = keep(on->incoming, size, plan, change.to, ms);
        blend(next, previous, plan, change, ms);
        on->sheet = next;
    }
    on->sheetMoment = moment;
    on->sheetPose = pose;
    on->sheetEdit = plan.edit;
    on->sheetScenes = plan.scenes;
    return true;
}

// Where the moving notes begin: below the score, or below what a corner tells.
static int topOfVisual(const Edit &edit) {
    return edit.visual.place == Visual::Below ? edit.stage() : edit.info.below() ? 0 : rowsOf(edit.info);
}

bool Renderer::prepareGround(QSize size, const Edit &edit) {
    auto &bare = on->bare, &ground = on->ground;
    const auto &before = on->groundEdit;
    const bool same = bare && bare->image.size() == size && before.backdrop == edit.backdrop;
    const auto &notes = edit.piano.midi.isEmpty() ? data.notes : data.midis[edit.piano.midi];
    if (same && before.piano == edit.piano && before.visual == edit.visual &&
        topOfVisual(before) == topOfVisual(edit) && on->played.isSharedWith(notes))
        return false;
    if (!same)
        bare = std::make_unique<Ground>(groundOf(edit.backdrop, size));
    ground = std::make_unique<Ground>(*bare);
    on->keyboard.reset();
    on->visual.reset();
    // Both follow the key, so they begin with the same colour.
    if (edit.piano.keys && edit.backdrop.keys && greyness(ground->mean) > .5)
        ground->accent = colourOf(Tint{.82, .1, hueOfGrey});
    if (edit.piano.on)
        on->keyboard = std::make_unique<Keyboard>(edit.piano, notes, *ground);
    if (edit.visual.on())
        on->visual = std::make_unique<Visualizer>(edit.visual, edit.piano, notes, data.music, *ground,
                                                  topOfVisual(edit), edit.floor());
    on->played = notes;
    on->groundEdit = edit;
    on->rest = ground->image;
    on->mood = {};
    return true;
}

bool Renderer::follow(const Plan &plan, int ms) {
    const auto &drop = plan.edit.backdrop;
    auto &ground = *on->ground;
    const auto now = drop.moving() ? moodOf(data.music, drop, ground.tone.dark, ms) : Mood{};
    if (now == on->mood)
        return false;
    on->mood = now;
    ground.image = on->rest;
    ::follow(ground.image, ground.mean, now, qRound(plan.edit.floor() * ground.image.height() / 1080.));
    return true;
}

// Goes on with what is kept for an act, or takes the place of the one that was not used last.
void Renderer::enter(int act) {
    if (on->act != act)
        on = &sceneries[on == &sceneries[0]];
    on->act = act;
}

const Ground *Renderer::behind(int act) const {
    for (const auto &each : sceneries)
        if (each.act == act)
            return each.bare.get();
    return nullptr;
}

QImage Renderer::draw(QSize size, const Plan &plan, const Moment &now, bool empty) {
    enter(plan.actOf(now.index));
    const auto blank = [&] { return part(All, size, plan, Change::Blank, 0); };
    if (plan.edit.plain()) {
        drawSheet(size, plan, now);
        return empty ? blank() : on->sheet.notes;
    }
    const int ms = now.ms - plan.intro;
    const bool prepared = prepareGround(size, plan.edit), turned = drawSheet(size, plan, now);
    const bool moved = follow(plan, ms);
    const auto &ground = *on->ground;
    if (prepared || moved || turned || on->stage.isNull()) {
        on->stage = ground.image;
        print(on->stage, on->sheet, ground.tone, 0, size.height());
    }
    auto behind = ground.image, image = empty ? behind : on->stage;
    const double turn = plan.edit.piano.keys ? turnAt(data.music, ms) : 0;
    if (const double share = on->visual ? shareOf(now) : 0; share > 0) {
        // Behind the score it is fainter, so that the notes can be read.
        on->visual->paint(behind, ms, turn,
                          plan.edit.visual.place == Visual::Behind ? share * .6 : share);
        image = behind;
        if (!empty && data.printed())
            print(image, on->sheet, ground.tone, 0, size.height());
    }
    if (on->keyboard)
        on->keyboard->paint(image, behind, ground.tone, empty ? Sheet{blank(), {}} : on->sheet, now.ms,
                            ms, turn);
    addInfo(image, plan, now);
    return image;
}

// The title and the end card have the picture for themselves, and the last screen fades.
double Renderer::shareOf(const Moment &now) {
    const auto &[ms, index, change, scoreMs] = now;
    if (!change)
        return index >= 0;
    const double part = Pace::calm(double(ms - change.start) / change.length);
    return change.to >= 0 ? change.from >= 0 ? 1 : part : change.from >= 0 ? 1 - part : 0;
}

void Renderer::addInfo(QImage &image, const Plan &plan, const Moment &now) {
    const auto &info = plan.edit.info;
    const double share = info.on() ? shareOf(now) : 0;
    if (share <= 0)
        return;
    QPainter painter(&image);
    painter.scale(image.width() / 1920., image.width() / 1920.);
    paint(painter, info, tell(data, plan, now.ms), on->ground->tone, on->ground->accent, 0,
          plan.edit.stage(), share);
}

// From one act into another. What leaves goes on for as long as it can be seen: its keyboard
// and a score that runs.
QImage Renderer::cross(QSize size, const Plan &plan, const Change &change, int ms) {
    const std::array indexes{change.from, change.to};
    const std::array sides{plan.part(plan.actOf(change.from)), plan.part(plan.actOf(change.to))};
    const auto way = plan.way(change);
    loadMask(way, size);
    // Keyboards of the same height stay where they are while everything else moves.
    const bool same = sides[0].edit.floor() == sides[1].edit.floor();
    const int stage = way.travel && same ? sides[0].edit.floor() : 1080;
    const auto rows = [&](int height) { return qRound(height * size.height() / 1080.); };
    const double progress = double(ms - change.start) / change.length;
    const Passage passage(way, mask, progress, rows(stage));
    std::array<QImage, 2> pictures;
    std::array<Sheet, 2> sheets;
    std::array<Tone, 2> tones;
    static const auto white = groundOf(Backdrop{}, {16, 9});
    for (size_t i = 0; i < 2; ++i) {
        const bool leaves = !i && !sides[i].edit.flow.on;
        pictures[i] =
            draw(size, sides[i], {ms, indexes[i], {}, leaves ? change.start - 1 : ms}, passage.floats());
        sheets[i] = on->sheet;
        tones[i] = sides[i].edit.plain() ? white.tone : on->ground->tone;
    }
    auto &image = pictures[1];
    passage.drawWhole(image, pictures[0]);
    if (passage.sheets()) {
        const auto &ground = sides[1].edit.plain() ? white : *on->ground;
        passage.drawSheets(image, ground.mean, ground.accent);
    }
    if (!passage.floats())
        return image;
    // One score after the other over what lies behind them
    const Sheet nothing{part(Notes, size, plan, Change::Blank, 0), emptyLayer(size)};
    for (size_t i = 0; i < 2; ++i) {
        const Passage own(way, mask, progress, rows(sides[i].stage));
        auto &sheet = sheets[i];
        const auto move = [&](QImage &layer, const QImage &empty) {
            const auto before = i ? empty : layer;
            auto next = i ? layer : empty;
            own.draw(next, before);
            layer = next;
        };
        move(sheet.notes, nothing.notes);
        if (!sheet.pictures.isNull())
            move(sheet.pictures, nothing.pictures);
        print(image, sheet, tones[i], 0, size.height());
    }
    return image;
}

QImage Renderer::frame(const Plan &plan, int ms, int width) {
    const QSize size(width, width * 9 / 16);
    const auto change = plan.change(ms);
    if (change && plan.crosses(change))
        return cross(size, plan, change, ms);
    const int index = plan.index(ms);
    return draw(size, plan.part(plan.actOf(index)), {ms, index, change, ms});
}
