#pragma once
#include "thumbnail.h"

// Draws upright videos and keeps the parts that take time.
class Upright {
  public:
    static constexpr int margin = 60, gap = 64; // beside the texts, and between them and the video
    // The parts are those of a thumbnail, with the video instead of the character.
    using Spots = Thumbnail::Spots;

    explicit Upright(const Assets &);
    QImage frame(const Plan &, const Shorts &, int ms);
    const Spots &spots() const { return found; } // in the last picture

  private:
    void prepareTexts(const Shorts &, bool dark, const QColor &paper);
    void prepareGround(const QImage &video, const Shorts &, const QColor &paper);
    Renderer renderer;
    QImage ground, texts, last; // last is the whole picture
    qint64 shown = 0;           // the video in it
    Shorts shownWith;
    qint64 source = 0; // of the ground
    Shorts used, written;
    QColor usedPaper, writtenPaper;
    Spots found{};
};
