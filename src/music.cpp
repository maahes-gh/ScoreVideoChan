// Rehearsal marks, dynamics, keys and tempi from the MusicXML file of a score.
#include "score.h"
#include <cmath>
#include <numeric>

namespace {
// A sign at a place in the score: measure and part of it.
struct Sign {
    double at;
    double value; // of a dynamic, or of a hairpin: 1 and -1 for its beginning, 0 for its end
    bool hairpin;
};

// Everything one instrument tells.
struct Part {
    QList<Sign> signs;
    QMap<int, int> keys; // by measure
    int measures = 0;
    bool transposes = false;
};

struct Reading {
    QList<Part> parts;
    QMap<int, QString> marks, times;
    QMap<double, double> tempi;
    QList<int> places; // of all measures in the first part, also of those inside a long rest
};

std::optional<double> levelOf(QStringView sign) {
    static const QHash<QString, double> levels{
        {"pppp", -1}, {"ppp", -1}, {"pp", -.8}, {"p", -.5},  {"mp", -.15}, {"mf", .1}, {"f", .45},
        {"ff", .75},  {"fff", 1},  {"ffff", 1}, {"fp", -.5}, {"sfp", -.5}, {"pf", .45}};
    const auto found = levels.find(sign.toString());
    return found == levels.end() ? std::optional<double>() : *found;
}

// Reads the measures of a file. Lengths are in divisions of a quarter note, and only the
// end of a measure tells how long it is.
class Reader {
  public:
    explicit Reader(QIODevice *file) : xml(file) {}
    Reading read();

