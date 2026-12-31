// The colours that may lie behind the score in the video.
#include "stage.h"
#include <cmath>

namespace {
using Net = std::array<QRgb, Gradient::columns * Gradient::rows>;

// A net between the colours of four corners
Net plain(QRgb upperLeft, QRgb upperRight, QRgb lowerLeft, QRgb lowerRight) {
    const std::array corners{labOf(upperLeft), labOf(upperRight), labOf(lowerLeft), labOf(lowerRight)};
    Net net;
    for (int row = 0; row < Gradient::rows; ++row)
        for (int column = 0; column < Gradient::columns; ++column) {
            const double u = double(column) / (Gradient::columns - 1),
                         v = double(row) / (Gradient::rows - 1);
            const std::array parts{(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
            Lab sum;
            for (size_t i = 0; i < corners.size(); ++i) {
                sum.light += corners[i].light * parts[i];
                sum.a += corners[i].a * parts[i];
                sum.b += corners[i].b * parts[i];
            }
            net[size_t(row * Gradient::columns + column)] = colourFrom(sum).rgb();
        }
    return net;
}

Net corners(Tint upperLeft, Tint upperRight, Tint lowerLeft, Tint lowerRight) {
    return plain(colourOf(upperLeft).rgb(), colourOf(upperRight).rgb(), colourOf(lowerLeft).rgb(),
                 colourOf(lowerRight).rgb());
}

// One colour, with the light of another one around a place in parts of the picture
Net lit(Tint base, Tint light, double x, double y) {
    const auto one = labOf(colourOf(base).rgb()), two = labOf(colourOf(light).rgb());
    Net net;
    for (int row = 0; row < Gradient::rows; ++row)
        for (int column = 0; column < Gradient::columns; ++column) {
            const double u = (double(column) / (Gradient::columns - 1) - x) * 16 / 9,
                         v = double(row) / (Gradient::rows - 1) - y;
            const double part = std::exp(-(u * u + v * v) / .55);
            net[size_t(row * Gradient::columns + column)] =
                colourFrom(Lab{one.light + (two.light - one.light) * part, one.a + (two.a - one.a) * part,
                               one.b + (two.b - one.b) * part})
                    .rgb();
        }
    return net;
}
} // namespace

int Gradient::group() const {
    double red = 0, green = 0, blue = 0;
    for (const QColor colour : net) {
        red += colour.redF() / net.size();
        green += colour.greenF() / net.size();
        blue += colour.blueF() / net.size();
    }
    const auto tint = tintOf(QColor::fromRgbF(float(red), float(green), float(blue)));
    const auto hue = tint.hue;
    const int kind = tint.chroma < (dark ? .012 : .0075) ? 0
                     : hue < 42 || hue >= 338            ? 1
                     : hue < 112                         ? 2
                     : hue < 178                         ? 3
                     : hue < 272                         ? 4
                                                         : 5;
    return kind + 6 * dark;
}

QString Gradient::nameOf(int group) {
    static constexpr std::array<std::pair<const char *, const char *>, 6> names{
        {{"白と灰", "white and grey"},
         {"赤と桃", "red and pink"},
         {"黄と茶", "yellow and brown"},
         {"緑", "green"},
         {"青", "blue"},
         {"紫", "violet"}}};
    const auto &[japanese, inEnglish] = names[size_t(group % 6)];
    return (group < 6 ? say("淡い色 - %1", "Pale, %1") : say("暗い色 - %1", "Dark, %1"))
        .arg(say(japanese, inEnglish));
}

const QList<Gradient> &gradients() {
    // Projects store the index, so new ones go to the end.
    static const QList<Gradient> all{
        {"朝霧",
         "Morning mist",
         false,
         {0xf6f8fa, 0xe9eff3, 0xf9f7f2, 0xfdf3e4, 0xf8e9d9, //
          0xdfe8ee, 0xf7fafb, 0xe3ecf1, 0xfbf7ef, 0xf3e6da, //
          0xcfdce5, 0xe4edf1, 0xf8fafa, 0xdce7ed, 0xe9eceb, //
          0xbccdd9, 0xd3dfe6, 0xe2eaee, 0xc8d7e1, 0xd9e3e8},
         .16,
         .05,
         3},
        {"桜霞",
         "Cherry haze",
         false,
         {0xfff5f3, 0xfde4e8, 0xfff9f6, 0xf9d5df, 0xfbe6ec, //
          0xfbdbe3, 0xfff6f4, 0xfadfe6, 0xfff4ee, 0xf4c8d6, //
          0xf5cbd8, 0xfbe4ea, 0xfff7f4, 0xf6d3de, 0xf1dcec, //
          0xe9b7cb, 0xf3cfdc, 0xf6dfe8, 0xe6c3da, 0xd9c5e4},
         .2,
         .055,
         7},
        {"若葉風",
         "Spring breeze",
         false,
         {0xfafbe8, 0xe9f4cf, 0xfbfcf0, 0xd9edc0, 0xf4f6cf, //
          0xdcefc6, 0xf8fbea, 0xe2f2cf, 0xf9fbe4, 0xc4e3b4, //
          0xb9dcb0, 0xdaeecb, 0xf3f9e4, 0xc9e6bd, 0xb4dabb, //
          0x8fc4a0, 0xb5dab4, 0xcfe8c5, 0xa2cfae, 0x8cc3ad},
         .22,
         .06,
         11},
        {"檸檬",
         "Lemon",
         false,
         {0xfffbe2, 0xfff3b4, 0xfffdf0, 0xffeb94, 0xfff6cd, //
          0xfff0a6, 0xfffcec, 0xfff2b2, 0xfffbe6, 0xffe284, //
          0xffe07c, 0xfff0ac, 0xfffbe4, 0xffe698, 0xfbd98a, //
          0xf5c65e, 0xfbdb85, 0xfde8a9, 0xf4cb74, 0xeec27a},
         .2,
         .05,
         5},
        {"藤波",
         "Wisteria waves",
         false,
         {0xf8f5fd, 0xe6dff6, 0xfaf8fe, 0xd8d0f2, 0xeae6fa, //
          0xddd5f3, 0xf7f4fd, 0xe2dcf6, 0xf6f2fb, 0xc4c2ec, //
          0xc3b9e7, 0xdfd8f4, 0xf6f4fd, 0xccc6ee, 0xb9c4ec, //
          0xa394d3, 0xc2b8e6, 0xd3cff1, 0xaaa6de, 0x9db2e2},
         .24,
         .065,
         13},
        {"珊瑚",
         "Coral",
         false,
         {0xfff4ea, 0xffdfd0, 0xfff8f0, 0xffcdbd, 0xffe6d2, //
          0xffd6c6, 0xfff5ec, 0xffdccd, 0xfff1e2, 0xfdbcae, //
          0xfbb7a6, 0xffd8c8, 0xfff2e6, 0xfcc4b2, 0xf6b9b8, //
          0xe98f86, 0xf6b4a5, 0xfbcdb9, 0xea9f97, 0xdb95a2},
         .21,
         .06,
         17},
        {"月白",
         "Moon white",
         false,
         {0xf7fafc, 0xe3edf4, 0xfbfdfd, 0xd3e3ee, 0xe9f2f6, //
          0xdce9f2, 0xf8fbfd, 0xe0ecf3, 0xf6fafb, 0xbdd5e6, //
          0xbcd3e4, 0xdbe8f1, 0xf6fafc, 0xc6daea, 0xb0cfe0, //
          0x90b3cf, 0xb7d0e2, 0xcbdeea, 0x9fc0d8, 0x8fbcd0},
         .2,
         .055,
         19},
        {"砂丘",
         "Dunes",
         false,
         {0xfbf6ec, 0xf1e5d0, 0xfdf9f1, 0xe8d6b9, 0xf5ead8, //
          0xecdcc1, 0xfbf6ec, 0xefe1ca, 0xfaf3e6, 0xdcc4a0, //
          0xdac19b, 0xecdcc2, 0xfaf4e8, 0xe0caa8, 0xd3b798, //
          0xbd9b73, 0xd8bf9b, 0xe4d2b5, 0xc3a37d, 0xb89782},
         .26,
         .075,
         23},
        {"宵の口",
         "Nightfall",
         true,
         {0x1b2450, 0x2c3a72, 0x1f2857, 0x4a4a86, 0x2f3568, //
          0x2a3368, 0x1d2550, 0x55508c, 0x2b3266, 0x7a5d8f, //
          0x3d3f78, 0x6b578e, 0x33386e, 0x9a6a8f, 0x4c4578, //
          0x8d6389, 0x4a4478, 0xb77a86, 0x5b4a7c, 0xc48a80},
         .24,
         .06,
         29},
        {"深海",
         "Deep sea",
         true,
         {0x1f7f93, 0x0f5674, 0x2a93a0, 0x0c4767, 0x15617c, //
          0x0d4a69, 0x1a7189, 0x0a3a59, 0x176982, 0x08304d, //
          0x082c49, 0x0d4664, 0x072742, 0x0c405e, 0x06223b, //
          0x051b31, 0x08304c, 0x04182c, 0x0a3553, 0x041629},
         .26,
         .055,
         31},
        {"夜桜",
         "Cherry night",
         true,
         {0x2a1a3c, 0x432450, 0x23183a, 0x6b3260, 0x3a2149, //
          0x4d2853, 0x281a3d, 0x8a4070, 0x35204a, 0x5a2d59, //
          0x33204a, 0xa3527c, 0x3e244f, 0x74386a, 0x2c1c41, //
          0x7f4070, 0x3b234d, 0xb8678a, 0x43274f, 0x8b4a78},
         .27,
         .06,
         37},
        {"極光",
         "Northern lights",
         true,
         {0x0d1c3a, 0x12314f, 0x0f2443, 0x1c4a63, 0x142a50, //
          0x155464, 0x2f9c86, 0x1a6470, 0x52bd92, 0x1e6a78, //
          0x123554, 0x1f6c78, 0x3a8f8c, 0x2b5b86, 0x4b4f96, //
          0x0c1a36, 0x182c54, 0x2d3570, 0x1b2750, 0x3a3272},
         .32,
         .07,
         41},
        {"熾火",
         "Embers",
         true,
         {0x24130f, 0x3c1c14, 0x1f110e, 0x55271a, 0x2e1711, //
          0x4a2217, 0x29150f, 0x7c3a20, 0x351a12, 0x63301c, //
          0x3a1c13, 0x99512a, 0x46210f, 0xb46a34, 0x502817, //
          0x7f4122, 0x4c2414, 0xc98344, 0x5c2e18, 0x8c4a26},
         .26,
         .06,
         43},
        {"墨流し",
         "Floating ink",
         true,
         {0x1c2024, 0x33393f, 0x181b1f, 0x474f56, 0x262b30, //
          0x3c444a, 0x1b1f23, 0x59626a, 0x22272b, 0x353c42, //
          0x20252a, 0x4e575e, 0x191d21, 0x3f474e, 0x1e2327, //
          0x2e343a, 0x16191d, 0x3a4248, 0x1a1e22, 0x2a3035},
         .36,
         .1,
         47},
        // Calm ones, without folds
        {"白磁", "Porcelain", false, plain(0xfafbfc, 0xf3f5f7, 0xf0f3f6, 0xe6eaef), .1, 0, 53},
        {"亜麻", "Linen", false, plain(0xf8f5f1, 0xf1ede7, 0xebe6df, 0xdfd8ce), .12, 0, 57},
        {"青磁", "Celadon", false, plain(0xf4f7f3, 0xe8efe8, 0xe0e8e1, 0xccd9d0), .12, 0, 61},
        {"薄氷", "Thin ice", false, plain(0xf8f9fe, 0xebeffb, 0xe7edf9, 0xd8daf2), .14, 0, 65},
        {"鳥の子", "Pale paper", false, plain(0xfaf8f2, 0xf6f2e8, 0xf3efe4, 0xeae4d6), .08, 0, 69},
        {"蜂蜜", "Honey", false, plain(0xfdf9ef, 0xf8f1df, 0xf6edd7, 0xeee0c2), .1, 0, 73},
        {"花曇り", "Clouded blossom", false, plain(0xf9f6fa, 0xeeecf7, 0xeaf1f7, 0xdee4f1), .14, 0, 77},
        {"桃花", "Peach blossom", false, plain(0xfff6f2, 0xffebe6, 0xfff2e6, 0xfbdedb), .12, 0, 81},
        {"炭", "Charcoal", true, plain(0x4a4c50, 0x3f4145, 0x393b3e, 0x2c2e31), .1, 0, 85},
        {"濃藍", "Deep indigo", true, plain(0x46516b, 0x3b4660, 0x333d55, 0x272f45), .12, 0, 89},
        {"鉄紺", "Steel blue", true, plain(0x3e5866, 0x334b58, 0x2b404c, 0x1f303a), .12, 0, 93},
        {"夕凪", "Evening calm", true, plain(0x4f5872, 0x5a5a73, 0x665e74, 0x74626f), .12, 0, 97},
        {"焦茶", "Dark roast", true, plain(0x54453b, 0x463930, 0x3b3028, 0x2a221c), .1, 0, 101},
        {"常磐", "Evergreen", true, plain(0x3a4a46, 0x303e3b, 0x283431, 0x1b2523), .1, 0, 105},
        {"葡萄", "Grape", true, plain(0x544756, 0x463b48, 0x3b323e, 0x2a242d), .12, 0, 109},
        {"淡墨", "Pale ink", false, plain(0xf8f8f7, 0xf0f0ee, 0xeeedeb, 0xe1e0de), .12, 0, 113},
        {"薄桜", "Pale cherry", false, plain(0xfff9f9, 0xfdf0f2, 0xfcedf0, 0xf7e0e6), .12, 0, 117},
        {"薄空", "Pale sky", false, plain(0xf7fbfe, 0xebf5fb, 0xe8f3fa, 0xd7e8f3), .12, 0, 121},
        {"若草", "Young grass", false, plain(0xfafcf3, 0xf1f6e6, 0xeef4e2, 0xdfead0), .12, 0, 125},
        {"藤色", "Pale lilac", false, plain(0xfbf9fd, 0xf3f0fa, 0xeeebf8, 0xe2dcf1), .12, 0, 129},
        {"杏", "Apricot", false, plain(0xfffaf5, 0xfef1e5, 0xfdeee0, 0xf9e0cd), .12, 0, 133},
        {"クリーム", "Cream", false, plain(0xfffdf4, 0xfdf9e6, 0xfcf6de, 0xf6edc9), .1, 0, 137},
        {"薄荷", "Mint", false, plain(0xf6fcfa, 0xe9f7f3, 0xe5f4f0, 0xd2e9e2), .12, 0, 141},
        {"ミルクティー", "Milk tea", false, plain(0xfaf6f1, 0xf3ebe2, 0xf0e6db, 0xe5d8ca), .1, 0, 145},
        {"霧", "Fog", false, plain(0xf6f8f9, 0xebeff1, 0xe7ebee, 0xd9e0e4), .12, 0, 149},
        {"夕映え", "Afterglow", false, plain(0xeff3fa, 0xf5f0f6, 0xf9eeec, 0xfbe6dc), .14, 0, 153},
        {"真珠", "Pearl", false, plain(0xfbfbfd, 0xf4f5fa, 0xf5f2f8, 0xe8ebf3), .12, 0, 157},
        {"雨空", "Rainy sky", false, plain(0xf1f4f7, 0xe6ebf0, 0xe2e8ee, 0xd2dae3), .12, 0, 161},
        {"渚", "Shore", false, plain(0xf5fbfa, 0xe8f4f4, 0xecf2ef, 0xefe9dd), .14, 0, 165},
        {"宵紫", "Violet dusk", true, plain(0x504a62, 0x464158, 0x3d384d, 0x2e2b3b), .12, 0, 169},
        {"星月夜", "Starlit night", true, plain(0x414e67, 0x39465e, 0x323d53, 0x262e40), .12, 0, 173},
        {"生成り", "Unbleached cloth", false, plain(0xfbf9f5, 0xf7f4ed, 0xf5f1e9, 0xeee8dd), .1, 0, 177},
        {"灰桜", "Greyish pink", false, plain(0xf8f4f3, 0xf0e9e8, 0xece4e3, 0xe1d7d7), .12, 0, 181},
        {"カフェオレ", "Coffee with milk", false, plain(0xf9f4ec, 0xf1e7da, 0xede1d2, 0xe1d2be), .1, 0,
         185},
        {"雪明かり", "Snow light", false, plain(0xfafcfd, 0xf1f6fa, 0xeef4f9, 0xe1eaf2), .12, 0, 189},
        {"白藍", "Pale indigo", false, plain(0xf6fafd, 0xe9f2f9, 0xe6f0f7, 0xd5e4f0), .12, 0, 193},
        {"桜貝", "Pink shell", false, plain(0xfffaf6, 0xfdf0ea, 0xfbebe6, 0xf6dcd6), .12, 0, 197},
        {"若竹", "Young bamboo", false, plain(0xf8fbf2, 0xebf4e6, 0xe6f1e4, 0xd3e5d8), .12, 0, 201},
        {"ラベンダー", "Lavender", false, plain(0xfaf8fd, 0xf0ecf9, 0xf0eaf6, 0xe6daee), .12, 0, 205},
        {"レモン", "Lemon peel", false, plain(0xfefef2, 0xfbfae1, 0xfafadf, 0xf2f0c4), .12, 0, 209},
        {"虹色", "Iridescent", false, plain(0xfdf1f1, 0xf1f3fb, 0xf0f8ee, 0xe3edf8), .12, 0, 213},
        {"早春", "Early spring", false, plain(0xfbfaf4, 0xf7f2ea, 0xfaeeed, 0xf4e0e1), .12, 0, 217},
        {"春風", "Spring wind", false, plain(0xf2f9f6, 0xf3f8ea, 0xf3f6e2, 0xf4f1d2), .12, 0, 221},
        {"新緑", "Fresh green", false, plain(0xfbfdee, 0xf0f7de, 0xe9f3d9, 0xd3e6c2), .12, 0, 225},
        {"紫陽花", "Hydrangea", false, plain(0xf2f6fc, 0xe8edf9, 0xe9e8f7, 0xdad8ef), .12, 0, 229},
        {"水面", "Water surface", false, plain(0xf4fbfc, 0xe4f3f6, 0xe8f5f4, 0xd3e9ec), .12, 0, 233},
        {"夏空", "Summer sky", false, plain(0xdfeef9, 0xe8f3fa, 0xf2f8fb, 0xf9fbf6), .12, 0, 237},
        {"秋桜", "Cosmos", false, plain(0xfcf7fb, 0xf7ebf3, 0xfaeeee, 0xf5e2e0), .12, 0, 241},
        {"紅葉", "Autumn leaves", false, plain(0xfdf8ef, 0xfaeedf, 0xf9e8da, 0xf3d9cb), .12, 0, 245},
        {"月見", "Moon viewing", false, plain(0xf2f0f4, 0xefecee, 0xf6f0e2, 0xf4e9cd), .12, 0, 249},
        {"氷晶", "Ice crystals", false, plain(0xf8fbfe, 0xecf3fb, 0xecf0fa, 0xdee4f4), .12, 0, 253},
        {"柊", "Holly", false, plain(0xf6f8f3, 0xebf1e9, 0xf5efe9, 0xeedfd8), .12, 0, 257},
        {"湖", "Lake", false, plain(0xf0f6f8, 0xe2ecf0, 0xe4eeee, 0xcfdfe1), .12, 0, 261},
        {"草原", "Meadow", false, plain(0xedf6fa, 0xecf5f0, 0xeef5e2, 0xdcebc8), .12, 0, 265},
        {"街角", "Street corner", false, plain(0xf7f4f1, 0xf0ebe9, 0xeee7e7, 0xe2d9dc), .12, 0, 269},
        {"飴色", "Amber candy", false, plain(0xfcf7ef, 0xf7eee2, 0xf8eae2, 0xefdccf), .12, 0, 273},
        {"木目", "Wood grain", false, plain(0xfbf5eb, 0xf5eada, 0xf1e4d1, 0xe6d4ba), .12, 0, 277},
        {"画素", "Pixels", false, plain(0xeefaf6, 0xe9f3f8, 0xebeef9, 0xe3def3), .12, 0, 281},
        {"舞踏会", "Ballroom", false, plain(0xfcf5f7, 0xf6eaf1, 0xf1e8f5, 0xe4dbee), .12, 0, 285},
        {"絵本", "Picture book", false, plain(0xedf6fa, 0xf3f7f2, 0xfaf7e8, 0xf8eed6), .12, 0, 289},
        {"便箋", "Writing paper", false, plain(0xfbfaf4, 0xf1f4f7, 0xf2f1ec, 0xe2e8ef), .12, 0, 293},
        {"大理石", "Marble", false, plain(0xfaf9f7, 0xf1efec, 0xf4f1ec, 0xe5e0d8), .12, 0, 297},
        {"古書", "Old books", false, plain(0xf9f5ea, 0xf1ecdd, 0xeeead9, 0xe0dcc4), .12, 0, 301},
        {"真鍮", "Brass", false, plain(0xfbf8ee, 0xf5efdc, 0xf1ead6, 0xe5dabb), .12, 0, 305},
        {"風船", "Balloons", false, plain(0xfdf2f2, 0xfcf6e8, 0xeef5fa, 0xe4eef8), .12, 0, 309},
        {"夜景", "City at night", true, plain(0x465069, 0x454a63, 0x4a4560, 0x38324a), .12, 0, 313},
        {"川辺", "Riverside", true, plain(0x41524c, 0x374842, 0x2f403c, 0x212f2c), .12, 0, 317},
        {"光の幕", "Curtain of light", true, plain(0x33505a, 0x34495c, 0x383f5c, 0x2f2c47), .12, 0, 321},
        // Colours of the same weight: only the hue, a light somewhere and its place change.
        // Dark ones are never black and keep their colours low, so that nothing glares.
        {"石墨", "Graphite", true, lit({0.24, 0.006, 260}, {0.36, 0.01, 250}, 0.2, 0.1), .12, 0, 331},
        {"黒曜石", "Obsidian", true, lit({0.19, 0.008, 285}, {0.33, 0.02, 290}, 0.75, 0.15), .12, 0, 335},
        {"月面", "Surface of the moon", true, lit({0.27, 0.004, 90}, {0.4, 0.006, 80}, 0.5, 0), .12, 0,
         339},
        {"スレート", "Slate", true, lit({0.3, 0.014, 240}, {0.42, 0.016, 230}, 0.15, 0.2), .12, 0, 343},
        {"黒檀", "Ebony", true, lit({0.21, 0.01, 50}, {0.33, 0.02, 55}, 0.8, 0.9), .12, 0, 347},
        {"銀幕", "Silver screen", true, lit({0.24, 0.003, 0}, {0.42, 0.004, 0}, 0.5, 0.35), .12, 0, 351},
        {"真夜中", "Midnight", true, lit({0.2, 0.035, 265}, {0.33, 0.05, 258}, 0.5, 0), .12, 0, 355},
        {"夜の海", "Sea at night", true, lit({0.22, 0.035, 235}, {0.36, 0.05, 215}, 0.5, 1), .12, 0, 359},
        {"群青", "Ultramarine", true, lit({0.27, 0.065, 268}, {0.37, 0.07, 262}, 0.2, 0.2), .12, 0, 363},
        {"冬の夜", "Winter night", true, lit({0.25, 0.022, 245}, {0.4, 0.025, 225}, 0.8, 0.1), .12, 0,
         367},
        {"青い炎", "Blue flame", true, lit({0.21, 0.03, 262}, {0.38, 0.06, 235}, 0.5, 1), .12, 0, 371},
        {"雨の街", "Town in the rain", true, lit({0.28, 0.015, 235}, {0.38, 0.035, 60}, 0.8, 0.7), .12, 0,
         375},
        {"藍染", "Indigo dye", true, lit({0.26, 0.055, 278}, {0.35, 0.05, 262}, 0.1, 0.9), .12, 0, 379},
        {"夜のプール", "Pool at night", true, lit({0.25, 0.035, 220}, {0.42, 0.045, 200}, 0.3, 0.8), .12,
         0, 383},
        {"深い森", "Deep forest", true, lit({0.23, 0.028, 160}, {0.35, 0.04, 150}, 0.7, 0), .12, 0, 387},
        {"孔雀", "Peacock", true, lit({0.26, 0.04, 195}, {0.36, 0.05, 220}, 0.9, 0.2), .12, 0, 391},
        {"苔石", "Mossy stone", true, lit({0.28, 0.018, 130}, {0.39, 0.03, 125}, 0.2, 0.9), .12, 0, 395},
        {"松葉", "Pine needles", true, lit({0.24, 0.025, 150}, {0.34, 0.03, 170}, 0.1, 0.1), .12, 0, 399},
        {"翡翠", "Jade", true, lit({0.22, 0.03, 175}, {0.37, 0.045, 168}, 0.5, 0.4), .12, 0, 403},
        {"橄欖", "Olive grove", true, lit({0.29, 0.028, 110}, {0.39, 0.035, 95}, 0.8, 0.2), .12, 0, 407},
        {"蛍火", "Glow of a firefly", true, lit({0.21, 0.02, 165}, {0.35, 0.045, 115}, 0.3, 0.8), .12, 0,
         411},
        {"胡桃", "Walnut", true, lit({0.27, 0.025, 55}, {0.38, 0.035, 62}, 0.2, 0.1), .12, 0, 415},
        {"洋灯", "Oil lamp", true, lit({0.23, 0.015, 60}, {0.41, 0.05, 75}, 0.85, 0.1), .12, 0, 419},
        {"珈琲", "Coffee", true, lit({0.25, 0.02, 50}, {0.36, 0.03, 65}, 0.5, 0.5), .12, 0, 423},
        {"琥珀", "Amber", true, lit({0.24, 0.03, 65}, {0.39, 0.06, 75}, 0.3, 0.9), .12, 0, 427},
        {"煉瓦", "Brick", true, lit({0.28, 0.04, 35}, {0.37, 0.05, 42}, 0.1, 0.2), .12, 0, 431},
        {"止まり木", "Late at the bar", true, lit({0.21, 0.022, 20}, {0.36, 0.05, 55}, 0.2, 0.85), .12, 0,
         435},
        {"葡萄酒", "Wine", true, lit({0.25, 0.05, 10}, {0.35, 0.06, 18}, 0.8, 0.15), .12, 0, 439},
        {"天鵞絨", "Velvet", true, lit({0.24, 0.05, 350}, {0.34, 0.055, 0}, 0.3, 0.2), .12, 0, 443},
        {"緞帳", "Stage curtain", true, lit({0.23, 0.05, 22}, {0.35, 0.06, 30}, 0.5, 1), .12, 0, 447},
        {"夜の薔薇", "Rose at night", true, lit({0.24, 0.035, 340}, {0.39, 0.05, 5}, 0.7, 0.4), .12, 0,
         451},
        {"煤桃", "Dusky pink", true, lit({0.32, 0.025, 5}, {0.42, 0.035, 20}, 0.2, 0.2), .12, 0, 455},
        {"桜月夜", "Cherries at night", true, lit({0.23, 0.025, 300}, {0.41, 0.04, 350}, 0.75, 0.1), .12,
         0, 459},
        {"柘榴", "Pomegranate", true, lit({0.22, 0.045, 15}, {0.36, 0.065, 8}, 0.15, 0.9), .12, 0, 463},
        {"菫", "Violets", true, lit({0.27, 0.05, 295}, {0.38, 0.055, 305}, 0.2, 0.2), .12, 0, 467},
        {"紫紺", "Deep violet", true, lit({0.22, 0.045, 285}, {0.34, 0.05, 300}, 0.85, 0.9), .12, 0, 471},
        {"銀河", "Galaxy", true, lit({0.19, 0.03, 280}, {0.36, 0.05, 320}, 0.4, 0.4), .12, 0, 475},
        {"夢の入口", "Edge of a dream", true, lit({0.27, 0.035, 290}, {0.41, 0.045, 240}, 0.9, 0.1), .12,
         0, 479},
        {"藤の夜", "Wisteria at night", true, lit({0.29, 0.03, 300}, {0.42, 0.04, 290}, 0.5, 0), .12, 0,
         483},
        {"黄昏", "Twilight", true, lit({0.26, 0.035, 285}, {0.42, 0.05, 35}, 0.5, 1), .12, 0, 487},
        {"夜明け前", "Before dawn", true, lit({0.22, 0.035, 262}, {0.41, 0.045, 50}, 0.9, 1), .12, 0,
         491},
        {"逢魔が時", "Hour of dusk", true, lit({0.25, 0.03, 270}, {0.39, 0.045, 350}, 0.1, 1), .12, 0,
         495},
        {"白夜", "White night", true, lit({0.31, 0.02, 230}, {0.45, 0.03, 85}, 0.5, 1), .12, 0, 499},
        {"北の空", "Northern sky", true, lit({0.21, 0.03, 240}, {0.39, 0.055, 165}, 0.4, 0.1), .12, 0,
         503},
        {"残り灯", "Last lights", true, lit({0.21, 0.025, 285}, {0.37, 0.05, 340}, 0.1, 0.3), .12, 0,
         507},
        {"嵐の前", "Before the storm", true, lit({0.28, 0.018, 255}, {0.4, 0.02, 110}, 0.5, 1), .12, 0,
         511},
        {"黒絹", "Black silk", true, lit({0.23, 0.006, 270}, {0.31, 0.008, 270}, 0.6, 0.3), .24, .03,
         515},
        {"紺の絹", "Navy silk", true, lit({0.25, 0.04, 262}, {0.33, 0.045, 255}, 0.6, 0.3), .24, .03,
         519},
        {"緑の絹", "Green silk", true, lit({0.25, 0.03, 165}, {0.33, 0.035, 170}, 0.6, 0.3), .24, .03,
         523},
        {"紫の絹", "Plum silk", true, lit({0.26, 0.035, 325}, {0.34, 0.04, 330}, 0.6, 0.3), .24, .03,
         527},
        {"新雪", "Fresh snow", false, lit({0.978, 0.004, 240}, {0.952, 0.012, 250}, 0.8, 0.9), .12, 0,
         531},
        {"石膏", "Plaster", false, lit({0.966, 0.004, 70}, {0.938, 0.008, 60}, 0.8, 0.9), .12, 0, 535},
        {"霧雨", "Drizzle", false, lit({0.958, 0.007, 230}, {0.925, 0.012, 240}, 0.2, 1), .12, 0, 539},
        {"漉き紙", "Handmade paper", false, lit({0.97, 0.012, 90}, {0.943, 0.016, 80}, 0.9, 0.8), .12, 0,
         543},
        {"麦", "Wheat", false, lit({0.966, 0.02, 90}, {0.933, 0.033, 82}, 0.7, 1), .12, 0, 547},
        {"桃の花", "Peach in bloom", false, lit({0.966, 0.013, 20}, {0.932, 0.028, 10}, 0.8, 0.8), .12, 0,
         551},
        {"鴇色", "Ibis pink", false, lit({0.962, 0.016, 30}, {0.928, 0.032, 22}, 0.1, 0.9), .12, 0, 555},
        {"淡い珊瑚", "Pale coral", false, lit({0.966, 0.014, 38}, {0.922, 0.04, 32}, 0.9, 0.9), .12, 0,
         559},
        {"薔薇水", "Rose water", false, lit({0.967, 0.013, 355}, {0.938, 0.026, 345}, 0.2, 0.1), .12, 0,
         563},
        {"朝焼け", "Sunrise", false, lit({0.962, 0.02, 70}, {0.93, 0.034, 22}, 0.6, 1), .12, 0, 567},
        {"凪", "Dead calm", false, lit({0.956, 0.018, 75}, {0.925, 0.024, 290}, 0.4, 1), .12, 0, 571},
        {"若葉影", "Shade of new leaves", false, lit({0.967, 0.016, 125}, {0.93, 0.032, 135}, 0.9, 0.1),
         .12, 0, 575},
        {"抹茶", "Matcha", false, lit({0.956, 0.024, 115}, {0.92, 0.038, 122}, 0.8, 0.9), .12, 0, 579},
        {"薄青磁", "Light celadon", false, lit({0.956, 0.016, 175}, {0.92, 0.028, 182}, 0.2, 0.9), .12, 0,
         583},
        {"泉", "Spring water", false, lit({0.97, 0.011, 205}, {0.934, 0.028, 210}, 0.5, 1), .12, 0, 587},
        {"水色の窓", "Blue window", false, lit({0.967, 0.012, 235}, {0.93, 0.032, 240}, 0.8, 0.2), .12, 0,
         591},
        {"氷河", "Glacier", false, lit({0.967, 0.01, 220}, {0.92, 0.026, 232}, 0.1, 0.8), .12, 0, 595},
        {"露草", "Dayflower", false, lit({0.957, 0.018, 262}, {0.92, 0.036, 265}, 0.9, 0.8), .12, 0, 599},
        {"藤の雨", "Rain of wisteria", false, lit({0.962, 0.014, 300}, {0.93, 0.032, 305}, 0.4, 0), .12,
         0, 603},
        {"虹の端", "End of the rainbow", false, lit({0.966, 0.016, 20}, {0.944, 0.024, 200}, 0.9, 0.7),
         .12, 0, 607},
        {"シャボン玉", "Soap bubble", false, lit({0.97, 0.013, 325}, {0.944, 0.026, 190}, 0.2, 0.8), .12,
         0, 611},
        {"綿菓子", "Cotton candy", false, lit({0.966, 0.015, 350}, {0.938, 0.024, 240}, 0.8, 0.9), .12, 0,
         615},
        {"アカシアの蜜", "Acacia honey", false, lit({0.962, 0.026, 88}, {0.927, 0.045, 80}, 0.3, 1), .12,
         0, 619},
        {"洋梨", "Pear", false, lit({0.966, 0.023, 108}, {0.935, 0.033, 112}, 0.7, 0.9), .12, 0, 623},
        {"ミルクと紅茶", "Milk and tea", false, lit({0.948, 0.017, 70}, {0.914, 0.026, 60}, 0.2, 0.9),
         .12, 0, 627},
        {"薄墨桜", "Grey cherry blossom", false, lit({0.952, 0.008, 350}, {0.925, 0.014, 330}, 0.8, 0.1),
         .12, 0, 631},
        {"白絹", "White silk", false, lit({0.968, 0.004, 90}, {0.945, 0.007, 80}, 0.5, 0.6), .24, .022,
         635},
        {"桜の絹", "Cherry silk", false, lit({0.963, 0.012, 358}, {0.937, 0.022, 350}, 0.5, 0.6), .24,
         .022, 639},
        // Two neighbours or opposites on the colour wheel that melt into each other
        {"花の雨", "Rain of blossoms", false, lit({0.968, 0.016, 352}, {0.935, 0.034, 262}, 0.85, 0.85),
         .12, 0, 643},
        {"真珠貝", "Mother of pearl", false, lit({0.972, 0.008, 70}, {0.948, 0.02, 318}, 0.2, 0.9), .12,
         0, 647},
        {"街の灯り", "Lights of a town", false, lit({0.958, 0.012, 62}, {0.925, 0.034, 32}, 0.85, 0.1),
         .12, 0, 651},
        {"桃と蜜柑", "Peach and orange", false, lit({0.968, 0.02, 12}, {0.945, 0.044, 76}, 0.9, 0.1), .12,
         0, 655},
        {"根雪", "Lasting snow", false, lit({0.975, 0.006, 225}, {0.945, 0.022, 200}, 0.5, 1), .12, 0,
         659},
        {"秋桜の野", "Field of cosmos", false, lit({0.968, 0.017, 350}, {0.935, 0.036, 315}, 0.15, 0.9),
         .12, 0, 663},
        {"宝石箱", "Jewel box", false, lit({0.968, 0.016, 92}, {0.935, 0.032, 18}, 0.85, 0.85), .12, 0,
         667},
        {"電子の空", "Electric sky", false, lit({0.965, 0.015, 285}, {0.93, 0.036, 328}, 0.9, 0.15), .12,
         0, 671},
        {"氷の結晶", "Crystal of ice", false, lit({0.97, 0.012, 215}, {0.935, 0.034, 268}, 0.2, 0.2), .12,
         0, 675},
        {"画面の空", "Sky on a screen", false, lit({0.968, 0.016, 172}, {0.94, 0.032, 270}, 0.9, 0.9),
         .12, 0, 679},
        {"晴天", "Clear day", false, lit({0.974, 0.01, 205}, {0.925, 0.042, 242}, 0.3, 0), .12, 0, 683},
        {"朝の便り", "Morning letter", false, lit({0.97, 0.012, 85}, {0.945, 0.024, 212}, 0.9, 0.9), .12,
         0, 687},
        {"雨上がりの虹", "Rainbow after rain", false,
         corners({0.962, 0.022, 10}, {0.968, 0.026, 95}, {0.955, 0.024, 290}, {0.958, 0.024, 190}), .12,
         0, 691},
        {"砂浜", "Sands", false, lit({0.966, 0.018, 85}, {0.935, 0.034, 205}, 0.5, 0), .12, 0, 695},
        {"暮れ残り", "Last of the daylight", false, lit({0.964, 0.024, 48}, {0.93, 0.036, 305}, 0.5, 0),
         .12, 0, 699},
        {"ひまわりの空", "Sky above sunflowers", false,
         lit({0.974, 0.02, 95}, {0.928, 0.042, 235}, 0.8, 0), .12, 0, 703},
        {"色とりどり", "Every colour", false,
         corners({0.958, 0.024, 230}, {0.96, 0.024, 350}, {0.968, 0.026, 100}, {0.958, 0.024, 160}), .12,
         0, 707},
        {"天の川", "Milky Way", true, lit({0.255, 0.05, 268}, {0.37, 0.055, 305}, 0.75, 0.05), .12, 0,
         711},
        {"柘榴石", "Garnet", true, lit({0.225, 0.05, 8}, {0.34, 0.075, 42}, 0.8, 0.95), .12, 0, 715},
        {"胡桃の木", "Walnut tree", true, lit({0.235, 0.026, 58}, {0.33, 0.042, 98}, 0.15, 0.1), .12, 0,
         719},
        {"深煎り", "Roasted beans", true, lit({0.225, 0.018, 40}, {0.34, 0.045, 64}, 0.5, 1), .12, 0,
         723},
        {"硬玉", "Jadeite", true, lit({0.23, 0.036, 162}, {0.345, 0.05, 200}, 0.85, 0.1), .12, 0, 727},
        // Quiet ones for a score that runs: hardly a colour, and a little more light on one side
        {"石灰", "Limestone", false, lit({0.972, 0.002, 260}, {0.992, 0.001, 260}, 0.5, 0.1), .1, 0, 731},
        {"水鏡", "Mirror of water", false, lit({0.938, 0.012, 225}, {0.978, 0.005, 215}, 0.25, 0), .1, 0,
         733},
        {"桜鼠", "Greyish cherry", false, lit({0.944, 0.012, 350}, {0.98, 0.006, 20}, 0.72, 0.1), .1, 0,
         737},
        {"砂紙", "Sand", false, lit({0.942, 0.012, 82}, {0.982, 0.006, 92}, 0.3, 0), .1, 0, 739},
        {"墨", "Ink", true, lit({0.198, 0.005, 265}, {0.262, 0.009, 268}, 0.78, 0.2), .1, 0, 743},
        {"藍墨", "Indigo ink", true, lit({0.19, 0.02, 262}, {0.258, 0.028, 258}, 0.5, 0), .1, 0, 751},
        {"炉端", "Hearth", true, lit({0.2, 0.008, 52}, {0.268, 0.014, 56}, 0.22, 0.2), .1, 0, 757},
        {"青墨", "Teal ink", true, lit({0.198, 0.013, 205}, {0.264, 0.02, 196}, 0.75, 0), .1, 0, 761},
        // Two or three hues of a split-complementary scheme
        {"三色の虹", "Rainbow of three", false,
         corners({0.96, 0.02, 294}, {0.968, 0.026, 86}, {0.955, 0.026, 236}, {0.96, 0.02, 294}), .12, 0,
         767},
        {"夏の雲", "Summer clouds", false, lit({0.976, 0.012, 76}, {0.925, 0.044, 243}, 0.7, 0), .12, 0,
         771},
        {"航空便", "Air mail", false, lit({0.97, 0.013, 78}, {0.942, 0.026, 246}, 0.9, 0.9), .12, 0, 775},
        {"風船と空", "Balloons and sky", false,
         corners({0.958, 0.026, 222}, {0.96, 0.024, 6}, {0.968, 0.02, 20}, {0.958, 0.024, 214}), .12, 0,
         779},
        {"凪の海", "Sea without wind", false, lit({0.962, 0.016, 80}, {0.925, 0.028, 248}, 0.4, 1), .12,
         0, 783},
        {"明けの空", "Sky at dawn", true, lit({0.22, 0.036, 258}, {0.41, 0.045, 74}, 0.9, 1), .12, 0,
         787},
    };
    return all;
}
