// Writing a video: the pictures are drawn ahead of FFmpeg, which compresses them and adds the
// sound.
#include "film.h"
#include "parts.h"
#include "upright.h"
#include <condition_variable>
#include <emmintrin.h>
#include <filesystem>
#include <thread>

QString placeVideo(const QString &made, const QString &dest) {
    std::error_code failed;
    std::filesystem::rename(QFileInfo(made).filesystemFilePath(), QFileInfo(dest).filesystemFilePath(),
                            failed);
    if (!failed)
        return dest;
    const QFileInfo target(dest);
    for (int n = 2; target.exists() && n < 100; ++n) {
        const auto other = target.absoluteDir().filePath(
            QString("%1 (%2).%3").arg(target.completeBaseName()).arg(n).arg(target.suffix()));
        if (!QFileInfo::exists(other) && QFile::rename(made, other))
            return other;
    }
    throw say("動画を保存できません。空き容量とファイル名を確認してください。",
              "The video could not be saved. Check the free space and the file name.");
}

// ---------------------------------------------------------------- Pictures

namespace {
// The numbers of BT.709 for a pixel of 8 bits, in parts of 32768. Light goes from 16 to 235 and
// colour from 16 to 240.
constexpr int one = 32768;
constexpr int share(double part, int range) {
    return int(part * range / 255 * one + (part < 0 ? -.5 : .5));
}
struct Weights {
    int red, green, blue;
};
constexpr Weights lightness{share(.2126, 219), share(.7152, 219), share(.0722, 219)};
constexpr Weights bluish{share(-.2126 / 1.8556, 224), share(-.7152 / 1.8556, 224), share(.5, 224)};
constexpr Weights reddish{share(.5, 224), share(-.7152 / 1.5748, 224), share(-.0722 / 1.5748, 224)};

// Blue and red of a pixel are one pair of 16 bits, green and nothing another.
__m128i pair(int first, int second) { return _mm_set1_epi32((second << 16) | (first & 0xffff)); }
__m128i load(const void *from) { return _mm_loadu_si128(static_cast<const __m128i *>(from)); }
void store(void *to, __m128i value) { _mm_storeu_si128(static_cast<__m128i *>(to), value); }

int lightOf(QRgb p) {
    return (qRed(p) * lightness.red + qGreen(p) * lightness.green + qBlue(p) * lightness.blue + 16 * one +
            one / 2) >>
           15;
}

void rowOfLight(const QRgb *from, uchar *to, int width) {
    const auto outer = pair(lightness.blue, lightness.red), inner = pair(lightness.green, 0);
    const auto mask = _mm_set1_epi32(0x00ff00ff), base = _mm_set1_epi32(16 * one + one / 2);
    const auto four = [&](const QRgb *at) {
        const auto pixels = load(at);
        const auto sum =
            _mm_add_epi32(_mm_madd_epi16(_mm_and_si128(pixels, mask), outer),
                          _mm_madd_epi16(_mm_and_si128(_mm_srli_epi16(pixels, 8), mask), inner));
        return _mm_srai_epi32(_mm_add_epi32(sum, base), 15);
    };
    int x = 0;
    for (; x + 16 <= width; x += 16)
        store(to + x, _mm_packus_epi16(_mm_packs_epi32(four(from + x), four(from + x + 4)),
                                       _mm_packs_epi32(four(from + x + 8), four(from + x + 12))));
    for (; x < width; ++x)
        to[x] = uchar(lightOf(from[x]));
}

// The colour of two rows for every second column. It lies on that column, so the ones beside it
// count half as much.
void rowOfColour(const QRgb *upper, const QRgb *lower, uchar *to, int width, std::vector<quint32> &room) {
    // The sums of both rows, with a pixel more at both ends
    room.resize(size_t(width + 2) * 2);
    quint32 *const outer = room.data() + 1, *const inner = outer + width + 2;
    const auto mask = _mm_set1_epi32(0x00ff00ff);
    int x = 0;
    for (; x + 4 <= width; x += 4) {
        const auto a = load(upper + x), b = load(lower + x);
        store(outer + x, _mm_add_epi16(_mm_and_si128(a, mask), _mm_and_si128(b, mask)));
        store(inner + x, _mm_add_epi16(_mm_and_si128(_mm_srli_epi16(a, 8), mask),
                                       _mm_and_si128(_mm_srli_epi16(b, 8), mask)));
    }
    for (; x < width; ++x) {
        outer[x] = (upper[x] & 0xff00ff) + (lower[x] & 0xff00ff);
        inner[x] = (upper[x] >> 8 & 0xff) + (lower[x] >> 8 & 0xff);
    }
    for (auto line : {outer, inner}) {
        line[-1] = line[0];
        line[width] = line[width - 1];
    }
    // Eight shares: two rows, and one, two and one of the columns
    constexpr int base = (128 * one + one / 2) * 8;
    const auto spread = [](const quint32 *line, int column) {
        const auto wide = [&](int at) {
            const auto middle = load(line + at);
            return _mm_add_epi16(_mm_add_epi16(load(line + at - 1), load(line + at + 1)),
                                 _mm_add_epi16(middle, middle));
        };
        return _mm_castps_si128(_mm_shuffle_ps(
            _mm_castsi128_ps(wide(column)), _mm_castsi128_ps(wide(column + 4)), _MM_SHUFFLE(2, 0, 2, 0)));
    };
    const auto bases = _mm_set1_epi32(base);
    for (x = 0; x + 8 <= width; x += 8) { // four colours, and reads one pixel behind them
        const auto ends = spread(outer, x), middle = spread(inner, x);
        const auto of = [&](const Weights &part) {
            const auto sum = _mm_add_epi32(_mm_madd_epi16(ends, pair(part.blue, part.red)),
                                           _mm_madd_epi16(middle, pair(part.green, 0)));
            return _mm_srai_epi32(_mm_add_epi32(sum, bases), 18);
        };
        const auto both = _mm_or_si128(of(bluish), _mm_slli_epi32(of(reddish), 16));
        _mm_storel_epi64(reinterpret_cast<__m128i *>(to + x), _mm_packus_epi16(both, both));
    }
    for (; x < width; x += 2) {
        const auto sum = [x](const quint32 *line, int bits) {
            const auto at = [&](int column) { return int(line[column] >> bits & 0xffff); };
            return at(x - 1) + 2 * at(x) + at(x + 1);
        };
        const int blue = sum(outer, 0), red = sum(outer, 16), green = sum(inner, 0);
        const auto of = [&](const Weights &part) {
            return uchar((blue * part.blue + green * part.green + red * part.red + base) >> 18);
        };
        to[x] = of(bluish);
        to[x + 1] = of(reddish);
    }
}
} // namespace

