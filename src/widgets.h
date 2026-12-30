#pragma once
#include "ease.h"
#include "stage.h"
#include "thumbnail.h"
#include <QFontDatabase>
#include <QtWidgets>
#include <functional>

QString timeText(int ms, bool precise = true);
// The names of everything in a table, for a list.
QStringList namesOf(const auto &all) {
    QStringList names;
    for (const auto &each : all)
        names.append(say(each.japanese, each.inEnglish));
    return names;
}
QString describe(const Scene &); // "9小節から、2段"
// One of the shapes listed in the function, in the given colours.
QIcon lineIcon(const QString &name, const QColor &normal, const QColor &disabled);
void setShape(QPushButton *, const QString &shape); // such an icon in the colours of the program
QPushButton *iconButton(const QString &shape, const QString &tip);

inline const QStringList imageTypes{"png", "jpg", "jpeg"};
inline const QStringList audioTypes{"wav", "flac", "mp3", "m4a",  "aac",
                                    "ogg", "opus", "wma", "aiff", "aif"};
inline const QStringList midiTypes{"mid", "midi"};
// Filters for file dialogs.
QString typeFilter(const QString &name, const QStringList &types);
QString audioFilter();
QString imageFilter();

// Marks the value that a setting has at first.
inline QString recommended(const QString &text) { return text + say(" (推奨)", " (default)"); }
// Another value that a setting can go back to.
struct Back {
    QString words; // for the menu
    bool now;      // the setting has it already
    std::function<void()> set;
};
// How a setting goes back to its first value.
struct Usual {
    std::function<QString()> value; // in words, may be empty
    std::function<bool()> now;      // whether the setting has it already
    std::function<void()> set;
    QString action = {};                             // instead of the words for going back
    bool quiet = false;                              // no line in the tooltip
    std::function<std::optional<Back>()> other = {}; // asked at every right click
};
// A right click on the widget offers to go back, and the tooltip tells about it.
void offerUsual(QWidget *, const Usual &);
// Ctrl+Z or Ctrl+Y on its way to an input, which would keep it for its own text.
bool isHistoryKey(QEvent *);
// Presses the button at once, as often as the key repeats. A shortcut of the button
// itself would wait until the key is let go.
void setKey(QPushButton *, QKeySequence::StandardKey, QWidget *window);

// The button that Enter presses. "goal" is the one that finishes the work of a
// window and has the colour for it.
void setPrimary(QPushButton *, const QString &name = "primary");
// The last line of a dialog. Returns the button for saving.
QPushButton *addCancelAndSave(QDialog &, QVBoxLayout *);
// Message boxes with a main button. Use these instead of QMessageBox::warning().
void showBox(QMessageBox &, QPushButton *primary);
void showWarning(QWidget *parent, const QString &title, const QString &text);
// Asks before something is done that cannot be undone.
bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &yes);

// The lines of a panel: the names of the settings and their inputs.
QFormLayout *newForm();
// A part of a panel. Its heading folds it away, and the next window remembers it.
class Section : public QWidget {
  public:
    Section(const QString &title, const QString &key);
    QFormLayout *const form;
    void setTitle(const QString &);

  private:
    void show(bool open);
    QPushButton *heading;
    Fold *body = new Fold;
};

// A file to be written.
struct Target {
    QString file;
    bool agreed = false; // somebody has already said that it may be replaced
};

// The name of a setting. A dot tells that it is not the usual one any more.
class FieldLabel : public QLabel {
  public:
    FieldLabel(const QString &text, std::function<bool()> usual);
    void check(); // after every change
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }
    static void align(QWidget *panel); // the same width in all sections

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    std::function<bool()> usual;
    bool changed = false;
    Glide dot{this, Beat::usual, Pace::spring}; // how large it is
};

// Leads to one page of the settings: a picture with its name below. The rail marks the one
// that is open.
class Tab : public QAbstractButton {
  public:
    Tab(const QString &shape, const QString &text);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {sizeHint().width(), 42}; }
    const QString shape;

  protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override { lit.to(1); }
    void leaveEvent(QEvent *) override { lit.to(0); }

  private:
    QFont letters(bool bold) const;
    Glide lit{this};
};

