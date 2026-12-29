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
#include "music.h"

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
    Music music;
    bool basicAudio = false;
    QList<Page> pages;
    QList<System> systems;
    QList<Run> runs;
    QList<int> beats;
    int duration = 0;
    double headerEnd = 0, firstStaff = 0;
    double unit = 1; // of the pages, compared with those of MuseScore Studio 4.7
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
// Of an upright video, and of the enlarged one behind it.
inline constexpr Range videoZoom{40, 250}, enlarged{100, 300};
// How clear the notes behind a thumbnail are, in percent, and their slope in degrees.
inline constexpr Range notesStrength{0, 200}, notesTilt{0, 30};
// Two texts on a picture.
struct Wording {
    bool named = false; // title and subtitle were entered; otherwise the score gives them
    QString title, subtitle;
    QString japanese, latin; // fonts, empty for the default ones
    // Sizes are in percent and the places of the texts in tenths of a percent of the
    // picture. x is the place of the side that align names, y is the upper edge.
    static constexpr int automatic = -1;
    enum Align { Left, Centre, Right };
    Pose titlePose{100, automatic, automatic}, subtitlePose{100, automatic, automatic};
    int titleAlign = Left, subtitleAlign = Left;
    bool operator==(const Wording &) const = default;
};
// Settings of the thumbnail picture.
struct Cover : Wording {
    QString origin;   // the key of the template that its look comes from, may be empty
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
    // Whether the signs for soft and loud change its light and a new key its colour,
    // and how much in percent.
    bool dynamics = false, keys = false;
    int sway = 50;
    bool blank() const { return mesh == paper && picture.isEmpty(); }
    bool moving() const { return dynamics || keys; }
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
    bool taller = false, brighter = false; // the light of louder notes
    bool keys = false; // a new key turns the colour of the light as it does the background
    int rows() const { return 1080 * height / 100; } // of a picture with 1080
    bool operator==(const Piano &) const = default;
};
// The title at the start of the video, either as it is printed in the score or in one of
// the designs of the program, see opening.h.
struct Opening {
    int design = 0;          // index in designs(), 0 is the printed one
    int motion = 0;          // index in motions(), 0 goes with the design
    int colour = 0;          // see glows
    QString japanese, latin; // fonts, empty for those of the design
    // What belongs to the piece and to its maker
    bool named = false; // the first three were entered; otherwise the score gives them
    QString title, subtitle, credit;
    QString maker, icon; // who made the video, with the path of an image
    enum Shape { Round, Soft, Square };
    int shape = Round;              // of the icon
    static constexpr int still = 1; // the motion of a title that does not move
    bool printed() const { return design == 0; }
    bool moves() const { return !printed() && motion != still; }
    bool operator==(const Opening &) const = default;
};
// The end card: words of thanks after the music, with places for what YouTube lays over the
// last seconds of a video. See ending.h.
struct Ending {
    int design = 0;          // index in endings(), 0 leaves it out
    int motion = 0;          // index in motions(), 0 goes with the design
    int colour = 0;          // see glows
    QString japanese, latin; // fonts, empty for those of the design
    // What belongs to the maker and stays for the next videos. The name and the icon are
    // those of the title.
    static constexpr Range lengths{3000, 30000};
    static constexpr int most = 2; // videos
    int lasts = 10000;             // ms
    int videos = 1;
    bool button = true; // to subscribe
    bool named = false; // the texts were entered, otherwise they are the usual ones
    QString title, subtitle, heading;
    bool on() const { return design > 0; }
    bool operator==(const Ending &) const = default;
};
// The part of the piece that a video shows.
struct Extent {
    enum Kind { All, Bars, Times };
    static constexpr int shortest = 500; // ms
    int kind = All;
    int first = 1, last = 1; // printed numbers of measures
    int from = 0, to = 0;    // ms of the whole video
    bool operator==(const Extent &) const = default;
};
// An upright video: the usual one with texts above or below it, and enlarged behind it.
struct Shorts : Wording {
    static constexpr QSize size{1080, 1920};
    static constexpr int lightest = 50;
    Shorts() { titleAlign = subtitleAlign = Centre; }
    enum Place { Around, Above, Below };
    int place = Around; // of automatic texts, seen from the video
    Extent extent;
    Pose video;                                // distance from the middle in percent
    int corner = 0, shadow = 40;               // percent
    int blur = 60, strength = 100, zoom = 100; // of the enlarged video, zoom beyond filling
    int light = 0;                             // darker or lighter, in percent
    int ink = Backdrop::Automatic;
    bool operator==(const Shorts &) const = default;
};
// What the description of the video says about this piece. The names of the chapters
// belong to the rehearsal marks in the order in which they are played.
struct Caption {
    bool named = false; // the facts were entered; otherwise the score gives them
    QString title, subtitle, composer, arranger, lyricist;
    QString comment;
    QMap<int, QString> names;
    QSet<int> without; // marks that are no chapters
    bool operator==(const Caption &) const = default;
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
    int travel = 0; // see travels(), of which one leaves no use for the image
    enum Pace { Lively, Gentle, Steady };
    int pace = Lively;
    int sheets = 0;      // plain ones that run ahead of the new screen, up to 2
    bool fadeIn = true;  // also at the very start of the video, from blank
    bool fadeOut = true; // also from the last screen to blank
    Backdrop backdrop;
    Piano piano;
    Opening opening;
    Ending ending;
    QString origin; // the key of the template that the look comes from, may be empty
    Cover cover;
    Extent extent;
    Shorts shorts;
    Caption caption;
    // Black on white
    bool plain() const { return backdrop.blank() && !backdrop.moving() && !piano.on; }
    bool operator==(const Edit &) const = default;
};
// The settings of look for the piece of edit. What was made for this one piece stays: its
// screens, keyframes, audio, MIDI file, the words of its title, its thumbnail and all about
// its export.
Edit restyled(const Edit &edit, Edit look);
// An end card that looks like the second one and says and shows what the first one does.
Ending restyled(const Ending &ending, const Ending &look);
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
// The transition running at one moment. Screens are scene indexes or one of these.
struct Change {
    enum { Closing = -3, Blank = -2, Title = -1 };
    int start = 0, length = 0, from = 0, to = 0;
    explicit operator bool() const { return length > 0; }
};
struct Plan {
    Edit edit;
    QList<Scene> scenes;
    int intro = 0, outro = 0; // the title and the end card
    int duration = 0, scoreDuration = 0;
    double cut = 0;
    int stage = 1080;             // height of the part for the score, above the piano
    int from = 0, to = 0;         // the part that is shown, everything unless it was cut
    int index(int videoMs) const; // of the scene, Change::Title or Change::Closing
    Change change(int videoMs) const;
    int musicEnd() const { return duration - outro; }
    bool inMusic(int videoMs) const { return videoMs >= intro && videoMs < musicEnd(); }
    int sceneStart(int i) const { return intro + scenes[i].ms; }
    int sceneEnd(int i) const { return i + 1 < scenes.size() ? sceneStart(i + 1) : musicEnd(); }
    // The time on the clock of the end card, which waits until the transition has come some way.
    int closingLead() const { return qMin(edit.fade, outro / 2) * 3 / 5; }
    int closingTime(int videoMs) const { return qMax(0, videoMs - musicEnd() - closingLead()); }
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
QString titleOf(const Assets &); // or the name of the file if the score has none
Plan arrange(const Assets &, const Edit &);
// Without the end card, which is of no use in a Short: YouTube lays nothing over it.
Plan upToMusic(Plan);
// Leaves only a part, with the fades at its ends.
Plan cut(Plan, const Extent &, const Music &);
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
class TitleCard;
// What the music does to the ground: more or less light, degrees on the colour wheel, and
// a trace of colour for a grey one.
struct Mood {
    double light = 0, turn = 0, tint = 0;
    bool operator==(const Mood &) const = default;
};
class Renderer {
    enum Layer { All, Notes, Pictures };
    Layer shown = All; // what region() draws of a page
    QCache<int, QSvgRenderer> cache{6};
    const Assets &data;
    QImage mask;
    QString loadedPath;
    // Most screens stand still, so one drawing of each serves a whole transition.
    struct Screen {
        Sheet sheet;
        Edit edit;
        Pose pose;
        std::array<int, 3> what{}; // width, index and the time of a title or an end card
    };
    Screen incoming, outgoing;
    QList<TitleBlock> title; // found for titleCut
    double titleCut = -1;
    Sheet sheet; // of the last frame, most frames show the same one
    Edit sheetEdit;
    std::array<int, 5> sheetMoment{};
    Pose sheetPose;
    // What lies behind it, and both together.
    std::unique_ptr<Ground> bare, ground;
    std::unique_ptr<Keyboard> keyboard;
    std::unique_ptr<TitleCard> card;
    QList<Note> played;
    QImage stage, rest; // rest is the ground before the music changes it
    Mood mood;
    Edit groundEdit;
    QSvgRenderer *page(int);
    void region(QPainter &, int page, QRectF source, QRectF target, const QImage &mask, QRectF maskArea);
    void drawTitle(QPainter &, const Plan &);
    void drawScene(QPainter &, const Plan &, int, int);
    QImage part(Layer, QSize, const Plan &, int, int);
    Sheet designed(QSize, const Plan &, int idx, int ms); // the title or the end card
    Sheet scene(QSize, const Plan &, int, int);
    const Sheet &keep(Screen &, QSize, const Plan &, int, int);
    void blend(Sheet &next, Sheet previous, const Plan &, const Change &, int ms);
    bool drawSheet(QSize, const Plan &, int ms); // tells whether it is another one
    bool prepareGround(QSize, const Edit &);
    bool follow(const Plan &, int scoreMs); // the music, tells whether the ground is another one

