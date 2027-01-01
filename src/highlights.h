#pragma once
#include "score.h"

// Finds the parts of a piece that suit a Short: 15 to 60 seconds from one measure to another with
// many and loud notes, best from a rehearsal mark on.
class Highlights {
  public:
    static constexpr int shortest = 15000, longest = 60000, usual = 30000; // ms
    struct Part {
        int first, end; // indexes of measures
        int from, to;   // ms of the score
        double worth;
        QString mark;            // the one that it begins with, may be empty
        bool loud, dense, rises; // more so than the rest of the piece or than what is before it
    };
    Highlights(const Music &, const QList<Note> &, int duration);
    // The best ones that do not overlap, up to this number, beginning with the best one.
    QList<Part> best(int most = 3) const;
    // That of the measures from one up to another, or nothing if it is too short or too long.
    std::optional<Part> part(int first, int end) const;
    int bars() const { return int(starts.size()) - 1; }

  private:
    double mean(const QList<double> &sums, int first, int end) const;
    QList<int> starts;            // of the measures in ms, and the end of the last one
    QList<double> forces, crowds; // sums up to every measure, weighted with its length
    QHash<int, QString> marks;    // by the measure
};
