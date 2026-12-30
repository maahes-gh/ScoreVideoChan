#include "finale.h"
#include "designs.h"
#include "ending.h"

// How the last card of a Short is laid out, and its designs. The player of YouTube covers
// about the lowest fifth and a strip at the right, so everything stays above and the arrow
// ends where the link to the related video is.
namespace {
using namespace Faces;
using namespace Ornaments;

struct Layout {
    Face face = clear, small = clear;
    double size = 112;
    Edge edge = Thin;
    double align = .5;
    double centre = .4;               // of everything above the arrow, in parts of the height
    double wide = 1480;               // the picture
    double left = side, right = side; // margins of the texts
    double rule = 0;                  // room for a line below the message
    double below = 0;                 // more room below the picture
    double tilt = 0;                  // of the picture, in degrees
    double delay = .2;
};

// The card at one moment.
class Frame {
  public:
    Frame(Board &board, const QImage &p) : b(board), picture(p) {}

    struct Placed {
        const Shape *title = nullptr, *request = nullptr;
        QPointF titleAt, requestAt;
        QRectF video, all; // the picture, and it together with the texts
        double rule = 0;
        Layout layout;
        QRectF words() const { return title ? title->area.translated(titleAt) : QRectF(); }
    };
    Placed place(const Layout &);
    void write(const Placed &);
    void show(const QRectF &box, const Layout &);
    void point(double from, double delay); // the arrow, from below this height

