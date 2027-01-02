#include "concerns.h"
#include "info.h"
#include <QImageReader>
#include <cmath>

// ---------------------------------------------------------------- The sound

namespace {
// 16-bit samples of a WAV file, without reading all of it
class Samples {
  public:
    explicit Samples(const QString &name) : file(name) {
        if (!file.open(QIODevice::ReadOnly) || file.read(4) != "RIFF" || !file.seek(8) ||
            file.read(4) != "WAVE")
            return;
        int channels = 0, bits = 0;
        while (!file.atEnd()) {
            const auto chunk = file.read(4);
            const auto length = file.read(4);
            if (length.size() < 4)
                return;
            const qint64 size = qFromLittleEndian<quint32>(length.constData()), at = file.pos();
            if (chunk == "fmt " && size >= 16) {
                const auto format = file.read(16);
                if (format.size() < 16)
                    return;
                channels = qFromLittleEndian<quint16>(format.constData() + 2);
                rate = int(qFromLittleEndian<quint32>(format.constData() + 4));
                bits = qFromLittleEndian<quint16>(format.constData() + 14);
            } else if (chunk == "data") {
                if (bits != 16 || channels < 1 || channels > 8 || rate < 8000 || rate > 384000)
                    return;
                each = channels;
                count = qMin(size, file.size() - at) / (2 * channels);
                data = file.map(at, count * 2 * channels);
                return;
            }
            if (!file.seek(at + size + (size & 1)))
                return;
        }
    }
    bool valid() const { return data && count > 0; }
    int lasts() const { return int(count * 1000 / rate); }
    // The mean square of the span before this time
    double power(int ms) const {
        const auto end = qint64(ms) * rate / 1000, first = end - qint64(span) * rate / 1000;
        double sum = 0;
        for (auto i = qMax<qint64>(0, first); i < qMin(end, count); ++i)
            for (int k = 0; k < each; ++k) {
                const double sample = qFromLittleEndian<qint16>(data + (i * each + k) * 2);
                sum += sample * sample;
            }
        return sum / double(qMax<qint64>(1, (end - first) * each));
    }
    static constexpr int span = 60; // ms

  private:
    QFile file;
    const uchar *data = nullptr;
    qint64 count = 0;
    int rate = 0, each = 1;
};
} // namespace

std::optional<double> levelBefore(const QString &wav, int ms) {
    const Samples samples(wav);
    if (!samples.valid())
        return {};
    // A few hundred places tell how loud it gets.
    double most = 1;
    const int step = qMax(Samples::span, samples.lasts() / 400);
    for (int at = step; at <= samples.lasts(); at += step)
        most = qMax(most, samples.power(at));
    return qMax(-100., 10 * std::log10(qMax(1e-9, samples.power(ms)) / most));
}

static QString secondsOf(int ms) { return QString::number(ms / 1000., 'f', 1); }

static void listen(QList<Concern> &found, const Assets &data, const Plan &plan) {
    const auto &edit = plan.edit;
    const int end = qMin(plan.to, plan.musicEnd()), from = plan.from - plan.intro, to = end - plan.intro;
    if (to <= 0)
        return;
    // Notes that go on over an edge of the part. Less than this is the touch of a player or the
    // rest of a sound.
    constexpr int little = 80, much = 250;
    const auto across = [&](int edge) {
        return std::ranges::any_of(data.notes, [edge](const Note &note) {
            return note.ms < edge - little && note.end > edge + much;
        });
    };
    if (from > 0 && across(from))
        found.append({Concern::Cut, plan.from,
                      say("範囲の始まりで、前から伸びている音が途中から聞こえます。",
                          "A note that began earlier is heard from its middle where the part begins.")});
    if (end < plan.musicEnd()) {
        if (across(to))
            found.append({Concern::Cut, qMax(plan.from, end - 1500),
                          say("範囲の終わりで、伸びている音が途中で消えます。",
                              "A note is still held where the part ends, and fades out.")});
        return; // the rest of the sound is not heard
    }
    int last = 0; // note that is heard
    for (const auto &note : data.notes)
        last = qMax(last, note.end);
    const bool own = !edit.audioPath.isEmpty();
    const int lasts = own ? edit.audioEnd - edit.audioStart : data.duration;
    if (own && edit.audioStart < -500 && from < -edit.audioStart)
        found.append({Concern::Silence, qMax(plan.from, plan.intro),
                      say("音声が、楽譜より%1秒遅れて始まります。それまでは無音です。",
                          "The audio begins %1 seconds after the score. Until then it is silent.")
                          .arg(secondsOf(-edit.audioStart))});
    if (own && last > lasts + 500) {
        found.append({Concern::Silence, qMax(plan.from, plan.intro + lasts - 1000),
                      say("音声が楽譜より先に終わります。最後の%1秒は無音です。",
                          "The audio ends before the score. The last %1 seconds are silent.")
                          .arg(secondsOf(last - lasts))});
        return;
    }
    // Within 30 dB of the loud passages it is plain to hear that the sound stops.
    const auto level =
        levelBefore(own ? data.sounds.value(edit.audioPath) : data.audio, own ? edit.audioEnd : lasts);
    if (level && *level > -30)
        found.append({Concern::Cut, qMax(plan.from, end - 1500),
                      say("最後の音が消える前に、音声が終わります。",
                          "The audio ends before the last sound has faded.")});
}

// ---------------------------------------------------------------- The picture

// How many screens have it, and where the first one is
struct Count {
    int screens = 0, ms = 0;
    void add(int at) {
        if (!screens++)
            ms = at;
    }
};

