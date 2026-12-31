#include "timeline.h"
#include "music.h"
#include <algorithm>
#include <numbers>

Timeline::Timeline(QWidget *parent) : QWidget(parent) {
    growth.step = [this] {
        scale = std::exp(double(growth));
        updateBar();
        bar->setValue(qRound(pixels(fixed)) - (still - left));
    };
    for (auto glide : {&fresh, &built, &settled})
        glide->step = [this] { renew(); };
    setMouseTracking(true);
    setFixedHeight(keys + keyHeight + 14);
    setCursor(Qt::PointingHandCursor);
    bar->setCursor(Qt::ArrowCursor);
    bar->setFocusPolicy(Qt::NoFocus);
    bar->hide();
    connect(bar, &QScrollBar::valueChanged, this, [this] {
        framed.set(0);
        renew();
    });
}

void Timeline::renew() {
    picture = {};
    update();
}

int Timeline::timeAt(double at) const {
    return qBound(0, qRound((at - left + bar->value()) * plan->duration / (scale * span())),
                  plan->duration - 1);
}

void Timeline::updateBar() {
    if (!plan || plan->duration <= 0)
        return;
    framed.set(0); // what it surrounds is somewhere else
    scale = qBound(1., scale, maxScale());
    goal = qBound(1., goal, maxScale());
    bar->setGeometry(left, height() - 13, span(), 11);
    bar->setRange(0, qRound(scale * span()) - span());
    bar->setPageStep(span());
    bar->setSingleStep(qMax(1, span() / 12));
    bar->setVisible(scale > 1);
    renew();
}

void Timeline::fit() {
    growth.stop();
    scale = goal = 1;
    updateBar();
    if (zoomed)
        zoomed();
}

void Timeline::zoom(double factor, int at) {
    if (!plan)
        return;
    if (at < 0) // the position if it can be seen, otherwise the middle
        at = x(pos) >= left && x(pos) <= left + span() ? x(pos) : left + span() / 2;
    fixed = (at - left + bar->value()) * plan->duration / (scale * span());
    still = at;
    goal = qBound(1., (growth.runs() ? goal : scale) * factor, maxScale());
    const double end = std::log(goal);
    growth.set(std::log(scale));
    growth.to(end);
    if (zoomed)
        zoomed();
}

void Timeline::setPos(int ms) {
    auto seen = [&](int at) { return at >= left && at <= left + span(); };
    const bool was = plan && seen(x(pos)), jump = qAbs(ms - pos) > 500;
    const double old = plan ? x(pos) + lag : 0;
    // The line runs to a place that is far away. It arrives after the picture.
    const auto run = qScopeGuard([&] {
        if (!jump || scrubbing || grabbed != Handle::None || !was || !seen(x(pos)))
            return;
        lag.set(old - x(pos));
        lag.to(0);
    });
    // Only the line moves as long as the screen, the template and the keyframe stay.
    const auto key = [&](int at) { return plan->edit.keys.contains(at - plan->intro); };
    if (plan && (plan->index(ms) != plan->index(pos) || key(ms) || key(pos)))
        picture = {};
    pos = ms;
    update();
    if (!plan || scale <= 1 || grabbed != Handle::None || seen(x(pos)))
        return;
    if (scrubbing) // only as far as the pointer went beyond the edge
        bar->setValue(bar->value() + x(pos) - (x(pos) < left ? left : left + span()));
    else if (was || jump) // stays put when another part is being looked at
        bar->setValue(bar->value() + x(pos) - left - span() / 10);
}

void Timeline::setRange(Range range) {
    if (range.low == exported.low && range.high == exported.high)
        return;
    exported = range;
    renew();
}

// A template that is new somewhere runs across the one that was there.
void Timeline::setParts(const QList<Part> &now) {
    QList<int> starts;
    for (int act = 0; plan && act < now.size(); ++act)
        starts.append(act ? plan->actStart(act) : 0);
    if (now == parts && starts == begins)
        return;
    before = std::exchange(parts, now);
    began = std::exchange(begins, starts);
    fresh.set(0);
    fresh.to(1);
    renew();
}

