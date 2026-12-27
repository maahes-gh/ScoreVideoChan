#include "widgets.h"

QString timeText(int ms, bool precise) {
    const QChar zero('0');
    const auto text = QString("%1:%2").arg(ms / 60000, 2, 10, zero).arg(ms / 1000 % 60, 2, 10, zero);
    return precise ? text + QString(".%1").arg(ms % 1000, 3, 10, zero) : text;
}

QString describe(const Scene &scene) {
    const auto count =
        scene.count == 1 ? say("1段", "1 system") : say("%1段", "%1 systems").arg(scene.count);
    return scene.measure ? say("%1小節から、%2", "from bar %1, %2").arg(scene.measure).arg(count) : count;
}

QIcon lineIcon(const QString &name, const QColor &normal, const QColor &disabled) {
    // Drawn on a 24 x 24 grid. C is replaced by the colour.
    static const QHash<QString, QByteArray> shapes{
        {"play", "<path d='M8 5.2v13.6L19 12z' fill='C' stroke='C' stroke-width='1.6'/>"},
        {"pause", "<path d='M8.5 5.5v13M15.5 5.5v13' stroke='C' stroke-width='3.6'/>"},
        {"back", "<path d='M18 6v12l-8.5-6z' fill='C' stroke='C' stroke-width='1.6'/>"
                 "<path d='M6 6v12' stroke='C' stroke-width='2.2'/>"},
        {"next", "<path d='M6 6v12l8.5-6z' fill='C' stroke='C' stroke-width='1.6'/>"
                 "<path d='M18 6v12' stroke='C' stroke-width='2.2'/>"},
        {"minus", "<path d='M5.5 12h13' stroke='C' stroke-width='2.2'/>"},
        {"plus", "<path d='M5.5 12h13M12 5.5v13' stroke='C' stroke-width='2.2'/>"},
        {"undo", "<path d='M8.5 5 4 9.5 8.5 14M4.5 9.5H14a5 5 0 0 1 0 10H9' fill='none' stroke='C' "
                 "stroke-width='2'/>"},
        {"redo", "<path d='M15.5 5 20 9.5 15.5 14M19.5 9.5H10a5 5 0 0 0 0 10h5' fill='none' stroke='C' "
                 "stroke-width='2'/>"},
        {"sound", "<path d='M4 9.5v5h3.5L12 18.5v-13L7.5 9.5z' fill='C' stroke='C' stroke-width='1.4'/>"
                  "<path d='M15.5 9a4.5 4.5 0 0 1 0 6M18 6.5a8 8 0 0 1 0 11' fill='none' stroke='C' "
                  "stroke-width='1.8'/>"},
        {"muted", "<path d='M4 9.5v5h3.5L12 18.5v-13L7.5 9.5z' fill='C' stroke='C' stroke-width='1.4'/>"
                  "<path d='m16 9.5 5 5M21 9.5l-5 5' stroke='C' stroke-width='1.8'/>"}};
    QIcon icon;
    for (auto mode : {QIcon::Normal, QIcon::Disabled}) {
        const auto color = (mode == QIcon::Normal ? normal : disabled).name().toLatin1();
        auto svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' stroke-linecap='round' "
                   "stroke-linejoin='round'>" +
                   shapes.value(name) + "</svg>";
        QSvgRenderer renderer(svg.replace("'C'", "'" + color + "'"));
        QPixmap pixmap(96, 96);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        icon.addPixmap(pixmap, mode);
    }
    return icon;
}

// "*.png", "*.jpg", ...
static QStringList patterns(const QStringList &types) {
    QStringList result;
    for (const auto &type : types)
        result.append("*." + type);
    return result;
}

QString typeFilter(const QString &name, const QStringList &types) {
    return QString("%1 (%2)").arg(name, patterns(types).join(' '));
}

QString audioFilter() {
    return typeFilter(say("音声", "Audio"), audioTypes) +
           say(";;すべてのファイル (*)", ";;All files (*)");
}

QString imageFilter() { return typeFilter(say("画像", "Images"), imageTypes); }

