// The layouts for Shorts that come with the program, and which of them goes with a template
// for the video. They have no colours of their own: those follow from the video.
#include "moods.h"
#include "upright.h"

using namespace Moods;
using namespace Fonts;

namespace {
enum Sides { Middle, Lefts };

struct Shape {
    int decor = Decors::None, frame = Rims::None, corner = 0, shadow = 40;
    int behind = Shorts::Coloured;
    int place = Shorts::Around;
    int title = 110, subtitle = 100; // sizes
    int video = 100;
    int strength = 100; // of the enlarged video
    Sides sides = Middle;
    bool score = true; // in front of moving notes
};
struct Layout {
    const char *id;
    QString name;
    QString japanese, latin;
    Shape shape;
    int end;
    QString about;
};
struct Family {
    QString name;
    QList<Layout> layouts;
};

QList<Family> families() {
    return {
        {say("明朝体", "Serifs"),
         {{"calm",
           say("静けさ", "Calm"),
           old,
           slender,
           {.frame = Rims::Line, .shadow = 20, .video = 92},
           Finales::Centred,
           say("動画の背景に、細い線で囲んだ動画だけを置きます。静かな曲に。",
               "Only the video with a thin line, on its own background. For quiet pieces.")},
          {"mount",
           say("台紙", "Mount"),
           old,
           carved,
           {.frame = Rims::White, .shadow = 45, .behind = Shorts::Enlarged, .video = 92, .strength = 45},
           Finales::Photograph,
           say("白い縁の写真のように、動画を台紙に貼ります。",
               "The video has a white rim, like a photograph on its mount.")},
          {"edged",
           say("細枠", "Thin frame"),
           old,
           carved,
           {.decor = Decors::Border, .shadow = 25},
           Finales::Framed,
           say("画面の縁に細い枠を引きます。クラシックに。",
               "A thin frame along the edges. For classical pieces.")},
          {"certificate",
           say("二重枠", "Double frame"),
           antique,
           serif,
           {.decor = Decors::DoubleBorder, .frame = Rims::Twice, .shadow = 0, .video = 92},
           Finales::Framed,
           say("画面と動画の両方を、二重の線で囲みます。古風な曲に。",
               "Double lines around the picture and the video. For old-fashioned pieces.")},
          {"tanzaku",
           say("和", "Japanese"),
           old,
           japaneseFont,
           {.decor = Decors::Rule, .shadow = 25},
           Finales::Vertical,
           say("題名の上に短い線を1本。エンドカードは縦書きです。和の曲に。",
               "A short line above the title. The end card is set in columns. For Japanese pieces.")},
          {"moonrise",
           say("月", "Moon"),
           old,
           slender,
           {.decor = Decors::Disc, .shadow = 30},
           Finales::Circle,
           say("動画のうしろに、淡い大きな円が浮かびます。",
               "A large, pale disc rises behind the video.")},
          {"pond",
           say("波紋", "Ripples"),
           old,
           carved,
           {.decor = Decors::Rings, .corner = 25, .shadow = 25, .video = 92},
           Finales::Ripples,
           say("動画を中心に、細い輪が広がります。", "Thin rings spread around the video.")},
          {"stave",
           say("五線", "Staff"),
           old,
           slender,
           {.decor = Decors::Staff, .shadow = 25},
           Finales::Centred,
           say("題名のうしろに五線を引きます。小品や練習曲に。",
               "A staff runs behind the title. For short pieces and studies.")}}},
        {say("ゴシック体", "Sans serifs"),
         {{"plain",
           say("モダン", "Modern"),
           clear,
           geometric,
           {.decor = Decors::Rule, .shadow = 0, .sides = Lefts},
           Finales::Left,
           say("文字を左にそろえ、題名の上に短い線を引きます。",
               "Texts at the left below a short line.")},
          {"viewfinder",
           say("ファインダー", "Viewfinder"),
           clear,
           slender,
           {.frame = Rims::Corners, .shadow = 0, .video = 92},
           Finales::Centred,
           say("動画の四隅に、カメラの画面のような印を付けます。",
               "Marks at the corners of the video, as in a camera.")},
          {"solid",
           say("ずらし影", "Solid shadow"),
           clear,
           geometric,
           {.frame = Rims::Offset, .shadow = 0, .video = 92, .sides = Lefts},
           Finales::Left,
           say("動画にずらした色の影を付け、文字を左にそろえます。",
               "A solid shadow beside the video and texts at the left.")},
          {"ribbon",
           say("バンド", "Band"),
           clear,
           slender,
           {.decor = Decors::Stripe, .shadow = 30},
           Finales::Band,
           say("文字を淡い色の帯に載せます。はっきり読ませたいときに。",
               "The texts lie on a pale band, which makes them easy to read.")},
          {"hillside",
           say("スロープ", "Slope"),
           clear,
           geometric,
           {.decor = Decors::Slope, .shadow = 35, .sides = Lefts},
           Finales::Split,
           say("動画のうしろを、斜めの面で区切ります。勢いのある曲に。",
               "A slanted field of colour behind the video. For lively pieces.")},
          {"halves",
           say("ツートン", "Two tones"),
           plain,
           plain,
           {.decor = Decors::Field, .shadow = 35},
           Finales::Split,
           say("上半分を淡い色の面にして、動画を境目に置きます。",
               "The upper half is a pale field, and the video lies on its edge.")},
          {"glowing",
           say("グロー", "Glow"),
           clear,
           wide,
           {.frame = Rims::Halo, .shadow = 0, .title = 82, .subtitle = 85, .video = 92},
           Finales::Glow,
           say("動画の縁がほのかに光ります。暗い背景に合います。",
               "The edges of the video glow a little. Made for dark backgrounds.")},
          {"editorial",
           say("マガジン", "Magazine"),
           antique,
           serif,
           {.decor = Decors::Rule, .shadow = 0, .place = Shorts::Above, .title = 118, .sides = Lefts},
           Finales::Magazine,
           say("大きな題名を左上に置く、雑誌の1ページのようなレイアウトです。",
               "A large title at the upper left, like a page of a magazine.")}}},
        {say("丸ゴシック体", "Rounded letters"),
         {{"highlight",
           say("マーカー", "Highlighter"),
           rounded,
           rounded,
           {.decor = Decors::Marker, .corner = 30, .shadow = 25, .video = 92},
           Finales::Marker,
           say("題名にマーカーを引きます。ポップスに。",
               "The stroke of a highlighter below the title. For pop songs.")},
          {"toys",
           say("シェイプ", "Shapes"),
           rounded,
           rounded,
           {.decor = Decors::Shapes, .corner = 35, .shadow = 25, .video = 92},
           Finales::Shapes,
           say("丸や四角の図形を、まわりに小さく散らします。明るい曲に。",
               "Small circles, squares and waves all around. For cheerful pieces.")},
          {"snapshot",
           say("スナップ", "Snapshot"),
           rounded,
           geometric,
           {.frame = Rims::White,
            .corner = 20,
            .shadow = 40,
            .behind = Shorts::Enlarged,
            .video = 92,
            .strength = 45},
           Finales::Photograph,
           say("角を丸めた白い縁を付けます。日常の曲に。",
               "A white rim with round corners. For everyday tunes.")},
          {"balloon",
           say("サークル", "Circle"),
           rounded,
           geometric,
           {.decor = Decors::Disc, .corner = 40, .shadow = 20, .video = 92},
           Finales::Circle,
           say("淡い円の上に、角の丸い動画を置きます。", "A video with round corners on a pale disc.")},
          {"sticker",
           say("カード", "Card"),
           rounded,
           rounded,
           {.frame = Rims::Line,
            .corner = 45,
            .shadow = 35,
            .behind = Shorts::Enlarged,
            .video = 92,
            .strength = 45},
           Finales::Card,
           say("拡大した動画の上に、角の丸いカードのように動画を置きます。",
               "The video lies like a card on an enlarged copy of itself.")},
          {"tape",
           say("ラベル", "Label"),
           rounded,
           geometric,
           {.decor = Decors::Stripe, .corner = 25, .shadow = 25, .place = Shorts::Below, .video = 92},
           Finales::Band,
           say("動画の下に、淡い色のラベルを貼ったように文字を置きます。",
               "The texts lie on a pale label below the video.")}}},
        {say("縦長のビジュアライザー", "Visualizer in full height"),
         {{"cascade",
           say("音の滝", "Cascade"),
           old,
           slender,
           {.frame = Rims::Line, .corner = 20, .shadow = 20, .behind = Shorts::Tall, .video = 92},
           Finales::Centred,
           say("楽譜の下から、鍵盤まで音符が流れ落ちます。鍵盤は使う音域だけを大きく見せます。",
               "Notes fall from below the score to large keys that cover only the range in use.")},
          {"skyline",
           say("スカイライン", "Skyline"),
           clear,
           geometric,
           {.decor = Decors::Rule,
            .corner = 12,
            .shadow = 30,
            .behind = Shorts::Tall,
            .video = 92,
            .sides = Lefts},
           Finales::Left,
           say("文字を左上にそろえ、楽譜と音符を縦に並べます。",
               "Texts at the upper left, with the score and the notes below.")},
          {"tower",
           say("鍵盤だけ", "Keys only"),
           clear,
           slender,
           {.shadow = 0, .behind = Shorts::Tall, .title = 100, .score = false},
           Finales::Glow,
           say("楽譜を出さず、音符と鍵盤だけを画面いっぱいに見せます。",
               "Without the score: only the notes and the keys.")},
          {"fountain",
           say("まるい枠", "Round strip"),
           rounded,
           rounded,
           {.frame = Rims::White, .corner = 70, .shadow = 30, .behind = Shorts::Tall, .video = 90},
           Finales::Circle,
           say("楽譜を角の丸いカードにして、音符の手前に置きます。",
               "The score is a card with round corners in front of the notes.")}}}};
}

Shorts settingsOf(const Layout &layout) {
    const auto &shape = layout.shape;
    Shorts s;
    s.japanese = layout.japanese;
    s.latin = layout.latin;
    s.decor = shape.decor;
    s.frame = shape.frame;
    s.corner = shape.corner;
    s.shadow = shape.shadow;
    s.behind = shape.behind;
    s.place = shape.place;
    s.score = shape.score;
    s.video.zoom = shape.video;
    s.strength = shape.strength;
    s.titlePose.zoom = shape.title;
    s.subtitlePose.zoom = shape.subtitle;
    if (shape.sides == Lefts)
        s.titleAlign = s.subtitleAlign = Shorts::Left;
    s.finale.design = layout.end;
    return s;
}

// By the look of the title. The second one is for moods with sans serifs, the third one
// for those with rounded letters.
struct Partners {
    const char *serif, *sans, *round;
};
Partners partnersOf(int title) {
    switch (title) {
    case Printed:
    case Small:
    case Centred:
        return {"calm", "viewfinder", "sticker"};
    case LeftLine:
    case Underlined:
    case Profile:
        return {"tanzaku", "plain", "highlight"};
    case Framed:
    case Programme:
        return {"edged", "viewfinder", "sticker"};
    case Corners:
    case Filmed:
        return {"calm", "viewfinder", "snapshot"};
    case Split:
    case Panels:
    case Opposite:
        return {"mount", "halves", "tape"};
    case Blocks:
    case Outlined:
    case Oversized:
    case Octave:
        return {"editorial", "solid", "highlight"};
    case Highlighter:
        return {"highlight", "highlight", "highlight"};
    case Tinted:
    case Circled:
    case Moon:
        return {"moonrise", "ribbon", "balloon"};
    case Card:
    case Player:
    case Window:
        return {"mount", "sticker", "sticker"};
    case Diagonal:
    case Strips:
        return {"mount", "hillside", "tape"};
    case Shapes:
        return {"toys", "toys", "toys"};
    case Meter:
    case Glowing:
        return {"glowing", "glowing", "glowing"};
    case StaffLines:
    case Thread:
        return {"stave", "stave", "stave"};
    case Typed:
        return {"plain", "plain", "plain"};
    case Magazine:
    case Quotes:
        return {"editorial", "editorial", "editorial"};
    case Band:
    case Obi:
        return {"tanzaku", "ribbon", "tape"};
    case Vertical:
        return {"tanzaku", "tanzaku", "tanzaku"};
    case Ornament:
    case Retro:
    case Ticket:
        return {"certificate", "certificate", "snapshot"};
    case Rings:
        return {"pond", "pond", "balloon"};
    default:
        return {"calm", "viewfinder", "sticker"};
    }
}
} // namespace

QList<Templates::Look> Moods::uprights() {
    QList<Templates::Look> result{
        {say("標準 (推奨)", "Standard (default)"),
         Templates::standard,
         {},
         say("拡大してぼかした動画の上に、動画と文字を置きます。エンドカードは付きません。",
             "The video and the texts on a blurred copy. Without an end card."),
         true,
         say("シンプル", "Simple")}};
    for (const auto &[family, layouts] : families())
        for (const auto &layout : layouts) {
            Templates::Look look{layout.name, QString("preset/") + layout.id, {}, layout.about, true,
                                 family};
            look.edit.shorts = settingsOf(layout);
            result.append(look);
        }
    return result;
}

QString Moods::uprightOf(const Mood &mood) {
    if (mood.id == QString("standard"))
        return Templates::standard;
    const auto [serifs, sans, round] = partnersOf(mood.style.title);
    const auto &letters = mood.cover.japanese;
    return QString("preset/") + (letters == rounded                     ? round
                                 : letters == clear || letters == plain ? sans
                                                                        : serifs);
}
