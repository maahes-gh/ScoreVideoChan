#include "caption.h"
#include "ending.h"
#include "finale.h"
#include "info.h"
#include "line.h"
#include "overlay.h"
#include "parts.h"
#include "passage.h"
#include "upright.h"
#include "visual.h"
#include <private/qzipreader_p.h>
#include <private/qzipwriter_p.h>
#include <future>

static QByteArray digest(QString file) {
    QFile f(file);
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!f.open(QIODevice::ReadOnly) || !h.addData(&f))
        throw say("楽譜を読み込めません。", "The score could not be read.");
    return h.result().toHex();
}

// What this program and its own Qt agree on must not reach others that are made with Qt.
void startTool(QProcess &proc, const QString &exe, const QStringList &args) {
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto name : {"QT_QPA_PLATFORM", "QT_PLUGIN_PATH", "QT_MEDIA_BACKEND"})
        env.remove(name);
    proc.setProcessEnvironment(env);
    proc.start(exe, args);
}

void finishTool(QProcess &proc, Progress &prog, int timeout) {
    QElapsedTimer timer;
    timer.start();
    while (proc.state() != QProcess::NotRunning) {
        prog.check();
        if (timer.elapsed() > timeout)
            throw say("外部のソフトが時間内に応答しませんでした。",
                      "An external program did not answer in time.");
        proc.waitForFinished(100);
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode())
        throw say("%1が終了コード%2で停止しました。\n%3", "%1 stopped with exit code %2.\n%3")
            .arg(QFileInfo(proc.program()).fileName())
            .arg(proc.exitCode())
            .arg(QString::fromUtf8(proc.readAllStandardError().right(700)));
}

void runTool(const QString &exe, const QStringList &args, Progress &prog, int timeout) {
    prog.check();
    QProcess proc;
    startTool(proc, exe, args);
    if (!proc.waitForStarted())
        throw say("%1を起動できません。「設定」で指定した場所を確認してください。",
                  "%1 could not be started. Check its location in Settings.")
            .arg(QFileInfo(exe).fileName());
    finishTool(proc, prog, timeout);
}

static void readWav(Assets &a) {
    QFile f(a.audio);
    if (!f.open(QIODevice::ReadOnly) || f.read(4) != "RIFF" || !f.seek(8) || f.read(4) != "WAVE")
        throw say("楽譜から作った音声を読み込めません。",
                  "The audio made from the score could not be read.");
    int align = 0, rate = 0;
    while (!f.atEnd()) {
        auto name = f.read(4);
        quint32 size = 0;
        QDataStream in(&f);
        in.setByteOrder(QDataStream::LittleEndian);
        in >> size;
        auto end = f.pos() + size;
        if (end > f.size())
            break;
        if (name == "fmt " && size >= 16) {
            quint16 tag, ch, block;
            quint32 hz, bps;
            in >> tag >> ch >> hz >> bps >> block;
            if (hz < 8000 || hz > 384000 || !block || !ch)
                break;
            rate = int(hz);
            align = block;
        }
        if (name == "data" && align) {
            const qint64 samples = size / align;
            a.duration = int((samples * 1000 + rate - 1) / rate);
            if (a.duration > 0 && a.duration < 86400000)
                return;
            break;
        }
        if (!f.seek(end + (size & 1)))
            break;
    }
    throw say("曲の長さを調べられません。", "The playing time could not be determined.");
}

// Removes plug-ins from every effect chain in the sound settings.
static QJsonValue stripEffects(const QJsonValue &value, int &removed) {
    if (value.isArray()) {
        QJsonArray list;
        for (const auto &item : value.toArray())
            list.append(stripEffects(item, removed));
        return list;
    }
    if (!value.isObject())
        return value;
    QJsonObject result;
    const auto object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (it.key() != "fxChain") {
            result[it.key()] = stripEffects(it.value(), removed);
            continue;
        }
        QJsonObject kept;
        const auto chain = it.value().toObject();
        for (auto fx = chain.begin(); fx != chain.end(); ++fx) {
            if (QJsonValue(fx.value())["resourceMeta"]["type"].toString() == "vst_plugin")
                ++removed;
            else
                kept[fx.key()] = fx.value();
        }
        result[it.key()] = kept;
    }
    return result;
}

// One file of a score, with another size than it should have if it cannot be read
static QByteArray unpack(QZipReader &from, const QZipReader::FileInfo &info) {
    const auto data = from.fileData(info.filePath);
    // Qt looks names up in the local code page even when they are UTF-8.
    return data.size() == info.size ? data
                                    : from.fileData(QString::fromLocal8Bit(info.filePath.toUtf8()));
}

// The notation itself, or nothing. Within another file it has a name.
struct Notation {
    QByteArray content;
    QString name = {};
};
static Notation notationOf(const QString &score) {
    if (score.endsWith(".mscx", Qt::CaseInsensitive)) {
        QFile file(score);
        return {file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray()};
    }
    QZipReader from(score);
    for (const auto &info : from.fileInfoList()) // single parts are in folders
        if (info.isFile && info.filePath.endsWith(".mscx") && !info.filePath.contains('/'))
            return {unpack(from, info), info.filePath};
    return {};
}

// Copies a score with another content of one of its files.
static void copyScore(QZipReader &from, const QString &copy, const QString &name,
                      const QByteArray &content) {
    QZipWriter to(copy);
    for (const auto &info : from.fileInfoList()) {
        if (!info.isFile)
            continue;
        const auto data = unpack(from, info);
        if (data.size() != info.size)
            throw say("音声を作る準備に失敗しました。", "Preparing the audio failed.");
        to.addFile(info.filePath, info.filePath == name ? content : data);
    }
    to.close();
    if (from.status() != QZipReader::NoError || to.status() != QZipWriter::NoError)
        throw say("音声を作る準備に失敗しました。", "Preparing the audio failed.");
}

QString withoutEffects(const QString &score, const QString &copy) {
    const QString settings = "audiosettings.json";
    QZipReader from(score);
    int removed = 0;
    const auto sound =
        QJsonDocument::fromJson(from.isReadable() ? from.fileData(settings) : QByteArray());
    const auto clean = stripEffects(sound.object(), removed).toObject();
    if (!removed)
        return score;
    copyScore(from, copy, settings, QJsonDocument(clean).toJson());
    return copy;
}