QRectF Timeline::nameBox(int act) const {
    const int to = act + 1 < begins.size() ? begins[act + 1] : plan->duration;
    const double from = x(begins[act]), end = x(to);
    return {from, names + 1., qMax(1., end - from - 2), nameHeight - 2.};
}

// The keyframe nearest to the pointer, if it is in their row
int Timeline::keyAt(QPoint point) const {
    if (!plan || !inKeys(point.y()) || point.y() >= keys + keyHeight)
        return -1;
    int best = -1, distance = 8;
    const auto &all = plan->edit.keys;
    for (auto it = all.lowerBound(timeAt(point.x() - 8) - plan->intro); it != all.end(); ++it) {
        const int away = qAbs(x(it.key() + plan->intro) - point.x());
        if (x(it.key() + plan->intro) > point.x() + 8)
            break;
        if (away < distance) {
            distance = away;
            best = it.key();
        }
    }
    return best;
}

Timeline::Handle Timeline::handleAt(QPoint point, int &found) const {
    if (!plan || plan->scenes.empty())
        return Handle::None;
    // Leave the middle of narrow blocks free for selecting them.
    auto near = [&](int from, int at, int to) {
        const int narrow = qMin(x(at) - x(from), x(to) - x(at));
        return qAbs(x(at) - point.x()) <= qBound(1, narrow / 4, 6);
    };
    if (inNames(point.y())) {
        for (int act = 1; act < begins.size(); ++act)
            if (near(begins[act - 1], begins[act],
                     act + 1 < begins.size() ? begins[act + 1] : plan->duration)) {
                found = act;
                return Handle::Act;
            }
        return Handle::None;
    }
    if (!inRow(point.y()))
        return Handle::None;
    if (plan->intro && near(0, plan->intro, plan->sceneEnd(0)))
        return Handle::Intro;
    for (int i = 1; i < plan->scenes.size(); ++i) {
        const int act = plan->scenes[i].act;
        const bool first = act != plan->scenes[i - 1].act;
        if ((!first && plan->edit.look(act).flow.on) ||
            !near(plan->sceneStart(i - 1), plan->sceneStart(i), plan->sceneEnd(i)))
            continue;
        found = first ? act : i;
        return first ? Handle::Act : Handle::Scene;
    }
    return Handle::None;
}

void Timeline::pick(QPointF point) {
    const int key = scrubbing ? keyAt(point.toPoint()) : -1;
    seek(key < 0 ? timeAt(point.x()) : key + plan->intro);
}

int Timeline::dragged(int to) const {
    return qRound((qBound(left, to, left + span()) - anchor) / pixels(1));
}

void Timeline::drag(int to, bool free) {
    if (grabbed != Handle::Key) {
        aim = landing(grabbed, item, dragged(to), free);
        update();
        return;
    }
    const int key = carry(item, origin + dragged(to), free, item == origin);
    const bool moved = key != item;
    grabbed = Handle::Key; // the change let go of it
    item = over = key;
    last = -1;
    aim = plan->intro + key;
    if (moved)
        seek(aim);
    update();
}

// Moving a boundary by accident is easy and hard to notice, so it needs a key.
void Timeline::setMovable(bool on) {
    if (on == movable || grabbed != Handle::None || scrubbing)
        return;
    movable = on;
    point();
}

void Timeline::letGo() {
    grabbed = pointed = Handle::None;
    aim = item = over = last = -1;
    framed.set(0);
    if (plan)
        compare();
    renew();
}

void Timeline::build() {
    compare();
    settled.set(1);
    fresh.set(1);
    built.set(0);
    built.to(1);
}

// Only what was added or taken away moves. When both happen, it is another division.
void Timeline::News::take(const QList<int> &now) {
    const auto without = [](const QList<int> &these, const QList<int> &others) {
        QList<int> rest;
        std::ranges::set_difference(these, others, std::back_inserter(rest));
        return rest;
    };
    come = without(now, all);
    gone = without(all, now);
    if (!come.isEmpty() && !gone.isEmpty())
        come = gone = {};
    all = now;
}

