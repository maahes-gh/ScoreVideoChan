#include "designs.h"
#include "lettering.h"

namespace {
using namespace Designs;

struct Entry {
    Design words;
    Move move;
    bool endless; // something in it never stops
    void (*draw)(Board &);
};
constexpr const char *plainGroup = "シンプル", *plainGroupE = "Simple", *boldGroup = "モダン",
                     *boldGroupE = "Modern", *lineGroup = "線と枠", *lineGroupE = "Lines and frames",
                     *pictureGroup = "アイコンを大きく", *pictureGroupE = "With a large icon",
                     *styleGroup = "雰囲気", *styleGroupE = "Styles";

const QList<Entry> &entries() {
    static const QList<Entry> all{
        {{"楽譜のまま", "As in the score", "楽譜に印刷されたタイトルを、そのまま大きく表示します。",
          "Shows the title as it is printed in the score.", plainGroup, plainGroupE},
         Still,
         false,
         nullptr},
        {{"センター", "Centred", "細い書体を中央に置き、短い線で区切ります。どの曲にも合います。",
          "Light letters in the middle with a short line. Fits every piece.", plainGroup, plainGroupE},
         Rise,
         false,
         centre},
        {{"ミニマル", "Minimal", "左下に小さな文字と点を1つ。背景を広く見せます。",
          "Small letters and one dot at the lower left, with much of the background.", plainGroup,
          plainGroupE},
         Fade,
         false,
         small},
        {{"レフト", "Left", "左に色の線を立て、太い文字をそろえます。",
          "Heavy letters beside an upright line of colour.", boldGroup, boldGroupE},
         Slide,
         false,
         left},
        {{"アンダーライン", "Underline", "左端から長い線が伸び、その上に太い文字が出ます。",
          "A long line runs in from the left below heavy letters.", boldGroup, boldGroupE},
         Rise,
         false,
         underline},
        {{"シネマ", "Cinema", "字間を広く取った文字を、2本の細い線で挟みます。映画の題字のように。",
          "Widely spaced letters between two thin lines, like the title of a film.", styleGroup,
          styleGroupE},
         Gather,
         false,
         cinema},
        {{"細枠", "Thin frame", "画面の縁に沿って細い枠が描かれます。",
          "A thin frame is drawn along the edges.", lineGroup, lineGroupE},
         Letters,
         false,
         frame},
        {{"コーナー", "Corners", "四隅の印が文字へ寄ります。カメラのファインダーのように。",
          "Four corners close in on the title, as in a viewfinder.", lineGroup, lineGroupE},
         Focus,
         false,
         corners},
        {{"スプリット", "Split", "左に色の面とアイコン、右に太い文字を置きます。",
          "A field of colour with the icon at the left, heavy letters at the right.", pictureGroup,
          pictureGroupE},
         Wipe,
         false,
         split},
        {{"ブロック", "Blocks", "色の帯が通り過ぎると、文字が残ります。",
          "A bar of colour passes and leaves the letters behind.", boldGroup, boldGroupE},
         Block,
         false,
         blocks},
        {{"ビッグ", "Oversized", "画面に収まらないほど大きな輪郭の文字が、うしろをゆっくり流れます。",
          "The outline of the title drifts behind it, too large for the picture.", boldGroup, boldGroupE},
         Rise,
         true,
         large},
        {{"マーカー", "Highlighter", "丸みのある太い文字に、マーカーを引きます。",
          "Round, bold letters with the stroke of a highlighter.", boldGroup, boldGroupE},
         Letters,
         false,
         marker},
        {{"グラデーション", "Gradient", "太い文字の中を、2つの色がゆっくり移ります。",
          "Two colours flow through heavy letters.", boldGroup, boldGroupE},
         Focus,
         true,
         gradient},
        {{"アウトライン", "Outline", "輪郭が描かれてから、文字が塗られます。",
          "The letters are drawn as lines first and then filled.", boldGroup, boldGroupE},
         Trace,
         false,
         outline},
        {{"カード", "Card", "すりガラスのようなカードに、アイコンと文字をまとめます。",
          "The icon and the texts on a card like frosted glass.", pictureGroup, pictureGroupE},
         Fade,
         false,
         card},
        {{"ジャケット", "Now playing", "音楽プレーヤーの再生画面のように、大きな絵と再生バーを並べます。",
          "A large picture and a bar that runs, like the screen of a music player.", pictureGroup,
          pictureGroupE},
         Rise,
         true,
         jacket},
        {{"サークル", "Circle", "文字のうしろに大きな円が描かれ、点がゆっくり回ります。",
          "A large circle is drawn behind the letters, and a dot travels along it.", lineGroup,
          lineGroupE},
         Focus,
         true,
         circle},
        {{"ダイアゴナル", "Diagonal", "斜めの色の面と線が、右から入ります。",
          "A slanted field and lines come in from the right.", boldGroup, boldGroupE},
         Slide,
         false,
         slant},
        {{"シェイプ", "Shapes", "丸や四角の図形が、文字のまわりで軽くはずみます。",
          "Circles, squares and waves bounce in around the title.", boldGroup, boldGroupE},
         Bounce,
         true,
         shapes},
        {{"レベルメーター", "Level meter", "音に合わせて動く波形のような線を、文字の下に置きます。",
          "Bars like those of a level meter below the title.", styleGroup, styleGroupE},
         Rise,
         true,
         level},
        {{"五線", "Staff", "五線が画面を横切り、その上に音符が並びます。",
          "Five lines cross the picture and gather a few notes.", lineGroup, lineGroupE},
         Letters,
         false,
         staff},
        {{"タイプ", "Typed", "カーソルが動き、1文字ずつ打ち込まれます。",
          "The title is typed letter by letter behind a cursor.", styleGroup, styleGroupE},
         Type,
         false,
         typing},
        {{"マガジン", "Magazine", "雑誌の表紙のように、罫線の下へ特大の文字を置きます。",
          "Very large letters below a rule, like the cover of a magazine.", styleGroup, styleGroupE},
         Rise,
         false,
         magazine},
        {{"バンド", "Band", "淡い色の帯が画面を横切り、その上に太い文字を置きます。",
          "A pale band crosses the picture and carries heavy letters.", boldGroup, boldGroupE},
         Wipe,
         false,
         band},
        {{"グロー", "Glow", "横に広い文字が、ほのかに光ります。暗い背景に合います。",
          "Wide letters with a faint glow. Made for dark backgrounds.", styleGroup, styleGroupE},
         Focus,
         true,
         glow},
        {{"プロフィール", "Profile", "上に大きなアイコン、その下に曲名と名前を置きます。",
          "A large icon above the title and the name.", pictureGroup, pictureGroupE},
         Rise,
         false,
         profile},
        {{"縦書き", "Vertical", "明朝体を縦に組み、細い線を添えます。和の曲に。",
          "Japanese letters in columns beside a thin line.", styleGroup, styleGroupE},
         Letters,
         false,
         vertical},
        {{"飾り罫", "Ornamental", "二重の枠と小さなひし形。古い楽譜の表紙のように。",
          "A double frame with a small diamond, like the cover of old printed music.", styleGroup,
          styleGroupE},
         Fade,
         false,
         ornament},
        {{"レトロ", "Retro", "下から重なる円が昇り、古い看板のような文字を照らします。",
          "Discs rise from below under letters like those on an old sign.", styleGroup, styleGroupE},
         Gather,
         false,
         retro},
        {{"パネル", "Panels", "淡い2枚の面が続けて通り過ぎ、太い文字と細い帯が残ります。",
          "Two pale sheets pass one after the other and leave heavy letters behind.", boldGroup,
          boldGroupE},
         Rise,
         false,
         sheets},
        {{"一筋", "Thread", "上から細い線が下り、その先に文字が開きます。余白の多い静かな曲に。",
          "A thin line comes down and the title opens at its end. For quiet pieces.", lineGroup,
          lineGroupE},
         Gather,
         false,
         thread},
        {{"対角", "Opposite corners", "左下に曲名、右上に名前を置き、間に斜めの線を引きます。",
          "The title at the lower left, the names at the upper right, and a line between them.",
          boldGroup, boldGroupE},
         Slide,
         false,
         opposite},
        {{"鍵盤", "Keys", "文字の下に鍵盤が並び、1つだけ色が付きます。ピアノ曲に。",
          "A row of keys below the title, one of them in colour. For the piano.", styleGroup,
          styleGroupE},
         Letters,
         false,
         keys},
        {{"波紋", "Ripples", "中央から細い輪が広がり、ゆっくり揺れます。",
          "Thin rings spread from the middle and keep swaying.", lineGroup, lineGroupE},
         Focus,
         true,
         ripples},
        {{"プログラム", "Programme", "コンサートの冊子のように、左に名前、右に曲名を分けて組みます。",
          "Names at the left and the title at the right, like the programme of a concert.", styleGroup,
          styleGroupE},
         Rise,
         false,
         programme},
        {{"窓", "Window", "中央の線が上下に開き、淡い面の中に文字が出ます。",
          "A line in the middle opens to a pale field with the title in it.", boldGroup, boldGroupE},
         Fade,
         false,
         window},
        {{"帯", "Record band", "レコードの帯のような縦長の面に、曲名を縦に組みます。",
          "The title in a column on an upright band, like that around a record.", styleGroup,
          styleGroupE},
         Letters,
         false,
         obi},
        {{"月", "Moon", "右に淡い円がゆっくり昇り、左下に文字を置きます。夜の背景に合います。",
          "A pale disc rises at the right above the title. Made for nights.", styleGroup, styleGroupE},
         Focus,
         false,
         moon},
        {{"段違い", "Staggered", "長さの違う5本の帯が、右から少しずつずれて入ります。",
          "Five strips of different lengths come in from the right, each at its own moment.", boldGroup,
          boldGroupE},
         Stretch,
         false,
         strips},
        {{"かぎ括弧", "Brackets", "大きなかぎ括弧が中央から開き、文字を挟みます。",
          "Large Japanese brackets open around the title.", lineGroup, lineGroupE},
         Scatter,
         false,
         quotes},
        {{"チケット", "Ticket", "コンサートの半券のような紙に、曲名と名前を分けて置きます。",
          "The title on a ticket with a stub for the maker.", pictureGroup, pictureGroupE},
         Wipe,
         false,
         ticket},
    };
    return all;
}
} // namespace

