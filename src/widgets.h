#pragma once
#include "score.h"
#include <QtWidgets>
#include <functional>

QString timeText(int ms, bool precise = true);
QString describe(const Scene &); // "9小節から、2段"
// One of the shapes listed in the function, in the given colours.
QIcon lineIcon(const QString &name, const QColor &normal, const QColor &disabled);

inline const QStringList imageTypes{"png", "jpg", "jpeg"};
inline const QStringList audioTypes{"wav", "flac", "mp3", "m4a",  "aac",
                                    "ogg", "opus", "wma", "aiff", "aif"};
// Filters for file dialogs.
QString typeFilter(const QString &name, const QStringList &types);
QString audioFilter();
QString imageFilter();

QSpinBox *spinBox(int low, int high, int step, const QString &unit);
void setPrimary(QPushButton *); // the recommended button, which is gold
// Message boxes with a gold button. Use these instead of QMessageBox::warning().
void showBox(QMessageBox &, QPushButton *primary);
void showWarning(QWidget *parent, const QString &title, const QString &text);
// Asks before something is done that cannot be undone.
bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &yes);

// The strip below the preview. The title and the screens of the score share one
// row. It can be enlarged; a scroll bar then moves the visible part.
class Timeline : public QWidget {
  public:
    enum class Handle { None, Intro, Scene };
    const Plan *plan = nullptr;
    std::function<void(int ms)> seek;
    std::function<void(bool begin)> scrub;
    // A boundary was dragged by delta ms. free is set while Alt is held.
    std::function<void(Handle, int scene, int delta, bool free)> commit;
    std::function<void()> zoomed;

    explicit Timeline(QWidget *parent = nullptr);
    void setPos(int ms);                       // follows the position when it leaves the visible part
    void fit();                                // shows the whole piece
    void zoom(double factor, int anchor = -1); // anchor is an x that stays in place
    bool canZoom(bool in) const { return plan && (in ? scale < maxScale() : scale > 1); }
    int span() const { return qMax(1, width() - left - right); }
    double pixels(double ms) const { return ms * scale * span() / plan->duration; }
    int x(int ms) const { return left + qRound(pixels(ms)) - bar->value(); }
    static constexpr int left = 6, right = 6, row = 25, rowHeight = 32;

  protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;

  private:
    double maxScale() const { return qMax(1., plan->duration * .2 / span()); } // 200 px per second
    int timeAt(double x) const;
    void updateBar();
    bool inRow(int y) const { return y >= row && y < row + rowHeight; }
    Handle handleAt(QPoint, int &scene) const;
    void pick(QPointF);
    void paintTimes(QPainter &) const;
    void paintBlock(QPainter &, int from, int to, const QColor &fill, const QColor &ink,
                    const QString &label) const;
    QScrollBar *bar = new QScrollBar(Qt::Horizontal, this);
    double scale = 1;
    Handle grabbed = Handle::None;
    bool scrubbing = false;
    int pos = 0, item = -1, anchor = 0, ghost = -1;
};

// Shows the current frame. Dragging moves the score.
class Canvas : public QWidget {
  public:
    std::function<void()> resized;
    std::function<void()> moveBegin;
    std::function<void(int x, int y)> move; // percent of the picture since moveBegin
    std::function<void()> clicked;          // only while there is no picture
    void show(const QImage &);
    int pixelWidth() const; // the width at which a frame needs no scaling

  protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

  private:
    QSize area() const { return QSize(1920, 1080).scaled(size(), Qt::KeepAspectRatio); }
    QImage frame;
    QPoint origin;
    bool pressed = false, moving = false;
};

// A slider that jumps to the place that was clicked.
class VolumeSlider : public QSlider {
  public:
    VolumeSlider();

  protected:
    void mousePressEvent(QMouseEvent *) override;
};

// The wheel scrolls the panel instead of changing the choice under the pointer.
class ComboBox : public QComboBox {
  protected:
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
    void paintEvent(QPaintEvent *) override;
};

class FontBox : public QFontComboBox {
  protected:
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
    void paintEvent(QPaintEvent *) override;
};