QByteArray planar(const QImage &image) {
    Q_ASSERT(image.depth() == 32 && !(image.width() & 1) && !(image.height() & 1));
    const int width = image.width(), height = image.height();
    QByteArray result(qsizetype(width) * height * 3 / 2, Qt::Uninitialized);
    const auto light = reinterpret_cast<uchar *>(result.data()),
               colour = light + qsizetype(width) * height;
    inParts(0, height / 2, [&](int first, int last) {
        std::vector<quint32> room;
        for (int i = first; i < last; ++i) {
            const auto upper = reinterpret_cast<const QRgb *>(image.constScanLine(2 * i)),
                       lower = reinterpret_cast<const QRgb *>(image.constScanLine(2 * i + 1));
            rowOfLight(upper, light + qsizetype(2 * i) * width, width);
            rowOfLight(lower, light + qsizetype(2 * i + 1) * width, width);
            rowOfColour(upper, lower, colour + qsizetype(i) * width, width, room);
        }
    });
    return result;
}

// ---------------------------------------------------------------- FFmpeg

// The qualities look alike. That of the first two cards was measured against the processor.
QStringList Encoders::arguments(Kind kind) {
    switch (kind) {
    case Nvidia:
        return {"-c:v", "h264_nvenc", "-preset", "p4",   "-tune", "hq",  "-rc",
                "vbr",  "-cq",        "27",      "-b:v", "0",     "-bf", "2"};
    case Intel:
        return {"-c:v", "h264_qsv", "-preset", "medium", "-global_quality", "20"};
    case Amd:
        return {"-c:v",  "h264_amf", "-quality", "quality", "-rc",   "cqp",
                "-qp_i", "19",       "-qp_p",    "21",      "-qp_b", "23"};
    case Windows:
        return {"-c:v", "h264_mf", "-hw_encoding", "1", "-rate_control", "quality", "-quality", "80"};
    default:
        return {"-c:v", "libx264", "-preset", "veryfast", "-crf", "18"};
    }
}

// Players take video of this size for BT.709, but only what is written down is sure.
static QStringList colourArguments() {
    return {"-colorspace", "bt709", "-color_primaries", "bt709",
            "-color_trc",  "bt709", "-color_range",     "tv"};
}

Encoders::Kind Encoders::best(const QString &ffmpeg, QSize size, Progress &prog) {
    for (const auto kind : cards) {
        prog.check();
        const auto source =
            QString("color=c=gray:s=%1x%2:r=30:d=0.2,format=nv12").arg(size.width()).arg(size.height());
        try {
            runTool(ffmpeg,
                    QStringList{"-v", "error", "-f", "lavfi", "-i", source} + arguments(kind) +
                        QStringList{"-f", "null", "-"},
                    prog, 20000);
            return kind;
        } catch (const QString &) { // there is no such card, or it cannot do this
        }
    }
    prog.check();
    return Processor;
}