// Has the tabs. The mark at the open one glides to the next one, and its end stays behind
// for a moment. The line in it is on the side of the page.
class Rail : public QWidget {
  public:
    void open(Tab *);
    QWidget *current() const { return tab; }

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    QRectF mark() const;
    Tab *tab = nullptr;
    Glide top{this}, bottom{this};
};

// The strip below the preview. The title and the screens of the score share one
// row. It can be enlarged; a scroll bar then moves the visible part.
class Timeline : public QWidget {
  public:
    enum class Handle { None, Intro, Scene };
    const Plan *plan = nullptr;
    Range part; // what is exported, in ms; the rest is pale
    std::function<void(int ms)> seek;
    std::function<void(bool begin)> scrub;
    // A boundary was dragged by delta ms, which needs Ctrl. free is set while Alt is
    // held as well.
    std::function<void(Handle, int scene, int delta, bool free)> commit;
    std::function<void()> zoomed;

    explicit Timeline(QWidget *parent = nullptr);
    void setPos(int ms);                       // follows the position when it leaves the visible part
    void fit();                                // shows the whole piece
    void zoom(double factor, int anchor = -1); // anchor is an x that stays in place
    void setMovable(bool);                     // the boundaries, while Ctrl is held
    void letGo();                              // of a boundary, because the plan is another one
    bool canZoom(bool in) const { return plan && (in ? goal < maxScale() : goal > 1); }
    int span() const { return qMax(1, width() - left - right); }
    double pixels(double ms) const { return ms * scale * span() / plan->duration; }
    int x(int ms) const { return left + qRound(pixels(ms)) - bar->value(); }
    static constexpr int left = 6, right = 6, row = 25, rowHeight = 32;

  protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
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
    void point();
    bool edited(int scene) const; // changed by hand
    void paintTimes(QPainter &) const;
    void paintBlock(QPainter &, int from, int to, const QColor &fill, const QColor &ink,
                    const QString &label) const;
    void paintHandles(QPainter &) const;
    int boundary(Handle kind, int scene) const { // in ms
        return kind == Handle::Intro ? plan->intro : plan->sceneStart(scene);
    }
    QScrollBar *bar = new QScrollBar(Qt::Horizontal, this);
    double scale = 1, goal = 1;      // now, and where it is going
    double fixed = 0;                // the time in ms that stays in place meanwhile
    int still = 0;                   // where that is
    Glide growth{this, Beat::usual}; // the way from one scale to the next
    Handle grabbed = Handle::None, pointed = Handle::None;
    bool scrubbing = false, movable = false;
    int pos = 0, item = -1, anchor = 0, ghost = -1;
    QPoint pointer;
};

// Shows the current frame. Dragging moves the score.
class Canvas : public QWidget {
  public:
    std::function<void()> resized = [] {};
    std::function<void()> moveBegin;
    std::function<void(int x, int y)> move; // percent of the picture since moveBegin
    std::function<void()> clicked;          // only while there is no picture
    bool empty() const { return frame.isNull(); }
    void show(const QImage &);
    void blend();   // the next picture takes the place of this one slowly
    void present(); // the next picture comes in behind two surfaces that cross the canvas
    const QImage &image() const { return frame; }
    int pixelWidth() const;  // the width at which a frame needs no scaling
    QSize shape{1920, 1080}; // only the proportions count

  protected:
    QRect target() const; // the place of the picture
    void showEvent(QShowEvent *) override { opening.to(1); }
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

  private:
    QSize area() const { return shape.scaled(size(), Qt::KeepAspectRatio); }
    void paintEmpty(QPainter &) const;
    void paintCrossing(QPainter &) const;
    enum class Change { None, Blend, Present } next = Change::None, now = Change::None;
    Glide passed{this, Beat::usual, Pace::even}, opening{this, 1500, Pace::even};
    QImage frame, before;
    QPoint origin;
    bool pressed = false, moving = false;
};

