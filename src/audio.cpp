#include "tempo.h"
#include <cmath>

// Matches an audio file against the audio rendered from the score by comparing
// how the loudness rises and falls. Timbre, overall volume and leading silence
// may differ. If the tempo does too, the harmonies and the attacks are followed from one
// measure to the next, see tempo.h.
namespace {
constexpr double floorDb = 60;

struct Curve {
    std::vector<float> level, rise;
};

std::vector<float> loudness(const QVector<qint16> &pcm, int hop, int window) {
    std::vector<double> sum(size_t(pcm.size()) + 1);
    for (qsizetype i = 0; i < pcm.size(); ++i)
        sum[size_t(i) + 1] = sum[size_t(i)] + double(pcm[i]) * pcm[i];
    std::vector<float> db;
    for (qsizetype i = 0; i < pcm.size(); i += hop) {
        const auto end = qMin(pcm.size(), i + window);
        const double power = (sum[size_t(end)] - sum[size_t(i)]) / double(end - i);
        db.push_back(float(10 * std::log10(power + 1e-3)));
    }
    if (db.empty())
        return db;
    // Relative to a loud passage rather than to a single peak.
    auto sorted = db;
    auto loud = sorted.begin() + qsizetype(double(sorted.size() - 1) * .98);
    std::nth_element(sorted.begin(), loud, sorted.end());
    const float top = qMax(*loud, 0.f);
    for (auto &v : db)
        v = float(qBound(0., (v - top + floorDb) / floorDb, 1.5));
    return db;
}

void normalise(std::vector<float> &v) {
    double mean = 0, power = 0;
    for (float x : v)
        mean += x;
    mean /= double(qMax<size_t>(1, v.size()));
    for (auto &x : v) {
        x -= float(mean);
        power += double(x) * x;
    }
    const float scale = power > 1e-9 ? float(1 / std::sqrt(power)) : 0.f;
    for (auto &x : v)
        x *= scale;
}

Curve curve(const QVector<qint16> &pcm, int rate, int hopMs) {
    const int hop = rate * hopMs / 1000, window = qMax(hop, rate / 50);
    Curve c;
    c.level = loudness(pcm, hop, window);
    const size_t gap = size_t(qMax(1, 20 / hopMs));
    c.rise.assign(c.level.size(), 0.f);
    for (size_t i = gap; i < c.level.size(); ++i)
        // Limited to 12 dB, or the first note after silence would outweigh all others.
        c.rise[i] = qBound(0.f, c.level[i] - c.level[i - gap], float(12 / floorDb));
    normalise(c.level);
    normalise(c.rise);
    return c;
}

double dot(const std::vector<float> &a, const std::vector<float> &b, qint64 lag, qint64 from, qint64 to) {
    from = std::max<qint64>(from, -lag);
    to = std::min<qint64>(to, qint64(b.size()) - lag);
    float lanes[8]{};
    qint64 i = from;
    for (; i + 8 <= to; i += 8)
        for (int k = 0; k < 8; ++k)
            lanes[k] += a[size_t(i + k)] * b[size_t(i + k + lag)];
    double sum = 0;
    for (float v : lanes)
        sum += v;
    for (; i < to; ++i)
        sum += double(a[size_t(i)]) * b[size_t(i + lag)];
    return sum;
}

struct Best {
    qint64 lag = 0;
    double score = -2;
};

Best search(const Curve &a, const Curve &b, qint64 low, qint64 high, const Progress &prog) {
    Best best;
    for (qint64 lag = low; lag <= high; ++lag) {
        if (!(lag & 255))
            prog.check();
        const double score = (dot(a.level, b.level, lag, 0, qint64(a.level.size())) +
                              dot(a.rise, b.rise, lag, 0, qint64(a.rise.size()))) /
                             2;
        if (score > best.score)
            best = {lag, score};
    }
    return best;
}

// How well the attacks line up where both sounds overlap, -1 to 1. Unlike the
// score above, silence before and after the music does not count.
double agreement(const std::vector<float> &a, const std::vector<float> &b, qint64 lag) {
    const auto from = std::max<qint64>(0, -lag);
    const auto to = std::min(qint64(a.size()), qint64(b.size()) - lag);
    if (to - from < 10)
        return 0;
    double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0;
    for (qint64 i = from; i < to; ++i) {
        const double x = a[size_t(i)], y = b[size_t(i + lag)];
        sa += x;
        sb += y;
        saa += x * x;
        sbb += y * y;
        sab += x * y;
    }
    const double n = double(to - from);
    const double spread = (saa - sa * sa / n) * (sbb - sb * sb / n);
    return spread > 0 ? (sab - sa * sb / n) / std::sqrt(spread) : 0;
}

// The best shift for one part of the piece, looking only near the overall one.
Best local(const Curve &a, const Curve &b, qint64 from, qint64 to, qint64 center, qint64 reach) {
    double power = 0;
    for (qint64 i = from; i < to; ++i)
        power += double(a.rise[size_t(i)]) * a.rise[size_t(i)];
    Best best;
    for (qint64 lag = center - reach; lag <= center + reach; ++lag) {
        double other = 0;
        for (qint64 i = std::max(from, -lag); i < std::min(to, qint64(b.rise.size()) - lag); ++i)
            other += double(b.rise[size_t(i + lag)]) * b.rise[size_t(i + lag)];
        if (power <= 0 || other <= 0)
            continue;
        const double score = dot(a.rise, b.rise, lag, from, to) / std::sqrt(power * other);
        if (score > best.score)
            best = {lag, score};
    }
    return best;
}
} // namespace

