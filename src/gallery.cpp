#include "thumbnail.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QImageReader>
#include <QStandardPaths>

// Images to choose from in the program. Some transitions come with it and lie
// beside the exe. Added images are copied to a folder of the user, so they stay
// when the originals are moved. Projects store only their names.
namespace Gallery {
namespace {
struct Stock {
    const char *file, *japanese, *inEnglish;
};
constexpr Stock stock[]{
    {"brush.png", "筆", "Brush"},
    {"ink.png", "インク", "Ink"},
    {"watercolour.png", "水彩", "Watercolour"},
    {"clouds.png", "雲", "Clouds"},
    {"right.png", "左から", "From the left"},
    {"down.png", "上から", "From the top"},
    {"diagonal.png", "斜め", "Diagonal"},
    {"doors.png", "左右に開く", "Doors"},
    {"circle.png", "円", "Circle"},
    {"clock.png", "時計", "Clock"},
    {"swirl.png", "渦", "Swirl"},
    {"wave.png", "波", "Waves"},
    {"blinds.png", "ブラインド", "Blinds"},
    {"strips.png", "短冊", "Strips"},
    {"tiles.png", "タイル", "Tiles"},
    {"dots.png", "水玉", "Dots"},
};
const QString prefix = "app:"; // no relative path begins like this

QDir ours() { return QCoreApplication::applicationDirPath() + "/transitions"; }

QDir theirs(Kind kind) { return home() + (kind == Transitions ? "/transitions" : "/backgrounds"); }

bool within(const QString &file, const QDir &dir) {
    if (file.isEmpty())
        return false;
    // Qt takes any two folders that do not exist for the same one.
    const QFileInfo parent(QFileInfo(file).absolutePath()), wanted(dir.absolutePath());
    return parent.exists() || wanted.exists()
               ? parent == wanted
               : parent.filePath().compare(wanted.filePath(), Qt::CaseInsensitive) == 0;
}

// The file as it is, or a smaller version if it has more pixels than a video.
QByteArray contents(const QString &file, bool png) {
    QImageReader reader(file);
    reader.setAutoTransform(true);
    constexpr QSize most(1920, 1920);
    if (reader.size().boundedTo(most) != reader.size()) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        const auto image = reader.read().scaled(most, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (buffer.open(QIODevice::WriteOnly) && image.save(&buffer, png ? "PNG" : "JPEG", png ? -1 : 95))
            return bytes;
        return {};
    }
    QFile source(file);
    return source.open(QIODevice::ReadOnly) ? source.readAll() : QByteArray();
}
} // namespace

QString home() {
    return folder.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                            : folder;
}

QStringList files(Kind kind) {
    QStringList result;
    if (kind == Transitions)
        for (const auto &image : stock)
            if (const auto file = ours().filePath(image.file); QFileInfo::exists(file))
                result.append(file);
    const auto dir = theirs(kind);
    for (const auto &name : dir.entryList({"*.png", "*.jpg", "*.jpeg"}, QDir::Files, QDir::Name))
        result.append(dir.filePath(name));
    return result;
}

QString name(const QString &file) {
    if (within(file, ours()))
        for (const auto &image : stock)
            if (QFileInfo(file).fileName() == QLatin1String(image.file))
                return say(image.japanese, image.inEnglish);
    return QFileInfo(file).completeBaseName();
}

bool added(const QString &file) {
    return within(file, theirs(Transitions)) || within(file, theirs(Backgrounds));
}

QString add(Kind kind, const QString &file) {
    const auto dir = theirs(kind);
    if (within(file, dir) || (kind == Transitions && within(file, ours())))
        return file;
    if (kind == Transitions)
        readMask(file);
    else
        readBackground(file);
    const QFileInfo source(file);
    const auto suffix = source.suffix().toLower();
    const auto bytes = contents(file, suffix == "png");
    const auto failed = [&] {
        return say("画像を追加できません。空き容量を確認してください。\n",
                   "The image could not be added. Check the free space.\n") +
               file;
    };
    if (bytes.isEmpty() || !dir.mkpath("."))
        throw failed();
    for (int n = 1;; ++n) {
        const auto name =
            source.completeBaseName() + (n > 1 ? QString(" (%1).").arg(n) : QString(".")) + suffix;
        const auto target = dir.filePath(name);
        if (kind == Transitions && ours().exists(name)) // projects could not tell them apart
            continue;
        if (QFile present(target); present.exists()) {
            if (present.open(QIODevice::ReadOnly) && present.readAll() == bytes)
                return target; // was added before
            continue;
        }
        QSaveFile copy(target);
        if (!copy.open(QIODevice::WriteOnly) || copy.write(bytes) != bytes.size() || !copy.commit())
            throw failed();
        return target;
    }
}

void remove(const QString &file) {
    if (added(file) && QFileInfo::exists(file) && !QFile::remove(file))
        throw say("画像を削除できません。ほかのソフトで開いていないか確認してください。\n",
                  "The image could not be deleted. Another program may be using it.\n") +
            file;
}

QString toProject(const QString &file) {
    return within(file, ours()) || added(file) ? prefix + QFileInfo(file).fileName() : QString();
}

QString fromProject(Kind kind, const QString &text) {
    if (!text.startsWith(prefix))
        return {};
    const auto name = QFileInfo(text.mid(prefix.size())).fileName();
    if (kind == Transitions && ours().exists(name))
        return ours().filePath(name);
    return theirs(kind).filePath(name);
}
} // namespace Gallery
