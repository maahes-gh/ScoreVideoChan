#include "thumbnail.h"

Edit restyled(const Edit &edit, Edit look) {
    look.boundary = edit.boundary;
    look.groups = edit.groups;
    look.offsets = edit.offsets;
    look.poses = edit.poses;
    look.keys = edit.keys;
    look.audioPath = edit.audioPath;
    look.audioStart = edit.audioStart;
    look.audioEnd = edit.audioEnd;
    look.piano.midi = edit.piano.midi;
    look.piano.shift = edit.piano.shift;
    look.cover = edit.cover;
    return look;
}

Cover restyled(const Cover &cover, Cover look) {
    look.named = cover.named;
    look.title = cover.title;
    look.subtitle = cover.subtitle;
    look.first = cover.first;
    if (look.figure.isEmpty()) {
        look.figure = cover.figure;
        look.figurePose = cover.figurePose;
    }
    return look;
}

void startAudio(Edit &edit, int start) {
    edit.audioStart = start;
    edit.audioEnd = qMax(edit.audioEnd, qMax(0, start) + 100);
}

namespace Templates {
namespace {
// Each kind has one file with all templates by their names, in the form of a project.
QString path(Kind kind) {
    return Gallery::home() + (kind == Video ? "/templates.json" : "/thumbnails.json");
}

QJsonObject read(Kind kind) {
    QFile file(path(kind));
    if (!file.exists())
        return {};
    // Never start again from nothing, or the next template would replace all others.
    const auto text =
        file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()) : QJsonDocument();
    if (!text.isObject())
        throw say("テンプレートのファイルを読み込めません。\n",
                  "The file with the templates could not be read.\n") +
            QDir::toNativeSeparators(path(kind));
    return text.object();
}

void store(const QString &path, const QJsonObject &obj) {
    const auto bytes = QJsonDocument(obj).toJson();
    QDir().mkpath(Gallery::home());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        throw say("テンプレートを保存できません。空き容量を確認してください。\n",
                  "The template could not be saved. Check the free space.\n") +
            QDir::toNativeSeparators(path);
}

void write(Kind kind, const QJsonObject &templates) { store(path(kind), templates); }

// One template used to be for the video and the thumbnail. Those with settings
// for the thumbnail are copied once, before anything else happens to them.
void divide() {
    if (QFileInfo::exists(path(Thumbnails)))
        return;
    QJsonObject before;
    try {
        before = read(Video);
    } catch (const QString &) { // told when it is needed
        return;
    }
    QJsonObject thumbnails;
    for (auto it = before.begin(); it != before.end(); ++it)
        if (it.value().toObject().contains("thumbnail"))
            thumbnails[it.key()] = it.value();
    if (!thumbnails.isEmpty())
        write(Thumbnails, thumbnails);
}

// What belongs to a piece or to the other window is left out.
Edit only(Kind kind, const Edit &edit) {
    Edit result;
    if (kind == Video)
        return restyled(result, edit);
    result.cover = restyled(result.cover, edit.cover);
    if (result.cover.figure.isEmpty())
        result.cover.figurePose = {};
    return result;
}

// A keyboard with its light. Without a height there is none.
struct Keys {
    int height = 0, colour = 0;
    int bar = 60, beam = 60, sparks = 60, smoke = 60;
};

// How a video moves, without an image it fades, and what is around the score.
struct Motion {
    const char *image;
    int fade, intro, titleZoom, margin, motion;
    int mesh = Backdrop::paper;
    Keys keys = {};
};

// A mood of the music, for the video and the thumbnail that goes with it.
struct Mood {
    const char *id;
    QString name;
    Motion motion;
    QString aboutVideo;
    Cover cover;
    QString aboutCover;
};

// The fonts come with the program.
Cover cover(int mesh, const QString &japanese, const QString &latin, int title, int subtitle, int blur,
            bool low = false) {
    Cover c;
    c.mesh = mesh;
    c.japanese = japanese;
    c.latin = latin;
    c.titlePose.zoom = title;
    c.subtitlePose.zoom = subtitle;
    c.blur = blur;
    c.low = low;
    return c;
}

Cover centred(Cover c) {
    c.titlePose.x = c.subtitlePose.x = 500;
    c.titleAlign = c.subtitleAlign = Cover::Centre;
    return c;
}

QList<Mood> moods() {
    const QString antique("Zen Antique"), round("Mochiy Pop One"), heavy("Dela Gothic One"),
        plain("Zen Kaku Gothic New");
    const Edit first;
    return {
        {"standard",
         say("標準 (推奨)", "Standard (default)"),
         {nullptr, first.fade, first.intro, first.titleZoom, first.margin, first.motion},
         say("短いフェード。どの曲にも合います。", "A short fade. Fits every piece."),
         {},
         say("朝の空の色と明朝体。どの曲にも合います。", "A morning sky and serifs. Fits every piece.")},
        {"japanese",
         say("和風", "Japanese"),
         {"brush.png", 800, 3500, 110, 96, 600},
         say("筆でなでるように切り替えます。和の曲や、しみじみした曲に。",
             "Changes with a stroke of a brush. For music with a Japanese air."),
         cover(6, {}, japaneseFont, 115, 90, 70),
         say("桜色と、すべて和文の明朝体。", "Cherry blossom and a Japanese typeface for all letters.")},
        {"nocturne",
         say("夜想曲", "Nocturne"),
         {"clouds.png", 1000, 4000, 100, 64, 900, 8, {18, 2, 55, 60, 35, 45}},
         say("宵の空に白い音符。鍵盤が金色に光り、雲が流れるように切り替わります。夜の曲や静かな曲に。",
             "White notes on an evening sky above keys with golden light, changing slowly like passing "
             "clouds. For quiet music of the night."),
         cover(16, antique, "Playfair Display", 115, 75, 70, true),
         say("月夜と、古い活字のような明朝体。文字は左下に置きます。",
             "A moonlit night and letters like old print, at the lower left.")},
        {"watercolour",
         say("水彩", "Watercolour"),
         {"watercolour.png", 900, 3500, 100, 96, 800, 6},
         say("淡い水色の背景。絵の具がにじむように切り替えます。バラードややさしい曲に。",
             "Pale blue that changes like paint that runs. For ballads and gentle pieces."),
         centred(cover(24, antique, "Playfair Display", 110, 75, 80, true)),
         say("にじんだ絵の具の背景。文字は下の中央にそろえます。",
             "Paint on wet paper, with the texts centred below.")},
        {"cafe",
         say("純喫茶", "Old cafe"),
         {"blinds.png", 700, 3000, 110, 64, 500, 12, {18, 3, 45, 50, 45, 45}},
         say("暖かい茶色に白い音符。鍵盤がランプのように光り、ブラインドを開けるように切り替わります。ジ"
             "ャズや昔の歌に。",
             "White notes on a warm brown above keys that glow like lamps, changing like opening blinds. "
             "For jazz and songs of old times."),
         cover(29, "Kaisei Decol", "Limelight", 120, 80, 60),
         say("ランプに照らされたステンドグラスと、飾りのある書体。",
             "Stained glass by lamplight and ornate letters.")},
        {"pop",
         say("ポップ", "Pop"),
         {"dots.png", 500, 2000, 130, 48, 250, 5},
         say("珊瑚色の背景。水玉が広がって切り替わります。大きなタイトルで、明るい曲に。",
             "Coral that changes with growing dots, and a large title. For cheerful pieces."),
         cover(27, round, round, 125, 95, 60),
         say("印刷の網点のような水色とピンク、丸く太い書体。",
             "Blue and pink like printed dots, with round, bold letters.")},
        {"neon",
         say("ネオン", "Neon"),
         {"diagonal.png", 350, 1500, 100, 56, 150, 10, {18, 5, 90, 85, 100, 40}},
         say("赤紫の夜に白い音符。鍵盤から火花が散り、斜めに素早く切り替わります。速い曲や激しい曲、電子"
             "音楽に。",
             "White notes on a purple night above keys that throw sparks, changing quickly along a "
             "diagonal. For fast, fierce or electronic music."),
         cover(18, heavy, heavy, 120, 80, 50, true),
         say("夜の街の灯りと、看板のような極太の書体。文字は左下に置きます。",
             "The lights of a city and letters like a sign, at the lower left.")},
        // About the notes instead of a mood
        {"piano",
         say("ピアノ", "Piano"),
         {nullptr, 500, 3000, 100, 48, 400, 9, {22}},
         say("大きめの鍵盤が光ります。深い青の背景に白い音符。ピアノ曲を演奏のように見せたいときに。",
             "A larger keyboard lights up below white notes on deep blue. Shows a piano piece like a "
             "performance."),
         cover(2, antique, "Playfair Display", 110, 75, 55, true),
         say("海の色と、古い活字のような明朝体。文字は左下に置きます。",
             "The colours of the sea and letters like old print, at the lower left.")},
        {"practice",
         say("練習用", "Practice"),
         {nullptr, 0, 1000, 80, 24, 0},
         say("余白を減らして楽譜を大きく出し、一瞬で切り替えます。弾きながら読む動画に。",
             "Large notes, small margins and cuts. For playing along."),
         cover(31, plain, plain, 70, 70, 5, true),
         say("白い紙に、ぼかしのない楽譜。文字を小さくして、楽譜をはっきり見せます。",
             "Clear notes on white paper with small texts, to show how the piece is written.")}};
}
} // namespace

