#pragma once
#include "picker.h"
#include "templatebar.h"
#include <QFontDatabase>
#include <QThreadPool>

// Shows the thumbnail and its settings. Every change is drawn at once.
class ThumbnailDialog : public QDialog {
  public:
    ThumbnailDialog(QWidget *parent, Data, const Cover &, const QString &folder);
    // Writes the picture and returns the text for the line below the settings.
    std::function<QString(const QImage &)> save;
    const Cover &cover() const { return settings; }
    const QString &folder() const { return figureFolder; }

  protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    using Number = std::function<int &(Cover &)>; // one of the settings
    struct Place {
        SpinBox *zoom, *x, *y;
    };
    // What a change belongs to. Typing or dragging on is no new step to undo.
    enum Step { Single, Typing, Dragging };
    void buildSettings(QVBoxLayout *);
    void buildButtons(QVBoxLayout *);
    void buildHistory(QVBoxLayout *);
    Section *addSection(QVBoxLayout *, const QString &title, const QString &key);
    void addTexts(QVBoxLayout *);
    void addFonts(QVBoxLayout *);
    void addFigure(QVBoxLayout *);
    void addBackground(QVBoxLayout *);
    void addSetting(QFormLayout *, const QString &label, QWidget *input, const Usual &);
    void addText(QFormLayout *, QLineEdit *, QString Cover::*);
    void addFont(QFormLayout *, const QString &label, QFontDatabase::WritingSystem, const QString &usual,
                 QString Cover::*);
    SpinBox *addSpin(Range, int step, const QString &name, Number, const QString &unit = "%");
    void addPlace(QFormLayout *, Thumbnail::Part, const QString &name, Range sizes);
    void addAlignment(QFormLayout *, Thumbnail::Part, const QString &name);
    // Two numbers that belong together
    void addPair(QFormLayout *, const QString &label, std::pair<QString, Number>,
                 std::pair<QString, Number>, const QString &tip);
    void connectCanvas();
    void offerPlace(Thumbnail::Part, QPoint);
    QRectF areaOf(Thumbnail::Part) const;
    void freeze(Thumbnail::Part, bool x = true, bool y = true);
    void movePart(Thumbnail::Part, QPointF way, double reach);
    void moveFigure(QPointF way, double reach);
    void nudge(Thumbnail::Part, QPoint steps);
    void align(Thumbnail::Part, int side);
    void placeTexts(int choice);
    void goOn(const void *where);
    void savePicture();
    void setFigure(const QString &file);
    void setBackground(const QString &key);
    QString backgroundKey() const;
    Cover usual() const;   // the first settings with the present texts and character
    Cover written() const; // the texts of the score
    void showSettings(Step = Single);
    void changed(Step = Single);
    void history(bool back);
    void forget(const QString &file); // it is gone; no step back may lead to it
    void draw();

    Data data;
    Cover settings;
    QString figureFolder;
    std::shared_ptr<Thumbnail> painter;
    Picker *backgrounds;
    QImage image; // drawn with the current settings unless painting
    bool painting = false, again = false;
    bool waiting = false; // saves as soon as the drawing is done
    bool updating = false;
    Cover recorded; // the settings after the last change
    QList<Cover> undo, redo;
    Step running = Single; // the kind of the last change, if it may go on
    QElapsedTimer typed;
    const void *typing = nullptr; // where it was typed
    bool dragging = false;
    QList<std::function<void()>> inputs; // each shows its setting
    QList<FieldLabel *> labels;
    std::array<Place, Thumbnail::Parts> places;
    Pose start;      // of the part that is being dragged
    QRectF taken;    // its place
    QString matched; // the character whose colours the list of backgrounds shows

    PartCanvas *canvas = new PartCanvas;
    QLineEdit *title = new QLineEdit, *subtitle = new QLineEdit;
    QPushButton *choose = new QPushButton, *remove = new QPushButton, *saveButton = new QPushButton,
                *match = new QPushButton;
    QList<QWidget *> figureInputs;
    QPushButton *undoButton, *redoButton;
    TemplateBar *templates = new TemplateBar(Templates::Thumbnails);
    QLabel *note = new QLabel;
    QThreadPool pool; // the last member: it waits for the drawing before the rest goes away
};
