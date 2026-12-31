#include "thumbnail.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QMutex>
#include <QStandardPaths>

// Images to choose from in the program. Some transitions come with it and lie
// beside the exe. Added images are copied to a folder of the user, so they stay
// when the originals are moved. Projects store only their names.
namespace Gallery {
namespace {
enum Shelf { Soft, Straight, Shapes, Parts };
struct Stock {
    const char *file, *japanese, *inEnglish;
    Shelf shelf;
};
constexpr Stock stock[]{
    {"brush.png", "筆", "Brush", Soft},
    {"ink.png", "インク", "Ink", Soft},
    {"watercolour.png", "水彩", "Watercolour", Soft},
    {"clouds.png", "雲", "Clouds", Soft},
    {"mist.png", "霧", "Mist", Soft},
    {"rain.png", "雨", "Rain", Soft},
    {"snow.png", "粉雪", "Powder snow", Soft},
    {"bokeh.png", "光の玉", "Bokeh", Soft},
    {"right.png", "左から", "From the left", Straight},
    {"down.png", "上から", "From the top", Straight},
    {"diagonal.png", "斜め", "Diagonal", Straight},
    {"chevron.png", "矢じり", "Arrow", Straight},
    {"corners.png", "両角から", "From two corners", Straight},
    {"slash.png", "斜めに開く", "Slanted doors", Straight},
    {"doors.png", "左右に開く", "Doors", Straight},
    {"frame.png", "四辺から", "From the edges", Straight},
    {"corner.png", "めくる", "Page corner", Straight},
    {"circle.png", "円", "Circle", Shapes},
    {"diamond.png", "ひし形", "Diamond", Shapes},
    {"petals.png", "花びら", "Petals", Shapes},
    {"fan.png", "扇", "Fan", Shapes},
    {"clock.png", "時計", "Clock", Shapes},
    {"swirl.png", "渦", "Swirl", Shapes},
    {"ripples.png", "波紋", "Ripples", Shapes},
    {"wave.png", "波", "Waves", Shapes},
    {"staff.png", "五線", "Staff", Parts},
    {"keys.png", "鍵盤", "Piano keys", Parts},
    {"bands.png", "段違い", "Staggered bands", Parts},
    {"blinds.png", "ブラインド", "Blinds", Parts},
    {"slats.png", "斜めのブラインド", "Slanted blinds", Parts},
    {"strips.png", "短冊", "Strips", Parts},
    {"tiles.png", "タイル", "Tiles", Parts},
    {"checker.png", "市松", "Checkerboard", Parts},
    {"hexagons.png", "六角形", "Hexagons", Parts},
    {"triangles.png", "三角形", "Triangles", Parts},
    {"dots.png", "水玉", "Dots", Parts},
};
const QString prefix = "app:"; // no relative path begins like this

QDir ours() { return QCoreApplication::applicationDirPath() + "/transitions"; }

QDir theirs(Kind kind) {
    return home() + (kind == Transitions   ? "/transitions"
                     : kind == Backgrounds ? "/backgrounds"
                     : kind == Icons       ? "/icons"
                                           : "/characters");
}

// Where the folders really are, or the same paths if there are no such folders. The answers
// are kept, because the disk is slow and the windows ask after every change.
QMutex mutex;
QHash<QString, QString> places;

QString placeOf(const QString &path) {
    const QMutexLocker lock(&mutex);
    if (const auto known = places.constFind(path); known != places.cend())
        return *known;
    const auto place = QFileInfo(path).canonicalFilePath();
    return places[path] = place.isEmpty() ? path : place;
}

void forgetPlaces() {
    const QMutexLocker lock(&mutex);
    places.clear();
}

bool within(const QString &file, const QDir &dir) {
    if (file.isEmpty())
        return false;
    const auto same = [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) == 0;
    };
    const auto parent = QFileInfo(file).absolutePath(), wanted = dir.absolutePath();
    return same(parent, wanted) || same(placeOf(parent), placeOf(wanted));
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

QString group(const QString &file) {
    if (within(file, ours()))
        for (const auto &image : stock)
            if (QFileInfo(file).fileName() == QLatin1String(image.file))
                return image.shelf == Soft       ? say("質感", "Textures")
                       : image.shelf == Straight ? say("向き", "Directions")
                       : image.shelf == Shapes   ? say("形", "Shapes")
                                                 : say("分割", "Parts");
    return say("自分で追加した画像", "Your images");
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
    else if (kind == Figures)
        readFigure(file);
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
    forgetPlaces(); // the folder may be new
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
    return within(file, ours()) || added(file) || within(file, theirs(Icons))
               ? prefix + QFileInfo(file).fileName()
               : QString();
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
