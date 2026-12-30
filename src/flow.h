#pragma once
#include "score.h"
#include <QSemaphore>

// The score as one line, in the order in which it is played. The systems are joined where
// their staves are alike: the clefs in between go, and everything that belongs to a note
// appears when the music gets there. Lengths along the line are in spaces of a staff.
class Ribbon {
  public:
    // Made for the first call and shared by everyone who draws the same score.
    static std::shared_ptr<Ribbon> of(const Assets &);
    explicit Ribbon(const Assets &);
    ~Ribbon();

    // What every system needs above its first staff, and the staves with what is below them.
    struct Room {
        double above = 0, below = 0;
        double height() const { return above + below; }
    };
    static Room roomOf(const Assets &);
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

  private:
    struct Raster;
    struct Part;
    struct Piece {
        int system;
        double from, to; // on the page
        double at;       // on the line
        QVector<float> times;
    };
    double headerOf(int system) const;
    void placeSystems();
    void placePieces();
    void placeTimes();
    void smoothCamera();
    double level(int system, double y) const; // moves a place on a page to the usual staves
    double leftOf(const View &, int place, int ms, double wide) const;
    Part partOf(const Piece &, double left, double wide, double scale, const View &, const Flow &,
                int ms);
    struct Look;
    static void gather(QImage &notes, const QList<Part> &, double top, double ratio, const Look &,
                       QVector<float> &glow);
    std::shared_ptr<const Raster> rasterOf(int system, double scale);
    std::shared_ptr<Raster> make(int system, double scale);
    QHash<int, double> soundsOf(int system, const QList<const Drawn *> &) const;

    const Assets &data;
    Room room;
    QList<QList<double>> staves;           // of every system, tops and bottoms from its first line
    QHash<qsizetype, QList<double>> usual; // the most common ones by their number
    QList<QList<double>> spots;            // of every system, where its notes are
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