QSpinBox *spinBox(int low, int high, int step, const QString &unit) {
    auto box = new QSpinBox;
    box->setButtonSymbols(QAbstractSpinBox::PlusMinus);
    box->setRange(low, high);
    box->setSingleStep(step);
    box->setSuffix(unit);
    return box;
}

// Qt's own default button changes with the focus, so another button would turn
// gold as soon as it is pressed. The name stays with one button.
void setPrimary(QPushButton *button) {
    button->setObjectName("primary");
    button->style()->polish(button); // a button of a message box already has its style
    button->setDefault(true);
}

void showBox(QMessageBox &box, QPushButton *primary) {
    setPrimary(primary);
    box.setDefaultButton(primary);
    box.exec();
}

void showWarning(QWidget *parent, const QString &title, const QString &text) {
    QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::NoButton, parent);
    showBox(box, box.addButton("OK", QMessageBox::AcceptRole));
}

bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &yes) {
    QMessageBox box(QMessageBox::Question, title, question, QMessageBox::NoButton, parent);
    auto accept = box.addButton(yes, QMessageBox::AcceptRole);
    showBox(box, box.addButton(say("キャンセル", "Cancel"), QMessageBox::RejectRole));
    return box.clickedButton() == accept;
}

Timeline::Timeline(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    setFixedHeight(86);
    setCursor(Qt::PointingHandCursor);
    bar->setCursor(Qt::ArrowCursor);
    bar->setFocusPolicy(Qt::NoFocus);
    bar->hide();
    connect(bar, &QScrollBar::valueChanged, this, [this] { update(); });
}

int Timeline::timeAt(double at) const {
    return qBound(0, qRound((at - left + bar->value()) * plan->duration / (scale * span())),
                  plan->duration - 1);
}

void Timeline::updateBar() {
    if (!plan || plan->duration <= 0)
        return;
    scale = qBound(1., scale, maxScale());
    bar->setGeometry(left, height() - 13, span(), 11);
    bar->setRange(0, qRound(scale * span()) - span());
    bar->setPageStep(span());
    bar->setSingleStep(qMax(1, span() / 12));
    bar->setVisible(scale > 1);
    update();
}

void Timeline::fit() {
    scale = 1;
    updateBar();
    if (zoomed)
        zoomed();
}

void Timeline::zoom(double factor, int at) {
    if (!plan)
        return;
    if (at < 0) // the position if it can be seen, otherwise the middle
        at = x(pos) >= left && x(pos) <= left + span() ? x(pos) : left + span() / 2;
    const double ms = (at - left + bar->value()) * plan->duration / (scale * span());
    scale *= factor;
    updateBar();
    bar->setValue(qRound(pixels(ms)) - (at - left));
    if (zoomed)
        zoomed();
}

void Timeline::setPos(int ms) {
    auto seen = [&](int at) { return at >= left && at <= left + span(); };
    const bool before = plan && seen(x(pos)), jump = qAbs(ms - pos) > 500;
    pos = ms;
    updateBar();
    if (!plan || scale <= 1 || grabbed != Handle::None || seen(x(pos)))
        return;
    if (scrubbing) // only as far as the pointer went beyond the edge
        bar->setValue(bar->value() + x(pos) - (x(pos) < left ? left : left + span()));
    else if (before || jump) // stays put when another part is being looked at
        bar->setValue(bar->value() + x(pos) - left - span() / 10);
}

Timeline::Handle Timeline::handleAt(QPoint point, int &scene) const {
    if (!plan || !inRow(point.y()))
        return Handle::None;
    // Leave the middle of narrow blocks free for selecting them.
    auto near = [&](int from, int at, int to) {
        const int narrow = qMin(x(at) - x(from), x(to) - x(at));
        return qAbs(x(at) - point.x()) <= qBound(1, narrow / 4, 6);
    };
    if (plan->scenes.empty())
        return Handle::None;
    if (plan->intro && near(0, plan->intro, plan->sceneEnd(0)))
        return Handle::Intro;
    for (int i = 1; i < plan->scenes.size(); ++i)
        if (near(plan->sceneStart(i - 1), plan->sceneStart(i), plan->sceneEnd(i))) {
            scene = i;
            return Handle::Scene;
        }
    return Handle::None;
}