namespace {
// Lets the notation program turn a score into pictures, positions and sound.
class Import {
  public:
    Import(Assets &assets, const Tools &t, Progress &p) : a(assets), tools(t), prog(p) {}
    ~Import();
    void readNotation();
    void makeAudio();
    void startLine(); // while the audio is being made
    void takeLine();
    void readNotes(); // of a MIDI file

  private:
    QString file(const QString &type) const { return dir.filePath("score." + type); }
    QString write(const QString &name, const QByteArray &) const;
    void run(const QStringList &, Progress &) const;
    void convert(const QStringList &args, const QStringList &outputs) const;
    void exportNotation() const;
    void render(bool basic);
    std::shared_ptr<const Unbroken> makeLine();

    Assets &a;
    const Tools &tools;
    Progress &prog;
    const QDir dir{a.temp->path()};
    Progress aside; // of the line
    std::future<std::shared_ptr<const Unbroken>> line;
};

Import::~Import() {
    aside.cancel = true;
    if (line.valid())
        line.wait();
}

QString Import::write(const QString &name, const QByteArray &bytes) const {
    QFile f(dir.filePath(name));
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size())
        throw say("楽譜を読み込む準備に失敗しました。", "Preparing to read the score failed.");
    return f.fileName();
}

void Import::run(const QStringList &args, Progress &job) const {
    job.check();
    QProcess proc;
    proc.setWorkingDirectory(dir.path());
    startTool(proc, tools.engine, args);
    if (!proc.waitForStarted())
        throw say("楽譜作成ソフトを起動できません。「設定」で指定した場所を確認してください。",
                  "The notation program could not be started. Check its location in Settings.");
    finishTool(proc, job, 1800000);
}

void Import::convert(const QStringList &args, const QStringList &outputs) const {
    QJsonArray files, single;
    for (const auto &output : outputs) {
        files.append(file(output));
        single.append(QJsonObject{{"in", a.source}, {"out", file(output)}});
    }
    const auto start = [&](const QJsonArray &jobs) {
        run(args + QStringList{"-j", write("score.json", QJsonDocument(jobs).toJson())}, prog);
    };
    // Reading the score once is faster, but up to 4.4 MuseScore Studio skips a
    // list of files without an error.
    start({QJsonObject{{"in", a.source}, {"out", files}}});
    if (!QFile::exists(file("mpos")))
        start(single);
    if (!QFile::exists(file("mpos")))
        throw say("楽譜作成ソフトが何も書き出しませんでした。",
                  "The notation program did not write any files.");
}

// The distance between systems that keeps the marks of each apart from those of the others.
constexpr char wideApart[] = "<minSystemDistance>40</minSystemDistance>"
                             "<maxSystemDistance>40</maxSystemDistance>"
                             "<minSystemSpread>40</minSystemSpread>"
                             "<maxSystemSpread>40</maxSystemSpread>";
static QByteArray styleWith(const QByteArray &settings) {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<museScore version=\"4.70\"><Style>" + settings +
           "</Style></museScore>";
}

void Import::exportNotation() const {
    // Only the distance between systems is widened. Measures, line breaks and
    // the source file stay as they are, but marks no longer reach into the
    // neighbouring system, which makes it possible to cut the page cleanly.
    const auto style = write("score.mss", styleWith(wideApart));
    try {
        // The MusicXML file is only used for what the score says beside its notes, the
        // MIDI file only for the piano, and the places of the notes only for a score that runs.
        convert({"-S", style, "-r", "100"}, {"svg", "mpos", "spos", "musicxml", "mid"});
    } catch (const QString &) {
        prog.check();
        for (auto old : dir.entryList(
                 {"score-*.svg", "score.mpos", "score.spos", "score.musicxml", "score.mid"}, QDir::Files))
            QFile::remove(dir.filePath(old));
        convert({"-r", "100"}, {"svg", "mpos"});
    }
}

void Import::readNotation() {
    prog.percent = 8;
    prog.stage = Progress::Notation;
    try {
        exportNotation();
    } catch (const QString &error) {
        prog.check();
        throw QString(
            say("楽譜を画像に変換できませんでした。「設定」の楽譜作成ソフトを確認してください。\n",
                "The score could not be converted. Check the notation program in Settings.\n")) +
            error;
    }
    QMap<int, QString> pages;
    for (auto name : dir.entryList({"score-*.svg"}, QDir::Files))
        pages.insert(QFileInfo(name).baseName().section('-', -1).toInt(), dir.filePath(name));
    for (int i = 1; i <= pages.size(); ++i)
        if (!pages.contains(i))
            throw badScore("page numbers");
    prog.percent = 36;
    prog.stage = Progress::Parsing;
    a.credits = readCredits(file("musicxml"));
    const auto numbers = readNumbers(file("musicxml"));
    readPages(a, pages.values(), file("mpos"), numbers);
    readMusic(a.music, file("musicxml"), int(numbers.size()), notationOf(a.source).content);
    // One that is hidden is not on the page, but its system still begins a section.
    for (const auto &mark : a.music.marks)
        if (const int at = a.music.bars[a.music.barAt(mark.ms)].index; at < a.measures.size())
            a.systems[a.measures[at].system].rehearsal = true;
    readSteps(a, file("spos"));
    try {
        a.notes = readMidi(file("mid"));
    } catch (const QString &) { // everything but the piano works without it
    }
}