QList<Look> presets(Kind kind) {
    QList<Look> result;
    for (const auto &mood : moods()) {
        Look look{mood.name, QString("preset/") + mood.id, {}, mood.aboutVideo, true};
        if (kind == Thumbnails) {
            look.edit.cover = mood.cover;
            look.about = mood.aboutCover;
        } else {
            const auto &[image, fade, intro, titleZoom, margin, motion, mesh, keys] = mood.motion;
            if (image)
                look.edit.maskPath = Gallery::fromProject(Gallery::Transitions, QString("app:") + image);
            look.edit.fade = fade;
            look.edit.intro = intro;
            look.edit.titleZoom = titleZoom;
            look.edit.margin = margin;
            look.edit.motion = motion;
            look.edit.backdrop.mesh = mesh;
            if (keys.height) {
                auto &piano = look.edit.piano;
                piano.on = true;
                piano.height = keys.height;
                piano.colour = keys.colour;
                piano.bar = keys.bar;
                piano.beam = keys.beam;
                piano.sparks = keys.sparks;
                piano.smoke = keys.smoke;
            }
        }
        result.append(look);
    }
    return result;
}

QList<Look> own(Kind kind) {
    divide();
    QList<Look> result;
    const auto templates = read(kind);
    for (auto it = templates.begin(); it != templates.end(); ++it)
        try {
            result.append({it.key(), "own/" + it.key(),
                           only(kind, decodeEdit(it.value().toObject(), Gallery::home()))});
        } catch (const QString &) { // from a newer version perhaps; it stays in the file
        }
    return result;
}

