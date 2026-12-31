#include "fullscreen.h"

// White on black in both themes, because nothing else is on the screen.
static void setWhite(QPushButton *button, const QString &shape, const QString &tip) {
    button->setIcon(lineIcon(shape, Qt::white, Qt::gray));
    button->setToolTip(tip);
    button->setAccessibleName(tip);
}

FullScreen::FullScreen(QWidget *parent) : QWidget(parent, Qt::Window) {
    setWindowTitle("ScoreVideoChan");
    setMouseTracking(true);
    canvas->setParent(this);
    canvas->setAttribute(Qt::WA_TransparentForMouseEvents);
    bar->setObjectName("bar");
    bar->setAttribute(Qt::WA_StyledBackground);
    bar->setAttribute(Qt::WA_NoMousePropagation); // a click beside a button does nothing
    bar->setStyleSheet(
        "QWidget#bar { background: rgba(18,18,24,215); border-radius: 12px; }"
        "QPushButton { background: transparent; border: 1px solid transparent; color: white;"
        " border-radius: 6px; min-width: 0; padding: 6px; }"
        "QPushButton:hover { background: rgba(255,255,255,40); }"
        "QPushButton:focus { border-color: white; }"
        "QLabel { color: white; }"
        "QSlider::groove:horizontal { background: rgba(255,255,255,70); }"
        "QSlider::sub-page:horizontal { background: white; }"
        "QSlider::handle:horizontal { background: white; border-color: white; }");
    auto row = new QHBoxLayout(bar);
    row->setContentsMargins(12, 8, 12, 8);
    row->setSpacing(12);
    play->setIconSize(QSize(22, 22));
    play->setFixedSize(38, 38);
    row->addWidget(play);
    slider->setAccessibleName(say("再生位置", "Position"));
    row->addWidget(slider, 1);
    row->addWidget(stamp);
    auto out = iconButton("shrink", {});
    setWhite(out, "shrink", say("全画面を終える (Esc)", "Leave full screen (Esc)"));
    row->addWidget(out);
    connect(play, &QPushButton::clicked, this, [this] { toggle(); });
    connect(out, &QPushButton::clicked, this, [this] { leave(); });
    connect(slider, &QSlider::valueChanged, this, [this](int ms) {
        wake();
        seek(ms);
    });
    timer.setSingleShot(true);
    timer.setInterval(2500);
    connect(&timer, &QTimer::timeout, this, [this] { rest(); });
    setPlaying(false);
}

void FullScreen::setPlaying(bool on) {
    playing = on;
    play->setPlaying(on);
    wake();
}

void FullScreen::setPos(int ms, int duration) {
    const QSignalBlocker quiet(slider);
    slider->setRange(0, qMax(0, duration - 1));
    slider->setPageStep(qMax(1, duration / 20));
    slider->setValue(ms);
    stamp->setText(timeText(ms, false) + " / " + timeText(duration, false));
}

void FullScreen::wake() {
    if (bar->isHidden()) {
        bar->show();
        enter(bar, {0, 20});
    }
    unsetCursor();
    timer.start();
}

// While the music stands still, the controls stay in sight.
void FullScreen::rest() {
    if (!playing || slider->isSliderDown() || bar->underMouse())
        return;
    withdraw(bar, {0, 20});
    setCursor(Qt::BlankCursor);
}

// Where the picture is on the desktop
static QRect placeOf(const Canvas *canvas) {
    const auto place = canvas->target();
    return {canvas->mapToGlobal(place.topLeft()), place.size()};
}

void FullScreen::open(const Canvas *from) {
    canvas->show(from->image());
    if (animated()) {
        small = placeOf(from);
        window = from->window()->grab();
        place = from->window()->geometry();
        canvas->hide();
        grown.set(0);
        connect(&grown, &QAbstractAnimation::finished, this, [this] {
            window = {};
            canvas->setVisible(true);
            bar->raise();
        });
    }
    setScreen(from->screen());
    showFullScreen();
    setFocus();
}

void FullScreen::leaveTo(const Canvas *to) {
    fly(to->window(), QPixmap::fromImage(canvas->image()), placeOf(canvas), placeOf(to));
    deleteLater();
    to->window()->activateWindow();
}

void FullScreen::showEvent(QShowEvent *) { grown.to(1); }

void FullScreen::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);
    if (window.isNull())
        return;
    painter.setOpacity(1 - grown);
    painter.drawPixmap(mapFromGlobal(place.topLeft()), window);
    painter.setOpacity(1);
    const auto from = QRectF(small.translated(-mapToGlobal(QPoint()))), to = QRectF(canvas->target());
    const auto on = [this](double a, double b) { return a + (b - a) * grown; };
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(QPointF(on(from.left(), to.left()), on(from.top(), to.top())),
                             QPointF(on(from.right(), to.right()), on(from.bottom(), to.bottom()))),
                      canvas->image());
}

void FullScreen::resizeEvent(QResizeEvent *) {
    canvas->setGeometry(rect());
    const int wide = qMin(width() - 48, 860), high = bar->sizeHint().height();
    bar->setGeometry((width() - wide) / 2, height() - high - 32, wide, high);
    bar->raise();
}

void FullScreen::mouseMoveEvent(QMouseEvent *) { wake(); }

void FullScreen::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton)
        toggle();
}

void FullScreen::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    toggle(); // takes back what the first click did
    leave();
}

void FullScreen::closeEvent(QCloseEvent *e) {
    e->ignore(); // the editor takes it away
    leave();
}
