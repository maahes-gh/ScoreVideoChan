#include "doors.h"
#include <QtWidgets>
#include <cmath>

namespace {
double part(double now, double from, double to) { return qBound(0., (now - from) / (to - from), 1.); }

QRectF between(const QRectF &a, const QRectF &b, double part) {
    const auto on = [part](double from, double to) { return from + (to - from) * part; };
    return {QPointF(on(a.left(), b.left()), on(a.top(), b.top())),
            QPointF(on(a.right(), b.right()), on(a.bottom(), b.bottom()))};
}

QRect onDesktop(const QWidget *widget) { return {widget->mapToGlobal(QPoint()), widget->size()}; }
QRect inside(const QWidget *window, QRect place) {
    return place.translated(-window->mapToGlobal(QPoint()));
}

// Lies over a window until its movement is over, and lets every click through.
class Overlay : public QWidget {
  public:
    Overlay(QWidget *window, int ms, Glide::Curve curve) : QWidget(window), now(this, ms, curve) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(window->rect());
        connect(&now, &QAbstractAnimation::finished, this, &QObject::deleteLater);
    }
    void begin() {
        show();
        raise();
        now.to(1);
    }

  protected:
    Glide now;
};

// A picture on its way from one place to another
class Flight : public Overlay {
  public:
    Flight(QWidget *window, QRectF a, QRectF b, const QPixmap &p)
        : Overlay(window, 260, Pace::calm), from(a), to(b), picture(p) {}

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawPixmap(between(from, to, now), picture, QRectF(picture.rect()));
    }

  private:
    const QRectF from, to;
    const QPixmap picture;
};

// The rows of a menu or of a list come from the side where it was opened.
class Unrolling : public Overlay {
  public:
    Unrolling(QWidget *popup, int count, bool up)
        : Overlay(popup, each + step * qBound(0, count - 1, most), Pace::even), upwards(up) {
        setAttribute(Qt::WA_OpaquePaintEvent);
        popup->installEventFilter(this);
    }

  protected:
    // Whoever chooses already sees the menu as it is.
    bool eventFilter(QObject *, QEvent *event) override {
        if (event->type() == QEvent::KeyPress || event->type() == QEvent::MouseButtonPress ||
            event->type() == QEvent::Wheel || event->type() == QEvent::Resize) {
            hide();
            deleteLater();
        }
        return false;
    }
    void paintEvent(QPaintEvent *) override {
        if (picture.isNull()) // a list is not laid out before
            take();
        QPainter painter(this);
        painter.drawPixmap(0, 0, picture); // its frame
        painter.fillRect(rect().adjusted(1, 1, -1, -1), QApplication::palette().color(QPalette::Base));
        const double ratio = picture.devicePixelRatio(), ms = now * now.duration();
        for (int i = 0; i < rows.size(); ++i) {
            const int late = qMin(upwards ? int(rows.size()) - 1 - i : i, most) * step;
            const double here = Pace::arrive(part(ms, late, late + each));
            const QRectF row = rows[i];
            painter.setOpacity(here);
            painter.drawPixmap(row.translated(0, (upwards ? 9 : -9) * (1 - here)), picture,
                               QRectF(row.topLeft() * ratio, row.size() * ratio));
        }
    }

  private:
    static constexpr int each = 190, step = 16, most = 9; // ms, and rows that wait

