#pragma once
#include "bars.h"

// The notes as shapes that move above the keys, with or without a score.

struct VisualKind {
    const char *japanese, *inEnglish;
    const char *group, *groupInEnglish;
    const char *about, *aboutInEnglish;
    // Which of the settings say something about it
    enum Uses { Width = 1, Round = 2, Lead = 4, Surface = 8 };
    int uses;
};
// The first one is none. Projects store the index, so new ones go to the end.
const QList<VisualKind> &visuals();

// The place of a key across a picture that is 1920 wide.
struct KeyPlace {
    double middle, width;
    bool black;
};
const std::array<KeyPlace, 88> &keyPlaces();

// Everything follows from the time alone, so every frame can be drawn by itself.
class Visualizer {
  public:
    // It fills the rows from top to bottom, counted in a picture with 1080.
    Visualizer(const Visual &, const Piano &, const QList<Note> &, const Music &, const Ground &, int top,
               int bottom);
    // Paints one moment. The colours are turned by some degrees, and a share below 1 lets
    // everything fade.
    void paint(QImage &, int ms, double turn, double share);

  private:
    struct Paints { // of one hand
        QColor base, black, bright;
        QColor light;
    };
    struct Moment { // of one note
        int index;
        double since, over; // seconds since it began and since it ended, negative before
    };
    void mixColours(double turn);
    QList<Moment> between(double from, double to) const; // that sound in these ms
    const QImage &spotOf(int hand, double radius);
    void spot(double x, double y, double radius, int hand, double power);
    // An ellipse of a line, and a light that stands on the keys. Both touch only their own
    // pixels, which a painter would need several times as long for.
    void ring(QPointF middle, double across, double down, double line, QColor);
    void beam(double x, double wide, double tall, int hand, double power);
    void sparksOf(const Moment &, double x, double y);
    void glimmer(const Moment &, double x, double y, double width);
    void contact(const Moment &, double x, double y, double width);
    Bar barOf(const Moment &) const;
    void grid(double ms);
    void falling(double ms);
    void rising(double ms);
    void roll(double ms);
    void ripples(double ms);
    void stars(double ms);
    void constellation(double ms);
    void fireworks(double ms);
    void wheel(double ms);
    double lengthOf(double seconds) const; // of a bar
    double heightOf(int key) const;        // where a pitch is between the edges
    QColor lineColour(double strength) const;

    const Visual visual;
    const Piano piano;
    const QList<Note> notes;
    const QList<Music::Bar> bars;
    QList<int> ends; // for every note, the latest end of all up to it
    const QColor accent;
    const Tone tone;
    const double unit; // pixels of the picture in one of 1920
    const double top, bottom;
    const std::unique_ptr<BarPainter> works;            // for the bars and the sparks
    int lowest = Note::lowest, highest = Note::highest; // of the notes
    double keyTurn = 0;
    QList<Paints> paints; // by hand
    QHash<quint64, QImage> spots;
    QPainter *painter = nullptr; // during paint()
    const struct Rows *canvas = nullptr;
    int columns = 0;
};

// A small example for a list. It repeats after some time.
QImage showVisual(const Visual &, const Piano &, const Backdrop &, QSize, int ms);
inline constexpr int visualLoop = 6000;