// Cuts replaced audio to the chosen part and delays it until the score starts. Then
// leaves only what the video shows, with soft ends where the music goes on.
static QString soundFilter(const Plan &plan) {
    const auto &edit = plan.edit;
    const auto seconds = [](int ms) { return QString::number(ms / 1000., 'f', 3); };
    QString filter;
    int delay = plan.intro;
    if (!edit.audioPath.isEmpty()) {
        const int from = qMax(0, edit.audioStart), length = qMax(1, edit.audioEnd - from);
        const int fade = qMin(200, length);
        delay += qMax(0, -edit.audioStart);
        filter = QString("atrim=start=%1:end=%2,asetpts=PTS-STARTPTS,afade=t=out:st=%3:d=%4,")
                     .arg(seconds(from), seconds(from + length), seconds(length - fade), seconds(fade));
    }
    filter += QString("adelay=%1:all=1,apad").arg(delay);
    if (plan.from > 0)
        filter += QString(",atrim=start=%1,asetpts=PTS-STARTPTS").arg(seconds(plan.from));
    if (plan.from > plan.intro)
        filter += ",afade=t=in:d=0.03";
    // The music goes on behind the part, so it fades out before the end or before the card.
    const int sounds = edit.audioPath.isEmpty() ? plan.scoreDuration : edit.audioEnd - edit.audioStart;
    const int heard = qMin(plan.to, plan.musicEnd()) - plan.from, fade = qMin(600, heard / 3);
    if (plan.from + heard < plan.intro + sounds)
        filter += QString(",afade=t=out:st=%1:d=%2").arg(seconds(heard - fade), seconds(fade));
    return filter;
}

// The pictures come through the standard input, the sound from a file.
static QStringList argumentsFor(const Plan &plan, QSize size, Encoders::Kind encoder,
                                const QString &sound, int frames, const QString &target) {
    const int fps = plan.edit.fps;
    QStringList args{"-v", "error", "-y"};
    args << "-f" << "rawvideo" << "-pixel_format" << "nv12";
    args << "-video_size" << QString("%1x%2").arg(size.width()).arg(size.height());
    args << "-framerate" << QString::number(fps) << colourArguments() << "-i" << "pipe:0";
    args << "-i" << sound << "-map" << "0:v:0" << "-map" << "1:a:0" << "-af" << soundFilter(plan);
    args << Encoders::arguments(encoder) << colourArguments();
    args << "-c:a" << "aac" << "-b:a" << "192k" << "-movflags" << "+faststart";
    args << "-t" << QString::number(double(frames) / fps, 'f', 6) << target;
    return args;
}

namespace {
// Draws the frames of a video ahead of the encoder. Every frame follows from its time alone,
// so several threads with a renderer each can take turns.
class Frames {
  public:
    Frames(const Film &f, int c) : film(f), count(c), lanes(size_t(helpers(2))) {
        for (size_t i = 0; i < lanes.size(); ++i)
            lanes[i].thread = std::thread([this, i] { draw(int(i)); });
    }
    ~Frames() {
        {
            const std::lock_guard lock(mutex);
            stopped = true;
        }
        changed.notify_all();
        for (auto &lane : lanes)
            lane.thread.join();
    }
    Q_DISABLE_COPY_MOVE(Frames)
    // The next one in the order of the video
    QByteArray take(const Progress &prog) {
        auto &lane = lanes[size_t(taken++) % lanes.size()];
        std::unique_lock lock(mutex);
        while (!changed.wait_for(lock, std::chrono::milliseconds(100),
                                 [&] { return !lane.ready.isEmpty() || !lane.error.isEmpty(); }))
            prog.check();
        if (lane.ready.isEmpty())
            throw lane.error;
        const auto frame = lane.ready.takeFirst();
        lock.unlock();
        changed.notify_all();
        return frame;
    }

