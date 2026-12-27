#pragma once
#include "picker.h"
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
    void buildArrangement();
    void buildPlacement();
    void buildTransition();
    void buildTitle();
    void buildAudio();
    void connectTimeline();
    QPushButton *addButton(QBoxLayout *, const QString &, std::function<void()>, const QString &tip = {});
    QPushButton *addIcon(QBoxLayout *, const QString &shape, const QString &tip, std::function<void()>);
    void setShape(QPushButton *, const QString &shape);
    QHBoxLayout *addRow();
    void addHeading(const QString &);
    QSpinBox *addSpin(const QString &, int low, int high, int step, const QString &unit,
                      std::function<void(int)>);
    QSpinBox *addField(const QString &, int low, int high, int step, const QString &unit, int Edit::*);
    QDoubleSpinBox *addSeconds(const QString &, double low, const QString &tip, int Edit::*);
    QComboBox *addChoice(const QString &, const QStringList &, std::function<void(int)>);
    void applyTheme();

    // Settings, files and background work
    Tools tools(bool chan) const;
    void setup();
    void setup(Preferences);
    void setDark(bool);
    bool setLanguage(const QString &code);
    Editor *rebuild();
    void openWaiting();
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
    void splitScene();
    void joinScenes();
    void chooseTransition(const QString &key);
    void forgetMask(const QString &file);
    void tryTransition();
    void moveBoundary(Timeline::Handle, int scene, int delta, bool free);
    int sceneFirst() const;

    // Display
    void refresh();
    void refreshSound();
    void refreshTransition();
    void updatePlay();
    void updateVolume();
    void timeUpdate();
    void draw();

    Data data;
    Edit edit, saved;
    QList<Edit> undo, redo;
    QString waiting; // opened after the first settings
    QString project; // path of the .svchan file, empty until saved
    QString video;   // last exported file, offered again next time
    QString picture; // last saved thumbnail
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
    QFormLayout *form = nullptr;
    QLabel *wordmark = new QLabel, *name = new QLabel, *stamp = new QLabel, *section = new QLabel;
    QLabel *soundStatus = new QLabel, *audioName = new QLabel, *audioNote = new QLabel;
    Picker *transitions;
    QPushButton *saveButton, *thumbnailButton, *exportButton, *play, *mute, *undoButton, *redoButton,
        *zoomIn, *zoomOut;
    VolumeSlider *volume = new VolumeSlider;
    QPushButton *autoButton, *audioAlign, *audioReset, *removeKey;
    QHash<QPushButton *, QString> shapes; // of the buttons with an icon
    QSpinBox *intro, *boundary, *titleZoom, *margin, *offset, *zoom, *dx, *dy, *motion, *fade;
    QDoubleSpinBox *audioStart, *audioEnd;
    QComboBox *count, *mode, *fps;
    QCheckBox *markBox =
        new QCheckBox(say("リハーサルマークを1段目に置く", "Rehearsal marks start a screen"));
    QCheckBox *reverseBox = new QCheckBox(say("反転", "Invert"));
    QCheckBox *fadeInBox = new QCheckBox(say("最初にも使う", "At the start")),
              *fadeOutBox = new QCheckBox(say("最後にも使う", "At the end"));
};