void Timeline::compare() {
    QList<int> starts;
    for (const auto &scene : plan->scenes)
        starts.append(scene.ms);
    cuts.take(starts);
    marks.take(plan->edit.keys.keys());
    for (const auto &news : {cuts, marks})
        if (!news.come.isEmpty() || !news.gone.isEmpty()) {
            settled.set(0);
            settled.to(1);
        }
}

double Timeline::there(double at) const {
    return Pace::arrive(qBound(0., (built - .6 * (at - left) / span()) / .4, 1.));
}

QRect Timeline::block(int index) const {
    const bool title = index == Change::Title, closing = index == Change::Closing;
    const int begin = x(title     ? 0
                        : closing ? plan->musicEnd()
                                  : plan->sceneStart(index)),
              end = x(title     ? plan->intro
                      : closing ? plan->duration
                                : plan->sceneEnd(index));
    return {begin, row, qMax(1, end - begin - 1), rowHeight};
}

void Timeline::follow() {
    const bool named = inNames(pointer.y()) && !begins.isEmpty();
    if (!plan || !underMouse() || over >= 0 || plan->scenes.empty() || (!named && !inRow(pointer.y()))) {
        framed.to(0);
        return;
    }
    const int ms = timeAt(pointer.x());
    const auto place =
        named ? nameBox(qMin(plan->act(ms), int(begins.size()) - 1)) : QRectF(block(plan->index(ms)));
    const bool runs = framed.goal() > 0;
    for (const auto &[glide, end] :
         {std::pair{&frameLeft, place.left()}, {&frameRight, place.right()}, {&frameTop, place.top()}}) {
        if (runs)
            glide->to(end);
        else
            glide->set(end);
    }
    framed.to(1);
}

// Shows what a press at the place of the pointer would do.
void Timeline::point() {
    const bool here = plan && underMouse();
    pointed = here ? handleAt(pointer, item) : Handle::None;
    const int key = here ? keyAt(pointer) : -1;
    if (key != over) {
        last = std::exchange(over, key);
        swell.set(0);
        swell.to(1);
    }
    follow();
    setCursor(movable && pointed != Handle::None ? Qt::SizeHorCursor : Qt::PointingHandCursor);
    setToolTip(here ? tipAt(pointer) : QString());
    update();
}

QString Timeline::tipAt(QPoint at) const {
    if (pointed != Handle::None)
        return say(
            "境界は、Ctrlを押しながらドラッグすると動かせます。\nAltも押すと、小節の始まりに吸着しま"
            "せん。",
            "Hold Ctrl and drag to move this boundary.\nWith Alt as well, it does not stick to "
            "the measures.");
    if (over >= 0) {
        const auto pose = plan->edit.keys.value(over);
        return say("キーフレーム %1\n倍率 %2%、横 %3%、縦 "
                   "%4%\nドラッグで動かし、右クリックで削除します。\nAltを押しながらドラッグすると、"
                   "小節に吸着しません。",
                   "Keyframe %1\nZoom %2%, horizontal %3%, vertical %4%\nDrag it to move it, right-click "
                   "it to delete it.\nWith Alt it does not stick to the measures.")
            .arg(timeText(plan->intro + over))
            .arg(pose.zoom)
            .arg(pose.x)
            .arg(pose.y);
    }
    const int ms = timeAt(at.x());
    if (inNames(at.y()) && !parts.isEmpty()) {
        const int act = qMin(plan->act(ms), int(parts.size()) - 1);
        const int to = act + 1 < begins.size() ? begins[act + 1] : plan->duration;
        return QString("%1%2\n%3 - %4\n")
                   .arg(parts[act].name,
                        parts[act].changed ? say(" (変更あり)", " (changed)") : QString(),
                        timeText(begins[act], false), timeText(to, false)) +
               say("ダブルクリックでテンプレートを選びます。\n右クリックで、分割、統合、範囲の指定ができ"
                   "ます。",
                   "Double-click to choose a template.\nRight-click to split it, to merge it or to "
                   "choose a range.");
    }
    if (!inRow(at.y()))
        return {};
    const int i = plan->index(ms);
    auto tip = i == Change::Title     ? say("タイトル", "Title")
               : i == Change::Closing ? say("エンドカード", "End card")
                                      : describe(plan->scenes[i]);
    if (i >= 0 && edited(i))
        tip += say("\n分け方、時刻、大きさのどれかを手で変えています。",
                   "\nIts division, time or size was changed by hand.");
    return tip;
}