// Lets the notation program write a copy without line breaks onto a page that is as wide as it
// allows. A longer score goes on below, and its systems are joined as those of the pages are.
std::shared_ptr<const Unbroken> Import::makeLine() {
    const auto notation = notationOf(a.source);
    const auto content = withoutBreaks(notation.content);
    const QString copy = "line." + QFileInfo(a.source).suffix();
    if (notation.name.isEmpty()) {
        write(copy, content);
    } else {
        QZipReader from(a.source);
        copyScore(from, dir.filePath(copy), notation.name, content);
    }
    const auto style = write("line.mss", styleWith(QByteArray(wideApart) +
                                                   "<pageWidth>833</pageWidth>"
                                                   "<pagePrintableWidth>832</pagePrintableWidth>"
                                                   "<pageHeight>40</pageHeight>"
                                                   "<pageEvenLeftMargin>0.5</pageEvenLeftMargin>"
                                                   "<pageOddLeftMargin>0.5</pageOddLeftMargin>"
                                                   "<enableVerticalSpread>0</enableVerticalSpread>"
                                                   "<lastSystemFillLimit>1</lastSystemFillLimit>"));
    QJsonArray outputs;
    for (const auto type : {"svg", "mpos", "spos"})
        outputs.append(dir.filePath(QString("line.") + type));
    const QJsonArray jobs{QJsonObject{{"in", dir.filePath(copy)}, {"out", outputs}}};
    run({"-S", style, "-r", "100", "-j", write("line.json", QJsonDocument(jobs).toJson())}, aside);
    QStringList pages;
    while (QFile::exists(dir.filePath(QString("line-%1.svg").arg(pages.size() + 1))))
        pages.append(dir.filePath(QString("line-%1.svg").arg(pages.size() + 1)));
    if (pages.isEmpty())
        throw badScore("line");
    return readLine(a, pages, dir.filePath("line.mpos"), dir.filePath("line.spos"));
}

void Import::startLine() {
    if (a.systems.size() > 1) // otherwise there is nothing to join
        line = std::async(std::launch::async, [this] { return makeLine(); });
}

// Without it, a score that runs is put together from the systems of the pages.
void Import::takeLine() {
    if (!line.valid())
        return;
    constexpr int patience = 180000; // ms after everything else is ready
    prog.stage = Progress::Joining;
    QElapsedTimer waited;
    waited.start();
    while (line.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready) {
        prog.check();
        if (waited.hasExpired(patience))
            aside.cancel = true;
    }
    try {
        a.line = line.get();
    } catch (const QString &) {
    } catch (const std::exception &) { // no memory left
    }
}

void Import::readNotes() {
    prog.percent = 8;
    prog.stage = Progress::Parsing;
    auto midi = readMidiFile(a.source);
    if (midi.notes.isEmpty())
        throw say("このMIDIには、鍵盤で鳴らせる音がありません。\n",
                  "This MIDI file has no notes for the keyboard.\n") +
            a.source;
    a.notes = midi.notes;
    a.music = midi.music;
    a.credits = midi.credits;
    a.beats = midi.beats;
    prog.percent = 30;
    prog.stage = Progress::Audio;
    a.audio = file("wav");
    a.basicAudio = true;
    try {
        run({"--sound-profile", "MuseScore Basic", "-o", a.audio, write("score.mid", midi.exact)}, prog);
    } catch (const QString &error) {
        prog.check();
        throw say("MIDIから音声を作れませんでした。「設定」の楽譜作成ソフトを確認してください。\n",
                  "The audio could not be made from the MIDI file. Check the notation program in "
                  "Settings.\n") +
            error;
    }
    readWav(a);
    if (a.beats.last() >= a.duration || midi.end > a.duration + 1000)
        throw say("作った音声が曲の途中で終わっています。", "The audio ends before the last measure.");
}

void Import::render(bool basic) {
    // A failed renderer can leave a partially written WAV. Never reuse it.
    a.audio = file(basic ? "basic.wav" : "wav");
    prog.stage = basic ? Progress::BasicAudio : Progress::Audio;
    QStringList args;
    auto score = a.source;
    if (basic) {
        // The profile replaces the instruments but keeps the effects, and a
        // VST effect can crash the engine.
        args << "--sound-profile" << "MuseScore Basic";
        score = withoutEffects(score, file("basic." + QFileInfo(score).suffix()));
    }
    run(args << "-o" << a.audio << score, prog);
    readWav(a);
    if (a.beats.last() >= a.duration)
        throw say("作った音声が曲の途中で終わっています。", "The audio ends before the last measure.");
    a.basicAudio = basic;
}

void Import::makeAudio() {
    prog.percent = 55;
    QString failure; // of the sounds of the score
    if (tools.sound == Tools::Original ||
        (tools.sound == Tools::Automatic && !tools.basicScores.contains(a.hash))) {
        try {
            render(false);
            return;
        } catch (const QString &error) {
            prog.check();
            if (tools.sound == Tools::Original)
                throw QString(say("楽譜の音源では音声を作れませんでした。「設定」の「楽譜の音声を作る音源"
                                  "」で標準音源を選んでください。\n",
                                  "The audio could not be made with the sounds of the score. Choose the "
                                  "standard sounds in Settings.\n")) +
                    error;
            failure =
                say("\n楽譜の音源を使ったときの結果\n", "\nWith the sounds of the score:\n") + error;
        }
    }
    try {
        render(true);
    } catch (const QString &error) {
        prog.check();
        throw say("標準音源でも音声を作れませんでした。\n",
                  "The audio could not be made with the standard sounds.\n") +
            error + failure;
    }
}
} // namespace

Data importFile(const QString &name, const Tools &tools, Progress &prog) {
    auto a = std::make_shared<Assets>();
    QFileInfo src(name);
    const auto type = src.suffix().toLower();
    const bool midi = midiTypes.contains(type);
    if (!midi && !QStringList{"msczchan", "mscz", "mscx"}.contains(type))
        throw say(
            "対応していないファイル形式です。.mscz、.mscx、.msczchan、.midのどれかを開いてください。",
            "This file type is not supported. Open a .mscz, .mscx, .msczchan or .mid file.");
    a->source = src.absoluteFilePath();
    a->hash = digest(a->source);
    if (!a->temp->isValid())
        throw say("作業用のフォルダーを作れません。ディスクの空き容量を確認してください。",
                  "A temporary folder could not be created. Check the free disk space.");
    Import import(*a, tools, prog);
    if (midi) {
        import.readNotes();
    } else {
        import.readNotation();
        import.startLine();
        import.makeAudio();
        import.takeLine();
    }
    if (a->hash != digest(a->source))
        throw say("読み込んでいるあいだに楽譜が変更されました。もう一度開いてください。",
                  "The score was changed while it was being read. Please open it again.");
    prog.percent = 100;
    return a;
}

static QJsonArray encodePose(Pose p) { return {p.zoom, p.x, p.y}; }

static QJsonArray encodePlace(Pose p, int align) { return {p.zoom, p.x, p.y, align}; }

