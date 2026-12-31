#pragma once
#include "widgets.h"
#include <QAudioOutput>
#include <QMediaPlayer>

// Where a preview is in the video, and the sound that belongs there. The windows for the
// video and for Shorts have one each and draw the picture themselves.
class Player : public QObject {
  public:
    // The plan stays with the window. Its part between from and to is played.
    explicit Player(const Plan &);
    // Looks for the speakers on another thread. Windows needs half a second for that, and
    // the window should not have to wait for it.
    static void prepare();
    std::function<void()> jumped;           // to another place or onto another screen
    std::function<void(bool redraw)> ran;   // on for a moment, maybe with the same picture
    std::function<void()> switched = [] {}; // on or off
    std::function<void(const QString &)> failed;

    void load(Data); // the score with its sound, or nothing
    int pos = 0;     // in ms of the whole video
    bool playing() const { return on; }
    void toggle();
    void pause();
    void seek(int ms);
    void playFrom(int ms);    // whether it was playing or not
    void scrub(bool begin);   // silent while the pointer drags the position
    void step(int direction); // to another screen
    void stepMeasure(int direction);
    void stepFrame(int direction);
    // Space, and the arrow keys alone, with Shift or with Ctrl. Whether it was one of them.
    bool press(const QKeyEvent &);
    void setVolume(int percent);

  private:
    void silence();
    void run();
    void syncSound();
    void tick();
    bool loading() const { return media.mediaStatus() == QMediaPlayer::LoadingMedia; }

    const Plan &plan;
    Data data;
    QString file; // in the player
    QMediaPlayer media;
    std::unique_ptr<QAudioOutput> audio; // there from the first sound on
    int volume = 100;
    QTimer timer;
    QElapsedTimer clock, sent; // since the start, and since the sound was told where to go
    int startPos = 0;
    bool on = false, sounding = false, scrubbing = false;
    bool moved = false;   // the sound does not know the new place yet
    bool arrived = false; // the sound is where it was sent
};

// The buttons for it: other screens, playing and the volume.
class PlayBar : public QWidget {
  public:
    explicit PlayBar(Player &);
    // After a change of the state, of the colours or of the volume in another window
    void refresh();

  private:
    void showVolume();
    Player &player;
    QPushButton *back, *next, *mute;
    PlayButton *play = new PlayButton;
    Slider *volume = new Slider;
    int loud = 100; // before muting
};
