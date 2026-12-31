#pragma once
#include "pace.h"
#include <QGraphicsEffect>
#include <QScrollArea>
#include <QVariantAnimation>
#include <functional>

// How the windows of the program move. Nothing waits for a movement: what a click does is done
// at once, and the picture follows. The curves are those of pace.h.

bool animated(); // whether Windows is set to show animations
// No movement at all while a program checks the windows.
void keepStill(bool = true);

// How long things take, in ms: what answers the pointer, what opens, and what crosses a window.
namespace Beat {
constexpr int brief = 130, usual = 240, grand = 900;
}

// A number that runs to its goal instead of jumping there, and has its widget drawn on the
// way. It jumps without animations and while the widget cannot be seen.
class Glide : public QVariantAnimation {
  public:
    using Curve = double (*)(double);
    explicit Glide(QWidget *, int ms = Beat::brief, Curve = Pace::arrive, double start = 0);
    std::function<void()> step; // instead of drawing the whole widget
    void to(double goal);
    void to(double goal, int ms);
    void set(double value); // at once
    double goal() const { return end; }
    bool runs() const { return state() == Running; }
    operator double() const { return now; }

  protected:
    void updateCurrentValue(const QVariant &) override;

  private:
    QWidget *const widget;
    double now, end;
};

// The widget becomes clear while it comes from this far away. One that waits is not to be seen
// until then.
void enter(QWidget *, QPoint from, int ms = Beat::usual, int wait = -1);
// The same for a page, whose rows come one after the other.
void enterRows(QWidget *, QPoint from);
// Hides the widget. A picture of it goes this far and fades.
void withdraw(QWidget *, QPoint to, int ms = Beat::usual);

// A widget that opens and closes like a drawer. What is inside keeps its size and slides.
class Fold : public QWidget {
  public:
    Fold();
    QWidget *const inside = new QWidget(this);
    void setOpen(bool);
    QSize sizeHint() const override { return part(inside->sizeHint()); }
    QSize minimumSizeHint() const override { return part(inside->minimumSizeHint()); }
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override { return qRound(tall(width) * open); }

  protected:
    bool event(QEvent *) override;
    void resizeEvent(QResizeEvent *) override { place(); }

  private:
    QSize part(QSize whole) const { return {whole.width(), qRound(whole.height() * open)}; }
    int tall(int width) const; // while it is open
    void place();
    Glide open{this, Beat::usual, Pace::arrive, 1};
};

// The wheel moves the area smoothly. A touchpad does that by itself.
void glideWheel(QScrollArea *);
// A ring and a few sparks around a place of the window, for work that took long and is done.
void celebrate(QWidget *window, QPoint centre);
// The buttons and boxes of all windows light up from where the pointer comes in, and calm down.
// A wave runs from where they are pressed, and an icon acts out what it does.
void glideHovers();
