#pragma once
#include <QtCore>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QUrl>
#include <array>
#include <atomic>
#include <memory>
#include <optional>

// Every text on the screen is written in both languages at the place of use.
inline bool english = false;
inline QString say(const char *japanese, const char *inEnglish) {
    return QString::fromUtf8(english ? inEnglish : japanese);
}
// For output of the notation program that does not have the expected form.
inline QString badScore(const char *detail) {
    return say("楽譜の変換結果が正しくないため、読み込めません。",
               "The converted score is not in the expected form.") +
           QString(" (%1)").arg(detail);
}

struct Progress {
    std::atomic<bool> cancel{false};
    std::atomic<int> percent{0};
    enum Stage {
        Preparing,
        Notation,
        Parsing,
        Audio,
        BasicAudio,
        Encoding,
        Decoding,
        Matching,
        Downloading
    };
    std::atomic<Stage> stage{Preparing};
    void check() const {
        if (cancel)
            throw say("中止しました。", "Cancelled.");
    }
};
struct Tools {
    QString engine, ffmpeg;
    enum Sound { Automatic, Original, Basic } sound = Automatic;
    QStringList basicScores;
};
struct Page {
    QByteArray svg;
    QRectF box;
    QByteArray notes, pictures; // the same in two parts, empty without images on the page
};
struct System {
    int page;
    QRectF bounds;
    double space;
    int measure = 0; // printed number of its first measure, 0 if it has none
    double indent = 0;
    bool shortLine = false;
    bool rehearsal = false; // has a rehearsal mark
    int density = 0;        // how much there is to play, see busiest()
    QImage mask;            // set only when marks of another system share the rectangle
    QRectF maskArea;
};
// Title and composer as written in the score.
struct Credits {
    QString title, composer;
};
struct Run {
    int system, ms;
};
// A note for the piano below the score.
struct Note {
    static constexpr int lowest = 21, highest = 108; // the keys of a piano
    int ms, end, key;
    int loud; // 1-127
    int hand; // number of the staff or track, 0 is the upper one
};
struct Assets {
    QTemporaryDir temp;
    QString source, audio, hash;
    Credits credits;
    bool basicAudio = false;
    QList<Page> pages;
    QList<System> systems;
    QList<Run> runs;
    QList<int> beats;
    int duration = 0;
    double headerEnd = 0, firstStaff = 0;
    QImage titleMask;
    QRectF titleArea;
    QHash<QString, QString> sounds;    // chosen audio file -> decoded WAV in temp
    QList<Note> notes;                 // of the score, empty if it could not be converted
    QHash<QString, QList<Note>> midis; // chosen MIDI file -> its notes
};
struct Pose {
    int zoom = 100, x = 0, y = 0;
    bool operator==(const Pose &) const = default;
};
// The sizes that can be chosen, in percent.
struct Range {
    int low, high;
};
inline constexpr Range scoreZoom{50, 300}, textZoom{20, 300}, figureZoom{20, 400};
// How clear the notes behind a thumbnail are, in percent, and their slope in degrees.
inline constexpr Range notesStrength{0, 200}, notesTilt{0, 30};
// Settings of the thumbnail picture.
struct Cover {
    bool named = false; // title and subtitle were entered; otherwise the score gives them
    QString title, subtitle;
    QString japanese, latin; // fonts, empty for the default ones
    // Sizes are in percent and the places of the texts in tenths of a percent of the
    // picture. x is the place of the side that align names, y is the upper edge.
    static constexpr int automatic = -1;
    enum Align { Left, Centre, Right };
    Pose titlePose{100, automatic, automatic}, subtitlePose{100, automatic, automatic};
    int titleAlign = Left, subtitleAlign = Left;
    bool low = false; // automatic texts are at the lower left instead of the upper left
    // The image of a character, may be empty. Its position is the distance in percent
    // from the usual place.
    QString figure;
    Pose figurePose;
    int shadow = 60, shadowFar = 35; // strength and distance; the background decides the rest
    int fade = 90, fadeHeight = 45;  // towards the feet, and up to where
    int mesh = 7;                    // index in meshes(), 7 is the morning sky, or a Scheme
    QString picture;                 // image used instead of the mesh, may be empty
    int first = -1;                  // first of the four systems, -1 finds the busiest
    int blur = 60;                   // percent, strongest behind the text
    int strength = 60, tilt = 14;    // of the notes, see notesStrength and notesTilt
    bool operator==(const Cover &) const = default;
};
// What lies behind the score in the video.
struct Backdrop {
    static constexpr int paper = -1;
    int mesh = paper;  // index in gradients(), or white paper
    QString picture;   // image used instead, may be empty
    int blur = 40;     // percent
    int strength = 65; // percent, the rest is the colour of paper, for clear notes
    enum Ink { Automatic, Black, White };
    int ink = Automatic;
    bool blank() const { return mesh == paper && picture.isEmpty(); }
    bool operator==(const Backdrop &) const = default;
};
// The keyboard at the lower edge of the video. The effects are in percent.
struct Piano {
    static constexpr Range tall{12, 35};
    static constexpr int farthest = 600000;
    static constexpr int colours = 16; // see glows
    bool on = false;
    QString midi;  // used instead of the notes of the score, may be empty
    int shift = 0; // ms by which it plays later
    int height = 22;
    int colour = 0; // 0 takes it from the background
    int bar = 60, beam = 60, sparks = 60, smoke = 60;
    int rows() const { return 1080 * height / 100; } // of a picture with 1080
    bool operator==(const Piano &) const = default;
};
struct Edit {
    int intro = 2000, boundary = -1, margin = 64, count = 0, fade = 300, fps = 30;
    Pose base;
    QMap<int, int> groups, offsets;
    QMap<int, Pose> poses, keys;
    int motion = 300, titleZoom = 100;
    bool markFirst = true; // systems with a rehearsal mark start a new screen
    // Position in the audio file that is heard when the score starts. A negative
    // value starts the audio later. audioEnd is a position in the same file.
    QString audioPath;
    int audioStart = 0, audioEnd = 0;
    QString maskPath;
    bool reverse = false;
    bool fadeIn = true;  // also at the very start of the video, from blank
    bool fadeOut = true; // also from the last screen to blank
    Backdrop backdrop;
    Piano piano;
    Cover cover;
    bool plain() const { return backdrop.blank() && !piano.on; } // black on white
    bool operator==(const Edit &) const = default;
};
// The settings of look for the piece of edit. What was made for this one piece
// stays: its screens, keyframes, audio, MIDI file and thumbnail.
Edit restyled(const Edit &edit, Edit look);
// The same for a thumbnail: its texts and the place in the score stay, and also
// the character if look has none.
Cover restyled(const Cover &cover, Cover look);
// Lets the score start at another position of its audio file. The sound still ends
// where it did in the file.
void startAudio(Edit &, int start);
struct Scene {
    int first, count, ms;
    double scale;
    int measure = 0; // number of the first measure on the screen
};
// The transition running at one moment. Screens are scene indexes, Title or Blank.
struct Change {
    enum { Blank = -2, Title = -1 };
    int start = 0, length = 0, from = 0, to = 0;
    explicit operator bool() const { return length > 0; }
};
struct Plan {
    Edit edit;
    QList<Scene> scenes;
    int intro = 0, duration = 0, scoreDuration = 0;
    double cut = 0;
    int stage = 1080; // height of the part for the score, above the piano
    int index(int videoMs) const;
    Change change(int videoMs) const;
    int sceneStart(int i) const { return intro + scenes[i].ms; }
    int sceneEnd(int i) const { return i + 1 < scenes.size() ? sceneStart(i + 1) : duration; }
    int adjacent(int videoMs, int direction) const;
    int soundAt(int videoMs) const; // position in the audio file, or -1 for silence
    int videoAt(int soundMs) const;
};
using Data = std::shared_ptr<Assets>;
// Printed measure numbers from a MusicXML file, in the order of the score.
QList<int> readNumbers(const QString &);
Credits readCredits(const QString &);
// Reads a MIDI file, in the order of time.
QList<Note> readMidi(const QString &);
// By how many ms the other notes have to be later to go with the score.
int matchNotes(const QList<Note> &score, const QList<Note> &other);
void readPages(Assets &, const QStringList &, const QString &positions, QList<int> numbers = {});
Plan arrange(const Assets &, const Edit &);
// Takes back the splits, joins and offsets around one screen. Other parts stay.
Edit automaticAround(const Assets &, const Plan &, int scene);
Pose poseAt(const Plan &, int);
struct TitleBlock {
    QRectF box;
    int align = 0; // -1 left, 0 centre, 1 right
    QList<QRectF> lines;
    bool beside = false; // shares its rows with the block before it
};
// The score at one moment. Images in it are kept apart unless it is plain, because
// a dark background turns black to white.
struct Sheet {
    QImage notes;    // black on white
    QImage pictures; // on a transparent layer, null if there are none
};
struct Ground;
class Keyboard;
class Renderer {
    enum Layer { All, Notes, Pictures };
    Layer shown = All; // what region() draws of a page
    QCache<int, QSvgRenderer> cache{6};
    const Assets &data;
    QImage mask;
    QString loadedPath;
    // The outgoing screen stands still, so one drawing serves the whole transition.
    Sheet outgoing;
    Edit outgoingEdit;
    int outgoingStart = -1;
    QList<TitleBlock> title; // found for titleCut
    double titleCut = -1;
    Sheet sheet; // of the last frame, most frames show the same one
    Edit sheetEdit;
    std::array<int, 3> sheetMoment{};
    Pose sheetPose;
    // What lies behind it, and both together.
    std::unique_ptr<Ground> bare, ground;
    std::unique_ptr<Keyboard> keyboard;
    QList<Note> played;
    QImage stage;
    Edit groundEdit;
    QSvgRenderer *page(int);
    void region(QPainter &, int page, QRectF source, QRectF target, const QImage &mask, QRectF maskArea);
    void drawTitle(QPainter &, const Plan &);
    void drawScene(QPainter &, const Plan &, int, int);
    QImage part(Layer, QSize, const Plan &, int, int);
    Sheet scene(QSize, const Plan &, int, int);
    void blend(QImage &, const QImage &previous, const Edit &, double progress);
    bool drawSheet(QSize, const Plan &, int ms); // tells whether it is another one
    bool prepareGround(QSize, const Edit &);