Match matchLoudness(const QVector<qint16> &reference, const QVector<qint16> &other, int rate,
                    const Progress &prog, const QList<int> &times) {
    auto length = [&](const QVector<qint16> &pcm) { return int(qint64(pcm.size()) * 1000 / rate); };
    Match m;
    m.length = length(other);
    const int total = length(reference);
    if (total < 200 || m.length < 200)
        throw say("音声が短すぎて、楽譜の音と比べられません。",
                  "The audio is too short to compare with the score.");

    constexpr int fine = 10;
    const auto quiet = [&](const QVector<qint16> &pcm) {
        return loudness(pcm, rate * fine / 1000, rate * fine / 1000);
    };
    const auto refLevel = quiet(reference), level = quiet(other);
    const auto audible = [](float v) { return v > 10 / floorDb; }; // within 50 dB of loud passages
    const auto refFirst = std::find_if(refLevel.begin(), refLevel.end(), audible);
    const auto first = std::find_if(level.begin(), level.end(), audible);
    if (refFirst == refLevel.end() || first == level.end())
        throw say("音が入っていないため、楽譜の音と比べられません。",
                  "The audio is silent, so it cannot be compared with the score.");

    // Coarse over every position, then twice more around the best one.
    const auto a50 = curve(reference, rate, 50), b50 = curve(other, rate, 50);
    const auto na = qint64(a50.level.size()), nb = qint64(b50.level.size());
    const auto overlap = std::min(na, nb) / 3;
    auto best = search(a50, b50, overlap - na, nb - overlap, prog);
    const auto a10 = curve(reference, rate, fine), b10 = curve(other, rate, fine);
    best = search(a10, b10, best.lag * 5 - 12, best.lag * 5 + 12, prog);
    m.score = agreement(a10.rise, b10.rise, best.lag);
    // Measured with four pieces: other pieces stay below 0.06, the same piece is
    // above 0.7, or 0.2 when the timing wanders.
    m.matched = m.score >= .12;
    if (m.matched) {
        const auto count = qint64(a10.rise.size());
        const auto head = local(a10, b10, 0, count * 2 / 5, best.lag, 150);
        const auto tail = local(a10, b10, count * 3 / 5, count, best.lag, 150);
        if (head.score > .3 && tail.score > .3)
            m.drift = int((tail.lag - head.lag) * fine * 5 / 3);
        const auto a2 = curve(reference, rate, 2), b2 = curve(other, rate, 2);
        m.start = int(search(a2, b2, best.lag * 5 - 10, best.lag * 5 + 10, prog).lag * 2);
    } else {
        m.start = int((first - level.begin()) - (refFirst - refLevel.begin())) * fine;
    }
    // Attacks that line up everywhere have the tempo of the score.
    if (constexpr int wanders = 60; times.size() > 1 && (m.score < .5 || qAbs(m.drift) > wanders)) {
        auto found = trace(reference, other, rate, times, prog);
        auto &points = found.timing.points;
        if (found.score > Trail::enough && points.size() > 1) {
            m.start = qRound(found.timing.at(0));
            int most = 0, before = 0;
            bool apart = false; // one place that is away from the others can be a mistake
            for (auto &[score, sound] : points) {
                sound -= m.start;
                const int away = sound - score;
                apart |= qMin(qAbs(away), qAbs(before)) > wanders && (away > 0) == (before > 0);
                before = away;
                if (qAbs(away) > qAbs(most))
                    most = away;
            }
            m.matched = true;
            m.score = qMax(m.score, found.score);
            m.drift = apart ? most : 0;
            if (apart)
                m.timing = found.timing;
        }
    }

    // Let the last note ring until it fades out, but do not run into whatever
    // follows a long silence.
    const auto refLast = std::find_if(refLevel.rbegin(), refLevel.rend(), audible);
    const int lastMs = int(refLevel.rend() - refLast) * fine;
    const int limit = qMin(m.length, qMax(0, m.start) + int(m.timing.at(total)) + 15000);
    m.end = qMin(m.length, limit);
    int silent = 0;
    for (int ms = qMax(0, m.start + int(m.timing.at(lastMs))); ms < limit; ms += fine) {
        const auto i = size_t(ms / fine);
        silent = i < level.size() && audible(level[i]) ? 0 : silent + fine;
        if (silent >= 500) {
            m.end = ms;
            break;
        }
    }
    return m;
}

