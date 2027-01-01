// The notes that the piano plays, and all that is known without a score, from a MIDI file.
#include "score.h"
#include <cmath>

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
    int key, loud, track, channel;
    qint64 rings = 0; // until when with the pedal
};
constexpr int drums = 9; // this channel has no pitches

// What one file says, with times in ticks
struct Content {
    int division = 0;
    QList<Tone> tones;
    QMap<qint64, int> tempos{{0, 500000}};    // microseconds of a quarter note
    QMap<qint64, std::pair<int, int>> meters; // such as 6 and 8
    QMap<qint64, int> keys;
    QMap<qint64, QString> marks;
    QMap<int, int> programs; // by track and channel, the first of each
    QString title, first;    // the name of the whole, and that of the first track
    qint64 end = 0;
};

// Older programs write the letters of their own language.
QString lettersOf(QByteArrayView bytes) {
    QStringDecoder decode(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString text = decode(bytes);
    return (decode.hasError() ? QString::fromLocal8Bit(bytes) : text).simplified();
}

// Many programs put the instrument where the title belongs.
bool namesPart(const QString &name) {
    static const QRegularExpression part(
        "^(?:(?:acoustic|electric|grand|upright|digital|concert|stereo|solo|main|midi|right|left|hand|rh|"
        "lh|"
        "piano|pianoforte|klavier|keyboard|keys|organ|strings?|guitar|bass|violin|flute|drums?|vocals?|"
        "melody|harmony|chords?|inst(?:rument)?|track|conductor|tempo|untitled|new|staff|part|channel|"
        "右手|左手|ピアノ|メロディー?|伴奏|トラック|無題|[0-9#:._()-]+)\\s*)+$",
        QRegularExpression::CaseInsensitiveOption);
    return part.match(name).hasMatch();
}

void readTrack(Bytes bytes, int track, Content &file) {
    auto &tones = file.tones;
    QHash<int, QList<qsizetype>> sounding;
    std::array<QList<qsizetype>, 16> held; // let go while the pedal is down
    std::array<bool, 16> pedal{};
    qint64 tick = 0;
    int status = 0;
    const auto lift = [&](size_t channel) {
        for (const auto i : std::exchange(held[channel], {}))
            tones[i].rings = tick;
    };
    while (!bytes.atEnd()) {
        tick += bytes.length();
        if (bytes.peek() & 128)
            status = bytes.number(1);
        if (status == 0xff) {
            const int type = bytes.number(1);
            const auto inside = bytes.take(bytes.length());
            Bytes content(inside);
            if (type == 0x51)
                file.tempos[tick] = qMax(1, content.number(3));
            else if (type == 0x58 && inside.size() >= 2)
                file.meters[tick] = {qMax(1, content.number(1)), 1 << qMin(6, content.number(1))};
            else if (type == 0x59 && inside.size() >= 1)
                file.keys[tick] = qBound(-7, int(qint8(inside.front())), 7);
            else if (type == 0x06 && !inside.isEmpty())
                file.marks[tick] = lettersOf(inside);
            else if (type == 0x03 && track == 0 && file.first.isEmpty())
                file.first = lettersOf(inside);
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
            if (kind == 0xc && !file.programs.contains(track << 4 | channel))
                file.programs[track << 4 | channel] = first & 127;
            if (kind == 0xb && first == 64) {
                pedal[size_t(channel)] = second >= 64;
                if (second < 64)
                    lift(size_t(channel));
            }
            if (kind != 9 && kind != 8)
                continue;
            auto &same = sounding[channel << 8 | first];
            if (kind == 9 && second) {
                same.append(tones.size());
                tones.append({tick, -1, first, second, track, channel});
            } else if (!same.isEmpty()) {
                const auto i = same.takeFirst();
                tones[i].to = tones[i].rings = tick;
                if (pedal[size_t(channel)])
                    held[size_t(channel)].append(i);
            }
            if (tones.size() > 300000)
                throw badMidi();
        } else {
            throw badMidi();
        }
    }
    for (size_t channel = 0; channel < held.size(); ++channel)
        lift(channel);
    for (auto &tone : tones) // was never let go
        if (tone.to < 0)
            tone.to = tone.rings = tick;
    file.end = qMax(file.end, tick);
}

Content readContent(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 32000000)
        throw badMidi() + path;
    const auto content = file.readAll();
    Content result;
    try {
        Bytes bytes(content);
        if (bytes.take(4) != "MThd")
            throw badMidi();
        Bytes header(bytes.take(bytes.number(4)));
        const int kind = header.number(2);
        header.number(2); // tracks
        result.division = header.number(2);
        if (kind > 1 || !result.division)
            throw badMidi();
        for (int track = 0; !bytes.atEnd();) {
            const bool music = bytes.take(4) == "MTrk";
            const Bytes part(bytes.take(bytes.number(4)));
            if (music)
                readTrack(part, track++, result);
        }
        if (kind == 1 && !namesPart(result.first)) // the only track of the other kind often does
            result.title = result.first;
    } catch (const QString &error) {
        throw error + path;
    }
    return result;
}