  private:
    struct Waiting { // for the length of its measure
        double at, value;
        bool hairpin;
    };
    void measure();
    void note();
    void attributes();
    void direction();
    void sound();
    int number() { return xml.readElementText().trimmed().toInt(); }
    QXmlStreamReader xml;
    Reading result;
    Part *part = nullptr;
    QList<Waiting> waiting;
    QList<QPair<double, double>> tempi;
    double now = 0, longest = 0;
    int index = -1, hidden = 0; // measures drawn as part of a rest before them
};

void Reader::note() {
    double length = 0;
    bool chord = false;
    while (xml.readNextStartElement()) {
        if (xml.name() == u"duration")
            length = xml.readElementText().toDouble();
        else {
            chord |= xml.name() == u"chord";
            xml.skipCurrentElement();
        }
    }
    if (!chord)
        now += length;
}

void Reader::attributes() {
    while (xml.readNextStartElement()) {
        if (xml.name() == u"key") {
            while (xml.readNextStartElement())
                if (xml.name() == u"fifths")
                    part->keys.insert(index, qBound(-7, number(), 7));
                else
                    xml.skipCurrentElement();
        } else if (xml.name() == u"time") {
            QString beats, type;
            while (xml.readNextStartElement())
                if (xml.name() == u"beats")
                    beats = xml.readElementText();
                else if (xml.name() == u"beat-type")
                    type = xml.readElementText();
                else
                    xml.skipCurrentElement();
            if (!beats.isEmpty() && !type.isEmpty())
                result.times.insert(index, beats + "/" + type);
        } else if (xml.name() == u"measure-style") {
            while (xml.readNextStartElement())
                if (xml.name() == u"multiple-rest")
                    hidden = qMax(0, number() - 1);
                else
                    xml.skipCurrentElement();
        } else {
            part->transposes |= xml.name() == u"transpose";
            xml.skipCurrentElement();
        }
    }
}

void Reader::sound() {
    if (const double tempo = xml.attributes().value("tempo").toDouble(); tempo > 0)
        tempi.append({now, tempo});
    xml.skipCurrentElement();
}

void Reader::direction() {
    const auto before = waiting.size();
    double shift = 0;
    while (xml.readNextStartElement()) {
        if (xml.name() == u"sound") {
            sound();
        } else if (xml.name() == u"offset") {
            shift = xml.readElementText().toDouble();
        } else if (xml.name() != u"direction-type") {
            xml.skipCurrentElement();
        } else {
            while (xml.readNextStartElement()) {
                if (xml.name() == u"rehearsal") {
                    const auto text = xml.readElementText().simplified();
                    if (!text.isEmpty() && !result.marks.contains(index))
                        result.marks.insert(index, text);
                } else if (xml.name() == u"dynamics") {
                    while (xml.readNextStartElement()) {
                        if (const auto level = levelOf(xml.name()))
                            waiting.append({now, *level, false});
                        xml.skipCurrentElement();
                    }
                } else if (xml.name() == u"wedge") {
                    const auto type = xml.attributes().value("type");
                    if (type != u"continue")
                        waiting.append({now,
                                        type == u"crescendo" ? 1.
                                        : type == u"stop"    ? 0.
                                                             : -1.,
                                        true});
                    xml.skipCurrentElement();
                } else {
                    xml.skipCurrentElement();
                }
            }
        }
    }
    for (auto i = before; i < waiting.size(); ++i)
        waiting[i].at += shift;
}

void Reader::measure() {
    if (hidden > 0)
        --hidden;
    else
        ++index;
    if (result.parts.size() == 1)
        result.places.append(index);
    now = longest = 0;
    waiting.clear();
    tempi.clear();
    while (xml.readNextStartElement()) {
        if (xml.name() == u"note") {
            note();
        } else if (xml.name() == u"attributes") {
            attributes();
        } else if (xml.name() == u"direction") {
            direction();
        } else if (xml.name() == u"sound") {
            sound();
        } else if (xml.name() == u"backup" || xml.name() == u"forward") {
            const int way = xml.name() == u"backup" ? -1 : 1;
            while (xml.readNextStartElement())
                if (xml.name() == u"duration")
                    now += way * xml.readElementText().toDouble();
                else
                    xml.skipCurrentElement();
        } else {
            xml.skipCurrentElement();
        }
        longest = qMax(longest, now);
    }
    const auto place = [&](double at) {
        return index + (longest > 0 ? qBound(0., at / longest, 1.) : 0);
    };
    for (const auto &[at, value, hairpin] : waiting)
        part->signs.append({place(at), value, hairpin});
    for (const auto &[at, tempo] : tempi)
        result.tempi.insert(place(at), tempo);
}

Reading Reader::read() {
    if (!xml.readNextStartElement() || xml.name() != u"score-partwise")
        return {};
    while (xml.readNextStartElement()) {
        if (xml.name() != u"part") {
            xml.skipCurrentElement();
            continue;
        }
        result.parts.append(Part{});
        part = &result.parts.last();
        index = -1;
        hidden = 0;
        while (xml.readNextStartElement())
            if (xml.name() == u"measure")
                measure();
            else
                xml.skipCurrentElement();
        part->measures = index + 1;
    }
    return xml.hasError() ? Reading{} : result;
}

// The rehearsal marks of a score, by measure. Many are hidden and only there for the list of
// sections. MuseScore leaves those out of a MusicXML file.
QMap<int, QString> marksOf(const QByteArray &score, int measures) {
    QMap<int, QString> all;
    QXmlStreamReader xml(score);
    const auto enter = [&](QStringView name) {
        while (xml.readNextStartElement()) {
            if (xml.name() == name)
                return true;
            xml.skipCurrentElement();
        }
        return false;
    };
    // The scores of single parts can be inside this one, which skips them.
    if (!enter(u"museScore") || !enter(u"Score"))
        return all;
    while (enter(u"Staff")) {
        QMap<int, QString> here;
        int count = 0;
        while (enter(u"Measure")) {
            QString text;
            bool rest = false; // stands for the measures behind it, which are there as well
            while (!xml.atEnd() &&
                   !(xml.readNext() == QXmlStreamReader::EndElement && xml.name() == u"Measure")) {
                if (!xml.isStartElement())
                    continue;
                rest |= xml.name() == u"multiMeasureRest";
                if (xml.name() == u"RehearsalMark" && enter(u"text")) {
                    const auto words =
                        xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
                    if (text.isEmpty())
                        text = words;
                }
            }
            if (rest)
                continue;
            if (!text.isEmpty())
                here.insert(count, text);
            ++count;
        }
        if (count == measures && !xml.hasError())
            for (auto it = here.cbegin(); it != here.cend(); ++it)
                if (!all.contains(it.key()))
                    all.insert(it.key(), it.value());
    }
    return all;
}

// Turns the signs into a line through places in the score. A hairpin leads to the next
// sign, or one step further if there is none at its end.
QList<QPointF> lineOf(QList<Sign> signs) {
    std::ranges::stable_sort(signs, {}, &Sign::at);
    QList<QPointF> line;
    double now = 0;
    double way = 0; // of the hairpin that is open
    const auto go = [&](double at, double value) {
        line.append({at, now});
        line.append({at, value});
        now = value;
    };
    for (int i = 0; i < signs.size(); ++i) {
        const auto &sign = signs[i];
        if (!sign.hairpin) {
            if (way != 0) // it leads here
                line.append({sign.at, sign.value}), now = sign.value;
            else
                go(sign.at, sign.value);
            way = 0;
        } else if (sign.value != 0) {
            line.append({sign.at, now});
            way = sign.value;
        } else if (way != 0) {
            double target = qBound(-1., now + way * .35, 1.);
            for (int k = i + 1; k < signs.size() && signs[k].at < sign.at + .3; ++k)
                if (!signs[k].hairpin) {
                    if ((signs[k].value - now) * way > 0)
                        target = signs[k].value;
                    break;
                }
            line.append({sign.at, target});
            now = target;
            way = 0;
        }
    }
    return line;
}

double along(const QList<QPointF> &line, double at) {
    if (line.isEmpty())
        return 0;
    const auto next = std::ranges::upper_bound(line, at, {}, &QPointF::x);
    if (next == line.begin())
        return line.first().y();
    if (next == line.end())
        return line.last().y();
    const auto &from = *std::prev(next);
    const double wide = next->x() - from.x();
    return wide > 0 ? from.y() + (next->y() - from.y()) * (at - from.x()) / wide : next->y();
}

// The mean over a stretch of time, which turns a step into a gentle slope.
template <class F> double gently(F value, double from, double to) {
    constexpr int parts = 16;
    double sum = 0, total = 0;
    for (int i = 0; i < parts; ++i) {
        const double u = (i + .5) / parts, share = u * (1 - u);
        sum += share * value(from + (to - from) * u);
        total += share;
    }
    return sum / total;
}

// Names in the lines below the title, such as "Composed by A" or "編曲: B".
void readNames(Music &music, const QString &text) {
    struct Role {
        QString Music::*name;
        QRegularExpression form;
    };
    static const auto ignoring = QRegularExpression::CaseInsensitiveOption;
    static const QList<Role> roles{
        {&Music::composer, QRegularExpression("(?:^|[/、,]\\s*)作曲(?:者)?\\s*[:：]?\\s*([^/、,]+)")},
        {&Music::composer, QRegularExpression("\\bcomposed\\b.*?\\bby\\s+(.+)", ignoring)},
        {&Music::arranger, QRegularExpression("(?:^|[/、,]\\s*)編曲(?:者)?\\s*[:：]?\\s*([^/、,]+)")},
        {&Music::arranger, QRegularExpression("\\barranged\\b.*?\\bby\\s+(.+)", ignoring)},
        {&Music::lyricist, QRegularExpression("(?:^|[/、,]\\s*)作詞(?:者)?\\s*[:：]?\\s*([^/、,]+)")},
        {&Music::lyricist, QRegularExpression("\\b(?:lyrics|words)\\b.*?\\bby\\s+(.+)", ignoring)}};
    for (const auto &line : text.split('\n'))
        for (const auto &[name, form] : roles)
            if (const auto found = form.match(line.simplified());
                found.hasMatch() && (music.*name).isEmpty() && found.captured(1) != u"者")
                music.*name = found.captured(1).trimmed();
}

void readHeader(Music &music, QIODevice *file) {
    QXmlStreamReader xml(file);
    QString type;
    while (!xml.atEnd() &&
           !(xml.readNext() == QXmlStreamReader::StartElement && xml.name() == u"part-list")) {
        if (!xml.isStartElement())
            continue;
        if (xml.name() == u"credit") {
            type.clear();
        } else if (xml.name() == u"credit-type") {
            type = xml.readElementText();
        } else if (xml.name() == u"credit-words") {
            const auto words = xml.readElementText();
            if (type == "subtitle" && music.subtitle.isEmpty())
                music.subtitle = words.simplified();
            else if (type != "title" && type != "subtitle")
                readNames(music, words);
        } else if (xml.name() == u"creator") {
            const auto role = xml.attributes().value("type").toString();
            const auto name = xml.readElementText().simplified();
            auto &place = role == "arranger" ? music.arranger : music.lyricist;
            if ((role == "arranger" || role == "lyricist" || role == "poet") &&
                !QStringList{"作詞者", "編曲者", "Lyricist", "Arranger"}.contains(name))
                place = name;
        }
    }
}
} // namespace