void Timeline::pick(QPointF point) {
    int ms = timeAt(point.x());
    if (point.y() >= row + rowHeight)
        for (auto it = plan->edit.keys.begin(); it != plan->edit.keys.end(); ++it)
            if (qAbs(x(it.key() + plan->intro) - point.x()) < 7)
                ms = it.key() + plan->intro;
    seek(ms);
}

void Timeline::mousePressEvent(QMouseEvent *e) {
    if (!plan || e->button() != Qt::LeftButton)
        return;
    grabbed = handleAt(e->pos(), item);
    anchor = e->pos().x();
    if (grabbed != Handle::None)
        return;
    scrubbing = true;
    scrub(true);
    pick(e->position());
}

void Timeline::mouseMoveEvent(QMouseEvent *e) {
    if (scrubbing) {
        pick(e->position());
    } else if (grabbed != Handle::None) {
        ghost = qBound(left, e->pos().x(), width() - right);
        update();
    } else if (!e->buttons()) {
        int unused = 0;
        setCursor(handleAt(e->pos(), unused) == Handle::None ? Qt::PointingHandCursor
                                                             : Qt::SizeHorCursor);
        QString tip;
        if (plan && inRow(e->pos().y())) {
            const int i = plan->index(timeAt(e->pos().x()));
            tip = i < 0 ? say("タイトル", "Title") : describe(plan->scenes[i]);
        }
        setToolTip(tip);
    }
}

void Timeline::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const auto kind = std::exchange(grabbed, Handle::None);
    ghost = -1;
    update();
    if (std::exchange(scrubbing, false)) {
        scrub(false);
    } else if (kind != Handle::None && plan) {
        const int moved = e->pos().x() - anchor;
        if (qAbs(moved) < 3)
            pick(e->position());
        else
            commit(kind, item, qRound(moved / pixels(1)), e->modifiers().testFlag(Qt::AltModifier));
    }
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

void Timeline::paintTimes(QPainter &p) const {
    int step = 3600;
    for (int seconds : {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800})
        if (pixels(seconds * 1000) >= 70) {
            step = seconds;
            break;
        }
    p.setPen(palette().color(QPalette::WindowText));
    for (int ms = timeAt(left) / (step * 1000) * step * 1000;
         ms < plan->duration && x(ms) + 40 <= width(); ms += step * 1000)
        if (x(ms) >= left)
            p.drawText(x(ms), 16, timeText(ms, false));
}

// The label is written smaller in a narrow block and left out if it still does
// not fit. The tooltip tells it anyway.
void Timeline::paintBlock(QPainter &p, int from, int to, const QColor &fill, const QColor &ink,
                          const QString &label) const {
    const QRect box(from, row, qMax(1, to - from - 1), rowHeight);
    if (box.right() < left || box.left() > left + span())
        return;
    p.fillRect(box, fill);
    auto font = p.font();
    const auto normal = font;
    for (int size = 14; size > 8; --size) {
        font.setPixelSize(size);
        if (QFontMetrics(font).horizontalAdvance(label) > box.width() - 1)
            continue;
        p.setFont(font);
        p.setPen(ink);
        p.drawText(box, Qt::AlignCenter, label);
        p.setFont(normal);
        return;
    }
}

