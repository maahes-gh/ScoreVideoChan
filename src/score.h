#pragma once
#include <QtCore>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QUrl>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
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
        Joining,
        Audio,
        BasicAudio,
        Encoding,
        Decoding,
        Matching,
        Downloading
    };
    std::atomic<Stage> stage{Preparing};
    std::atomic<int> encoder{0}; // that is used for a video, see film.h
    void check() const {
        if (cancel)
            throw say("中止しました。", "Cancelled.");
    }
};
struct Tools {
    QString engine, ffmpeg;
    // Automatic tries the sounds of the score and takes the standard ones if they fail.
    enum Sound { Basic, Automatic, Original } sound = Basic;
    QStringList basicScores; // hashes of those that failed, which Automatic does not try again
};
// One element of a page, which can be drawn by itself.
struct Drawn {
    // What it does when the music gets to it, see Ribbon
    enum Kind {
        Fixed,  // is always there, such as the lines of a staff
        Header, // the same, and repeated at the start of every system
        Head,
        Stem,
        Hook,
        Before, // stands to the left of its note
        After,  // stands to its right
        Long,   // reaches across several notes
        Silent, // comes with a note but does not sound
        Words,  // the same, and may consist of several parts
        Picture
    };
    QString id;
    Kind kind;
    QRectF box;
    int system = -1; // that it belongs to, -1 for the texts of the page
};
struct Page {
    QByteArray svg;
    QRectF box;
    QByteArray notes, pictures; // the same in two parts, empty without images on the page
    QList<Drawn> drawn;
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
    QRectF staves;        // without what is above and below them
    bool follows = false; // goes on with the line of the one before it, see Unbroken
};
// Title and composer as written in the score.
struct Credits {
    QString title, composer;
};
struct Run {
    int system, ms;
};
// A measure on its page, in the order of the score.
struct Measure {
    int system;
    double left, right;
};
// Where something sounds. The steps are in the order of time and may repeat places.
struct Step {
    int ms, system;
    double x;
};
// A note for the piano below the score.
struct Note {
    static constexpr int lowest = 21, highest = 108; // the keys of a piano
    int ms, end, key;
    int loud; // 1-127
    int hand; // number of the staff or track, 0 is the upper one
};
// The pages of a score and the places of everything on them.
struct Engraving {
    QList<Page> pages;
    QList<System> systems;
    QList<Measure> measures;
    QList<Step> steps; // empty if the notation program did not write them
    double firstStaff = 0;
    double unit = 1; // of the pages, compared with those of MuseScore Studio 4.7
};
// The same score without any line breaks, for a video in which it runs: an octave line or a
// slur goes on where a page would begin it again. Each of its systems is only a part of the
// line, because one picture of all of it would be too large. See line.h.
struct Unbroken : Engraving {
    QList<Music::Bar> bars;
};
// Where the times of a score are in audio with another tempo. Between its points everything is
// even, and beyond them it goes on with the tempo of the score.
struct Timing {
    QList<QPair<int, int>> points; // ms of the score and ms from the same beginning, both rise
    bool isEmpty() const { return points.isEmpty(); }
    double at(double ms) const;
    double back(double ms) const;
    bool operator==(const Timing &) const = default;
};
class Ribbon;
struct Assets;
// Everything about a score that can be copied.
struct Piece : Engraving {
    std::shared_ptr<QTemporaryDir> temp = std::make_shared<QTemporaryDir>();
    QString source, audio, hash;
    Credits credits;
    Music music;
    bool basicAudio = false;
    QList<Run> runs; // empty if there are only notes from a MIDI file
    QList<int> beats;
    int duration = 0;
    double headerEnd = 0;
    std::shared_ptr<const Unbroken> line; // null if it could not be made
    QImage titleMask;
    QRectF titleArea;
    QHash<QString, QString> sounds;    // chosen audio file -> decoded WAV in temp
    QList<Note> notes;                 // of the score, empty if it could not be converted
    QHash<QString, QList<Note>> midis; // chosen MIDI file -> its notes
    Timing timing;                     // that all times follow
    std::shared_ptr<Assets> original;  // with the times of the score, null if this is the one
    bool printed() const { return !systems.isEmpty(); } // there is a score to be seen
};
struct Assets : Piece {
    // What draws the notes one by one, as one line and on their pages. Made when it is needed
    // for the first time, see flow.h.
    mutable std::mutex ribbonGuard;
    mutable std::array<std::shared_ptr<Ribbon>, 2> ribbons;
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
// The score as one line that runs through the picture instead of one screen after the
// other. The notes appear as they sound.
struct Flow {
    static constexpr Range places{20, 80};
    bool on = false;
    int ahead = 0;  // how clear the notes are before they sound, in percent
    int light = 15; // around those that have just sounded, in percent
    int place = 50; // where in the picture they sound, in percent of its width
    int tint = 100; // how much those that have just sounded take the colour of the light
    int past = 100; // how clear the notes are a while after they sounded
    int lines = 60; // how clear the staves are, so that the notes stand out
    int edges = 8;  // over which part of the width the score fades out at both ends
    static constexpr int widest = 30;
    bool grows = false; // the notes appear like this, but on screens that stand still
    bool waits() const { return on || grows; } // so that every moment looks different
    bool operator==(const Flow &) const = default;
};
// An image of the user that lies over the background.
struct Overlay {
    static constexpr Range zooms{10, 400}, moves{-100, 100};
    QString picture;  // empty without one
    int blend = 0;    // index in blends()
    int opacity = 50; // percent
    enum Fit { Fill, Whole, Tiles };
    int fit = Fill;
    int zoom = 100, x = 0, y = 0; // percent, the place is that of its middle
    int blur = 0, rim = 0;        // percent, the rim is where it fades out at its edges
    bool on() const { return !picture.isEmpty(); }
    bool operator==(const Overlay &) const = default;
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
    // Whether the notes that sound make it lighter, low and loud ones most, and how much
    bool sounds = false;
    int breath = 40;
    Overlay over;
    bool bare() const { return mesh == paper && picture.isEmpty(); } // below the image on top
    bool blank() const { return bare() && !over.on(); }
    bool moving() const { return dynamics || keys || sounds; }
    bool operator==(const Backdrop &) const = default;
};
// The keyboard at the lower edge of the video. The effects are in percent.
struct Piano {
    static constexpr Range tall{12, 35};
    static constexpr int farthest = 600000;
    static constexpr int colours = 19; // see glows
    bool on = false;
    QString midi;  // used instead of the notes of the score, may be empty
    int shift = 0; // ms by which it plays later
    int height = 22;
    int colour = 0; // 0 takes it from the background
    int bar = 60, beam = 60, sparks = 60, smoke = 60;
    bool taller = false, brighter = false; // the light of louder notes
    bool keys = false;  // a new key turns the colour of the light as it does the background
    bool solid = false; // the keys have a height, and those that sound shine on the others
    bool hands = false; // each of them has a colour of its own
    int rows() const { return 1080 * height / 100; } // of a picture with 1080
    bool operator==(const Piano &) const = default;
};
// The notes as shapes that move above the keys, see visual.h.
struct Visual {
    static constexpr Range shares{20, 75}, leads{750, 12000}, widths{30, 130};
    static constexpr int usual = 2;      // for a piece without a score
    int kind = 0;                        // index in visuals(), 0 leaves it out
    enum Place { Below, Behind, Alone }; // seen from the score, which is left out if it is alone
    int place = Below;
    int share = 45;  // of the height above the keys, in percent, if it is below the score
    int lead = 3000; // ms that a note needs for its way, which is shown as a speed in percent
    static constexpr Range speeds{25, 400};
    static int leadOf(int speed) { return qRound(300000. / speed); }
    int speed() const { return qRound(300000. / lead); }
    int width = 80;                        // percent of a key
    int round = 60;                        // of the corners
    int glow = 50, trace = 50, lines = 30; // percent, the light, the sparks and the lines of pitches
    int finish = 0; // index in finishes(), of what the bars are made, 0 goes with the kind
    static constexpr Range surfaces{0, 200};
    int pattern = 100, gloss = 100; // percent of what the finish has
    int clear = 0;                  // percent, lets the background through
    // Where the notes go away, all in percent
    static constexpr Range strikes{0, 60}, reaches{20, 100}, nows{10, 90};
    int strike = 0;  // how high above the keys those that fall sound and vanish
    int reach = 100; // how far the others get after they sounded
    int now = 50;    // where in the width those that run sideways sound
    int fade = 0;    // over which part of their way they grow faint before that
    int rule = 0;    // the line where they sound
    // What helps to read them
    int bars = 30; // percent, the lines where the measures begin
    enum Numbers { Unnumbered, Every, Fours, Fives };
    int numbers = Unnumbered; // at those lines
    static constexpr Range sizes{60, 250};
    int numberSize = 100;
    enum Names { Nameless, Letters, Syllables, Solfege }; // C, ド, Do
    int names = Nameless;                                 // on the bars
    bool on() const { return kind > 0; }
    bool operator==(const Visual &) const = default;
};
// What a corner of the picture tells about the piece, see info.h.
struct Info {
    static constexpr Range sizes{60, 180};
    int look = 0; // index in infos(), 0 leaves it out
    enum Place { UpperLeft, UpperRight, LowerLeft, LowerRight };
    int place = UpperLeft;
    int size = 100;
    int colour = 0; // see glows
    bool title = true, mark = true, progress = true, time = false, measure = false;
    bool on() const { return look > 0; }
    bool below() const { return place >= LowerLeft; }
    bool right() const { return place == UpperRight || place == LowerRight; }
    bool operator==(const Info &) const = default;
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
// The card at the end of a Short, which tells where the whole video is. See finale.h.
struct Finale {
    static constexpr Range lengths{2000, 10000};
    int design = 0;      // index in finales(), 0 leaves it out
    int colour = 0;      // see glows
    int lasts = 4000;    // ms
    bool picture = true; // shows the thumbnail of the whole video
    bool named = false;  // the texts were entered, otherwise they are the usual ones
    QString title, subtitle;
    bool on() const { return design > 0; }
    bool operator==(const Finale &) const = default;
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
    // The video again, only what lies behind its score, or the moving notes and the keys
    enum Behind { Enlarged, Coloured, Tall };
    int behind = Enlarged;
    int frame = 0;  // around the video, index in rims()
    int decor = 0;  // behind the texts, index in decors()
    int colour = 0; // of both, see glows
    Finale finale;
    QString origin;    // the key of the template that its look comes from, may be empty
    bool score = true; // in front of the moving notes
    bool tall() const { return behind == Tall; }
    // Where a video that was not moved has its middle, in percent of the height
    int middle() const { return tall() ? 27 : 50; }
    bool operator==(const Shorts &) const = default;
};
// What the description of the video says about this piece. The names of the chapters
// belong to the rehearsal marks in the order in which they are played.
struct Caption {
    bool named = false; // the facts were entered; otherwise the score gives them
    QString title, subtitle, composer, arranger, lyricist;
    QString heading; // the title of the video if it was written by hand
    QString comment;
    QMap<int, QString> names;
    QSet<int> without; // marks that are no chapters
    bool operator==(const Caption &) const = default;
};
// How one screen gives way to the next, see passage.h.
struct Crossing {
    int fade = 300; // ms, 0 is a cut
    QString maskPath;
    bool reverse = false;
    int travel = 0; // see travels(), of which one leaves no use for the image
    enum Pace { Lively, Gentle, Steady };
    int pace = Lively;
    int sheets = 0; // plain ones that run ahead of the new screen, up to 2
    bool operator==(const Crossing &) const = default;
};
// How the piece looks, or a part of it. The keys of the maps are runs.
struct Appearance : Crossing {
    int margin = 64, count = 0;
    Pose base;
    QMap<int, int> groups, offsets;
    QMap<int, Pose> poses;
    int motion = 300;      // ms from one keyframe to the size and place of the next
    bool markFirst = true; // systems with a rehearsal mark start a new screen
    Flow flow;
    Backdrop backdrop;
    Piano piano;
    Visual visual;
    QString origin; // the key of the template that it comes from, may be empty
    // Black on white
    bool plain() const { return backdrop.blank() && !backdrop.moving() && !piano.on && !visual.on(); }
    bool printed() const { return !visual.on() || visual.place != Visual::Alone; } // shows the score
    int floor() const { return 1080 - (piano.on ? piano.rows() : 0); }             // where the keys begin
    // The height for the score, above the moving notes and the piano
    int stage() const {
        return visual.on() && visual.place == Visual::Below ? floor() * (100 - visual.share) / 100
                                                            : floor();
    }
    bool operator==(const Appearance &) const = default;
};
// From some time on, the piece looks different. The keys of the piano follow the same notes
// all the time.
struct Act : Appearance {
    static constexpr int shortest = Extent::shortest, most = 200;
    int ms = 0; // of the music
    bool own = false;
    Crossing entrance; // the way into it if it has one of its own
    // Otherwise it is that of its screens, with the time that a change of everything needs.
    Crossing enters() const;
    bool operator==(const Act &) const = default;
};
// The whole video. It begins with its own appearance, and the acts follow in the order of time.
struct Edit : Appearance {
    int intro = 2000, boundary = -1, fps = 30, titleZoom = 100;
    static constexpr int finest = 2;
    int fine = 1;         // times as many pixels each way as in HD, 2 is 4K
    QMap<int, Pose> keys; // by the time of the music
    // Position in the audio file that is heard when the score starts. A negative
    // value starts the audio later. audioEnd is a position in the same file.
    QString audioPath;
    int audioStart = 0, audioEnd = 0;
    Timing timing;       // where its measures are if its tempo is not that of the score
    bool fadeIn = true;  // also at the very start of the video, from blank
    bool fadeOut = true; // also from the last screen to blank
    Info info;
    Opening opening;
    Ending ending;
    Cover cover;
    Extent extent;
    Shorts shorts;
    Caption caption;
    QList<Act> acts;
    // By the number of the act, 0 is the beginning
    const Appearance &look(int act) const {
        return act < 1 || act > acts.size() ? static_cast<const Appearance &>(*this) : acts[act - 1];
    }
    Appearance &look(int act) {
        return act < 1 || act > acts.size() ? static_cast<Appearance &>(*this) : acts[act - 1];
    }
    bool plain() const { return Appearance::plain() && !info.on(); }
    bool operator==(const Edit &) const = default;
};
// The settings for one act as if the whole piece looked like it, and back again.
Edit partOf(const Edit &, int act);
Edit withPart(const Edit &, int act, Edit part);
// Puts the acts in order and leaves out those that would be shown for too short a time.
void tidyActs(Edit &, int duration);
// The settings of look for the piece of edit. What was made for this one piece stays: its
// screens, keyframes, audio, MIDI file, the words of its title, its thumbnail and all about
// its export.
Edit restyled(const Edit &edit, Edit look);
// An end card that looks like the second one and says and shows what the first one does.
Ending restyled(const Ending &ending, const Ending &look);
// The same for a thumbnail: its texts and the place in the score stay, and also
// the character if look has none.
Cover restyled(const Cover &cover, Cover look);
// For a Short, its texts and the part of the piece stay, and what the last card says.
Shorts restyled(const Shorts &shorts, Shorts look);
// Lets the score start at another position of its audio file. The sound still ends
// where it did in the file.
void startAudio(Edit &, int start);
struct Scene {
    int first, count, ms;
    double scale;
    int measure = 0; // number of the first measure on the screen
    int act = 0;
    bool operator==(const Scene &) const = default;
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
    int top = 0, stage = 1080; // the rows for the score, above the moving notes and the piano
    double middle() const { return (top + stage) / 2.; }
    void measure();               // finds these rows for the settings
    int from = 0, to = 0;         // the part that is shown, everything unless it was cut
    int index(int videoMs) const; // of the scene, Change::Title or Change::Closing
    Change change(int videoMs) const;
    int musicEnd() const { return duration - outro; }
    bool inMusic(int videoMs) const { return videoMs >= intro && videoMs < musicEnd(); }
    int sceneStart(int i) const { return intro + scenes[i].ms; }
    int sceneEnd(int i) const { return i + 1 < scenes.size() ? sceneStart(i + 1) : musicEnd(); }
    // The time on the clock of the end card, which waits until the transition has come some way.
    int closingLead() const { return qMin(edit.look(acts() - 1).fade, outro / 2) * 3 / 5; }
    int closingTime(int videoMs) const { return qMax(0, videoMs - musicEnd() - closingLead()); }
    // Which appearance a screen has. The title goes with the beginning, the end card with the end.
    int actOf(int index) const;
    int act(int videoMs) const { return actOf(index(videoMs)); }
    int acts() const { return scenes.empty() ? 1 : scenes.last().act + 1; }
    std::pair<int, int> span(int act) const; // its first screen and the one behind its last
    int actStart(int act) const { return act > 0 ? sceneStart(span(act).first) : intro; }
    int actEnd(int act) const { return sceneEnd(span(act).second - 1); }
    Plan part(int act) const;           // the same screens, but edit is what partOf() gives
    Plan scoreOnly() const;             // without the keys, the moving notes and the corner
    bool crosses(const Change &) const; // from one act into another
    Crossing way(const Change &) const;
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
// Everything that a MIDI file tells if there is no score.
struct Midi {
    QList<Note> notes; // for the piano
    Music music;
    Credits credits;
    QList<int> beats; // the first of every measure
    int end = 0;      // ms, of its last note
    // The same notes, with those of the drums, as notation programs read them without moving
    // them onto a grid. Notes ring for as long as the pedal is held.
    QByteArray exact;
};
Midi readMidiFile(const QString &);
// By how many ms the other notes have to be later to go with the score.
int matchNotes(const QList<Note> &score, const QList<Note> &other);
void readPages(Assets &, const QStringList &, const QString &positions, QList<int> numbers = {});
// Reads where every note is. Leaves the steps empty if the file does not fit to the pages.
void readSteps(Engraving &, const QString &file);
QString titleOf(const Assets &); // or the name of the file if the score has none
Plan arrange(const Assets &, const Edit &);
void suitNotes(Appearance &); // for a piece that has only notes from a MIDI file
// Without the end card, which is of no use in a Short: YouTube lays nothing over it.
Plan upToMusic(Plan);
// Leaves only a part, with the fades at its ends.
Plan cut(Plan, const Extent &, const Music &);
// The part of the piece that a Short shows, followed by its card. The music ends before it.
Plan cut(const Plan &, const Shorts &, const Assets &);
// Takes back the splits, joins and offsets around one screen. Other parts stay.
Edit automaticAround(const Assets &, const Plan &, int scene);
Pose poseAt(const Plan &, int videoMs);
Pose poseOf(const Plan &, int scene, int videoMs); // also of a screen that is on its way out
// A new act that begins at a time of the music and still looks like the one before.
Edit divided(const Assets &, Edit, int ms);
// Without the beginning of an act. Both parts look like the one before it, or like itself.
Edit united(const Assets &, Edit, int act, bool likeLater);
// Lets the music between two times look like something else, whatever acts there were.
Edit dressed(const Assets &, Edit, int from, int to, const Appearance &);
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
class Setting;
class TitleCard;
// Where a system is on a screen, in pixels of a picture that is 1920 wide
struct Placed {
    int run;
    QPointF at;
    double factor;
};
QList<Placed> placed(const Assets &, const Plan &, int idx, int ms);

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
        QList<Scene> scenes; // a change of another act may move them without one of edit
        Pose pose;
        std::array<int, 3> what{}; // width, index and the time of a title or an end card
    };
    // Everything that is kept for one act.
    struct Scenery {
        int act = -1;
        Screen incoming, outgoing;
        Sheet sheet; // of the last frame, most frames show the same one
        Edit sheetEdit;
        QList<Scene> sheetScenes;
        std::array<int, 5> sheetMoment{};
        Pose sheetPose;
        // What lies behind it, and both together.
        std::unique_ptr<Setting> setting;
        QImage stage;
    };
    std::array<Scenery, 2> sceneries; // that of now and the one before or behind it
    Scenery *on = &sceneries[0];
    QList<TitleBlock> title; // found for titleCut
    double titleCut = -1;
    std::array<QImage, 2> blanks; // of white paper and of nothing
    std::unique_ptr<TitleCard> card;
    std::array<std::shared_ptr<Ribbon>, 2> ribbons; // of a score whose notes wait, by its kind
    // One moment of one act: the time, the screen, the transition within the act, and the time
    // for the score, which stands still while it is on its way out.
    struct Moment {
        int ms, index;
        Change change;
        int scoreMs;
    };
    QSvgRenderer *page(int);
    void region(QPainter &, int page, QRectF source, QRectF target, const QImage &mask, QRectF maskArea);
    void drawTitle(QPainter &, const Plan &);
    void drawScene(QPainter &, const Plan &, int, int);
    QImage part(Layer, QSize, const Plan &, int, int);
    Sheet designed(QSize, const Plan &, int idx, int ms); // the title or the end card
    Sheet waiting(QSize, const Plan &, int idx, int ms);  // for the music, see Ribbon
    Sheet scene(QSize, const Plan &, int, int);
    const Sheet &keep(Screen &, QSize, const Plan &, int, int);
    void blend(Sheet &next, Sheet previous, const Plan &, const Change &, int ms);
    void loadMask(const Crossing &, QSize);
    bool drawSheet(QSize, const Plan &, const Moment &); // tells whether it is another one
    void addInfo(QImage &, const Plan &, const Moment &);
    void enter(int act);
    QImage draw(QSize, const Plan &, const Moment &, bool empty = false); // or without the score
    QImage cross(QSize, const Plan &, const Change &, int ms);

