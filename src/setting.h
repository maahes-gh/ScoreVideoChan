#pragma once
#include "visual.h"

// What lies behind the score of one act: the ground, the moving notes and the keys.
class Setting {
  public:
    // The ground without the keys and with them. Never null after prepare().
    std::unique_ptr<Ground> bare, ground;
    std::unique_ptr<Keyboard> keyboard;
    std::unique_ptr<Visualizer> visual;

    // The moving notes begin at this row of the room and end at the keys. Tells whether anything
    // is another one than before.
    bool prepare(const Assets &, QSize, const Edit &, double top, const Room & = {});
    // The ground follows the music. Tells whether it is another one.
    bool follow(const Music &, int scoreMs);

  private:
    Edit edit;
    double top = 0;
    Room room;
    QList<Note> source, notes; // as they were read, and with the times of the audio
    std::unique_ptr<Breath> breath;
    QImage rest; // the ground before the music changes it
    Mood mood;
};

// The same for a picture that stands upright: the keys that are played in these ms of the score
// across its whole width, and all of its height for the notes above them.
Room roomFor(const QList<Note> &, int from, int to, QSizeF);
Edit standing(Edit, const Room &);
