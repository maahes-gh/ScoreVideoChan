#pragma once
#include "thumbnail.h"
#include <QPainterPath>

// A background for the score: a net of colours that is bent like cloth.
struct Gradient {
    static constexpr int columns = 5, rows = 4;
    const char *japanese, *inEnglish;
    bool dark;                            // light notes on it
    std::array<QRgb, columns * rows> net; // row by row
    double bend, folds;                   // how far the net is pulled about, how clear its folds are
    int seed;                             // where the folds are
    QImage draw(QSize) const;
};
const QList<Gradient> &gradients();

// What lies behind the score, in the size of the picture.
struct Ground {
    QImage image;
    Tone tone;
    QColor accent; // the colour of its light
};
Ground groundOf(const Backdrop &, QSize);

// Prints a score, black on white, onto a picture between two rows. On a dark
// ground black and white change places, and all other colours keep their hue. Images
// in the score stay as they are.
void print(QImage &picture, const Sheet &score, const Tone &, int from, int to);

// The colours of the light that can be chosen. The first one is automatic.
struct Glow {
    const char *japanese, *inEnglish;
    double chroma, hue;
};
extern const std::array<Glow, Piano::colours> glows;

// The piano at the lower edge with the light, the sparks and the smoke of its notes.
// Everything follows from the time alone, so every frame can be drawn by itself.
class Keyboard {
  public:
    // Paints the keys at rest onto the ground, and a shade above them that lets
    // light be seen on a pale one.
    Keyboard(const Piano &, const QList<Note> &, Ground &);
    // Paints one moment onto the ground with the printed score.
    void paint(QImage &, const Ground &, const Sheet &score, int ms, int scoreMs);

  private:
    void mixColours(const Ground &);
    void darken(Ground &) const;
    void placeKeys();
    void paintKeys(Ground &) const;
    void settle(Ground &) const;
    void makePuffs();
    struct Key {
        QPainterPath shape;
        double middle, width;
        bool black;
    };
    struct Colour {
        float part[3];
    };
    struct Sounding {
        int index;          // in notes
        double since, over; // seconds since it began and since it ended, negative before
    };
    void press(QImage &, const QList<Sounding> &) const;
    void shine(const QList<Sounding> &, double time);
    void smoke(const QList<Sounding> &);
    void sparks(const QList<Sounding> &);
    void motes(double time);
    void spot(double x, double y, double radius, const Colour &, double strength);
    QList<Sounding> around(int ms) const;
    static Colour lightOf(const QColor &);

    Piano piano;
    QList<Note> notes;
    int longest = 0;
    double unit;              // pixels of the picture in one of 1920
    double bare;              // 0 with the usual bar of light, 1 without one
    int width, top, from, to; // the keys begin at top; light falls between from and to
    std::array<Key, 88> keys;
    QList<QColor> paints; // of the pressed keys, by hand
    QList<Colour> lights;
    QVector<float> light; // red, green and blue of every pixel between from and to
    QVector<float> haze;  // the same for the smoke, with half as many pixels each way
    QVector<float> puffs; // pictures of smoke
};