bool Timeline::edited(int scene) const {
    const auto &look = plan->edit.look(plan->scenes[scene].act);
    const int first = plan->scenes[scene].first;
    return !look.flow.on &&
           (look.groups.contains(first) || look.offsets.contains(first) || look.poses.contains(first));
}

void Timeline::mousePressEvent(QMouseEvent *e) {
    if (!plan || e->button() != Qt::LeftButton)
        return;
    pointer = e->pos();
    framed.to(0);
    setMovable(e->modifiers().testFlag(Qt::ControlModifier));
    anchor = e->pos().x();
    if (const int key = keyAt(e->pos()); key >= 0) {
        grabbed = Handle::Key;
        item = origin = key;
        seek(key + plan->intro);
        return;
    }
    if (movable)
        grabbed = handleAt(e->pos(), item);
    if (grabbed != Handle::None)
        return;
    scrubbing = true;
    scrub(true);
    pick(e->position());
}

void Timeline::mouseMoveEvent(QMouseEvent *e) {
    pointer = e->pos();
    if (scrubbing) {
        pick(e->position());
    } else if (grabbed != Handle::None) {
        if (aim >= 0 || qAbs(e->pos().x() - anchor) >= 3)
            drag(e->pos().x(), e->modifiers().testFlag(Qt::AltModifier));
    } else if (!e->buttons()) {
        movable = e->modifiers().testFlag(Qt::ControlModifier);
        point();
    }
}

void Timeline::leaveEvent(QEvent *) {
    framed.to(0);
    pointed = Handle::None;
    last = std::exchange(over, -1);
    swell.set(0);
    swell.to(1);
}

void Timeline::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const auto kind = std::exchange(grabbed, Handle::None);
    const bool moved = std::exchange(aim, -1) >= 0;
    if (std::exchange(scrubbing, false)) {
        scrub(false);
    } else if (kind != Handle::None && kind != Handle::Key && plan) {
        if (moved)
            commit(kind, item, dragged(e->pos().x()), e->modifiers().testFlag(Qt::AltModifier));
        else
            pick(e->position());
    }
    pointer = e->pos();
    movable = e->modifiers().testFlag(Qt::ControlModifier);
    point();
}

void Timeline::mouseDoubleClickEvent(QMouseEvent *e) {
    if (plan && e->button() == Qt::LeftButton && inNames(e->pos().y()) && !e->modifiers())
        opened();
    else
        mousePressEvent(e);
}

void Timeline::contextMenuEvent(QContextMenuEvent *e) {
    if (plan && grabbed == Handle::None && !scrubbing && !bar->geometry().contains(e->pos()))
        asked(e->globalPos(), timeAt(e->pos().x()), keyAt(e->pos()));
}

// The wheel moves along the piece. With Ctrl it zooms at the pointer.
void Timeline::wheelEvent(QWheelEvent *e) {
    const auto delta = e->angleDelta();
    const int turn = delta.y() ? delta.y() : delta.x();
    if (e->modifiers().testFlag(Qt::ControlModifier))
        zoom(std::pow(1.5, turn / 120.), qBound(left, int(e->position().x()), left + span()));
    else
        bar->setValue(bar->value() - turn * span() / 1200);
    e->accept();
}

void Timeline::resizeEvent(QResizeEvent *) {
    updateBar();
    if (zoomed)
        zoomed();
}

void Timeline::changeEvent(QEvent *e) {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::PaletteChange || e->type() == QEvent::EnabledChange)
        renew();
}

// ---------------------------------------------------------------- Painting

