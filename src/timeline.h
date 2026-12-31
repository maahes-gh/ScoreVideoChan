#pragma once
#include "widgets.h"

// The strip below the preview. From top to bottom it has the time with the rehearsal marks,
// the templates in use, the screens of the score with the title and the end card, and the
// keyframes. It can be enlarged; a scroll bar then moves the visible part.
class Timeline : public QWidget {
  public:
    // One look of the piece, from its beginning to the next one
    struct Part {
        QString name;
        bool changed = false; // since the template was chosen
        QImage picture;       // of its background
        QColor mean;          // of all colours in it
        bool operator==(const Part &) const = default;
    };
    enum class Handle { None, Intro, Scene, Act, Key };
    const Plan *plan = nullptr;
    const Music *music = nullptr;
    std::function<void(int ms)> seek;
    std::function<void(bool begin)> scrub;
    // A boundary is dragged by delta ms, which needs Ctrl. The item is a screen or an act. The
    // first one tells where it would come to lie, in ms of the video, the other one moves it.
    // free is set while Alt is held, and nothing sticks to the measures then.
    std::function<int(Handle, int item, int delta, bool free)> landing;
    std::function<void(Handle, int item, int delta, bool free)> commit;
    // A keyframe moves along with the pointer. Both times are of the music. It returns where
    // the keyframe is now. begins is set as long as it has not left its old place.
    std::function<int(int key, int to, bool free, bool begins)> carry;
    // A right click at a time of the video, and the keyframe that it hit or -1
    std::function<void(QPoint, int ms, int key)> asked;
    std::function<void()> opened; // a double click on a template, which is the current one then
    std::function<void()> zoomed;

    explicit Timeline(QWidget *parent = nullptr);
    void setPos(int ms);                // follows the position when it leaves the visible part
    void setParts(const QList<Part> &); // as many as the plan has acts
    void setRange(Range);               // what is exported, in ms; the rest is pale
    Range range() const { return exported; }
    void fit();                                // shows the whole piece
    void zoom(double factor, int anchor = -1); // anchor is an x that stays in place
    void setMovable(bool);                     // the boundaries, while Ctrl is held
    void letGo();                              // of everything, because the plan is another one
    void build();                              // from left to right, for another piece
    bool canZoom(bool in) const { return plan && (in ? goal < maxScale() : goal > 1); }
    int span() const { return qMax(1, width() - left - right); }
    double pixels(double ms) const { return ms * scale * span() / plan->duration; }
    int x(int ms) const { return left + qRound(pixels(ms)) - bar->value(); }
    static constexpr int left = 6, right = 6;
    // The rows, each with its top and its height
    static constexpr int names = 24, nameHeight = 24, row = 51, rowHeight = 32, keys = 86, keyHeight = 14;

  protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void leaveEvent(QEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void changeEvent(QEvent *) override;
    void paintEvent(QPaintEvent *) override;

  private:
    // The colours of a template in its row
    struct Paint {
        QColor fill, edge;
    };
    double maxScale() const { return qMax(1., plan->duration * .2 / span()); } // 200 px per second
    int timeAt(double x) const;
    void updateBar();
    static bool inNames(int y) { return y >= names && y < names + nameHeight; }
    static bool inRow(int y) { return y >= row && y < row + rowHeight; }
    static bool inKeys(int y) { return y >= keys - 2; }
    bool dark() const { return palette().color(QPalette::Window).lightness() < 128; }
    Handle handleAt(QPoint, int &item) const;
    int keyAt(QPoint) const; // the time of the music, or -1
    QRectF nameBox(int act) const;
    void pick(QPointF);
    int dragged(int x) const; // from the anchor, in ms
    void drag(int x, bool free);
    void point();
    QString tipAt(QPoint) const;
    bool edited(int scene) const; // changed by hand
    Paint paintOf(const Part &, bool lit) const;
    void paintStill(QPainter &) const; // everything that stays while the music plays
    void paintTimes(QPainter &) const;
    void paintName(QPainter &, int act, const Part &, bool current) const;
    void paintBlock(QPainter &, int index, bool current) const;
    void paintKeys(QPainter &) const;
    void paintKey(QPainter &, int ms, double size, bool here) const;
    void paintHandles(QPainter &) const;
    void renew();                 // the picture of what stays
    void compare();               // finds the screens and keyframes that are new or gone
    void follow();                // the frame goes to what is below the pointer
    QRect block(int index) const; // the place of a screen, of the title or of the end card
    double there(double x) const; // how far something at this place has come in

    QScrollBar *bar = new QScrollBar(Qt::Horizontal, this);
    double scale = 1, goal = 1;      // now, and where it is going
    double fixed = 0;                // the time in ms that stays in place meanwhile
    int still = 0;                   // where that is
    Glide growth{this, Beat::usual}; // the way from one scale to the next
    Handle grabbed = Handle::None, pointed = Handle::None;
    bool scrubbing = false, movable = false;
    int pos = 0, item = -1, anchor = 0;
    int origin = 0; // where the keyframe was that is dragged
    int aim = -1;   // where the dragged thing would come to lie, in ms of the video
    QPoint pointer;
    Range exported;
    QList<Part> parts, before;             // now, and before the last change
    QList<int> begins, began;              // where they begin
    Glide fresh{this, 420, Pace::rush, 1}; // how far a new template has covered the old one
    int over = -1, last = -1;              // the keyframe below the pointer, and the one before
    Glide lag{this, 200};                  // how far the line still is from its place
    Glide swell{this, Beat::usual, Pace::spring};
    Glide built{this, 1000, Pace::even, 1}; // while a new piece comes in
    // What is new parts what was there, and what is gone closes. Both are in ms of the music.
    struct News {
        QList<int> all, come, gone;
        void take(const QList<int> &now);
    } cuts, marks;
    Glide settled{this, 440, Pace::even, 1};
    // The frame around what is below the pointer
    Glide framed{this, 160}, frameLeft{this, 180}, frameRight{this, 180}, frameTop{this, 180};
    QPixmap picture; // of all that stays
};
