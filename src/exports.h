#pragma once
#include "widgets.h"

// Writes videos in the background, one of each kind at the same time. A small card for each
// lies over the lower right corner of the window: how far it is, and afterwards where the
// file is. It takes no room from the others. Hiding a card does not stop the video.
class Exports : public QWidget {
  public:
    enum Kind { Usual, Upright, Kinds };
    struct Order {
        Kind kind;
        Data data;
        Plan plan;
        std::optional<Shorts> shorts;
        QString ffmpeg, dest;
        bool card = false; // see Film
    };
    explicit Exports(QWidget *window);
    ~Exports() override;
    void start(const Order &);
    bool running(Kind kind) const { return jobs[kind] && jobs[kind]->running; }
    bool running() const { return running(Usual) || running(Upright); }
    bool writes(const QString &file) const; // now
    void cancel();                          // all of them
    void reveal();                          // the hidden cards
    int hiddenPercent() const;              // of what runs behind hidden cards, or -1
    std::function<void()> changed;          // one began or ended
    std::function<void()> moved;            // hiddenPercent() may be another one
    std::function<void(const QString &title, const QString &text)> notify;

  protected:
    bool event(QEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    class Done;
    struct Job : QWidget {
        Order order;
        std::shared_ptr<Progress> progress = std::make_shared<Progress>();
        QElapsedTimer clock;
        bool running = true, hidden = false;
        int shownFor = 0; // ms since it ended, while somebody could see it
        QString made, error;
        QLabel *words = new QLabel, *rest = new QLabel;
        Done *done;
        int percent = 0;
        QProgressBar *bar = new QProgressBar; // in tenths of a percent, a little behind
        Glide filled{bar, 500};
        QPushButton *action = new QPushButton, *close = nullptr;
    };
    Job *newCard(const Order &);
    void place(); // in the corner, as large as the cards need
    void drop(Kind);
    void setHidden(Job &, bool);
    void slideOut(const Job &); // to the side, if it is the last one
    void tick();
    void tell(Job &); // while it is running
    void end(Job &);  // successfully or not
    std::array<Job *, Kinds> jobs{};
    QTimer timer;
    Glide away{this}; // how far the cards still are from their place, in pixels
};