    Board &b;
    const QImage &picture;
};

Frame::Placed Frame::place(const Layout &l) {
    Placed result;
    result.layout = l;
    const double width = W - l.left - l.right, unit = b.scale, apart = 62 * unit;
    const auto text = [&](const QString &words, const Face &face, double size) {
        return words.isEmpty() ? nullptr : &b.shape(words, face, size * unit, width, 2, l.align);
    };
    result.title = text(b.opening.title, l.face, l.size);
    result.request = text(b.opening.subtitle, l.small, 50);
    const double wide = picture.isNull() ? 0 : l.wide, high = wide * 9 / 16;
    double total = 0;
    for (const double part : {result.title ? result.title->area.height() + l.rule * unit : 0, high,
                              result.request ? result.request->area.height() : 0})
        total += part > 0 ? part + (total > 0 ? apart : 0) : 0;
    double y = b.H * l.centre - total / 2;
    const auto put = [&](const Shape *shape, QPointF &at) {
        if (!shape)
            return;
        at = {l.left + (width - shape->area.width()) * l.align, y};
        result.all |= shape->area.translated(at);
        y += shape->area.height();
    };
    put(result.title, result.titleAt);
    result.rule = y + l.rule * unit / 2 + 10 * unit;
    y += result.title ? l.rule * unit + apart : 0;
    if (wide > 0) {
        result.video = QRectF(l.left + (width - wide) * l.align, y, wide, high);
        result.all |= result.video;
        y += high + apart + l.below * unit;
    }
    put(result.request, result.requestAt);
    return result;
}

void Frame::write(const Placed &all) {
    const auto &l = all.layout;
    if (!all.video.isEmpty())
        show(all.video, l);
    if (all.title)
        b.write(*all.title, all.titleAt, b.colours.ink, l.delay, true);
    if (all.request)
        b.write(*all.request, all.requestAt, b.colours.soft, l.delay + .45, false);
    point(all.all.bottom(), l.delay + .7);
}

void Frame::show(const QRectF &box, const Layout &l) {
    b.p.save();
    b.p.translate(box.center());
    b.p.rotate(l.tilt * b.near(l.delay + .3, .9));
    b.p.translate(-box.center());
    screen(b, box, l.edge, l.delay + .25, picture);
    b.p.restore();
}

void Frame::point(double from, double delay) {
    const double part = b.in(delay, .8);
    if (part <= 0)
        return;
    const QPointF to(W * .15, b.H * .79);
    const QPointF start(W * .44, qMin(from + 70 * b.scale, to.y() - 260));
    const QPointF back = QPointF(150, -190); // where the line comes from at its end
    QPainterPath path(start);
    const double far = to.y() - start.y();
    path.cubicTo(start + QPointF(0, far * .5), to + back * qMin(1.6, far / 420), to);
    b.p.save();
    const double sway = 11 * b.swing(1.3) * qBound(0., (b.time - delay - .8) * 2, 1.);
    b.p.translate(back * (sway / 240));
    const double wide = 8 * b.scale;
    b.trace(path, b.colours.accent, wide, part);
    b.p.setOpacity(b.p.opacity() * qBound(0., part * 4 - 3, 1.));
    b.p.setPen(QPen(b.colours.accent, wide, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    b.p.setBrush(Qt::NoBrush);
    const double angle = std::atan2(back.y(), back.x()), arm = 54 * b.scale;
    const auto tip = [&](double turn) {
        return to + QPointF(std::cos(angle + turn), std::sin(angle + turn)) * arm;
    };
    b.p.drawPolyline(QPolygonF({tip(.62), to, tip(-.62)}));
    b.p.restore();
}

// ---------------------------------------------------------------- Designs

void centre(Frame &s) {
    const auto all = s.place({.rule = 44});
    if (all.title)
        s.b.rule(all.words().center().x(), all.rule, 130 * s.b.scale, s.b.colours.accent, 4 * s.b.scale,
                 s.b.in(.3));
    s.write(all);
}

void left(Frame &s) {
    const auto all =
        s.place({.face = heavy, .small = plex, .size = 132, .edge = Shifted, .align = 0, .wide = 1440});
    if (all.title)
        s.b.fillSquare(all.titleAt - QPointF(0, 64 * s.b.scale), 30 * s.b.scale * s.b.in(0),
                       s.b.colours.accent);
    s.write(all);
}

// Everything lies on a card like frosted glass.
void card(Frame &s) {
    const auto all = s.place({.face = rounded,
                              .small = plex,
                              .size = 92,
                              .edge = Round,
                              .wide = 1240,
                              .left = 300,
                              .right = 300,
                              .delay = .3});
    const auto &tone = s.b.colours;
    const double edge = 76 * s.b.scale;
    const auto box =
        (all.all | QRectF(W / 2 - 700, all.all.top(), 1400, 1)).adjusted(-60, -edge, 60, edge);
    const double part = s.b.near(0, 1);
    s.b.p.save();
    s.b.p.setOpacity(part);
    s.b.p.translate(0, 90 * (1 - part));
    s.b.shade(box, 60, 1);
    s.b.p.setBrush(faint(tone.dark ? tone.field : QColor(Qt::white), tone.dark ? .55 : .9));
    s.b.p.setPen(QPen(faint(tone.dark ? QColor(Qt::white) : tone.accent, .35), 3));
    s.b.p.drawRoundedRect(box, 60, 60);
    s.b.p.restore();
    s.write(all);
}

void band(Frame &s) {
    const auto all = s.place({.face = heavy, .small = plex, .size = 120, .rule = 60, .delay = .3});
    if (const auto area = all.words(); !area.isEmpty()) {
        const double room = 52 * s.b.scale, line = 5 * s.b.scale;
        const QRectF box(0, area.top() - room, W * s.b.in(0, 1), area.height() + 2 * room);
        s.b.p.fillRect(box, s.b.colours.field);
        s.b.p.fillRect(QRectF(0, box.bottom(), W * s.b.in(.2, 1), line), s.b.colours.accent);
    }
    s.write(all);
}

void marker(Frame &s) {
    const auto all = s.place({.face = rounded, .small = rounded, .size = 124, .edge = Round});
    if (all.title)
        highlight(s.b, {{{all.title, all.titleAt, QBrush(), .2, true}}, {}, {}});
    s.write(all);
}

void framed(Frame &s) {
    edges(s.b);
    s.write(
        s.place({.face = serif, .small = serif, .size = 112, .wide = 1360, .left = 220, .right = 220}));
}

void vertical(Frame &s) {
    // The words stand in columns above the picture, the message at the right.
    const Layout l{.edge = Open, .wide = 1500};
    const double unit = s.b.scale, room = s.b.H * .31, top = s.b.H * .1;
    double x = W - side - 60;
    const auto put = [&](const QString &text, double size, const QColor &colour, double delay,
                         bool title) {
        if (text.isEmpty())
            return;
        const auto &words = s.b.upright(text, spaced(brushed, .06), size * unit, room, 2);
        x -= words.area.width();
        s.b.write(words, {x, top}, colour, delay, title);
        x -= 54 * unit;
    };
    QString title = s.b.opening.title, request = s.b.opening.subtitle; // without the marks for lines
    title.remove(QChar(0x2060));
    request.remove(QChar(0x2060));
    put(title, 112, s.b.colours.ink, .2, true);
    s.b.line({x, top}, {x, top + room}, s.b.colours.accent, 3 * unit, s.b.in(0, 1.4));
    x -= 54 * unit;
    put(request, 46, s.b.colours.soft, .5, false);
    const QRectF video((W - l.wide) / 2, s.b.H * .435, l.wide, l.wide * 9 / 16);
    if (!s.picture.isNull())
        s.show(video, l);
    s.point(s.picture.isNull() ? top + room : video.bottom(), l.delay + .7);
}

// A field of colour rises to the middle of the picture.
void split(Frame &s) {
    const auto all = s.place({.face = heavy, .small = plex, .size = 128, .edge = Shifted, .delay = .35});
    const double level =
        all.video.isEmpty() ? all.words().bottom() + 60 * s.b.scale : all.video.center().y();
    const double y = s.b.H - (s.b.H - level) * s.b.in(0, 1.1);
    s.b.p.fillRect(QRectF(0, y, W, s.b.H - y), s.b.colours.field);
    s.b.p.fillRect(QRectF(0, y, W, 5 * s.b.scale), s.b.colours.accent);
    s.write(all);
}

void photograph(Frame &s) {
    s.write(s.place({.face = brushed,
                     .small = plex,
                     .size = 116,
                     .edge = Print,
                     .wide = 1380,
                     .rule = 30,
                     .below = 50,
                     .tilt = -3.5}));
}

void ripples(Frame &s) {
    const auto all = s.place({.face = serif, .small = clear, .size = 112, .edge = Round, .wide = 1380});
    rings(s.b, all.video.isEmpty() ? QPointF(W / 2, s.b.H * .4) : all.video.center());
    s.write(all);
}

void disc(Frame &s) {
    const auto all = s.place({.face = clear, .small = clear, .size = 112, .edge = Thin, .wide = 1400});
    const double part = s.b.near(0, 1.3), r = 860 * part;
    const QPointF at(W / 2, all.video.isEmpty() ? s.b.H * .4 : all.video.center().y());
    QLinearGradient shades(at - QPointF(0, r), at + QPointF(0, r));
    shades.setColorAt(0, faint(s.b.colours.accent, s.b.colours.dark ? .3 : .34));
    shades.setColorAt(1, faint(s.b.colours.second, .06));
    s.b.disc(at, r, shades);
    s.write(all);
}

void shapes(Frame &s) {
    confetti(s.b);
    s.write(s.place({.face = rounded, .small = rounded, .size = 116, .edge = Round, .wide = 1360}));
}

void glow(Frame &s) {
    const auto all = s.place({.face = spaced(broad, .04),
                              .small = spaced(clear, .06),
                              .size = 104,
                              .edge = Shining,
                              .wide = 1400});
    if (all.title)
        shine(s.b, {{{all.title, all.titleAt, QBrush(), .2, true}}, {}, {}});
    s.write(all);
}

void magazine(Frame &s) {
    const auto all = s.place(
        {.face = printed, .small = serif, .size = 148, .edge = Open, .align = 0, .wide = W - 2 * side});
    const double top = all.all.top() - 74 * s.b.scale;
    s.b.line({side, top}, {W - side, top}, s.b.colours.ink, 5 * s.b.scale, s.b.in(0, 1.1));
    s.b.line({side, top + 14 * s.b.scale}, {W - side, top + 14 * s.b.scale}, s.b.colours.ink,
             1.4 * s.b.scale, s.b.in(.1, 1.1));
    s.write(all);
}

struct Entry {
    Design words;
    Move move;
    void (*draw)(Frame &);
};
constexpr const char *plainGroup = "シンプル", *plainGroupE = "Simple", *boldGroup = "モダン",
                     *boldGroupE = "Modern", *styleGroup = "雰囲気", *styleGroupE = "Styles";

const QList<Entry> &entries() {
    static const QList<Entry> all{
        {{"なし", "None", "エンドカードを付けません。", "No end card.", plainGroup, plainGroupE},
         Still,
         nullptr},
        {{"センター", "Centred", "細い書体のメッセージの下に、本編のサムネイルを置きます。",
          "Light letters above the thumbnail of the whole video.", plainGroup, plainGroupE},
         Rise,
         centre},
        {{"カード", "Card", "すりガラスのような1枚のカードに、すべてをまとめます。",
          "Everything on one card like frosted glass.", plainGroup, plainGroupE},
         Fade,
         card},
        {{"細枠", "Thin frame", "画面の縁に沿って細い枠が描かれます。",
          "A thin frame is drawn along the edges.", plainGroup, plainGroupE},
         Letters,
         framed},
        {{"レフト", "Left", "太い文字を左にそろえ、サムネイルにはずらした色の影を付けます。",
          "Heavy letters at the left. The thumbnail has a solid shadow.", boldGroup, boldGroupE},
         Slide,
         left},
        {{"バンド", "Band", "淡い色の帯が画面を横切り、その上にメッセージを置きます。",
          "A pale band crosses the picture and carries the message.", boldGroup, boldGroupE},
         Wipe,
         band},
        {{"マーカー", "Highlighter", "丸みのある太い文字に、マーカーを引きます。",
          "Round, bold letters with the stroke of a highlighter.", boldGroup, boldGroupE},
         Letters,
         marker},
        {{"スプリット", "Split", "下から色の面が昇り、サムネイルの中ほどで止まります。",
          "A field of colour rises to the middle of the thumbnail.", boldGroup, boldGroupE},
         Rise,
         split},
        {{"シェイプ", "Shapes", "丸や四角の図形が、まわりで軽くはずみます。",
          "Circles, squares and waves bounce in around the card.", boldGroup, boldGroupE},
         Bounce,
         shapes},
        {{"縦書き", "Vertical", "右上にメッセージを縦に組みます。和の曲に。",
          "The message stands in Japanese columns at the upper right.", styleGroup, styleGroupE},
         Letters,
         vertical},
        {{"写真", "Photograph", "サムネイルを、少し傾いた白い縁の写真にします。",
          "The thumbnail is a photograph with a white rim, slightly turned.", styleGroup, styleGroupE},
         Rise,
         photograph},
        {{"波紋", "Ripples", "サムネイルのうしろに細い輪が広がり、ゆっくり揺れます。",
          "Thin rings spread behind the thumbnail and keep swaying.", styleGroup, styleGroupE},
         Focus,
         ripples},
        {{"サークル", "Circle", "淡い大きな円が、サムネイルのうしろに浮かびます。",
          "A large, pale disc lies behind the thumbnail.", styleGroup, styleGroupE},
         Focus,
         disc},
        {{"グロー", "Glow", "横に広い文字とサムネイルが、ほのかに光ります。暗い背景に合います。",
          "Wide letters and a thumbnail with a faint glow. Made for dark backgrounds.", styleGroup,
          styleGroupE},
         Focus,
         glow},
        {{"マガジン", "Magazine", "雑誌の1ページのように、罫線の下へ大きな文字を置きます。",
          "Large letters below a rule, like a page of a magazine.", styleGroup, styleGroupE},
         Rise,
         magazine},
    };
    return all;
}
} // namespace

const QList<Design> &finales() {
    static const auto all = [] {
        QList<Design> result;
        for (const auto &entry : entries())
            result.append(entry.words);
        return result;
    }();
    return all;
}

Finale wordsOf(const Finale &finale) {
    auto result = finale;
    if (finale.named)
        return result;
    result.title = say("本編はこちら", "Watch the full video");
    result.subtitle = say("左下のリンクからご覧いただけます", "Tap the link at the lower left");
    return result;
}

Finale restyled(const Finale &finale, const Finale &look) {
    auto result = finale;
    result.design = look.design;
    result.colour = look.colour;
    return result;
}

void paintFinale(QPainter &painter, TitleCard::Store &store, const Finale &finale, const Wording &fonts,
                 double seconds, double lasts, const Tone &tone, const QColor &accent,
                 const QImage &picture) {
    const auto &entry = entries()[finale.design];
    if (!entry.draw)
        return;
    const auto words = wordsOf(finale);
    Opening texts;
    texts.japanese = fonts.japanese;
    texts.latin = fonts.latin;
    texts.title = phrased(words.title);
    texts.subtitle = phrased(words.subtitle);
    const Colours colours(tone, accent, finale.colour);
    constexpr int stage = 1920 * Shorts::size.height() / Shorts::size.width();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    Board board(painter, store, texts, {seconds, lasts, stage, 160}, colours, entry.move);
    Frame sheet(board, finale.picture ? picture : QImage());
    entry.draw(sheet);
    painter.restore();
}
