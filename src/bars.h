#pragma once
#include "stage.h"

// The bars of the visualizer as things with a surface: each pixel gets its light from the
// shape of the bar, from a texture and from how hot it is, and what shines is blurred into a
// bloom. Where the ideas come from is told in bars.cpp.

// Of what the bars can be made. Projects store the index, so new ones go to the end.
struct Finish {
    enum Kind { Automatic, Satin, Light, Glass, Metal, Wash };
    const char *japanese, *inEnglish;
    const char *about, *aboutInEnglish;
    bool glossy = true; // it reflects
};
const QList<Finish> &finishes();

// Everything is counted in a picture that is 1920 wide.
// Where something ends for the eye, and over which length it grows faint before that
struct Limit {
    double at = 0, soft = 0;
    int side = 0; // 1 if it is seen behind the place, -1 before it, 0 everywhere
    double share(double place) const {
        const double inside = (place - at) * side;
        if (side == 0 || inside >= soft)
            return 1;
        const double part = inside <= 0 ? 0 : inside / soft;
        return part * part * (3 - 2 * part);
    }
};
struct Bar {
    QRectF box;
    bool flat = false;  // it runs from side to side
    double contact = 0; // where along it the note is struck
    double tip = 0;     // where along it the texture begins, which moves with the bar
    int hand = 0;
    bool black = false; // for a black key
    double clear = 1;
    double since = -1; // seconds since it was struck, negative before
    double held = 0;   // 1 while it sounds
    double eaten = 0;  // the part that has dissolved
    double loud = 1;
    int seed = 0;
    Limit limit; // along it
};
// A grain of light that leaves a streak
struct Spark {
    QPointF at, streak;
    double size = 1, power = 1;
    int hand = 0;
    bool flare = false; // brightest where the streak begins, not at its head
};

class BarPainter {
  public:
    struct Look { // parts of the usual strength, but the corners go from 0 to 1
        Finish::Kind kind;
        double corners, glow;
        double pattern = 1, gloss = 1;
    };
    BarPainter(const Look &, const Tone &, double unit);
    void mixColours(const QList<Tint> &ofHands, const QList<double> &darker);
    // Paints them in their order into the rows from upper to lower, and empties both lists.
    void paint(QImage &, int upper, int lower, double seconds);
    QList<Bar> bars;
    QList<Spark> sparks;

  private:
    struct Colour {
        float part[3];
    };
    static constexpr int shades = 128;
    struct Paint { // of one hand, from its darkest shade to white
        std::array<Colour, shades + 1> white, black;
        Colour light, swallowed; // what it sends out, and what it takes from white paper
        Colour sent;             // that of the two which can be seen around it on this ground
    };
    struct Spot; // of a bar, where its surface is
    struct Canvas;
    template <Finish::Kind> void surface(const Bar &, const Canvas &, int first, int last) const;
    void grain(const Spark &, const Canvas &, int first, int last) const;
    void cast(QImage &, int upper, int lower);
    void bloom(QImage &, int upper, int lower);

    const Look look;
    const Tone tone;
    const double unit;
    const int coarse; // pixels in one of the blurred pictures
    QList<Paint> paints;
    // Blurred pictures with fewer pixels: what shines, two widths of it and a shadow
    int wide = 0, high = 0;
    QVector<float> source, narrow, broad, shadow;
};