  public:
    explicit Renderer(const Assets &);
    ~Renderer();
    // A frame that looks like the last one is the same image.
    QImage frame(const Plan &, int ms, int width = 1920);
    QImage slanted(int first, QSize, double angle);
    const Ground *behind() const { return bare.get(); } // the score, null if it is plain
};
// Returns a copy of the score without VST effects, or the score itself if it
// has none. Only the sound settings differ; the notation is taken over as it is.
QString withoutEffects(const QString &score, const QString &copy);
Data importFile(const QString &, const Tools &, Progress &);
// Moves a finished video into place, replacing an older one. If that one is in
// use, the video gets a new name instead. Returns the final path.
QString placeVideo(const QString &made, const QString &dest);
// Writes the part of the plan into an MP4 file, the usual video or an upright one.
struct Film {
    const Assets &assets;
    const Plan &plan;
    QString ffmpeg, dest;
    const Shorts *shorts = nullptr;
};
QString exportVideo(const Film &, Progress &); // returns the final path
struct Match {
    int start = 0, end = 0, length = 0;
    double score = 0; // how well the attacks line up, 1 = identical
    int drift = 0;    // how far the audio runs apart by the end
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
enum Kind { Transitions, Backgrounds, Figures, Icons };
inline QString folder; // of the added images, empty for the usual place
QString home();        // the folder for everything the user adds to the program
QStringList files(Kind);
QString name(const QString &file);
QString group(const QString &); // heading for it in a list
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
QList<Look> presets(Kind);       // the first one has the usual settings
QList<Cover> formerCovers();     // of the presets up to version 0.2.0
QList<Look> own(Kind);           // those that can be used, by name
QString &originIn(Kind, Edit &); // the key of the template that the look began with
Look named(Look, Kind);          // its settings tell where they come from
Edit apply(Kind, const Edit &, const Look &);
// The settings without those that belong to a piece or to the other window.
Edit only(Kind, const Edit &);
// Whether the settings are those of the template.
bool fits(Kind, const Edit &, const Look &);
QString match(Kind, const Edit &);                  // the key of a template that fits, or nothing
inline const QString standard = "preset/standard";  // has the usual settings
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
// Writes the settings and their images into a file for other people. It is named after
// the template.
inline const QString sharedType = "svtemplate";
void share(Kind, const Edit &, const QString &path);
// Reads such a file and adds it to the own templates, under another name if there is
// already one with its name.
std::pair<Kind, Look> receive(const QString &path);
// A small picture of what a template makes of an invented score. May be called in
// any thread; throws if an image of the template is missing.
QImage sample(Kind, const Look &, QSize);
} // namespace Templates