const QList<Design> &designs() {
    static const auto all = [] {
        QList<Design> result;
        for (const auto &entry : entries())
            result.append(entry.words);
        return result;
    }();
    return all;
}

// In the order of Move
const QList<Motion> &motions() {
    static const QList<Motion> all{{"自動 (デザインに合わせる)", "Automatic (from the design)"},
                                   {"なし", "None"},
                                   {"フェード", "Fade"},
                                   {"下からせり上がる", "Rise"},
                                   {"1文字ずつ現れる", "Letter by letter"},
                                   {"横から流れ込む", "Slide in"},
                                   {"左から見えてくる", "Wipe"},
                                   {"字間が縮まる", "Letters gather"},
                                   {"ピントが合う", "Come into focus"},
                                   {"色の帯が通る", "Passing bar"},
                                   {"タイプライター", "Typewriter"},
                                   {"はずむ", "Bounce"},
                                   {"輪郭を描く", "Drawn outline"},
                                   {"線から伸びる", "Grow out of the line"},
                                   {"上下がかみ合う", "Two halves meet"},
                                   {"ばらばらに現れる", "In any order"},
                                   {"傾いて起き上がる", "Straighten up"}};
    return all;
}

Opening wordsOf(const Assets &a, const Opening &opening) {
    auto result = opening;
    if (opening.named)
        return result;
    result.title = titleOf(a);
    result.subtitle = a.music.subtitle.simplified();
    const auto &music = a.music;
    // The line in the score often says itself what somebody did.
    static const QRegularExpression role("作|編|詞|曲|[:：]|\\bby\\b|[Aa]rr|[Cc]omp|[Mm]usic|[Ww]ords");
    QStringList people;
    for (const auto &[what, name] :
         {std::pair{say("作詞", "Words"), music.lyricist},
          {say("作曲", "Music"), music.composer.isEmpty() ? a.credits.composer : music.composer},
          {say("編曲", "Arrangement"), music.arranger}})
        if (const auto text = name.simplified(); !text.isEmpty())
            people.append(role.match(text).hasMatch() ? text : what + " " + text);
    result.credit = people.join(" / ");
    return result;
}

