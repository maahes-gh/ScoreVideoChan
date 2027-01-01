// Templates in which the notes themselves move: they appear on screens that stand still, or
// take the shapes of the visualizer. Their colours follow the same rule as all others, a
// background and the hues beside its complement.
#include "moods.h"
#include "visual.h"

using namespace Moods;

namespace {
struct Show {
    const char *id;
    QString name, about;
    int mesh;
    int visual = 0; // index in visuals(), without one the notes appear in the score
    int place = Visual::Alone;
    int title = Centred, ending = 4;
    int keys = 18; // the height of the keyboard
    int effects = None;
    int colour = Glows::Beside;
    int lead = Visual{}.lead;
};

Templates::Look lookOf(const Show &show, const QString &group) {
    Templates::Look look{show.name, QString("preset/") + show.id, {}, show.about, true, group};
    auto &e = look.edit;
    const bool dark = gradients()[show.mesh].dark;
    e.fade = 900;
    e.pace = Edit::Gentle;
    e.intro = 3000;
    e.margin = 72;
    e.backdrop.mesh = show.mesh;
    e.backdrop.dynamics = show.effects & Loud;
    e.backdrop.keys = e.piano.keys = show.effects & Keyed;
    e.backdrop.sounds = show.effects & Breathing;
    if (show.effects & (Loud | Keyed))
        e.backdrop.sway = dark ? 40 : 22;
    e.opening.design = show.title;
    e.ending.design = show.ending;
    e.opening.colour = e.ending.colour = show.colour;
    auto &piano = e.piano;
    piano.on = piano.solid = true;
    piano.height = show.keys;
    // Petals have the colour of cherry blossoms, and so does the ground.
    piano.colour = show.visual == Visuals::Petals ? int(Glows::Automatic) : show.colour;
    piano.bar = 30;
    piano.beam = 28;
    piano.sparks = show.visual ? 0 : 8; // the visualizer has its own
    piano.smoke = 6;
    piano.taller = show.effects & Tall;
    piano.brighter = show.effects & Bright;
    if (show.visual) {
        e.visual.kind = show.visual;
        e.visual.place = show.place;
        e.visual.lead = show.lead;
    } else {
        e.flow.grows = true;
        e.flow.past = 85;
    }
    return look;
}
} // namespace