void readMusic(Music &music, const QString &name, int measures, const QByteArray &score) {
    QFile file(name);
    if (!file.open(QIODevice::ReadOnly))
        return;
    readHeader(music, &file);
    file.seek(0);
    auto all = Reader(&file).read();
    if (all.parts.isEmpty() || all.parts.first().measures != measures)
        return;
    const auto marks = marksOf(score, int(all.places.size()));
    for (auto it = marks.cbegin(); it != marks.cend(); ++it)
        if (const int place = all.places[it.key()]; !all.marks.contains(place))
            all.marks.insert(place, it.value());
    // The instrument with the most signs speaks for all of them.
    const auto &loudest =
        *std::ranges::max_element(all.parts, {}, [](const Part &p) { return p.signs.size(); });
    const auto line = lineOf(loudest.signs);
    const auto concert = std::ranges::find(all.parts, false, &Part::transposes);
    const auto &keys = (concert == all.parts.end() ? all.parts.first() : *concert).keys;
    const auto valid = [&](const auto &map, int index) { // what was written last
        auto next = map.upperBound(index);
        return next == map.begin() ? map.end() : std::prev(next);
    };
    for (int i = 0; i < music.bars.size(); ++i) {
        const auto &bar = music.bars[i];
        const int length = i + 1 < music.bars.size() ? music.bars[i + 1].ms - bar.ms : 2000;
        if (const auto text = all.marks.value(bar.index); !text.isEmpty())
            music.marks.append({bar.ms, text});
        if (const auto key = valid(keys, bar.index);
            key != keys.end() && (music.keys.isEmpty() || music.keys.last().fifths != *key))
            music.keys.append({bar.ms, *key});
        if (const auto time = valid(all.times, bar.index);
            time != all.times.end() && !music.times.contains(*time))
            music.times.append(*time);
        for (auto it = all.tempi.lowerBound(bar.index); it != all.tempi.end() && it.key() < bar.index + 1;
             ++it)
            if (!music.tempi.contains(*it))
                music.tempi.append(*it);
        if (line.isEmpty())
            continue;
        const double end = bar.index + 1 - 1e-6;
        music.loudness.append({double(bar.ms), along(line, bar.index)});
        for (const auto &point : line)
            if (point.x() >= bar.index && point.x() < end)
                music.loudness.append({bar.ms + (point.x() - bar.index) * length, point.y()});
        music.loudness.append({double(bar.ms + length), along(line, end)});
    }
}

