#include "ease.h"
#include <QtWidgets>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {
bool motionless = false;

// Draws a widget paler and away from its place, until it has arrived.
class Arriving : public QGraphicsEffect {
  public:
    Arriving(QWidget *w, QPoint far, int ms) : QGraphicsEffect(w), way(far), part(w, ms) {
        part.step = [this] {
            updateBoundingRect();
            update();
        };
        // The effect must not go away during its own signal.
        connect(
            &part, &QAbstractAnimation::finished, w,
            [w, self = QPointer<QGraphicsEffect>(this)] {
                if (self && w->graphicsEffect() == self)
                    w->setGraphicsEffect(nullptr);
            },
            Qt::QueuedConnection);
        part.to(1);
    }
    QRectF boundingRectFor(const QRectF &box) const override { return box | box.translated(way); }

  protected:
    void draw(QPainter *painter) override {
        QPoint place;
        const auto picture = sourcePixmap(Qt::LogicalCoordinates, &place, NoPad);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        painter->setOpacity(.25 + .75 * part); // never quite empty
        painter->drawPixmap(QPointF(place) + QPointF(way) * (1 - part), picture);
    }

  private:
    const QPoint way;
    Glide part;
};

// What is still to be seen of a widget that is hidden already.
class Leaving : public QWidget {
  public:
    Leaving(QWidget *w, QPoint far, int ms)
        : QWidget(w->parentWidget()), picture(w->grab()), start(w->pos()), way(far),
          part(this, ms, Pace::leave) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(w->geometry());
        part.step = [this] {
            move(start + (QPointF(way) * part).toPoint());
            update();
        };
        connect(&part, &QAbstractAnimation::finished, this, &QObject::deleteLater);
        show();
        part.to(1);
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setOpacity(1 - part);
        painter.drawPixmap(0, 0, picture);
    }

  private:
    const QPixmap picture;
    const QPoint start, way;
    Glide part;
};

class WheelGlide : public QObject {
  public:
    explicit WheelGlide(QScrollArea *area)
        : QObject(area), bar(area->verticalScrollBar()), place(area, 260) {
        place.step = [this] {
            if (bar->value() != last) { // something else has moved it
                place.stop();
                return;
            }
            bar->setValue(qRound(place));
            last = bar->value();
        };
        area->viewport()->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject *, QEvent *event) override {
        if (event->type() != QEvent::Wheel || !animated())
            return false;
        const auto wheel = static_cast<QWheelEvent *>(event);
        const int turn = wheel->angleDelta().y();
        if (!wheel->pixelDelta().isNull() || !turn || turn % 120 || wheel->modifiers())
            return false;
        const bool going = place.runs() && bar->value() == last;
        const double from = going ? place.goal() : bar->value();
        const double goal =
            qBound(double(bar->minimum()),
                   from - turn / 120. * QApplication::wheelScrollLines() * bar->singleStep(),
                   double(bar->maximum()));
        if (qRound(goal) == bar->value() && !going)
            return false; // at the end
        last = bar->value();
        place.set(last);
        place.to(goal);
        event->accept();
        return true;
    }

  private:
    QScrollBar *const bar;
    Glide place;
    int last = -1;
};

class Hovers : public QObject {
  public:
    using QObject::QObject;

  protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        switch (event->type()) {
        case QEvent::Enter:
        case QEvent::Leave:
            if (const auto widget = lit(object))
                glideOf(widget)->to(event->type() == QEvent::Enter);
            return false;
        case QEvent::Hide: // a click can close the window of the button, and nothing is left then
            if (const auto glide = object->isWidgetType() ? glides.value(object) : nullptr)
                glide->set(0);
            return false;
        case QEvent::Paint:
            if (const auto glide = object->isWidgetType() ? glides.value(object) : nullptr;
                glide && *glide > 0) {
                object->event(event);
                paint(static_cast<QWidget *>(object), *glide);
                return true;
            }
            return false;
        default:
            return false;
        }
    }

  private:
    // Those that draw their own answer to the pointer are left alone.
    static QWidget *lit(QObject *object) {
        if (!object->isWidgetType())
            return nullptr;
        const auto widget = static_cast<QWidget *>(object);
        const auto button = qobject_cast<QPushButton *>(widget);
        if ((!button && !qobject_cast<QComboBox *>(widget)) || widget->objectName() == "section")
            return nullptr;
        const auto parent = widget->parentWidget();
        return parent && !parent->styleSheet().isEmpty() ? nullptr : widget;
    }
    Glide *glideOf(QWidget *widget) {
        auto &glide = glides[widget];
        if (!glide) {
            glide = new Glide(widget);
            glide->setParent(widget);
            connect(widget, &QObject::destroyed, this, [this, widget] { glides.remove(widget); });
        }
        return glide;
    }
    // Lies over the button, so that its own style needs no steps in between.
    static void paint(QWidget *widget, double part) {
        if (!widget->isEnabled())
            return;
        const auto name = widget->objectName();
        const bool goal = name == "goal", bare = name == "icon" || name == "quiet";
        const auto colours = widget->palette();
        auto fill = goal ? QColor(Qt::white) : colours.color(QPalette::WindowText);
        fill.setAlphaF(float(part * (goal ? .2 : bare ? .09 : .055)));
        QPainter painter(widget);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawRoundedRect(QRectF(widget->rect()), 6, 6);
        if (goal || bare || widget->hasFocus())
            return;
        auto line = colours.color(QPalette::PlaceholderText);
        line.setAlphaF(float(part));
        painter.setPen(QPen(line, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(widget->rect()).adjusted(.5, .5, -.5, -.5), 5.5, 5.5);
    }
    QHash<QObject *, Glide *> glides;
};
} // namespace

bool animated() {
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on && !motionless;
}

void keepStill(bool on) { motionless = on; }

Glide::Glide(QWidget *w, int ms, Curve curve, double start) : widget(w), now(start), end(start) {
    setDuration(ms);
    QEasingCurve easing;
    easing.setCustomType(curve);
    setEasingCurve(easing);
}

void Glide::to(double goal) {
    if (goal == end && (runs() || now == end))
        return;
    end = goal;
    if (!animated() || !widget->isVisible()) {
        set(goal);
        emit finished();
        return;
    }
    stop();
    setStartValue(now);
    setEndValue(goal);
    start();
}

void Glide::to(double goal, int ms) {
    stop();
    setDuration(ms);
    to(goal);
}

void Glide::set(double value) {
    stop();
    now = end = value;
    if (step)
        step();
    else
        widget->update();
}

void Glide::updateCurrentValue(const QVariant &value) {
    if (state() == Stopped) // only its ends are being set
        return;
    now = currentTime() == duration() ? end : value.toDouble();
    if (step)
        step();
    else
        widget->update();
}

void enter(QWidget *widget, QPoint from, int ms) {
    if (widget->graphicsEffect() && !dynamic_cast<Arriving *>(widget->graphicsEffect()))
        return; // it has a shadow, and two effects at a time are not possible
    widget->setGraphicsEffect(nullptr);
    if (animated() && widget->isVisible())
        widget->setGraphicsEffect(new Arriving(widget, from, ms));
}

void withdraw(QWidget *widget, QPoint to, int ms) {
    if (animated() && widget->isVisible() && widget->parentWidget())
        new Leaving(widget, to, ms);
    widget->hide();
}

Fold::Fold() {
    open.step = [this] {
        updateGeometry();
        place();
    };
    connect(&open, &QAbstractAnimation::finished, this, [this] { setVisible(open.goal() > 0); });
}

void Fold::setOpen(bool on) {
    if (on)
        show();
    open.to(on);
}

bool Fold::hasHeightForWidth() const { return inside->layout() && inside->layout()->hasHeightForWidth(); }

int Fold::tall(int width) const {
    return hasHeightForWidth() ? inside->layout()->totalHeightForWidth(width)
                               : inside->sizeHint().height();
}

bool Fold::event(QEvent *event) {
    if (event->type() == QEvent::LayoutRequest) { // something inside has another size
        updateGeometry();
        place();
    }
    return QWidget::event(event);
}

void Fold::place() {
    const int whole = open.runs() ? tall(width()) : qMax(height(), inside->minimumSizeHint().height());
    inside->setGeometry(0, open.runs() ? height() - whole : 0, width(), whole);
}

void glideWheel(QScrollArea *area) { new WheelGlide(area); }

void glideHovers() {
    static const auto all = [] {
        auto filter = new Hovers(qApp);
        qApp->installEventFilter(filter);
        return filter;
    }();
    Q_UNUSED(all);
}