// The milliseconds of a tick. Some files count parts of film frames instead.
class Clock {
  public:
    explicit Clock(const Content &file) {
        const int division = file.division;
        const bool film = division & 0x8000;
        const double frame = film ? 1000. / (256 - (division >> 8)) / qMax(1, division & 255) : 0;
        for (auto it = file.tempos.cbegin(); it != file.tempos.cend(); ++it) {
            const double before =
                parts.isEmpty()
                    ? 0
                    : parts.last().ms + double(it.key() - parts.last().tick) * parts.last().each;
            parts.append({it.key(), before, film ? frame : it.value() / 1000. / division});
        }
    }
    double at(qint64 tick) const {
        const auto next = std::ranges::upper_bound(parts, tick, {}, &Part::tick);
        const auto &part = *std::prev(next);
        return qMin(86400000., part.ms + double(tick - part.tick) * part.each);
    }
    int operator()(qint64 tick) const { return int(at(tick)); }

  private:
    struct Part {
        qint64 tick;
        double ms, each;
    };
    QList<Part> parts;
};

QList<Note> notesOf(const Content &file, const Clock &when) {
    // Every staff of a score has a track of its own. The first one is the right hand.
    QMap<int, int> hands;
    for (const auto &tone : file.tones)
        if (tone.channel != drums)
            hands.insert(tone.track, 0);
    for (int count = 0; auto &hand : hands)
        hand = count++;
    QList<Note> notes;
    for (const auto &tone : file.tones)
        if (tone.channel != drums && tone.key >= Note::lowest && tone.key <= Note::highest) {
            const int start = when(tone.from);
            notes.append(
                {start, qMax(start + 30, when(tone.to)), tone.key, tone.loud, hands[tone.track]});
        }
    std::ranges::stable_sort(notes, {}, &Note::ms);
    return notes;
}

// The beginnings of the measures with their keys, tempi and marks
void countBars(Midi &result, const Content &file, const Clock &when) {
    auto &music = result.music;
    const int quarter = file.division & 0x8000 ? 0 : file.division;
    for (qint64 tick = 0; quarter && result.beats.size() < 20000;) {
        const auto next = file.meters.upperBound(tick);
        const auto [beats, part] =
            next == file.meters.cbegin() ? std::pair(4, 4) : std::prev(next).value();
        const int index = int(result.beats.size());
        result.beats.append(when(tick));
        music.bars.append({result.beats.last(), index, index + 1});
        const auto text = QString("%1/%2").arg(beats).arg(part);
        if (music.times.isEmpty() || music.times.last() != text)
            music.times.append(text);
        const qint64 end = tick + qMax<qint64>(1, qint64(quarter) * 4 * beats / part);
        tick = next != file.meters.cend() && next.key() > tick ? qMin(end, next.key()) : end;
        if (when(tick) >= result.end)
            break;
    }
    if (result.beats.isEmpty()) {
        result.beats.append(0);
        music.bars.append({0, 0, 1});
    }
    for (auto it = file.keys.cbegin(); it != file.keys.cend(); ++it)
        if (music.keys.isEmpty() || music.keys.last().fifths != it.value())
            music.keys.append({when(it.key()), it.value()});
    for (auto it = file.marks.cbegin(); it != file.marks.cend(); ++it)
        if (const int ms = when(it.key()); ms < result.end && !it.value().isEmpty())
            music.marks.append({ms, it.value()});
    for (auto it = file.tempos.cbegin(); quarter && it != file.tempos.cend(); ++it)
        music.tempi.append(60000000. / it.value());
}

