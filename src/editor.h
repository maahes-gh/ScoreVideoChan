#pragma once
#include "exportdialog.h"
#include "exports.h"
#include "extentbox.h"
#include "fullscreen.h"
#include "picker.h"
#include "player.h"
#include "savebox.h"
#include "templatebar.h"
#include "timeline.h"
#include "updates.h"
#include <QFontDatabase>
#include <QSystemTrayIcon>

struct Design;

struct Outcome {
    Data data;
    QString error;
};

void chooseLanguage(const QSettings &);

// What the settings window shows. It survives a change of the language, which
// needs a new window.
struct Preferences {
    QString regular, fork, ffmpeg; // programs
    QString folder;                // for new files, empty for that of the score
    int sound;
    // Used at once. These are the former values, for the cancel button.
    bool dark;
    QString language;
    std::optional<QPoint> place = {}; // of the window before the change
};

class Editor : public QWidget {
  public:
    Editor();
    void startup(const QString &file);

  protected:
    void closeEvent(QCloseEvent *) override;
    void showEvent(QShowEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override { canvas->invite(false); }
    void dropEvent(QDropEvent *) override;
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    // Building the window
    void buildHeader(QVBoxLayout *);
    void buildPlayback(QVBoxLayout *);
    void buildPanel();
    void buildTemplates();
    void buildArrangement();
    void buildScreen();
    void buildPlacement();
    void buildBackdrop();
    void buildOverlay();
    void buildPiano();
    void buildVisual();
    void buildInfo();
    void buildTransition();
    void buildTitle();
    void buildWords();
    void buildEnding();
    void buildAudio();
    void buildVideo();
    void connectTimeline();
    QPushButton *addButton(QBoxLayout *, const QString &, std::function<void()>, const QString &tip = {});
    QPushButton *addIcon(QBoxLayout *, const QString &shape, const QString &tip, std::function<void()>);
    QHBoxLayout *addIconGroup(QBoxLayout *);
    void setShape(QPushButton *, const QString &shape);
    QHBoxLayout *addRow();
    void addPage(const QString &shape, const QString &title);      // with a tab, what follows goes there
    void addGap();                                                 // between two groups of tabs
    void addForm();                                                // for a page without sections
    Section *addSection(const QString &title, const QString &key); // what follows goes there
    void showPage(const QString &shape);
    void offerPage(const QString &shape, bool); // hides its tab if there is nothing to be set
    void addSetting(const QString &label, QWidget *input, const Usual &);
    // The value of the template on a right click. "copy" takes it from the second one.
    using Offer = std::function<std::optional<Back>()>;
    Offer fromTemplate(const TemplateBar::Copy &copy, const std::function<QString(Edit &)> &words);
    SpinBox *addSpin(const QString &, Range, int step, const QString &unit, std::function<void(int)>,
                     const Offer & = {});
    template <class T> using Place = std::function<T &(Edit &)>; // where a setting is kept
    // Those of the last kind set the way into a part of the piece instead of the part.
    SpinBox *addField(const QString &, Range, int step, const QString &unit, const Place<int> &,
                      bool into = false);
    QComboBox *addChoice(const QString &, const QStringList &, const Place<int> &, bool into = false);
    void addSwitch(QCheckBox *, const Place<bool> &, bool into = false);
    // The controls for the way from one screen, or from one part, to the next
    struct Ways {
        Picker *picker;
        QCheckBox *reverse;
        SpinBox *fade;
        QComboBox *pace, *sheets;
        void show(const Crossing &);
    };
    Ways addWays(bool into);
    void addWords(const QString &, QLineEdit *, const std::function<QString()> &written,
                  const QString &back, const std::function<void(const QString &, const void *where)> &);
    void showWords(const QList<QPair<QLineEdit *, QString>> &);
    FontBox *addFont(const QString &, QFontDatabase::WritingSystem, const Place<QString> &);
    // A button that opens a list with pictures
    void addGallery(const QString &label, QPushButton *, const QStringList &names, const Place<int> &);
    void addDesigns(QPushButton *, const QList<Design> &, const Place<int> &);
    void openGallery(TileList *&, const QPushButton *, const QString &name, const QList<Choice> &,
                     int now);
    void openVisuals();
    void openInfos();
    void applyTheme();

    // Settings, files and background work
    Tools tools(bool chan) const;
    Make make() const; // how videos are written
    void setMake(const Make &);
    void setup();
    void setup(Preferences);
    void setDark(bool);
    bool setLanguage(const QString &code);
    Editor *rebuild();
    void openWaiting();
    // The program itself
    void about();
    void startUpdates();
    void follow(std::shared_ptr<Updates>);
    void showUpdate();
    void chooseScore();
    void warn(const QString &);
    bool ask(const QString &title, const QString &question, const QString &yes);
    void notify(const QString &title, const QString &text);
    QString askSaveName(const QString &title, const QString &start, const QString &filter,
                        const QStringList &suffixes);
    void task(std::function<Outcome(Progress &)>, std::function<void(Data)>);
    // While a video is written, its settings stay as they are.
    bool locked() const { return busy || exports->running(); }
    bool modified() const { return data && (relinked || !(edit == saved)); }
    bool save();
    bool leave();
    bool locateFiles(Project &);
    bool allowed(const QString &file);
    bool locate(QString &file, const QString &what, const QString &filter);
    void open(QString file);
    void showData(Data, const Edit &, const QString &path);
    // What can be exported, each with a window of its own
    void offerExports();
    QString newFile(const QString &ending) const; // in the usual folder for exports
    QString askVideo(const QString &title, const QString &start);
    bool writable(const Target &); // asks before it replaces a file
    bool noFfmpeg(std::function<void()> retry);
    void makeVideo();
    void startVideo();
    void writeVideo();
    void makeShorts();
    void makeThumbnail();
    void makeCaption();
    QString saveThumbnail(const QImage &, const Cover &);
    QString saveCaption(const QString &);
    void replaceAudio(const QString &file, bool reuse);
    void useMidi(const QString &file);
    void applyTemplate(Edit next, const Templates::Look &);
    bool missingFfmpeg(const QString &purpose, std::function<void()> retry);
    QWidget *front();
    QWidget *ffmpegRow(QLineEdit *path);
    void fetchFfmpeg(std::function<void()> done);

    // Editing
    void apply(const Edit &, bool record = true);
    // The panel shows the part of the piece at the current time, and so does what it changes.
    template <class F> void change(F alter) { changeIn(act(), alter); }
    template <class F> void changeIn(int at, F alter) {
        auto next = partOf(edit, at);
        alter(next);
        apply(withPart(edit, at, next));
    }
    int act() const;                    // the number of that part
    const Appearance &look() const;     // of it
    Edit worn(int act) const;           // a part as if the whole piece looked like it
    Edit whole(const Edit &next) const; // after the part at the current time became this
    void seekAct(int act);
    bool divide(int ms);
    void divideAtMarks(int act);
    void divideRange();
    void unite(int act, bool likeLater); // with the one before it
    void offerActs(QPoint, int ms, int key = -1);
    Edit lent() const;
    void changeEntrance(const std::function<void(Edit &)> &);
    Usual automaticEntrance();
    void tryEntrance();
    int snapped(int ms, bool free) const; // of the music, to frames and measures
    void addKey();
    void follow(const Timing &);
    void inspect(); // what may be wrong with the video
    std::function<QList<Concern>()> inspection(const Make &) const;
    void remember();
    void history(bool back);
    void changePose(Pose, bool record = true);
    Pose shownPose() const { return {zoom->value(), dx->value(), dy->value()}; }
    Pose usualPose() const; // for what is chosen in the list "適用先"
    void splitScene();
    void joinScenes();
    static void chooseTransition(Edit &, const QString &key);
    void chooseBackdrop(const QString &key);
    void changeOpening(const std::function<void(Opening &)> &, const void *typed = nullptr);
    void changeEnding(const std::function<void(Ending &)> &, const void *typed = nullptr);
    void keepEnding();
    void keepFinale();
    void keptCards(Edit &) const;
    void applyTyped(const Edit &, const void *where);
    void chooseIcon(const QString &file);
    void openDesigns();
    void openEndings();
    // What a picture in a list of designs plays. All but "from" count from there, in ms.
    struct Clip {
        int from, still, last;
        bool moves;
    };
    void showDesigns(TileList *&, const QPushButton *, const QList<Design> &, Edit look,
                     const Place<int> &, const std::function<Clip(const Plan &)> &);
    void forgetImages();
    Edit firstLook() const;
    Edit unedited() const; // as if the score had just been opened, but with the thumbnail
    bool usual() const;    // it is like that now
    void reset();
    void tryTransition();
    int landing(Timeline::Handle, int item, int delta, bool free) const;
    void moveBoundary(Timeline::Handle, int item, int delta, bool free);
    int carryKey(int key, int to, bool free, bool begins);
    int sceneFirst() const;

    // Display
    void refresh();
    void refreshSound();
    void refreshActs();
    void refreshScore();
    void refreshTitle();
    void refreshEnding();
    void refreshTransition();
    void refreshBackdrop();
    void refreshPiano();
    void refreshVisual();
    void refreshInfo();
    void refreshVideo();
    void chooseRange(const Extent &, bool dragging);
    void setFull(bool);
    void timeUpdate();
    void draw();

    Data data;
    Edit edit, saved;
    QList<Edit> undo, redo;
    std::shared_ptr<Updates> updates;   // goes on when another window takes over
    std::function<void()> aboutChanged; // while the window about the program is open
    QString waiting;                    // opened after the first settings
    QString project;                    // path of the .svchan file, empty until saved
    Target video, upright;              // where they go, the usual place while empty
    QString picture;                    // last saved thumbnail
    QSystemTrayIcon *tray = nullptr;
    Plan plan;
    Player player{plan};
    bool updating = false, busy = false, dark = true, begun = false;
    bool relinked = false; // a moved file was chosen again and is not saved yet
    bool painting = false, again = false;
    bool replaced = false; // another window took over
    Pose drag;
    QThreadPool previewPool;
    QSettings settings;

    FullScreen *full = nullptr; // while it is open

    Canvas *canvas = new Canvas;
    Timeline *timeline = new Timeline;
    Exports *exports = new Exports(this);
    QWidget *head = new QWidget; // stays in sight above the pages
    Rail *rail = new Rail;       // beside the pages, has their tabs
    QScrollArea *scroll = new QScrollArea;
    QWidget *panel = new QWidget; // inside scroll, has the pages
    QVBoxLayout *tabs = nullptr;
    QList<QPair<Tab *, QWidget *>> pages; // with their tabs
    QVBoxLayout *column = nullptr;        // where sections go
    QFormLayout *form = nullptr;          // of the section that is being built
    QList<FieldLabel *> labels;
    Section *here = nullptr;
    Wordmark *wordmark = new Wordmark;
    QLabel *name = new QLabel, *stamp = new QLabel;
    QLabel *lockNote = new QLabel, *audioName = new QLabel, *soundNote = new QLabel,
           *audioNote = new QLabel;
    Picker *backdrops, *overlays;
    QFormLayout *overlayForm = nullptr;
    QComboBox *overBlend, *overFit;
    SpinBox *overOpacity, *overZoom, *overX, *overY, *overBlur, *overRim;
    Ways ways, wayIn;             // between screens, and into a part
    Section *entrance = nullptr;  // has the second ones
    QLabel *actNote = new QLabel; // which part the panel shows
    int shownAct = 0;
    struct Named {
        Edit look;
        Timeline::Part part;
        bool found; // among the templates
    };
    QList<Named> named; // the parts on the timeline
    TemplateBar *templates;
    QPushButton *openButton, *saveButton, *setupButton, *exportButton, *updateButton, *undoButton,
        *redoButton, *zoomIn, *zoomOut;
    PlayBar *playBar = new PlayBar(player);
    QPushButton *splitButton, *joinButton, *autoButton, *audioAlign, *audioReset, *removeKey;
    QHash<QPushButton *, QString> shapes; // of the buttons with an icon
    SpinBox *intro, *boundary, *titleZoom, *margin, *offset, *zoom, *dx, *dy, *motion;
    SecondsBox *audioStart = new SecondsBox;
    ConcernList *concerns = new ConcernList;
    std::pair<std::weak_ptr<Assets>, Edit> inspected; // what they were found in
    CheckBox *audioTempo = new CheckBox(say("テンポの揺れに合わせる", "Follow its tempo"));
    QFormLayout *scoreForm = nullptr;
    QComboBox *view = new ComboBox, *count, *mode, *noteColour, *lightColour;
    // Of a score that runs
    SpinBox *flowPlace, *ahead, *flowPast, *flowTint, *flowLight, *flowLines, *flowEdges;
    QLabel *flowNote = new QLabel, *wipeNote = new QLabel;
    SpinBox *blur, *strength, *sway, *breath;
    QCheckBox *dynamicsBox = new CheckBox(say("強弱記号で明るさを変える", "Dynamics change the light")),
              *keysBox = new CheckBox(say("調で色を変える", "Keys change the colour")),
              *soundsBox = new CheckBox(say("音に合わせて明るさを揺らす", "The sound moves the light"));
    QLabel *musicNote = new QLabel;
    // The title
    QPushButton *designButton = new MenuButton, *iconChoice = new QPushButton,
                *iconRemove = new QPushButton;
    TileList *designList = nullptr;
    // The export
    MakeBoxes boxes{Film::hd, {}};
    ExtentBox *rangeBox = nullptr;
    QVBoxLayout *rangeRow = new QVBoxLayout;
    QLabel *videoNote = new QLabel;
    SaveBox *videoPlace = new SaveBox;
    QPushButton *exportNow;
    std::tuple<const Assets *, int, int, int> rangeOf{}; // the piece, its title, end card and length
    bool pulling = false; // an end of the range, which is a single step to undo
    QLabel *titleNote = new QLabel;
    QComboBox *titleMotion, *titleColour, *iconShape;
    QLineEdit *titleText = new QLineEdit, *subtitleText = new QLineEdit, *creditText = new QLineEdit,
              *makerText = new QLineEdit;
    FontBox *titleJapanese, *titleLatin;
    // The end card
    QPushButton *endingButton = new MenuButton;
    TileList *endingList = nullptr;
    QLabel *endingNote = new QLabel;
    QLineEdit *thanksText = new QLineEdit, *requestText = new QLineEdit, *headingText = new QLineEdit;
    QComboBox *endingMotion, *endingColour, *endingVideos;
    QCheckBox *endingSign =
        new CheckBox(recommended(say("登録ボタンの場所を空ける", "Subscribe button")));
    FontBox *endingJapanese, *endingLatin;
    SpinBox *outro;
    QWidgetList endingParts;      // mean nothing without a card
    const void *typing = nullptr; // where text was typed last
    QElapsedTimer typed;
    QCheckBox *pianoBox = new CheckBox(say("鍵盤を表示する", "Show a keyboard"));
    QFormLayout *pianoForm = nullptr;
    QLabel *midiName = new QLabel;
    QPushButton *midiReset;
    QCheckBox *tallerBox = new CheckBox(say("ベロシティで光の高さを変える", "Velocity sets the height")),
              *brighterBox =
                  new CheckBox(say("ベロシティで光の強さを変える", "Velocity sets the brightness")),
              *lightKeysBox =
                  new CheckBox(say("調で光の色を変える", "Keys change the colour of the light"));
    QLabel *lightNote = new QLabel;
    QCheckBox *solidBox = new CheckBox(say("立体的にする", "Solid keys")),
              *handsBox = new CheckBox(say("両手で色を分ける", "A colour for each hand"));
    // The notes as moving shapes
    QPushButton *visualButton = new MenuButton;
    TileList *visualList = nullptr;
    QFormLayout *visualForm = nullptr;
    QList<Section *> visualParts;
    QComboBox *visualPlace, *visualColour, *visualFinish, *visualNumbers, *visualNames;
    SpinBox *visualSpeed, *visualStrike, *visualReach, *visualNow, *visualFade, *visualRule, *visualBars,
        *visualNumberSize;
    SpinBox *visualShare, *visualWidth, *visualRound, *visualGlow, *visualTrace, *visualLines,
        *visualPattern, *visualGloss, *visualClear;
    QCheckBox *visualHands = new CheckBox(say("両手で色を分ける", "A colour for each hand"));
    QLabel *visualNote = new QLabel;
    // What is told about the piece while it sounds
    QPushButton *infoButton = new MenuButton;
    TileList *infoList = nullptr;
    QFormLayout *infoForm = nullptr;
    QComboBox *infoPlace, *infoColour;
    SpinBox *infoSize;
    QCheckBox *infoTitle = new CheckBox(say("曲名", "Title")),
              *infoMark = new CheckBox(say("リハーサルマーク", "Rehearsal mark")),
              *infoProgress = new CheckBox(say("進み具合のバー", "Progress bar")),
              *infoTime = new CheckBox(say("経過時間と長さ", "Time and length")),
              *infoMeasure = new CheckBox(say("小節番号", "Measure number"));
    QLabel *infoNote = new QLabel;
    SpinBox *shift, *tall, *barLight, *beam, *sparks, *smoke;
    QCheckBox *markBox =
        new CheckBox(recommended(say("リハーサルマークを1段目に置く", "Rehearsal marks start a screen")));
    QCheckBox *fadeInBox = new CheckBox(recommended(say("動画の最初にも使う", "Also at the very start"))),
              *fadeOutBox = new CheckBox(recommended(say("動画の最後にも使う", "Also at the very end")));
};
