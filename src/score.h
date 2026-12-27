#pragma once
#include <QtCore>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QUrl>
#include <atomic>
#include <memory>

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
    QHash<QString, QString> sounds; // chosen audio file -> decoded WAV in temp
};
struct Pose {
    int zoom = 100, x = 0, y = 0;
    bool operator==(const Pose &) const = default;
};
// Settings of the thumbnail picture.
struct Cover {
    bool named = false; // title and subtitle were entered; otherwise the score gives them
    QString title, subtitle;
    QString japanese, latin;                        // fonts, empty for the default ones
    QString figure;                                 // image of a character, may be empty
    int mesh = 7;                                   // index in meshes(), 7 is the morning sky
    QString picture;                                // image used instead of the mesh, may be empty
    int first = -1;                                 // first of the four systems, -1 finds the busiest
    int blur = 60;                                  // percent, strongest behind the text
    int textZoom = 100;                             // percent
    int figureZoom = 100, figureX = 0, figureY = 0; // percent, percent of the picture
    bool operator==(const Cover &) const = default;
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
    bool fadeIn = true;  // also from blank to the title, and from the title to the score
    bool fadeOut = true; // also from the last screen to blank
    Cover cover;
    bool operator==(const Edit &) const = default;
};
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
class Renderer {
    QCache<int, QSvgRenderer> cache{4};
    const Assets &data;
    QImage mask;
    QString loadedPath;
    // The outgoing screen stands still, so one drawing serves the whole transition.
    QImage outgoing;
    Edit outgoingEdit;
    int outgoingStart = -1;
    QList<TitleBlock> title; // found for titleCut
    double titleCut = -1;
    QSvgRenderer *page(int);
    void region(QPainter &, int page, QRectF source, QRectF target, const QImage &mask, QRectF maskArea);
    void drawTitle(QPainter &, const Plan &);
    void drawScene(QPainter &, const Plan &, int, int);
    QImage scene(QSize, const Plan &, int, int);
    void blend(QImage &, const QImage &previous, const Edit &, double progress);

  public:
    explicit Renderer(const Assets &a) : data(a) {}
    QImage frame(const Plan &, int ms, int width = 1920);
    QImage slanted(int first, QSize);
};
// A background made of colours that flow into each other.
struct Mesh {
    struct Point {
        int x, y; // hundredths of the picture
        QRgb colour;
    };
    const char *japanese, *inEnglish;
    bool dark; // light notes and text on it
    QList<Point> points;
    QImage draw(QSize) const;
};
const QList<Mesh> &meshes();
// The first of the consecutive systems with the most notes, accidentals and beams.
int busiest(const Assets &, int count = 4);
// Reads the image of a character without its transparent border.
QImage readFigure(const QString &);
// Reads an image so that it fills the thumbnail. The rest is cut off evenly.
QImage readBackground(const QString &);
// The default fonts of the thumbnail.
extern const QString japaneseFont, latinFont;
// Draws thumbnails and keeps the parts that take time.
class Thumbnail {
    Data data;
    Renderer renderer;
    QImage notes, background, figure;
    QString figurePath, backgroundPath;
    int notesFirst = -1, meshIndex = -1;
    bool dark = false; // the background; it decides the colour of the notes and the text

  public:
    static constexpr QSize size{1280, 720};
    explicit Thumbnail(Data);
    QImage draw(const Cover &);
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
QStringList files(Kind);
QString name(const QString &file);
bool added(const QString &file);
QString add(Kind, const QString &file); // copies it and returns the new path
void remove(const QString &file);
// Projects store the name of such an image instead of a path.
QString toProject(const QString &file);
QString fromProject(Kind, const QString &);
} // namespace Gallery
void saveProject(const Assets &, const Edit &, const QString &);
struct Project {
    QString source, hash;
    Edit edit;
};
Project loadProject(const QString &);
