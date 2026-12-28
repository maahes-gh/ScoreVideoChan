// The notes that the piano plays, from a MIDI file.
#include "score.h"

namespace {
QString badMidi() {
    return say("MIDIファイルを読み込めません。壊れているか、対応していない形式です。\n",
               "The MIDI file could not be read. It is damaged or of an unknown kind.\n");
}

// The bytes of a file or of one track. Reading past the end is an error.
class Bytes {
  public:
    explicit Bytes(QByteArrayView view) : left(view) {}
    bool atEnd() const { return left.isEmpty(); }
    QByteArrayView take(qsizetype count) {
        if (count < 0 || count > left.size())
            throw badMidi();
        const auto result = left.first(count);
        left = left.sliced(count);
        return result;
    }
    int peek() const { return left.isEmpty() ? -1 : uchar(left.front()); }
    int number(int bytes) {
        quint32 result = 0;
        for (char byte : take(bytes))
            result = result << 8 | uchar(byte);
        return int(qMin(result, quint32(INT_MAX)));
    }
    int length() { // seven bits in every byte
        int result = 0;
        for (int i = 0; i < 4; ++i) {
            const int byte = number(1);
            result = result << 7 | (byte & 127);
            if (byte < 128)
                return result;
        }
        throw badMidi();
    }

  private:
    QByteArrayView left;
};

struct Tone {
    qint64 from, to; // in ticks
    int key, loud, track;
};
using Tempos = QMap<qint64, int>; // microseconds of a quarter note from a tick on

void readTrack(Bytes bytes, int track, QList<Tone> &tones, Tempos &tempos) {
    constexpr int drums = 9; // this channel has no pitches
    QHash<int, QList<qsizetype>> sounding;
    qint64 tick = 0;
    int status = 0;
    while (!bytes.atEnd()) {
        tick += bytes.length();
        if (bytes.peek() & 128)
            status = bytes.number(1);
        if (status == 0xff) {
            const int type = bytes.number(1);
            Bytes content(bytes.take(bytes.length()));
            if (type == 0x51)
                tempos[tick] = qMax(1, content.number(3));
            if (type == 0x2f)
                break;
            status = 0; // does not go on
        } else if (status == 0xf0 || status == 0xf7) {
            bytes.take(bytes.length());
            status = 0;
        } else if (status >= 0x80 && status < 0xf0) {
            const int kind = status >> 4, channel = status & 15;
            const int first = bytes.number(1);
            const int second = kind == 0xc || kind == 0xd ? 0 : bytes.number(1);
            if ((kind != 9 && kind != 8) || channel == drums)
                continue;
            auto &same = sounding[channel << 8 | first];
            if (kind == 9 && second) {
                same.append(tones.size());
                tones.append({tick, -1, first, second, track});
            } else if (!same.isEmpty()) {
                tones[same.takeFirst()].to = tick;
            }
            if (tones.size() > 300000)
                throw badMidi();
        } else {
            throw badMidi();
        }
    }
    for (auto &tone : tones) // was never let go
        if (tone.to < 0)
            tone.to = tick;
}
} // namespace

QList<Note> readMidi(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 32000000)
        throw badMidi() + path;
    const auto content = file.readAll();
    QList<Tone> tones;
    Tempos tempos{{0, 500000}};
    int division = 0;
    try {
        Bytes bytes(content);
        if (bytes.take(4) != "MThd")
            throw badMidi();
        Bytes header(bytes.take(bytes.number(4)));
        const int kind = header.number(2);
        header.number(2); // tracks
        division = header.number(2);
        if (kind > 1 || !division)
            throw badMidi();
        for (int track = 0; !bytes.atEnd();) {
            const bool music = bytes.take(4) == "MTrk";
            const Bytes part(bytes.take(bytes.number(4)));
            if (music)
                readTrack(part, track++, tones, tempos);
        }
    } catch (const QString &error) {
        throw error + path;
    }
    // The milliseconds of a tick. Some files count parts of film frames instead.
    const bool film = division & 0x8000;
    const double frame = film ? 1000. / (256 - (division >> 8)) / qMax(1, division & 255) : 0;
    struct Part {
        qint64 tick;
        double ms, each;
    };
    QList<Part> parts;
    for (auto it = tempos.cbegin(); it != tempos.cend(); ++it) {
        const double before =
            parts.isEmpty() ? 0
                            : parts.last().ms + double(it.key() - parts.last().tick) * parts.last().each;
        parts.append({it.key(), before, film ? frame : it.value() / 1000. / division});
    }
    const auto when = [&](qint64 tick) {
        const auto next = std::ranges::upper_bound(parts, tick, {}, &Part::tick);
        const auto &part = *std::prev(next);
        return int(qMin(86400000., part.ms + double(tick - part.tick) * part.each));
    };
    // Every staff of a score has a track of its own. The first one is the right hand.
    QMap<int, int> hands;
    for (const auto &tone : tones)
        hands.insert(tone.track, 0);
    for (int count = 0; auto &hand : hands)
        hand = count++;
    QList<Note> notes;
    for (const auto &tone : tones)
        if (tone.key >= Note::lowest && tone.key <= Note::highest) {
            const int start = when(tone.from);
            notes.append(
                {start, qMax(start + 30, when(tone.to)), tone.key, tone.loud, hands[tone.track]});
        }
    std::ranges::stable_sort(notes, {}, &Note::ms);
    return notes;
}

// Every pair of equal keys votes for the distance between them.
int matchNotes(const QList<Note> &score, const QList<Note> &other) {
    if (score.isEmpty() || other.isEmpty())
        return 0;
    constexpr int step = 20, most = 400;
    std::array<QList<int>, 128> places;
    for (const auto &note : other.first(qMin(other.size(), qsizetype(most))))
        places[size_t(note.key)].append(note.ms);
    QHash<int, int> votes;
    for (const auto &note : score.first(qMin(score.size(), qsizetype(most))))
        for (int ms : places[size_t(note.key)])
            ++votes[qRound((note.ms - ms) / double(step))];
    int best = 0, count = 0;
    for (auto it = votes.cbegin(); it != votes.cend(); ++it) {
        const int near = votes.value(it.key() - 1) + 2 * it.value() + votes.value(it.key() + 1);
        if (near > count || (near == count && qAbs(it.key()) < qAbs(best))) {
            count = near;
            best = it.key();
        }
    }
    // Another arrangement or tempo: let both begin together.
    if (count < qMin(most, int(qMin(score.size(), other.size()))) / 2)
        return score.first().ms - other.first().ms;
    double sum = 0;
    int used = 0;
    for (const auto &note : score.first(qMin(score.size(), qsizetype(most))))
        for (int ms : places[size_t(note.key)])
            if (qAbs(note.ms - ms - best * step) <= step) {
                sum += note.ms - ms;
                ++used;
            }
    return used ? qRound(sum / used) : best * step;
}