    // All but this widget, which is being painted
    void take() {
        const auto popup = parentWidget();
        picture = QPixmap(popup->size() * devicePixelRatio());
        picture.setDevicePixelRatio(devicePixelRatio());
        picture.fill(Qt::transparent);
        popup->render(&picture, {}, {}, QWidget::DrawWindowBackground);
        for (const auto child : popup->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
            if (child != this && child->isVisible())
                child->render(&picture, child->pos());
        if (const auto menu = qobject_cast<QMenu *>(popup)) {
            for (const auto action : menu->actions())
                if (const auto place = menu->actionGeometry(action); !place.isEmpty())
                    rows.append(place);
        } else if (const auto view = popup->findChild<QAbstractItemView *>()) {
            const auto inside = view->viewport();
            for (auto index = view->indexAt({4, 1}); index.isValid();
                 index = index.siblingAtRow(index.row() + 1)) {
                const auto place = view->visualRect(index);
                if (place.top() >= inside->height())
                    break;
                rows.append((place & inside->rect()).translated(inside->mapTo(popup, QPoint())));
            }
        }
    }

    QList<QRect> rows;
    const bool upwards;
    QPixmap picture;
};

// The look from before, with a hole that grows until nothing of it is left.
class Curtain : public Overlay {
  public:
    explicit Curtain(QWidget *window) : Overlay(window, 560, Pace::calm), before(window->grab()) {}
    void open(QPoint place) { // on the desktop, the same one for all windows
        from = parentWidget()->mapFromGlobal(place);
        after = parentWidget()->grab();
        setAttribute(Qt::WA_OpaquePaintEvent);
        begin();
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        const double reach =
            std::hypot(qMax(from.x(), width() - from.x()), qMax(from.y(), height() - from.y()));
        QPainterPath hole;
        hole.addEllipse(QPointF(from), reach * now, reach * now);
        painter.drawPixmap(0, 0, before);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipPath(hole);
        painter.drawPixmap(0, 0, after);
        painter.setClipping(false);
        auto rim = palette().color(QPalette::Accent);
        rim.setAlphaF(float(.7 * (1 - now)));
        painter.setPen(QPen(rim, 2));
        painter.drawPath(hole);
    }

  private:
    const QPixmap before;
    QPixmap after;
    QPoint from;
};

class Shivering : public QGraphicsEffect {
  public:
    explicit Shivering(QWidget *w) : QGraphicsEffect(w), now(w, 460, Pace::even) {
        now.step = [this] {
            updateBoundingRect();
            update();
        };
        connect(
            &now, &QAbstractAnimation::finished, w,
            [w, self = QPointer<QGraphicsEffect>(this)] {
                if (self && w->graphicsEffect() == self)
                    w->setGraphicsEffect(nullptr);
            },
            Qt::QueuedConnection);
        now.to(1);
    }
    QRectF boundingRectFor(const QRectF &box) const override { return box.adjusted(-8, 0, 8, 0); }

  protected:
    void draw(QPainter *painter) override {
        QPoint place;
        const auto picture = sourcePixmap(Qt::LogicalCoordinates, &place, NoPad);
        painter->drawPixmap(QPointF(place) + QPointF(7 * Pace::swing(now), 0), picture);
    }

  private:
    Glide now;
};

class Doors : public QObject {
  public:
    using QObject::QObject;
    static Doors *all() {
        static const auto doors = [] {
            auto one = new Doors(qApp);
            qApp->installEventFilter(one);
            // Those of Qt would run at the same time.
            for (auto effect : {Qt::UI_AnimateMenu, Qt::UI_FadeMenu, Qt::UI_AnimateCombo})
                QApplication::setEffectEnabled(effect, false);
            return one;
        }();
        return doors;
    }
    QRect pressed;             // what was pressed last, on the desktop, or null
    QPointer<QWidget> presser; // the button for it
    double openness(const QWidget *box) const {
        const auto turn = arrows.value(box);
        return turn ? double(*turn) : 0;
    }

  protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        if (!object->isWidgetType())
            return false;
        const auto widget = static_cast<QWidget *>(object);
        switch (event->type()) {
        case QEvent::Polish: // buttons can also be pressed by a key
            if (const auto button = qobject_cast<QAbstractButton *>(widget))
                connect(button, &QAbstractButton::pressed, this, [this, button] { press(button); });
            return false;
        case QEvent::MouseButtonPress:
            if (inPopup(widget))
                return false;
            if (qobject_cast<QComboBox *>(widget)) {
                press(widget);
                return false;
            }
            presser = nullptr;
            pressed = {static_cast<QMouseEvent *>(event)->globalPosition().toPoint(), QSize(1, 1)};
            return false;
        case QEvent::KeyPress:
        case QEvent::Drop:
            if (!inPopup(widget)) {
                presser = nullptr;
                pressed = {};
            }
            return false;
        case QEvent::Show:
            if (event->spontaneous())
                return false;
            if (const auto dialog = qobject_cast<QDialog *>(widget))
                open(dialog);
            else if (inPopup(widget) && widget->isWindow())
                unroll(widget);
            return false;
        case QEvent::Hide:
            if (event->spontaneous())
                return false;
            if (const auto box = openers.take(widget))
                turn(box, 0);
            return false;
        default:
            return false;
        }
    }

