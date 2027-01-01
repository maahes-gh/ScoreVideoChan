#pragma once
#include "score.h"

// The description that goes with a video: facts about the piece and its chapters.
struct Chapter {
    static constexpr int ending = -3, title = -2, opening = -1;
    static constexpr int shortest = 10; // seconds, YouTube shows no chapters otherwise
    static constexpr int fewest = 3;
    int mark; // index of its rehearsal mark, or one of the above
    int seconds;
    QString name;
};
// What is the same for every piece.
struct CaptionStyle {
    bool facts = true, details = true, chapters = true;
    bool tidy = true; // no short chapters, such as the title at the start
    QString footer;
    int form = 0; // of the title, index in headingsOf()
    QString kind; // what the video is, as a part of the title
    static QString usualKind(bool printed) {
        return printed ? say("ピアノ楽譜", "Piano score") : say("ピアノMIDI", "Piano MIDI");
    }
    bool operator==(const CaptionStyle &) const = default;
};
// The facts that were entered, or those of the score.
Caption factsOf(const Assets &, const Caption &);
// All chapters that the part of the plan could have, with their names.
QList<Chapter> chaptersOf(const Assets &, const Plan &, const Caption &);
// Only those that are wanted, in the form YouTube asks for: the first one is at the start.
QList<Chapter> chosenChapters(const Assets &, const Plan &, const Caption &, bool tidy);
// Whether YouTube would show them: enough of them, and none too short.
bool showsChapters(const QList<Chapter> &, int seconds);
QString stampOf(int seconds);      // "1:05" or "1:02:03"
QString detailsOf(const Assets &); // key, tempo and time signature, in lines
QString captionOf(const Assets &, const Plan &, const Caption &, const CaptionStyle &);
// Titles for the video in all forms, which differ if the facts are all there.
QStringList headingsOf(const Assets &, const Caption &, const CaptionStyle &);
// The one that was written by hand, or that of the chosen form
QString headingOf(const Assets &, const Caption &, const CaptionStyle &);
constexpr int longestHeading = 100; // characters that YouTube takes
