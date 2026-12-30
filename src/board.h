#pragma once
#include "opening.h"
#include "pace.h"
#include <cmath>
#include <numbers>
#include <unordered_map>

// What the designs of the title are made of: texts as shapes that move into place, lines,
// and the picture of the maker. Lengths are in pixels of a picture that is 1920 wide.

inline constexpr double W = 1920, side = 128; // the texts keep this distance from the edges
inline constexpr double finished = 2.2;       // seconds on the clock of a design
inline constexpr double always = 1e6;         // the time of a title that does not move

enum Move {
    Auto,
    Still,
    Fade,
    Rise,
    Letters,
    Slide,
    Wipe,
    Gather,
    Focus,
    Block,
    Type,
    Bounce,
    Trace,
    Stretch,
    Halves,
    Scatter,
    Tilt
};

struct Face {
    const char *japanese, *latin;
    int weight = QFont::Normal;
    double spacing = 0; // between the letters, in parts of their size
};
inline constexpr Face clear{"IBM Plex Sans JP", "Questrial"};
struct Letter {
    Letter(const QPainterPath &p, const QRectF &b, int l) : path(p), box(b), line(l) {}
    QPainterPath path; // where it stands in the text
    QRectF box;
    int line;
    // The strokes of a character may overlap, which only shows when they are not filled.
    const QPainterPath &outline() const {
        if (rim.isEmpty())
            rim = path.simplified();
        return rim;
    }

  private:
    mutable QPainterPath rim;
};
// A text as shapes. Its corner is where the ink begins, so that texts of different sizes
// line up.
struct Shape {
    QList<Letter> letters;
    QList<QRectF> lines;
    QRectF area;
    double size = 0;
};
double even(double part);
QColor faint(QColor, double part);

inline QColor mixOf(const QColor &a, const QColor &b, double part) {
    const auto mix = [part](double x, double y) { return float(x + (y - x) * part); };
    return QColor::fromRgbF(mix(a.redF(), b.redF()), mix(a.greenF(), b.greenF()),
                            mix(a.blueF(), b.blueF()));
}

struct Colours {
    QColor ink, soft; // of the texts
    QColor accent, second;
    QColor field; // for large areas that lie behind texts
    QColor paper;
    bool dark;

    Colours(const Tone &, const QColor &light, int chosen);
};

struct TitleCard::Store {
    // The designs keep references, which stay valid when more is added.
    std::unordered_map<QString, Shape> shapes;
    std::unordered_map<QString, QImage> icons;
    // The light around a text. It takes long to blur and stays the same while it pulsates.
    struct Halo {
        const Shape *text = nullptr;
        QPointF at;
        QColor colour;
        QTransform transform;
        QSize size;
        bool operator==(const Halo &) const = default;
    } halo;
    std::array<QImage, 2> halos;
    void tidy(); // between two pictures, for words change while they are typed
    const Shape &shape(const QString &key, const std::function<Shape()> &make);
    const QImage &icon(const QString &path); // its middle as a square
};

// One title at one moment, with everything a design needs to draw itself.
class Board {
  public:
    struct Words {
        const Shape *shape;
        QPointF at;
        QBrush brush;
        double delay;
        bool title;
    };
    // The texts below each other, around a point.
    struct Column {
        double x = W / 2, align = .5; // 0 left, 1 right
        double y = .5, anchor = .5;   // y in parts of the stage, 0 is the upper edge of the texts
        double width = W - 2 * side;
        Face face = clear, small = clear;
        double size = 104;
        int lines = 2;
        double rule = 0; // room for a line below the title and the subtitle
        bool sign = true;
        double minor = 38; // size of the credits
        double room = 0;   // height that is left for it, 0 for most of the stage
        double delay = .15;
    };
    struct Placed {
        QList<Words> words;
        QRectF area, title;
        double rule = 0;
        bool lower = false; // whether there is anything below the rule
        QPointF sign;
        double signSize = 0;
    };