// A picture with a frame around the part under the pointer. Its shape counts in pixels.
// Dragging moves it. The corners of the chosen one change its size.
class PartCanvas : public Canvas {
  public:
    using Part = Thumbnail::Part;
    PartCanvas();
    static QString tip(const QString &third); // how to use it, with the name of the third part
    void show(const QImage &, const Thumbnail::Spots &);
    const Thumbnail::Spot &spot(Part part) const { return spots[part]; }
    std::function<void(Part)> grabbed; // comes before the others
    // In pixels of the picture since grabbed. reach is how close a guide attracts.
    std::function<void(Part, QPointF way, double reach)> moved;
    std::function<void(Part, double wider)> sized;
    std::function<void(Part, QPoint steps)> nudged; // with the arrow keys
    std::function<void()> released;
    std::function<void(Part, QPoint)> menu; // a right click, with its place on the desktop
    bool guides = true;
    bool holds() const { return !frame(chosen).isNull(); } // a part, which the arrow keys move
    void setLines(int x, int y); // the guides that hold the part, in tenths of a percent, or -1

  protected:
    void keyPressEvent(QKeyEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

  private:
    void paintGuides(QPainter &) const;
    QRectF frame(Part) const; // the visible part on the widget, null if there is none
    std::array<QPointF, 2> corners(Part) const;
    int cornerAt(QPointF) const; // of the chosen part, or -1
    Part partAt(QPointF) const;
    void point(QPointF);

    Thumbnail::Spots spots{};
    Part chosen = Part::Parts, hovered = Part::Parts; // Parts stands for none
    enum { Idle, Pressed, Moving, Sizing } action = Idle;
    QPointF origin;
    QPoint lines{-1, -1};
};

// A slider that jumps to the place that was clicked.
class Slider : public QSlider {
  public:
    Slider();

  protected:
    void mousePressEvent(QMouseEvent *) override;
};

// Writes a word behind the number while it is the usual one.
class SpinBox : public QSpinBox {
  public:
    SpinBox(Range, int step, const QString &unit);
    // The word is "(推奨)" or "(自動)" without the brackets.
    void setUsual(int value, const QString &word);
    int usual() const { return first; }
    QString words(int value) const; // with the unit
    bool typing() const { return lineEdit()->isModified(); }
    void setTenths();            // the value counts tenths and is shown with a point
    std::function<int()> origin; // where the arrows begin while the special text is shown

  protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void showEvent(QShowEvent *) override;
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
    void stepBy(int steps) override;
    QString textFromValue(int) const override;
    int valueFromText(const QString &) const override;
    QValidator::State validate(QString &, int &) const override;

  private:
    void place();
    QString number(QString text) const; // without the prefix and the unit
    bool tenths = false;
    int first = 0;
    QLabel *hint = nullptr;
};

// A time in seconds, with milliseconds behind the point.
class SecondsBox : public QDoubleSpinBox {
  protected:
    void paintEvent(QPaintEvent *) override;
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
};

// Drawn in the colours of the program, which Qt's own box does not follow.
class CheckBox : public QCheckBox {
  public:
    using QCheckBox::QCheckBox;

  protected:
    void checkStateSet() override;
    void nextCheckState() override;
    void paintEvent(QPaintEvent *) override;

  private:
    Glide drawn{this, 200, Pace::calm}; // how much of the tick can be seen
};

// The wheel scrolls the panel instead of changing the choice under the pointer.
class ComboBox : public QComboBox {
  public:
    void letShrink() { // where the longest item must not decide about the width
        setSizeAdjustPolicy(AdjustToMinimumContentsLengthWithIcon);
        setMinimumContentsLength(8);
    }

  protected:
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
    void paintEvent(QPaintEvent *) override;
};
// The button that plays and stops. Its triangle parts into the two bars and back.
class PlayButton : public QPushButton {
  public:
    PlayButton();
    void setPlaying(bool); // shows what a click would do then

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    Glide bars{this, 220, Pace::calm};
};

// The arrow of such a box, for others that open a list.
void paintArrow(QPainter &, const QWidget *, QColor = {});

// Looks like a list, because it opens one.
class MenuButton : public QPushButton {
  public:
    QSize sizeHint() const override { return QPushButton::sizeHint() + QSize(16, 0); }

  protected:
    void paintEvent(QPaintEvent *) override;
};

class FontBox : public QFontComboBox {
  public:
    QString usual; // this one is marked
    QString word;  // shown instead while there is no choice
    void show(const QString &family, QFontDatabase::WritingSystem); // empty for no choice

  protected:
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
    void paintEvent(QPaintEvent *) override;

  private:
    bool none = false; // the list itself always takes a font when it is filled
};