double Music::loudnessAt(double ms) const {
    if (loudness.isEmpty())
        return 0;
    return gently([&](double at) { return along(loudness, at); }, ms - 500, ms + 150);
}

double Music::turnAt(double ms) const {
    if (keys.size() < 2)
        return 0;
    const auto turn = [&](double at) {
        const auto next = std::ranges::upper_bound(keys, at, {}, &Key::ms);
        const int fifths = (next == keys.begin() ? keys.first() : *std::prev(next)).fifths;
        return double((fifths - keys.first().fifths + 18) % 12 - 6);
    };
    return gently(turn, ms - 900, ms + 150);
}

int Music::barAt(int ms) const {
    const auto next = std::ranges::upper_bound(bars, ms, {}, &Bar::ms);
    return qMax(0, int(next - bars.begin()) - 1);
}

int Music::find(int number, int from) const {
    // How far each measure of the score reaches
    QMap<int, int> numbers;
    for (const auto &bar : bars)
        if (bar.number)
            numbers[bar.index] = bar.number;
    for (int i = qMax(0, from); i < bars.size(); ++i) {
        if (!bars[i].number)
            continue;
        const auto next = numbers.upperBound(bars[i].index);
        if (bars[i].number == number ||
            (bars[i].number < number && next != numbers.end() && *next > number))
            return i;
    }
    return -1;
}

