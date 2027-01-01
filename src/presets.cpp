// The templates that come with the program, the first half of them.
#include "moods.h"

using namespace Moods;

namespace {
// The simple ones first, then pale colours, scenes, the year, those for a kind of music,
// and the dark ones. All of them are quiet. Apart from the simple ones, each has a
// keyboard whose light joins it to the background: without any, its edge looks cut out.
QList<Group> groups() {
    using namespace Fonts;
    const Edit first;
    return {
        {say("シンプル", "Simple"),
         {{"standard",
           say("標準 (推奨)", "Standard (default)"),
           {nullptr, first.fade, first.intro, first.margin, first.motion},
           {},
           say("短いフェード。どの曲にも合います。", "A short fade. Fits every piece."),
           {},
           say("朝の空の色と明朝体。どの曲にも合います。",
               "A morning sky and serifs. Fits every piece.")},
          {"practice",
           say("練習用", "Practice"),
           {nullptr, 0, 1000, 24, 0},
           {Small, 0, Moves::Still},
           say("余白を減らして楽譜を大きく出し、一瞬で切り替えます。弾きながら読む動画に。",
               "Large notes, small margins and cuts. For playing along."),
           low(cover(31, plain, plain, 70, 70, 5, 100, 0)),
           say("白い紙に、ぼかしのない水平な楽譜。文字を小さくして、楽譜をはっきり見せます。",
               "Clear, level notes on white paper with small texts, to show how the piece is written.")},
          {"space",
           say("余白", "White space"),
           {nullptr, 700, 3000, 128, 600, 14},
           {Small},
           say("磁器のような白。余白を広く取り、ゆっくりフェードします。楽譜だけを静かに見せたいときに。",
               "White like porcelain, wide margins and a slow fade. Shows nothing but the score."),
           low(cover(32, clear, geometric, 80, 58, 45, 45)),
           say("白い壁に淡い楽譜。細めの文字を左下に小さく置きます。",
               "Pale notes on a white wall with small, light letters at the lower left.")},
          {"cloth",
           say("生成り", "Unbleached"),
           {nullptr, 800, 3000, 104, 600, 45},
           {Framed},
           say("染めていない布の色。クラシックやフォークなど、飾らない曲に。",
               "The colour of cloth that was never dyed. For classical pieces and plain songs."),
           low(cover(47, old, slender, 92, 62, 45, 45)),
           say("布の色に細い明朝体だけを置きます。",
               "Nothing but slender serifs on the colour of cloth.")},
          {"ink",
           say("淡墨", "Pale ink"),
           {"ink.png", 900, 3000, 96, 700, 29},
           {Centred, Loud, Moves::Focus},
           say("薄い墨の色。インクがにじむように切り替えます。静かな独奏曲に。",
               "A trace of grey that changes like ink on wet paper. For quiet solo pieces."),
           low(cover(48, old, carved, 95, 62, 45, 45)),
           say("ひと筆だけ引いた薄墨と、細い明朝体。",
               "A single stroke of thin ink and slender serifs.")},
          {"line",
           say("一本線", "One line"),
           {"right.png", 500, 2500, 112, 400, 40},
           {Underlined},
           say("真珠のような白。左から静かに切り替わります。現代的な曲やミニマルな曲に。",
               "White like a pearl that changes quietly from the left. For modern and minimal music."),
           low(cover(49, clear, geometric, 82, 58, 45, 45, 0)),
           say("細い線を1本と、小さな輪。", "A single thin line with a small ring.")}}},
        {say("淡い色", "Pale colours"),
         {{"cherry",
           say("薄桜", "Pale cherry"),
           {"clouds.png", 900, 3000, 76, 700, 30, {16, 30, 28, 0, 8}},
           {Centred, Loud, Moves::Letters},
           say("ごく薄い桜色。雲が流れるように切り替わります。春の曲や別れの歌に。",
               "The faintest pink that changes like passing clouds. For songs of spring and of parting."),
           low(cover(50, old, slender, 95, 64, 45, 45)),
           say("右上から舞う花びら。", "Petals that drift in from the upper right.")},
          {"grass",
           say("若草", "Young grass"),
           {"diagonal.png", 800, 2500, 76, 500, 32, {16, 30, 26, 0, 0}},
           {LeftLine, Tall},
           say("芽吹いた草の色。斜めにやわらかく切り替わります。朝や散歩に合う曲に。",
               "The colour of new grass with a soft diagonal change. For mornings and walks."),
           low(cover(51, clear, slender, 92, 62, 45, 45)),
           say("斜めに差す朝の光。", "Morning light that falls at a slant.")},
          {"lilac",
           say("藤色", "Pale lilac"),
           {nullptr, 900, 3000, 80, 700, 33, {16, 28, 28, 0, 8}},
           {Corners, Keyed},
           say("青みのある薄紫。ゆっくりフェードします。物思いにふける曲に。",
               "A bluish, pale violet with a slow fade. For pensive pieces."),
           low(cover(202, clear, geometric, 90, 60, 45, 45)),
           say("右上から広がる細い弧。", "Thin arcs that spread from the upper right.")},
          {"apricot",
           say("杏", "Apricot"),
           {"circle.png", 800, 2500, 76, 500, 34, {16, 32, 26, 0, 0}},
           {Card, Loud},
           say("熟す前の杏の色。円が広がって切り替わります。あたたかい曲に。",
               "The colour of an apricot that is not quite ripe, changing with a growing circle. For "
               "warm pieces."),
           low(cover(53, clear, geometric, 92, 60, 45, 45)),
           say("下へ向かって消えていく大きな円。", "A large disc that fades towards its lower edge.")},
          {"cream",
           say("クリーム", "Cream"),
           {"blinds.png", 700, 2500, 76, 400, 35, {16, 30, 24, 0, 0}},
           {Band, Tall},
           say("薄いクリーム色。ブラインドが開くように切り替わります。軽い小品に。",
               "Pale cream that changes like an opening blind. For light, short pieces."),
           low(cover(54, clear, slender, 92, 62, 45, 45)),
           say("ブラインド越しの日差し。", "The sun through a blind.")},
          {"mint",
           say("薄荷", "Mint"),
           {"wave.png", 800, 2500, 76, 400, 36, {16, 28, 28, 0, 6}},
           {Split, Keyed},
           say("白に近い青緑。波打つように切り替わります。さわやかな曲や夏の曲に。",
               "A bluish green that is nearly white, changing in waves. For fresh pieces and for "
               "summer."),
           low(cover(185, clear, geometric, 92, 60, 45, 45)),
           say("重なり合う細い輪。", "Thin rings that lie on each other.")},
          {"indigo",
           say("白藍", "Pale indigo"),
           {"wave.png", 900, 3000, 76, 600, 49, {16, 28, 26, 0, 6}},
           {Underlined, Loud | Keyed},
           say("一度だけ染めた藍の色。波のように切り替わります。涼しげな曲や穏やかな曲に。",
               "Cloth that was dipped in indigo once, changing in waves. For cool and gentle pieces."),
           low(cover(182, clear, slender, 92, 62, 45, 45)),
           say("重なって寄せる大きな波。", "Broad waves, one behind the other.")},
          {"shell",
           say("桜貝", "Pink shell"),
           {"circle.png", 900, 3000, 76, 600, 50, {16, 30, 26, 0, 0}},
           {Circled, Loud},
           say("貝殻の内側の桃色。円が広がって切り替わります。やわらかい歌ものに。",
               "The pink inside a shell, changing with a growing circle. For soft songs."),
           low(cover(183, old, slender, 95, 64, 45, 45)),
           say("扇のように開いた貝殻。", "A shell that opens like a fan.")},
          {"bamboo",
           say("若竹", "Young bamboo"),
           {"strips.png", 800, 3000, 76, 500, 51, {16, 28, 28, 0, 6}},
           {Vertical, Bright},
           say("若い竹の色。縦の短冊に分かれて切り替わります。すがすがしい曲や笛の曲に。",
               "The colour of young bamboo, changing in upright strips. For fresh pieces and music for "
               "flutes."),
           low(cover(66, old, japaneseFont, 95, 64, 45, 45)),
           say("まっすぐ伸びる竹。", "Bamboo that grows straight up.")},
          {"lavender",
           say("ラベンダー", "Lavender"),
           {"clouds.png", 1000, 3000, 76, 700, 52, {16, 28, 26, 0, 10}},
           {Tinted, Loud | Keyed},
           say("紫から桃色へ移る淡い色。雲のように切り替わります。眠る前に聴く曲に。",
               "From violet to pink, changing like passing clouds. For music before sleep."),
           low(cover(67, old, slender, 92, 62, 45, 45)),
           say("風に傾くラベンダーの穂。", "Lavender that leans in the wind.")},
          {"lemon",
           say("レモン", "Lemon"),
           {"dots.png", 600, 2500, 72, 300, 53, {16, 32, 26, 10, 0}},
           {Blocks, Tall},
           say("皮のすぐ内側のような薄い黄色。水玉が広がって切り替わります。軽快な曲に。",
               "The pale yellow just below the peel, changing with growing dots. For lively pieces."),
           low(cover(68, clear, geometric, 95, 62, 45, 45)),
           say("輪切りのレモン。", "Slices of a lemon.")},
          {"pearl",
           say("真珠", "Pearl"),
           {nullptr, 1000, 3500, 80, 700, 161, {16, 26, 24, 0, 8}},
           {Ornament, Loud},
           say("真珠のような白に、淡い水色の光。ゆっくりフェードします。結婚式の曲や上品な小品に。",
               "White like a pearl with a pale blue light and a slow fade. For weddings and graceful "
               "pieces."),
           low(cover(69, old, carved, 95, 62, 45, 45)),
           say("糸に通した真珠。", "Pearls on a thread.")}}},
        {say("風景", "Scenes"),
         {{"window",
           say("窓辺", "By the window"),
           {nullptr, 900, 3500, 72, 700, 15, {16, 30, 24, 0, 0}},
           {Card, Bright},
           say("亜麻色の壁の色。鍵盤には、窓の外の空のような淡い青の光。日常に寄り添う曲やアコースティッ"
               "クな曲に。",
               "The colour of linen above keys with the pale blue of the sky outside. For acoustic music "
               "and songs of everyday life."),
           low(cover(33, clear, slender, 90, 62, 45, 45)),
           say("壁に落ちた窓の明かりと、すっきりした文字。",
               "Sunlight that falls through a window onto a wall, with clean letters.")},
          {"shade",
           say("木陰", "In the shade"),
           {"clouds.png", 1000, 3500, 80, 800, 16, {16, 26, 24, 0, 8}},
           {Small, Loud},
           say("灰色がかった緑。雲が流れるようにゆっくり切り替わります。落ち着いた曲や環境音楽に。",
               "A greyish green that changes slowly like passing clouds. For calm and ambient music."),
           low(cover(34, old, slender, 95, 64, 45, 45)),
           say("壁に揺れる葉の影と、細い明朝体。", "The shadow of leaves on a wall and slender serifs.")},
          {"sky",
           say("空", "Sky"),
           {"clouds.png", 900, 3000, 76, 700, 170, {16, 28, 28, 0, 8}},
           {Diagonal, Tall | Keyed},
           say("晴れた日の薄い水色。雲が流れるように切り替わります。伸びやかな曲に。",
               "The pale blue of a fine day that changes like passing clouds. For open, easy tunes."),
           low(cover(57, clear, geometric, 92, 60, 45, 45)),
           say("小さな雲が3つ。", "Three small clouds.")},
          {"mist",
           say("朝霧", "Morning mist"),
           {nullptr, 1400, 4000, 80, 900, 38, {15, 24, 20, 0, 16}},
           {Filmed, Loud, Moves::Auto, 35},
           say("霧の色。長いフェードでゆっくり切り替わります。環境音楽や静かな劇伴に。",
               "The colour of mist with long fades. For ambient and quiet film music."),
           low(cover(187, old, carved, 92, 60, 45, 45)),
           say("霧に沈む木立。", "A wood that sinks into the mist.")},
          {"shore",
           say("海辺", "Shore"),
           {"wave.png", 1000, 3000, 76, 700, 173, {16, 30, 26, 0, 6}},
           {Centred, Loud, Moves::Slide},
           say("浅い海から砂へ移る色。波のように切り替わります。夏の終わりや旅の曲に。",
               "From shallow water to sand, changing in waves. For journeys and the end of summer."),
           low(cover(203, clear, slender, 92, 62, 45, 45)),
           say("砂浜に寄せる薄い波。", "Thin waves that run out on the sand.")},
          {"rain",
           say("雨", "Rain"),
           {"circle.png", 1100, 3000, 72, 700, 41, {16, 26, 30, 0, 0}},
           {Circled, Loud | Bright},
           say("雨の日の空の色。波紋のように切り替わり、鍵盤が淡い金色に光ります。静かな曲に"
               "。",
               "The sky of a rainy day that changes like a ring on the water, above keys with a "
               "pale gold light. For quiet pieces."),
           low(cover(186, clear, slender, 90, 60, 45, 45)),
           say("水面に広がる波紋。", "Rings that spread on the water.")},
          {"dusk",
           say("夕凪", "Evening calm"),
           {nullptr, 1000, 3500, 76, 800, 174, {16, 32, 28, 0, 8}},
           {Tinted, Loud | Keyed},
           say("薄い青から桃色へ移る夕方の色。ゆっくりフェードします。切ない曲やバラードに。",
               "From pale blue to the pink of an evening, with a slow fade. For wistful songs and "
               "ballads."),
           low(cover(43, old, slender, 95, 64, 45, 45)),
           say("凪いだ海に沈む淡い夕日。", "A pale sun above a calm sea.")},
          {"japanese",
           say("和風", "Japanese"),
           {"brush.png", 800, 3500, 80, 600, 18, {15, 26, 22, 0, 10}},
           {Vertical, Loud},
           say("鳥の子紙の色。筆でなでるように切り替えます。和の曲や、しみじみした曲に。",
               "The colour of Japanese paper that changes with a stroke of a brush. For music with a "
               "Japanese air."),
           cover(36, {}, japaneseFont, 95, 70, 50, 45),
           say("霧にかすむ山と淡い朱色の日、すべて和文の明朝体。",
               "Hills in the mist, a pale red sun and a Japanese typeface for all letters.")},
          {"lake",
           say("湖畔", "Lakeside"),
           {"down.png", 1200, 3500, 80, 800, 66, {16, 26, 24, 0, 12}},
           {Filmed, Loud | Keyed},
           say("山の水を映した灰青。上からゆっくり切り替わります。雄大で静かな曲に。",
               "The greyish blue of a mountain lake, changing slowly from the top. For wide and quiet "
               "pieces."),
           low(cover(81, old, carved, 95, 62, 45, 45)),
           say("湖に映る山並み。", "Mountains and their picture in the water.")},
          {"meadow",
           say("草原", "Meadow"),
           {"right.png", 900, 3000, 76, 700, 67, {16, 30, 26, 0, 6}},
           {Band, Keyed},
           say("空の水色から草の色へ移ります。左から風のように切り替わります。旅の曲や民謡に。",
               "From the blue of the sky to the green of the grass, changing from the left like wind. "
               "For journeys and folk songs."),
           cover(82, clear, slender, 95, 64, 45, 45),
           say("なだらかな丘に立つ1本の木。", "One tree on rolling fields.")},
          {"town",
           say("街角", "Street corner"),
           {"blinds.png", 700, 2500, 72, 400, 162, {16, 30, 24, 0, 0}},
           {Magazine, Tall},
           say("夕方の街灯のような淡い橙と桃色。ブラインドのように切り替わります。散歩に合う軽い曲に。",
               "The pale orange and pink of street lights in the evening, changing like a blind. For "
               "light pieces that go with a walk."),
           cover(83, clear, geometric, 95, 62, 45, 45),
           say("屋根が並ぶ街の影絵。", "The outlines of roofs in a small town.")},
          {"rainbow",
           say("虹", "Rainbow"),
           {"circle.png", 1000, 3000, 76, 600, 190, {16, 30, 28, 10, 0}},
           {Tinted, Keyed},
           say("淡い金色、空色、藤色がごく薄く混ざります。円が広がって切り替わります。希望のある曲に。",
               "The faintest gold, blue and lilac, changing with a growing circle. For hopeful pieces."),
           low(cover(84, clear, geometric, 95, 62, 45, 45)),
           say("雨上がりの空にかかる虹。", "A rainbow after the rain.")}}},
        {say("季節", "Seasons"),
         {{"plum",
           say("早春", "Early spring"),
           {"brush.png", 900, 3000, 76, 600, 55, {16, 28, 24, 0, 6}},
           {Vertical, Loud},
           say("白梅から紅梅へ移る色。筆でなでるように切り替えます。冬の終わりや旅立ちの曲に。",
               "From white plum blossoms to pink ones, changing with a stroke of a brush. For the end of "
               "winter and for setting out."),
           low(cover(70, old, japaneseFont, 95, 64, 45, 45)),
           say("花の付いた梅の枝。", "A branch of plum in blossom.")},
          {"breeze",
           say("春風", "Spring wind"),
           {"diagonal.png", 900, 2500, 76, 600, 56, {16, 28, 26, 12, 0}},
           {Blocks, Tall},
           say("薄い緑から黄色へ。斜めに切り替わり、綿毛のような細かい光が漂います。うきうきする曲に。",
               "From pale green to yellow, changing along a diagonal with specks of light like seeds in "
               "the wind. For cheerful pieces."),
           low(cover(71, clear, slender, 95, 64, 45, 45)),
           say("風に飛ぶたんぽぽの綿毛。", "A dandelion that the wind takes apart.")},
          {"leaves",
           say("新緑", "Fresh green"),
           {"wave.png", 900, 3000, 76, 600, 57, {16, 32, 28, 0, 0}},
           {LeftLine, Tall},
           say("日を透かした若葉の色。波打つように切り替わります。初夏の曲や前向きな曲に。",
               "Young leaves with the sun behind them, changing in waves. For early summer and for "
               "looking ahead."),
           low(cover(72, clear, geometric, 95, 62, 45, 45)),
           say("光を透かす若葉。", "Young leaves with the light behind them.")},
          {"hydrangea",
           say("紫陽花", "Hydrangea"),
           {"watercolour.png", 1000, 3000, 76, 700, 58, {16, 28, 28, 0, 10}},
           {Corners, Loud | Keyed},
           say("青から紫へ移る梅雨の色。絵の具がにじむように切り替えます。しっとりした曲に。",
               "From blue to violet, as in the rainy season, changing like paint that runs. For tender "
               "pieces."),
           low(cover(73, old, slender, 95, 64, 45, 45)),
           say("小さな花が集まった紫陽花。", "The many small flowers of a hydrangea.")},
          {"chime",
           say("風鈴", "Wind chime"),
           {"circle.png", 900, 2500, 76, 500, 59, {16, 28, 30, 10, 0}},
           {Circled, Bright},
           say("冷たい水の色。円が広がって切り替わります。夏の夕方の曲や透明感のある曲に。",
               "The colour of cold water, changing with a growing circle. For summer evenings and clear "
               "sounds."),
           low(cover(74, old, japaneseFont, 95, 64, 45, 45)),
           say("短冊を下げたガラスの風鈴。", "A wind chime of glass with its strip of paper.")},
          {"summer",
           say("夏空", "Summer sky"),
           {"clouds.png", 800, 2500, 72, 500, 191, {16, 34, 30, 0, 8}},
           {Oversized, Tall | Loud},
           say("上へいくほど青い空の色。雲が流れるように切り替わります。夏の曲や爽快な曲に。",
               "A sky that gets bluer towards the top, changing like passing clouds. For summer and for "
               "open, fresh tunes."),
           low(cover(75, clear, geometric, 98, 64, 45, 45)),
           say("水平線に立つ入道雲。", "A tall cloud above the sea.")},
          {"cosmos",
           say("秋桜", "Cosmos"),
           {"right.png", 900, 3000, 76, 600, 165, {16, 28, 24, 0, 8}},
           {Centred, Loud, Moves::Letters},
           say("薄い桃色から藤色へ。左からやわらかく切り替わります。懐かしい曲や手紙のような歌に。",
               "From pale pink to lilac with a soft change from the left. For old memories and songs "
               "like letters."),
           low(cover(76, old, slender, 95, 64, 45, 45)),
           say("細い茎で揺れるコスモス。", "Cosmos flowers on thin stems.")},
          {"maple",
           say("紅葉", "Autumn leaves"),
           {"swirl.png", 1000, 3000, 76, 700, 62, {16, 32, 26, 0, 8}},
           {Framed, Keyed},
           say("色づき始めた葉の淡い橙。渦を巻くように切り替わります。秋の曲や少し寂しい曲に。",
               "The pale orange of leaves that begin to turn, changing in a whirl. For autumn and for "
               "lonely pieces."),
           low(cover(77, old, carved, 95, 62, 45, 45)),
           say("舞い落ちるもみじ。", "Maple leaves that fall.")},
          {"moon",
           say("月見", "Moon viewing"),
           {nullptr, 1200, 3500, 80, 800, 63, {16, 28, 24, 0, 10}},
           {Circled, Loud},
           say("月の黄色と、暮れた空の灰紫。長めのフェードで切り替わります。夜更けの静かな曲に。",
               "The yellow of the moon and a sky of greyish violet, with rather long fades. For quiet "
               "pieces late in the evening."),
           low(cover(78, old, japaneseFont, 95, 64, 45, 45)),
           say("満月とすすき。", "A full moon behind pampas grass.")},
          {"snow",
           say("淡雪", "Light snow"),
           {nullptr, 1200, 3500, 80, 900, 164, {16, 26, 24, 12, 0}},
           {Centred, Loud, Moves::Fade},
           say("雪明かりの白。長めのフェードで切り替わります。冬の曲や子守歌に。",
               "White like the light of snow, with rather long fades. For winter songs and lullabies."),
           low(cover(61, old, slender, 95, 64, 45, 45)),
           say("ゆっくり落ちる大きな雪。", "Large flakes that fall slowly.")},
          {"crystal",
           say("雪の結晶", "Snow crystals"),
           {"tiles.png", 900, 3000, 76, 600, 168, {16, 28, 28, 16, 0}},
           {Corners, Bright},
           say("氷の色。細かいタイル状に切り替わり、鍵盤の上に小さな粒が光ります。澄んだ高音の曲に。",
               "The colour of ice, changing in small tiles, with a few bright grains above the keys. For "
               "clear, high sounds."),
           low(cover(79, clear, slender, 95, 62, 45, 45)),
           say("枝を伸ばした雪の結晶。", "Crystals of snow with fine branches.")},
          {"holy",
           say("聖夜", "Holy night"),
           {"dots.png", 900, 3000, 76, 600, 65, {16, 30, 26, 16, 0}},
           {Ornament, Tall | Bright},
           say("柊の淡い緑から木の実の色へ。小さな粒が光ります。クリスマスの曲や鐘の音に。",
               "From the pale green of holly to the colour of its berries, with small sparks. For "
               "Christmas and bells."),
           low(cover(80, antique, serif, 95, 64, 45, 45)),
           say("糸で下げた飾り玉。", "Baubles on their threads.")}}},
        {say("曲の雰囲気", "Moods"),
         {{"piano",
           say("ピアノ", "Piano"),
           {nullptr, 500, 3000, 56, 400, 17, {22, 34, 32, 0, 8}},
           {StaffLines, Loud | Tall | Bright | Solid},
           say("大きめの鍵盤が、ほのかに光ります。ピアノ曲で鍵盤を主役にしたいときに。",
               "A larger keyboard with a trace of light. For piano pieces where the keys take the lead."),
           low(cover(40, antique, serif, 95, 66, 45, 45)),
           say("グランドピアノの弦と、古い活字のような明朝体。",
               "The strings of a grand piano and letters like old print.")},
          {"synth",
           say("シンセ", "Synth"),
           {"right.png", 400, 2500, 72, 200, 167, {16, 34, 30, 0, 0}},
           {Meter, Tall | Bright},
           say("青と紫の間の淡い色。鍵盤が淡い金色に光り、左から素早く切り替わります。電子音楽やボーカロ"
               "イドの曲に。",
               "A pale colour between blue and violet above keys with a pale gold light and quick "
               "changes "
               "from the left. For electronic music."),
           low(cover(35, clear, geometric, 92, 60, 45, 45)),
           say("音の波のような細い線の帯。", "A ribbon of thin lines like a sound.")},
          {"record",
           say("レコード", "Record"),
           {nullptr, 600, 2500, 72, 400, 46, {16, 30, 24, 0, 8}},
           {Player, Bright},
           say("灰色がかった薄い桜色。鍵盤が淡い金色に光ります。ローファイやシティポップに。",
               "A greyish, pale pink above keys with a soft gold light. For lo-fi and city pop."),
           low(cover(41, clear, geometric, 92, 62, 45, 45)),
           say("右に置いた、色の薄い1枚のレコード。", "A single, pale record at the right.")},
          {"cafe",
           say("純喫茶", "Old cafe"),
           {"blinds.png", 800, 3000, 72, 500, 47, {18, 28, 22, 0, 16}},
           {Retro, Loud},
           say("カフェオレの色。鍵盤からかすかに湯気が上がります。ジャズや昔の歌に。",
               "The colour of coffee with milk above keys with a trace of steam. For jazz and songs of "
               "old times."),
           low(cover(44, "Kaisei Decol", "Kaisei Decol", 92, 64, 45, 45)),
           say("天井から下がるランプと、丸みのある古風な書体。",
               "A lamp that hangs from the ceiling and soft, old-fashioned letters.")},
          {"milktea",
           say("ミルクティー", "Milk tea"),
           {nullptr, 800, 3000, 76, 500, 37, {16, 28, 24, 0, 14}},
           {Profile, Bright},
           say("牛乳の多い紅茶の色。ゆったりした曲や冬の午後に。",
               "The colour of tea with plenty of milk. For easy pieces and winter afternoons."),
           low(cover(56, old, slender, 95, 64, 45, 45)),
           say("右に立ちのぼる湯気。", "Steam that rises at the right.")},
          {"shapes",
           say("ミッドセンチュリー", "Mid-century"),
           {"circle.png", 600, 2500, 72, 400, 19, {16, 30, 24, 0, 0}},
           {Shapes, Tall},
           say("薄い蜂蜜色。円が広がって切り替わります。ボサノバや軽やかな曲に。",
               "Pale honey that changes with a growing circle. For bossa nova and light pieces."),
           low(cover(37, clear, geometric, 95, 62, 45, 45, 0)),
           say("昔のレコードジャケットのような図形を、淡い色で。",
               "Shapes like those on the cover of an old record, in pale colours.")},
          {"pop",
           say("ポップ", "Pop"),
           {"dots.png", 600, 2500, 72, 250, 163, {16, 32, 28, 14, 0}},
           {Highlighter, Tall, Moves::Bounce},
           say("淡い桃色から蜜柑色へ。水玉が広がって切り替わります。明るい曲に。",
               "From pale pink to orange, changing with growing dots. For cheerful pieces."),
           low(cover(38, rounded, rounded, 95, 64, 45, 45)),
           say("重ねた丸い色紙と、丸みのあるゴシック体。",
               "Round pieces of coloured paper with smooth sans-serif letters.")},
          {"watercolour",
           say("水彩", "Watercolour"),
           {"watercolour.png", 1000, 3500, 80, 800, 160, {15, 28, 26, 0, 12}},
           {Centred, Loud, Moves::Focus},
           say("ごく薄い桜色から、絵の具がにじむように切り替えます。やさしい曲に。",
               "The faintest pink that changes like paint that runs. For gentle pieces."),
           centred(low(cover(204, old, slender, 100, 66, 45, 45))),
           say("にじんだ淡い絵の具。文字は下の中央にそろえます。",
               "Pale paint on wet paper, with the texts centred below.")},
          {"box",
           say("オルゴール", "Music box"),
           {"clock.png", 800, 3000, 76, 500, 166, {16, 28, 24, 14, 0}},
           {Circled, Bright},
           say("飴のような淡い色。時計回りに切り替わり、小さな粒が光ります。子守歌やオルゴール調の曲に。",
               "A pale amber that changes clockwise, with small sparks. For lullabies and pieces like a "
               "music box."),
           low(cover(85, old, carved, 95, 62, 45, 45)),
           say("オルゴールの円筒と櫛歯。", "The cylinder of a music box and its comb.")},
          {"acoustic",
           say("アコースティック", "Acoustic"),
           {nullptr, 700, 2500, 76, 500, 70, {16, 30, 24, 0, 6}},
           {LeftLine, Loud | Tall},
           say("楽器の表板のような木の色。飾らないフェードです。フォークやカントリーに。",
               "The wood of an instrument with a plain fade. For folk and country music."),
           low(cover(86, clear, slender, 95, 64, 45, 45)),
           say("ギターの響孔と弦。", "The sound hole of a guitar below its strings.")},
          {"pixels",
           say("ドット絵", "Pixels"),
           {"tiles.png", 500, 2500, 72, 200, 169, {16, 34, 28, 12, 0}},
           {Typed, Tall},
           say("薄い青緑と紫。タイル状に素早く切り替わります。ゲーム音楽やチップチューンに。",
               "Pale teal and violet with quick changes in tiles. For music from games."),
           low(cover(87, rounded, rounded, 92, 62, 45, 45, 0)),
           say("昔のゲームのような音符とハート。", "Notes and hearts as in an old game.")},
          {"waltz",
           say("ワルツ", "Waltz"),
           {"swirl.png", 1000, 3000, 76, 700, 72, {16, 30, 28, 0, 8}},
           {Ornament, Loud | Keyed},
           say("舞踏会のドレスのような薄い紅色。渦を巻いて切り替わります。三拍子の曲や優雅な曲に。",
               "A pale rose like a dress at a ball, changing in a whirl. For music in three and graceful "
               "pieces."),
           low(cover(88, antique, serif, 98, 66, 45, 45)),
           say("回る裾のように重なる細い線。", "Thin lines like the hem of a dress that turns.")},
          {"storybook",
           say("絵本", "Picture book"),
           {"right.png", 900, 2500, 76, 500, 73, {16, 30, 24, 8, 0}},
           {Highlighter, Bright},
           say("空と砂糖菓子の色。ページをめくるように左から切り替わります。童謡やかわいい曲に。",
               "The colours of the sky and of sweets, changing from the left like a page. For nursery "
               "rhymes and charming pieces."),
           cover(205, rounded, rounded, 95, 64, 45, 45),
           say("紙を切り抜いた丘と家と月。", "Hills, a house and the moon, cut from paper.")},
          {"letter",
           say("手紙", "Letter"),
           {"doors.png", 900, 3000, 80, 600, 192, {16, 26, 22, 0, 8}},
           {Typed, Loud},
           say("便箋の白。封を開くように、中央から左右へ切り替わります。語りかけるような歌に。",
               "The white of writing paper, opening from the middle like an envelope. For songs that "
               "speak to someone."),
           low(cover(90, old, slender, 95, 64, 45, 45)),
           say("遠くから届いた航空便。", "An envelope that has come by air.")},
          {"classical",
           say("クラシック", "Classical"),
           {nullptr, 1000, 4000, 80, 700, 75, {16, 26, 24, 0, 0}},
           {Ornament, Loud | Keyed},
           say("大理石のような白。落ち着いたフェードと長めのタイトルです。古典派やバロックの曲に。",
               "White like marble with calm fades and a title that stays longer. For classical and "
               "baroque pieces."),
           centred(low(cover(91, antique, serif, 98, 66, 45, 45))),
           say("古い楽譜の表紙のような飾り枠。文字は下の中央にそろえます。",
               "An ornamental frame as on old printed music, with the texts centred below.")},
          {"library",
           say("図書室", "Library"),
           {"blinds.png", 900, 3000, 76, 600, 76, {16, 26, 22, 0, 8}},
           {StaffLines, Keyed},
           say("古い紙の色。ブラインドのように切り替わります。勉強用の音楽や落ち着いた曲に。",
               "The colour of old paper, changing like a blind. For studying and for calm pieces."),
           low(cover(92, old, carved, 95, 62, 45, 45)),
           say("本が並ぶ棚。", "A shelf of books.")},
          {"clock",
           say("柱時計", "Wall clock"),
           {"clock.png", 800, 2500, 76, 400, 77, {16, 30, 24, 0, 0}},
           {Circled, Bright},
           say("磨いた真鍮の淡い色。時計回りに切り替わります。規則正しい伴奏の曲や回想の曲に。",
               "The pale colour of polished brass, changing clockwise. For steady rhythms and for "
               "looking back."),
           low(cover(93, old, carved, 95, 62, 45, 45)),
           say("大きな時計の文字盤。", "The face of a large clock.")},
          {"balloons",
           say("風船", "Balloons"),
           {"dots.png", 700, 2500, 72, 350, 193, {16, 34, 30, 14, 0}},
           {Shapes, Tall},
           say("桃色から水色へ。水玉が広がって切り替わります。お祝いや行進曲に。",
               "From pink to pale blue, changing with growing dots. For celebrations and marches."),
           low(cover(94, rounded, rounded, 98, 64, 45, 45)),
           say("束になって浮かぶ風船。", "A bunch of balloons.")}}},
        {say("暗い色", "Dark"),
         {{"mono",
           say("モノクロ", "Monochrome"),
           {nullptr, 500, 2500, 72, 400, 22, {16, 28, 24, 0, 0, Glows::White}},
           {Outlined, Loud | Tall | Bright | Solid},
           say("炭の色に白い音符。鍵盤の光も白だけで、色を使いません。",
               "White notes on charcoal above keys with a white light. No colour at all."),
           low(cover(39, clear, geometric, 92, 62, 45, 45)),
           say("黒い鍵盤を真上から見た、色のない背景。",
               "The keys of a black piano from above, without any colour.")},
          {"nocturne",
           say("夜想曲", "Nocturne"),
           {"clouds.png", 1000, 4000, 72, 900, 23, {18, 28, 26, 0, 10}},
           {Centred, Loud | Keyed | Solid, Moves::Focus},
           say("くすんだ藍色に白い音符。鍵盤がほのかに光ります。夜の曲や静かな曲に。",
               "White notes on a muted indigo above keys with a trace of light. For quiet music of the "
               "night."),
           low(cover(42, antique, serif, 98, 66, 45, 45)),
           say("山の上の朧月と、古い活字のような明朝体。",
               "A hazy moon above the hills and letters like old print.")},
          {"starry",
           say("星月夜", "Starlit night"),
           {nullptr, 1200, 3500, 80, 900, 177, {16, 26, 24, 14, 0}},
           {Circled, Loud | Bright},
           say("星のある夜の青に白い音符。ゆっくりフェードします。子守歌や澄んだ曲に。",
               "White notes on the blue of a clear night, with a slow fade. For lullabies and clear, "
               "high tunes."),
           low(cover(63, old, slender, 95, 64, 45, 45)),
           say("細い線で結んだ星座。", "A constellation, joined by thin lines.")},
          {"cinema",
           say("シネマ", "Cinema"),
           {nullptr, 1500, 5000, 80, 1000, 27, {15, 24, 24, 0, 8}},
           {Filmed, Loud, Moves::Auto, 55},
           say("深い緑に白い音符。小さなタイトルを長く見せ、ゆっくりフェードします。劇伴や壮大な曲に。",
               "White notes on a deep green, a small title that stays long, and slow fades. For film "
               "music and grand pieces."),
           centred(low(cover(46, old, carved, 92, 60, 45, 45))),
           say("暗い客席に差す映写機の光。文字は下の中央にそろえます。",
               "The light of a projector in a dark hall, with the texts centred below.")},
          {"neon",
           say("ネオン", "Neon"),
           {"diagonal.png", 450, 2500, 64, 150, 43, {18, 34, 30, 18, 8}},
           {Glowing, Tall | Bright | Keyed},
           say("くすんだ紫に白い音符。鍵盤から小さな火花が散り、斜めに素早く切り替わります。速い曲に。",
               "White notes on a muted violet above keys with small sparks, changing quickly along a "
               "diagonal. For fast pieces."),
           low(cover(45, clear, wide, 72, 56, 45, 45)),
           say("細いネオン管と、横に広い書体。", "A thin neon tube and wide letters.")},
          {"city",
           say("夜景", "City at night"),
           {"blinds.png", 800, 2500, 72, 400, 79, {16, 28, 26, 10, 0}},
           {Meter, Tall | Keyed},
           say("くすんだ青紫に白い音符。ブラインドのように切り替わります。都会的なジャズやR&Bに。",
               "White notes on a muted, bluish violet, changing like a blind. For urban jazz and soul."),
           cover(95, clear, geometric, 92, 62, 45, 45),
           say("まだ灯りの残る窓。", "Windows that are still lit.")},
          {"depths",
           say("深海", "Deep sea"),
           {"wave.png", 1200, 3500, 76, 900, 24, {16, 24, 28, 8, 12}},
           {Small, Loud, Moves::Focus, 55},
           say("深い青緑に白い音符。波のようにゆっくり切り替わります。神秘的な曲や環境音楽に。",
               "White notes on a deep, bluish green that changes slowly in waves. For mysterious and "
               "ambient music."),
           low(cover(96, old, carved, 95, 62, 45, 45)),
           say("水底へ差す光と泡。", "Light and bubbles in deep water.")},
          {"fireflies",
           say("蛍", "Fireflies"),
           {"clouds.png", 1200, 3500, 76, 900, 89, {16, 22, 20, 26, 0}},
           {Vertical, Bright},
           say("夜の川の深い青に白い音符。蛍のような小さな光が漂います。夏の夜の静かな曲に。",
               "White notes on the deep blue of a river at night, with small lights like fireflies. For "
               "quiet "
               "summer nights."),
           cover(97, old, slender, 95, 64, 45, 45),
           say("草の上を飛ぶ蛍。", "Fireflies above the grass.")},
          {"fireworks",
           say("花火", "Fireworks"),
           {"circle.png", 900, 2500, 72, 500, 25, {16, 30, 26, 28, 8}},
           {Tinted, Loud | Tall},
           say("夕闇の紫に白い音符。円が広がって切り替わり、鍵盤から火花が控えめに散ります。夏祭りの曲に"
               "。",
               "White notes on the violet of dusk, changing with a growing circle, with a few sparks "
               "from the keys. For summer festivals."),
           low(cover(98, old, japaneseFont, 95, 64, 45, 45)),
           say("細い線で開く花火。", "Fireworks of thin lines.")},
          {"aurora",
           say("極光", "Northern lights"),
           {"down.png", 1400, 4000, 76, 1000, 81, {16, 28, 34, 0, 14}},
           {Glowing, Loud | Keyed},
           say("青緑から紫へ移る夜空に白い音符。光の幕が下りるように上から切り替わります。壮大な曲や合唱"
               "曲に。",
               "White notes on a sky from bluish green to violet, changing from the top like a curtain "
               "of light. For grand pieces and choirs."),
           low(cover(99, clear, slender, 95, 64, 45, 45)),
           say("空に下がる光の幕。", "Curtains of light in the sky.")},
          {"candle",
           say("ろうそく", "Candle"),
           {"ink.png", 1100, 3500, 76, 800, 26, {16, 30, 24, 0, 14, Glows::PaleOrange}},
           {Magazine, Loud | Solid},
           say("焙煎した豆のような茶色に白い音符。インクがにじむように切り替わります。親密な曲や冬の夜に"
               "。",
               "White notes on the brown of roasted beans, changing like ink. For intimate pieces and "
               "winter nights."),
           low(cover(100, old, carved, 95, 62, 45, 45)),
           say("揺れる1本のろうそく。", "A single candle.")},
          {"planet",
           say("惑星", "Planet"),
           {"swirl.png", 1200, 3500, 76, 800, 28, {16, 28, 26, 16, 6}},
           {Oversized, Tall | Keyed},
           say("葡萄色の夜に白い音符。渦を巻いて切り替わり、細かい光が漂います。宇宙を思わせる曲に。",
               "White notes on a grape-coloured night, changing in a whirl, with specks of light. For "
               "music of space."),
           low(cover(101, clear, wide, 74, 56, 45, 45)),
           say("環のある惑星。", "A planet with a ring.")}}}};
}
} // namespace