static QJsonObject encodeCover(const Cover &c, const QString &figure, const QString &picture) {
    return {{"named", c.named},
            {"title", c.title},
            {"subtitle", c.subtitle},
            {"titlePlace", encodePlace(c.titlePose, c.titleAlign)},
            {"subtitlePlace", encodePlace(c.subtitlePose, c.subtitleAlign)},
            {"lowerLeft", c.low},
            {"font", c.japanese},
            {"latinFont", c.latin},
            {"character", figure},
            {"characterPose", encodePose(c.figurePose)},
            {"shadow", QJsonArray{c.shadow, c.shadowFar}},
            {"characterFade", QJsonArray{c.fade, c.fadeHeight}},
            {"mesh", c.mesh},
            {"background", picture},
            {"firstSystem", c.first},
            {"template", c.origin},
            {"blur", c.blur},
            {"notes", QJsonArray{c.strength, c.tilt}}};
}

// Only what is not as usual.
static QJsonObject encodeExtent(const Extent &e) {
    return {
        {"kind", e.kind}, {"measures", QJsonArray{e.first, e.last}}, {"ms", QJsonArray{e.from, e.to}}};
}

static QJsonObject encodeShorts(const Shorts &s) {
    return {{"named", s.named},
            {"title", s.title},
            {"subtitle", s.subtitle},
            {"titlePlace", encodePlace(s.titlePose, s.titleAlign)},
            {"subtitlePlace", encodePlace(s.subtitlePose, s.subtitleAlign)},
            {"texts", s.place},
            {"font", s.japanese},
            {"latinFont", s.latin},
            {"extent", encodeExtent(s.extent)},
            {"video", encodePose(s.video)},
            {"corner", s.corner},
            {"shadow", s.shadow},
            {"blur", s.blur},
            {"strength", s.strength},
            {"zoom", s.zoom},
            {"light", s.light},
            {"ink", s.ink},
            {"behind", s.behind},
            {"frame", s.frame},
            {"decor", s.decor},
            {"colour", s.colour},
            {"endCard", encodeFinale(s.finale)},
            {"template", s.origin},
            {"score", s.score}};
}

static QJsonObject encodeCaption(const Caption &c) {
    QJsonObject names;
    for (auto it = c.names.begin(); it != c.names.end(); ++it)
        names[QString::number(it.key())] = it.value();
    auto left = c.without.values();
    std::ranges::sort(left);
    QJsonArray without;
    for (int mark : left)
        without.append(mark);
    return {{"named", c.named},       {"title", c.title},       {"subtitle", c.subtitle},
            {"composer", c.composer}, {"arranger", c.arranger}, {"lyricist", c.lyricist},
            {"heading", c.heading},   {"comment", c.comment},   {"chapters", names},
            {"without", without}};
}

static QString relativeTo(const QDir &dir, const QString &file) {
    return file.isEmpty() ? QString() : dir.relativeFilePath(file);
}

static QString absoluteFrom(const QDir &dir, const QString &name) {
    return name.isEmpty() ? QString() : QDir::cleanPath(dir.absoluteFilePath(name));
}

// The path of an image, or its name if it is one of the program or of the user's own list.
static QString imageName(const QDir &dir, const QString &file) {
    const auto name = Gallery::toProject(file);
    return name.isEmpty() ? relativeTo(dir, file) : name;
}

template <class T> static QJsonObject encodeMap(const QMap<int, T> &values) {
    QJsonObject obj;
    for (auto it = values.begin(); it != values.end(); ++it)
        if constexpr (std::is_same_v<T, Pose>)
            obj[QString::number(it.key())] = encodePose(it.value());
        else
            obj[QString::number(it.key())] = it.value();
    return obj;
}

static void encodeCrossing(QJsonObject &obj, const Crossing &c, const QDir &dir) {
    obj["fadeMs"] = c.fade;
    obj["mask"] = imageName(dir, c.maskPath);
    obj["reverse"] = c.reverse;
    obj["travel"] = c.travel;
    obj["pace"] = c.pace;
    obj["sheets"] = c.sheets;
}

static void encodeLook(QJsonObject &obj, const Appearance &e, const QDir &dir) {
    encodeCrossing(obj, e, dir);
    obj["margin"] = e.margin;
    obj["systems"] = e.count;
    obj["rehearsalFirst"] = e.markFirst;
    obj["base"] = encodePose(e.base);
    obj["groups"] = encodeMap(e.groups);
    obj["offsets"] = encodeMap(e.offsets);
    obj["poses"] = encodeMap(e.poses);
    obj["motionMs"] = e.motion;
    if (const auto &f = e.flow; !(f == Flow{}))
        obj["flow"] = QJsonObject{{"on", f.on},       {"ahead", f.ahead}, {"light", f.light},
                                  {"place", f.place}, {"tint", f.tint},   {"past", f.past},
                                  {"lines", f.lines}, {"edges", f.edges}, {"grows", f.grows}};
    if (const auto &b = e.backdrop; !(b == Backdrop{}))
        obj["backdrop"] = QJsonObject{{"mesh", b.mesh},     {"picture", imageName(dir, b.picture)},
                                      {"blur", b.blur},     {"strength", b.strength},
                                      {"ink", b.ink},       {"dynamics", b.dynamics},
                                      {"keys", b.keys},     {"sway", b.sway},
                                      {"sounds", b.sounds}, {"breath", b.breath}};
    if (const auto &o = e.backdrop.over; !(o == Overlay{}))
        obj["overlay"] = QJsonObject{{"picture", imageName(dir, o.picture)},
                                     {"blend", o.blend},
                                     {"opacity", o.opacity},
                                     {"fit", o.fit},
                                     {"zoom", o.zoom},
                                     {"x", o.x},
                                     {"y", o.y},
                                     {"blur", o.blur},
                                     {"rim", o.rim}};
    if (const auto &p = e.piano; !(p == Piano{}))
        obj["piano"] = QJsonObject{{"shown", p.on},          {"midi", relativeTo(dir, p.midi)},
                                   {"shiftMs", p.shift},     {"height", p.height},
                                   {"colour", p.colour},     {"bar", p.bar},
                                   {"beams", p.beam},        {"sparks", p.sparks},
                                   {"smoke", p.smoke},       {"taller", p.taller},
                                   {"brighter", p.brighter}, {"keys", p.keys},
                                   {"solid", p.solid},       {"hands", p.hands}};
    if (const auto &v = e.visual; !(v == Visual{}))
        obj["visual"] = QJsonObject{
            {"kind", v.kind},       {"place", v.place},   {"share", v.share},     {"lead", v.lead},
            {"width", v.width},     {"round", v.round},   {"glow", v.glow},       {"trace", v.trace},
            {"lines", v.lines},     {"finish", v.finish}, {"pattern", v.pattern}, {"gloss", v.gloss},
            {"clear", v.clear},     {"strike", v.strike}, {"reach", v.reach},     {"now", v.now},
            {"fade", v.fade},       {"rule", v.rule},     {"bars", v.bars},       {"numbers", v.numbers},
            {"size", v.numberSize}, {"names", v.names}};
    if (!e.origin.isEmpty())
        obj["template"] = e.origin;
}