QList<Templates::Look> Moods::shows() {
    const QList<std::pair<QString, QList<Show>>> all{
        {say("音符が現れる", "Notes that appear"),
         {{.id = "written",
           .name = say("書き下ろし", "Freshly written"),
           .about =
               say("白い紙に近い色。五線だけの楽譜に、鳴った音符が1つずつ書き込まれます。どの曲にも。",
                   "Close to white paper. The notes are written into empty staves as they sound. For "
                   "any piece."),
           .mesh = 182,
           .title = LeftLine,
           .ending = 4},
          {.id = "budding",
           .name = say("芽吹き", "Budding"),
           .about =
               say("若葉の淡い緑。鍵盤の光とともに音符が現れます。明るく穏やかな曲に。",
                   "The pale green of young leaves. The notes appear with the light of the keys. For "
                   "bright, calm pieces."),
           .mesh = 143,
           .title = Underlined,
           .ending = 5,
           .effects = Loud},
          {.id = "kindled",
           .name = say("灯る音", "Kindled notes"),
           .about = say("炉端の暗い茶色。音符が灯りのように現れます。親密な曲や冬の曲に。",
                        "The dark brown of a fireside, where the notes light up. For intimate pieces and "
                        "for winter."),
           .mesh = 188,
           .title = Magazine,
           .ending = 28,
           .effects = Loud | Bright},
          {.id = "nightstaff",
           .name = say("夜の五線", "Staves at night"),
           .about = say("藍染の夜に五線だけが浮かび、白い音符が現れます。夜想曲や静かな歌に。",
                        "Staves on the blue of the night, on which white notes appear. For nocturnes and "
                        "quiet songs."),
           .mesh = 94,
           .title = Circled,
           .ending = 20,
           .effects = Tall}}},
        {say("ビジュアライザー", "Visualizer"),
         {{.id = "bars",
           .name = say("金の帯", "Golden bars"),
           .about =
               say("藍色の夜に金色の帯が流れ落ち、鍵盤に届くと光の粒が舞います。MIDIだけを開いたときの"
                   "初期値です。",
                   "Golden bars fall through an indigo night, and sparks rise where they meet the "
                   "keys. What a piece from a MIDI file begins with."),
           .mesh = 187,
           .visual = 2,
           .effects = Bright,
           .colour = Glows::Gold},
          {.id = "plainbars",
           .name = say("見やすい帯", "Clear bars"),
           .about = say("炭の色に、はっきりした帯。どの鍵盤を弾くかを見せたいときに。",
                        "Clear bars on charcoal. To show which keys are played."),
           .mesh = 22,
           .visual = 1,
           .title = Small,
           .ending = 2,
           .keys = 20,
           .lead = 3500},
          {.id = "glassbars",
           .name = say("硝子の帯", "Bars of glass"),
           .about = say("深い青緑に、縁だけが光る透明な帯。透明感のある曲に。",
                        "Bars like glass on a deep bluish green. For clear, airy pieces."),
           .mesh = 97,
           .visual = 3,
           .title = Framed,
           .ending = 15,
           .effects = Tall},
          {.id = "risingbars",
           .name = say("昇る帯", "Rising bars"),
           .about = say("朝焼けの淡い色。弾いた音が帯になって空へ昇ります。希望のある曲に。",
                        "The pale colours of a sunrise, in which the notes rise as bars. For hopeful "
                        "pieces."),
           .mesh = 141,
           .visual = 4,
           .title = Underlined,
           .ending = 5},
          {.id = "pianola",
           .name = say("自動ピアノ", "Player piano"),
           .about = say("古い紙の色に、巻紙のような横向きの帯。旋律の動きを見せたい曲に。",
                        "The colour of old paper with bars that run like those of a piano roll. To show "
                        "how a tune moves."),
           .mesh = 76,
           .visual = 5,
           .title = Retro,
           .ending = 19,
           .keys = 14},
          {.id = "waterrings",
           .name = say("水紋", "Rings on water"),
           .about = say("夜の海に波紋が広がります。静かな曲や環境音楽に。",
                        "Ripples spread on the sea at night. For quiet and ambient music."),
           .mesh = 89,
           .visual = 6,
           .title = Rings,
           .ending = 26,
           .effects = Loud},
          {.id = "mirrorbars",
           .name = say("水面の帯", "Bars over water"),
           .about = say("夜の水辺に帯が落ち、揺れる姿が水に映ります。ゆったりした曲に。",
                        "Bars fall towards a pool at night, which shows them again. For slow pieces."),
           .mesh = 95,
           .visual = Visuals::Mirrored,
           .title = Rings,
           .ending = 26,
           .effects = Breathing},
          {.id = "petalfall",
           .name = say("花の舞", "Falling petals"),
           .about = say("淡い桜色に花が開き、花びらが散ります。春の曲や優しい曲に。",
                        "Blossoms open on a pale pink, and their petals fall. For spring and for gentle "
                        "pieces."),
           .mesh = 184,
           .visual = Visuals::Petals,
           .title = Underlined,
           .ending = 5},
          {.id = "nightpetals",
           .name = say("月夜の花びら", "Blossoms at night"),
           .about = say("月夜の暗い色に、桜が浮かびます。しっとりした曲に。",
                        "Blossoms in the dark of a moonlit night. For tender pieces."),
           .mesh = 114,
           .visual = Visuals::Petals,
           .title = Circled,
           .ending = 20,
           .effects = Breathing},
          {.id = "silkribbons",
           .name = say("絹のリボン", "Ribbons of silk"),
           .about =
               say("紺の絹に、旋律と低音をなぞる2本のリボン。歌うような曲に。",
                   "Two ribbons on dark blue silk, one for the tune and one for the bass. For pieces "
                   "that sing."),
           .mesh = 129,
           .visual = Visuals::Ribbons,
           .title = Magazine,
           .ending = 28,
           .keys = 14,
           .effects = Breathing,
           .lead = 4000},
          {.id = "starlight",
           .name = say("星の柱", "Pillars of light"),
           .about =
               say("紫紺の空へ光の柱が立ち、星がまたたきます。神秘的な曲に。",
                   "Beams of light rise into a violet sky and stars twinkle. For mysterious pieces."),
           .mesh = 117,
           .visual = 7,
           .title = Small,
           .ending = 2,
           .effects = Tall},
          {.id = "starmap",
           .name = say("星めぐり", "Star map"),
           .about = say("冬の夜空に音が星になって残り、線で結ばれます。分散和音の多い曲に。",
                        "The notes stay in a winter sky as stars, joined by lines. For broken chords."),
           .mesh = 91,
           .visual = 8,
           .title = Circled,
           .ending = 20},
          {.id = "skyrockets",
           .name = say("大輪の花火", "Skyrockets"),
           .about = say("黄昏の空で、音が鳴るたびに花火が開きます。はなやかな曲や夏の曲に。",
                        "Fireworks open at every note in the sky of dusk. For brilliant pieces and for "
                        "summer."),
           .mesh = 121,
           .visual = 9,
           .title = Tinted,
           .ending = 10,
           .effects = Bright},
          {.id = "harmony",
           .name = say("音の輪", "Ring of notes"),
           .about = say("白磁のような淡い色に、五度圏の輪。和音の移り変わりを見せたい曲に。",
                        "The circle of fifths on a pale ground like porcelain. To show how the harmony "
                        "moves."),
           .mesh = 183,
           .visual = 10,
           .title = Centred,
           .ending = 4,
           .keys = 14},
          {.id = "scorebars",
           .name = say("楽譜と帯", "Score and bars"),
           .about = say("上に楽譜、下に流れ落ちる帯。読む人にも、鍵盤で追う人にも。",
                        "The score above and falling bars below. For those who read and those who watch "
                        "the keys."),
           .mesh = 149,
           .visual = 1,
           .place = Visual::Below,
           .title = LeftLine,
           .ending = 4,
           .keys = 16,
           .lead = 2000},
          {.id = "scorestars",
           .name = say("楽譜と星", "Score and stars"),
           .about =
               say("深い青の夜空に白い楽譜。その後ろで星が淡くまたたきます。幻想的な曲に。",
                   "A white score on a deep blue sky, with stars that twinkle faintly behind it. For "
                   "dreamy pieces."),
           .mesh = 90,
           .visual = 7,
           .place = Visual::Behind,
           .title = Small,
           .ending = 2,
           .keys = 16,
           .effects = Loud}}}};
    QList<Templates::Look> result;
    for (const auto &[group, looks] : all)
        for (const auto &show : looks)
            result.append(lookOf(show, group));
    return result;
}
