#include "ease.h"
#include "hues.h"
#include "thumbnail.h"
#include <QtWidgets>
#include <numbers>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {
bool motionless = false;

// Where the rows of a page begin. What stands side by side is one row.
QList<int> rowsOf(const QWidget *page) {
    QList<std::pair<int, int>> spans;
    for (const auto child : page->findChildren<QWidget *>())
        if (child->isVisible() && !child->findChild<QWidget *>()) {
            const int top = child->mapTo(page, QPoint()).y();
            spans.append({top, top + child->height()});
        }
    std::ranges::sort(spans);
    QList<int> rows{0};
    int bottom = 0;
    for (const auto &[top, end] : spans) {
        if (top >= bottom && top > rows.last())
            rows.append(top);
        bottom = qMax(bottom, end);
    }
    return rows;
}

// Draws a widget paler and away from its place, until it has arrived.
class Arriving : public QGraphicsEffect {
  public:
    Arriving(QWidget *w, QPoint offset, int ms, bool inRows, int wait)
        : QGraphicsEffect(w), page(inRows ? w : nullptr), way(offset), pale(wait < 0 ? .25 : 0),
          begins(qMax(0, wait) / double(ms + qMax(0, wait))), part(w, ms + qMax(0, wait), Pace::even) {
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
        const double ratio = picture.devicePixelRatio();
        const QSizeF size = picture.deviceIndependentSize();
        if (rows.isEmpty()) // now it is laid out
            rows = page ? rowsOf(page) : QList<int>{0};
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        for (int i = 0; i < rows.size(); ++i) {
            const double top = i ? rows[i] - place.y() : 0;
            const double bottom = i + 1 < rows.size() ? rows[i + 1] - place.y() : size.height();
            const QRectF band = QRectF(0, top, size.width(), bottom - top) & QRectF({}, size);
            if (band.isEmpty())
                continue;
            const double late = page ? .05 * qMin(i, 8) : 0;
            const double now = (part - begins) / (1 - begins);
            const double here = Pace::arrive(qBound(0., (now - late) / (page ? .6 : 1.), 1.));
            painter->setOpacity(pale + (1 - pale) * here);
            painter->drawPixmap(band.translated(QPointF(place) + QPointF(way) * (1 - here)), picture,
                                QRectF(band.topLeft() * ratio, band.size() * ratio));
        }
    }

  private:
    QWidget *const page; // whose rows come by themselves
    const QPoint way;
    const double pale;   // how much of a page is there at once
    const double begins; // the part of the time before it moves
    QList<int> rows;
    Glide part;
};

// What is still to be seen of a widget that is hidden already.
class Leaving : public QWidget {
  public:
    Leaving(QWidget *w, QPoint offset, int ms)
        : QWidget(w->parentWidget()), picture(w->grab()), start(w->pos()), way(offset),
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

// Ten sparks and a ring that fly from a place and are gone.
class Sparks : public QWidget {
  public:
    Sparks(QWidget *window, QPoint centre) : QWidget(window) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(QRect(centre - QPoint(reach, reach), QSize(2 * reach, 2 * reach)));
        connect(&part, &QAbstractAnimation::finished, this, &QObject::deleteLater);
        show();
        raise();
        part.to(1);
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(reach, reach);
        const auto gold = palette().color(QPalette::Accent);
        const double wide = Pace::arrive(qMin(1., part / .7)), rest = 1 - wide;
        auto ring = gold;
        ring.setAlphaF(float(.8 * rest));
        painter.setPen(QPen(ring, 5 * rest + .2));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(), 10 + 30 * wide, 10 + 30 * wide);
        // Colours of one strength: mostly gold, with the two hues that go with it
        const auto main = tintOf(gold);
        static constexpr std::array hues{Hues::lead, Hues::sky, Hues::lead, Hues::wisteria, Hues::lead};
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < 10; ++i) {
            const double late = i % 2 * .08, now = qBound(0., (part - late) / (1 - .08), 1.);
            const double angle = (i * 36 - 90) * std::numbers::pi / 180;
            const double away = 14 + (i % 2 ? 34 : 46) * Pace::arrive(now);
            const double size = (i % 2 ? 2.4 : 3.4) * std::sin(std::numbers::pi * std::sqrt(now));
            painter.setBrush(
                colourOf({main.light, qMax(.1, main.chroma), hues[size_t(i) % hues.size()]}));
            painter.drawEllipse(QPointF(std::cos(angle), std::sin(angle)) * away, size, size);
        }
    }

  private:
    static constexpr int reach = 68;
    Glide part{this, 900, Pace::even};
};

class Hovers : public QObject {
  public:
    using QObject::QObject;

  protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        switch (event->type()) {
        case QEvent::Polish:
            if (const auto widget = answering(object); widget && widget->objectName() == "icon")
                connect(static_cast<QPushButton *>(widget), &QPushButton::clicked, this,
                        [this, widget] { again(answerOf(widget)->act); }); // also by its key
            return false;
        case QEvent::Enter:
        case QEvent::Leave:
            if (const auto widget = answering(object)) {
                const auto answer = answerOf(widget);
                const bool on = event->type() == QEvent::Enter;
                if (on) {
                    answer->in = static_cast<QEnterEvent *>(event)->position();
                    again(answer->reach);
                }
                answer->lit.to(on);
                if (on && widget->objectName() == "goal" && widget->isEnabled())
                    again(answer->sheen);
            }
            return false;
        case QEvent::MouseButtonPress:
            if (const auto widget = answering(object); widget && widget->isEnabled()) {
                const auto mouse = static_cast<QMouseEvent *>(event);
                if (mouse->button() == Qt::LeftButton) {
                    const auto answer = answerOf(widget);
                    answer->at = mouse->position();
                    again(answer->wave);
                }
            }
            return false;
        case QEvent::EnabledChange: // the work can be finished now
            if (const auto widget = answering(object);
                widget && widget->objectName() == "goal" && widget->isEnabled())
                again(answerOf(widget)->sheen);
            return false;
        case QEvent::Hide: // a click can close the window of the button, and nothing is left then
            if (const auto answer = object->isWidgetType() ? answers.value(object) : nullptr) {
                answer->lit.set(0);
                for (auto glide : {&answer->reach, &answer->wave, &answer->act, &answer->sheen})
                    glide->set(1);
            }
            return false;
        case QEvent::Paint:
            if (const auto answer = object->isWidgetType() ? answers.value(object) : nullptr;
                answer && answer->seen()) {
                const auto widget = static_cast<QWidget *>(object);
                if (answer->act < 1)
                    paintActing(static_cast<QPushButton *>(widget), answer->act);
                else
                    object->event(event);
                paint(widget, *answer);
                return true;
            }
            return false;
        default:
            return false;
        }
    }

  private:
    struct Answer {
        explicit Answer(QWidget *w)
            : lit(w), reach(w, 380, Pace::arrive, 1), wave(w, 480, Pace::even, 1),
              act(w, 520, Pace::even, 1), sheen(w, 760, Pace::rush, 1) {}
        Glide lit, reach, wave, act, sheen;
        QPointF in, at; // where the pointer came in, and where it was pressed
        bool seen() const { return lit > 0 || wave < 1 || act < 1 || sheen < 1; }
    };
    static void again(Glide &glide) {
        glide.set(0);
        glide.to(1);
    }
    // Those that draw their own answer to the pointer are left alone.
    static QWidget *answering(QObject *object) {
        if (!object->isWidgetType())
            return nullptr;
        const auto widget = static_cast<QWidget *>(object);
        const auto button = qobject_cast<QPushButton *>(widget);
        if ((!button && !qobject_cast<QComboBox *>(widget)) || widget->objectName() == "section")
            return nullptr;
        const auto parent = widget->parentWidget();
        return parent && !parent->styleSheet().isEmpty() ? nullptr : widget;
    }
    Answer *answerOf(QWidget *widget) {
        auto &answer = answers[widget];
        if (!answer) {
            answer = std::make_shared<Answer>(widget);
            connect(widget, &QObject::destroyed, this, [this, widget] { answers.remove(widget); });
        }
        return answer.get();
    }
    // The icon turns, stretches or hops like what it stands for.
    static QTransform gesture(const QString &shape, double part) {
        const double sway = Pace::swing(part);
        QTransform way;
        if (shape == "undo" || shape == "redo" || shape == "reset" || shape == "auto")
            return way.rotate((shape == "redo" ? 34 : -34) * sway);
        if (shape == "back" || shape == "next")
            return way.translate((shape == "back" ? -4 : 4) * sway, 0);
        if (shape == "split" || shape == "join")
            return way.scale(1 + (shape == "split" ? .24 : -.24) * sway, 1);
        if (shape == "plus" || shape == "fullscreen" || shape == "minus" || shape == "shrink") {
            const double size = 1 + (shape == "minus" || shape == "shrink" ? -.22 : .22) * sway;
            return way.scale(size, size);
        }
        const auto size = Pace::jelly(part);
        return way.scale(1 + .3 * (size.wide - 1), 1 + .3 * (size.high - 1));
    }
    // Looks like the style draws it, but the icon moves.
    static void paintActing(QPushButton *button, double part) {
        QPainter painter(button);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const auto colours = button->palette();
        const QRectF box = QRectF(button->rect()).adjusted(.5, .5, -.5, -.5);
        painter.setPen(button->hasFocus() ? QPen(colours.color(QPalette::WindowText), 1) : Qt::NoPen);
        painter.setBrush(button->isChecked() ? QBrush(colours.color(QPalette::Highlight)) : Qt::NoBrush);
        painter.drawRoundedRect(box, 6, 6);
        painter.translate(QRectF(button->rect()).center());
        painter.setTransform(gesture(button->property("shape").toString(), part), true);
        const auto size = button->iconSize();
        button->icon().paint(&painter, QRect(QPoint(-size.width() / 2, -size.height() / 2), size),
                             Qt::AlignCenter, button->isEnabled() ? QIcon::Normal : QIcon::Disabled);
    }
    // Lies over the button, so that its own style needs no steps in between.
    static void paint(QWidget *widget, const Answer &answer) {
        if (!widget->isEnabled())
            return;
        const auto name = widget->objectName();
        const bool goal = name == "goal", bare = name == "icon" || name == "quiet";
        const auto colours = widget->palette();
        const auto light = goal ? QColor(Qt::white) : colours.color(QPalette::WindowText);
        const auto veil = [&](double alpha) {
            auto colour = light;
            colour.setAlphaF(float(alpha));
            return colour;
        };
        const QRectF whole = widget->rect();
        QPainter painter(widget);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        QPainterPath shape;
        shape.addRoundedRect(whole, 6, 6);
        const auto farthest = [&](QPointF from) {
            double longest = 0;
            for (auto corner :
                 {whole.topLeft(), whole.topRight(), whole.bottomLeft(), whole.bottomRight()})
                longest = qMax(longest, QLineF(corner, from).length());
            return longest;
        };
        if (answer.lit > 0) {
            painter.setBrush(veil(answer.lit * (goal ? .2 : bare ? .09 : .055)));
            if (answer.reach < 1) {
                painter.save();
                painter.setClipPath(shape);
                const double size = farthest(answer.in) * answer.reach;
                painter.drawEllipse(answer.in, size, size);
                painter.restore();
            } else {
                painter.drawPath(shape);
            }
        }
        if (answer.wave < 1 || answer.sheen < 1) {
            painter.save();
            painter.setClipPath(shape);
            if (answer.wave < 1) {
                const double size = farthest(answer.at) * (.15 + .85 * Pace::arrive(answer.wave));
                painter.setBrush(veil((goal ? .34 : .13) * (1 - Pace::calm(answer.wave))));
                painter.drawEllipse(answer.at, size, size);
            }
            if (answer.sheen < 1) { // a gloss runs along the button that finishes the work
                const double wide = 26, lean = whole.height() * .5;
                const double at = -wide - lean + (whole.width() + 2 * (wide + lean)) * answer.sheen;
                QLinearGradient gloss(at - wide / 2, 0, at + wide / 2, 0);
                gloss.setColorAt(0, veil(0));
                gloss.setColorAt(.5, veil(.38));
                gloss.setColorAt(1, veil(0));
                painter.setTransform(QTransform().shear(-.35, 0), true);
                painter.fillRect(QRectF(at - wide / 2, 0, wide, whole.height()), gloss);
            }
            painter.restore();
        }
        if (goal || bare || widget->hasFocus() || !(answer.lit > 0))
            return;
        auto line = colours.color(QPalette::PlaceholderText);
        line.setAlphaF(float(answer.lit));
        painter.setPen(QPen(line, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(whole.adjusted(.5, .5, -.5, -.5), 5.5, 5.5);
    }
    QHash<QObject *, std::shared_ptr<Answer>> answers;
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

static void arrive(QWidget *widget, QPoint from, int ms, bool inRows, int wait = -1) {
    if (widget->graphicsEffect() && !dynamic_cast<Arriving *>(widget->graphicsEffect()))
        return; // it has a shadow, and two effects at a time are not possible
    widget->setGraphicsEffect(nullptr);
    if (animated() && widget->isVisible())
        widget->setGraphicsEffect(new Arriving(widget, from, ms, inRows, wait));
}

// A part with rows of its own lets them come one after the other as well.
void enter(QWidget *widget, QPoint from, int ms, int wait) {
    arrive(widget, from, ms, wait >= 0 && widget->height() > 150, wait);
}
void enterRows(QWidget *page, QPoint from) { arrive(page, from, 420, true); }

void celebrate(QWidget *window, QPoint centre) {
    if (animated() && window->isVisible())
        new Sparks(window, centre);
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
