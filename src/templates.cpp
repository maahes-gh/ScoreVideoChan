#include "finale.h"

Edit restyled(const Edit &edit, Edit look) {
    look.boundary = edit.boundary;
    look.groups = edit.groups;
    look.offsets = edit.offsets;
    look.poses = edit.poses;
    look.keys = edit.keys;
    look.acts = edit.acts;
    look.audioPath = edit.audioPath;
    look.audioStart = edit.audioStart;
    look.audioEnd = edit.audioEnd;
    look.timing = edit.timing;
    look.piano.midi = edit.piano.midi;
    look.piano.shift = edit.piano.shift;
    const auto style = look.opening;
    look.opening = edit.opening;
    look.opening.design = style.design;
    look.opening.motion = style.motion;
    look.opening.colour = style.colour;
    look.opening.japanese = style.japanese;
    look.opening.latin = style.latin;
    look.ending = restyled(edit.ending, look.ending);
    look.cover = edit.cover;
    look.fps = edit.fps;
    look.fine = edit.fine;
    look.extent = edit.extent;
    look.info = edit.info;
    look.shorts = edit.shorts;
    look.caption = edit.caption;
    return look;
}

Ending restyled(const Ending &ending, const Ending &look) {
    auto result = ending;
    result.design = look.design;
    result.motion = look.motion;
    result.colour = look.colour;
    result.japanese = look.japanese;
    result.latin = look.latin;
    return result;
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

Shorts restyled(const Shorts &shorts, Shorts look) {
    look.named = shorts.named;
    look.title = shorts.title;
    look.subtitle = shorts.subtitle;
    look.extent = shorts.extent;
    look.finale = restyled(shorts.finale, look.finale);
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
    static constexpr std::array names{"/templates.json", "/thumbnails.json", "/shorts.json"};
    return Gallery::home() + names[kind];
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

} // namespace

QString nameOf(Kind kind) {
    static constexpr std::array names{"video", "thumbnail", "shorts"};
    return names[kind];
}

QString &originIn(Kind kind, Edit &edit) {
    return kind == Video ? edit.origin : kind == Thumbnails ? edit.cover.origin : edit.shorts.origin;
}

Look named(Look look, Kind kind) {
    originIn(kind, look.edit) = look.key;
    return look;
}

Edit only(Kind kind, const Edit &edit) {
    Edit result;
    if (kind == Video) {
        result = restyled(result, edit);
        result.origin.clear();
        return result;
    }
    if (kind == Uprights) {
        result.shorts = restyled(result.shorts, edit.shorts);
        result.shorts.origin.clear();
        return result;
    }
    result.cover = restyled(result.cover, edit.cover);
    result.cover.origin.clear();
    if (result.cover.figure.isEmpty())
        result.cover.figurePose = {};
    return result;
}

QList<Look> own(Kind kind) {
    divide();
    QList<Look> result;
    const auto templates = read(kind);
    for (auto it = templates.begin(); it != templates.end(); ++it)
        try {
            result.append(named({it.key(), "own/" + it.key(),
                                 only(kind, decodeEdit(it.value().toObject(), Gallery::home()))},
                                kind));
        } catch (const QString &) { // from a newer version perhaps; it stays in the file
        }
    return result;
}

bool fits(Kind kind, const Edit &edit, const Look &look) {
    // Hardly any two templates share a background, and most questions end here. The rest
    // compares copies of everything.
    if (kind == Video && !(edit.backdrop == look.edit.backdrop))
        return false;
    auto before = edit, after = apply(kind, edit, look);
    originIn(kind, before) = originIn(kind, after);
    return after == before;
}

QString match(Kind kind, const Edit &edit) {
    auto all = presets(kind);
    try {
        all += own(kind);
    } catch (const QString &) { // told when one is saved
    }
    const auto look = std::ranges::find_if(all, [&](const Look &l) { return fits(kind, edit, l); });
    return look == all.end() ? QString() : look->key;
}

Edit apply(Kind kind, const Edit &edit, const Look &look) {
    if (kind == Video)
        return restyled(edit, look.edit);
    auto result = edit;
    if (kind == Uprights)
        result.shorts = restyled(edit.shorts, look.edit.shorts);
    else
        result.cover = restyled(edit.cover, look.edit.cover);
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

QString chosen(Kind kind) { return choices()[nameOf(kind)].toString(); }

void choose(Kind kind, const QString &key) {
    auto all = choices();
    if (key.isEmpty())
        all.remove(nameOf(kind));
    else
        all[nameOf(kind)] = key;
    store(choicesPath(), all);
}

std::optional<Look> partner(Kind kind, const Look &video) {
    if (video.key == chosen(Video))
        if (const auto look = find(kind, chosen(kind)))
            return look;
    if (kind == Uprights && video.preset)
        return find(kind, video.upright);
    return find(kind, video.cover.isEmpty() ? video.key : video.cover);
}

bool plain(Kind kind, const Edit &edit) {
    auto all = presets(kind);
    try {
        all += own(kind);
    } catch (const QString &) {
    }
    if (kind == Thumbnails)
        for (const auto &cover : formerCovers())
            all.append(Look{{}, {}, {.cover = cover}});
    return std::ranges::any_of(all, [&](const Look &look) { return fits(kind, edit, look); });
}

Edit fresh(bool printed) {
    Edit edit;
    auto video = find(Video, chosen(Video));
    if (!printed && !(video && video->edit.visual.on()))
        video = find(Video, standardNotes);
    if (video)
        edit = apply(Video, edit, *video);
    for (const auto kind : {Thumbnails, Uprights})
        if (const auto look = video ? partner(kind, *video) : find(kind, chosen(kind)))
            edit = apply(kind, edit, *look);
    return edit;
}
} // namespace Templates