// The rehearsal marks have boxes as in the score. A time that has no room beside them is left out.
void Timeline::paintTimes(QPainter &p) const {
    const auto ink = palette().color(QPalette::WindowText),
               soft = palette().color(QPalette::PlaceholderText);
    const auto normal = p.font();
    auto bold = normal;
    bold.setPixelSize(11);
    bold.setBold(true);
    QList<QRectF> taken;
    p.setFont(bold);
    double room = -1e9;
    for (const auto &mark : music ? music->marks : QList<Music::Mark>()) {
        const int at = x(plan->intro + mark.ms);
        const auto text = p.fontMetrics().elidedText(mark.text, Qt::ElideRight, 64);
        const QRectF box(at, 3, qMax(16, p.fontMetrics().horizontalAdvance(text) + 9), 16);
        if (box.right() < left || at > left + span() || box.left() < room)
            continue;
        room = box.right() + 3;
        taken.append(box.adjusted(-6, 0, 6, 0));
        p.setPen(QPen(soft, 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(box.adjusted(.5, .5, -.5, -.5), 3, 3);
        p.setPen(ink);
        p.drawText(box, Qt::AlignCenter, text);
    }
    p.setFont(normal);
    int step = 3600;
    for (int seconds : {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800})
        if (pixels(seconds * 1000) >= 70) {
            step = seconds;
            break;
        }
    p.setPen(taken.isEmpty() ? ink : soft);
    for (int ms = timeAt(left) / (step * 1000) * step * 1000;
         ms < plan->duration && x(ms) + 40 <= width(); ms += step * 1000) {
        const auto text = timeText(ms, false);
        const QRectF box(x(ms), 2, p.fontMetrics().horizontalAdvance(text), 18);
        if (x(ms) >= left &&
            std::ranges::none_of(taken, [&](const QRectF &other) { return other.intersects(box); }))
            p.drawText(x(ms), 16, text);
    }
}

// All templates have the same lightness and the same chroma, and only the hue comes from the
// background, so none of them looks more important than another. A grey one stays grey.
Timeline::Paint Timeline::paintOf(const Part &part, bool lit) const {
    const auto tint = tintOf(part.mean);
    const double chroma = qMin(1., tint.chroma / .012);
    const bool night = dark();
    const double light = night ? (lit ? .43 : .34) : (lit ? .84 : .91);
    return {colourOf({light, chroma * (lit ? .046 : .032), tint.hue}),
            colourOf({night ? .72 : .56, chroma * .085, tint.hue})};
}

void Timeline::paintName(QPainter &p, int act, const Part &part, bool current) const {
    current = current && parts.size() > 1; // a single one needs no mark
    const auto box = nameBox(act);
    const auto colours = paintOf(part, current);
    QPainterPath shape;
    const double round = qMin(5., box.width() / 2);
    shape.addRoundedRect(box, round, round);
    p.setPen(Qt::NoPen);
    p.fillPath(shape, colours.fill);
    // What is written stays in sight while a long one is scrolled.
    const double from = qMax(box.left(), double(left));
    const QRectF tile(from + 4, box.top() + 4, 23, box.height() - 8);
    if (box.right() - tile.left() > 8 && !part.picture.isNull()) {
        QPainterPath frame;
        frame.addRoundedRect(tile, 3, 3);
        p.save();
        p.setClipPath(shape.intersected(frame), Qt::IntersectClip);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(tile, part.picture);
        p.restore();
        if (tile.right() < box.right()) {
            p.setPen(QPen(colours.edge, 1));
            p.setBrush(Qt::NoBrush);
            p.drawPath(frame);
        }
    }
    const double room = box.right() - tile.right() - 12 - (part.changed ? 9 : 0);
    if (room > 14) {
        auto font = p.font();
        font.setBold(current);
        p.setFont(font);
        const auto text = p.fontMetrics().elidedText(part.name, Qt::ElideRight, int(room));
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(QRectF(tile.right() + 7, box.top(), room + 2, box.height()),
                   Qt::AlignLeft | Qt::AlignVCenter, text);
        if (part.changed) { // the same dot as beside a setting
            p.setPen(Qt::NoPen);
            p.setBrush(palette().color(QPalette::Link));
            p.drawEllipse(
                QPointF(tile.right() + 14 + p.fontMetrics().horizontalAdvance(text), box.center().y()),
                2.5, 2.5);
        }
        font.setBold(false);
        p.setFont(font);
    }
    if (current) {
        p.setPen(QPen(colours.edge, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawPath(shape);
    }
}

// The label is written smaller in a narrow block and left out if it still does
// not fit. The tooltip tells it anyway.
void Timeline::paintBlock(QPainter &p, int index, bool current) const {
    const bool title = index == Change::Title, closing = index == Change::Closing;
    auto box = block(index);
    if (index >= 0 && settled < 1) { // a new cut opens and settles
        const int gap =
            qMin(qRound(7 * std::sin(std::numbers::pi * std::pow(settled, .6))), box.width() / 4);
        const auto &scenes = plan->scenes;
        if (cuts.come.contains(scenes[index].ms))
            box.setLeft(box.left() + gap);
        if (index + 1 < scenes.size() && cuts.come.contains(scenes[index + 1].ms))
            box.setRight(box.right() - gap);
    }
    if (box.right() < left || box.left() > left + span())
        return;
    // A gold block tells where the music is now, wisteria is where there is none.
    const auto &[silent, onGold] = std::tie(Hues::of(dark()).silence, Hues::of(dark()).onGold);
    p.fillRect(box, current            ? palette().color(QPalette::Accent)
                    : title || closing ? silent
                                       : QColor(150, 150, 160, 65));
    const auto ink = current ? onGold : palette().color(QPalette::WindowText);
    // Every screen shows the number of its first measure.
    const int measure = index < 0 ? 0 : plan->scenes[index].measure;
    const auto label = title     ? say("タイトル", "Title")
                       : closing ? say("エンドカード", "End card")
                       : measure ? QString::number(measure)
                                 : QString();
    const auto normal = p.font();
    auto font = normal;
    for (int size = 14; size > 8 && box.width() > 5; --size) {
        font.setPixelSize(size);
        if (QFontMetrics(font).horizontalAdvance(label) > box.width() - 1)
            continue;
        p.setFont(font);
        p.setPen(ink);
        p.drawText(box, Qt::AlignCenter, label);
        p.setFont(normal);
        break;
    }
    if (index >= 0 && box.width() > 8 && edited(index)) { // the same dot as beside a setting
        p.setPen(Qt::NoPen);
        p.setBrush(current ? onGold : palette().color(QPalette::Link));
        p.drawEllipse(QPointF(box.left() + 5, row + 5), 2.3, 2.3);
    }
}

void Timeline::paintKey(QPainter &p, int ms, double size, bool here) const {
    const QPointF at(x(ms + plan->intro) + .5, keys + keyHeight / 2.);
    p.setPen(QPen(here ? palette().color(QPalette::WindowText) : palette().color(QPalette::Window), 1.2));
    p.setBrush(here ? palette().color(QPalette::Accent) : palette().color(QPalette::PlaceholderText));
    p.drawPolygon(QPolygonF(
        {at - QPointF(0, size), at + QPointF(size, 0), at + QPointF(0, size), at - QPointF(size, 0)}));
}

// A thin line joins the keyframes. It is thick where the score moves to the next place.
void Timeline::paintKeys(QPainter &p) const {
    const auto &all = plan->edit.keys;
    if (all.isEmpty())
        return;
    auto thin = palette().color(QPalette::PlaceholderText), thick = thin;
    thin.setAlpha(80);
    thick.setAlpha(170);
    const double y = keys + keyHeight / 2.;
    p.setPen(QPen(thin, 1));
    p.drawLine(QPointF(x(all.firstKey() + plan->intro), y), QPointF(x(all.lastKey() + plan->intro), y));
    p.setPen(QPen(thick, 3, Qt::SolidLine, Qt::RoundCap));
    for (auto it = all.begin(); it != all.end(); ++it) {
        const int ms = it.key() + plan->intro, moves = plan->edit.look(plan->act(ms)).motion;
        const auto next = std::next(it);
        const int end = next == all.end() ? ms + moves : qMin(ms + moves, next.key() + plan->intro);
        if (moves && x(end) >= left && x(ms) <= left + span())
            p.drawLine(QPointF(x(ms), y), QPointF(x(end), y));
    }
    for (auto it = all.begin(); it != all.end(); ++it)
        paintKey(p, it.key(), 5 * (marks.come.contains(it.key()) ? Pace::spring(settled) : 1.),
                 it.key() + plan->intro == pos);
}

void Timeline::paintStill(QPainter &p) const {
    paintTimes(p);
    p.setClipRect(left - 5, 0, span() + 10, height());
    const int act = plan->act(pos);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < parts.size() && i < begins.size(); ++i) {
        const auto box = nameBox(i);
        if (box.right() < left || box.left() > left + span())
            continue;
        // The one that was here gives way from the left.
        const auto old = std::ranges::upper_bound(began, begins[i]) - began.begin() - 1;
        p.save();
        p.setOpacity(there(box.left()));
        p.translate(0, -8 * (1 - there(box.left())));
        const bool runs = fresh < 1 && old >= 0 && old < before.size() && !(before[old] == parts[i]);
        if (runs)
            paintName(p, i, before[old], i == act);
        p.save();
        if (runs)
            p.setClipRect(QRectF(box.left(), box.top(), box.width() * fresh, box.height()),
                          Qt::IntersectClip);
        paintName(p, i, parts[i], i == act);
        p.restore();
        p.restore();
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    const int current = plan->index(pos);
    const auto paint = [&](int i) {
        const double here = there(block(i).left());
        p.setOpacity(here);
        p.translate(0, 12 * (1 - here));
        paintBlock(p, i, i == current);
        p.translate(0, -12 * (1 - here));
        p.setOpacity(1);
    };
    for (int i = plan->intro ? Change::Title : 0; i < plan->scenes.size(); ++i)
        paint(i);
    if (plan->outro)
        paint(Change::Closing);
    p.setRenderHint(QPainter::Antialiasing);
    if (settled < 1) { // a cut that is gone closes from both ends
        const double high = rowHeight * (1 - Pace::calm(settled)), wide = 6 * (1 - settled);
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        for (int ms : cuts.gone)
            p.fillRect(QRectF(x(plan->intro + ms) - wide / 2, row + (rowHeight - high) / 2, wide, high),
                       Qt::black);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        for (int ms : marks.gone)
            paintKey(p, ms, 5 * (1 - Pace::arrive(settled)), false);
    }
    p.setOpacity(there(left + span() * .7));
    paintKeys(p);
    p.setOpacity(1);
    p.setRenderHint(QPainter::Antialiasing, false);
    auto veil = palette().color(QPalette::Window);
    veil.setAlpha(190);
    const auto gold = palette().color(QPalette::Accent);
    for (const auto &[from, to] : {std::pair{0, exported.low}, {exported.high, plan->duration}})
        if (from < to) { // is not exported
            p.fillRect(QRect(QPoint(x(from), names), QPoint(x(to), row + rowHeight)), veil);
            p.fillRect(x(from ? from : to) - 1, names, 2, row + rowHeight - names + 1, gold);
        }
}

// What can be dragged, and where it would go.
void Timeline::paintHandles(QPainter &p) const {
    const auto ink = palette().color(QPalette::WindowText);
    if (movable && aim < 0) {
        auto faint = ink;
        faint.setAlpha(120);
        const auto handle = [&](int ms, bool strong, int top, int height) {
            p.fillRect(x(ms) - (strong ? 2 : 1), top - (strong ? 3 : 0), strong ? 3 : 1,
                       height + (strong ? 6 : 0), strong ? ink : faint);
        };
        if (plan->intro && !plan->scenes.empty())
            handle(plan->intro, pointed == Handle::Intro, row, rowHeight);
        for (int i = 1; i < plan->scenes.size(); ++i)
            if (const int act = plan->scenes[i].act;
                act == plan->scenes[i - 1].act && !plan->edit.look(act).flow.on)
                handle(plan->sceneStart(i), pointed == Handle::Scene && item == i, row, rowHeight);
        for (int act = 1; act < begins.size(); ++act)
            handle(begins[act], pointed == Handle::Act && item == act, names, row + rowHeight - names);
    }
    if (aim < 0)
        return;
    const int at = x(aim);
    if (grabbed != Handle::Key) // the line of the position goes along with a keyframe
        p.fillRect(at - 1, names, 3, row + rowHeight - names, ink);
    auto text = timeText(aim);
    // The measure tells more than the time, and that it sticks there.
    const int ms = aim - plan->intro;
    const auto here = music && ms >= 0 ? music->bars.value(music->barAt(ms)) : Music::Bar{-1, 0, 0};
    const bool sticks = music && ms >= 0 && here.ms == ms;
    if (sticks)
        for (const auto &mark : music->marks)
            if (mark.ms == ms)
                text += "  " + mark.text;
    if ((sticks || grabbed == Handle::Act) && here.number > 0)
        text += say("  %1小節", "  measure %1").arg(here.number);
    const int width = p.fontMetrics().horizontalAdvance(text) + 14;
    const QRect box(qBound(left, at - width / 2, left + span() - width), 0, width, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(sticks ? palette().color(QPalette::Accent) : ink);
    p.setRenderHint(QPainter::Antialiasing);
    p.drawRoundedRect(box, 4, 4);
    p.setPen(sticks ? Hues::of(dark()).onGold : palette().color(QPalette::Window));
    p.drawText(box, Qt::AlignCenter, text);
}

void Timeline::paintEvent(QPaintEvent *) {
    if (!plan || plan->scenes.empty())
        return;
    const double pixel = devicePixelRatio();
    if (picture.isNull() || picture.size() != size() * pixel) {
        picture = QPixmap(size() * pixel);
        picture.setDevicePixelRatio(pixel);
        picture.fill(Qt::transparent);
        QPainter p(&picture);
        p.setFont(font());
        paintStill(p);
    }
    QPainter p(this);
    p.drawPixmap(0, 0, picture);
    p.setClipRect(left - 5, 0, span() + 10, height());
    p.setRenderHint(QPainter::Antialiasing);
    for (const auto &[ms, part] : {std::pair{over, double(swell)}, {last, 1 - double(swell)}})
        if (ms >= 0 && part > 0 && plan->edit.keys.contains(ms))
            paintKey(p, ms, 5 + 2 * part, ms + plan->intro == pos);
    if (framed > 0) {
        auto ink = palette().color(QPalette::WindowText);
        ink.setAlphaF(float(.5 * framed));
        p.setPen(QPen(ink, 1.2));
        ink.setAlphaF(float(.06 * framed));
        p.setBrush(ink);
        const double high = frameTop < row ? nameHeight - 2 : rowHeight;
        p.drawRoundedRect(QRectF(QPointF(frameLeft, frameTop), QPointF(frameRight, frameTop + high))
                              .adjusted(.5, .5, -.5, -.5),
                          4, 4);
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    const QRectF line(x(pos) + lag, names - 2, 2, keys + keyHeight - names + 2);
    const auto ink = palette().color(QPalette::WindowText);
    if (qAbs(double(lag)) > 1) { // what is behind it on its way
        const double length = qBound(-70., lag * .6, 70.);
        auto pale = ink;
        QLinearGradient tail(line.left(), 0, line.left() + length, 0);
        pale.setAlpha(44);
        tail.setColorAt(0, pale);
        pale.setAlpha(0);
        tail.setColorAt(1, pale);
        p.fillRect(QRectF(line.left(), line.top(), length, line.height()).normalized(), tail);
    }
    p.fillRect(line, ink);
    if (fresh < 1) // where a part has been divided
        for (int act = 1; act < begins.size(); ++act) {
            if (began.contains(begins[act]) || began.size() >= begins.size())
                continue;
            auto pale = ink;
            pale.setAlphaF(float(1 - fresh));
            const double middle = (names + row + rowHeight) / 2.,
                         half = (middle - names) * qMin(1., fresh * 1.7);
            p.fillRect(QRectF(x(begins[act]) - 2, middle - half, 2, 2 * half), pale);
        }
    paintHandles(p);
}