int Music::lowest() const {
    int least = 0;
    for (const auto &bar : bars)
        if (bar.number && (!least || bar.number < least))
            least = bar.number;
    return qMax(1, least);
}

int Music::highest() const {
    int most = 1;
    for (const auto &bar : bars)
        most = qMax(most, bar.number);
    return most;
}

QString keyName(int fifths, std::optional<bool> minor) {
    static const std::array japanese{"変ハ", "変ト", "変ニ", "変イ", "変ホ", "変ロ",
                                     "ヘ",   "ハ",   "ト",   "ニ",   "イ",   "ホ",
                                     "ロ",   "嬰ヘ", "嬰ハ", "嬰ト", "嬰ニ", "嬰イ"};
    static const std::array letters{"C♭", "G♭", "D♭", "A♭", "E♭", "B♭", "F",  "C",  "G",
                                    "D",  "A",  "E",  "B",  "F♯", "C♯", "G♯", "D♯", "A♯"};
    const auto at = size_t(qBound(-7, fifths, 7) + 7);
    // The minor key with the same signature is three fifths further.
    const auto major = say(japanese[at], letters[at]) + say("長調", " major");
    const auto other = say(japanese[at + 3], letters[at + 3]) + say("短調", " minor");
    return !minor ? major + " / " + other : *minor ? other : major;
}

std::optional<bool> soundsMinor(const QList<Note> &notes, int fifths, int from, int to) {
    // How well the twelve notes fit into a key, as listeners judged it (Krumhansl 1990).
    static constexpr std::array major{6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
                                      2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
    static constexpr std::array minor{6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
                                      2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
    std::array<double, 12> heard{};
    double total = 0;
    for (const auto &note : notes) {
        const double length = qMin(note.end, to) - qMax(note.ms, from);
        if (length <= 0)
            continue;
        heard[size_t(note.key % 12)] += length;
        total += length;
    }
    if (total < 2000)
        return {};
    const auto fits = [&](const std::array<double, 12> &profile, int root) {
        const double mean = std::accumulate(profile.begin(), profile.end(), 0.) / 12;
        double shared = 0, own = 0;
        for (int i = 0; i < 12; ++i) {
            const double part = profile[size_t(i)] - mean;
            shared += part * (heard[size_t((root + i) % 12)] - total / 12);
            own += part * part;
        }
        return shared / std::sqrt(own);
    };
    const int root = ((fifths * 7) % 12 + 12) % 12;
    return fits(minor, (root + 9) % 12) > fits(major, root);
}