static void look(QList<Concern> &found, const Assets &data, const Plan &plan) {
    Count covered, outside;
    for (int i = 0; i < plan.scenes.size(); ++i) {
        const int start = qMax(plan.from, plan.sceneStart(i)), end = qMin(plan.to, plan.sceneEnd(i));
        const auto part = plan.part(plan.scenes[i].act);
        if (start >= end || !plan.scenes[i].count || part.edit.flow.on)
            continue;
        const int ms = start + (end - start) / 2;
        QList<QRectF> systems;
        for (const auto &[run, at, factor] : placed(data, part, i, ms))
            systems.append({at, data.systems[data.runs[run].system].bounds.size() * factor});
        // The edge of a system is no ink yet.
        constexpr double slack = 6;
        const QRectF room(0, 0, 1920, part.edit.stage());
        if (std::ranges::any_of(systems, [&](const QRectF &system) {
                return !room.contains(system.adjusted(slack, slack, -slack, -slack));
            }))
            outside.add(ms);
        const auto &info = part.edit.info;
        if (!info.on())
            continue;
        // What is written in the corner, in a small picture
        constexpr double small = 4;
        QImage corner(480, 270, QImage::Format_ARGB32_Premultiplied);
        corner.fill(Qt::transparent);
        QPainter painter(&corner);
        painter.scale(1 / small, 1 / small);
        paint(painter, info, tell(data, part, ms), Tone{}, Qt::black, 0, part.edit.stage(), 1);
        painter.end();
        const auto inked = [&](const QRectF &system) {
            const auto area = QRectF(system.topLeft() / small, system.size() / small)
                                  .adjusted(1, 1, -1, -1)
                                  .toAlignedRect() &
                              corner.rect();
            for (int y = area.top(); y <= area.bottom(); ++y) {
                const auto line = reinterpret_cast<const QRgb *>(corner.constScanLine(y));
                for (int x = area.left(); x <= area.right(); ++x)
                    if (qAlpha(line[x]) > 90)
                        return true;
            }
            return false;
        };
        if (std::ranges::any_of(systems, inked))
            covered.add(ms);
    }
    if (covered.screens)
        found.append({Concern::Covered, covered.ms,
                      say("曲名や進捗の表示が楽譜に重なっています(%1画面)。",
                          "The title or the progress in the corner covers the score (%1 screens).")
                          .arg(covered.screens)});
    if (outside.screens)
        found.append({Concern::Outside, outside.ms,
                      say("楽譜が画面からはみ出すか、鍵盤に隠れています(%1画面)。",
                          "The score leaves the picture or is hidden by the keys (%1 screens).")
                          .arg(outside.screens)});
}

static void inspectPictures(QList<Concern> &found, const Plan &plan) {
    const int width = 1920 * plan.edit.fine;
    QStringList seen;
    for (int act = 0; act < plan.acts(); ++act) {
        const auto &drop = plan.edit.look(act).backdrop;
        const int start = plan.actStart(act);
        if (start >= plan.to || plan.actEnd(act) <= plan.from)
            continue;
        const auto inspect = [&](const QString &file, int blur, int zoom, const QString &words) {
            if (file.isEmpty() || blur > 20 || seen.contains(file))
                return;
            seen.append(file);
            const auto size = QImageReader(file).size();
            if (size.isValid() && qMin(size.width(), size.height() * 16 / 9) * 200 / zoom < width)
                found.append({Concern::Coarse, qMax(plan.from, start),
                              words.arg(size.width()).arg(size.height())});
        };
        inspect(drop.picture, drop.blur, 100,
                say("背景の画像(%1×%2)が動画より小さいため、ぼやけて見えます。",
                    "The background image (%1×%2) is smaller than the video and looks blurred."));
        // Small ones are meant to be small, unless they fill everything.
        if (drop.over.fit == Overlay::Fill && drop.over.opacity)
            inspect(drop.over.picture, drop.over.blur, drop.over.zoom,
                    say("重ねる画像(%1×%2)が動画より小さいため、ぼやけて見えます。",
                        "The image on top (%1×%2) is smaller than the video and looks blurred."));
    }
}

QList<Concern> concernsOf(const Assets &data, const Plan &plan) {
    QList<Concern> found;
    listen(found, data, plan);
    look(found, data, plan);
    inspectPictures(found, plan);
    return found;
}

QList<Concern> concernsOf(const Assets &data, const Plan &plan, const Shorts &shorts,
                          const Thumbnail::Spots &spots) {
    QList<Concern> found;
    listen(found, data, plan);
    const auto &video = spots[Thumbnail::Figure].area;
    bool covers = false, leaves = false;
    for (const auto part : {Thumbnail::Title, Thumbnail::Subtitle}) {
        const auto &area = spots[part].area;
        if (area.isEmpty())
            continue;
        const auto both = area & video;
        covers |= !shorts.tall() && both.width() > 8 && both.height() > 8;
        leaves |= !QRectF(QPointF(), Shorts::size).adjusted(-4, -4, 4, 4).contains(area);
    }
    const int ms = qMin(plan.to - 1, qMax(plan.from, plan.intro));
    if (covers)
        found.append({Concern::Covered, ms,
                      say("題名か説明が、動画に重なっています。", "A text covers the video.")});
    if (leaves)
        found.append({Concern::Outside, ms,
                      say("題名か説明が、画面からはみ出しています。", "A text leaves the picture.")});
    return found;
}