Edit apply(Kind kind, const Edit &edit, const Look &look) {
    auto result = edit;
    if (kind == Thumbnails) {
        result.cover = restyled(edit.cover, look.edit.cover);
        return result;
    }
    result = restyled(edit, look.edit);
    if (look.preset) // a mood says nothing about it
        result.fps = edit.fps;
    return result;
}

bool contains(Kind kind, const QString &name) {
    divide();
    return read(kind).contains(name);
}

void save(Kind kind, const QString &name, const Edit &edit) {
    divide();
    auto templates = read(kind);
    templates[name] = encodeEdit(only(kind, edit), Gallery::home());
    write(kind, templates);
}

void remove(Kind kind, const QString &name) {
    divide();
    auto templates = read(kind);
    templates.remove(name);
    write(kind, templates);
    if (chosen(kind) == "own/" + name)
        choose(kind, {});
}

std::optional<Look> find(Kind kind, const QString &key) {
    if (key.isEmpty())
        return {};
    auto all = presets(kind);
    if (!key.startsWith("preset/"))
        try {
            all = own(kind);
        } catch (const QString &) { // told when one is saved
        }
    for (const auto &look : all)
        if (look.key == key)
            return look;
    return {};
}

static QString choicesPath() { return Gallery::home() + "/defaults.json"; }

static QJsonObject choices() {
    QFile file(choicesPath());
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object()
                                          : QJsonObject();
}

static QString choiceOf(Kind kind) { return kind == Video ? "video" : "thumbnail"; }

QString chosen(Kind kind) { return choices()[choiceOf(kind)].toString(); }

void choose(Kind kind, const QString &key) {
    auto all = choices();
    if (key.isEmpty())
        all.remove(choiceOf(kind));
    else
        all[choiceOf(kind)] = key;
    store(choicesPath(), all);
}

std::optional<Look> partner(const Look &video) {
    if (video.key == chosen(Video))
        if (const auto look = find(Thumbnails, chosen(Thumbnails)))
            return look;
    return find(Thumbnails, video.key);
}

bool plain(const Edit &edit) {
    auto all = presets(Thumbnails);
    try {
        all += own(Thumbnails);
    } catch (const QString &) {
    }
    return std::ranges::any_of(all,
                               [&](const Look &look) { return apply(Thumbnails, edit, look) == edit; });
}

Edit fresh() {
    Edit edit;
    const auto video = find(Video, chosen(Video));
    if (video)
        edit = apply(Video, edit, *video);
    if (const auto look = video ? partner(*video) : find(Thumbnails, chosen(Thumbnails)))
        edit = apply(Thumbnails, edit, *look);
    return edit;
}
} // namespace Templates