  public:
    explicit Renderer(const Assets &);
    ~Renderer();
    // A frame that looks like the last one is the same image.
    QImage frame(const Plan &, int ms, int width = 1920);
    QImage slanted(int first, QSize, double angle);
};
// Returns a copy of the score without VST effects, or the score itself if it
// has none. Only the sound settings differ; the notation is taken over as it is.
QString withoutEffects(const QString &score, const QString &copy);
Data importFile(const QString &, const Tools &, Progress &);
// Moves a finished video into place, replacing an older one. If that one is in
// use, the video gets a new name instead. Returns the final path.
QString placeVideo(const QString &made, const QString &dest);
QString exportVideo(const Assets &, const Plan &, const QString &, const QString &, Progress &);
struct Match {
    int start = 0, end = 0, length = 0;
    double score = 0; // how well the attacks line up, 1 = identical
    int drift = 0;    // how far the performance runs apart by the end
    bool matched = false;
};
Match matchLoudness(const QVector<qint16> &reference, const QVector<qint16> &other, int rate,
                    const Progress &);
QString decodeAudio(Assets &, const QString &, const QString &ffmpeg, Progress &);
Match matchAudio(const Assets &, const QString &wav, const QString &ffmpeg, Progress &);
// A published build of FFmpeg that the program can fetch.
struct FfmpegBuild {
    QString version;
    QUrl url;
    qint64 size;
    QByteArray sha256;
};
const FfmpegBuild &ffmpegBuild();
// Downloads it into the folder and returns the path of ffmpeg.exe.
QString installFfmpeg(const FfmpegBuild &, const QString &folder, Progress &);
void runTool(const QString &exe, const QStringList &, Progress &, int timeout);
QImage readMask(const QString &);
// Images to choose from: those of the program and the ones the user added.
namespace Gallery {
enum Kind { Transitions, Backgrounds };
inline QString folder; // of the added images, empty for the usual place
QString home();        // the folder for everything the user adds to the program
QStringList files(Kind);
QString name(const QString &file);
bool added(const QString &file);
QString add(Kind, const QString &file); // copies it and returns the new path
void remove(const QString &file);
// Projects store the name of such an image instead of a path.
QString toProject(const QString &file);
QString fromProject(Kind, const QString &);
} // namespace Gallery
// The paths are stored relative to the folder of the file.
QJsonObject encodeEdit(const Edit &, const QDir &);
Edit decodeEdit(const QJsonObject &, const QDir &); // throws if anything is invalid
void saveProject(const Assets &, const Edit &, const QString &);
struct Project {
    QString source, hash;
    Edit edit;
};
Project loadProject(const QString &);
// Settings with a name, for every piece, see restyled(). Those of the video and
// those of the thumbnail are kept apart.
namespace Templates {
enum Kind { Video, Thumbnails };
struct Look {
    QString name;
    QString key;         // the same in every language and for both kinds
    Edit edit;           // for thumbnails only its cover counts
    QString about = {};  // tells what it is good for
    bool preset = false; // comes with the program
    QString group = {};  // heading in the list of presets
};
QList<Look> presets(Kind);   // the first one has the usual settings
QList<Cover> formerCovers(); // of the presets up to version 0.2.0
QList<Look> own(Kind);       // those that can be used, by name
Edit apply(Kind, const Edit &, const Look &);
bool contains(Kind, const QString &name);           // also finds the others
void save(Kind, const QString &name, const Edit &); // replaces one with the same name
void remove(Kind, const QString &name);
std::optional<Look> find(Kind, const QString &key);
// The key of the template for scores that are opened for the first time. It is
// empty until the user chooses one.
QString chosen(Kind);
void choose(Kind, const QString &key);
Edit fresh(); // the settings of such a score
// The thumbnail that goes with a template for the video. It has the same name,
// but the user's choice belongs to the user's choice.
std::optional<Look> partner(const Look &video);
bool plain(const Edit &); // the thumbnail looks as a template has made it
// A small picture of what a template makes of an invented score. May be called in
// any thread; throws if an image of the template is missing.
QImage sample(Kind, const Look &, QSize);
} // namespace Templates
