#pragma once
#include "bars.h"
#include <QCache>

// The notes as shapes that move above the keys, with or without a score.

struct VisualKind {
    const char *japanese, *inEnglish;
    const char *group, *groupInEnglish;
    const char *about, *aboutInEnglish;
    // Which of the settings say something about it
    enum Uses {
        Width = 1,
        Round = 2,
        Lead = 4, // something runs through the picture, and so do the measures
        Surface = 8,
        Clear = 16,
        Strike = 32, // it vanishes where it is struck, and that can be higher up
        Reach = 64,  // it goes on after that, but not always to the end
        Now = 128    // it runs sideways, past a place that can be moved
    };
    int uses;
};
// The first one is none. Projects store the index, so new ones go to the end.
const QList<VisualKind> &visuals();
namespace Visuals {
enum {
    None,
    Falling,
    Glowing,
    Outlined,
    Rising,
    Roll,
    Ripples,
    Stars,
    Constellation,
    Fireworks,
    Circle,
    Mirrored,
    Petals,
    Ribbons
};
}
// What its bars are made of: the chosen one, or what goes with the kind and the ground
Finish::Kind finishOf(const Visual &, bool dark);

// Whether there can be a line where the notes sound. Over a score it would look like the place
// that is played, and the water has its shore.
bool hasRule(const Visual &);

// Everything follows from the time alone, so every frame can be drawn by itself.
class Visualizer {
  public:
    // It fills the rows of the room from top to bottom.
    Visualizer(const Visual &, const Piano &, const QList<Note> &, const Music &, const Ground &, int top,
               int bottom, const Room & = {});
    // Paints one moment. The colours are turned by some degrees, and a share below 1 lets
    // everything fade.
    void paint(QImage &, int ms, double turn, double share);

  private:
    struct Paints { // of one hand
        QColor base, black, bright;
        QColor light;
        QColor pale; // where the light falls on it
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
    double lineOf(const Music::Bar &, double ms) const;      // where a measure begins in the picture
    std::pair<double, double> shown(double ms) const;        // the ms that can be seen
    void nameBar(const Bar &, double whole, double visible); // remembers it for write()
    void write(QImage &, double ms);                         // the numbers and the names, over the bars
    // Letters with a soft rim, so that they can be read on anything
    const QImage &label(const QString &, double size, const QFont &, const QColor &ink,
                        const QColor &rim);
    void falling(double ms);
    void rising(double ms);
    void roll(double ms);
    void ripples(double ms);
    void stars(double ms);
    void constellation(double ms);
    void fireworks(double ms);
    void wheel(double ms);
    void water(double ms);
    void reflect(QImage &, const QImage &before, double seconds) const;
    void petals(double ms);
    void scatter(); // paints them
    void ribbons(double ms);
    const KeyPlace &placeOf(const Note &note) const { return places[size_t(note.key - Note::lowest)]; }
    double lengthOf(double seconds) const; // of a bar
    double heightOf(int key) const;        // where a pitch is between the edges
    QColor lineColour(int percent, double strength) const;

    const Visual visual;
    const Piano piano;
    const QList<Note> notes;
    const QList<Music::Bar> bars;
    const QList<Music::Key> signatures;
    QList<int> ends; // for every note, the latest end of all up to it
    const QColor accent;
    const Tone tone;
    const Room room;
    const std::array<KeyPlace, 88> places;
    const double unit; // pixels of the picture in one of the room
    const double top, bottom;
    const double floor;   // where the bars would arrive at the lowest, above the water if there is some
    const double edge;    // and where they do
    const double present; // where those sound that run sideways
    const Limit limit;    // where all of them vanish
    const std::unique_ptr<BarPainter> works;            // for the bars and the sparks
    int lowest = Note::lowest, highest = Note::highest; // of the notes
    double keyTurn = 0;
    QList<Paints> paints; // by hand
    QHash<quint64, QImage> spots;
    QCache<QString, QImage> labels{200};
    QHash<QString, double> widths; // of the names, for letters of one pixel
    struct Tag {                   // the name of a bar
        QPointF at;
        int index;
        double room, size, clear; // how wide it can be
    };
    QList<Tag> tags; // during paint()
    struct Thread {  // what a ribbon follows: a pitch at a time
        double ms, key, loud, end;
        double slope = 0; // of the curve, in keys for a ms
    };
    QList<QPair<int, QList<Thread>>> threads; // with their hand
    struct Petal {
        QPointF at;
        double size, angle, turned;
        int hand;
        double clear;
        bool round = false; // no petal, but what is in the middle of them
    };
    QList<Petal> loose; // during paint()
    void makeThreads();
    QPainter *painter = nullptr; // during paint()
    const struct Rows *canvas = nullptr;
    int columns = 0, upper = 0, lower = 0; // of the picture, and its rows from the top to the bottom
};

// A small example for a list. It repeats after some time.
QImage showVisual(const Visual &, const Piano &, const Backdrop &, QSize, int ms);
inline constexpr int visualLoop = 6000;
