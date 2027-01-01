#pragma once
#include "concernlist.h"
#include "savebox.h"

// How a video is written. The program remembers it for the next piece.
struct Make {
    int fps = 30, fine = 1; // see Edit
    bool card = false;      // see Film
    bool operator==(const Make &) const = default;
};
// The lists for it, which are the same wherever a video can be exported.
class MakeBoxes {
  public:
    MakeBoxes(QSize usual, const Make &);
    Q_DISABLE_COPY_MOVE(MakeBoxes)
    struct Row {
        QString name;
        ComboBox *box; // belongs to the form that takes it
        Usual usual;
    };
    QList<Row> rows;
    Make now() const;
    void show(const Make &);
    std::function<void()> changed = [] {}; // by hand

  private:
    void add(const QString &name, const QStringList &choices, const QString &tip);
};

// A last look at how the video is written. The range is chosen in the main window, where
// the preview can be seen.
class ExportDialog : public QDialog {
  public:
    ExportDialog(QWidget *parent, const Make &, const QString &range, const Target &);
    Make make() const { return boxes.now(); }
    // Whether the file may be written, with a question if there is one already
    std::function<bool(const Target &)> allowed;
    std::function<void()> chooseRange; // after the dialog has gone
    SaveBox *const place = new SaveBox;
    ConcernList *const concerns = new ConcernList;
    MakeBoxes boxes;
};