QString decodeAudio(Assets &a, const QString &file, const QString &ffmpeg, Progress &prog) {
    prog.stage = Progress::Decoding;
    if (!QFileInfo(ffmpeg).isFile())
        throw say("音声の差し替えにはFFmpegが必要です。「設定」でffmpeg.exeを指定してください。",
                  "Replacing the audio needs FFmpeg. Choose ffmpeg.exe in Settings.");
    if (!QFileInfo(file).isFile())
        throw say("音声ファイルが見つかりません。\n", "The audio file was not found.\n") + file;
    const auto wav =
        a.temp->filePath("sound-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".wav");
    try {
        runTool(ffmpeg,
                {"-v", "error", "-n", "-protocol_whitelist", "file,pipe", "-i", file, "-map", "0:a:0",
                 "-t", "10800", "-ac", "2", "-ar", "48000", "-c:a", "pcm_s16le", wav},
                prog, 600000);
    } catch (const QString &error) {
        prog.check();
        throw QString(
            say("音声を読み込めませんでした。WAV、FLAC、MP3などの音声ファイルを選んでください。\n",
                "The audio could not be read. Choose an audio file such as WAV, FLAC or MP3.\n")) +
            error;
    }
    return wav;
}

Match matchAudio(const Assets &a, const QString &wav, const QString &ffmpeg, Progress &prog) {
    constexpr int rate = 8000;
    QTemporaryDir dir;
    if (!dir.isValid())
        throw say("作業用のフォルダーを作れません。ディスクの空き容量を確認してください。",
                  "A temporary folder could not be created. Check the free disk space.");
    auto samples = [&](const QString &file, const QString &name) {
        const auto raw = dir.filePath(name);
        runTool(ffmpeg,
                {"-v", "error", "-n", "-i", file, "-ac", "1", "-ar", QString::number(rate), "-f", "s16le",
                 raw},
                prog, 600000);
        QFile f(raw);
        if (!f.open(QIODevice::ReadOnly))
            throw say("音声を解析できません。", "The audio could not be analysed.");
        QVector<qint16> pcm(f.size() / 2);
        f.read(reinterpret_cast<char *>(pcm.data()), pcm.size() * 2);
        return pcm;
    };
    prog.stage = Progress::Matching;
    prog.percent = 50;
    const auto reference = samples(a.audio, "reference");
    const auto other = samples(wav, "other");
    prog.percent = 70;
    QList<int> times;
    for (const auto &bar : (a.original ? *a.original : a).music.bars)
        times.append(bar.ms);
    return matchLoudness(reference, other, rate, prog, times);
}
