#pragma once
#include "widgets.h"

// Something to choose by its picture.
struct Choice {
    QString key, name;
    QString about; // tells what it is good for
    QString group; // heading above the first one of a group
    QByteArray id; // the same picture has the same one and is drawn only once
    // Runs on another thread. The still picture is asked for with a negative time.
    std::function<QImage(QSize, int ms)> draw;
    int lasts = 0; // ms after which a moving picture begins again, 0 if nothing moves
};

// Opens below a button and shows a small picture of every choice under the headings of
// their groups. Pictures move while the pointer is over them. The name and a button that closes
// the list stay above them.
class TileList : public QFrame {
  public:
    // The hint is shown while no choice is described.
    TileList(QWidget *parent, const QString &name, const QString &hint, QSize picture = wide,
             int columns = 6);
    static constexpr QSize wide{132, 74}, upright{90, 160};
    ~TileList() override;
    std::function<void(const QString &key)> picked;
    std::function<void(const QString &key, QPoint)> asked; // a right click, with its place
    void fill(const QList<Choice> &);
    void mark(const QString &now, const QString &usual = {}); // the one in use and the default
    void open(const QWidget *button);

  protected:
    void hideEvent(QHideEvent *) override;

  private:
    class Tile;
    void draw(Tile *);
    void point(Tile *); // describes it and lets it move, null for none
    void nextFrame();
    void step(const Tile *, int key);
    const QString hint;
    const QSize pictureSize;
    const int columns;
    QList<Tile *> tiles;
    QSet<QByteArray> drawing; // have been asked for
    Tile *playing = nullptr;
    bool busy = false; // with a frame
    Glide opened;      // how much of the time of the opening has passed, 0 to 1
    QTimer timer;
    QElapsedTimer clock;
    QWidget *inside = nullptr;
    QPushButton *closeButton = iconButton("close", say("閉じる (Esc)", "Close (Esc)"));
    QScrollArea *scroll = new QScrollArea;
    QLabel *about = new QLabel;
    QThreadPool pool;
};
