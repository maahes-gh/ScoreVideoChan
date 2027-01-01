#pragma once
#include "exportdialog.h"
#include "extentbox.h"
#include "fullscreen.h"
#include "partdialog.h"
#include "player.h"
#include "templatebar.h"
#include "upright.h"

// Plays the upright video and shows its settings.
class ShortsDialog : public PartDialog<Shorts> {
  public:
    // The plan is the whole one and also gives the settings.
    ShortsDialog(QWidget *parent, Data, const Plan &, const Make &);
    Make make() const { return boxes.now(); }
    // Starts the export and tells whether it did.
    std::function<bool()> exportNow;
    SaveBox *const place = new SaveBox;

  protected:
    void buildSettings(QVBoxLayout *) override;
    void buildButtons(QVBoxLayout *) override;
    Shorts written() const override;
    void moveThird(QPointF way, double reach) override;
    void refresh() override;
    void draw() override;
    std::optional<Back> back(const Copy &, const std::function<QString(Shorts &)> &) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    void buildPlayback();
    void follow(); // shows the position
    void setFull(bool);
    bool keeps(const QKeyEvent &) const;
    void addVideo(QVBoxLayout *);
    void addGround(QVBoxLayout *);
    void addDecor(QVBoxLayout *);
    void addFinale(QVBoxLayout *);
    void addHighlights(QFormLayout *);
    void markHighlights(); // the one that is chosen, if any
    void openFinales();
    void changeFinale(const std::function<void(Finale &)> &, Step = Single);
    Shorts usual() const; // the first settings with the present texts and the same part of the piece

    Data data;
    const Plan whole;
    Plan shown; // the part of it
    Player player{shown};
    PlayBar *bar = new PlayBar(player);
    FullScreen *full = nullptr; // while it is open
    std::shared_ptr<Upright> painter;
    ExtentBox *part;
    void inspect(const Thumbnail::Spots &); // what may be wrong with the video
    ConcernList *concerns = new ConcernList;
    std::optional<Shorts> inspected; // in which they were found
    bool placed = false;             // the places of the texts were known then
    struct Highlight {
        QPushButton *button;
        int from, to; // ms of the whole video
    };
    QList<Highlight> highlights;
    MakeBoxes boxes;
    TemplateBar *templates = new TemplateBar(Templates::Uprights);
    QList<SpinBox *> enlarging, still; // mean nothing without an enlarged video or with moving notes
    CheckBox *score = new CheckBox(say("楽譜を重ねる", "With the score"));
    QPushButton *finaleButton = new MenuButton;
    TileList *finaleList = nullptr;
    QWidgetList finaleParts; // mean nothing without a card
    Slider *slider = new Slider;
    QLabel *stamp = new QLabel;
    QPushButton *exportButton = new QPushButton;
    QThreadPool pool; // the last member: it waits for the drawing before the rest goes away
};
