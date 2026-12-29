#pragma once
#include "stage.h"

// The title at the start of the video in a design of the program: its words, a picture of
// its maker and a few shapes, all of which move into place.

struct Design {
    const char *japanese, *inEnglish;
    const char *about, *aboutInEnglish;
    const char *group, *groupInEnglish;
};
const QList<Design> &designs(); // projects store the index, so new ones go to the end
struct Motion {
    const char *japanese, *inEnglish;
};
const QList<Motion> &motions(); // the same

// The words that were entered, or those of the score.
Opening wordsOf(const Assets &, const Opening &);

// Draws such a title and keeps the parts that take time.
class TitleCard {
  public:
    TitleCard();
    ~TitleCard();
    struct Moment {
        double seconds; // since the title began
        double lasts;   // the title as a whole, in seconds
        int stage;      // height of the part above the piano, in pixels of a picture with 1080
        int zoom = 100;
    };
    // The painter counts in pixels of a picture that is 1920 wide. The opening has to have
    // its words already. Throws if its icon cannot be read.
    void paint(QPainter &, const Opening &, const Moment &, const Tone &, const QColor &accent);
    // The end card, with the name and the icon of the title. It fills in its usual words.
    void paint(QPainter &, const Ending &, const Opening &maker, const Moment &, const Tone &,
               const QColor &accent);
    // When everything stands still, in ms from the beginning. Some designs never do.
    static int settled(const Opening &, int lasts);
    static int settled(const Ending &, int lasts);
    static constexpr int never = INT_MAX;
    // A moment for a picture of it, when everything is there.
    static int complete(const Opening &, int lasts);
    static int complete(const Ending &, int lasts);

    struct Store;

  private:
    Store &prepared(); // for the next picture
    std::unique_ptr<Store> store;
};

// The video starts blank and with a title that is still coming in. While it is not being
// played, its beginning shows the complete title instead. Returns the time to draw.
int stillAt(Plan &, int ms);
