#pragma once
#include "picker.h"
#include "templatebar.h"
#include "updates.h"
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QSystemTrayIcon>

struct Outcome {
    Data data;
    QString error;
};

void chooseLanguage(const QSettings &);

// What the settings window shows. It survives a change of the language, which
// needs a new window.
struct Preferences {
    QString regular, fork, ffmpeg; // programs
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
    void dragEnterEvent(QDragEnterEvent *) override;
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
    void buildPiano();
    void buildTransition();
    void buildTitle();
    void buildAudio();
    void connectTimeline();
    QPushButton *addButton(QBoxLayout *, const QString &, std::function<void()>, const QString &tip = {});
    QPushButton *addIcon(QBoxLayout *, const QString &shape, const QString &tip, std::function<void()>);
    QHBoxLayout *addIconGroup(QBoxLayout *);
    void setShape(QPushButton *, const QString &shape);
    QHBoxLayout *addRow();
    Section *addSection(const QString &title, const QString &key); // what follows goes there
    void addSetting(const QString &label, QWidget *input, const Usual &);
    SpinBox *addSpin(const QString &, Range, int step, const QString &unit, std::function<void(int)>);
    template <class T> using Place = std::function<T &(Edit &)>; // where a setting is kept
    SpinBox *addField(const QString &, Range, int step, const QString &unit, const Place<int> &);
    // The first item is the usual one.
    QComboBox *addChoice(const QString &, const QStringList &, std::function<void(int)>);
    void addSwitch(QCheckBox *, const Place<bool> &);
    void applyTheme();

    // Settings, files and background work
    Tools tools(bool chan) const;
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
    bool modified() const { return data && (relinked || !(edit == saved)); }
    bool save();
    bool leave();
    bool locateFiles(Project &);
    bool allowed(const QString &file);
    bool locate(QString &file, const QString &what, const QString &filter);
    void open(QString file);
    void showData(Data, const Edit &, const QString &path);
    void output();
    void makeThumbnail();
    QString saveThumbnail(const QImage &, const Cover &);
    void replaceAudio(const QString &file, bool reuse);
    void useMidi(const QString &file);
    void applyTemplate(Edit next, const Templates::Look &);
    bool missingFfmpeg(const QString &purpose, std::function<void()> retry);
    QWidget *front();
    QWidget *ffmpegRow(QLineEdit *path);
    void fetchFfmpeg(std::function<void()> done);

    // Playback
    void pause();
    void silence();
    void run();
    void syncSound();
    void tick();
    void toggle();
    void seek(int ms);
    void step(int direction);
    void stepMeasure(int direction);
    void stepFrame(int direction);
    bool loading() const { return player.mediaStatus() == QMediaPlayer::LoadingMedia; }

    // Editing
    void apply(const Edit &, bool record = true);
    template <class F> void change(F alter) {
        auto next = edit;
        alter(next);
        apply(next);
    }
    void remember();
    void history(bool back);
    void changePose(Pose, bool record = true);
    Pose shownPose() const { return {zoom->value(), dx->value(), dy->value()}; }
    Pose usualPose() const; // for what is chosen in the list "適用先"
    void splitScene();
    void joinScenes();
    void chooseTransition(const QString &key);
    void chooseBackdrop(const QString &key);
    void forgetImages();
    Edit unedited() const; // as if the score had just been opened, but with the thumbnail
    void reset();
    void tryTransition();
    void moveBoundary(Timeline::Handle, int scene, int delta, bool free);
    int sceneFirst() const;

    // Display
    void refresh();
    void refreshSound();
    void refreshTransition();
    void refreshBackdrop();
    void refreshPiano();
    void updatePlay();
    void updateVolume();
    void timeUpdate();
    void draw();

    Data data;
    Edit edit, saved;
    QList<Edit> undo, redo;
    std::shared_ptr<Updates> updates;   // goes on when another window takes over
    std::function<void()> aboutChanged; // while the window about the program is open
    QString waiting;                    // opened after the first settings
    QString project;                    // path of the .svchan file, empty until saved
    QString video;                      // last exported file, offered again next time
    QString picture;                    // last saved thumbnail
    QSystemTrayIcon *tray = nullptr;
    Plan plan;
    int pos = 0;
    bool updating = false, busy = false, dark = true;
    bool relinked = false; // a moved file was chosen again and is not saved yet
    bool painting = false, again = false;
    bool replaced = false; // another window took over
    Pose drag;
    QThreadPool previewPool;
    QSettings settings;

    QMediaPlayer player;
    QAudioOutput audio;
    QTimer timer;
    QElapsedTimer clock;
    QString soundFile; // currently loaded in the player
    int startPos = 0;
    int loud = 100; // the volume before muting
    bool playing = false, sounding = false, scrubbing = false;

    Canvas *canvas = new Canvas;
    Timeline *timeline = new Timeline;
    QScrollArea *scroll = new QScrollArea;
    QWidget *panel = new QWidget; // inside scroll
    QFormLayout *form = nullptr;  // of the section that is being built
    QList<FieldLabel *> labels;
    Section *here = nullptr;
    QLabel *wordmark = new QLabel, *name = new QLabel, *stamp = new QLabel;
    QLabel *soundStatus = new QLabel, *audioName = new QLabel, *audioNote = new QLabel;
    Picker *transitions, *backdrops;
    TemplateBar *templates;
    QPushButton *saveButton, *thumbnailButton, *exportButton, *updateButton, *play, *mute, *undoButton,
        *redoButton, *zoomIn, *zoomOut;
    VolumeSlider *volume = new VolumeSlider;
    QPushButton *splitButton, *joinButton, *autoButton, *audioAlign, *audioReset, *removeKey;
    QHash<QPushButton *, QString> shapes; // of the buttons with an icon
    SpinBox *intro, *boundary, *titleZoom, *margin, *offset, *zoom, *dx, *dy, *motion, *fade;
    SecondsBox *audioStart = new SecondsBox;
    QComboBox *count, *mode, *fps, *noteColour, *lightColour;
    SpinBox *blur, *strength;
    QCheckBox *pianoBox = new CheckBox(say("鍵盤を表示する", "Show a keyboard"));
    QFormLayout *pianoForm = nullptr;
    QLabel *midiName = new QLabel;
    QPushButton *midiReset;
    SpinBox *shift, *tall, *barLight, *beam, *sparks, *smoke;
    QCheckBox *markBox =
        new CheckBox(recommended(say("リハーサルマークを1段目に置く", "Rehearsal marks start a screen")));
    QCheckBox *reverseBox = new CheckBox(say("反転", "Invert"));
    QCheckBox *fadeInBox = new CheckBox(recommended(say("動画の最初にも使う", "Also at the very start"))),
              *fadeOutBox = new CheckBox(recommended(say("動画の最後にも使う", "Also at the very end")));
};