  public:
    explicit Renderer(const Assets &);
    ~Renderer();
    // A frame that looks like the last one is the same image.
    QImage frame(const Plan &, int ms, int width = 1920);
    QImage slanted(int first, QSize, double angle);
    // How much there is of what moves with the music.
    static double shareOf(int ms, int index, const Change &);
    // The score of an act that the last frame shows, null if it is plain.
    const Ground *behind(int act = 0) const;
};
// Returns a copy of the score without VST effects, or the score itself if it
// has none. Only the sound settings differ; the notation is taken over as it is.
QString withoutEffects(const QString &score, const QString &copy);
inline const QStringList midiTypes{"mid", "midi"};
Data importFile(const QString &, const Tools &, Progress &); // a score or a MIDI file
// Moves a finished video into place, replacing an older one. If that one is in
// use, the video gets a new name instead. Returns the final path.
QString placeVideo(const QString &made, const QString &dest);
// Writes the part of the plan into an MP4 file, the usual video or an upright one.
struct Film {
    const Assets &assets;
    const Plan &plan;
    QString ffmpeg, dest;
    const Shorts *shorts = nullptr;
    bool card = false; // the graphics card compresses, if it can
    static constexpr QSize hd{1920, 1080};
    QSize size() const;
    int frames() const;
};
QString exportVideo(const Film &, Progress &); // returns the final path
struct Match {
    int start = 0, end = 0, length = 0;
    double score = 0; // how well the attacks line up, 1 = identical
    int drift = 0;    // how far the audio runs apart by the end
    bool matched = false;
    Timing timing; // where the measures are if the tempo is another one, counted from the start
};
// The times are those of the measures.
Match matchLoudness(const QVector<qint16> &reference, const QVector<qint16> &other, int rate,
                    const Progress &, const QList<int> &times = {});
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
// The same in two parts, for a program that is fed on the way
void startTool(QProcess &, const QString &exe, const QStringList &);
void finishTool(QProcess &, Progress &, int timeout);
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
enum Kind { Video, Thumbnails, Uprights };
inline constexpr std::array kinds{Video, Thumbnails, Uprights};
struct Look {
    QString name;
    QString key;          // the same in every language
    Edit edit;            // of the others only the cover or the Short counts
    QString about = {};   // tells what it is good for
    bool preset = false;  // comes with the program
    QString group = {};   // heading in the list of presets
    QString upright = {}; // the key of the layout for Shorts that goes with a video
    QString cover = {};   // that of its thumbnail, if it is another one
};
QString nameOf(Kind);            // in files
QList<Look> presets(Kind);       // the first one has the usual settings
QList<Cover> formerCovers();     // of the presets up to version 0.2.0
QList<Look> own(Kind);           // those that can be used, by name
QString &originIn(Kind, Edit &); // the key of the template that the look began with
Look named(Look, Kind);          // its settings tell where they come from
Edit apply(Kind, const Edit &, const Look &);
// The settings without those that belong to a piece or to another window.
Edit only(Kind, const Edit &);
// Whether the settings are those of the template.
bool fits(Kind, const Edit &, const Look &);
QString match(Kind, const Edit &);                  // the key of a template that fits, or nothing
inline const QString standard = "preset/standard";  // has the usual settings
inline const QString standardNotes = "preset/bars"; // for a piece that has only notes
bool contains(Kind, const QString &name);           // also finds the others
void save(Kind, const QString &name, const Edit &); // replaces one with the same name
void remove(Kind, const QString &name);
std::optional<Look> find(Kind, const QString &key);
// The key of the template for scores that are opened for the first time. It is
// empty until the user chooses one.
QString chosen(Kind);
void choose(Kind, const QString &key);
Edit fresh(bool printed = true); // the settings of such a score, or of one from a MIDI file
// The thumbnail or the Short that goes with a template for the video. The user's choice
// belongs to the user's choice.
std::optional<Look> partner(Kind, const Look &video);
bool plain(Kind, const Edit &); // it looks as a template has made it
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