void Timeline::paintEvent(QPaintEvent *) {
    if (!plan)
        return;
    QPainter p(this);
    const auto text = palette().color(QPalette::WindowText), gold = palette().color(QPalette::Highlight);
    paintTimes(p);
    p.setClipRect(left - 5, 0, span() + 10, height());
    const int current = plan->index(pos);
    auto block = [&](int i, int from, int to, const QColor &fill, const QString &label) {
        paintBlock(p, x(from), x(to), i == current ? gold : fill,
                   i == current ? palette().color(QPalette::HighlightedText) : text, label);
    };
    if (plan->intro)
        block(-1, 0, plan->intro, QColor(100, 125, 180, 130), say("タイトル", "Title"));
    // Every screen shows the number of its first measure.
    for (int i = 0; i < plan->scenes.size(); ++i) {
        const int measure = plan->scenes[i].measure;
        block(i, plan->sceneStart(i), plan->sceneEnd(i), QColor(150, 150, 160, 65),
              measure ? QString::number(measure) : QString());
    }
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(gold);
    for (auto it = plan->edit.keys.begin(); it != plan->edit.keys.end(); ++it) {
        const int at = x(it.key() + plan->intro), top = row + rowHeight + 3;
        p.drawPolygon(QPolygon({{at, top}, {at + 5, top + 8}, {at - 5, top + 8}}));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(x(pos), row - 4, 2, rowHeight + 8, text);
    if (ghost >= 0)
        p.fillRect(ghost, row - 4, 2, rowHeight + 8, gold);
}

void Canvas::show(const QImage &image) {
    frame = image;
    unsetCursor();
    update();
}

int Canvas::pixelWidth() const { return qBound(640, qRound(area().width() * devicePixelRatioF()), 1920); }

void Canvas::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    const auto s = area();
    const QRect target(QPoint((width() - s.width()) / 2, (height() - s.height()) / 2), s);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (frame.isNull())
        painter.drawText(
            target, Qt::AlignCenter,
            say("楽譜をここにドロップするか、クリックして選ぶ\n\n.msczchan     .mscz     .mscx     "
                ".svchan",
                "Drop a score here or click to choose one\n\n.msczchan     .mscz     .mscx     .svchan"));
    else
        painter.drawImage(target, frame);
}

void Canvas::resizeEvent(QResizeEvent *) { resized(); }

void Canvas::mousePressEvent(QMouseEvent *e) {
    pressed = e->button() == Qt::LeftButton;
    moving = false;
    origin = e->pos();
}

void Canvas::mouseMoveEvent(QMouseEvent *e) {
    const auto delta = e->pos() - origin;
    if (!pressed || frame.isNull() ||
        (!moving && delta.manhattanLength() < QApplication::startDragDistance()))
        return;
    if (!std::exchange(moving, true))
        moveBegin();
    move(delta.x() * 100 / area().width(), delta.y() * 100 / area().height());
}

void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    if (std::exchange(pressed, false) && frame.isNull() && clicked && rect().contains(e->pos()))
        clicked();
}

VolumeSlider::VolumeSlider() : QSlider(Qt::Horizontal) {
    setRange(0, 100);
    setPageStep(10);
    setFixedWidth(84);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
}

void VolumeSlider::mousePressEvent(QMouseEvent *e) {
    constexpr int handle = 12; // as in the style sheet
    if (e->button() == Qt::LeftButton)
        setValue(QStyle::sliderValueFromPosition(
            minimum(), maximum(), qRound(e->position().x()) - handle / 2, width() - handle));
    QSlider::mousePressEvent(e); // the handle is below the pointer now and can be dragged
}

// Draws a box with an arrow that has the colour of the text.
template <class Box, class Init> static void paintBox(Box *box, Init init) {
    QStylePainter painter(box);
    QStyleOptionComboBox option;
    init(&option);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    painter.drawControl(QStyle::CE_ComboBoxLabel, option);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(box->width() - 16, box->height() / 2);
    const auto role = box->isEnabled() ? QPalette::WindowText : QPalette::PlaceholderText;
    painter.setPen(QPen(box->palette().color(role), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(QPolygonF({{-4, -2}, {0, 2}, {4, -2}}));
}

void ComboBox::paintEvent(QPaintEvent *) {
    paintBox(this, [this](QStyleOptionComboBox *option) { initStyleOption(option); });
}

void FontBox::paintEvent(QPaintEvent *) {
    paintBox(this, [this](QStyleOptionComboBox *option) { initStyleOption(option); });
}
