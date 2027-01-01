#pragma once
#include "finale.h"
#include "setting.h"

// What can be around the video of a Short and behind its texts. Projects store the index,
// so new ones go to the end.
namespace Rims {
enum Rim { None, Line, White, Offset, Twice, Corners, Halo };
}
namespace Decors {
enum Decor { None, Rule, Marker, Stripe, Border, DoubleBorder, Disc, Rings, Staff, Shapes, Slope, Field };
}
const QList<Motion> &rims();
const QList<Motion> &decors();

// Draws upright videos and keeps the parts that take time.
struct Colours; // see board.h

class Upright {
  public:
    static constexpr int margin = 60, gap = 64; // beside the texts, and between them and the video
    // The parts are those of a thumbnail, with the video instead of the character.
    using Spots = Thumbnail::Spots;

    // Everything is laid out in the usual size and drawn with more pixels, 2 for 4K.
    explicit Upright(const Assets &, int fine = 1);
    ~Upright();
    QImage frame(const Plan &, const Shorts &, int ms);
    const Spots &spots() const { return found; } // in the last picture

  private:
    // What the colours of a picture follow from
    struct Light {
        bool dark;
        QColor ink, paper, accent;
        int colour; // chosen for the title of the video, see glows, 0 is that accent
        bool operator==(const Light &) const = default;
        Tone tone() const { return {dark, ink, paper, ink, {.5, 0}}; }
        Colours colours(int chosen) const;
    };
    // What lies around the video while it shows one act
    struct Around {
        int act = -1;
        QRectF place; // of the video
        QImage ground, under, shapes, texts;
        Spots spots{};
        QList<QRectF> lines; // of the title
        qint64 source = 0;   // of the ground
        Shorts used, written, decorated;
        QRectF writtenAt, decoratedAt;
        Backdrop usedBehind;
        QColor usedPaper;
        Light writtenIn{}, decoratedIn{};
        std::unique_ptr<Setting> setting; // of the moving notes if they have the whole height
    };
    // What is seen at one moment
    struct Now {
        int ms, index;
        Change change;
    };
    QImage compose(const QImage &video, const Plan &, int act, const Shorts &, const Now &);
    QImage flow(const Plan &, const Shorts &, const Now &);
    Light lightOf(const Plan &, int act, const Shorts &) const;
    void prepareTexts(const Shorts &, const Light &);
    void prepareGround(const QImage &video, const Backdrop &, const Shorts &, const QColor &paper);
    void prepareUnder(const Shorts &, const Light &);
    void decorate(QPainter &, const Shorts &, const Light &);
    void paintRim(QPainter &, const Shorts &, const Light &) const;
    QImage finale(const Plan &, const Shorts &, int ms);
    const QImage &poster(const Plan &);

    const Assets &data;
    const int fine;
    const QSize size = Shorts::size * fine;
    Renderer renderer;
    std::unique_ptr<TitleCard::Store> store;
    std::array<Around, 2> arounds; // of now and of the act before or behind it
    Around *on = &arounds[0];
    QImage last;      // the whole picture
    qint64 shown = 0; // the video in it
    Shorts shownWith;
    Spots found{};

    // For the last card: the end of the video before it, what lies behind the card and the
    // thumbnail of the whole video
    struct Leaving {
        QImage image;
        Edit edit;
        Shorts shorts;
        int ms = -1;
    } leaving;
    struct Behind {
        Backdrop drop;
        std::unique_ptr<Ground> ground;
    } behind;
    QImage cover;
    Cover coverOf;
    std::unique_ptr<Thumbnail> thumbnail;
};