QJsonObject encodeEdit(const Edit &e, const QDir &dir) {
    QJsonObject obj{{"schemaVersion", 2},
                    {"introMs", e.intro},
                    {"cutPercent", e.boundary},
                    {"fps", e.fps},
                    {"fine", e.fine},
                    {"keys", encodeMap(e.keys)},
                    {"titleZoom", e.titleZoom},
                    {"audio", relativeTo(dir, e.audioPath)},
                    {"audioStartMs", e.audioStart},
                    {"audioEndMs", e.audioEnd},
                    {"fadeIn", e.fadeIn},
                    {"fadeOut", e.fadeOut}};
    if (!e.timing.isEmpty()) {
        QJsonArray times;
        for (const auto &[score, sound] : e.timing.points)
            times.append(QJsonArray{score, sound});
        obj["audioTimes"] = times;
    }
    encodeLook(obj, e, dir);
    QJsonArray acts;
    for (const auto &act : e.acts) {
        QJsonObject each{{"ms", act.ms}};
        encodeLook(each, act, dir);
        if (act.own) {
            QJsonObject way;
            encodeCrossing(way, act.entrance, dir);
            each["entrance"] = way;
        }
        acts.append(each);
    }
    if (!acts.isEmpty())
        obj["acts"] = acts;
    if (const auto &i = e.info; !(i == Info{}))
        obj["info"] = QJsonObject{{"look", i.look},         {"place", i.place}, {"size", i.size},
                                  {"colour", i.colour},     {"title", i.title}, {"mark", i.mark},
                                  {"progress", i.progress}, {"time", i.time},   {"measure", i.measure}};
    if (const auto &o = e.opening; !(o == Opening{}))
        obj["opening"] = QJsonObject{{"design", o.design},
                                     {"motion", o.motion},
                                     {"colour", o.colour},
                                     {"font", o.japanese},
                                     {"latinFont", o.latin},
                                     {"named", o.named},
                                     {"title", o.title},
                                     {"subtitle", o.subtitle},
                                     {"credit", o.credit},
                                     {"maker", o.maker},
                                     {"icon", imageName(dir, o.icon)},
                                     {"iconShape", o.shape}};
    if (!(e.ending == Ending{}))
        obj["endCard"] = encodeEnding(e.ending);
    if (const auto &c = e.cover; !(c == Cover{}))
        obj["thumbnail"] = encodeCover(c, relativeTo(dir, c.figure), imageName(dir, c.picture));
    if (!(e.extent == Extent{}))
        obj["extent"] = encodeExtent(e.extent);
    if (!(e.shorts == Shorts{}))
        obj["shorts"] = encodeShorts(e.shorts);
    if (!(e.caption == Caption{}))
        obj["description"] = encodeCaption(e.caption);
    return obj;
}

void saveProject(const Assets &a, const Edit &e, const QString &path) {
    const auto dir = QFileInfo(path).dir();
    auto obj = encodeEdit(e, dir);
    if (!obj.contains("thumbnail")) // tells it from a project with the usual one of before
        obj["thumbnail"] = encodeCover(e.cover, {}, {});
    obj["source"] = relativeTo(dir, a.source);
    obj["sha256"] = a.hash;
    QSaveFile file(path);
    auto bytes = QJsonDocument(obj).toJson();
    if (!path.endsWith(".svchan", Qt::CaseInsensitive) || !file.open(QIODevice::WriteOnly) ||
        file.write(bytes) != bytes.size() || !file.commit())
        throw say("プロジェクトを保存できません。保存先を確認してください。",
                  "The project could not be saved. Check the folder.");
}

constexpr int day = 86400000; // ms
static QString badProject() {
    return say("プロジェクトの形式に対応していないか、設定の値が正しくありません。",
               "The project has an unknown format or invalid settings.");
}

static int num(const QJsonValue &v, int low, int high) {
    const int n = v.toInt(low - 1);
    if (n < low || n > high)
        throw badProject();
    return n;
}

static Pose decodePose(const QJsonValue &v, Range zoom = scoreZoom, int lowest = -100) {
    const auto parts = v.toArray();
    if (parts.size() != 3)
        throw badProject();
    return {num(parts[0], zoom.low, zoom.high), num(parts[1], lowest, 100), num(parts[2], lowest, 100)};
}

// Two numbers from 0 to 100
static void decodePair(const QJsonValue &v, int &first, int &second) {
    first = num(v[0], 0, 100);
    second = num(v[1], 0, 100);
}

// The texts used to have places in whole percent, and with a character they were
// smaller and at the lower left. There was no fade towards its feet.
static void decodeOldPlaces(const QJsonObject &obj, Cover &c) {
    c.fade = 0;
    c.low = !c.figure.isEmpty();
    if (obj.contains("textZoom")) { // the first version, with one size for both texts
        c.titlePose.zoom = c.subtitlePose.zoom = num(obj["textZoom"], textZoom.low, textZoom.high);
        c.figurePose = decodePose(QJsonArray{obj["characterZoom"], obj["characterX"], obj["characterY"]},
                                  figureZoom);
    } else {
        c.titlePose = decodePose(obj["titlePose"], textZoom, Cover::automatic);
        c.subtitlePose = decodePose(obj["subtitlePose"], textZoom, Cover::automatic);
        c.figurePose = decodePose(obj["characterPose"], figureZoom);
    }
    c.figurePose.x = qMax(-100, c.figurePose.x - 7); // it used to stand further to the left
    for (auto [pose, percent] : {std::pair{&c.titlePose, 79}, {&c.subtitlePose, 71}}) {
        if (c.low)
            pose->zoom = qMax(textZoom.low, pose->zoom * percent / 100);
        for (int *at : {&pose->x, &pose->y})
            *at *= *at == Cover::automatic ? 1 : 10;
    }
}