  private:
    static bool inPopup(const QWidget *widget) { return widget->window()->windowType() == Qt::Popup; }

    void press(QWidget *button) {
        if (inPopup(button)) // what comes next belongs to the button of the list
            return;
        presser = button;
        pressed = onDesktop(button);
    }

    // It is invisible until its parts are where they belong, which is after this event. Then
    // they come in one after the other. The window itself stays where it is.
    void open(QDialog *dialog) {
        if (!animated() || dialog->testAttribute(Qt::WA_DontShowOnScreen)) // Windows shows its own
            return;
        dialog->setWindowOpacity(0);
        QTimer::singleShot(0, dialog, [dialog] {
            if (!dialog->isVisible()) { // gone already
                dialog->setWindowOpacity(1);
                return;
            }
            auto clear = new Glide(dialog, 100, Pace::even);
            clear->setParent(dialog);
            clear->step = [=] { dialog->setWindowOpacity(*clear); };
            connect(clear, &QAbstractAnimation::finished, clear, &QObject::deleteLater);
            enterParts(dialog, {0, 12}, 18);
            clear->to(1);
        });
    }

    void unroll(QWidget *popup) {
        const bool list = popup->inherits("QComboBoxPrivateContainer");
        const auto menu = qobject_cast<QMenu *>(popup);
        if (const auto box = list ? popup->parentWidget() : presser.data()) {
            openers[popup] = box;
            turn(box, 1);
        }
        if (!animated() || (!list && !menu))
            return;
        const auto combo = list ? qobject_cast<QComboBox *>(popup->parentWidget()) : nullptr;
        const int rows = menu    ? int(menu->actions().size())
                         : combo ? qMin(combo->count(), combo->maxVisibleItems())
                                 : 0;
        if (rows)
            (new Unrolling(popup, rows,
                           !pressed.isNull() && popup->geometry().center().y() < pressed.top()))
                ->begin();
    }

    void turn(QWidget *box, double goal) {
        auto &arrow = arrows[box];
        if (!arrow) {
            arrow = std::make_shared<Glide>(box, 200);
            connect(box, &QObject::destroyed, this, [this, box] {
                arrows.remove(box);
                openers.removeIf([box](const auto &each) { return each.value() == box; });
            });
        }
        arrow->to(goal);
    }

    QHash<const QWidget *, std::shared_ptr<Glide>> arrows;
    QHash<QWidget *, QWidget *> openers; // the box or button of each list that is open
};
} // namespace

void watchDoors() { Doors::all(); }

double openness(const QWidget *box) { return Doors::all()->openness(box); }

void enterParts(QWidget *window, QPoint from, int between, int wait) {
    if (!animated())
        return;
    QList<QWidget *> parts;
    for (const auto child : window->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
        if (child->isVisible() && !child->isWindow() && !dynamic_cast<Overlay *>(child))
            parts.append(child);
    std::ranges::stable_sort(parts, {}, [](const QWidget *each) { return each->y(); });
    int row = -1, bottom = INT_MIN;
    for (const auto each : parts) {
        const int middle = each->geometry().center().y();
        if (middle >= bottom) { // what stands side by side comes together
            ++row;
            bottom = each->geometry().bottom();
        }
        if (!each->property("lively").toBool())
            enter(each, from, 280, wait + qMin(row, 9) * between);
    }
}

void spread(const std::function<void()> &change) {
    QList<Curtain *> curtains;
    if (animated())
        for (const auto window : QApplication::topLevelWidgets())
            if (window->isVisible() && !window->isMinimized() && window->windowType() != Qt::Popup &&
                window->windowType() != Qt::ToolTip)
                curtains.append(new Curtain(window));
    change();
    const auto place = Doors::all()->pressed;
    for (const auto curtain : curtains)
        curtain->open(place.isNull() ? onDesktop(curtain->parentWidget()).center() : place.center());
}

void fly(QWidget *window, const QPixmap &picture, QRect from, QRect to) {
    if (animated() && window->isVisible())
        (new Flight(window, inside(window, from), inside(window, to), picture))->begin();
}

void shiver(QWidget *widget) {
    if (animated() && widget->isVisible() && !widget->graphicsEffect())
        widget->setGraphicsEffect(new Shivering(widget));
}