    Board(QPainter &painter, TitleCard::Store &s, const Opening &o, const TitleCard::Moment &m,
          const Colours &c, Move usual)
        : p(painter), opening(o), colours(c), H(m.stage), scale(qMin(1., m.stage / 960.) * m.zoom / 100.),
          move(o.motion ? Move(o.motion) : usual), seconds(m.seconds), lasts(qMax(.1, m.lasts)),
          store(s) {
        // The last third of a short title is for reading it.
        const double pace = qMax(1., finished / qMax(.3, m.lasts * .68));
        time = move == Still ? always : m.seconds * pace;
    }
    // The same moment with other words, for a design that puts the icon somewhere else
    Board(const Board &b, const Opening &o)
        : p(b.p), opening(o), colours(b.colours), H(b.H), scale(b.scale), move(b.move), time(b.time),
          seconds(b.seconds), lasts(b.lasts), store(b.store) {}

    QPainter &p;
    const Opening &opening;
    const Colours &colours;
    const double H, scale;
    const Move move;
    double time;
    const double seconds, lasts; // for what never stops

    // How far something has come: a line or a field that crosses the picture, and what
    // arrives from nearby.
    double in(double delay, double length = .8) const { return Pace::rush((time - delay) / length); }
    double near(double delay, double length = .8) const { return Pace::arrive((time - delay) / length); }
    double swing(double period, double shift = 0) const { // -1 to 1, forever
        return move == Still ? 0 : std::sin((seconds / period + shift) * 2 * std::numbers::pi);
    }
    const Shape &shape(const QString &text, const Face &face, double size, double width, int lines,
                       double align);
    const Shape &upright(const QString &text, const Face &face, double size, double height, int most);

    bool signs() const { return !opening.maker.isEmpty() || !opening.icon.isEmpty(); }
    // How wide the icon with the name is.
    double signWidth(double size);
    const Shape &maker(double size) {
        return shape(opening.maker, small, opening.icon.isEmpty() ? size * .62 : size * .46, 900, 1, 0);
    }
    // The icon of the maker with the name beside it. x is the side that align names.
    void sign(double x, double y, double align, double size, double delay = .75);
    // How round the corners of an icon of this width are.
    double corner(double wide) const {
        return opening.shape == Opening::Round  ? wide / 2
               : opening.shape == Opening::Soft ? wide * .18
                                                : 0;
    }
    // Light around the letters of a text.
    void halo(const Shape &text, QPointF at, const QColor &colour, double part);
    // The soft shadow of a box.
    void shade(const QRectF &box, double corner, double part);
    // The icon in its shape. It grows into place.
    void picture(QRectF box, double part, double opacity, bool ring = false);

    // Finds the size at which everything fits, and where each text goes.
    Placed place(const Column &c);
    void write(const Placed &placed);

    // Draws a text on its way to its place. Small ones have quieter ways.
    void write(const Shape &text, QPointF at, const QBrush &brush, double delay, bool title);
    void fill(const Shape &text, QPointF at, const QBrush &brush);

    // The first part of a line, from where it begins.
    void trace(const QPainterPath &path, const QColor &colour, double wide, double part);
    void line(QPointF from, QPointF to, const QColor &colour, double wide, double part);
    // A level line that grows from its middle.
    void rule(double x, double y, double length, const QColor &colour, double wide, double part) {
        p.fillRect(QRectF(x - length * part / 2, y - wide / 2, length * part, wide), colour);
    }
    void fillSquare(QPointF corner, double size, const QColor &colour) {
        p.fillRect(QRectF(corner, QSizeF(size, size)), colour);
    }
    void disc(QPointF centre, double radius, const QBrush &brush) {
        p.setPen(Qt::NoPen);
        p.setBrush(brush);
        p.drawEllipse(centre, radius, radius);
    }
    // What stands where an icon could be: a record with a note on it.
    void artwork(const QRectF &box, double part);

  private:
    // A gradient belongs to the whole text and not to a single letter.
    static QBrush along(QBrush brush, QPointF at) {
        brush.setTransform(QTransform::fromTranslate(at.x(), at.y()));
        return brush;
    }
    void blur(const Shape &text, QPointF at, const QBrush &brush, double since);

    TitleCard::Store &store;
    Column column;
    Face small = clear;
};