static Pose decodePlace(const QJsonValue &v, int &align) {
    align = num(v[3], Cover::Left, Cover::Right);
    return {num(v[0], textZoom.low, textZoom.high), num(v[1], Cover::automatic, 1000),
            num(v[2], Cover::automatic, 1000)};
}

// The paths of the images are left as they are in the file.
static Cover decodeCover(const QJsonObject &obj) {
    Cover c;
    c.origin = obj["template"].toString();
    c.named = obj["named"].toBool();
    c.title = obj["title"].toString();
    c.subtitle = obj["subtitle"].toString();
    c.japanese = obj["font"].toString();
    c.latin = obj["latinFont"].toString(c.japanese); // there used to be one font for both
    c.figure = obj["character"].toString();
    c.mesh = num(obj["mesh"], Analogous, int(meshes().size()) - 1);
    c.picture = obj["background"].toString();
    c.first = num(obj["firstSystem"], -1, 100000);
    c.blur = num(obj["blur"], 0, 100);
    const auto notes = obj["notes"];
    if (notes.isUndefined()) { // from before they could be changed
        c.strength = 100;
        c.tilt = 14;
    } else {
        c.strength = num(notes[0], notesStrength.low, notesStrength.high);
        c.tilt = num(notes[1], notesTilt.low, notesTilt.high);
    }
    if (!obj.contains("titlePlace")) {
        decodeOldPlaces(obj, c);
        return c;
    }
    c.titlePose = decodePlace(obj["titlePlace"], c.titleAlign);
    c.subtitlePose = decodePlace(obj["subtitlePlace"], c.subtitleAlign);
    c.low = obj["lowerLeft"].toBool();
    c.figurePose = decodePose(obj["characterPose"], figureZoom);
    decodePair(obj["shadow"], c.shadow, c.shadowFar);
    decodePair(obj["characterFade"], c.fade, c.fadeHeight);
    return c;
}

static Backdrop decodeBackdrop(const QJsonObject &obj) {
    return {num(obj["mesh"], Backdrop::paper, int(gradients().size()) - 1),
            obj["picture"].toString(),
            num(obj["blur"], 0, 100),
            num(obj["strength"], 0, 100),
            num(obj["ink"], Backdrop::Automatic, Backdrop::White),
            obj["dynamics"].toBool(),
            obj["keys"].toBool(),
            obj.contains("sway") ? num(obj["sway"], 0, 100) : Backdrop{}.sway,
            obj["sounds"].toBool(),
            obj.contains("breath") ? num(obj["breath"], 0, 100) : Backdrop{}.breath,
            {}};
}

static Overlay decodeOverlay(const QJsonObject &obj) {
    return {obj["picture"].toString(),
            num(obj["blend"], 0, int(blends().size()) - 1),
            num(obj["opacity"], 0, 100),
            num(obj["fit"], Overlay::Fill, Overlay::Tiles),
            num(obj["zoom"], Overlay::zooms.low, Overlay::zooms.high),
            num(obj["x"], Overlay::moves.low, Overlay::moves.high),
            num(obj["y"], Overlay::moves.low, Overlay::moves.high),
            num(obj["blur"], 0, 100),
            num(obj["rim"], 0, 100)};
}

static Piano decodePiano(const QJsonObject &obj) {
    const auto percent = [&](const char *name) { return num(obj[name], 0, 100); };
    return {obj["shown"].toBool(),
            obj["midi"].toString(),
            num(obj["shiftMs"], -Piano::farthest, Piano::farthest),
            num(obj["height"], Piano::tall.low, Piano::tall.high),
            num(obj["colour"], 0, Piano::colours - 1),
            percent("bar"),
            percent("beams"),
            percent("sparks"),
            percent("smoke"),
            obj["taller"].toBool(),
            obj["brighter"].toBool(),
            obj["keys"].toBool(),
            obj["solid"].toBool(),
            obj["hands"].toBool(true)}; // as it always was before version 0.9.0
}

static Visual decodeVisual(const QJsonObject &obj) {
    const Visual usual;
    const auto newer = [&](const char *name, int before, Range range) {
        return obj.contains(name) ? num(obj[name], range.low, range.high) : before;
    };
    const auto within = [&](const char *name, Range range) {
        return num(obj[name], range.low, range.high);
    };
    return {num(obj["kind"], 0, int(visuals().size()) - 1),
            num(obj["place"], Visual::Below, Visual::Alone), within("share", Visual::shares),
            within("lead", Visual::leads), within("width", Visual::widths), within("round", {0, 100}),
            within("glow", {0, 100}), within("trace", {0, 100}), within("lines", {0, 100}),
            num(obj["finish"], 0, int(finishes().size()) - 1),
            // Projects from before 0.10 do not have these.
            newer("pattern", usual.pattern, Visual::surfaces),
            newer("gloss", usual.gloss, Visual::surfaces), newer("clear", usual.clear, {0, 100}),
            // And those from before 0.11 not these. All lines had the same strength.
            newer("strike", usual.strike, Visual::strikes), newer("reach", usual.reach, Visual::reaches),
            newer("now", usual.now, Visual::nows), newer("fade", usual.fade, {0, 100}),
            newer("rule", usual.rule, {0, 100}), newer("bars", within("lines", {0, 100}), {0, 100}),
            newer("numbers", usual.numbers, {Visual::Unnumbered, Visual::Fives}),
            newer("size", usual.numberSize, Visual::sizes),
            newer("names", usual.names, {Visual::Nameless, Visual::Solfege})};
}

static Info decodeInfo(const QJsonObject &obj) {
    return {num(obj["look"], 0, int(infos().size()) - 1),
            num(obj["place"], Info::UpperLeft, Info::LowerRight),
            num(obj["size"], Info::sizes.low, Info::sizes.high),
            num(obj["colour"], 0, Piano::colours - 1),
            obj["title"].toBool(),
            obj["mark"].toBool(),
            obj["progress"].toBool(),
            obj["time"].toBool(),
            obj["measure"].toBool()};
}

