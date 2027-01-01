#pragma once
#include "score.h"
#include <QSemaphore>

// Draws the score so that everything that belongs to a note appears when the music gets there:
// as one line, in the order in which it is played, or on its pages. In a line the systems are
// joined where their staves are alike, and the clefs in between go. Lengths along the line are
// in spaces of a staff.
class Ribbon {
  public:
    enum Kind { Running, Paged };
    // Made for the first call and shared by everyone who draws the same score.
    static std::shared_ptr<Ribbon> of(const Assets &, Kind = Running);
    Ribbon(const Assets &, Kind);
    ~Ribbon();

    // What every system needs above its first staff, and the staves with what is below them.
    struct Room {
        double above = 0, below = 0;
        double height() const { return above + below; }
    };
    static Room roomOf(const Assets &); // in a line
    // Pixels for one space at 100%, in a picture that is 1920 wide.
    static double usualScale(const Room &, double height);

    double length() const { return reach; }
    double placeAt(double ms) const; // where the music is
    double timeAt(double place) const;
    double cameraAt(double ms) const; // the same without its little jumps
    // Draws the score on white, and the light on a layer of its own.
    struct View {
        double scale;  // pixels of the picture for one space
        double centre; // the row for the middle of the room, in pixels of the picture
        double shift;  // by hand, to the right
        double margin; // that stays free at both ends
        QColor light;  // around the notes
        QColor tint;   // of the notes themselves, as it looks in the picture
        bool dark;
    };
    void draw(Sheet &, const View &, const Flow &, int ms);
    // The same for systems on a screen: a run and the upper left corner of its system, in
    // pixels of the picture. Only the scale and the colours of the view count.
    struct Placed {
        int run;
        QPointF at;
    };
    void draw(Sheet &, const View &, const Flow &, const QList<Placed> &, int ms);

  private:
    struct Raster;
    struct Part;
    struct Piece {
        int system, run;
        double from, to;      // on the page
        double at;            // on the line
        QVector<float> times; // from "lead" spaces before it on
    };
    Room roomOf(int system) const;
    int ticksOf(int system) const;
    double headerOf(int system) const;
    void placeSystems();
    void placePieces();
    void placeTimes();
    void smoothCamera();
    double level(int system, double y) const; // moves a place on a page to the usual staves
    double leftOf(const View &, int place, int ms, double wide) const;
    Part partOf(const Piece &, double left, double wide, double scale, const View &, const Flow &,
                int ms);
    Part partOf(const Placed &, int width, double scale, const View &, const Flow &, int ms);
    void spreadColumns(Part &, int width, double ratio) const;
    struct Look;
    static Look lookOf(const View &, const Flow &);
    static void gather(QImage &notes, const QList<Part> &, double ratio, const Look &,
                       QVector<float> &glow);
    void finish(Sheet &, const QList<Part> &, double ratio, const View &, const Flow &, const Look &);
    void prepare(int system, double scale);
    std::shared_ptr<const Raster> rasterOf(int system, double scale);
    std::shared_ptr<Raster> make(int system, double scale);
    QHash<int, double> soundsOf(int system, const QList<const Drawn *> &) const;

    const Engraving &data;
    const QList<Music::Bar> &bars;
    const QList<Run> &runs;
    const int duration;
    const Kind kind;
    Room room;
    QList<QList<double>> staves;           // of every system, tops and bottoms from its first line
    QHash<qsizetype, QList<double>> usual; // the most common ones by their number
    QList<QList<double>> spots;            // of every system, where the notes of its line are
    QList<Piece> pieces;
    QSet<int> cut;         // systems that follow another one without their clefs
    QList<QPointF> points; // ms and place, both only grow
    double reach = 0;
    QVector<float> camera;    // every "beat" ms
    std::mutex guard, making; // of the list below, and of the documents
    QCache<int, QSvgRenderer> documents{4};
    struct Kept {
        int system;
        double scale;
        std::shared_ptr<const Raster> raster;
    };
    QList<Kept> kept;   // the last one was used last
    QSemaphore idle{1}; // whether nobody makes the next one
};
