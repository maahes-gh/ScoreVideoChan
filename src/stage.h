#pragma once
#include "parts.h"
#include "thumbnail.h"
#include <QPainterPath>

// A colour that can be mixed without getting darker or grey on the way
struct Lab {
    double light = 0, a = 0, b = 0;
};
Lab labOf(QRgb);
QColor colourFrom(const Lab &);

// A background for the score: a net of colours that is bent like cloth.
struct Gradient {
    static constexpr int columns = 5, rows = 4;
    const char *japanese, *inEnglish;
    bool dark;                            // light notes on it
    std::array<QRgb, columns * rows> net; // row by row
    double bend, folds;                   // how far the net is pulled about, how clear its folds are
    int seed;                             // where the folds are
    QImage draw(QSize) const;
    // Pale ones and dark ones, each by the hue they have on the whole
    static constexpr int groups = 12;
    int group() const;
    static QString nameOf(int group);
};
const QList<Gradient> &gradients();

// What the music does to the ground: more or less light, degrees on the colour wheel, and
// a trace of colour for a grey one.
struct Mood {
    double light = 0, turn = 0, tint = 0;
    bool operator==(const Mood &) const = default;
};
// What lies behind the score, in the size of the picture.
struct Ground {
    QImage image;
    Tone tone;
    QColor accent; // the colour of its light
    QColor mean;   // of all its colours, the same in every size
};
Ground groundOf(const Backdrop &, QSize);
// An image in another size, blurred by some of its new pixels, under a veil of a colour.
QImage softened(const QImage &, QSize, double softness, const QColor &, double veil);

// Grey has no hue that could turn with the key, so it takes a trace of this one first.
constexpr double hueOfGrey = 255;
double greyness(const QColor &); // 1 for grey, 0 for what has a colour of its own
// How far the key of the music has turned the colours, in degrees.
double turnAt(const Music &, int scoreMs);
// How much sounds at a time, from 0 to 1. It swells and goes slowly, and low notes count more.
class Breath {
  public:
    explicit Breath(const QList<Note> &);
    double at(double ms) const;
    static QList<float> swells(const QList<Note> &); // before they are compared with each other
    static constexpr int step = 20;                  // ms between two values
    static constexpr double comes = .15, goes = .45, around = 1.5; // seconds

  private:
    QList<float> values;
};
// The mood at a time of the score, and what it makes of the upper rows of a ground. The sound is
// what Breath tells.
Mood moodOf(const Music &, const Backdrop &, bool dark, int scoreMs, double sound = 0);
void follow(QImage &, const QColor &mean, const Mood &, int rows);

// Prints a score, black on white, onto a picture between two rows. On a dark
// ground black and white change places, and all other colours keep their hue. Images
// in the score stay as they are. Nothing happens without a score.
void print(QImage &picture, const Sheet &score, const Tone &, int from, int to);

// The colours of the light that can be chosen. The first one is automatic, and the last one
// makes a split-complementary scheme with the background.
struct Glow {
    const char *japanese, *inEnglish;
    double chroma, hue;
};
extern const std::array<Glow, Piano::colours> glows;
namespace Glows {
enum { Automatic = 0, White = 1, Gold = 2, Orange = 3, PaleOrange = 10, Beside = Piano::colours - 1 };
}
// The colour of a light with this index for the accent of a background. The hands have hues
// of their own, and the first one is the most important.
Tint glowOf(int colour, const QColor &accent, int hand = 0);

// The place of a key across a picture.
struct KeyPlace {
    double middle, width;
    bool black;
};
// How wide and high a picture with a piano is, in its own pixels, and which keys it shows. The
// usual one has all of them. Keys that are left out have a place beyond its sides.
struct Room {
    double wide = 1920, high = 1080;
    int lowest = Note::lowest, highest = Note::highest; // both are white
    static bool black(int key);
    int whites() const;                              // between those two
    double white() const { return wide / whites(); } // how wide one is
    std::array<KeyPlace, 88> places() const;
    bool shows(int key) const { return key >= lowest && key <= highest; }
    bool operator==(const Room &) const = default;
};

// The piano at the lower edge with the light, the sparks and the smoke of its notes.
// Everything follows from the time alone, so every frame can be drawn by itself.
class Keyboard {
  public:
    // Paints the keys at rest onto the ground, and a shade above them that lets
    // light be seen on a pale one.
    Keyboard(const Piano &, const QList<Note> &, Ground &, const Room & = {});
    // Paints one moment onto a picture, which shows the score in front of the one behind it:
    // the light falls between them. Its colour is turned by some degrees.
    void paint(QImage &, const QImage &behind, const Tone &, const Sheet &score, int ms, int scoreMs,
               double turn = 0);

  private:
    void mixColours(double turn);
    void darken(Ground &) const;
    void placeKeys();
    void paintKeys(Ground &) const;
    void paintSolid(Ground &);
    void settle(Ground &) const;
    void makePuffs();
    struct Key : KeyPlace {
        QPainterPath shape; // of what can be seen from above, held down if it has a height
    };
    struct Colour {
        float part[3];
    };
    struct Sounding {
        int index;          // in notes
        double since, over; // seconds since it began and since it ended, negative before
    };
    struct Held {
        double level = 0; // 1 while it is all the way down
        int hand = 0;
    };
    std::array<Held, 88> heldBy(const QList<Sounding> &) const;
    void press(QImage &, const std::array<Held, 88> &) const;
    void sink(const std::array<Held, 88> &);
    void illuminate(const QList<Sounding> &);
    const QVector<float> &raysOf(int key);
    double ringing(double since, double over) const;
    void shine(const QList<Sounding> &, double time);
    void smoke(const QList<Sounding> &, int first, int last); // in some rows of the haze
    void sparks(const QList<Sounding> &);
    void motes(double time);
    void spot(double x, double y, double radius, const Colour &, double strength);
    QList<Sounding> around(int ms) const;
    static Colour lightOf(const QColor &);
    double strength(const Note &) const; // of its light
    double height(const Note &) const;   // as a part of the usual one

    Piano piano;
    QList<Note> notes;
    Room room;
    double white; // the width of a white key
    int longest = 0;
    double unit;              // pixels of the picture in one of the room
    double bare;              // 0 with the usual bar of light, 1 without one
    int width, top, from, to; // the keys begin at top; light falls between from and to
    std::array<Key, 88> keys;
    QColor accent;        // of the ground
    double keyTurn = 0;   // degrees
    QList<QColor> paints; // of the pressed keys, by hand
    QList<Colour> lights;
    QVector<float> light; // red, green and blue of every pixel between from and to
    QVector<float> haze;  // the same for the smoke, with half as many pixels each way
    QVector<float> puffs; // pictures of smoke
    // Of keys with a height
    QImage surface; // how much light the white keys (red) and the black ones (green) send back
    std::array<QImage, 2> ends;          // its lowest rows, with the white keys at rest and held down
    std::array<bool, 88> sunk{};         // those that are held down in it
    std::array<QVector<float>, 88> rays; // how much of the light of a key gets to the others
    QVector<float> shone;                // what falls on the white keys at this moment
};