static Opening decodeOpening(const QJsonObject &obj) {
    return {num(obj["design"], 0, int(designs().size()) - 1),
            num(obj["motion"], 0, int(motions().size()) - 1),
            num(obj["colour"], 0, Piano::colours - 1),
            obj["font"].toString(),
            obj["latinFont"].toString(),
            obj["named"].toBool(),
            obj["title"].toString(),
            obj["subtitle"].toString(),
            obj["credit"].toString(),
            obj["maker"].toString(),
            obj["icon"].toString(),
            num(obj["iconShape"], Opening::Round, Opening::Square)};
}

QJsonObject encodeEnding(const Ending &e) {
    return {{"design", e.design}, {"motion", e.motion},     {"colour", e.colour},
            {"font", e.japanese}, {"latinFont", e.latin},   {"ms", e.lasts},
            {"videos", e.videos}, {"button", e.button},     {"named", e.named},
            {"title", e.title},   {"subtitle", e.subtitle}, {"heading", e.heading}};
}

Ending decodeEnding(const QJsonObject &obj) {
    Ending e;
    e.design = num(obj["design"], 0, int(endings().size()) - 1);
    e.motion = num(obj["motion"], 0, int(motions().size()) - 1);
    e.colour = num(obj["colour"], 0, Piano::colours - 1);
    e.japanese = obj["font"].toString();
    e.latin = obj["latinFont"].toString();
    e.lasts = num(obj["ms"], Ending::lengths.low, Ending::lengths.high);
    e.videos = num(obj["videos"], 0, Ending::most);
    e.button = obj["button"].toBool();
    e.named = obj["named"].toBool();
    e.title = obj["title"].toString();
    e.subtitle = obj["subtitle"].toString();
    e.heading = obj["heading"].toString();
    return e;
}

QJsonObject encodeFinale(const Finale &f) {
    return {{"design", f.design}, {"colour", f.colour}, {"ms", f.lasts},         {"picture", f.picture},
            {"named", f.named},   {"title", f.title},   {"subtitle", f.subtitle}};
}

Finale decodeFinale(const QJsonObject &obj) {
    Finale f;
    f.design = num(obj["design"], 0, int(finales().size()) - 1);
    f.colour = num(obj["colour"], 0, Piano::colours - 1);
    f.lasts = num(obj["ms"], Finale::lengths.low, Finale::lengths.high);
    f.picture = obj["picture"].toBool();
    f.named = obj["named"].toBool();
    f.title = obj["title"].toString();
    f.subtitle = obj["subtitle"].toString();
    return f;
}

static Extent decodeExtent(const QJsonObject &obj) {
    constexpr int most = 100000;
    const auto measures = obj["measures"], ms = obj["ms"];
    return {num(obj["kind"], Extent::All, Extent::Times), num(measures[0], 0, most),
            num(measures[1], 0, most), num(ms[0], 0, day), num(ms[1], 0, day)};
}

static Shorts decodeShorts(const QJsonObject &obj) {
    Shorts s;
    s.named = obj["named"].toBool();
    s.title = obj["title"].toString();
    s.subtitle = obj["subtitle"].toString();
    s.japanese = obj["font"].toString();
    s.latin = obj["latinFont"].toString();
    s.titlePose = decodePlace(obj["titlePlace"], s.titleAlign);
    s.subtitlePose = decodePlace(obj["subtitlePlace"], s.subtitleAlign);
    s.place = num(obj["texts"], Shorts::Around, Shorts::Below);
    s.extent = decodeExtent(obj["extent"].toObject());
    s.video = decodePose(obj["video"], videoZoom);
    s.corner = num(obj["corner"], 0, 100);
    s.shadow = num(obj["shadow"], 0, 100);
    s.blur = num(obj["blur"], 0, 100);
    s.strength = num(obj["strength"], 0, 100);
    s.zoom = num(obj["zoom"], enlarged.low, enlarged.high);
    s.light = num(obj["light"], -Shorts::lightest, Shorts::lightest);
    s.ink = num(obj["ink"], Backdrop::Automatic, Backdrop::White);
    if (!obj.contains("behind")) // from before version 0.6.0
        return s;
    s.behind = num(obj["behind"], Shorts::Enlarged, Shorts::Tall);
    s.score = obj["score"].toBool(true);
    s.frame = num(obj["frame"], 0, int(rims().size()) - 1);
    s.decor = num(obj["decor"], 0, int(decors().size()) - 1);
    s.colour = num(obj["colour"], 0, Piano::colours - 1);
    s.finale = decodeFinale(obj["endCard"].toObject());
    s.origin = obj["template"].toString();
    return s;
}

static Caption decodeCaption(const QJsonObject &obj) {
    Caption c;
    c.named = obj["named"].toBool();
    for (auto [text, key] : {std::pair{&c.title, "title"},
                             {&c.subtitle, "subtitle"},
                             {&c.composer, "composer"},
                             {&c.arranger, "arranger"},
                             {&c.lyricist, "lyricist"},
                             {&c.heading, "heading"},
                             {&c.comment, "comment"}})
        *text = obj[key].toString();
    const auto names = obj["chapters"].toObject();
    for (auto it = names.begin(); it != names.end(); ++it)
        c.names[num(it.key().toInt(), Chapter::ending, 100000)] = it.value().toString();
    for (const auto &mark : obj["without"].toArray())
        c.without.insert(num(mark, Chapter::ending, 100000));
    return c;
}

static QString imageFrom(const QDir &dir, Gallery::Kind kind, const QString &name) {
    const auto ours = Gallery::fromProject(kind, name);
    return ours.isEmpty() ? absoluteFrom(dir, name) : ours;
}

template <class T, class F> static QMap<int, T> decodeMap(const QJsonValue &obj, F decode) {
    QMap<int, T> result;
    const auto values = obj.toObject();
    for (auto it = values.begin(); it != values.end(); ++it) {
        bool ok = false;
        const int index = it.key().toInt(&ok);
        if (!ok || index < 0 || index >= day)
            throw badProject();
        result[index] = decode(it.value());
    }
    return result;
}

static void decodeCrossing(const QJsonObject &obj, Crossing &c, const QDir &dir) {
    c.fade = num(obj["fadeMs"], 0, 5000);
    c.maskPath = imageFrom(dir, Gallery::Transitions, obj["mask"].toString());
    c.reverse = obj["reverse"].toBool();
    c.travel = num(obj["travel"].toInt(0), 0, int(travels().size()) - 1);
    c.sheets = num(obj["sheets"].toInt(0), 0, 2);
    // Projects from before these settings keep looking the way they did.
    c.pace = num(obj["pace"].toInt(Edit::Steady), Edit::Lively, Edit::Steady);
}

