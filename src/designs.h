#pragma once
#include "board.h"

// The letters of the designs
namespace Faces {
inline constexpr Face plex{"IBM Plex Sans JP", "IBM Plex Sans JP"},
    heavy{"Zen Kaku Gothic New", "Zen Kaku Gothic New", QFont::Black},
    rounded{"LINE Seed JP", "LINE Seed JP", QFont::Bold}, serif{"Zen Old Mincho", "Tenor Sans"},
    carved{"Zen Old Mincho", "Marcellus"}, printed{"Zen Antique", "Playfair Display"},
    brushed{"Shippori Mincho B1", "Shippori Mincho B1", QFont::Bold},
    broad{"IBM Plex Sans JP", "Krona One"}, deco{"Kaisei Decol", "Limelight", QFont::Bold};

inline Face spaced(Face face, double spacing) {
    face.spacing = spacing;
    return face;
}
} // namespace Faces

inline QColor mixOf(const QColor &a, const QColor &b, double part) {
    const auto mix = [part](double x, double y) { return float(x + (y - x) * part); };
    return QColor::fromRgbF(mix(a.redF(), b.redF()), mix(a.greenF(), b.greenF()),
                            mix(a.blueF(), b.blueF()));
}

// What lies around the texts, for the title and for the end card.
namespace Ornaments {
void edges(Board &);       // a thin frame along the edges
void doubleEdges(Board &); // the same with two lines
void suns(Board &);        // discs that rise at the lower edge
void moonlight(Board &);
void octaves(Board &, double y, int count); // white keys
void lines(Board &, double y);              // a staff with a few notes
void rings(Board &, QPointF centre);
void meter(Board &, double y);
void ribbons(Board &);  // from the right, of different lengths
void leaning(Board &);  // a slanted field at the right
void confetti(Board &); // circles and squares
void passing(Board &);  // two sheets, of which a stripe stays
void shine(Board &, const Board::Placed &);
void highlight(Board &, const Board::Placed &);
void twoColours(Board &, Board::Placed &);
void ghost(Board &, const QString &text); // its outline, far too large
} // namespace Ornaments

// Each of these draws a title at the moment of its board.
namespace Designs {
void centre(Board &);
void small(Board &);
void left(Board &);
void underline(Board &);
void cinema(Board &);
void frame(Board &);
void corners(Board &);
void split(Board &);
void blocks(Board &);
void large(Board &);
void marker(Board &);
void gradient(Board &);
void outline(Board &);
void card(Board &);
void jacket(Board &);
void circle(Board &);
void slant(Board &);
void shapes(Board &);
void level(Board &);
void staff(Board &);
void typing(Board &);
void magazine(Board &);
void band(Board &);
void glow(Board &);
void profile(Board &);
void vertical(Board &);
void ornament(Board &);
void retro(Board &);
void sheets(Board &);
void thread(Board &);
void opposite(Board &);
void keys(Board &);
void ripples(Board &);
void programme(Board &);
void window(Board &);
void obi(Board &);
void moon(Board &);
void strips(Board &);
void quotes(Board &);
void ticket(Board &);
} // namespace Designs
