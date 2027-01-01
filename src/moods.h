#pragma once
#include "stage.h"
#include "thumbnail.h"

// How the templates that come with the program are written down.
namespace Moods {
// A keyboard with its light. Without a height there is none.
struct Keys {
    int height = 0;
    int bar = 60, beam = 60, sparks = 60, smoke = 60;
    int colour = Glows::Beside; // of the light and, in its full strength, of the title
};

// The designs of the title, see designs(). Letters come in the way that goes with them
// unless there is a reason.
enum Titles {
    Printed,
    Centred,
    Small,
    LeftLine,
    Underlined,
    Filmed,
    Framed,
    Corners,
    Split,
    Blocks,
    Oversized,
    Highlighter,
    Tinted,
    Outlined,
    Card,
    Player,
    Circled,
    Diagonal,
    Shapes,
    Meter,
    StaffLines,
    Typed,
    Magazine,
    Band,
    Glowing,
    Profile,
    Vertical,
    Ornament,
    Retro,
    Panels,
    Thread,
    Opposite,
    Octave,
    Rings,
    Programme,
    Window,
    Obi,
    Moon,
    Strips,
    Quotes,
    Ticket
};
enum class Moves {
    Auto,
    Still,
    Fade,
    Rise,
    Letters,
    Slide,
    Wipe,
    Gather,
    Focus,
    Block,
    Type,
    Bounce,
    Trace
};
// What the music changes: the light of the background, its colour together with that of the
// keys, and the light above the keys.
// Solid keys can be seen from the front.
enum Effects { None, Loud = 1, Keyed = 2, Tall = 4, Bright = 8, Solid = 16, Breathing = 32 };
struct Style {
    int title = Printed;
    int effects = None;
    Moves moves = Moves::Auto;
    int sway = 0; // of the background, in percent, 0 is quiet on pale ones
};

// The transitions that move, see travels()
enum Travels { Left = 1, Up, Drift, Rise, Nearer, Farther, Staggered, Spring, Curtain, Turn };

// How a video moves and what is around the score. Without an image and a way it fades.
struct Motion {
    const char *image;
    int fade, intro, margin, motion;
    int mesh = Backdrop::paper;
    Keys keys = {};
    int sheets = 0, travel = 0;
    int ahead = still; // how clear the coming notes are if the score flows, see Flow
    static constexpr int still = -1;
};

// A mood of the music, for the video and the thumbnail that goes with it.
struct Mood {
    const char *id;
    QString name;
    Motion motion;
    Style style;
    QString aboutVideo;
    Cover cover;
    QString aboutCover;
};
struct Group {
    QString name;
    QList<Mood> moods;
};

// The fonts come with the program. The notes are pale unless they are the subject, so
// that there is one thing to look at. They are level where the picture is.
inline Cover cover(int mesh, const QString &japanese, const QString &latin, int title, int subtitle,
                   int blur, int strength, int tilt = Cover{}.tilt) {
    Cover c;
    c.mesh = mesh;
    c.japanese = japanese;
    c.latin = latin;
    c.titlePose.zoom = title;
    c.subtitlePose.zoom = subtitle;
    c.blur = blur;
    c.strength = strength;
    c.tilt = tilt;
    return c;
}

inline Cover low(Cover c) {
    c.low = true;
    return c;
}

inline Cover centred(Cover c) {
    c.titlePose.x = c.subtitlePose.x = 500;
    c.titleAlign = c.subtitleAlign = Cover::Centre;
    return c;
}

// The fonts by their looks
namespace Fonts {
inline const QString antique("Zen Antique"), old("Zen Old Mincho"), rounded("LINE Seed JP"),
    clear("IBM Plex Sans JP"), plain("Zen Kaku Gothic New"), geometric("Questrial"),
    slender("Tenor Sans"), carved("Marcellus"), wide("Krona One"), serif("Playfair Display");
}

QList<Group> newer(); // pale ones first, then the dark ones
constexpr int paleOfNewer = 4;

QList<Templates::Look> shows();    // the notes move, only for videos
QList<Templates::Look> uprights(); // the layouts for Shorts
QString uprightOf(const Mood &);   // the key of the one that goes with a mood
} // namespace Moods