TitleCard::TitleCard() : store(std::make_unique<Store>()) { addFonts(); }
TitleCard::~TitleCard() = default;

// The clock of the board, seen from outside
static int arrived(int motion, int lasts) {
    const int ms = qRound(1000 * qMin(finished, qMax(.3, lasts / 1000. * .68))) + 1;
    return motion == Still ? 0 : qMin(ms, lasts - 1);
}

int TitleCard::complete(const Opening &opening, int lasts) {
    return opening.printed() || lasts <= 0 ? 0 : arrived(opening.motion, lasts);
}

int TitleCard::complete(const Ending &ending, int lasts) {
    return ending.on() ? arrived(ending.motion, lasts) : 0;
}

int TitleCard::settled(const Opening &opening, int lasts) {
    return opening.moves() && entries()[opening.design].endless ? never : complete(opening, lasts);
}

int stillAt(Plan &plan, int ms) {
    if (ms != plan.from)
        return ms;
    plan.edit.fadeIn = false;
    return ms < plan.intro ? qMax(ms, TitleCard::complete(plan.edit.opening, plan.intro)) : ms;
}

void TitleCard::paint(QPainter &painter, const Opening &opening, const Moment &moment, const Tone &tone,
                      const QColor &accent) {
    const auto &entry = entries()[opening.design];
    if (!entry.draw)
        return;
    const Colours colours(tone, accent, opening.colour);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    Board board(painter, prepared(), opening, moment, colours, entry.move);
    entry.draw(board);
    painter.restore();
}
