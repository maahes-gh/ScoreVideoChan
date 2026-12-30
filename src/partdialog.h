#pragma once
#include "widgets.h"
#include <QThreadPool>

// A window with a picture that has two texts and one other part, all of which can be
// dragged, and with its settings beside it. S is Cover or Shorts.
template <class S> class PartDialog : public QDialog {
  public:
    const S &result() const { return settings; }

  protected:
    using Part = Thumbnail::Part;
    using Number = std::function<int &(S &)>; // one of the settings
    struct Place {
        SpinBox *zoom, *x, *y;
    };
    // What a change belongs to. Typing or dragging on is no new step to undo.
    enum Step { Single, Typing, Dragging };
    // The third part has its own place and sizes. The key is for the folded sections.
    PartDialog(QWidget *parent, const S &, QSize picture, Pose S::*third, Range thirdSizes,
               const QString &key);
    // To be called at the end of the constructor.
    void build(QSize smallestCanvas, QSize window);
    virtual void buildSettings(QVBoxLayout *) = 0;
    virtual void buildButtons(QVBoxLayout *) = 0;
    virtual S written() const = 0; // with the texts of the score
    virtual void moveThird(QPointF way, double reach) = 0;
    virtual void refresh() = 0; // after every change
    virtual void draw() = 0;
    // The way back to what the template has, if there is one. "copy" takes the setting from
    // the second one to the first.
    using Copy = std::function<void(S &, S &)>;
    virtual std::optional<Back> back(const Copy &, const std::function<QString(S &)> &) { return {}; }
    Usual usualOf(SpinBox *, Number, const Copy &alsoCopied = {});

    void buildHistory();
    Section *addSection(QVBoxLayout *, const QString &title, const QString &key);
    void addSetting(QFormLayout *, const QString &label, QWidget *input, const Usual &);
    // The sections for the words, their size, place and side.
    void addTexts(QVBoxLayout *);
    // Where automatic texts can be, how to read and set the choice, and a tip for it.
    QFormLayout *addFonts(QVBoxLayout *, const QStringList &choices, std::function<int()> automatic,
                          std::function<void(int)> set, const QString &tip);
    SpinBox *addSpin(Range, int step, const QString &name, Number, const QString &unit = "%");
    // Such a number with a line of its own.
    SpinBox *addNumber(QFormLayout *, const QString &label, Range, int step, Number,
                       const QString &unit = "%");
    ComboBox *addChoice(QFormLayout *, const QString &label, const QStringList &names, Number);
    void addPlace(QFormLayout *, Part, const QString &name);
    // Two numbers that belong together
    QList<SpinBox *> addPair(QFormLayout *, const QString &label, std::pair<QString, Number>,
                             std::pair<QString, Number>, const QString &tip);
    void showSettings(Step = Single);
    void changed(Step = Single);
    void settle() { running = Single; } // the next change is a new step
    void goOn(const void *where);       // typing at this place is one step for a while
    bool eventFilter(QObject *, QEvent *) override;
    // Changes every step of the history in the same way.
    void changeAll(const std::function<void(S &)> &);

    static constexpr std::array textParts{Thumbnail::Title, Thumbnail::Subtitle};
    S settings;
    const QSize size; // of the picture
    PartCanvas *canvas = new PartCanvas;
    QVBoxLayout *left = new QVBoxLayout;  // with the picture
    QHBoxLayout *tools = new QHBoxLayout; // below it, with the history
    QLineEdit *title = new QLineEdit, *subtitle = new QLineEdit;
    QLabel *note = new QLabel;            // above the buttons
    bool painting = false, again = false; // draws, and has to do it once more
    bool updating = false;                // the inputs, which report no changes then
    QList<std::function<void()>> inputs;  // each shows its setting
    std::array<Place, Thumbnail::Parts> places;
    Pose start; // of the part that is being dragged
    S recorded; // the settings after the last change

  private:
    void addText(QFormLayout *, QLineEdit *, QString Wording::*);
    void addFont(QFormLayout *, const QString &label, QFontDatabase::WritingSystem, const QString &usual,
                 QString Wording::*);
    void addAlignment(QFormLayout *, Part, const QString &name);
    void connectCanvas();
    void offerPlace(Part, QPoint);
    Copy copyPlace(Part) const;
    QRectF areaOf(Part) const;
    void freeze(Part, bool x = true, bool y = true);
    void movePart(Part, QPointF way, double reach);
    void nudge(Part, QPoint steps);
    void align(Part, int side);
    void freezeTexts() {
        for (auto part : textParts)
            freeze(part);
    }
    void history(bool back);

    const std::array<Pose S::*, Thumbnail::Parts> poses; // in the order of Thumbnail::Part
    static constexpr std::array<int S::*, 2> aligns{&S::titleAlign, &S::subtitleAlign};
    const Range thirdSizes;
    const QString sections;
    QList<S> undo, redo;
    Step running = Single; // the kind of the last change, if it may go on
    QElapsedTimer typed;
    const void *typing = nullptr; // where it was typed
    bool dragging = false;
    QList<FieldLabel *> labels;
    QRectF taken; // the place of the part that is being dragged
    QPushButton *undoButton, *redoButton;
};