// The end card that goes with a title, by its index in endings().
static int endingFor(int title) {
    static constexpr std::array<int, Ticket + 1> all{
        0,  1,  2,  4,  5,  21, 15, 16, 14, 12, 8, 6,  7,  3,  30, 33, 20, 9,  10, 32, 19,
        16, 28, 11, 23, 31, 29, 24, 25, 12, 18, 5, 27, 20, 28, 3,  29, 26, 13, 17, 30};
    return all[size_t(title)];
}

QList<Templates::Look> Templates::presets(Kind kind) {
    QList<Look> result;
    if (kind == Uprights) {
        for (const auto &look : uprights())
            result.append(named(look, kind));
        return result;
    }
    const QList<int> ownLetters{Typed, Glowing, Retro, Magazine, Vertical, StaffLines};
    auto all = groups();
    const auto more = newer();
    for (int i = 0; i < more.size(); ++i) // the dark ones stay at the end
        if (i < paleOfNewer)
            all.insert(all.size() - 1, more[i]);
        else
            all.append(more[i]);
    for (const auto &[group, moods] : all)
        for (const auto &mood : moods) {
            Look look{mood.name,      QString("preset/") + mood.id, {}, mood.aboutVideo, true, group,
                      uprightOf(mood)};
            if (kind == Thumbnails) {
                look.edit.cover = mood.cover;
                look.about = mood.aboutCover;
            } else {
                const auto &[image, fade, intro, margin, motion, mesh, keys, sheets, travel, ahead] =
                    mood.motion;
                const auto &style = mood.style;
                if (image)
                    look.edit.maskPath =
                        Gallery::fromProject(Gallery::Transitions, QString("app:") + image);
                look.edit.fade = fade;
                look.edit.sheets = sheets;
                look.edit.travel = travel;
                if (ahead != Motion::still) {
                    look.edit.flow.on = true;
                    look.edit.flow.ahead = ahead;
                    look.edit.flow.past = 65;
                    look.edit.flow.edges = 14;
                }
                // A slow change that rushes in the middle would startle.
                look.edit.pace = fade > 1000 ? Edit::Gentle : Edit::Lively;
                look.edit.intro = intro;
                look.edit.margin = margin;
                look.edit.motion = motion;
                look.edit.backdrop.mesh = mesh;
                look.edit.backdrop.dynamics = style.effects & Loud;
                look.edit.backdrop.keys = look.edit.piano.keys = style.effects & Keyed;
                if (style.effects & (Loud | Keyed))
                    look.edit.backdrop.sway = style.sway ? style.sway : gradients()[mesh].dark ? 40 : 22;
                look.edit.opening.design = style.title;
                look.edit.opening.motion = int(style.moves);
                // The hue of the background leads, and the light of the keys and the marks of the
                // title have the two hues beside its complement. Flames keep their own colour.
                if (mesh != Backdrop::paper)
                    look.edit.opening.colour =
                        keys.colour == Glows::PaleOrange ? int(Glows::Orange) : keys.colour;
                look.edit.ending.design = endingFor(style.title);
                look.edit.ending.motion = int(style.moves);
                look.edit.ending.colour = look.edit.opening.colour;
                // The same letters as on the thumbnail, where the design has none of its own
                if (style.title != Printed && !ownLetters.contains(int(style.title))) {
                    look.edit.opening.japanese = look.edit.ending.japanese = mood.cover.japanese;
                    look.edit.opening.latin = look.edit.ending.latin = mood.cover.latin;
                }
                if (keys.height) {
                    auto &piano = look.edit.piano;
                    piano.on = true;
                    piano.height = keys.height;
                    piano.colour = keys.colour;
                    piano.bar = keys.bar;
                    piano.beam = keys.beam;
                    piano.sparks = keys.sparks;
                    piano.smoke = keys.smoke;
                    piano.taller = style.effects & Tall;
                    piano.brighter = style.effects & Bright;
                    piano.solid = style.effects & Solid;
                }
            }
            result.append(named(look, kind));
        }
    if (kind == Video)
        for (auto look : shows()) {
            // The thumbnail and the layout for Shorts are those with the same background.
            const auto like = std::ranges::find_if(result, [&](const Look &other) {
                return other.edit.backdrop.mesh == look.edit.backdrop.mesh;
            });
            if (like != result.end()) {
                look.upright = like->upright;
                look.cover = like->key;
            }
            result.append(named(look, kind));
        }
    return result;
}

QList<Cover> Templates::formerCovers() {
    const QString antique("Zen Antique"), round("Mochiy Pop One"), heavy("Dela Gothic One"),
        plain("Zen Kaku Gothic New"), print("Playfair Display");
    Cover usual;
    usual.strength = 100;
    return {usual,
            cover(6, {}, japaneseFont, 115, 90, 70, 100),
            low(cover(16, antique, print, 115, 75, 70, 100)),
            low(centred(cover(24, antique, print, 110, 75, 80, 100))),
            cover(29, "Kaisei Decol", "Limelight", 120, 80, 60, 100),
            cover(27, round, round, 125, 95, 60, 100),
            low(cover(18, heavy, heavy, 120, 80, 50, 100)),
            low(cover(2, antique, print, 110, 75, 55, 100)),
            low(cover(31, plain, plain, 70, 70, 5, 100))};
}