  private:
    static constexpr int ahead = 2; // frames that may wait in a lane, each has 3 or 12 MB
    struct Lane {
        std::thread thread;
        QList<QByteArray> ready;
        QString error;
    };
    void draw(int first) {
        auto &lane = lanes[size_t(first)];
        QString error;
        try {
            const auto &plan = film.plan;
            Renderer renderer(film.assets);
            Upright upright(film.assets, plan.edit.fine);
            qint64 last = 0;
            QByteArray frame;
            for (int i = first; i < count; i += int(lanes.size())) {
                const int ms = plan.from + int(qint64(i) * 1000 / plan.edit.fps);
                const auto image = film.shorts ? upright.frame(plan, *film.shorts, ms) //
                                               : renderer.frame(plan, ms, film.size().width());
                if (frame.isEmpty() ||
                    image.cacheKey() != last) // most of them in a still video are equal
                    frame = planar(image);
                last = image.cacheKey();
                std::unique_lock lock(mutex);
                changed.wait(lock, [&] { return stopped || lane.ready.size() < ahead; });
                if (stopped)
                    return;
                lane.ready.append(frame);
                lock.unlock();
                changed.notify_all();
            }
            return;
        } catch (const QString &message) {
            error = message;
        } catch (const std::exception &) {
            error = say("動画の画像を描くためのメモリーが足りません。",
                        "There is not enough memory to draw the pictures of the video.");
        }
        const std::lock_guard lock(mutex);
        lane.error = error;
        changed.notify_all();
    }
    const Film &film;
    const int count;
    int taken = 0;
    bool stopped = false;
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<Lane> lanes; // the last one, because the threads use everything above
};

struct NoEncoder { // FFmpeg gave up, which a graphics card can do at any time
    QString error;
};
} // namespace

static void write(const Film &film, Encoders::Kind encoder, const QString &sound, const QString &target,
                  Progress &prog) {
    const auto &plan = film.plan;
    const int count = film.frames();
    QProcess proc;
    startTool(proc, film.ffmpeg, argumentsFor(plan, film.size(), encoder, sound, count, target));
    if (!proc.waitForStarted())
        throw say("FFmpegを起動できません。「設定」で指定した場所を確認してください。",
                  "FFmpeg could not be started. Check its location in Settings.");
    const auto stopped = [&] {
        return NoEncoder{say("FFmpegが途中で応答しなくなりました。\n", "FFmpeg stopped responding.\n") +
                         QString::fromUtf8(proc.readAllStandardError().right(700))};
    };
    Frames frames(film, count);
    for (int i = 0; i < count; ++i) {
        prog.check();
        const auto frame = frames.take(prog);
        QElapsedTimer wait;
        wait.start();
        while (proc.bytesToWrite() > frame.size()) {
            prog.check();
            if (proc.state() == QProcess::NotRunning || wait.elapsed() > 30000)
                throw stopped();
            proc.waitForBytesWritten(100);
        }
        if (proc.write(frame) != frame.size())
            throw stopped();
        prog.percent = i * 100 / count;
    }
    proc.closeWriteChannel();
    try {
        finishTool(proc, prog, 180000);
    } catch (const QString &error) {
        prog.check();
        throw NoEncoder{error};
    }
}

QSize Film::size() const { return (shorts ? Shorts::size : hd) * plan.edit.fine; }

int Film::frames() const { return int((qint64(plan.to - plan.from) * plan.edit.fps + 999) / 1000); }

QString exportVideo(const Film &film, Progress &prog) {
    const auto &edit = film.plan.edit;
    const QString sound =
        edit.audioPath.isEmpty() ? film.assets.audio : film.assets.sounds.value(edit.audioPath);
    if (!QFileInfo(sound).isFile())
        throw say("差し替えた音声を読み込めません。音声を選び直してください。",
                  "The replacement audio could not be read. Please choose it again.");
    prog.stage = Progress::Encoding;
    QFileInfo target(film.dest);
    if (target.suffix().toLower() != "mp4" || target.isDir())
        throw say("名前の最後が.mp4のファイルを指定してください。",
                  "Choose a file name that ends in .mp4.");
    if (target.exists() && target == QFileInfo(edit.audioPath))
        throw say("差し替えに使っている音声のファイルには上書きできません。別の名前を指定してください。",
                  "This file is the replacement audio and cannot be overwritten. Choose another name.");
    QTemporaryDir dir(target.absoluteDir().filePath(".scorevideo-XXXXXX"));
    if (!dir.isValid())
        throw say("保存先のフォルダーに書き込めません。", "The folder cannot be written to.");
    const auto made = dir.filePath("video.mp4");
    auto encoder = film.card ? Encoders::best(film.ffmpeg, film.size(), prog) : Encoders::Processor;
    for (;;) {
        prog.encoder = encoder;
        try {
            write(film, encoder, sound, made, prog);
            break;
        } catch (const NoEncoder &failed) {
            prog.check();
            if (encoder == Encoders::Processor)
                throw failed.error;
            encoder = Encoders::Processor; // begins again
        }
    }
    prog.check();
    if (QFileInfo(made).size() < 100)
        throw say("動画を保存できません。空き容量とファイル名を確認してください。",
                  "The video could not be saved. Check the free space and the file name.");
    const auto placed = placeVideo(made, film.dest);
    prog.percent = 100;
    return placed;
}