// Notation programs move notes to the nearest place on a grid, which would take every breath
// out of a recording. Here a sixteenth note lasts only 15 ms, and the notes lie on them.
constexpr int grid = 120, exactQuarter = 480, exactTempo = 60060; // ticks, ticks, microseconds

QByteArray exactly(const Content &file, const Clock &when) {
    constexpr double each = exactTempo / 1000. / exactQuarter; // ms of a tick
    const auto place = [&](qint64 tick) { return qRound64(when.at(tick) / each / grid) * grid; };
    const auto length = [](qint64 value) {
        QByteArray bytes(1, char(value & 127));
        while (value >>= 7)
            bytes.prepend(char((value & 127) | 128));
        return bytes;
    };
    const auto number = [](qint64 value, int bytes) {
        QByteArray result;
        while (bytes--)
            result.append(char(value >> (8 * bytes)));
        return result;
    };
    struct Event {
        qint64 tick;
        bool begins;
        QByteArray bytes;
    };
    const auto track = [&](QList<Event> events) {
        std::ranges::stable_sort(events, [](const Event &a, const Event &b) {
            return std::pair(a.tick, a.begins) < std::pair(b.tick, b.begins);
        });
        QByteArray content;
        for (qint64 last = 0; const auto &event : events)
            content += length(event.tick - std::exchange(last, event.tick)) + event.bytes;
        content += QByteArray("\0\xff\x2f\0", 4);
        return "MTrk" + number(content.size(), 4) + content;
    };
    QMap<int, QList<Tone>> parts;
    for (const auto &tone : file.tones)
        parts[tone.track << 4 | tone.channel].append(tone);
    auto result = "MThd" + number(6, 4) + number(1, 2) + number(parts.size() + 1, 2) +
                  number(exactQuarter, 2) +
                  track({{0, false, QByteArray("\xff\x51\3", 3) + number(exactTempo, 3)},
                         {0, false, QByteArray("\xff\x58\4\4\2\x18\x8", 7)}});
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
        const char channel = char(it.key() & 15);
        QList<Event> events;
        if (const int program = file.programs.value(it.key(), 0); channel != drums)
            events.append({0, false, {1, char(0xc0 | channel)}}),
                events.last().bytes.append(char(program));
        QHash<int, qsizetype> last; // the end of the last note of each key, in events
        auto tones = it.value();
        std::ranges::stable_sort(tones, {}, &Tone::from);
        for (const auto &tone : std::as_const(tones)) {
            const auto from = place(tone.from), to = qMax(from + grid, place(tone.rings));
            if (const auto before = last.constFind(tone.key); before != last.cend()) {
                if (events[*before - 1].tick == from) { // the same note twice
                    events[*before].tick = qMax(events[*before].tick, to);
                    continue;
                }
                events[*before].tick = qMin(events[*before].tick, from);
            }
            const auto event = [&](int kind, int loud) {
                return QByteArray(1, char(kind | channel)) + char(tone.key) + char(loud);
            };
            events.append({from, true, event(0x90, tone.loud)});
            last[tone.key] = events.size();
            events.append({to, false, event(0x80, 0)});
        }
        result += track(events);
    }
    return result;
}
} // namespace

QList<Note> readMidi(const QString &path) {
    const auto file = readContent(path);
    return notesOf(file, Clock(file));
}

Midi readMidiFile(const QString &path) {
    const auto file = readContent(path);
    const Clock when(file);
    Midi result;
    result.notes = notesOf(file, when);
    for (const auto &tone : file.tones)
        result.end = qMax(result.end, when(tone.rings));
    result.credits.title = file.title;
    countBars(result, file, when);
    result.exact = exactly(file, when);
    return result;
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
