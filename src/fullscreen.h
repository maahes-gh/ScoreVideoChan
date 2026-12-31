#pragma once
#include "widgets.h"

// The preview on the whole screen. A bar with the controls comes up when the pointer moves.
class FullScreen : public QWidget {
  public:
    explicit FullScreen(QWidget *parent);
    Canvas *const canvas = new Canvas;
    std::function<void()> toggle, leave;
    std::function<void(int ms)> seek;
    void setPlaying(bool);
    void setPos(int ms, int duration);
    // The picture grows out of the one in the window, and goes back to it.
    void open(const Canvas *from);
    void leaveTo(const Canvas *to);

  protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void closeEvent(QCloseEvent *) override;

  private:
    void wake(); // shows the bar for a while
    void rest();
    QWidget *bar = new QWidget(this);
    PlayButton *play = new PlayButton;
    Slider *slider = new Slider;
    QLabel *stamp = new QLabel;
    QTimer timer;
    bool playing = false;
    Glide grown{this, 360, Pace::rush, 1}; // how far the picture is on its way
    QRect small, place;
    QPixmap window; // what was there before
};