static void decodeLook(const QJsonObject &obj, Appearance &e, const QDir &dir) {
    decodeCrossing(obj, e, dir);
    e.count = num(obj["systems"], 0, 4);
    e.motion = num(obj["motionMs"], 0, 2000);
    e.margin = num(obj["margin"], 0, 240);
    e.base = decodePose(obj["base"]);
    e.markFirst = obj["rehearsalFirst"].toBool(false);
    e.groups = decodeMap<int>(obj["groups"], [](const auto &value) { return num(value, 1, 4); });
    e.offsets =
        decodeMap<int>(obj["offsets"], [](const auto &value) { return num(value, -10000, 10000); });
    e.poses = decodeMap<Pose>(obj["poses"], [](const auto &value) { return decodePose(value); });
    if (const auto flow = obj["flow"].toObject(); !flow.isEmpty()) {
        // Those from 0.6.0 have only the first four and keep their look.
        const auto part = [&](const char *name, int before, int most) {
            return flow.contains(name) ? num(flow[name], 0, most) : before;
        };
        e.flow = {flow["on"].toBool(),        num(flow["ahead"], 0, 100),
                  num(flow["light"], 0, 100), num(flow["place"], Flow::places.low, Flow::places.high),
                  part("tint", 0, 100),       part("past", 100, 100),
                  part("lines", 100, 100),    part("edges", 0, Flow::widest),
                  flow["grows"].toBool()};
    }
    if (const auto backdrop = obj["backdrop"].toObject(); !backdrop.isEmpty()) {
        e.backdrop = decodeBackdrop(backdrop);
        e.backdrop.picture = imageFrom(dir, Gallery::Backgrounds, e.backdrop.picture);
    }
    if (const auto overlay = obj["overlay"].toObject(); !overlay.isEmpty()) {
        e.backdrop.over = decodeOverlay(overlay);
        e.backdrop.over.picture = imageFrom(dir, Gallery::Backgrounds, e.backdrop.over.picture);
    }
    if (const auto piano = obj["piano"].toObject(); !piano.isEmpty()) {
        e.piano = decodePiano(piano);
        e.piano.midi = absoluteFrom(dir, e.piano.midi);
    }
    if (const auto visual = obj["visual"].toObject(); !visual.isEmpty())
        e.visual = decodeVisual(visual);
    e.origin = obj["template"].toString();
}

Edit decodeEdit(const QJsonObject &obj, const QDir &dir) {
    Edit e;
    // Version 1 is the .svc.json format without audio, title size and 3-4 systems.
    const int version = obj.value("schemaVersion").toInt();
    if (version != 1 && version != 2)
        throw badProject();
    decodeLook(obj, e, dir);
    e.intro = num(obj["introMs"], 0, 10000);
    e.boundary = num(obj["cutPercent"], -1, 99);
    e.fps = num(obj["fps"], 30, 60);
    if (e.fps != 30 && e.fps != 60)
        throw badProject();
    e.fine = obj.contains("fine") ? num(obj["fine"], 1, Edit::finest) : 1;
    e.keys = decodeMap<Pose>(obj["keys"], [](const auto &value) { return decodePose(value); });
    e.fadeIn = obj.value("fadeIn").toBool(false);
    e.fadeOut = obj.value("fadeOut").toBool(false);
    if (version > 1) {
        e.titleZoom = num(obj["titleZoom"], 30, 300);
        e.audioPath = absoluteFrom(dir, obj["audio"].toString());
        e.audioStart = num(obj["audioStartMs"], -day, day);
        e.audioEnd = num(obj["audioEndMs"], 0, day);
        for (const auto times = obj["audioTimes"].toArray(); const auto &value : times) {
            const auto pair = value.toArray();
            auto &points = e.timing.points;
            points.append({num(pair[0], points.isEmpty() ? 0 : points.last().first + 1, day),
                           num(pair[1], points.isEmpty() ? -day : points.last().second + 1, day)});
        }
    }
    for (const auto acts = obj["acts"].toArray(); const auto &value : acts) {
        const auto each = value.toObject();
        Act act;
        decodeLook(each, act, dir);
        act.ms = num(each["ms"], 0, day);
        if (const auto way = each["entrance"].toObject(); !way.isEmpty()) {
            act.own = true;
            decodeCrossing(way, act.entrance, dir);
        }
        if (e.acts.size() >= Act::most)
            throw badProject();
        e.acts.append(act);
    }
    if (const auto info = obj["info"].toObject(); !info.isEmpty())
        e.info = decodeInfo(info);
    if (const auto opening = obj["opening"].toObject(); !opening.isEmpty()) {
        e.opening = decodeOpening(opening);
        e.opening.icon = imageFrom(dir, Gallery::Icons, e.opening.icon);
    }
    if (const auto ending = obj["endCard"].toObject(); !ending.isEmpty())
        e.ending = decodeEnding(ending);
    if (const auto cover = obj["thumbnail"].toObject(); !cover.isEmpty()) {
        e.cover = decodeCover(cover);
        e.cover.figure = absoluteFrom(dir, e.cover.figure);
        e.cover.picture = imageFrom(dir, Gallery::Backgrounds, e.cover.picture);
    }
    if (const auto extent = obj["extent"].toObject(); !extent.isEmpty())
        e.extent = decodeExtent(extent);
    if (const auto shorts = obj["shorts"].toObject(); !shorts.isEmpty())
        e.shorts = decodeShorts(shorts);
    if (const auto caption = obj["description"].toObject(); !caption.isEmpty())
        e.caption = decodeCaption(caption);
    return e;
}

Project loadProject(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 4000000)
        throw say("プロジェクトを読み込めません。", "The project could not be read.");
    const auto obj = QJsonDocument::fromJson(f.readAll()).object();
    const auto dir = QFileInfo(path).absoluteDir();
    Project p{absoluteFrom(dir, obj["source"].toString()), obj["sha256"].toString(),
              decodeEdit(obj, dir)};
    if (!obj.contains("thumbnail"))
        p.edit.cover.strength = 100; // as it always was
    if (p.hash.size() != 64)
        throw badProject();
    return p;
}
