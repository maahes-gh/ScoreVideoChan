#include "score.h"
#include <private/qzipreader_p.h>
#include <private/qzipwriter_p.h>
#include <QFontDatabase>
#include <QGuiApplication>
#include <iostream>
#include <random>
#define CHECK(x)                                                                                         \
    if (!(x))                                                                                            \
    throw QString("Failed: " #x)
static int countInk(const QImage &img, QColor color) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            auto c = img.pixelColor(x, y);
            n += qAbs(c.red() - color.red()) + qAbs(c.green() - color.green()) +
                     qAbs(c.blue() - color.blue()) <
                 60;
        }
    return n;
}

// Two systems whose marks reach past each other, plus a title and a page number.
static void checkLayout() {
    QTemporaryDir dir;
    auto write = [&](const QString &name, const QByteArray &text) {
        QFile f(dir.filePath(name));
        CHECK(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
        return f.fileName();
    };
    QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 2000 2800'>"
                     "<path class='Text' fill='#00aa00' d='M800,200h400v100h-400z'/>"
                     "<path class='Text' fill='#00aa00' d='M980,1960h40v40h-40z'/>";
    for (int top : {800, 1400})
        for (int line = 0; line < 5; ++line)
            svg += QString("<polyline class='StaffLines' fill='none' stroke='#000000' stroke-width='3' "
                           "points='200,%1 1800,%1'/>")
                       .arg(top + line * 20)
                       .toUtf8();
    // Red belongs to the upper system and blue to the lower one. The stems pass
    // each other, so no horizontal line can separate the two.
    svg += "<path class='RehearsalMark' fill='#888888' d='M200,1330h40v40h-40z'/>"
           "<path class='Stem' fill='#ff0000' d='M400,880h12v400h-12z'/>"
           "<path class='Fingering' fill='#ff0000' d='M390,1300h32v24h-32z'/>"
           "<path class='Stem' fill='#0000ff' d='M1200,1000h12v400h-12z'/>"
           "<path class='Fingering' fill='#0000ff' d='M1190,950h32v24h-32z'/></svg>";
    QByteArray mpos = "<score><elements>"
                      "<element id='0' x='200' y='800' sx='1600' sy='80' page='0'/>"
                      "<element id='1' x='200' y='1400' sx='1600' sy='80' page='0'/></elements>"
                      "<events><event elid='0' position='0'/><event elid='1' position='1000'/></events>"
                      "</score>";
    Assets a;
    readPages(a, {write("p.svg", svg)}, write("p.mpos", mpos));
    a.duration = 2000;
    CHECK(a.systems.size() == 2 && a.headerEnd == 300);
    CHECK(a.systems[0].measure == 1 && a.systems[1].measure == 2);
    CHECK(!a.systems[0].rehearsal && a.systems[1].rehearsal);
    CHECK(a.systems[0].bounds.bottom() > 1324 && a.systems[1].bounds.top() < 950);
    CHECK(a.systems[0].bounds.top() > 700 && a.systems[1].bounds.bottom() < 1600);
    Edit e;
    e.fade = 0;
    e.count = 1;
    auto plan = arrange(a, e);
    Renderer r(a);
    const QColor red("#ff0000"), blue("#0000ff"), green("#00aa00");
    auto title = r.frame(plan, 0), upper = r.frame(plan, 2000), lower = r.frame(plan, 3000);
    CHECK(countInk(title, green) > 1000 && !countInk(title, red) && !countInk(title, blue));
    CHECK(countInk(upper, red) > 1000 && !countInk(upper, blue) && !countInk(upper, green));
    CHECK(countInk(lower, blue) > 1000 && !countInk(lower, red) && !countInk(lower, green));
    CHECK(qAbs(countInk(upper, red) - countInk(lower, blue)) < countInk(upper, red) / 10);
    e.count = 2;
    CHECK(arrange(a, e).scenes.size() == 2);
    e.markFirst = false;
    auto both = r.frame(arrange(a, e), 2000);
    CHECK(countInk(both, red) > 1000 && countInk(both, blue) > 1000);
    e.titleZoom = 50;
    auto small = countInk(r.frame(arrange(a, e), 0), green);
    CHECK(small > 0 && qAbs(small * 4 - countInk(title, green)) < countInk(title, green) / 5);
}

// A centred title with a credit at the right edge has to stay inside the picture.
static void checkTitle() {
    Assets a;
    Page page;
    page.box = {0, 0, 2000, 2800};
    page.svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 2000 2800'>"
               "<path fill='#00aa00' d='M800,200h400v100h-400z'/>"
               "<path fill='#0000ff' d='M900,330h200v30h-200z'/>"
               "<path fill='#ff0000' d='M1500,361h400v30h-400z'/></svg>";
    a.pages.append(page);
    a.headerEnd = 391;
    a.firstStaff = 800;
    Renderer r(a);
    const QColor green("#00aa00"), red("#ff0000");
    int before = 0, credit = 0;
    for (int zoom : {50, 100, 150, 300}) {
        Plan p;
        p.intro = p.duration = 1000;
        p.cut = 450;
        p.edit.titleZoom = zoom;
        const auto image = r.frame(p, 1000, 960);
        CHECK(countInk(image, green) > before && countInk(image, red) > credit);
        before = countInk(image, green);
        credit = countInk(image, red);
        // Both rectangles keep their proportions, so nothing was cut off.
        CHECK(countInk(image.copy(0, 0, 20, 540), Qt::white) == 20 * 540);
        CHECK(countInk(image.copy(940, 0, 20, 540), Qt::white) == 20 * 540);
        CHECK(countInk(image.copy(0, 0, 960, 10), Qt::white) == 960 * 10);
        CHECK(qAbs(before - credit * 100 / 30) < before / 10);
        // The subtitle stays below the middle of the title, whatever stands next to it.
        for (int x = 0; x < 480; ++x)
            for (int y = 0; y < 540; ++y)
                CHECK((image.pixelColor(x, y).blue() > 200 && image.pixelColor(x, y).red() < 60) ==
                      (image.pixelColor(959 - x, y).blue() > 200 &&
                       image.pixelColor(959 - x, y).red() < 60));
    }
}

static void checkNumbers() {
    QTemporaryDir dir;
    const auto name = dir.filePath("n.musicxml");
    QFile f(name);
    CHECK(f.open(QIODevice::WriteOnly));
    // A pickup, an uncounted measure and a three-measure rest drawn as one.
    f.write("<!DOCTYPE score-partwise PUBLIC '-//Recordare//DTD MusicXML 4.0 Partwise//EN' ''>"
            "<score-partwise><part id='P1'><measure number='0' implicit='yes'/><measure number='1'/>"
            "<measure number='X1' implicit='yes'/><measure number='2'><attributes><measure-style>"
            "<multiple-rest>3</multiple-rest></measure-style></attributes></measure>"
            "<measure number='3'/><measure number='4'/><measure number='5'/></part>"
            "<part id='P2'><measure number='0'/></part></score-partwise>");
    f.close();
    CHECK((readNumbers(name) == QList<int>{0, 1, 0, 2, 5}));
    CHECK(readNumbers(dir.filePath("missing")).isEmpty());
}

static void checkGroups() {
    Assets a;
    for (int i = 0; i < 9; ++i) {
        a.systems.append(System{0, {0, i * 200., 1000, 100}, 10, i * 4 + 1});
        a.runs.append(Run{i, i * 1000});
    }
    a.duration = 9000;
    Edit e;
    for (int count = 1; count <= 4; ++count) {
        e.count = count;
        auto plan = arrange(a, e);
        CHECK(plan.scenes.size() == (9 + count - 1) / count && plan.scenes[0].count == count);
        for (auto &s : plan.scenes) {
            double height = (s.count - 1) * 48;
            for (int k = 0; k < s.count; ++k)
                height += 100 * s.scale / 10;
            CHECK(height <= 1080 - 2 * e.margin + .01);
        }
    }
    e.count = 2;
    e.intro = 0;
    auto plan = arrange(a, e);
    CHECK(plan.scenes[0].measure == 1 && plan.scenes[1].measure == 9);
    CHECK(plan.adjacent(0, 1) == 2000 && plan.adjacent(2500, 1) == 4000);
    CHECK(plan.adjacent(2500, -1) == 0 && plan.adjacent(8500, 1) == 8500);

    // Rehearsal marks at systems 0, 4 and 5.
    for (int i : {0, 4, 5})
        a.systems[i].rehearsal = true;
    auto sizes = [&] {
        QList<int> counts;
        for (auto &s : arrange(a, e).scenes)
            counts.append(s.count);
        return counts;
    };
    e.count = 3;
    CHECK((sizes() == QList<int>{3, 1, 1, 3, 1}));
    e.groups[3] = 3; // joined by hand
    CHECK((sizes() == QList<int>{3, 3, 3}));
    e.groups.clear();
    e.markFirst = false;
    CHECK((sizes() == QList<int>{3, 3, 3}));
    // The automatic layout joins two marked sections of one system each: 4 is one, 5 is not.
    e.markFirst = true;
    e.count = 0;
    CHECK((sizes() == QList<int>{2, 2, 1, 2, 2}));
    a.systems[6].rehearsal = true; // 4, 5 alone and 6 longer
    CHECK((sizes() == QList<int>{2, 2, 2, 2, 1}));
    e.count = 2; // only the automatic layout
    CHECK((sizes() == QList<int>{2, 2, 1, 1, 2, 1}));
    e.count = 0;
    a.systems[7].rehearsal = a.systems[8].rehearsal = true; // five in a row
    CHECK((sizes() == QList<int>{2, 2, 2, 2, 1}));
    a.runs[5].system = 0; // a jump keeps them apart
    CHECK((sizes() == QList<int>{2, 2, 1, 1, 2, 1}));
}

// Fetches a small archive from the disk instead of the real one.
static void checkFfmpeg() {
    QTemporaryDir dir;
    const auto zip = dir.filePath("build.zip");
    QZipWriter writer(zip);
    writer.addFile("ffmpeg-1/LICENSE", QByteArray("licence"));
    writer.addFile("ffmpeg-1/bin/ffmpeg.exe", QByteArray(5000, 'x'));
    writer.addFile("ffmpeg-1/bin/ffplay.exe", QByteArray("not needed"));
    writer.close();
    QFile file(zip);
    CHECK(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    FfmpegBuild build{"1", QUrl::fromLocalFile(zip), bytes.size(),
                      QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()};
    const QDir target(dir.filePath("日本語 folder"));
    const auto refused = [&](const FfmpegBuild &wrong, bool cancel) {
        Progress job;
        job.cancel = cancel;
        try {
            installFfmpeg(wrong, target.path(), job);
        } catch (const QString &) {
            return target.isEmpty();
        }
        return false;
    };
    auto other = build;
    other.sha256[0] = other.sha256[0] == '0' ? '1' : '0';
    CHECK(refused(other, false));
    other = build;
    --other.size;
    CHECK(refused(other, false));
    other.url = QUrl::fromLocalFile(dir.filePath("missing.zip"));
    CHECK(refused(other, false) && refused(build, true));
    Progress job;
    const auto program = installFfmpeg(build, target.path(), job);
    CHECK(QFileInfo(program).size() == 5000 && job.percent == 100);
    CHECK(target.entryList(QDir::AllEntries | QDir::NoDotAndDotDot) ==
          QStringList({"ffmpeg.exe", "LICENSE"}));
    CHECK(installFfmpeg(build, target.path(), job) == program); // again, over the first one
}

// Only the screens around the chosen one go back to the automatic layout.
static void checkReset() {
    Assets a;
    for (int i = 0; i < 12; ++i) {
        a.systems.append({0, {0, i * 300., 1000, 140}, 12});
        a.runs.append({i, i * 1000});
    }
    a.duration = 12000;
    const auto sizes = [&](const Edit &e) {
        QList<int> counts;
        for (const auto &s : arrange(a, e).scenes)
            counts.append(s.count);
        return counts;
    };
    const auto reset = [&](const Edit &e, int scene) { return automaticAround(a, arrange(a, e), scene); };
    Edit e;
    CHECK(sizes(e) == QList<int>({2, 2, 2, 2, 2, 2}));
    CHECK(reset(e, 2) == e && reset(e, -1) == e);
    // Split screens next to each other. Either half brings back its own pair.
    for (int i = 2; i < 8; ++i)
        e.groups[i] = 1;
    e.offsets = {{0, 0}, {4, 200}, {10, 300}};
    CHECK(sizes(e) == QList<int>({2, 1, 1, 1, 1, 1, 1, 2, 2}));
    for (int scene : {3, 4}) {
        const auto after = reset(e, scene);
        CHECK(sizes(after) == QList<int>({2, 1, 1, 2, 1, 1, 2, 2}));
        CHECK(!after.offsets.contains(4) && after.offsets.value(10) == 300);
    }
    // A joined screen, with another one further on.
    e = {};
    e.groups = {{0, 4}, {6, 4}};
    CHECK(sizes(e) == QList<int>({4, 2, 4, 2}));
    CHECK(sizes(reset(e, 0)) == QList<int>({2, 2, 2, 4, 2}));
    CHECK(reset(e, 1) == e);
    CHECK(sizes(reset(e, 2)) == QList<int>({4, 2, 2, 2, 2}));
}

static void checkPlacing() {
    QTemporaryDir dir;
    const auto made = dir.filePath("made.mp4"), dest = dir.filePath("曲.mp4");
    auto write = [](const QString &name, const QByteArray &text) {
        QFile f(name);
        CHECK(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
    };
    auto read = [](const QString &name) {
        QFile f(name);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    write(made, "first");
    CHECK(placeVideo(made, dest) == dest && read(dest) == "first");
    write(made, "second");
    CHECK(placeVideo(made, dest) == dest && read(dest) == "second" && !QFile::exists(made));
    write(made, "third");
    QFile inUse(dest);
    CHECK(inUse.open(QIODevice::ReadOnly));
    const auto other = placeVideo(made, dest);
    CHECK(other == dir.filePath("曲 (2).mp4") && read(other) == "third" && read(dest) == "second");
}

static void checkEffects() {
    QTemporaryDir dir;
    const auto score = dir.filePath("曲.msczchan"), copy = dir.filePath("copy.msczchan");
    const auto make = [&](const QByteArray &sound) {
        QZipWriter zip(score);
        zip.addFile("audiosettings.json", sound);
        zip.addFile("曲.mscx", "<museScore/>");
        zip.close();
        CHECK(zip.status() == QZipWriter::NoError);
    };
    const QByteArray reverb = R"("0":{"resourceMeta":{"id":"Muse Reverb","type":"muse_plugin"}})";
    make(R"({"aux":[{"out":{"fxChain":{)" + reverb + "}}}]}");
    CHECK(withoutEffects(score, copy) == score && !QFile::exists(copy));
    make(R"({"master":{"fxChain":{}},"tracks":[{"partId":"1","out":{"volumeDb":-3,"fxChain":{)" + reverb +
         R"(,"1":{"resourceMeta":{"id":"Master","type":"vst_plugin"}}}}}]})");
    CHECK(withoutEffects(score, copy) == copy);
    QZipReader zip(copy);
    CHECK(zip.fileInfoList().size() == 2 && zip.fileInfoList().last().filePath == "曲.mscx" &&
          zip.fileInfoList().last().size == 12);
    const auto track = QJsonDocument::fromJson(zip.fileData("audiosettings.json"))["tracks"][0];
    const auto chain = track["out"]["fxChain"].toObject();
    CHECK(chain.keys() == QStringList{"0"} && track["out"]["volumeDb"].toInt() == -3);
    CHECK(withoutEffects(dir.filePath("missing.mscx"), copy) == dir.filePath("missing.mscx"));
}

static void checkAudio() {
    constexpr int rate = 8000;
    std::mt19937 random(7);
    auto noise = [&](double level) { return (double(random()) / random.max() - .5) * 2 * level; };
    struct Note {
        int ms, length;
        double pitch, level;
    };
    auto compose = [&] {
        QList<Note> notes;
        for (int ms = 300; ms < 38000;) {
            notes.append(
                {ms, 150 + int(random() % 500), 200. + random() % 500, .2 + (random() % 80) / 100.});
            ms += 120 + int(random() % 600);
        }
        return notes;
    };
    auto notes = compose();
    auto play = [&](int silence, int tail, double stretch, bool other) {
        QVector<qint16> pcm(qsizetype((silence + 40000 * stretch + tail) * rate / 1000));
        for (auto &n : notes) {
            const int from = int((silence + n.ms * stretch) * rate / 1000), len = n.length * rate / 1000;
            for (int i = 0; i < len; ++i) {
                double t = double(i) / rate, wave = std::sin(6.2831853 * n.pitch * t);
                if (other)
                    wave = .4 * wave + .3 * std::sin(6.2831853 * n.pitch * 3 * t) + noise(.05);
                pcm[from + i] = qint16(qBound(
                    -32000., pcm[from + i] + wave * n.level * std::exp(-t * 4) * (other ? 3000 : 9000),
                    32000.));
            }
        }
        return pcm;
    };
    Progress job;
    const auto reference = play(0, 0, 1, false);
    auto m = matchLoudness(reference, play(2345, 6000, 1, true), rate, job);
    CHECK(m.matched && qAbs(m.start - 2345) <= 12 && qAbs(m.drift) < 60);
    CHECK(m.end > m.start + 37000 && m.end < m.length - 4000);
    auto cut = play(0, 0, 1, true);
    cut.remove(0, 250 * rate / 1000);
    m = matchLoudness(reference, cut, rate, job);
    CHECK(m.matched && qAbs(m.start + 250) <= 12);
    m = matchLoudness(reference, play(1000, 0, 1.2, true), rate, job);
    CHECK(!m.matched && qAbs(m.start - 1060) <= 80);
    for (int i = 0; i < 4; ++i) { // other pieces
        notes = compose();
        m = matchLoudness(reference, play(1000, 0, 1, true), rate, job);
        CHECK(!m.matched);
    }

    Assets a;
    a.systems = {{0, {0, 0, 1000, 100}, 10}};
    a.runs = {{0, 0}};
    a.headerEnd = 10;
    a.firstStaff = 100;
    a.duration = 40000;
    Edit e;
    auto plan = arrange(a, e);
    CHECK(plan.soundAt(1999) == -1 && plan.soundAt(2000) == 0 && plan.soundAt(42000) == -1);
    e.audioPath = "x.wav";
    e.audioStart = 2345;
    e.audioEnd = 43345;
    plan = arrange(a, e);
    CHECK(plan.duration == 43000 && plan.soundAt(2000) == 2345 && plan.videoAt(2345) == 2000);
    e.audioStart = -250;
    e.audioEnd = 30000;
    plan = arrange(a, e);
    CHECK(plan.duration == 42000 && plan.soundAt(2249) == -1 && plan.soundAt(2250) == 0 &&
          plan.soundAt(32250) == -1);
}

static void checkThumbnail() {
    QTemporaryDir dir;
    const auto write = [&](const QString &name, const QByteArray &text) {
        QFile f(dir.filePath(name));
        CHECK(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
        return f.fileName();
    };
    // Six systems on one page. The third to the sixth have the most notes; one of
    // them is placed by a matrix, as some versions write it.
    QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 1200'>"
                     "<rect width='1000' height='1200' fill='white'/>";
    QByteArray elements, events;
    for (int i = 0; i < 6; ++i) {
        const int y = 100 + i * 180;
        for (int k = 0; k < 5; ++k)
            svg += QString("<polyline class='StaffLines' fill='none' stroke='#000' stroke-width='2' "
                           "points='100,%1 900,%1'/>")
                       .arg(y + k * 10)
                       .toUtf8();
        for (int k = 0; k < (i < 2 ? 1 : i + 2); ++k) {
            const int x = 150 + k * 60;
            svg += i == 4 ? QString("<path class='Note' transform='matrix(1,0,0,1,%1,%2)' "
                                    "d='M0,0 l12,0 l0,10 l-12,0 z'/>")
                                .arg(x)
                                .arg(y + 10)
                                .toUtf8()
                          : QString("<path class='Note' d='M%1,%2 l12,0 l0,10 l-12,0 z'/>")
                                .arg(x)
                                .arg(y + 10)
                                .toUtf8();
        }
        elements +=
            QString("<element id='%1' x='100' y='%2' sx='800' sy='40' page='0'/>").arg(i).arg(y).toUtf8();
        events += QString("<event elid='%1' position='%2'/>").arg(i).arg(i * 1000).toUtf8();
    }
    auto a = std::make_shared<Assets>();
    readPages(*a, {write("p.svg", svg + "</svg>")},
              write("p.mpos", "<score><elements>" + elements + "</elements><events>" + events +
                                  "</events></score>"));
    CHECK(a->systems.size() == 6);
    CHECK(a->systems[0].density == 4 && a->systems[2].density == 16 && a->systems[4].density == 24);
    CHECK(busiest(*a) == 2 && busiest(*a, 1) == 5 && busiest(*a, 9) == 0);

    Thumbnail thumbnail(a);
    Cover cover;
    cover.title = "タイトル";
    const auto difference = [](const QImage &x, const QImage &y, QRect area) {
        qint64 sum = 0;
        for (int v = area.top(); v <= area.bottom(); v += 4)
            for (int u = area.left(); u <= area.right(); u += 4)
                sum += qAbs(qGray(x.pixel(u, v)) - qGray(y.pixel(u, v)));
        return sum;
    };
    CHECK(QFontDatabase::families().contains(japaneseFont)); // comes with the program
    const auto plain = thumbnail.draw(cover);
    for (auto font : {&Cover::japanese, &Cover::latin}) {
        auto other = cover;
        other.*font = "Arial";
        CHECK((thumbnail.draw(other) == plain) == (font == &Cover::latin)); // the title is Japanese
    }
    CHECK(plain.size() == QSize(1280, 720));
    cover.first = 2;
    CHECK(thumbnail.draw(cover) == plain); // the automatic choice
    cover.first = 0;
    CHECK(thumbnail.draw(cover) != plain);
    cover.first = -1;
    // The title is at the top left, and at the bottom left beside a character.
    auto none = cover;
    none.title.clear();
    const QRect upper(40, 30, 700, 160), lower(40, 540, 500, 160);
    CHECK(difference(plain, thumbnail.draw(none), upper) > 0);
    CHECK(difference(plain, thumbnail.draw(none), lower) == 0);
    QImage person(400, 900, QImage::Format_ARGB32);
    person.fill(Qt::transparent);
    for (int y = 100; y < 800; ++y)
        for (int x = 100; x < 300; ++x)
            person.setPixelColor(x, y, Qt::red);
    cover.figure = none.figure = dir.filePath("person.png");
    CHECK(person.save(cover.figure));
    CHECK(readFigure(cover.figure).size() == QSize(200, 700));
    const auto with = thumbnail.draw(cover);
    CHECK(difference(with, thumbnail.draw(none), upper) == 0);
    CHECK(difference(with, thumbnail.draw(none), lower) > 0);
    const auto red = with.pixelColor(1280 * 63 / 100, 200);
    CHECK(red.red() > 200 && red.green() < 60); // right of the centre
    person.fill(Qt::transparent);
    CHECK(person.save(dir.filePath("empty.png")));
    for (QString bad : {"empty.png", "missing.png"}) {
        bool refused = false;
        try {
            readFigure(dir.filePath(bad));
        } catch (const QString &) {
            refused = true;
        }
        CHECK(refused);
    }
    // An image as the background: light text on dark ones and the other way round.
    for (bool dark : {true, false}) {
        QImage paper(300, 300, QImage::Format_RGB32);
        paper.fill(dark ? QColor(20, 30, 60) : QColor(230, 220, 200));
        Cover own;
        own.title = "タイトル";
        own.picture = dir.filePath("paper.png");
        CHECK(paper.save(own.picture));
        Thumbnail fresh(a);
        const auto shown = fresh.draw(own);
        own.title.clear();
        const auto without = fresh.draw(own);
        qint64 lighter = 0;
        for (int y = 40; y < 190; y += 3)
            for (int x = 60; x < 600; x += 3)
                lighter += qGray(shown.pixel(x, y)) - qGray(without.pixel(x, y));
        CHECK(dark ? lighter > 0 : lighter < 0);
        own.picture.clear();
        CHECK(fresh.draw(own) != without); // back to the colours
    }
    for (const auto &mesh : meshes()) {
        const auto image = mesh.draw(QSize(64, 36));
        CHECK(image.pixel(0, 0) != image.pixel(63, 35));
    }

    const auto credits = [&](const QByteArray &head) {
        return readCredits(
            write("c.musicxml", "<score-partwise>" + head + "<part-list/><part/></score-partwise>"));
    };
    const auto real = credits("<work><work-title>曲 A</work-title></work><identification><creator "
                              "type='composer'>作者</creator></identification>");
    CHECK(real.title == "曲 A" && real.composer == "作者");
    CHECK(credits("<work><work-title>タイトル</work-title></work>").title.isEmpty());
}

static void checkGallery() {
    QTemporaryDir dir;
    Gallery::folder = dir.filePath("own"); // not the folder of the user
    const auto refused = [](auto action) {
        try {
            action();
        } catch (const QString &) {
            return true;
        }
        return false;
    };
    const auto stock = Gallery::files(Gallery::Transitions);
    CHECK(stock.size() == 16 && Gallery::files(Gallery::Backgrounds).isEmpty());
    for (const auto &file : stock) {
        const auto mask = readMask(file);
        CHECK(mask.size() == QSize(1280, 720) && !Gallery::added(file));
        CHECK(Gallery::name(file) != QFileInfo(file).completeBaseName());
        // Black and white parts, and as much of the one as of the other.
        qint64 sum = 0;
        int low = 255, high = 0;
        for (int y = 0; y < 720; ++y)
            for (int x = 0; x < 1280; ++x) {
                const int value = mask.constScanLine(y)[x];
                sum += value;
                low = qMin(low, value);
                high = qMax(high, value);
            }
        CHECK(low < 4 && high > 251 && qAbs(sum / (1280. * 720) - 127.5) < 16);
    }
    const auto paint = [&](const QString &name, QSize size, QColor colour) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(colour);
        const auto file = dir.filePath(name);
        CHECK(image.save(file));
        return file;
    };
    // Adding copies the image. The same one is not added twice, another one gets a new name.
    const auto first = Gallery::add(Gallery::Transitions, paint("模様 1.png", {40, 20}, Qt::black));
    CHECK(Gallery::added(first) && Gallery::name(first) == "模様 1");
    CHECK(Gallery::files(Gallery::Transitions) == stock + QStringList{first});
    CHECK(Gallery::add(Gallery::Transitions, dir.filePath("模様 1.png")) == first);
    CHECK(Gallery::add(Gallery::Transitions, first) == first);
    CHECK(Gallery::add(Gallery::Transitions, stock[3]) == stock[3]);
    const auto second = Gallery::add(Gallery::Transitions, paint("模様 1.png", {40, 20}, Qt::white));
    CHECK(QFileInfo(second).fileName() == "模様 1 (2).png");
    const auto third = Gallery::add(Gallery::Transitions, paint("brush.png", {40, 20}, Qt::white));
    CHECK(QFileInfo(third).fileName() == "brush (2).png"); // brush.png comes with the program
    const auto large = Gallery::add(Gallery::Backgrounds, paint("大.JPG", {4000, 1000}, Qt::blue));
    CHECK(QImage(large).size() == QSize(1920, 480));
    CHECK(readBackground(large).size() == Thumbnail::size);
    QFile text(dir.filePath("text.png"));
    CHECK(text.open(QIODevice::WriteOnly) && text.write("no image") > 0);
    text.close();
    for (auto kind : {Gallery::Transitions, Gallery::Backgrounds})
        CHECK(refused([&] { Gallery::add(kind, text.fileName()); }));
    CHECK(refused([&] { Gallery::add(Gallery::Backgrounds, dir.filePath("missing.png")); }));

    // Projects refer to them by name, wherever the program is installed.
    Assets a;
    a.source = dir.filePath("s.mscz");
    a.hash = QString(64, 'a');
    Edit e;
    const auto file = dir.filePath("p.svchan");
    for (const auto &mask : {stock[0], first, dir.filePath("elsewhere.png")}) {
        e.maskPath = mask;
        e.cover.picture = large;
        saveProject(a, e, file);
        CHECK(loadProject(file).edit == e);
        QFile saved(file);
        CHECK(saved.open(QIODevice::ReadOnly));
        const auto obj = QJsonDocument::fromJson(saved.readAll()).object();
        CHECK(obj["mask"].toString().startsWith("app:") == (mask != dir.filePath("elsewhere.png")));
        CHECK(obj["thumbnail"]["background"] == "app:大.jpg");
    }
    CHECK(Gallery::fromProject(Gallery::Transitions, "app:../../x.png") ==
          QFileInfo(first).absoluteDir().filePath("x.png"));

    // Only added images can be deleted.
    Gallery::remove(first);
    Gallery::remove(stock[0]);
    Gallery::remove(dir.filePath("模様 1.png"));
    CHECK(!QFile::exists(first) && QFile::exists(stock[0]) && QFile::exists(dir.filePath("模様 1.png")));
    Gallery::remove(first); // already gone
    Gallery::folder.clear();
}

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    try {
        checkLayout();
        checkTitle();
        checkNumbers();
        checkGroups();
        checkReset();
        checkFfmpeg();
        checkPlacing();
        checkEffects();
        checkThumbnail();
        checkGallery();
        checkAudio();
        Assets a;
        a.systems = {
            {0, {0, 200, 1000, 140}, 12}, {0, {0, 600, 1000, 140}, 12}, {1, {0, 500, 1000, 900}, 12}};
        a.firstStaff = 250;
        a.headerEnd = 100;
        a.runs = {{0, 0}, {1, 2000}, {2, 4000}, {0, 6000}};
        a.duration = 9000;
        Edit e;
        auto plan = arrange(a, e);
        CHECK(plan.intro == 2000 && plan.duration == 11000);
        CHECK(plan.scenes.size() == 3 && plan.index(1999) == -1 && plan.index(2000) == 0 &&
              plan.index(6000) == 1);
        e.groups[0] = 1;
        e.offsets[1] = 100;
        e.keys[2000] = {130, 0, 0};
        plan = arrange(a, e);
        CHECK(plan.scenes.size() == 4 && plan.index(4099) == 0 && plan.index(4100) == 1);
        CHECK(poseAt(plan, 4080).zoom > 100 && poseAt(plan, 4100).zoom == 100);
        a.headerEnd = 0;
        CHECK(arrange(a, e).intro == 0);
        a.hash = QString(64, 'a');
        a.source = a.temp.filePath("test.msczchan");
        QString file = a.temp.filePath("test.svchan");
        e.keys[4000] = {110, -3, 1};
        e.reverse = true;
        e.fade = 600;
        e.titleZoom = 80;
        e.fadeOut = false;
        e.markFirst = false;
        e.groups[5] = 4;
        e.audioPath = a.temp.filePath("演奏 音源.flac");
        e.audioStart = -250;
        e.audioEnd = 9000;
        e.maskPath = a.temp.filePath("mask.png");
        e.cover = {true, "題", "副題", "Meiryo", "Georgia", a.temp.filePath("人物.png"), 3, "", 4,
                   40,   90,   120,    -5,       7};
        QImage mask(2, 1, QImage::Format_RGB32);
        mask.setPixelColor(0, 0, Qt::black);
        mask.setPixelColor(1, 0, Qt::white);
        CHECK(mask.save(e.maskPath));
        saveProject(a, e, file);
        CHECK(loadProject(file).edit == e);
        // Projects used to have one font for all letters.
        QFile written(file);
        CHECK(written.open(QIODevice::ReadWrite));
        auto older = QJsonDocument::fromJson(written.readAll()).object();
        auto cover = older["thumbnail"].toObject();
        cover.remove("latinFont");
        older["thumbnail"] = cover;
        CHECK(written.seek(0) && written.resize(0) && written.write(QJsonDocument(older).toJson()) > 0);
        written.close();
        CHECK(loadProject(file).edit.cover.latin == "Meiryo");
        e.audioPath.clear();
        auto solid = [](QByteArray color) {
            return Page{"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 1000'><rect "
                        "width='1000' height='1000' fill='" +
                            color + "'/></svg>",
                        QRectF(0, 0, 1000, 1000)};
        };
        a.pages = {solid("black"), solid("white")};
        a.systems = {{0, {0, 0, 1000, 500}, 10}, {1, {0, 0, 1000, 500}, 10}};
        a.runs = {{0, 0}, {1, 2000}};
        e.groups.clear();
        e.keys.clear();
        e.offsets.clear();
        e.count = 1;
        Renderer renderer(a);
        auto check = [&](bool reverse) {
            e.reverse = reverse;
            auto p = arrange(a, e);
            auto before = renderer.frame(p, 1999, 320);
            auto middle = renderer.frame(p, 2300, 320);
            auto after = renderer.frame(p, 2600, 320);
            CHECK(before.pixelColor(75, 90) == Qt::black);
            CHECK(after.pixelColor(75, 90) == Qt::white);
            CHECK(middle.pixelColor(75, 90) == (reverse ? Qt::black : Qt::white));
            CHECK(middle.pixelColor(240, 90) == (reverse ? Qt::white : Qt::black));
        };
        check(false);
        check(true);

        // First and last: title 0-2000, black score 2000-4000, white-page score to 11000.
        a.pages = {solid("black"), solid("black")};
        a.headerEnd = 100;
        a.firstStaff = 250;
        e = {};
        e.count = 1;
        CHECK(e.fade == 300 && e.fadeIn && e.fadeOut);
        plan = arrange(a, e);
        Renderer edges(a);
        auto grey = [&](int ms) { return edges.frame(plan, ms, 320).pixelColor(160, 90).red(); };
        const int end = plan.duration;
        CHECK(plan.intro == 2000 && end == 11000);
        CHECK(plan.change(0).from == Change::Blank && plan.change(0).to == Change::Title);
        CHECK(plan.change(2000).from == Change::Title && plan.change(2000).to == 0);
        CHECK(!plan.change(300) && !plan.change(2300) && plan.change(4299) && !plan.change(4300));
        CHECK(plan.change(end - 1).to == Change::Blank && !plan.change(end - 301));
        CHECK(grey(0) == 255 && grey(300) < 20 && grey(end - 301) < 20 && grey(end - 1) == 255);
        CHECK(grey(end - 150) > 60 && grey(end - 150) < 200);
        e.fadeIn = e.fadeOut = false;
        plan = arrange(a, e);
        CHECK(!plan.change(0) && !plan.change(2000) && plan.change(4000) && !plan.change(end - 1));
        CHECK(grey(0) < 20 && grey(end - 1) < 20);
        e.fade = 0;
        e.fadeIn = e.fadeOut = true;
        plan = arrange(a, e);
        CHECK(!plan.change(0) && !plan.change(4000) && !plan.change(end - 1));
        e.fade = 5000; // longer than the screens
        plan = arrange(a, e);
        CHECK(plan.change(0).length == 2000 && plan.change(2000).length == 2000);
        CHECK(plan.change(4000).length == 3500 && plan.change(end - 1).start == 7500);
        if (argc > 1) {
            auto args = app.arguments();
            Data d;
            Progress job;
            if (argc == 4 && args[1] == "--import") {
                d = importFile(args[2], {args[3], {}}, job);
                plan = arrange(*d, {});
                Renderer checkRenderer(*d);
                for (const auto &s : plan.scenes) {
                    CHECK(!checkRenderer.frame(plan, plan.intro + s.ms, 640).isNull());
                }
                std::cout << "pages=" << d->pages.size() << " scenes=" << plan.scenes.size()
                          << " audioMs=" << d->duration << " basic=" << d->basicAudio
                          << " titleMs=" << plan.intro << std::endl;
                return 0;
            }
            if (argc == 2) {
                d = std::make_shared<Assets>();
                readPages(*d, {args[1] + "-1.svg", args[1] + "-2.svg"}, args[1] + ".mpos");
                d->duration = 9000;
            } else {
                CHECK(argc == 5 || argc == 6);
                d = importFile(args[1], {args[2], args[3]}, job);
            }
            plan = arrange(*d, {});
            std::cout << d->headerEnd << " " << d->firstStaff << " " << plan.intro << " " << plan.duration
                      << " " << plan.scenes.size() << std::endl;
            Renderer r(*d);
            r.frame(plan, 1000, 960).save("out/title.png");
            r.frame(plan, 2500, 960).save("out/score.png");
            if (argc == 6) {
                Edit test;
                test.count = 1;
                test.fps = 60;
                test.fade = 900;
                test.maskPath = args[5];
                plan = arrange(*d, test);
                auto files = QFileInfo(args[5]).absoluteDir();
                int total = 0;
                for (auto path : files.entryList({"*.jpg", "*.png"}, QDir::Files)) {
                    CHECK(!readMask(files.filePath(path)).isNull());
                    ++total;
                }
                std::cout << "Masks: " << total << std::endl;
                r.frame(plan, 6450, 960).save("out/wipe.png");
            }
            if (argc >= 5)
                exportVideo(*d, plan, args[3], args[4], job);
        }
    } catch (QString e) {
        std::cerr << e.toStdString() << std::endl;
        return 1;
    }
    return 0;
}
