// A template in a file of its own, with its images, for other people.
#include "thumbnail.h"

namespace Templates {
namespace {
constexpr int version = 1;
constexpr qint64 largest = 80'000'000;

QString unreadable(const QString &path) {
    return say("このファイルはテンプレートとして読み込めません。\n",
               "This file could not be read as a template.\n") +
           QDir::toNativeSeparators(path);
}

// The images of a template, by their names in the file.
struct Image {
    const char *key;
    QString *path;
    Gallery::Kind kind;
};
std::array<Image, 5> imagesOf(Edit &edit) {
    return {{{"transition", &edit.maskPath, Gallery::Transitions},
             {"background", &edit.backdrop.picture, Gallery::Backgrounds},
             {"overlay", &edit.backdrop.over.picture, Gallery::Backgrounds},
             {"cover", &edit.cover.picture, Gallery::Backgrounds},
             {"character", &edit.cover.figure, Gallery::Figures}}};
}

// Every program has the transitions that came with it.
bool everywhere(const QString &file) {
    return !Gallery::added(file) && !Gallery::toProject(file).isEmpty();
}
} // namespace

void share(Kind kind, const Edit &settings, const QString &path) {
    auto edit = only(kind, settings);
    QJsonObject images;
    for (const auto &[key, file, place] : imagesOf(edit)) {
        if (file->isEmpty() || everywhere(*file))
            continue;
        QFile image(*file);
        if (!image.open(QIODevice::ReadOnly) || image.size() > largest / 4)
            throw say("テンプレートに入れる画像を読み込めません。\n",
                      "An image of the template could not be read.\n") +
                QDir::toNativeSeparators(*file);
        images[key] = QJsonObject{{"name", QFileInfo(*file).fileName()},
                                  {"data", QString::fromLatin1(image.readAll().toBase64())}};
        file->clear();
    }
    const QJsonObject obj{{"format", "ScoreVideoChan template"},
                          {"version", version},
                          {"kind", nameOf(kind)},
                          {"name", QFileInfo(path).completeBaseName()},
                          {"settings", encodeEdit(edit, QFileInfo(path).absoluteDir())},
                          {"images", images}};
    const auto bytes = QJsonDocument(obj).toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        throw say("テンプレートを保存できません。保存先を確認してください。\n",
                  "The template could not be saved. Check the folder.\n") +
            QDir::toNativeSeparators(path);
}

std::pair<Kind, Look> receive(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > largest)
        throw unreadable(path);
    const auto obj = QJsonDocument::fromJson(file.readAll()).object();
    if (obj["format"] != "ScoreVideoChan template")
        throw unreadable(path);
    if (obj["version"].toInt() > version)
        throw say("新しい版のScoreVideoChanで作られたテンプレートです。アプリを更新してください。\n",
                  "This template was made with a newer version of ScoreVideoChan. Please update it.\n") +
            QDir::toNativeSeparators(path);
    const auto found = std::ranges::find(kinds, obj["kind"].toString(), nameOf);
    if (found == kinds.end())
        throw unreadable(path);
    const auto kind = *found;
    QTemporaryDir dir;
    auto edit = only(kind, decodeEdit(obj["settings"].toObject(), dir.path()));
    const auto images = obj["images"].toObject();
    for (const auto &[key, place, gallery] : imagesOf(edit)) {
        const auto image = images[key].toObject();
        if (image.isEmpty()) {
            if (!place->isEmpty() && !(everywhere(*place) && QFileInfo::exists(*place)))
                throw unreadable(path);
            continue;
        }
        // Only the name of the file is taken, never a path.
        const QFileInfo name(QFileInfo(image["name"].toString().replace('\\', '/')).fileName());
        const auto suffix = name.suffix().toLower();
        if (!QStringList{"png", "jpg", "jpeg"}.contains(suffix) || !dir.isValid())
            throw unreadable(path);
        auto base = name.completeBaseName().replace(QRegularExpression("[<>:\"|?*\\x00-\\x1f]"), "_");
        const auto copy = dir.filePath((base.isEmpty() ? QString(key) : base.left(80)) + "." + suffix);
        QFile target(copy);
        if (!target.open(QIODevice::WriteOnly) ||
            target.write(QByteArray::fromBase64(image["data"].toString().toLatin1())) <= 0)
            throw unreadable(path);
        target.close();
        *place = Gallery::add(gallery, copy);
    }
    // It joins the own ones, and never replaces another one.
    const auto wanted = obj["name"].toString().simplified().left(80);
    const auto first = wanted.isEmpty() ? QFileInfo(path).completeBaseName() : wanted;
    const auto mine = own(kind);
    const auto all = mine + presets(kind);
    for (int n = 1;; ++n) {
        const auto name = n > 1 ? QString("%1 (%2)").arg(first).arg(n) : first;
        for (const auto &look : mine)
            if (look.name == name && only(kind, look.edit) == edit)
                return {kind, look}; // was read before
        if (contains(kind, name) ||
            std::ranges::any_of(all, [&](const Look &look) { return look.name == name; }))
            continue;
        save(kind, name, edit);
        return {kind, *find(kind, "own/" + name)};
    }
}
} // namespace Templates
