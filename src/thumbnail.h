#pragma once
#include "score.h"

// Lightness 0-1, chroma and hue in degrees as the eye sees them (OKLCH).
struct Tint {
    double light, chroma, hue;
};
Tint tintOf(const QColor &);
QColor colourOf(Tint); // with less chroma if a screen cannot show it
// The colour at a place in Oklab, nothing if a screen cannot show it and "always" is off.
std::optional<QColor> shownAs(double light, double a, double b, bool always = false);
// The same colour as a pixel, for whoever needs very many of them.
std::optional<QRgb> pixelOf(double light, double a, double b);

// What is painted over the colours of a background.
enum class Motif {
    None,
    Moon,
    Stars,
    Lights,
    Sunbeams,
    Watercolour,
    Washi,
    Waves,
    Dots,
    Halftone,
    Stripes,
    Glass,
    Curtain,
    Grid,
    Snow,
    // Quiet ones, see paintScenery
    Window,
    Leaves,
    Ribbon,
    Hills,
    Shapes,
    Paper,
    Keys,
    Strings,
    Record,
    Sunset,
    Lamp,
    Tube,
    Projector,
    Wash,
    Line,
    Petals,
    Rays,
    Arcs,
    Disc,
    Slats,
    Rings,
    Steam,
    Clouds,
    Woods,
    Shore,
    Ripples,
    Flakes,
    Constellation,
    // see vignettes.cpp
    Swell,
    Shell,
    Bamboo,
    Lavender,
    Citrus,
    Beads,
    Plum,
    Fluff,
    Sprouts,
    Hydrangea,
    Chime,
    Summer,
    Cosmos,
    Maple,
    Pampas,
    Crystals,
    Ornaments,
    Lake,
    Meadow,
    Town,
    Rainbow,
    Comb,
    Guitar,
    Pixels,
    Swirl,
    Storybook,
    Letter,
    Frame,
    Books,
    Clock,
    Balloons,
    Skyline,
    Depths,
    Fireflies,
    Fireworks,
    Veil,
    Candle,
    Planet,
    // see abstracts.cpp
    Eclipse,
    Contours,
    Threads,
    Bars,
    Panes,
    Mosaic,
    Moonpath,
    Lanterns,
    Facets,
    Horizon,
    Bubbles,
    Spots,
    Steps,
    Comet,
    Stream,
    Level,
    Curve
};
// A background made of colours that flow into each other.
struct Mesh {
    struct Point {
        int x, y; // hundredths of the picture
        QRgb colour;
    };
    const char *japanese, *inEnglish;
    bool dark; // light notes and text on it
    QList<Point> points;
    Motif motif = Motif::None;
    QList<QRgb> paints = {}; // for the motif
    QImage draw(QSize) const;
};
const QList<Mesh> &meshes();
// Colours that go with those of a character. The names are those of the classic
// harmonies on the colour wheel. Cover::mesh holds one of them instead of an index.
enum Scheme { Complement = -1, SplitComplement = -2, Analogous = -3 };
// A dark background for a light character and the other way round.
Mesh matching(const QImage &figure, int scheme);

// What the other parts of a picture take from its background.
struct Tone {
    bool dark;
    QColor ink, paper; // of the letters and of the glow behind them
    QColor shade;      // of a shadow, darkens what is below it
    QPointF light;     // where the light comes from, in parts of the picture
};
Tone toneOf(const QImage &background, bool dark);

// The first of the consecutive systems with the most notes, accidentals and beams.
int busiest(const Assets &, int count = 4);
// Reads the image of a character without its transparent border.
QImage readFigure(const QString &);
// The default fonts of the thumbnail.
extern const QString japaneseFont, latinFont;

// With the texts of the score, unless others were entered.
Cover wordsOf(const Assets &, Cover);

// Draws thumbnails and keeps the parts that take time.
class Thumbnail {
  public:
    static constexpr QSize size{1280, 720};
    static constexpr int margin = 64;             // 5 percent
    static constexpr int between = 30;            // the texts, if they are automatic
    static constexpr int figureCentre = 70;       // percent, where a character usually stands
    enum Part { Title, Subtitle, Figure, Parts }; // the texts lie above the figure
    struct Spot {
        QRectF area;               // null for what is not there
        int zoom;                  // less than wanted if a text would not fit
        int align = Cover::Centre; // the side that stays when the size changes
    };
    using Spots = std::array<Spot, Parts>;

    explicit Thumbnail(const Assets &);
    QImage draw(const Cover &);
    const Spots &spots() const { return found; } // in the last picture
    // Small pictures of the backgrounds that match the character, in the order of
    // Scheme. They are null without one.
    using Samples = std::array<QImage, 3>;
    const Samples &matches() const { return samples; }

  private:
    void prepare(const Cover &);
    void blurNotes(int blur);
    const Assets &data;
    Renderer renderer;
    QImage notes, background, figure;
    QImage sharpNotes, softNotes; // blurred a little and a lot, in the colour of the ink
    QRgb notesInk = 0;
    int notesBlur = -1;
    QString figurePath, backgroundPath;
    int notesFirst = -1, notesTilt = 0, meshIndex = 0;
    Tone tone{};
    Spots found{};
    Samples samples;
};

// Reads an image so that it fills a picture. The rest is cut off evenly.
QImage readBackground(const QString &, QSize = Thumbnail::size);
// Reads one that may be transparent, as it is.
QImage readOverlay(const QString &);

// A line that a dragged box may stop at, in tenths of a percent of the picture.
struct Guide {
    int at;
    enum { Low = 1, Middle = 2, High = 4, Any = 7 };
    int sides = Any; // of the box
};
struct Snap {
    int at;        // the place of the side of the box, in tenths of a percent
    int side;      // 0 low, 1 middle, 2 high
    int line = -1; // the guide it stopped at
};
// Finds the guide that is nearest to one side of a box, at most reach away. The
// box keeps its side if there is none.
Snap snapTo(const QList<Guide> &, double low, double length, int side, double reach);
