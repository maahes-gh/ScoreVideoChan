#include "highlights.h"
#include "board.h"
#include "caption.h"
#include "concerns.h"
#include "ending.h"
#include "film.h"
#include "flow.h"
#include "info.h"
#include "line.h"
#include "pace.h"
#include "passage.h"
#include "hues.h"
#include "stage.h"
#include "upright.h"
#include "updates.h"
#include "visual.h"
#include "overlay.h"
#include "tempo.h"
#include <private/qzipreader_p.h>
#include <private/qzipwriter_p.h>
#include <QFontDatabase>
#include <QGuiApplication>
#include <complex>
#include <iostream>
#include <random>
#define CHECK(x)                                                                                         \
    if (!(x))                                                                                            \
    throw QString("Failed: " #x)
static bool fails(const std::function<void()> &work) {
    try {
        work();
    } catch (const QString &message) {
        return !message.isEmpty();
    }
    return false;
}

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
    {
        // Before 4.7, MuseScore Studio used coarser units for its pages than for the positions.
        auto older = mpos;
        older.replace("x='200' y='800' sx='1600' sy='80'",
                      "x='666.666667' y='2666.666667' sx='5333.333333' sy='266.666667'");
        older.replace("x='200' y='1400' sx='1600' sy='80'",
                      "x='666.666667' y='4666.666667' sx='5333.333333' sy='266.666667'");
        Assets old;
        readPages(old, {write("p.svg", svg)}, write("old.mpos", older));
        CHECK(a.unit == 1 && old.unit < 1 && old.systems.size() == a.systems.size());
        CHECK(qAbs(old.firstStaff - a.firstStaff) < .01);
        for (int i = 0; i < a.systems.size(); ++i) {
            const auto one = a.systems[i].bounds, two = old.systems[i].bounds;
            // Two dots of the picture that finds the borders, at most.
            CHECK(qAbs(one.top() - two.top()) < 4 && qAbs(one.height() - two.height()) < 4);
            CHECK(qAbs(one.left() - two.left()) < 4 && qAbs(one.width() - two.width()) < 4);
            CHECK(qAbs(a.systems[i].space - old.systems[i].space) < .01);
        }
    }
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

// Parts of the piece with a template of their own
static void addSystems(Assets &a, int count, int each) {
    Page page;
    page.box = {0, 0, 1000, count * 300.};
    page.svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 %1'>")
                   .arg(count * 300)
                   .toUtf8();
    for (int i = 0; i < count; ++i) {
        page.svg += QString("<rect x='%1' y='%2' width='300' height='120' fill='black'/>")
                        .arg(i * 90)
                        .arg(i * 300 + 40)
                        .toUtf8();
        a.systems.append(System{0, {0, i * 300., 1000, 200}, 10, i * 4 + 1});
        a.runs.append(Run{i, i * each});
        a.beats.append(i * each);
        a.notes.append({i * each + 200, i * each + each / 2, 40 + i * 5, 100, i % 2});
    }
    page.svg += "</svg>";
    a.pages = {page};
    a.duration = count * each;
}

static void checkActs() {
    Assets a;
    addSystems(a, 8, 1000);
    Edit e;
    e.count = 1;
    e.intro = 1000;
    e.margin = 10;
    e.opening.design = 1;
    const auto starts = [&](const Edit &edit) {
        QList<std::array<int, 3>> all; // the first system, the time and the part
        for (const auto &s : arrange(a, edit).scenes)
            all.append({s.first, s.ms, s.act});
        return all;
    };
    CHECK(starts(e).size() == 8 && arrange(a, e).acts() == 1);

    // In the middle of a system, which both parts show then
    auto two = divided(a, e, 3500);
    CHECK(two.acts.size() == 1 && two.acts[0].ms == 3500 && Appearance(two.acts[0]) == Appearance(e));
    two.acts[0].margin = 20;
    CHECK((starts(two).mid(2, 4) ==
           QList<std::array<int, 3>>{{2, 2000, 0}, {3, 3000, 0}, {3, 3500, 1}, {4, 4000, 1}}));
    const auto plan = arrange(a, two);
    CHECK(plan.acts() == 2 && plan.act(0) == 0 && plan.act(4499) == 0 && plan.act(4500) == 1);
    CHECK(plan.actStart(1) == 4500 && plan.actEnd(0) == 4500 && plan.actEnd(1) == plan.musicEnd());
    // Where a system begins, and a moment before it: no flash of the system in front of it
    for (int ms : {4000, 3960})
        CHECK(
            (starts(divided(a, e, ms)).mid(3, 2) == QList<std::array<int, 3>>{{3, 3000, 0}, {4, ms, 1}}));
    // Too close to an end or to another part
    for (int ms : {-5, 0, 499, 7501, 8000, 9000})
        CHECK(divided(a, e, ms) == e);
    for (int ms : {3001, 3500, 3999})
        CHECK(divided(a, two, ms) == two);
    CHECK(united(a, two, 1, false) == e && united(a, two, 0, false) == two &&
          united(a, two, 2, false) == two);
    CHECK(united(a, two, 1, true).margin == 20 && united(a, two, 1, true).acts.isEmpty());

    // One part at a time
    auto part = partOf(two, 1);
    CHECK(part.margin == 20 && part.acts.isEmpty() && part.intro == 1000);
    part.margin = 30;
    part.intro = 1500;
    part.piano.midi = "a.mid";
    part.piano.shift = 40;
    part.piano.on = true;
    const auto changed = withPart(two, 1, part);
    CHECK(changed.margin == 10 && changed.look(1).margin == 30 && changed.intro == 1500);
    CHECK(changed.piano.midi == "a.mid" && changed.piano.shift == 40 && !changed.piano.on);
    CHECK(withPart(two, 0, partOf(two, 0)) == two && withPart(two, 1, partOf(two, 1)) == two);

    // The way into a part
    const auto change = plan.change(4500);
    CHECK(change && plan.crosses(change) && change.length == 500 && change.from == 3 && change.to == 4);
    CHECK(arrange(a, divided(a, e, 4000)).change(5000).length == 900); // its first screen lasts longer
    CHECK(!plan.crosses(plan.change(3000)) && plan.change(3000).length == 300);
    auto own = two;
    own.acts[0].own = true;
    own.acts[0].entrance.fade = 400;
    own.acts[0].entrance.travel = 2;
    CHECK(arrange(a, own).change(4500).length == 400 && arrange(a, own).way(change).travel == 2);
    own.acts[0].own = false;
    own.acts[0].fade = 0; // a cut stays a cut
    CHECK(!arrange(a, own).change(4600));

    // What was done by hand belongs to the systems, whatever part they are in.
    auto hand = e;
    hand.groups[4] = 2;
    hand.poses[4] = {150, 0, 0};
    hand.offsets[6] = 200;
    const auto look = [] {
        Appearance other;
        other.margin = 50;
        other.count = 1;
        return other;
    }();
    const auto ranged = dressed(a, hand, 3000, 5000, look);
    CHECK(ranged.acts.size() == 2 && ranged.acts[0].ms == 3000 && ranged.acts[1].ms == 5000);
    CHECK(ranged.look(1).margin == 50 && ranged.look(2).margin == 10 && ranged.margin == 10);
    CHECK(ranged.look(1).poses == hand.poses && ranged.look(2).offsets == hand.offsets);
    CHECK(united(a, united(a, ranged, 2, false), 1, false) == hand);
    CHECK(dressed(a, hand, 0, 8000, look).acts.isEmpty() && dressed(a, hand, 0, 8000, look).margin == 50);
    CHECK(dressed(a, hand, 6000, 8000, look).acts.size() == 1);

    // A template for the whole piece leaves the other parts alone.
    Edit pale;
    pale.margin = 99;
    CHECK(restyled(two, pale).acts == two.acts && restyled(two, pale).margin == 99);

    // Out of order, twice at one time, and behind the end
    auto messy = e;
    for (const auto &[ms, margin] :
         {std::pair{6000, 60}, {2000, 21}, {2000, 22}, {2300, 23}, {7800, 70}, {100, 11}}) {
        Act act;
        act.ms = ms;
        act.margin = margin;
        messy.acts.append(act);
    }
    tidyActs(messy, a.duration);
    CHECK(messy.margin == 11 && messy.acts.size() == 2 && messy.acts[0].margin == 23 &&
          messy.acts[0].ms == 2300 && messy.acts[1].ms == 6000);

    // Files
    const QDir dir(QDir::tempPath());
    CHECK(!encodeEdit(e, dir).contains("acts"));
    auto stored = ranged;
    stored.acts[0].backdrop.mesh = 12;
    stored.acts[0].piano.on = true;
    stored.acts[1].own = true;
    stored.acts[1].entrance = {1200, {}, true, 3, Crossing::Gentle, 1};
    stored.acts[1].origin = "preset/standard";
    const auto text = encodeEdit(stored, dir);
    CHECK(decodeEdit(text, dir) == stored);
    for (const auto &[key, value] :
         {std::pair<QString, QJsonValue>{"ms", -1}, {"margin", 9999}, {"ms", "x"}}) {
        auto broken = text;
        auto acts = broken["acts"].toArray();
        auto first = acts[0].toObject();
        first[key] = value;
        acts[0] = first;
        broken["acts"] = acts;
        CHECK(fails([&] { decodeEdit(broken, dir); }));
    }

    // Any order of changes gives what a plain list of half seconds gives. The margin tells the look.
    std::mt19937 dice(8);
    const auto roll = [&](int below) { return int(dice() % unsigned(below)); };
    for (int round = 0; round < 60; ++round) {
        auto now = e;
        QList<int> model(16, 10), cuts;
        for (int step = 0; step < 12; ++step) {
            const int kind = roll(3), margin = 11 + roll(200);
            if (kind == 0) {
                const int from = roll(16), to = from + 1 + roll(16 - from);
                Appearance other = now;
                other.margin = margin;
                now = dressed(a, now, from * 500, to * 500, other);
                std::fill(model.begin() + from, model.begin() + to, margin);
                cuts.removeIf([&](int cut) { return cut >= from && cut <= to; });
                for (int cut : {from, to})
                    if (cut > 0 && cut < 16)
                        cuts.append(cut);
            } else if (kind == 1) {
                const int at = 1 + roll(15);
                now = divided(a, now, at * 500);
                if (!cuts.contains(at))
                    cuts.append(at);
            } else if (!cuts.isEmpty()) {
                const int act = 1 + roll(int(cuts.size()));
                const bool later = roll(2);
                now = united(a, now, act, later);
                const int from = act > 1 ? cuts[act - 2] : 0, cut = cuts[act - 1],
                          to = act < cuts.size() ? cuts[act] : 16;
                const int stays = later ? model[cut] : model[cut - 1];
                std::fill(model.begin() + from, model.begin() + to, stays);
                cuts.removeAt(act - 1);
            }
            std::ranges::sort(cuts);
            const auto made = arrange(a, now);
            CHECK(made.edit == now && made.acts() == cuts.size() + 1);
            for (int i = 0; i < 16; ++i)
                CHECK(made.edit.look(made.act(made.intro + i * 500 + 20)).margin == model[i]);
            for (int i = 1; i < made.scenes.size(); ++i)
                CHECK(made.scenes[i].ms > made.scenes[i - 1].ms &&
                      made.scenes[i].act - made.scenes[i - 1].act <= 1 &&
                      made.scenes[i].act >= made.scenes[i - 1].act);
        }
    }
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

    Thumbnail thumbnail(*a);
    Cover cover;
    cover.title = "タイトル";
    const auto difference = [](const QImage &x, const QImage &y, QRect area) {
        qint64 sum = 0;
        for (int v = area.top(); v <= area.bottom(); v += 4)
            for (int u = area.left(); u <= area.right(); u += 4)
                sum += qAbs(qGray(x.pixel(u, v)) - qGray(y.pixel(u, v)));
        return sum;
    };
    for (const auto &preset : Templates::presets(Templates::Thumbnails)) // they come with the program
        for (const auto &font : {japaneseFont, preset.edit.cover.japanese, preset.edit.cover.latin})
            CHECK(font.isEmpty() || QFontDatabase::families().contains(font));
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
    // The notes can be level, and they can disappear.
    auto level = cover, bare = cover;
    level.tilt = 0;
    bare.strength = 0;
    CHECK(thumbnail.draw(level) != plain);
    const auto calm = thumbnail.draw(bare);
    bare.first = 0;
    bare.tilt = 0;
    CHECK(calm != plain && thumbnail.draw(bare) == calm);
    CHECK(thumbnail.draw(cover) == plain);
    // The title is at the upper left, or at the lower left if that is chosen. A
    // character changes nothing about it.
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
    CHECK(difference(with, thumbnail.draw(none), upper) > 0);
    CHECK(difference(with, thumbnail.draw(none), lower) == 0);
    cover.low = none.low = true;
    const auto below = thumbnail.draw(cover);
    CHECK(difference(below, thumbnail.draw(none), upper) == 0);
    CHECK(difference(below, thumbnail.draw(none), lower) > 0);
    cover.low = none.low = false;
    const auto red = with.pixelColor(1280 * Thumbnail::figureCentre / 100, 200);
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
    // Each text and the character can be moved and resized without the others.
    cover.subtitle = none.subtitle = "作曲者";
    cover.first = none.first = 2;
    constexpr int automatic = Cover::automatic;
    const auto spots = [&](const Cover &c) {
        thumbnail.draw(c);
        return thumbnail.spots();
    };
    const auto near = [](const QRectF &x, const QRectF &y) {
        return qAbs(x.left() - y.left()) < 1 && qAbs(x.top() - y.top()) < 1 &&
               qAbs(x.width() - y.width()) < 1 && qAbs(x.height() - y.height()) < 1;
    };
    for (auto [beside, low] : {std::pair{false, false}, {true, false}, {true, true}}) {
        auto usual = cover;
        usual.low = low;
        if (!beside)
            usual.figure.clear();
        const auto before = spots(usual);
        const auto &title = before[Thumbnail::Title].area, &subtitle = before[Thumbnail::Subtitle].area;
        CHECK(before[Thumbnail::Figure].area.isNull() == !beside);
        // Both begin at exactly the same place, whatever their size.
        constexpr double margin = Thumbnail::margin;
        CHECK(title.left() == margin && subtitle.left() == margin && title.bottom() < subtitle.top());
        CHECK(low ? qAbs(subtitle.bottom() - (720 - margin)) < .01 : title.top() == margin);
        for (auto [part, pose] :
             {std::pair<Thumbnail::Part, Pose Cover::*>{Thumbnail::Title, &Cover::titlePose},
              {Thumbnail::Subtitle, &Cover::subtitlePose},
              {Thumbnail::Figure, &Cover::figurePose}}) {
            const bool figure = part == Thumbnail::Figure;
            if (figure && !beside)
                continue;
            const auto &old = before[part].area;
            auto other = usual;
            other.*pose = {100, figure ? 20 : 200, figure ? -30 : 300};
            const auto moved = spots(other);
            for (int i = 0; i < Thumbnail::Parts; ++i)
                CHECK(near(moved[i].area, i != part ? before[i].area
                                          : figure  ? old.translated(1280 * .2, 720 * -.3)
                                                    : QRectF({1280 * .2, 720 * .3}, old.size())));
            other.*pose = {50, figure ? 0 : automatic, figure ? 0 : automatic};
            const auto small = spots(other);
            CHECK(qAbs(small[part].area.width() / old.width() - .5) < .03 && small[part].zoom == 50);
            for (int i = 0; i < Thumbnail::Parts; ++i)
                CHECK(i == part || small[i].area.size() == before[i].area.size());
        }
    }
    // Texts that were moved stay, whatever happens to the other text and the character.
    {
        auto moved = cover;
        moved.titlePose = {100, 100, 400};
        moved.subtitlePose = {100, 300, 700};
        const auto before = spots(moved);
        moved.titlePose.zoom = 200;
        CHECK(near(spots(moved)[Thumbnail::Subtitle].area, before[Thumbnail::Subtitle].area));
        moved.figure.clear();
        for (auto part : {Thumbnail::Title, Thumbnail::Subtitle})
            CHECK(spots(moved)[part].area.topLeft() == before[part].area.topLeft());
        // They never leave the picture.
        for (int zoom : {100, 300}) {
            moved.titlePose = moved.subtitlePose = {zoom, 1000, 1000};
            for (auto part : {Thumbnail::Title, Thumbnail::Subtitle}) {
                const auto area = spots(moved)[part].area;
                CHECK(!area.isEmpty() && QRectF(-.1, -.1, 1280.2, 720.2).contains(area));
            }
        }
    }
    // The side that a text is aligned to stays where it is, also with two lines.
    for (int align : {Cover::Left, Cover::Centre, Cover::Right}) {
        auto aligned = cover;
        aligned.titleAlign = align;
        aligned.titlePose = {60, 500, 200};
        const auto at = [&](const QString &title) {
            aligned.title = title;
            const auto area = spots(aligned)[Thumbnail::Title].area;
            return area.left() + area.width() * align / 2;
        };
        for (QString text : {"題", "少し長い題名", "Jig", "Waltz, op. 64"})
            CHECK(qAbs(at(text) - 640) < .01);
    }
    // The ink begins at the edge of the area, for wide and for narrow letters.
    for (QString text : {"「題」", "Jig", "一二三"}) {
        auto shown = cover;
        shown.figure.clear();
        shown.subtitle.clear();
        shown.title = text;
        shown.titlePose = {200, 100, 100};
        shown.mesh = 31; // white paper
        shown.blur = 100;
        const auto image = thumbnail.draw(shown);
        const auto area = thumbnail.spots()[Thumbnail::Title].area;
        int first = image.width();
        for (int y = int(area.top()); y < area.bottom(); ++y)
            for (int x = 0; x < first; ++x)
                if (qGray(image.pixel(x, y)) < 100)
                    first = x;
        CHECK(qAbs(first - area.left()) < 4);
    }
    // A text that had to shrink tells its real size.
    {
        auto wide = cover;
        wide.title = QString("題名").repeated(8);
        const auto spot = spots(wide)[Thumbnail::Title];
        CHECK(spot.zoom >= 60 && spot.zoom < 100);
        wide.titlePose.zoom = spot.zoom;
        CHECK(qAbs(spots(wide)[Thumbnail::Title].area.width() / spot.area.width() - 1) < .04);
    }
    // The letters are where the area says, and nowhere else.
    {
        auto moved = cover, empty = none;
        moved.figure.clear();
        moved.subtitle.clear();
        moved.titlePose = {80, 400, 500};
        empty = moved;
        empty.title.clear();
        const auto shown = thumbnail.draw(moved);
        const auto area = thumbnail.spots()[Thumbnail::Title].area.toRect();
        const auto without = thumbnail.draw(empty);
        CHECK(thumbnail.spots()[Thumbnail::Title].area.isEmpty());
        CHECK(difference(shown, without, area) > 1000 &&
              difference(shown, without, QRect(0, 0, 100, 60)) < 200); // of 375 dots
    }
    // Even the smallest size shows long texts.
    cover.title = QString("長い題名").repeated(80);
    cover.titlePose.zoom = cover.subtitlePose.zoom = textZoom.low;
    CHECK(!spots(cover)[Thumbnail::Title].area.isEmpty() &&
          !spots(cover)[Thumbnail::Subtitle].area.isEmpty());
    // An image as the background: light text on dark ones and the other way round.
    for (bool dark : {true, false}) {
        QImage paper(300, 300, QImage::Format_RGB32);
        paper.fill(dark ? QColor(20, 30, 60) : QColor(230, 220, 200));
        Cover own;
        own.title = "タイトル";
        own.picture = dir.filePath("paper.png");
        CHECK(paper.save(own.picture));
        Thumbnail fresh(*a);
        const auto shown = fresh.draw(own);
        own.title.clear();
        const auto without = fresh.draw(own);
        int letters = 0; // clearly lighter or darker
        for (int y = 40; y < 190; y += 3)
            for (int x = 60; x < 600; x += 3)
                if (const int more = qGray(shown.pixel(x, y)) - qGray(without.pixel(x, y));
                    dark ? more > 90 : more < -90)
                    ++letters;
        CHECK(letters > 300);
        own.picture.clear();
        CHECK(fresh.draw(own) != without); // back to the colours
    }
    // Every background differs from the others, and dark ones are dark.
    QSet<QByteArray> pictures;
    for (const auto &mesh : meshes()) {
        const auto image = mesh.draw(QSize(64, 36));
        pictures.insert(
            QByteArray(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes()));
        const auto light =
            tintOf(image.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixelColor(0, 0))
                .light;
        CHECK(mesh.dark ? light < .62 : light > .75);
    }
    CHECK(pictures.size() == meshes().size());
    CHECK(QString(meshes()[Cover{}.mesh].inEnglish) == "Morning sky");

    const auto credits = [&](const QByteArray &head) {
        return readCredits(
            write("c.musicxml", "<score-partwise>" + head + "<part-list/><part/></score-partwise>"));
    };
    const auto real = credits("<work><work-title>曲 A</work-title></work><identification><creator "
                              "type='composer'>作者</creator></identification>");
    CHECK(real.title == "曲 A" && real.composer == "作者");
    CHECK(credits("<work><work-title>タイトル</work-title></work>").title.isEmpty());
}

// Colours that go with a character, its shadow and its fade.
static void checkColours() {
    for (auto colour :
         {QColor(200, 30, 40), QColor(20, 90, 200), QColor(240, 240, 235), QColor(5, 5, 5)}) {
        const auto back = colourOf(tintOf(colour));
        CHECK(qAbs(back.red() - colour.red()) < 2 && qAbs(back.green() - colour.green()) < 2 &&
              qAbs(back.blue() - colour.blue()) < 2);
    }
    CHECK(colourOf({.5, .4, 150}).isValid()); // no screen can show this green
    const auto apart = [](double a, double b) { return std::abs(std::remainder(a - b, 360)); };
    const auto person = [](QColor colour) {
        QImage image(100, 300, QImage::Format_ARGB32_Premultiplied);
        image.fill(colour);
        QPainter(&image).fillRect(0, 0, 100, 40, QColor(255, 224, 205)); // the face does not count
        return image;
    };
    const auto hueOf = [](const Mesh &mesh, int i) { return tintOf(QColor(mesh.points[i].colour)).hue; };
    for (auto colour : {QColor(190, 25, 45), QColor(20, 60, 170), QColor(10, 110, 60)}) {
        const auto figure = person(colour);
        const double own = tintOf(colour).hue;
        const auto complement = matching(figure, Complement), split = matching(figure, SplitComplement),
                   analogous = matching(figure, Analogous);
        CHECK(!complement.dark); // these are dark characters
        CHECK(apart(hueOf(complement, 2), own) > 150);
        CHECK(apart(hueOf(split, 2), own) > 120 && apart(hueOf(split, 2), own) < 175);
        CHECK(apart(hueOf(analogous, 2), own) < 50);
    }
    CHECK(matching(person(QColor(235, 235, 240)), Complement).dark);
    CHECK(!matching(person(QColor(40, 40, 42)), Complement).dark);
    CHECK(matching({100, 100, QImage::Format_ARGB32_Premultiplied}, Complement).points.size() > 2);

    // The light is where the background is bright, and the shadow has its colour.
    QImage paper(320, 180, QImage::Format_RGB32);
    paper.fill(QColor(70, 90, 160));
    QPainter(&paper).fillRect(240, 0, 80, 60, QColor(250, 245, 230));
    const auto tone = toneOf(paper, true);
    CHECK(tone.light.x() > .7 && tone.light.y() < .4 && tone.shade != QColor(Qt::black));
    CHECK(tintOf(tone.shade).chroma > .02 && tintOf(tone.shade).light < .5);
    CHECK(tintOf(tone.ink).light > .9 && tintOf(toneOf(paper, false).ink).light < .4);

    QTemporaryDir dir;
    auto a = std::make_shared<Assets>();
    Thumbnail thumbnail(*a);
    Cover cover;
    cover.mesh = 31; // white paper
    QImage figure(300, 800, QImage::Format_ARGB32);
    figure.fill(QColor(200, 60, 60));
    cover.figure = dir.filePath("figure.png");
    CHECK(figure.save(cover.figure));
    cover.shadow = cover.fade = 0;
    const auto plain = thumbnail.draw(cover);
    const auto area = thumbnail.spots()[Thumbnail::Figure].area;
    const int x = int(area.center().x());
    CHECK(plain.pixelColor(x, 700) == plain.pixelColor(x, 200));
    cover.fade = 100;
    cover.fadeHeight = 50;
    const auto faded = thumbnail.draw(cover);
    CHECK(faded.pixelColor(x, 200) == plain.pixelColor(x, 200));
    CHECK(faded.pixelColor(x, 715).green() > 225); // nothing is left at the feet
    CHECK(faded.pixelColor(x, 560).green() > faded.pixelColor(x, 450).green());
    cover.fade = 50;
    const int half = thumbnail.draw(cover).pixelColor(x, 715).green();
    CHECK(half < faded.pixelColor(x, 715).green() && half > plain.pixelColor(x, 715).green());
    cover.fade = 0;
    cover.shadow = 100;
    cover.shadowFar = 60;
    const auto shaded = thumbnail.draw(cover);
    CHECK(shaded.pixelColor(x, 400) == plain.pixelColor(x, 400)); // behind the character only
    const auto darker = [&](int at) {
        return plain.pixelColor(at, 500).lightness() - shaded.pixelColor(at, 500).lightness();
    };
    CHECK(darker(int(area.right()) + 12) > 10 || darker(int(area.left()) - 12) > 10);
    for (int scheme : {Complement, SplitComplement, Analogous}) {
        cover.mesh = scheme;
        CHECK(thumbnail.draw(cover) != shaded && !thumbnail.matches()[size_t(-1 - scheme)].isNull());
    }
    cover.figure.clear(); // the usual background
    const auto without = thumbnail.draw(cover);
    cover.mesh = Cover{}.mesh;
    CHECK(thumbnail.draw(cover) == without && thumbnail.matches()[0].isNull());
}

static void checkGuides() {
    const QList<Guide> guides{{250}, {500}, {50, Guide::Low}, {950, Guide::High}};
    // The nearest side of a box that is 200 long
    CHECK(snapTo(guides, 244, 200, 0, 10).at == 250 && snapTo(guides, 244, 200, 0, 10).side == 0);
    CHECK(snapTo(guides, 404, 200, 0, 10).at == 500 && snapTo(guides, 404, 200, 0, 10).side == 1);
    CHECK(snapTo(guides, 743, 200, 0, 10).at == 950 && snapTo(guides, 743, 200, 0, 10).side == 2);
    CHECK(snapTo(guides, 54, 200, 0, 10).at == 50);
    // Not the wrong side, and not from too far away
    CHECK(snapTo(guides, 945, 20, 0, 4).line == -1);
    const auto free = snapTo(guides, 300, 90, 2, 8);
    CHECK(free.line == -1 && free.side == 2 && free.at == 390);
    CHECK(snapTo(guides, 250, 100, 0, -1).line == -1); // switched off
    // The present side wins if two are equally near.
    CHECK(snapTo({{100}, {200}}, 103, 100, 2, 10).side == 2);
    CHECK(snapTo({{100}, {200}}, 103, 100, 0, 10).side == 0);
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
    CHECK(stock.size() == 36 && Gallery::files(Gallery::Backgrounds).isEmpty());
    CHECK(!Gallery::added("mesh/9")); // neither this folder nor the own one exists
    CHECK(Gallery::toProject(dir.filePath("gone/a.png")).isEmpty());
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

static void checkUpdates() {
    const auto answer = [](const QString &tag, const QString &page) {
        return QJsonDocument(QJsonObject{{"tag_name", tag}, {"html_url", page}}).toJson();
    };
    const QUrl releases(homePage + "/releases"), page(homePage + "/releases/tag/v1.10.0");
    const auto good = readRelease(answer("v1.10.0", page.toString()));
    CHECK(good && good->version.toString() == "1.10.0" && good->page == page);
    CHECK(good->version > QVersionNumber(1, 9, 3));
    CHECK(readRelease(answer("0.2", {}))->page == releases);
    // Only pages of this program are opened.
    for (const QString other : {"https://example.com/releases/tag/v2", "file:///C:/x.exe",
                                "https://github.com/maahes-gh/ScoreVideoChan.example/releases/"})
        CHECK(readRelease(answer("v2.0", other))->page == releases);
    for (const QString tag : {"", "v", "latest", "v2.0-beta", "vv2"})
        CHECK(!readRelease(answer(tag, homePage)));
    for (const QByteArray broken : {"", "[]", "{", "<html>", "{\"message\":\"Not Found\"}"})
        CHECK(!readRelease(broken));
}

static void checkTemplates() {
    QTemporaryDir dir;
    Gallery::folder = dir.filePath("own"); // not the folder of the user
    using Templates::Thumbnails, Templates::Uprights, Templates::Video;
    const auto named = [](Templates::Kind kind) {
        QMap<QString, Edit> result;
        for (const auto &look : Templates::own(kind))
            result[look.name] = Templates::only(kind, look.edit); // without its origin
        return result;
    };
    CHECK(Templates::own(Video).isEmpty() && Templates::own(Thumbnails).isEmpty());
    // One piece with its own edits, and settings that can be used for others.
    Edit piece;
    piece.boundary = 20;
    piece.groups[2] = 1;
    piece.offsets[3] = 100;
    piece.poses[4] = {120, 1, 2};
    piece.keys[5000] = {130, 3, 4};
    piece.audioPath = dir.filePath("a.flac");
    piece.audioStart = 10;
    piece.audioEnd = 9000;
    piece.cover.named = true;
    piece.cover.title = "曲";
    piece.cover.subtitle = "人";
    piece.cover.first = 3;
    piece.cover.blur = 20;
    Edit look;
    look.titleZoom = 150;
    look.fade = 700;
    look.maskPath = Gallery::files(Gallery::Transitions)[2];
    look.base = {90, 1, 2};
    look.fps = 60;
    look.markFirst = look.fadeOut = false;
    look.backdrop = {4, {}, 10, 90, Backdrop::Black};
    look.piano.on = true;
    look.piano.smoke = 5;
    piece.piano.midi = dir.filePath("a.mid");
    piece.piano.shift = 40;
    // The defaults change nothing that belongs to the piece, and neither its thumbnail.
    CHECK(restyled(piece, {}) == piece);
    auto both = restyled(piece, look);
    CHECK(both.titleZoom == 150 && both.fade == 700 && both.maskPath == look.maskPath && both.fps == 30);
    CHECK(both.cover == piece.cover && restyled(both, {}) == piece);
    CHECK(both.backdrop == look.backdrop && both.piano.on && both.piano.smoke == 5 &&
          both.piano.midi == piece.piano.midi && both.piano.shift == 40);

    // A thumbnail keeps its texts, its place in the score, and its character
    // unless the template brings one.
    piece.cover.figure = dir.filePath("人物.png");
    piece.cover.figurePose = {150, 5, 5};
    both.cover = piece.cover;
    Cover style;
    style.mesh = 3;
    style.titlePose = {130, 5, 6};
    auto styled = restyled(piece.cover, style);
    CHECK(styled.title == "曲" && styled.first == 3 && styled.mesh == 3 && styled.blur == 60);
    CHECK(styled.titlePose == style.titlePose && styled.figure == piece.cover.figure &&
          styled.figurePose == piece.cover.figurePose);
    style.figure = dir.filePath("別.png");
    styled = restyled(piece.cover, style);
    CHECK(styled.figure == style.figure && styled.figurePose == Pose{});

    look.fps = 30; // belongs to the export
    // Both kinds are stored on their own, also under the same name.
    Templates::save(Video, "いつもの", both);
    Templates::save(Video, "B \"/:*", {});
    CHECK(named(Video) == (QMap<QString, Edit>{{"いつもの", look}, {"B \"/:*", {}}}));
    CHECK(Templates::own(Thumbnails).isEmpty());
    Edit drawn;
    drawn.cover = styled;
    drawn.fade = 1;
    Templates::save(Thumbnails, "いつもの", drawn);
    Edit stored;
    stored.cover = style;
    CHECK(named(Thumbnails) == (QMap<QString, Edit>{{"いつもの", stored}}));
    CHECK(named(Video).size() == 2 && named(Video)["いつもの"] == look);
    look.titleZoom = 80;
    Templates::save(Video, "いつもの", look);
    CHECK(named(Video)["いつもの"] == look && named(Video).size() == 2);

    // Presets: usable, different from each other, the first one is the usual look.
    for (auto kind : Templates::kinds) {
        const auto presets = Templates::presets(kind);
        CHECK(presets.size() == (kind == Uprights ? 27
                                 : kind == Video  ? 172
                                                  : 152) &&
              Templates::only(kind, presets.first().edit) == Edit{});
        for (const auto &preset : presets) {
            CHECK(preset.preset && !preset.about.isEmpty() && !preset.group.isEmpty());
            CHECK(preset.edit.maskPath.isEmpty() || !readMask(preset.edit.maskPath).isNull());
            CHECK(decodeEdit(encodeEdit(preset.edit, dir.path()), dir.path()) == preset.edit);
            const auto used = Templates::apply(kind, both, preset);
            CHECK(used.fps == both.fps && used.keys == both.keys && used.cover.title == "曲");
            CHECK(kind == Thumbnails || used.cover == both.cover);
            CHECK(kind == Video || used.fade == both.fade);
            CHECK(kind == Uprights || used.shorts == both.shorts);
            for (const auto &other : presets)
                CHECK((Templates::apply(kind, used, other) == used) == (other.name == preset.name));
        }
    }

    // A mood is with or without a piano, but the MIDI file belongs to the piece.
    int pianos = 0, dark = 0;
    QStringList dazzling, bare; // none of them is
    const auto simple = Templates::presets(Video).first().group;
    for (const auto &preset : Templates::presets(Video)) {
        const auto on = Templates::apply(Video, both, preset), off = Templates::apply(Video, {}, preset);
        auto expected = preset.edit.piano;
        CHECK(off.piano == expected);
        expected.midi = both.piano.midi;
        expected.shift = 40;
        CHECK(on.piano == expected);
        CHECK(on.backdrop == preset.edit.backdrop);
        pianos += off.piano.on;
        const auto &p = off.piano;
        if (p.on && std::max({p.bar, p.beam, p.sparks, p.smoke}) > 35)
            dazzling.append(preset.key);
        if (preset.group != simple && (!p.on || qMax(p.bar, p.beam) < 20))
            bare.append(preset.key); // its keys would look cut out
        const bool night = !on.backdrop.blank() && gradients()[on.backdrop.mesh].dark;
        dark += night;
        CHECK(!night || !preset.edit.flow.on || p.solid);
    }
    CHECK(pianos == 166 && dazzling.isEmpty() && bare.isEmpty() && dark == 75);
    // The notes on a thumbnail are slanted as usual, with few exceptions.
    int level = 0;
    for (const auto &preset : Templates::presets(Thumbnails)) {
        CHECK(preset.edit.cover.tilt == 0 || preset.edit.cover.tilt == Cover{}.tilt);
        level += preset.edit.cover.tilt == 0;
    }
    CHECK(Cover{}.tilt == 14 && level == 4);
    // Every group is one block in the list.
    QStringList blocks;
    for (const auto &preset : Templates::presets(Video))
        if (blocks.isEmpty() || blocks.last() != preset.group)
            blocks.append(preset.group);
    CHECK(blocks.size() == 16 && blocks.removeDuplicates() == 0);

    // The samples: each shows its own template, whatever the size.
    for (auto kind : {Video, Thumbnails}) {
        QList<QImage> samples;
        for (int i : {0, 1, 13, 47, 80, 97, 151}) {
            samples.append(Templates::sample(kind, Templates::presets(kind)[i], QSize(132, 74)));
            CHECK(samples.last().size() == QSize(132, 74));
            for (int k = 0; k + 1 < samples.size(); ++k)
                CHECK(samples[k] != samples.last());
        }
    }
    // They show the score and not the title that comes before it.
    for (auto pale : Templates::presets(Video).mid(2, 12)) {
        const auto picture = Templates::sample(Video, pale, QSize(320, 180));
        int ink = 0;
        for (int y = 20; y < 100; ++y)
            for (int x = 60; x < 260; ++x)
                ink += qGray(picture.pixel(x, y)) < 150;
        CHECK(ink > 300);
        pale.edit.opening = {};
        CHECK(Templates::sample(Video, pale, QSize(320, 180)) == picture);
    }
    CHECK(countInk(Templates::sample(Video, Templates::presets(Video)[0], QSize(640, 360)), Qt::white) <
          640 * 360 * .95); // there is a score on it
    Templates::Look lost{"", "", {}};
    lost.edit.backdrop.picture = dir.filePath("none.png");
    lost.edit.cover.picture = lost.edit.backdrop.picture;
    CHECK(fails([&] { Templates::sample(Video, lost, QSize(64, 36)); }));
    CHECK(fails([&] { Templates::sample(Thumbnails, lost, QSize(64, 36)); }));

    // Both kinds have the same moods, except for those that move.
    const auto videos = Templates::presets(Video), pictures = Templates::presets(Thumbnails);
    for (int i = 0; i < videos.size(); ++i) {
        const auto thumbnail = Templates::partner(Thumbnails, videos[i])->key;
        const auto &e = videos[i].edit;
        const bool moves = e.flow.grows || e.visual.on();
        CHECK(moves == (i >= pictures.size()) && moves == !videos[i].cover.isEmpty());
        if (moves) {
            CHECK(Templates::find(Video, thumbnail)->edit.backdrop.mesh == e.backdrop.mesh);
            CHECK(e.piano.on && e.piano.solid && !e.flow.on);
        } else {
            CHECK(videos[i].name == pictures[i].name && videos[i].key == pictures[i].key);
            CHECK(thumbnail == videos[i].key);
        }
        // Every one has a layout for Shorts.
        CHECK(Templates::partner(Uprights, videos[i])->key == videos[i].upright);
    }
    english = true; // the key does not depend on the language
    CHECK(Templates::find(Video, videos[1].key)->name == "Practice");
    english = false;
    // The defaults for new scores
    const auto one = *Templates::find(Video, "preset/japanese"), two = videos[2];
    CHECK(Templates::chosen(Video).isEmpty() && Templates::fresh() == Edit{});
    Templates::choose(Video, one.key);
    CHECK(Templates::chosen(Video) == one.key && Templates::chosen(Thumbnails).isEmpty());
    CHECK(Templates::fresh().maskPath == one.edit.maskPath &&
          Templates::fresh().cover == Templates::find(Thumbnails, one.key)->edit.cover);
    CHECK(Templates::fresh().shorts == Templates::find(Uprights, one.upright)->edit.shorts);
    Templates::choose(Thumbnails, pictures[3].key);
    CHECK(Templates::fresh().maskPath == one.edit.maskPath &&
          Templates::fresh().cover == pictures[3].edit.cover);
    CHECK(Templates::partner(Thumbnails, one)->key == pictures[3].key); // a default goes with a default
    CHECK(Templates::partner(Thumbnails, two)->key == two.key);         // and another one with its name
    Templates::choose(Video, {});
    CHECK(Templates::fresh() == Templates::apply(Thumbnails, {}, pictures[3]));
    // Own templates, which can be deleted
    Templates::choose(Video, "own/いつもの");
    Templates::choose(Thumbnails, "own/いつもの");
    CHECK(Templates::fresh().titleZoom == 80 && Templates::fresh().cover.mesh == 3);
    CHECK(Templates::partner(Thumbnails, *Templates::find(Video, "own/いつもの"))->key == "own/いつもの");
    CHECK(!Templates::partner(Thumbnails, *Templates::find(Video, "own/B \"/:*")));
    Templates::save(Thumbnails, "消す", {});
    Templates::choose(Thumbnails, "own/消す");
    Templates::remove(Thumbnails, "消す");
    CHECK(Templates::chosen(Thumbnails).isEmpty() && !Templates::find(Thumbnails, "own/消す"));
    Templates::choose(Video, {});
    // A Short keeps its texts, its part of the piece and what its card says.
    Edit upright;
    upright.shorts.named = upright.shorts.finale.named = true;
    upright.shorts.title = upright.shorts.finale.title = "題";
    upright.shorts.extent = {Extent::Bars, 2, 5};
    upright.shorts.finale.lasts = 6000;
    const auto layouts = Templates::presets(Uprights);
    for (const auto &layout : layouts) {
        const auto made = Templates::apply(Uprights, upright, layout).shorts;
        CHECK(made.title == "題" && made.extent == upright.shorts.extent);
        CHECK(made.finale.title == "題" && made.finale.lasts == 6000 && made.finale.picture);
        CHECK(made.finale.design == layout.edit.shorts.finale.design);
        CHECK(Templates::plain(Uprights, Templates::apply(Uprights, upright, layout)));
    }
    upright.shorts.corner = 77;
    CHECK(!Templates::plain(Uprights, upright));
    // Adjusted by hand or not
    CHECK(!Templates::plain(Thumbnails, both));
    auto neat = Templates::apply(Thumbnails, both, pictures[4]);
    CHECK(Templates::plain(Thumbnails, {}) && Templates::plain(Thumbnails, neat));
    neat.cover.blur = 13;
    CHECK(!Templates::plain(Thumbnails, neat));
    for (const auto &cover : Templates::formerCovers()) { // made by a template of before
        neat.cover = cover;
        CHECK(Templates::plain(Thumbnails, neat));
    }

    // One template used to be for both. The part for the thumbnail is taken over once.
    CHECK(QFile::remove(dir.filePath("own/thumbnails.json")));
    {
        Edit old = look;
        old.cover = style;
        QFile file(dir.filePath("own/templates.json"));
        CHECK(file.open(QIODevice::ReadWrite));
        auto all = QJsonDocument::fromJson(file.readAll()).object();
        all["前の"] = encodeEdit(old, dir.filePath("own"));
        CHECK(file.seek(0) && file.resize(0) && file.write(QJsonDocument(all).toJson()) > 0);
    }
    Templates::save(Video, "前の", look); // must not lose the thumbnail
    CHECK(named(Video)["前の"] == look && named(Thumbnails) == (QMap<QString, Edit>{{"前の", stored}}));
    Templates::remove(Thumbnails, "前の");
    CHECK(Templates::own(Thumbnails).isEmpty() && Templates::contains(Video, "前の"));
    Templates::remove(Video, "前の");
    // One that cannot be understood is left out, but it stays in the file.
    const auto path = dir.filePath("own/templates.json");
    const auto contents = [&] {
        QFile file(path);
        CHECK(file.open(QIODevice::ReadOnly));
        return file.readAll();
    };
    const auto replace = [&](const QByteArray &bytes) {
        QFile file(path);
        CHECK(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size());
    };
    auto obj = QJsonDocument::fromJson(contents()).object();
    obj["newer"] = QJsonObject{{"schemaVersion", 99}};
    replace(QJsonDocument(obj).toJson());
    CHECK(named(Video).size() == 2);
    CHECK(Templates::contains(Video, "newer") && !Templates::contains(Video, "older"));
    Templates::remove(Video, "B \"/:*");
    CHECK(named(Video).keys() == QStringList{"いつもの"} && contents().contains("newer"));
    // A damaged file is reported and never replaced.
    replace("{damaged");
    for (int i = 0; i < 3; ++i) {
        bool refused = false;
        try {
            if (i == 0)
                Templates::own(Video);
            else if (i == 1)
                Templates::save(Video, "A", look);
            else
                Templates::remove(Video, "A");
        } catch (const QString &) {
            refused = true;
        }
        CHECK(refused && contents() == "{damaged");
    }
    Gallery::folder.clear();

    Edit sound;
    sound.audioStart = 1000;
    sound.audioEnd = 91000;
    startAudio(sound, 3500);
    CHECK(sound.audioStart == 3500 && sound.audioEnd == 91000); // where the file ends
    startAudio(sound, -2000);
    CHECK(sound.audioStart == -2000 && sound.audioEnd == 91000); // nothing is cut off
    startAudio(sound, 1000);
    CHECK(sound.audioEnd == 91000);
    startAudio(sound, 0);
    sound.audioEnd = 50;
    startAudio(sound, -500);
    CHECK(sound.audioEnd == 100); // never empty
}

// ---------------------------------------------------------------- Piano

static QByteArray big(int value, int bytes) {
    QByteArray result;
    while (bytes--)
        result += char(value >> bytes * 8);
    return result;
}

static QByteArray midiTrack(const QByteArray &events) {
    return "MTrk" + big(int(events.size()), 4) + events;
}

static QByteArray midiFile(int kind, int division, const QList<QByteArray> &tracks) {
    return "MThd" + big(6, 4) + big(kind, 2) + big(int(tracks.size()), 2) + big(division, 2) +
           tracks.join();
}

static void checkMidi() {
    QTemporaryDir dir;
    const auto read = [&](const QByteArray &bytes) {
        QFile file(dir.filePath("曲.mid"));
        CHECK(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size());
        file.close();
        return readMidi(file.fileName());
    };
    // 480 ticks are a quarter note, at first of 500 ms and from tick 960 on of 1000 ms.
    const auto tempo = midiTrack(QByteArray::fromHex("00ff510307a120"   // 500000 microseconds
                                                     "8740ff51030f4240" // 960 ticks later 1000000
                                                     "00ff2f00"));
    const auto right = midiTrack(QByteArray::fromHex("00903c64"   // C4 at 0
                                                     "00404b"     // E4 together, same status byte
                                                     "83603c00"   // C4 ends at 480 with loudness 0
                                                     "00804040"   // E4 ends
                                                     "8360903c50" // C4 at 960
                                                     "8360803c00" // ends at 1440
                                                     "00ff2f00"));
    const auto left = midiTrack(QByteArray::fromHex("00c000"     // instrument
                                                    "00f0024100" // to be skipped
                                                    "00992440"   // a drum
                                                    "00901440"   // below the piano
                                                    "00903050"   // C3, never ends
                                                    "8740ff2f00"));
    const auto notes = read(midiFile(1, 480, {tempo, right, left}));
    CHECK(notes.size() == 4);
    CHECK(notes[0].key == 60 && notes[0].ms == 0 && notes[0].end == 500 && notes[0].loud == 100);
    CHECK(notes[1].key == 64 && notes[1].end == 500 && notes[1].hand == 0);
    CHECK(notes[2].key == 48 && notes[2].hand == 1 && notes[2].end == 1000);
    CHECK(notes[3].key == 60 && notes[3].ms == 1000 && notes[3].end == 2000);
    // 25 pictures a second with 40 parts each: a tick is a millisecond.
    const auto film = read(midiFile(0, 0xe728, {right}));
    CHECK(film.size() == 3 && film[0].end == 480 && film[2].ms == 960);

    // The name of the first track is the title, if it is not that of an instrument.
    const auto titled = [&](const QByteArray &name) {
        QByteArray events = QByteArray::fromHex("00ff03") + char(name.size()) + name;
        read(midiFile(1, 480, {midiTrack(events + QByteArray::fromHex("00ff2f00")), right}));
        return readMidiFile(dir.filePath("曲.mid")).credits.title;
    };
    CHECK(titled("Moonlight Piano") == "Moonlight Piano" && titled("月の光") == "月の光");
    CHECK(titled("Piano").isEmpty() && titled("Acoustic Grand Piano").isEmpty() &&
          titled("Track 1").isEmpty() && titled("右手").isEmpty());

    // What the notation program gets has an end for every note, even for one that is there twice.
    const auto exact = [&](const QByteArray &events) {
        read(midiFile(1, 480, {tempo, midiTrack(QByteArray::fromHex(events))}));
        return read(readMidiFile(dir.filePath("曲.mid")).exact);
    };
    const auto twice = exact("00903c64"   // C4
                             "00903c50"   // again at the same time
                             "8360803c00" // one ends at 480
                             "8360803c00" // and the other at 960
                             "00ff2f00");
    CHECK(twice.size() == 1 && twice[0].ms == 0 && qAbs(twice[0].end - 1000) <= 16);
    const auto struck = exact("00903c648360903c50" // the second begins while the first sounds
                              "8360803c0000803c0000ff2f00");
    CHECK(struck.size() == 2 && qAbs(struck[0].end - 500) <= 16 && qAbs(struck[1].ms - 500) <= 16 &&
          qAbs(struck[1].end - 1000) <= 16);

    // Whatever is damaged is refused or read in part, but never harmful.
    const auto whole = midiFile(1, 480, {tempo, right, left});
    CHECK(fails([&] { read({}); }) && fails([&] { read("RIFF" + whole); }));
    CHECK(fails([&] { read(midiFile(2, 480, {right})); }) &&
          fails([&] { read(midiFile(1, 0, {right})); }));
    CHECK(fails([&] { readMidi(dir.filePath("ない.mid")); }));
    int refused = 0;
    for (int i = 0; i < whole.size(); ++i)
        refused += fails([&] { read(whole.first(i)); });
    CHECK(refused > whole.size() * 3 / 4);
    std::mt19937 random(5);
    for (int i = 0; i < 1500; ++i) {
        auto bytes = whole;
        for (int k = 0; k < 3; ++k)
            bytes[qsizetype(random() % size_t(bytes.size()))] = char(random());
        fails([&] {
            for (const auto &note : read(bytes))
                CHECK(note.key >= Note::lowest && note.key <= Note::highest && note.end > note.ms &&
                      note.ms >= 0 && note.hand >= 0);
        });
    }

    // Another file of the same piece begins at another time.
    QList<Note> score, other;
    for (int i = 0; i < 200; ++i)
        score.append({i * 250 + 700, i * 250 + 900, 40 + int(random() % 40), 80, 0});
    CHECK(matchNotes(score, score) == 0 && matchNotes(score, {}) == 0 && matchNotes({}, score) == 0);
    for (int shift : {-650, 1234, 30000}) {
        other = score;
        for (auto &note : other)
            note.ms -= shift + int(random() % 20) - 10; // played by hand
        CHECK(qAbs(matchNotes(score, other) - shift) <= 5);
    }
    for (int i = 0; i < other.size(); ++i) // another piece: both begin together
        other[i] = {i * 333 + 100, i * 333 + 200, 90 + i % 7, 80, 0};
    CHECK(matchNotes(score, other) == 600);
}

static double linearOf(double c) { return c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4); }

// The contrast of two colours as in the rules for readable web pages, 1 to 21
static double contrast(const QColor &a, const QColor &b) {
    const auto light = [](const QColor &c) {
        return .2126 * linearOf(c.redF()) + .7152 * linearOf(c.greenF()) + .0722 * linearOf(c.blueF());
    };
    const double one = light(a), two = light(b);
    return (qMax(one, two) + .05) / (qMin(one, two) + .05);
}

static void checkBackdrop() {
    QTemporaryDir dir;
    const QSize size(320, 180);
    CHECK(gradients().size() == 196);
    const auto blank = groundOf({}, size);
    CHECK(!blank.tone.dark && blank.tone.ink == Qt::black &&
          countInk(blank.image, Qt::white) == 320 * 180);
    // The notes can be read on every one, and on all parts of it.
    for (int i = 0; i < gradients().size(); ++i) {
        Backdrop drop;
        drop.mesh = i;
        const auto ground = groundOf(drop, size);
        CHECK(ground.tone.dark == gradients()[i].dark && ground.image.size() == size);
        for (int y = 5; y < size.height(); y += 10)
            for (int x = 5; x < size.width(); x += 10)
                CHECK(contrast(ground.image.pixelColor(x, y), ground.tone.ink) > 6);
        drop.strength = 0; // nothing but paper
        const auto plain = groundOf(drop, size).image;
        CHECK(countInk(plain, plain.pixelColor(3, 3)) == 320 * 180);
        for (int k = 0; k < i; ++k)
            CHECK(QLatin1String(gradients()[k].japanese) != QLatin1String(gradients()[i].japanese));
    }
    // Neither the letters nor the light depend on the size, as a Short may show any.
    for (int i = 0; i < gradients().size(); i += 5) {
        Backdrop drop;
        drop.mesh = i;
        const auto usual = groundOf(drop, {1920, 1080});
        for (const QSize shown : {QSize(320, 180), QSize(864, 486), Shorts::size}) {
            const auto ground = groundOf(drop, shown);
            CHECK(ground.accent == usual.accent);
            CHECK(ground.tone.dark == usual.tone.dark &&
                  contrast(ground.tone.ink, usual.tone.ink) < 1.03);
        }
    }
    // The colours do not depend on the size, nor do those that follow the key.
    for (int i = 0; i < gradients().size(); i += 7)
        for (int strength : {65, 100}) {
            Backdrop drop;
            drop.mesh = i == 14 ? 17 : i; // the one in which it was found
            drop.keys = true;
            drop.strength = strength;
            QList<QColor> seen;
            for (const QSize shown : {QSize(320, 180), QSize(1280, 720)}) {
                auto ground = groundOf(drop, shown);
                Mood mood;
                mood.turn = 90;
                mood.tint = .025;
                follow(ground.image, ground.mean, mood, shown.height());
                seen.append(ground.image.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                .pixelColor(0, 0));
            }
            CHECK(qAbs(seen[0].red() - seen[1].red()) < 4 &&
                  qAbs(seen[0].green() - seen[1].green()) < 4 &&
                  qAbs(seen[0].blue() - seen[1].blue()) < 4);
        }
    // An own image, more and more blurred
    QImage stripes(640, 360, QImage::Format_RGB32);
    for (int y = 0; y < stripes.height(); ++y)
        for (int x = 0; x < stripes.width(); ++x)
            stripes.setPixelColor(x, y, x / 40 % 2 ? QColor(30, 30, 90) : QColor(90, 90, 200));
    Backdrop own;
    own.picture = dir.filePath("縞.png");
    own.strength = 100;
    CHECK(stripes.save(own.picture));
    int before = 1000;
    for (int blur : {0, 50, 75, 100}) {
        own.blur = blur;
        const auto ground = groundOf(own, size);
        CHECK(ground.tone.dark);
        int low = 255, high = 0;
        for (int x = 80; x < 240; ++x) {
            low = qMin(low, ground.image.pixelColor(x, 90).blue());
            high = qMax(high, ground.image.pixelColor(x, 90).blue());
        }
        CHECK(high - low < before && (blur || high - low > 100) && (blur < 100 || high - low < 20));
        before = high - low;
    }
    own.ink = Backdrop::Black; // chosen by hand
    CHECK(!groundOf(own, size).tone.dark && groundOf(own, size).tone.ink == Qt::black);
    own.ink = Backdrop::White;
    CHECK(groundOf(own, size).tone.dark && groundOf(own, size).tone.ink == Qt::white);
    own.picture = dir.filePath("ない.png");
    CHECK(fails([&] { groundOf(own, size); }));

    // Black turns to white on a dark ground, and a red note stays red.
    QImage score(4, 1, QImage::Format_ARGB32), below(4, 1, QImage::Format_RGB32);
    const QColor sea(10, 40, 70);
    below.fill(sea);
    score.fill(Qt::white);
    score.setPixelColor(1, 0, Qt::black);
    score.setPixelColor(2, 0, Qt::red);
    score.setPixelColor(3, 0, QColor(128, 128, 128));
    auto printed = below;
    print(printed, {score, {}}, {true, Qt::white, Qt::black, Qt::black, {}}, 0, 1);
    CHECK(printed.pixelColor(0, 0) == sea && printed.pixelColor(1, 0) == Qt::white);
    CHECK(printed.pixelColor(2, 0) == QColor(255, 40, 70));
    CHECK(printed.pixelColor(3, 0).red() > 120 && printed.pixelColor(3, 0).red() < 150);
    below.fill(Qt::yellow);
    print(below, {score, {}}, {false, Qt::black, Qt::white, Qt::black, {}}, 0, 1);
    CHECK(below.pixelColor(0, 0) == Qt::yellow && below.pixelColor(1, 0) == Qt::black &&
          below.pixelColor(2, 0) == Qt::red);
}

// An image in the score keeps its colours on every background.
static void checkPictures() {
    QTemporaryDir dir;
    QImage drawing(8, 8, QImage::Format_RGB32);
    drawing.fill(QColor(250, 200, 180));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    CHECK(buffer.open(QIODevice::WriteOnly) && drawing.save(&buffer, "PNG"));
    const auto page = [&](const QByteArray &more) {
        QString svg = "<svg xmlns='http://www.w3.org/2000/svg' "
                      "xmlns:xlink='http://www.w3.org/1999/xlink' viewBox='0 0 2000 2800'>";
        for (int n = 0; n < 10; ++n)
            svg += QString("<polyline class='StaffLines' fill='none' stroke='#000' stroke-width='2' "
                           "points='100,%1 1900,%1'/>")
                       .arg(600 + n / 5 * 1000 + n % 5 * 20);
        QFile file(dir.filePath("p.svg")), mpos(dir.filePath("p.mpos"));
        CHECK(file.open(QIODevice::WriteOnly) && file.write(svg.toUtf8() + more + "</svg>"));
        CHECK(mpos.open(QIODevice::WriteOnly) &&
              mpos.write("<score><elements><element id='0' x='100' y='600' sx='1800' sy='80' "
                         "page='0'/><element id='1' x='100' y='1600' sx='1800' sy='80' page='0'/>"
                         "</elements><events><event elid='0' position='0'/>"
                         "<event elid='1' position='4000'/></events></score>"));
        file.close();
        mpos.close();
        auto a = std::make_shared<Assets>();
        readPages(*a, {file.fileName()}, mpos.fileName());
        a->duration = 8000;
        return a;
    };
    CHECK(page({})->pages[0].pictures.isEmpty());
    const auto a = page("<image x='800' y='560' width='400' height='160' preserveAspectRatio='none' "
                        "xlink:href='data:image/png;base64," +
                        bytes.toBase64() + "'/>");
    CHECK(!a->pages[0].pictures.isEmpty() && !a->pages[0].notes.contains("<image"));
    Renderer renderer(*a);
    Edit edit;
    edit.intro = 0;
    edit.count = 1;
    const auto kept = [&](int ms) { // how much of the image is seen, in percent
        const auto frame = renderer.frame(arrange(*a, edit), ms, 480);
        const auto colour = frame.pixelColor(240, frame.height() / 2 - 3);
        return qRound(100. * qMax(0, colour.red() - 40) / 210);
    };
    CHECK(renderer.frame(arrange(*a, edit), 2000, 480).pixelColor(240, 132) == QColor(250, 200, 180));
    for (int mesh : {1, 9}) { // light and dark
        edit.backdrop.mesh = mesh;
        CHECK(renderer.frame(arrange(*a, edit), 2000, 480).pixelColor(240, 132) == QColor(250, 200, 180));
    }
    const auto plan = arrange(*a, edit);
    int middle = 0;
    while (!plan.change(middle) || plan.change(middle).to != 1)
        CHECK(++middle < 5000);
    // It gives way quickly at first and then settles.
    const int first = kept(middle + edit.fade / 4), half = kept(middle + edit.fade * 2 / 5);
    CHECK(first > half && half > 25 && half < 75 && half > kept(middle + edit.fade * 3 / 5) &&
          kept(6000) < 20);
}

// Two systems that fit on a screen stay together when the piano takes room.
static void checkPairs() {
    const auto screens = [](double tall, int keys) {
        Assets a;
        for (int i = 0; i < 6; ++i) {
            System system;
            system.bounds = {0, 0, 1270, tall * 10}; // in tenths of the space between lines
            system.space = 10;
            a.systems.append(system);
            a.runs.append({i, i * 1000});
        }
        a.duration = 6000;
        Edit e;
        e.piano.on = keys > 0;
        e.piano.height = keys;
        return arrange(a, e).scenes.size();
    };
    for (int keys : {0, 12, 22, 35})
        CHECK(screens(30, keys) == 3);
    CHECK(screens(33, 0) == 3 && screens(33, 30) == 3);
    CHECK(screens(33, 35) == 6); // too small to read
    for (int keys : {0, 12, 22})
        CHECK(screens(38, keys) == 6); // one at a time also without the piano
}

static void checkPiano() {
    Assets a;
    a.pages = {{"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 1000'><rect width='1000' "
                "height='1000' fill='black'/></svg>",
                QRectF(0, 0, 1000, 1000)}};
    a.systems = {{0, {0, 0, 1000, 200}, 10}, {0, {0, 300, 1000, 200}, 10}};
    a.runs = {{0, 0}, {1, 8000}};
    a.beats = {0, 8000};
    a.duration = 20000;
    a.notes = {{1000, 2000, 60, 100, 0},
               {1000, 1500, 61, 100, 1},
               {3000, 3100, 21, 1, 0},
               {3000, 3100, 108, 127, 1}};
    Edit e;
    e.count = 1;
    const auto usual = arrange(a, e);
    e.piano.on = true;
    e.piano.height = 30;
    const auto plan = arrange(a, e);
    CHECK(usual.stage == 1080 && plan.stage == 756 && plan.duration == usual.duration);

    // The score stays above the keys.
    Renderer first(a);
    const int width = 960, edge = 756 / 2;
    const auto calm = first.frame(plan, 600, width);
    CHECK(calm.size() == QSize(960, 540) && calm.pixelColor(480, 180) == Qt::black);
    const auto keyAt = [&](const QImage &image, double white) {
        return image.pixelColor(int((white + .5) * width / 52), 530);
    };
    // Middle C is the 24th white key.
    const auto sounding = first.frame(plan, 1400, width);
    CHECK(contrast(keyAt(calm, 23), keyAt(sounding, 23)) > 1.15);
    for (int other : {0, 5, 22, 24, 40, 51})
        CHECK(keyAt(calm, other) == keyAt(sounding, other));
    CHECK(keyAt(first.frame(plan, 2300, width), 23) == keyAt(calm, 23));
    // A chosen delay
    e.piano.shift = 5000;
    CHECK(keyAt(first.frame(arrange(a, e), 1400, width), 23) == keyAt(calm, 23));
    CHECK(keyAt(first.frame(arrange(a, e), 6400, width), 23) == keyAt(sounding, 23));
    e.piano.shift = 0;

    // Every frame depends on its time alone, in whatever order they are drawn.
    Renderer second(a);
    for (int ms : {8050, 1700, 1010, 3050, 1400, 0, 19999, 8050})
        CHECK(second.frame(plan, ms, width) == first.frame(plan, ms, width));
    CHECK(second.frame(plan, 5000, width) != second.frame(plan, 5100, width)); // the bar is alive

    // Each effect adds light above the keys, and without them nothing moves.
    const auto light = [&](const Edit &edit, int ms) {
        const auto image = first.frame(arrange(a, edit), ms, width);
        qint64 sum = 0;
        for (int y = edge - 150; y < edge - 2; ++y)
            for (int x = 380; x < 500; ++x)
                sum += qGray(image.pixel(x, y));
        return sum;
    };
    Edit dark = e;
    dark.backdrop.mesh = 9;
    dark.piano.bar = dark.piano.beam = dark.piano.sparks = dark.piano.smoke = 0;
    CHECK(light(dark, 1300) == light(dark, 5000));
    for (auto effect : {&Piano::bar, &Piano::beam, &Piano::sparks, &Piano::smoke}) {
        auto some = dark, more = dark;
        some.piano.*effect = 40;
        more.piano.*effect = 100;
        const auto added = [&](const Edit &edit) { return light(edit, 1300) - light(edit, 6000); };
        CHECK(added(some) > 0 && added(more) > added(some)); // it comes from the notes
    }

    // Without the bar of light, the ground covers the place where the keys begin.
    const auto step = [&](int bar) {
        auto edit = e;
        edit.piano.bar = bar;
        edit.piano.beam = edit.piano.sparks = edit.piano.smoke = 0;
        const auto image = first.frame(arrange(a, edit), 600, 1920);
        const int x = int(23.3 * 1920 / 52); // on a white key
        return contrast(image.pixelColor(x, 755), image.pixelColor(x, 757));
    };
    CHECK(step(0) < 1.25 && step(0) < step(60));

    // Other notes for the same edit are noticed.
    auto own = e;
    own.piano.midi = "own.mid";
    CHECK(keyAt(first.frame(arrange(a, own), 1400, width), 23) == keyAt(calm, 23));
    a.midis["own.mid"] = {{1000, 2000, 60, 100, 0}};
    CHECK(keyAt(first.frame(arrange(a, own), 1400, width), 23) == keyAt(sounding, 23));

    // Nothing is drawn again as long as the picture stays the same.
    CHECK(first.frame(usual, 1400, width).cacheKey() == first.frame(usual, 1500, width).cacheKey());
    CHECK(first.frame(usual, 1400, width) != first.frame(usual, 19999, width));
    // The background stays while the score comes and goes.
    dark.piano.on = false;
    const auto blank = first.frame(arrange(a, dark), 0, width);
    CHECK(blank.pixelColor(2, 2) == first.frame(arrange(a, dark), 1400, width).pixelColor(2, 2) &&
          qGray(blank.pixel(480, 270)) < 110);
    for (int size : {640, 1920}) // of the preview and of the video
        CHECK(first.frame(plan, 1400, size).size() == QSize(size, size * 9 / 16));
}

// Four measures, the second and third of which are played twice, and a rest that hides
// one measure.
static QString musicFile(const QTemporaryDir &dir) {
    const QByteArray note = "<note><duration>4</duration></note>";
    const auto sign = [](const QByteArray &type) {
        return "<direction><direction-type>" + type + "</direction-type></direction>";
    };
    const auto key = [](int fifths) {
        return "<attributes><key><fifths>" + QByteArray::number(fifths) + "</fifths></key></attributes>";
    };
    const QByteArray file =
        "<?xml version='1.0'?><score-partwise><work><work-title>タイトル</work-title></work>"
        "<credit><credit-type>title</credit-type><credit-words>本当の題</credit-words></credit>"
        "<credit><credit-type>subtitle</credit-type><credit-words>副題</credit-words></credit>"
        "<credit><credit-type>composer</credit-type><credit-words>Composed by A. B.\n</credit-words>"
        "<credit-words>Transcribed and arranged by C</credit-words></credit>"
        "<part-list/><part id='P1'><measure number='1'><attributes><time><beats>3</beats><beat-type>4"
        "</beat-type></time></attributes>" +
        key(0) + "<direction><sound tempo='120'/></direction>" + sign("<dynamics><p/></dynamics>") +
        note + "</measure><measure number='2'>" + sign("<rehearsal> A  1 </rehearsal>") + key(1) +
        sign("<wedge type='crescendo'/>") + note + sign("<wedge type='stop'/>") +
        "</measure><measure number='3'><attributes><measure-style><multiple-rest>2</multiple-rest>"
        "</measure-style></attributes>" +
        sign("<rehearsal>B</rehearsal>") + sign("<dynamics><ff/></dynamics>") + note +
        "</measure><measure number='4'>" + sign("<rehearsal>hidden</rehearsal>") + note +
        "</measure><measure number='5'>" + key(-5) + "<sound tempo='90.4'/>" + note +
        "</measure></part></score-partwise>";
    const auto path = dir.filePath("music.musicxml");
    QFile out(path);
    CHECK(out.open(QIODevice::WriteOnly) && out.write(file) == file.size());
    return path;
}

static void checkMusic() {
    QTemporaryDir dir;
    const auto file = musicFile(dir);
    const auto credits = readCredits(file);
    CHECK(credits.title == "本当の題" && readNumbers(file) == (QList<int>{1, 2, 3, 5}));
    Music music;
    music.bars = {{0, 0, 1}, {1000, 1, 2}, {2000, 2, 3}, {4000, 1, 2}, {5000, 2, 3}, {7000, 3, 5}};
    auto other = music;
    readMusic(other, file, 3); // of another score
    CHECK(other.marks.isEmpty() && other.keys.isEmpty() && other.subtitle == "副題");
    readMusic(music, file, 4);
    CHECK(music.subtitle == "副題" && music.composer == "A. B." && music.arranger == "C");
    CHECK(music.marks.size() == 4 && music.marks[0].text == "A 1" && music.marks[0].ms == 1000 &&
          music.marks[1].text == "B" && music.marks[2].ms == 4000 && music.marks[3].ms == 5000);
    CHECK(music.keys.size() == 3 && music.keys[1].ms == 1000 && music.keys[2].fifths == -5);
    // Hidden ones are only in the score, which has a measure more for the long rest.
    const auto mark = [](const QString &text) {
        return "<voice><RehearsalMark><visible>0</visible><text>" + text +
               "</text></RehearsalMark></voice>";
    };
    const auto staff = [&](const QString &last) {
        return "<Staff id='1'><VBox><Text><text>題</text></Text></VBox><Measure>" +
               mark("<b>1.</b> 序 &amp; 破") + "</Measure><Measure>" + mark("X") +
               "</Measure><Measure><multiMeasureRest>2</multiMeasureRest>" + mark("Y") +
               "</Measure><Measure/><Measure/><Measure>" + mark(last) + "</Measure></Staff>";
    };
    const auto score = [](const QString &staves) {
        return ("<museScore version='4.70'><Score><Part><Staff id='1'/></Part>" + staves +
                "<Score><Staff id='1'><Measure>" + "</Measure></Staff></Score></Score></museScore>")
            .toUtf8();
    };
    const auto named = [&](const QByteArray &source) {
        Music all;
        all.bars = music.bars;
        readMusic(all, file, 4, source);
        QStringList names;
        for (const auto &each : all.marks)
            names.append(each.text + QString("@%1").arg(each.ms));
        return names.join(' ');
    };
    const auto before = named({});
    CHECK(named(score(staff("終"))) == "1. 序 & 破@0 " + before + " 終@7000");
    CHECK(named(score(staff("終") + "<Staff id='2'><Measure/></Staff>")).endsWith("終@7000"));
    CHECK(named(score("<Staff id='1'><Measure>" + mark("other") + "</Measure></Staff>")) == before);
    CHECK(named("<museScore><Score><Staff><Measure>") == before && named("zip") == before);
    CHECK(music.times == QStringList{"3/4"} && music.tempi == (QList<double>{120, 90.4}));
    // Soft, then louder and louder until the second sign, which stays.
    const auto at = [&](int ms) { return music.loudnessAt(ms); };
    CHECK(qAbs(at(400) + .5) < .01 && at(1300) < at(1600) && at(1600) < at(1900) && at(1900) < .75);
    CHECK(qAbs(at(3000) - .75) < .01 && qAbs(at(9000) - .75) < .01 && at(-500) == at(0));
    CHECK(Music().loudnessAt(5) == 0 && Music().turnAt(5) == 0);
    // Turns the shorter way round, and slowly.
    CHECK(music.turnAt(500) == 0 && music.turnAt(3000) == 1 && music.turnAt(9000) == -5);
    CHECK(music.turnAt(7000) < 1 && music.turnAt(7000) > -5);
    // Every number leads to a measure, also one inside the long rest.
    CHECK(music.find(2) == 1 && music.find(2, 2) == 3 && music.find(4) == 2 && music.find(4, 3) == 4 &&
          music.find(5) == 5 && music.find(6) == -1 && music.lowest() == 1 && music.highest() == 5);
    CHECK(music.barAt(-5) == 0 && music.barAt(3999) == 2 && music.barAt(4000) == 3);

    CHECK(keyName(0, false) == "ハ長調" && keyName(0, true) == "イ短調" &&
          keyName(-3, true) == "ハ短調" && keyName(3, {}) == "イ長調 / 嬰ヘ短調" &&
          keyName(-7, false) == "変ハ長調" && keyName(7, true) == "嬰イ短調");
    QList<Note> notes;
    for (int k = 0; const int step : {57, 60, 64, 69, 57, 59, 60, 68, 69, 64, 57})
        notes.append({k * 500, k * 500 + 500, step, 80, 0}), ++k;
    CHECK(soundsMinor(notes, 0, 0, 9000) == true && !soundsMinor(notes, 0, 0, 900));
    for (auto &note : notes)
        note.key += note.key == 68 ? -1 : 3; // C, E flat... in the key of E flat
    CHECK(soundsMinor(notes, -3, 0, 9000) == true);
    for (int k = 0; auto &note : notes)
        note.key = std::array{60, 64, 67, 72, 60, 62, 64, 65, 67, 71, 72}[size_t(k++)];
    CHECK(soundsMinor(notes, 0, 0, 9000) == false);
}

// A piece of 20 s with a mark every few measures.
static void fillPiece(Assets &a) {
    a.pages = {{"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 1000'><rect width='1000' "
                "height='1000' fill='black'/></svg>",
                QRectF(0, 0, 1000, 1000)}};
    a.systems = {{0, {0, 0, 1000, 200}, 10}, {0, {0, 300, 1000, 200}, 10}};
    a.runs = {{0, 0}, {1, 8000}};
    a.headerEnd = 100;
    a.firstStaff = 250;
    for (int k = 0; k < 10; ++k) {
        a.beats.append(k * 2000);
        a.music.bars.append({k * 2000, k % 8, k % 8 + 1}); // the last two are the first ones again
    }
    a.duration = 20000;
}

static void checkCut() {
    Assets a;
    fillPiece(a);
    Edit e;
    e.count = 1;
    const auto plan = arrange(a, e);
    CHECK(plan.intro == 2000 && plan.from == 0 && plan.to == 22000);
    CHECK(cut(plan, Extent{}, a.music).to == 22000);
    auto part = cut(plan, {Extent::Bars, 3, 5}, a.music);
    CHECK(part.from == 6000 && part.to == 12000);
    // The fades are at the ends of the part, and the change between is as before.
    CHECK(part.change(6000).from == Change::Blank && part.change(6000).to == 0 && !part.change(6300));
    CHECK(part.change(10000).from == 0 && part.change(10000).to == 1);
    CHECK(part.change(11999).to == Change::Blank && !part.change(11600));
    CHECK(plan.change(6000).length == 0 && !plan.change(11999));
    // The last measure may be a repeat of an earlier one.
    part = cut(plan, {Extent::Bars, 8, 2}, a.music);
    CHECK(part.from == 16000 && part.to == 18000); // the end lies before the beginning
    CHECK(cut(plan, {Extent::Bars, 1, 8}, a.music).from == 2000);
    CHECK(cut(plan, {Extent::Bars, 99, 99}, a.music).to > 2000);
    part = cut(plan, {Extent::Times, 1, 1, 21900, 90000}, a.music);
    CHECK(part.to == 22000 && part.from == 21500);
    part = cut(plan, {Extent::Times, 1, 1, 5000, 4000}, a.music);
    CHECK(part.from == 5000 && part.to == 5500);
    e.fadeIn = e.fadeOut = false;
    part = cut(arrange(a, e), {Extent::Times, 1, 1, 5000, 9000}, a.music);
    CHECK(!part.change(5000) && !part.change(8999));
    // One renderer keeps the two apart.
    Renderer both(a), own(a);
    e.fadeIn = e.fadeOut = true;
    const auto whole = arrange(a, e);
    part = cut(whole, {Extent::Times, 1, 1, 10000, 12000}, a.music);
    both.frame(whole, 10100, 320);
    CHECK(both.frame(part, 10100, 320) == own.frame(part, 10100, 320));
    CHECK(own.frame(part, 10000, 320).pixelColor(160, 90) == Qt::white);
}

static void checkCaption() {
    Assets a;
    fillPiece(a);
    a.duration = 64000;
    a.credits = {"曲 <1>", "作曲 A / 編曲 B"};
    a.music.marks = {{4000, "A"}, {24000, "B"}, {28000, "C"}, {50000, "A"}};
    a.music.keys = {{0, 0}, {24000, -3}};
    a.music.tempi = {120, 90};
    a.music.times = {"4/4"};
    Edit e;
    const auto plan = arrange(a, e);
    const auto lines = [&](const Plan &p, bool tidy = false) {
        QStringList result;
        for (const auto &c : chosenChapters(a, p, e.caption, tidy))
            result.append(stampOf(c.seconds) + " " + c.name);
        return result;
    };
    CHECK(lines(plan) ==
          (QStringList{"0:00 タイトル", "0:02 Intro", "0:06 A", "0:26 B", "0:30 C", "0:52 A"}));
    CHECK(lines(plan, true) == (QStringList{"0:00 A", "0:30 C", "0:52 A"}));
    CHECK(!showsChapters(chosenChapters(a, plan, {}, false), 66) &&
          showsChapters(chosenChapters(a, plan, {}, true), 66));
    e.caption.names = {{Chapter::opening, "イントロ"}, {0, " Aメロ "}, {3, ""}};
    e.caption.without = {1, Chapter::title};
    CHECK(lines(plan) == (QStringList{"0:00 イントロ", "0:06 Aメロ", "0:30 C", "0:52 A"}));
    // Only a part: the section that is under way comes first.
    CHECK(lines(cut(plan, {Extent::Times, 1, 1, 20000, 40000}, a.music)) ==
          (QStringList{"0:00 Aメロ", "0:10 C"}));
    CHECK(stampOf(3725) == "1:02:05" && stampOf(59) == "0:59");

    // Names for the video. What is not known leaves no gap and no mark.
    {
        Caption facts;
        facts.named = true;
        facts.title = "曲 <1>";
        CaptionStyle look;
        const auto bare = headingsOf(a, facts, look);
        CHECK(bare.size() == 7 && bare.count("曲 ＜1＞") == 7);
        look.kind = "ピアノ楽譜";
        facts.composer = "A";
        facts.arranger = "B";
        facts.subtitle = "副題";
        auto full = headingsOf(a, facts, look);
        CHECK(full[0] == "曲 ＜1＞ / A【ピアノ楽譜】" && full[4] == "曲 ＜1＞ (B編曲)【ピアノ楽譜】" &&
              full[5] == "曲 ＜1＞ 副題 / A【ピアノ楽譜】" && full.removeDuplicates() == 0);
        look.form = 3;
        CHECK(headingOf(a, facts, look) == "曲 ＜1＞ - A (ピアノ楽譜)");
        facts.heading = "  自分の\n題 ";
        CHECK(headingOf(a, facts, look) == "自分の 題");
        facts.heading = " ";
        look.form = 99;
        CHECK(headingOf(a, facts, look) == full.last());
    }
    CaptionStyle style;
    CHECK(captionOf(a, plan, {}, style).contains("\n0:00 A\n0:30 C\n0:52 A"));
    style.footer = "いつもの文\n";
    style.tidy = false;
    const auto text = captionOf(a, plan, e.caption, style);
    CHECK(text.startsWith("曲 ＜1＞\n\n作曲: 作曲 A / 編曲 B\n\n") && text.endsWith("\n\nいつもの文"));
    CHECK(text.contains("ハ長調 / イ短調、変ホ長調 / ハ短調") && text.contains("♩=90〜120") &&
          text.contains("0:06 Aメロ"));
    e.caption.named = true;
    e.caption.title = "別の題";
    e.caption.comment = "ひとこと";
    CHECK(captionOf(a, plan, e.caption, {true, false, false}) == "別の題\n\nひとこと");
    a.music.marks.clear();
    e.intro = 0;
    CHECK(!captionOf(a, arrange(a, e), {}, {}).contains("0:00")); // one chapter says nothing
}

static void checkShorts() {
    Assets a;
    fillPiece(a);
    Edit e;
    e.fade = 0;
    e.shorts.title = "題名";
    e.shorts.subtitle = "副題";
    const auto plan = arrange(a, e);
    Upright upright(a);
    const auto draw = [&](const Shorts &s, int ms = 4000) { return upright.frame(plan, s, ms); };
    auto &s = e.shorts;
    const auto first = draw(s);
    using T = Thumbnail;
    const auto video = upright.spots()[T::Figure].area;
    CHECK(first.size() == QSize(1080, 1920) && first.depth() == 32 && first.bytesPerLine() == 1080 * 4);
    CHECK(video.width() == 1080 && video.height() == 607 && qAbs(video.center().y() - 960) < 1);
    // The usual video is in the middle, as it is.
    Renderer renderer(a);
    CHECK(first.copy(video.toRect()) == renderer.frame(plan, 4000, 1080).convertToFormat(first.format()));
    const auto areas = [&] {
        return std::array{upright.spots()[T::Title].area, upright.spots()[T::Subtitle].area};
    };
    CHECK(areas()[0].bottom() < video.top() && areas()[1].top() > video.bottom());
    CHECK(qAbs(areas()[0].center().x() - 540) < 1);
    s.place = Shorts::Above;
    draw(s);
    CHECK(areas()[0].bottom() < areas()[1].top() && areas()[1].bottom() < video.top());
    s.place = Shorts::Below;
    draw(s);
    CHECK(areas()[0].bottom() < areas()[1].top() && areas()[0].top() > video.bottom());
    s.titlePose = {100, 1000, 0};
    s.titleAlign = Wording::Right;
    draw(s);
    CHECK(areas()[0].top() == 0 && qAbs(areas()[0].right() - 1080) < .01);
    // Moved and in other sizes, also larger than the picture
    for (const auto &pose : {Pose{40, -50, 40}, {250, 100, -100}, {100, 0, 0}}) {
        s.video = pose;
        CHECK(draw(s).size() == Shorts::size && upright.spots()[T::Figure].zoom == pose.zoom);
    }
    // What lies behind: clear, blurred, or nothing but paper
    s = {};
    s.shadow = s.light = 0;
    const auto steepest = [&](const QImage &image) { // step between two rows of the upper part
        int most = 0;
        for (int y = 40; y < 600; ++y)
            most = qMax(most, qAbs(qGray(image.pixel(500, y)) - qGray(image.pixel(500, y + 1))));
        return most;
    };
    s.blur = 0;
    const int sharp = steepest(draw(s));
    s.blur = 100;
    CHECK(sharp > 20 && steepest(draw(s)) < sharp / 4);
    s.strength = 0;
    CHECK(steepest(draw(s)) == 0 && draw(s).pixelColor(20, 40) == Qt::white);
    s.light = -50;
    CHECK(qAbs(draw(s).pixelColor(20, 40).red() - 128) <= 1);
    s.light = 50;
    s.ink = Backdrop::White; // on dark paper
    CHECK(draw(s).pixelColor(20, 40).red() > 130 && draw(s).pixelColor(20, 40).red() < 145);
    s.corner = 100;
    s.shadow = 100;
    s.video.zoom = 80;
    const auto framed = draw(s);
    const auto corner = upright.spots()[T::Figure].area.topLeft().toPoint() + QPoint(3, 3);
    CHECK(framed.pixelColor(corner) != renderer.frame(plan, 4000, 864).pixelColor(3, 3));
    // The same whatever was drawn before
    Upright other(a);
    CHECK(other.frame(plan, s, 4000) == framed);
}

// Two systems with the same staff and eight notes each. The measures in the middle are
// played twice.
static void fillLine(Assets &a) {
    a.pages.resize(1);
    auto &page = a.pages[0];
    page.box = QRectF(0, 0, 1000, 400);
    QString svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 400'>";
    for (int i = 0; i < 2; ++i) {
        const double top = i * 200;
        const auto add = [&](Drawn::Kind kind, QRectF box) {
            const auto id = "e" + QString::number(page.drawn.size());
            svg += QString("<rect id='%1' x='%2' y='%3' width='%4' height='%5'/>")
                       .arg(id)
                       .arg(box.x())
                       .arg(box.y())
                       .arg(box.width())
                       .arg(box.height());
            page.drawn.append({id, kind, box, i});
        };
        for (int line = 0; line < 5; ++line)
            add(Drawn::Fixed, {50, top + 80 + line * 10, 900, 1});
        add(Drawn::Header, {55, top + 75, 30, 50}); // the clef
        for (int n = 0; n < 8; ++n)
            add(Drawn::Head, {150. + n * 100, top + 95, 13, 10});
        a.systems.append({0, {40, top + 60, 920, 80}, 10});
        a.systems.last().staves = QRectF(50, top + 80, 900, 41);
        for (int half : {0, 1})
            a.measures.append({i, half ? 540. : 50., half ? 950. : 540.});
    }
    page.svg = (svg + "</svg>").toUtf8();
    int ms = 0;
    for (int index : {0, 1, 2, 1, 2, 3}) {
        a.music.bars.append({ms, index, index + 1});
        a.beats.append(ms);
        const int system = index / 2;
        if (a.runs.isEmpty() || a.runs.last().system != system)
            a.runs.append({system, ms});
        for (int n = 0; n < 4; ++n)
            a.steps.append({ms + n * 500, system, 150. + (index % 2 * 4 + n) * 100});
        ms += 2000;
    }
    a.duration = ms;
}

// The score as one line that runs through the picture
static void checkFlow() {
    Assets a;
    fillLine(a);
    const auto ribbon = Ribbon::of(a);
    CHECK(Ribbon::of(a) == ribbon);
    // Everything in the order in which it is played, each note where the music is then
    double last = -1;
    for (int ms = 0; ms <= a.duration; ms += 50) {
        const double place = ribbon->placeAt(ms);
        CHECK(place >= last && place <= ribbon->length());
        CHECK(ms < 100 || qAbs(ribbon->timeAt(place) - ms) < 1);
        last = place;
    }
    // Notes of one measure are 10 spaces apart. The clef of a new system is left out.
    CHECK(qAbs(ribbon->placeAt(500) - ribbon->placeAt(0) - 10) < .01);
    CHECK(qAbs(ribbon->placeAt(2000) - ribbon->placeAt(0) - 40) < .01);
    const double next = ribbon->placeAt(4000) - ribbon->placeAt(3500);
    CHECK(next > 10 && next < 18);
    CHECK(ribbon->length() > 6 * 40 && ribbon->length() < 6 * 49 + 20);
    // The camera has no jumps.
    double before = 0;
    for (int ms = 0; ms < a.duration; ms += 40) {
        const double way = ribbon->cameraAt(ms + 40) - ribbon->cameraAt(ms);
        CHECK(way >= 0 && (ms == 0 || qAbs(way - before) < .1));
        before = way;
    }

    Edit e;
    e.intro = e.fade = 0;
    e.flow.on = true;
    e.flow.light = e.flow.tint = e.flow.edges = 0;
    e.flow.lines = 100;
    const auto plan = arrange(a, e);
    CHECK(plan.duration == a.duration && plan.scenes.size() == a.runs.size());
    for (int ms = 10; ms < a.duration - 10; ms += 990)
        CHECK(!plan.change(ms)); // no screens, no transitions
    constexpr int ms = 5100, width = 960;
    Renderer renderer(a);
    const auto hidden = renderer.frame(plan, ms, width);
    const auto with = [&](auto change) {
        auto edit = e;
        change(edit.flow);
        return Renderer(a).frame(arrange(a, edit), ms, width);
    };
    const auto all = with([](Flow &f) { f.ahead = 100; });
    const auto faint = with([](Flow &f) { f.ahead = 40; });
    // The notes on the left have sounded, those on the right only come.
    const auto left = QRect(0, 0, 480, 540), right = QRect(520, 0, 440, 540);
    const auto ink = [](const QImage &image, const QRect &area) {
        return countInk(image.copy(area), Qt::black);
    };
    CHECK(hidden.copy(left) == all.copy(left) && ink(hidden, left) > 200);
    CHECK(ink(all, right) > ink(hidden, right) + 200 && ink(faint, right) == ink(hidden, right));
    CHECK(faint.copy(right) != hidden.copy(right));
    CHECK(hidden.pixelColor(5, 5) == Qt::white);
    // Where it sounds can be moved, and the light lies around it.
    const auto moved = with([](Flow &f) { f.place = 30; });
    CHECK(ink(moved, left) < ink(hidden, left));
    const auto lit = with([](Flow &f) { f.light = 100; });
    CHECK(lit != hidden && lit.pixelColor(5, 5) == Qt::white);
    // The notes that sound take a colour, on paper and on a dark ground, and nothing else does.
    const auto colours = [](const QImage &image, const QRect &area) {
        int count = 0;
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                count += tintOf(image.pixelColor(x, y)).chroma > .04;
        return count;
    };
    const auto tinted = with([](Flow &f) { f.tint = 100; });
    CHECK(colours(hidden, hidden.rect()) == 0 && colours(tinted, {380, 0, 140, 540}) > 20);
    CHECK(colours(tinted, {0, 0, 200, 540}) == 0);
    // The staves step back, the notes do not. Older notes do so if they are told to.
    const auto thin = with([](Flow &f) { f.lines = 40; });
    CHECK(ink(thin, thin.rect()) < ink(hidden, hidden.rect()) && ink(thin, left) > 20);
    const auto late = with([](Flow &f) { f.place = 80; });
    const auto forgotten = with([](Flow &f) {
        f.place = 80;
        f.past = 30;
    });
    CHECK(ink(forgotten, {0, 0, 200, 540}) < ink(late, {0, 0, 200, 540}));
    CHECK(forgotten.copy(680, 0, 280, 540) == late.copy(680, 0, 280, 540));
    // Both ends fade, and the middle stays as it is.
    const auto soft = with([](Flow &f) { f.edges = 20; });
    CHECK(soft.copy(200, 0, 560, 540) == hidden.copy(200, 0, 560, 540));
    CHECK(ink(soft, {0, 0, 40, 540}) == 0 && ink(soft, {920, 0, 40, 540}) == 0);
    CHECK(ink(hidden, {920, 0, 40, 540}) > 0);
    // The same whatever was drawn before
    for (int other : {11000, 0, 5133})
        renderer.frame(plan, other, width);
    CHECK(renderer.frame(plan, ms, width) == hidden);
    // Without the places of the notes it moves evenly.
    Assets even;
    fillLine(even);
    even.steps.clear();
    const auto steady = Ribbon::of(even);
    CHECK(qAbs(steady->placeAt(1000) - (steady->placeAt(0) + steady->placeAt(2000)) / 2) < .01);

    QTemporaryDir dir;
    a.hash = QString(64, 'a');
    a.source = dir.filePath("a.msczchan");
    const auto file = dir.filePath("a.svchan");
    e.flow = {true, 25, 70, 35, 40, 60, 55, 12};
    saveProject(a, e, file);
    CHECK(loadProject(file).edit == e);
    auto obj = encodeEdit(e, dir.path());
    obj["flow"] = QJsonObject{{"on", true}, {"ahead", 101}, {"light", 0}, {"place", 50}};
    CHECK(fails([&] { decodeEdit(obj, dir.path()); }));
    // Projects from 0.6.0 keep their look.
    obj["flow"] = QJsonObject{{"on", true}, {"ahead", 0}, {"light", 40}, {"place", 50}};
    CHECK(decodeEdit(obj, dir.path()).flow == (Flow{true, 0, 40, 50, 0, 100, 100, 0}));
}

// The pictures of a piece with several looks do not depend on what was drawn before.
static void checkCrossings() {
    Assets a;
    fillLine(a);
    for (int ms = 0; ms < a.duration; ms += 500)
        a.notes.append({ms, ms + 400, 40 + ms / 500, 100, ms / 500 % 2});
    Edit e;
    e.count = 1;
    e.intro = 1000;
    e.opening.design = 1;
    e.ending.design = 1;
    e.ending.lasts = 5000;
    e.backdrop.mesh = 3;
    e.piano.on = true;
    e.piano.beam = 40;
    auto next = divided(a, divided(a, e, 4000), 8000);
    next.acts[0].backdrop.mesh = 90;
    next.acts[0].flow.on = true;
    next.acts[0].flow.light = 40;
    next.acts[1].backdrop = {};
    next.acts[1].piano.on = false;
    next.acts[1].count = 2;
    constexpr int wide = 320;
    const auto plan = arrange(a, next);
    QList<int> times;
    for (int ms = 0; ms < plan.duration; ms += 370)
        times.append(ms);
    for (int act : {1, 2})
        for (int ms : {0, 200, 450, 800, 899, 901})
            times.append(plan.actStart(act) + ms);
    Renderer first(a), second(a);
    QMap<int, QImage> forward;
    for (int ms : times)
        forward[ms] = first.frame(plan, ms, wide);
    auto mixed = times;
    std::shuffle(mixed.begin(), mixed.end(), std::mt19937(5));
    for (int ms : mixed)
        CHECK(second.frame(plan, ms, wide) == forward[ms]);
    // Only the time of a boundary is another one, and the picture before it was of the same part.
    for (int ms : {4000, 4700, 3300, 4000}) {
        auto moved = next;
        moved.acts[0].ms = ms;
        const auto then = arrange(a, moved);
        Renderer fresh(a);
        for (int at : {then.actStart(1) + 1500, then.actStart(1) - 200})
            CHECK(second.frame(then, at, wide) == fresh.frame(then, at, wide));
    }
    // A part that stands alone looks like a piece with that look.
    Renderer alone(a);
    for (const auto &[act, ms] : {std::pair{0, 3000}, {1, 7000}, {2, 11000}}) {
        const auto single = arrange(a, partOf(next, act));
        CHECK(!plan.change(plan.intro + ms) && !single.change(single.intro + ms));
        if (act != 2) // its screens begin at another system
            CHECK(alone.frame(single, single.intro + ms, wide) ==
                  forward.value(plan.intro + ms, first.frame(plan, plan.intro + ms, wide)));
    }
    // Every way from one look to the next begins with the old one and ends with the new one.
    QList<Crossing> ways;
    for (int travel = 0; travel < travels().size(); ++travel)
        ways.append({1000, {}, false, travel, Crossing::Steady, 0});
    ways.append({1000, Gallery::files(Gallery::Transitions).value(0), false, 0, Crossing::Lively, 2});
    for (const auto &way : ways) {
        auto edit = next;
        edit.acts[0].own = true;
        edit.acts[0].entrance = way;
        const auto made = arrange(a, edit);
        const auto change = made.change(made.actStart(1));
        CHECK(change && change.length == 1000 && made.crosses(change));
        const auto before = first.frame(made, change.start - 1, wide),
                   half = first.frame(made, change.start + 500, wide),
                   after = first.frame(made, change.start + 1000, wide);
        CHECK(!(half == before) && !(half == after) && !(before == after));
        CHECK(first.frame(made, change.start + 500, wide) == half);
    }
    // The Short of it
    Shorts shorts;
    Upright one(a), two(a);
    const QList<int> some{1500, plan.actStart(1) - 10,  plan.actStart(1) + 300,
                          7000, plan.actStart(2) + 500, 11500};
    QMap<int, QImage> upright;
    for (int ms : some)
        upright[ms] = one.frame(plan, shorts, ms);
    for (int ms : {11500, 1500, plan.actStart(2) + 500, plan.actStart(1) + 300})
        CHECK(two.frame(plan, shorts, ms) == upright[ms]);
}

// Keys with a height, whose light falls on the others
static void checkSolid() {
    Assets a;
    fillPiece(a);
    a.notes = {{1000, 3000, 60, 100, 0}};
    Edit e;
    e.fade = e.intro = 0;
    e.piano.on = true;
    e.piano.height = 25;
    e.backdrop.mesh = 2;
    while (!gradients()[e.backdrop.mesh].dark)
        ++e.backdrop.mesh;
    const auto flat = arrange(a, e);
    e.piano.solid = true;
    const auto solid = arrange(a, e);
    Renderer one(a), two(a);
    const int width = 960, row = 500;
    const auto calm = one.frame(solid, 500, width), sounds = one.frame(solid, 1500, width);
    CHECK(calm != two.frame(flat, 500, width));
    const auto light = [&](const QImage &image, double white) {
        return tintOf(image.pixelColor(int((white + .5) * width / 52), row)).light;
    };
    // Middle C is the 24th white key. Its neighbours catch the light, the ends do not.
    CHECK(light(sounds, 23) > light(calm, 23) + .1);
    CHECK(light(sounds, 21) > light(calm, 21) + .01 && light(sounds, 25) > light(calm, 25) + .01);
    CHECK(light(sounds, 21) > light(sounds, 18) && qAbs(light(sounds, 2) - light(calm, 2)) < .004);
    CHECK(two.frame(solid, 1500, width) == sounds && one.frame(solid, 500, width) == calm);
}

// The card at the end of a Short
static void checkFinale() {
    Assets a;
    fillPiece(a);
    Edit e;
    e.fade = 0;
    e.ending.design = 1; // that of the usual video has nothing to do with it
    e.shorts.extent = {Extent::Bars, 1, 3};
    auto &s = e.shorts;
    const auto whole = arrange(a, e);
    const auto bare = cut(whole, s, a);
    CHECK(bare.outro == 0 && bare.from == 2000 && bare.to == 8000);
    s.finale.design = Finales::Centred;
    s.finale.lasts = 3000;
    const auto plan = cut(whole, s, a);
    CHECK(plan.outro == 3000 && plan.from == bare.from && plan.to == bare.to + 3000);
    CHECK(plan.musicEnd() == bare.to && plan.duration == plan.to);
    // The music is not heard below the card although the piece goes on.
    CHECK(plan.soundAt(plan.musicEnd() - 1) == 5999 && plan.soundAt(plan.musicEnd()) == -1);
    CHECK(whole.soundAt(8000) == 6000);

    CHECK(finales().size() == 15 && !Finale{}.on());
    Upright upright(a);
    const int middle = plan.musicEnd() + 2900;
    QList<QImage> seen;
    for (int i = 1; i < finales().size(); ++i) {
        s.finale.design = i;
        const auto image = upright.frame(cut(whole, s, a), s, middle);
        CHECK(image.size() == Shorts::size && !seen.contains(image));
        seen.append(image);
    }
    s.finale.design = Finales::Centred;
    const auto card = upright.frame(plan, s, middle);
    // It comes from below over the end of the video.
    CHECK(upright.frame(plan, s, plan.musicEnd()).copy(0, 0, 1080, 1700) ==
          upright.frame(plan, s, plan.musicEnd() - 1).copy(0, 0, 1080, 1700));
    CHECK(upright.frame(plan, s, plan.musicEnd() + 200) != card);
    auto other = s;
    other.finale.picture = false;
    CHECK(upright.frame(plan, other, middle) != card);
    other = s;
    other.finale.colour = 5;
    CHECK(upright.frame(plan, other, middle) != card);
    CHECK(Upright(a).frame(plan, s, middle) == card); // whatever was drawn before
    // The lowest fifth belongs to the player, apart from the point of the arrow.
    const auto low = card.copy(0, 1600, 1080, 320);
    CHECK(countInk(low, low.pixelColor(1000, 300)) == 1080 * 320);
    // An image that is gone does not stop the export at its end.
    auto edit = e;
    edit.cover.picture = "Z:/none.png";
    CHECK(!Upright(a).frame(cut(arrange(a, edit), s, a), s, middle).isNull());

    // The usual words follow the language, others stay.
    CHECK(wordsOf(Finale{}).title == "本編はこちら");
    const Finale words{.named = true, .title = "題", .subtitle = {}};
    CHECK(wordsOf(words) == words);
    const auto styled = restyled(words, {.design = 3, .colour = 2, .lasts = 9000, .title = "別"});
    CHECK(styled.design == 3 && styled.colour == 2 && styled.title == "題" && styled.lasts == 4000);

    QTemporaryDir dir;
    a.hash = QString(64, 'a');
    a.source = dir.filePath("a.msczchan");
    s.behind = Shorts::Coloured;
    s.frame = Rims::Halo;
    s.decor = Decors::Slope;
    s.colour = 9;
    s.finale = {Finales::Magazine, 4, 2500, false, true, "題", "左下"};
    const auto file = dir.filePath("a.svchan");
    saveProject(a, e, file);
    CHECK(loadProject(file).edit == e);
    // One from before version 0.6.0 looks as it did.
    auto obj = encodeEdit(e, dir.path());
    auto old = obj["shorts"].toObject();
    for (const char *key : {"behind", "frame", "decor", "colour", "endCard", "template"})
        old.remove(key);
    obj["shorts"] = old;
    const auto read = decodeEdit(obj, dir.path()).shorts;
    CHECK(read.behind == Shorts::Enlarged && !read.frame && !read.decor && read.finale == Finale{});
    for (const auto &[key, value] : {std::pair{"frame", 7}, {"decor", 12}, {"behind", 3}}) {
        auto bad = encodeEdit(e, dir.path());
        auto shorts = bad["shorts"].toObject();
        shorts[key] = value;
        bad["shorts"] = shorts;
        CHECK(fails([&] { decodeEdit(bad, dir.path()); }));
    }
}

// The decorations and frames of a Short, and its colours
static void checkRims() {
    Assets a;
    fillPiece(a);
    Edit e;
    e.fade = 0;
    e.shorts.title = "題名";
    e.shorts.video.zoom = 80;
    e.shorts.behind = Shorts::Coloured;
    const auto plan = arrange(a, e);
    Upright upright(a);
    QList<QImage> seen;
    const auto add = [&](const Shorts &s) {
        const auto image = upright.frame(plan, s, 4000);
        const auto video = upright.spots()[Thumbnail::Figure].area.toRect();
        CHECK(!seen.contains(image));
        // Nothing lies over the video.
        CHECK(seen.isEmpty() || image.copy(video) == seen.first().copy(video));
        seen.append(image);
    };
    add(e.shorts);
    for (int i = 1; i < rims().size(); ++i) {
        auto s = e.shorts;
        s.frame = i;
        add(s);
    }
    for (int i = 1; i < decors().size(); ++i) {
        auto s = e.shorts;
        s.decor = i;
        add(s);
    }
    CHECK(seen.size() == 18);
    // Without a colour of its own it takes that of the title of the video.
    auto s = e.shorts;
    s.decor = Decors::Marker;
    auto other = e;
    other.opening.colour = 5;
    const auto pink = Upright(a).frame(arrange(a, other), s, 4000);
    CHECK(pink != upright.frame(plan, s, 4000));
    s.colour = 5;
    CHECK(pink == upright.frame(plan, s, 4000));
}

// The usual eye, and those without one of the three kinds of cones
using Eye = std::array<std::array<double, 3>, 3>;
static constexpr std::array eyes{
    Eye{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}},
    Eye{{{.152286, 1.052583, -.204868}, {.114503, .786281, .099216}, {-.003882, -.048116, 1.051998}}},
    Eye{{{.367322, .860646, -.227968}, {.280085, .672501, .047413}, {-.01182, .04294, .968881}}},
    Eye{{{1.255528, -.076749, -.178779}, {-.078411, .930809, .147602}, {.004733, .691367, .3039}}}};

static double apart(const QColor &a, const QColor &b) {
    const auto one = tintOf(a), two = tintOf(b);
    const auto place = [](const Tint &t) { return std::polar(t.chroma, qDegreesToRadians(t.hue)); };
    return std::hypot(one.light - two.light, std::abs(place(one) - place(two)));
}

// How a colour looks to somebody who lacks one kind of cones (Machado et al., 2009)
static QColor seenBy(const QColor &colour, const Eye &eye) {
    const auto shown = [](double c) {
        c = qBound(0., c, 1.);
        return float(c <= .0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - .055);
    };
    const std::array from{linearOf(colour.redF()), linearOf(colour.greenF()), linearOf(colour.blueF())};
    std::array<float, 3> to;
    for (size_t i = 0; i < 3; ++i)
        to[i] = shown(eye[i][0] * from[0] + eye[i][1] * from[1] + eye[i][2] * from[2]);
    return QColor::fromRgbF(to[0], to[1], to[2]);
}

// The windows keep to gold and the two hues beside its complement, can be read, and
// tell the same without one kind of cones.
static void checkHues() {
    for (bool dark : {false, true}) {
        const auto &s = Hues::of(dark);
        const std::array shades{s.upperLeft, s.upperRight, s.lowerLeft, s.lowerRight};
        // The Y template: a sector of 18 degrees, and one of 93.6 across the circle of HSV
        const double lead = s.gold.hsvHueF() * 360;
        const auto fits = [&](const QColor &c) {
            const double away = std::abs(std::remainder(c.hsvHueF() * 360 - lead, 360));
            return c.hsvSaturation() == 0 || away <= 9 || away >= 180 - 46.8;
        };
        for (const auto &c : {s.base, s.surface, s.gold, s.sign, s.chosen, s.silence})
            CHECK(fits(c));
        CHECK(std::ranges::all_of(shades, fits));
        for (const auto &ground : {s.base, s.surface, shades[0], shades[1], shades[2], shades[3]}) {
            CHECK(contrast(s.ink, ground) >= 7);
            CHECK(contrast(s.second, ground) >= 4.5 && contrast(s.muted, ground) >= 4.5);
            CHECK(contrast(s.sign, ground) >= 4.5);
        }
        CHECK(contrast(s.ink, s.chosen) >= 7 && contrast(s.ink, s.silence) >= 7);
        CHECK(contrast(s.onGold, s.gold) >= 7);
        // A screen of the score on the timeline
        const auto over = [&](int top, int below) { return (top * 65 + below * 190) / 255; };
        const QColor plain(over(150, s.base.red()), over(150, s.base.green()), over(160, s.base.blue()));
        for (const auto &eye : eyes) {
            const auto see = [&](const QColor &c) { return seenBy(c, eye); };
            for (const auto &[a, b] : {std::pair{s.gold, s.silence},
                                       {s.gold, s.chosen},
                                       {s.gold, plain},
                                       {s.silence, plain},
                                       {s.silence, s.chosen},
                                       {s.chosen, s.surface}})
                CHECK(apart(see(a), see(b)) > .05);
        }
    }
}

// How far the hues of a picture lie outside of the Y template where it fits best, in degrees and
// weighted by their saturation: a sector of 93.6 degrees and one of 18 across from it.
static double strayOf(const QImage &picture) {
    const auto small = picture.scaled(96, 54, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    std::array<double, 360> weights{};
    double all = 1e-9;
    for (int y = 0; y < small.height(); ++y)
        for (int x = 0; x < small.width(); ++x) {
            const auto c = small.pixelColor(x, y);
            weights[size_t(qMax(0, c.hsvHue()))] += c.hsvSaturationF();
            all += c.hsvSaturationF();
        }
    double least = 360;
    for (int turn = 0; turn < 360; turn += 3) {
        double sum = 0;
        for (int hue = 0; hue < 360; ++hue) {
            const double away = std::abs(std::remainder(hue - turn, 360));
            sum += weights[size_t(hue)] * qMax(0., qMin(away - 46.8, 171 - away));
        }
        least = qMin(least, sum / all);
    }
    return least;
}

// The templates are split-complementary schemes: the light and the marks of the title have the
// hues beside the complement of the background.
static void checkPalettes() {
    const auto between = [](double a, double b) { return std::abs(std::remainder(a - b, 360)); };
    // Projects from before keep their colours.
    const auto accent = colourOf(Tint{.82, .125, 200});
    CHECK(between(glowOf(0, accent).hue, 200) < 1 && between(glowOf(0, accent, 1).hue, 168) < 1);
    CHECK(glowOf(5, accent).hue == glows[5].hue && glowOf(5, accent).chroma == glows[5].chroma);
    CHECK(between(glowOf(5, accent, 2).hue, glows[5].hue - 64) < .01);
    // Together with every background, the light fits one of 93.6 degrees and one of 18 across.
    for (int hue = 0; hue < 360; hue += 5) {
        const auto own = colourOf(Tint{.82, .1, double(hue)});
        const double is = tintOf(own).hue, first = glowOf(Glows::Beside, own).hue,
                     second = glowOf(Glows::Beside, own, 1).hue;
        CHECK(between(glowOf(Glows::Beside, own, 2).hue, is) < .1);
        if (between(is, Hues::lead) >= 124) {
            CHECK(first == Hues::lead && between(second, is) < 93.6);
        } else {
            CHECK(std::abs(between(first, is) - 150) < .1 && std::abs(between(second, is) - 150) < .1);
            CHECK(std::abs(between(first, second) - 60) < .1);
        }
    }
    const auto grey = colourOf(Tint{.82, .085, 70});
    CHECK(glowOf(Glows::Beside, grey).hue == Hues::lead &&
          glowOf(Glows::Beside, grey, 1).hue == Hues::sky);
    for (const auto &look : Templates::presets(Templates::Video)) {
        const auto &e = look.edit;
        if (e.backdrop.mesh == Backdrop::paper)
            continue;
        const auto ground = groundOf(e.backdrop, {960, 540});
        const int chosen = e.opening.colour, light = e.piano.colour;
        CHECK(chosen == Glows::Orange || chosen == Glows::White || chosen == Glows::Beside ||
              (chosen == Glows::Gold && ground.tone.dark)); // the gold of the program on its blue
        CHECK(!e.piano.on || light == (chosen == Glows::Orange            ? int(Glows::PaleOrange)
                                       : e.visual.kind == Visuals::Petals ? int(Glows::Automatic)
                                                                          : chosen));
        CHECK(strayOf(ground.image) < 3);
        const Colours c(ground.tone, ground.accent, e.opening.colour);
        for (const auto &mark : {c.accent, c.second}) {
            // Lines and large letters need a contrast of 3.
            CHECK(contrast(mark, ground.mean) >= 3);
            for (const auto &eye : eyes)
                CHECK(apart(seenBy(mark, eye), seenBy(ground.mean, eye)) > .2);
        }
    }
    for (const auto &look : Templates::presets(Templates::Thumbnails))
        if (const int mesh = look.edit.cover.mesh; mesh >= 0 && mesh < meshes().size())
            CHECK(strayOf(meshes()[mesh].draw({192, 108})) < 3);
}

// The quick way to add all notes has to give the same as adding them one by one.
static void checkBreath() {
    std::mt19937 random(7);
    const auto any = [&](int low, int high) { return std::uniform_int_distribution(low, high)(random); };
    CHECK(Breath({}).at(0) == 0 && Breath({{100, 200, 60, 0, 0}}).at(300) == 0);
    for (int round = 0; round < 20; ++round) {
        QList<Note> notes;
        int ms = any(0, 50);
        for (int i = any(1, 60); i--; ms += any(0, 3) ? any(0, 400) : 0)
            notes.append({ms, ms + any(1, 900), any(Note::lowest, Note::highest), any(1, 127), 0});
        const auto slowly = [&](double at) {
            double sum = 0;
            for (const auto &note : notes)
                if (const double since = (at - note.ms) / 1000; since >= 0)
                    sum += std::pow(note.loud / 80., 2) *
                           (2.2 - 1.2 * qBound(0., (note.key - 40) / 32., 1.)) *
                           (std::exp(-since / Breath::goes) - std::exp(-since / Breath::comes));
            return sum;
        };
        const auto quickly = Breath::swells(notes);
        for (qsizetype i = 0; i < quickly.size(); ++i)
            CHECK(qAbs(quickly[i] - slowly(double(i) * Breath::step)) < 1e-4);
        const Breath breath(notes);
        double most = 0;
        for (int at = 0; at < ms + 9000; at += Breath::step) {
            most = qMax(most, breath.at(at));
            CHECK(breath.at(at) >= 0 && breath.at(at) <= 1);
        }
        CHECK(most > .8);
        CHECK(breath.at(-10) == 0 && breath.at(ms + 1e6) == 0);
        for (int i = 1; i < 300; ++i) // no steps
            CHECK(qAbs(breath.at(i * 20) - breath.at(i * 20 - 20)) < .35);
    }
}

// The best part, and then the best one of those that are left
static void checkHighlights() {
    QRandomGenerator chance(5);
    const auto any = [&](int low, int high) { return chance.bounded(low, high); };
    for (int round = 0; round < 60; ++round) {
        Music music;
        QList<Note> notes;
        int ms = 0;
        for (int i = 0, count = any(1, 15); i < count; ++i) {
            const int length = any(3000, 20000);
            music.bars.append({ms, i, i + 1});
            if (!any(0, 4))
                music.marks.append({ms, QString(QChar('A' + i))});
            for (int k = any(0, 12); k--;)
                notes.append({ms + any(0, length), ms + length, any(30, 90), any(20, 127), 0});
            ms += length;
        }
        const Highlights found(music, notes, ms);
        CHECK(found.bars() == music.bars.size());
        QList<Highlights::Part> all;
        for (int i = 0; i < found.bars(); ++i)
            for (int k = i + 1; k <= found.bars(); ++k)
                if (const auto part = found.part(i, k))
                    all.append(*part);
        const auto parts = found.best();
        for (qsizetype i = 0; i <= parts.size(); ++i) {
            double best = -1e9; // of what the ones before it leave
            for (const auto &each : all)
                if (std::none_of(parts.begin(), parts.begin() + i, [&](const auto &before) {
                        return each.from < before.to && each.to > before.from;
                    }))
                    best = qMax(best, each.worth);
            CHECK(i < parts.size() ? parts[i].worth == best : i == 3 || best < -1e8);
        }
        for (const auto &part : parts)
            CHECK(part.to - part.from >= Highlights::shortest &&
                  part.to - part.from <= Highlights::longest);
    }
    // A quiet piece with a loud and dense part from a mark on
    Music music;
    QList<Note> notes;
    for (int i = 0; i < 60; ++i) {
        music.bars.append({i * 2000, i, i + 1});
        const bool lively = i >= 30 && i < 45;
        for (int k = 0; k < (lively ? 16 : 4); ++k)
            notes.append({i * 2000 + k * 120, i * 2000 + k * 120 + 100, 60, lively ? 110 : 60, 0});
    }
    music.marks = {{60000, "サビ"}};
    const auto first = Highlights(music, notes, 120000).best().first();
    CHECK(first.from == 60000 && first.to == 90000 && first.mark == "サビ");
    CHECK(first.loud && first.dense && first.rises);
    CHECK(Highlights({}, {}, 0).best().isEmpty() && Highlights(music, notes, 9000).best().isEmpty());
}

// Shorts with the moving notes over their whole height
static void checkTall() {
    QRandomGenerator chance(8);
    for (int round = 0; round < 300; ++round) {
        QList<Note> notes;
        const int low = chance.bounded(21, 109), high = chance.bounded(low, 109);
        notes = {{0, 100, low, 80, 0},
                 {50, 200, high, 80, 0},
                 {5000, 5100, 21, 80, 0},
                 {5000, 5100, 108, 80, 0}};
        const auto room = roomFor(notes, 0, 1000, Shorts::size);
        CHECK(room.shows(low) && room.shows(high) && !Room::black(room.lowest) &&
              !Room::black(room.highest));
        CHECK(room.lowest >= Note::lowest && room.highest <= Note::highest);
        CHECK(room.highest - room.lowest >= 35);
        CHECK(room.highest - room.lowest <= qMax(36, high - low) + 12);
        const auto places = room.places();
        for (int key : {low, high}) {
            const auto &place = places[size_t(key - Note::lowest)];
            CHECK(place.middle > 0 && place.middle < 1080);
        }
        const auto edit = standing({}, room);
        CHECK(edit.piano.on && edit.visual.kind == Visual::usual);
        CHECK(edit.piano.rows() > 120 && edit.piano.rows() <= 384);
    }
    CHECK(roomFor({}, 0, 1000, Shorts::size).whites() == 52);

    Assets a;
    fillPiece(a);
    for (int i = 0; i < 80; ++i)
        a.notes.append({i * 250, i * 250 + 200, 55 + i * 7 % 24, 90, i % 2});
    Edit e;
    e.fade = 0;
    e.backdrop.mesh = 2;
    e.piano.on = true;
    e.visual.kind = Visuals::Falling;
    auto &s = e.shorts;
    s.title = "題名";
    s.behind = Shorts::Tall;
    const auto plan = arrange(a, e);
    Upright upright(a);
    const auto with = upright.frame(plan, s, 6000);
    const auto strip = upright.spots()[Thumbnail::Figure].area;
    CHECK(with.size() == Shorts::size && strip.width() == 1080);
    CHECK(qAbs(strip.height() - 1080 * plan.stage / 1920.) <= 1 &&
          qAbs(strip.center().y() - 1920 * .27) <= 1);
    CHECK(upright.spots()[Thumbnail::Title].area.bottom() < strip.top());
    // The score is what the video shows without its keys.
    const auto score = Renderer(a).frame(plan.scoreOnly(), 6000);
    CHECK(score.size() == QSize(1920, 1080) && plan.scoreOnly().stage == 1080);
    CHECK(plan.scoreOnly().scenes == plan.scenes);
    s.score = false;
    const auto without = upright.frame(plan, s, 6000);
    CHECK(without != with && upright.spots()[Thumbnail::Figure].area.height() == 0);
    CHECK(Upright(a).frame(plan, s, 6000) == without); // whatever was drawn before
    s.score = true;
    CHECK(upright.frame(plan, s, 6000) == with);
    CHECK(upright.frame(plan, s, 6400) != with); // the notes move
    {
        // The strip is there even if the video has only the moving notes, all the time or in one act.
        auto bare = e;
        bare.visual.place = Visual::Alone;
        const auto lone = arrange(a, bare);
        auto high = e;
        high.visual.share = 35;
        const auto below = cut(arrange(a, high), s, a), drawn = cut(lone, s, a);
        CHECK(lone.scenes.size() == 1 && drawn.scenes == below.scenes);
        CHECK(upright.frame(drawn, s, 6000) == upright.frame(below, s, 6000));
        CHECK(drawn.from == below.from && drawn.to == below.to && drawn.intro == lone.intro);
        auto hidden = s;
        hidden.score = false;
        CHECK(cut(lone, hidden, a).scenes == lone.scenes);
        hidden = s;
        hidden.behind = Shorts::Enlarged;
        CHECK(cut(lone, hidden, a).scenes == lone.scenes);
        auto mixed = e;
        mixed.acts.resize(1);
        static_cast<Appearance &>(mixed.acts[0]) = bare;
        mixed.acts[0].ms = 8000;
        CHECK(cut(arrange(a, mixed), s, a).part(1).edit.printed());
        Assets sounds;
        sounds.notes = a.notes;
        sounds.duration = a.duration;
        CHECK(!cut(arrange(sounds, e), s, sounds).edit.printed());
    }
    // Before the music there are only the keys at rest and the texts.
    const auto spot = strip.center().toPoint();
    CHECK(upright.frame(plan, s, 500).copy(QRect(spot - QPoint(200, 20), QSize(400, 40))) !=
          with.copy(QRect(spot - QPoint(200, 20), QSize(400, 40))));
    // A piece without a printed score has no strip.
    e.visual.place = Visual::Alone;
    upright.frame(arrange(a, e), s, 6000);
    CHECK(upright.spots()[Thumbnail::Figure].area.height() == 0);
    // With two appearances, and in 4K
    e.visual.place = Visual::Below;
    Act act;
    static_cast<Appearance &>(act) = e;
    act.backdrop.mesh = 9;
    act.ms = 8000;
    act.own = true;
    act.entrance.fade = 1000;
    e.acts = {act};
    const auto both = arrange(a, e);
    for (int ms : {9000, 10400, 12000})
        CHECK(upright.frame(both, s, ms) == Upright(a).frame(both, s, ms));
    CHECK(Upright(a, 2).frame(both, s, 9000).size() == Shorts::size * 2);
    s.finale.design = 1;
    CHECK(!upright.frame(cut(both, s, a), s, 21000).isNull());
}

static void checkMoods() {
    Assets a;
    fillPiece(a);
    a.music.loudness = {{0, -1}, {8000, -1}, {8000, 1}, {20000, 1}};
    a.music.keys = {{0, 0}, {12000, 3}};
    Edit e;
    e.fade = e.intro = 0;
    const auto at = [&](const Edit &edit, int ms) {
        return Renderer(a).frame(arrange(a, edit), ms, 320).pixelColor(3, 3);
    };
    const auto light = [](const QColor &c) { return tintOf(c).light; };
    const auto usual = at(e, 1000);
    CHECK(usual == Qt::white && e.plain());
    e.backdrop.dynamics = true;
    CHECK(!e.plain() && light(at(e, 1000)) < .9 && light(at(e, 1000)) > .8);
    CHECK(light(at(e, 11000)) > .995); // white paper cannot be lighter
    CHECK(light(at(e, 8000)) > light(at(e, 1000)) && light(at(e, 8000)) < light(at(e, 11000)));
    const auto half = light(at(e, 1000));
    e.backdrop.sway = 100;
    CHECK(light(at(e, 1000)) < half);
    e.backdrop.sway = 0;
    CHECK(at(e, 1000) == Qt::white);
    e.backdrop.sway = 50;
    for (int mesh : {2, 9}) { // a pale and a dark one
        e.backdrop.mesh = mesh;
        e.backdrop.dynamics = e.backdrop.keys = false;
        const auto calm = at(e, 11000);
        e.backdrop.dynamics = true;
        CHECK(light(at(e, 1000)) < light(at(e, 11000)) - .05);
        e.backdrop.dynamics = false;
        e.backdrop.keys = true;
        // The first key leaves the colours alone, the next one turns them by 90 degrees.
        CHECK(contrast(at(e, 1000), calm) < 1.03);
        const auto before = tintOf(at(e, 1000)), after = tintOf(at(e, 15000));
        const double turn = std::fmod(after.hue - before.hue + 720, 360);
        CHECK(turn > 65 && turn < 115 && qAbs(after.light - before.light) < .03);
    }
    // What sounds makes it lighter, and it goes back when nothing does.
    e.backdrop = {};
    a.notes = {{2000, 2400, 36, 100, 0}, {2000, 2400, 60, 80, 0}, {6000, 6300, 84, 40, 0}};
    for (const int mesh : {-1, 2, 9}) {
        e.backdrop.mesh = mesh;
        e.backdrop.sounds = true;
        CHECK(light(at(e, 2400)) > light(at(e, 1900)) + .01 && light(at(e, 2400)) > light(at(e, 5900)));
        CHECK(qAbs(light(at(e, 11000)) - light(at(e, 500))) < .004);
        e.backdrop.breath = 0;
        const auto still = at(e, 2400);
        e.backdrop.sounds = false;
        CHECK(still == at(e, 2400));
        e.backdrop.breath = 40;
    }
    checkBreath();
    a.notes.clear();
    // White paper gets a trace of colour that turns with the key.
    e.backdrop = {};
    e.backdrop.keys = true;
    const auto first = tintOf(at(e, 1000)), second = tintOf(at(e, 15000));
    CHECK(first.light > .93 && first.chroma > .006 && first.chroma < .05);
    CHECK(second.chroma > .006 && qAbs(std::fmod(second.hue - first.hue + 720, 360) - 90) < 35);
    // The keys of the piano stay as they are, and the order of the frames does not matter.
    e.piano.on = true;
    e.backdrop.dynamics = true;
    const auto plan = arrange(a, e);
    Renderer one(a), two(a);
    const auto late = one.frame(plan, 15000, 320);
    for (int ms : {1000, 8100, 11500, 15000})
        CHECK(two.frame(plan, ms, 320).copy(0, 155, 320, 24) == late.copy(0, 155, 320, 24));
    CHECK(two.frame(plan, 15000, 320) == late);
    // Nothing happens in a score that does not say anything.
    a.music = {};
    e.piano.on = false;
    CHECK(at(e, 1000) == Qt::white);
}

static void checkForce() {
    Assets a;
    fillPiece(a);
    a.notes = {{1000, 3000, 40, 33, 0}, {1000, 3000, 64, 80, 0}, {1000, 3000, 88, 112, 0}};
    Edit e;
    e.intro = e.fade = 0;
    e.backdrop.mesh = 9;
    e.piano.on = true;
    e.piano.bar = e.piano.sparks = e.piano.smoke = 0;
    // The light above a key between two heights, as more than there is without a note
    const auto lit = [&](int key, int low, int high) {
        const auto plan = arrange(a, e);
        Renderer r(a);
        const auto image = r.frame(plan, 1400, 960), calm = r.frame(plan, 500, 960);
        const int x = (key == 40 ? 11 : key == 64 ? 25 : 39) * 960 / 52 + 9, edge = plan.stage / 2;
        qint64 sum = 0;
        for (int y = edge - high; y < edge - low; ++y)
            for (int dx = -4; dx <= 4; ++dx)
                sum += qGray(image.pixel(x + dx, y)) - qGray(calm.pixel(x + dx, y));
        return sum;
    };
    const auto softUsual = lit(40, 0, 20), loudUsual = lit(88, 0, 20), farUsual = lit(88, 100, 160);
    e.piano.taller = true;
    CHECK(lit(88, 100, 160) > farUsual * 1.3 && lit(40, 60, 120) < lit(88, 60, 120) / 4);
    e.piano.taller = false;
    e.piano.brighter = true;
    CHECK(lit(40, 0, 20) < softUsual * .7 && lit(88, 0, 20) >= loudUsual);
    CHECK(lit(40, 0, 20) < lit(64, 0, 20) && lit(64, 0, 20) < lit(88, 0, 20));
}

// The title in a design of the program: its words, its motion and when it stands still.
static void checkOpening() {
    Assets a;
    fillPiece(a);
    a.credits.title = "題";
    a.music.composer = "人";
    a.music.arranger = "編曲 別の人";
    a.music.subtitle = "副題";
    CHECK(wordsOf(a, Opening{}).title == "題" && wordsOf(a, Opening{}).subtitle == "副題");
    CHECK(wordsOf(a, Opening{}).credit.contains("人") && wordsOf(a, Opening{}).credit.count("編曲") == 1);
    Opening own;
    own.named = true;
    own.title = "自分の題";
    own.maker = "作った人";
    CHECK(wordsOf(a, own) == own);
    a.credits.title.clear();
    a.source = "C:/曲/無題.msczchan";
    CHECK(wordsOf(a, Opening{}).title == "無題");
    Edit e;
    e.fadeIn = false;
    const auto frame = [&](const Edit &edit, int ms) {
        return Renderer(a).frame(arrange(a, edit), ms, 320);
    };
    const auto blank = countInk(frame(e, 1900), Qt::white);
    const auto alike = [](const QImage &x, const QImage &y) { // but for the very end of a movement
        int most = 0;
        for (int row = 0; row < x.height(); ++row)
            for (int k = 0; k < x.width(); ++k)
                most = qMax(most, qAbs(qGray(x.pixel(k, row)) - qGray(y.pixel(k, row))));
        return most < 8;
    };
    for (int design = 1; design < designs().size(); ++design) {
        e.opening.design = design;
        const auto plan = arrange(a, e);
        const int still = TitleCard::settled(e.opening, plan.intro),
                  there = TitleCard::complete(e.opening, plan.intro);
        CHECK(there > 300 && there < plan.intro);
        const auto complete = frame(e, there);
        // It begins without its words, and either stands still or never stops.
        CHECK(complete != frame(e, 0));
        CHECK(still == TitleCard::never || (still == there && alike(frame(e, 1690), complete)));
        // Without motion it is there at once.
        e.opening.motion = Opening::still;
        CHECK(TitleCard::settled(e.opening, plan.intro) == 0 && frame(e, 0) == frame(e, 1200));
        e.opening.motion = 0;
    }
    e.opening.design = 1;
    // A title that comes in by itself needs no fade before it, but the printed one does.
    e.fadeIn = true;
    CHECK(!arrange(a, e).change(0) || arrange(a, e).change(0).from != Change::Blank);
    e.opening = {};
    CHECK(arrange(a, e).change(0).from == Change::Blank && blank > 0);
    // While it is not played, the beginning shows the complete title.
    e.opening.design = 3;
    auto plan = arrange(a, e);
    CHECK(stillAt(plan, 700) == 700 && plan.edit.fadeIn);
    CHECK(stillAt(plan, 0) == TitleCard::complete(e.opening, plan.intro) && !plan.edit.fadeIn);
    e.intro = 0;
    plan = arrange(a, e);
    CHECK(stillAt(plan, 0) == 0);
    // A score without a printed title can have one of these.
    a.headerEnd = 0;
    e.intro = 1500;
    CHECK(arrange(a, e).intro == 1500);
    e.opening.design = 0;
    CHECK(arrange(a, e).intro == 0);
    // A template brings the design. What it says belongs to the piece and its maker.
    Edit piece;
    piece.opening = own;
    piece.opening.icon = "icon.png";
    Edit look;
    look.opening.design = 7;
    look.opening.colour = 4;
    look.opening.title = "他人の題";
    look.opening.maker = "他人";
    const auto both = restyled(piece, look).opening;
    CHECK(both.design == 7 && both.colour == 4 && both.title == own.title && both.maker == own.maker);
    CHECK(both.icon == "icon.png" && both.named);
    // An icon that is gone is told, not ignored.
    e.opening = piece.opening;
    e.opening.design = 25;
    a.headerEnd = 100;
    CHECK(fails([&] { frame(e, 1000); }));
}

// Where a look comes from is kept apart from the look itself.
static void checkOrigins() {
    for (auto kind : Templates::kinds)
        for (const auto &look : Templates::presets(kind)) {
            auto edit = Templates::apply(kind, {}, look);
            CHECK(Templates::originIn(kind, edit) == look.key && Templates::fits(kind, edit, look));
            Templates::originIn(kind, edit).clear();
            CHECK(Templates::fits(kind, edit, look) && Templates::match(kind, edit) == look.key);
            (kind == Templates::Video        ? edit.margin
             : kind == Templates::Thumbnails ? edit.cover.blur
                                             : edit.shorts.blur) = 3;
            CHECK(!Templates::fits(kind, edit, look));
        }
    QTemporaryDir dir;
    Assets a;
    a.hash = QString(64, 'a');
    a.source = dir.filePath("a.msczchan");
    Edit e;
    e.origin = "preset/cherry";
    e.cover.origin = "own/私の";
    e.opening = {9, 4, 5, "Zen Old Mincho", "Questrial", true, "題", "副", "作", "名", {}, Opening::Soft};
    e.opening.icon = dir.filePath("顔.png");
    e.piano.keys = true;
    saveProject(a, e, dir.filePath("a.svchan"));
    CHECK(loadProject(dir.filePath("a.svchan")).edit == e);
}

// With a new key the light of the piano turns in the same direction as the background.
static void checkKeyLight() {
    Assets a;
    fillPiece(a);
    a.music.keys = {{0, 0}, {12000, 3}};
    a.notes = {{1000, 3000, 64, 100, 0}, {15000, 17000, 64, 100, 0}};
    Edit e;
    e.intro = e.fade = 0;
    e.backdrop.mesh = 9;
    e.piano.on = true;
    e.piano.colour = 13;
    const auto lit = [&](int ms) {
        const auto plan = arrange(a, e);
        return tintOf(
            Renderer(a).frame(plan, ms, 960).pixelColor(25 * 960 / 52 + 9, plan.stage / 2 + 60));
    };
    const auto same = [](const Tint &x, const Tint &y) {
        return qAbs(std::remainder(x.hue - y.hue, 360)) < 8;
    };
    CHECK(same(lit(1400), lit(15400)));
    e.piano.keys = true;
    const auto first = lit(1400), second = lit(15400);
    const double turn = std::fmod(second.hue - first.hue + 720, 360);
    CHECK(turn > 60 && turn < 120);
    a.music.keys = {{0, 0}};
    CHECK(same(lit(1400), lit(15400)));
}

static void checkEnding() {
    Assets a;
    fillPiece(a);
    Edit e;
    e.count = 1;
    CHECK(arrange(a, e).outro == 0 && arrange(a, e).duration == 22000);
    const auto before = encodeEdit(e, {});
    CHECK(!before.contains("endCard") && decodeEdit(before, {}).ending == Ending{}); // older files
    e.ending.design = 1;
    e.ending.lasts = 8000;
    const auto plan = arrange(a, e);
    const int last = int(plan.scenes.size()) - 1;
    CHECK(plan.duration == 30000 && plan.musicEnd() == 22000 && plan.sceneEnd(last) == 22000);
    CHECK(plan.index(21999) == last && plan.index(22000) == Change::Closing);
    CHECK(plan.inMusic(21999) && !plan.inMusic(22000) && !plan.inMusic(0) && plan.inMusic(plan.intro));
    // The music does not fade into the card, but the card comes in and fades out at the very end.
    CHECK(!plan.change(21999));
    const auto in = plan.change(22000), out = plan.change(29999);
    CHECK(in.from == last && in.to == Change::Closing && in.start == 22000 && in.length == e.fade);
    CHECK(out.from == Change::Closing && out.to == Change::Blank && out.start + out.length == 30000);
    // Steps from screen to screen reach it and lead back.
    CHECK(plan.adjacent(21000, 1) == 22000 && plan.adjacent(25000, 1) == 25000);
    CHECK(plan.adjacent(25000, -1) == plan.sceneStart(last));
    CHECK(plan.soundAt(25000) < 0 || plan.soundAt(25000) >= a.duration);
    // Its clock waits for the transition.
    CHECK(plan.closingTime(22000) == 0 && plan.closingTime(29000) == 7000 - plan.closingLead());
    // The last measures end with the music, and everything includes the card.
    auto straight = a.music;
    straight.bars.resize(8);
    CHECK(cut(plan, {Extent::Bars, 3, 8}, straight).to == 22000 &&
          cut(plan, Extent{}, a.music).to == 30000);
    // Shorts leave it out.
    const auto brief = upToMusic(plan);
    CHECK(brief.duration == 22000 && brief.to == 22000 && brief.index(21999) == last &&
          brief.change(21999).to == Change::Blank && !brief.edit.ending.on());
    // The pictures: something is there with every design, and it differs from the others.
    const auto frame = [&](const Edit &edit, int ms) {
        return Renderer(a).frame(arrange(a, edit), ms, 320);
    };
    QList<QImage> seen;
    e.fadeOut = false;
    for (int design = 1; design < endings().size(); ++design) {
        e.ending.design = design;
        const auto shown = arrange(a, e);
        const int there = 22000 + shown.closingLead() + TitleCard::complete(e.ending, shown.outro);
        CHECK(there > 22300 && there < 26000);
        const auto complete = frame(e, there);
        CHECK(countInk(complete, Qt::white) > 100 && !seen.contains(complete));
        CHECK(complete != frame(e, 22000 + e.fade));
        seen.append(complete);
        e.ending.motion = Opening::still;
        CHECK(frame(e, 25000) == frame(e, 29000));
        e.ending.motion = 0;
        // What counts as still looks the same as when it is drawn anew.
        if (TitleCard::settled(e.ending, shown.outro) != TitleCard::never) {
            Renderer kept(a);
            kept.frame(shown, there, 320);
            CHECK(kept.frame(shown, 25500, 320) == frame(e, 26500));
        }
    }
    // The order in which frames are drawn does not matter.
    e.ending.design = 9;
    const auto moving = arrange(a, e);
    Renderer one(a), two(a);
    QList<QImage> forwards;
    const QList<int> times{21500, 22100, 22400, 22900, 24000, 29000};
    for (int ms : times)
        forwards.append(one.frame(moving, ms, 320));
    for (qsizetype i = times.size(); i-- > 0;)
        CHECK(two.frame(moving, times[i], 320) == forwards[i]);
    // The texts, the places and the button can go one by one.
    const auto whole = frame(e, 25000);
    for (auto alter : std::initializer_list<void (*)(Ending &)>{[](Ending &x) { x.videos = 0; },
                                                                [](Ending &x) { x.videos = 2; },
                                                                [](Ending &x) { x.button = false; },
                                                                [](Ending &x) {
                                                                    x.named = true;
                                                                    x.title = "またね";
                                                                },
                                                                [](Ending &x) { x.named = true; }}) {
        auto other = e;
        alter(other.ending);
        CHECK(frame(other, 25000) != whole);
    }
    // What is saved comes back, and numbers out of range are refused or bounded.
    e.ending = {.design = 12,
                .motion = 2,
                .colour = 3,
                .japanese = "Zen Old Mincho",
                .latin = "Limelight",
                .lasts = 15000,
                .videos = 2,
                .button = false,
                .named = true,
                .title = "ありがとう",
                .subtitle = "",
                .heading = "次の曲"};
    CHECK(decodeEdit(encodeEdit(e, {}), {}).ending == e.ending);
    auto wrong = encodeEnding(e.ending);
    wrong["design"] = 1000;
    wrong["videos"] = -1;
    const auto refused = [&] {
        try {
            const auto read = decodeEnding(wrong);
            return read.design < endings().size() && read.videos >= 0;
        } catch (const QString &) {
            return true;
        }
    };
    CHECK(refused());
    // A template brings the look. What it says stays for the next videos.
    Edit look;
    look.ending = {.design = 5, .motion = 1, .colour = 7, .lasts = 5000, .videos = 0, .title = "他人"};
    const auto both = restyled(e, look).ending;
    CHECK(both.design == 5 && both.motion == 1 && both.colour == 7 && both.japanese.isEmpty());
    CHECK(both.title == "ありがとう" && both.lasts == 15000 && both.videos == 2 && !both.button);
    CHECK(Templates::only(Templates::Video, e).ending.title.isEmpty());
    // The usual words, until others are entered. Those may be empty.
    CHECK(!wordsOf(Ending{}).title.isEmpty() && !wordsOf(Ending{}).heading.isEmpty());
    CHECK(wordsOf(e.ending).subtitle.isEmpty() && wordsOf(e.ending).title == "ありがとう");
    // Hidden marks change where a text breaks, not what it says.
    auto shown = phrased("ご視聴ありがとうございました");
    CHECK(shown.remove(QChar(0x2060)) == "ご視聴ありがとうございました");
    // A chapter of its own
    e.ending.design = 1;
    const auto chapters = chaptersOf(a, arrange(a, e), {});
    CHECK(chapters.last().mark == Chapter::ending && chapters.last().seconds == 22);
    // All templates but the simplest one have a card in the style of their title.
    for (const auto &preset : Templates::presets(Templates::Video))
        CHECK((preset.edit.ending.design > 0) == (preset.edit.opening.design > 0));
}

static void checkSharing() {
    using namespace Templates;
    QTemporaryDir dir, first, second;
    QImage picture(40, 30, QImage::Format_RGB32);
    picture.fill(QColor(200, 210, 240));
    const auto background = dir.filePath("背景 1.png"), figure = dir.filePath("人物.png");
    CHECK(picture.save(background) && picture.save(figure));
    Gallery::folder = first.path();
    Edit edit;
    edit.fade = 700;
    edit.maskPath = Gallery::files(Gallery::Transitions)[1];
    edit.backdrop.picture = background;
    edit.backdrop.over = {figure, 2, 35, Overlay::Tiles, 60, 5, -5, 10, 20};
    edit.piano.on = edit.piano.taller = true;
    edit.keys[5] = {120, 0, 0};
    edit.shorts.title = "秘密";
    edit.opening = {.design = 7, .colour = 4, .named = true, .title = "秘密", .maker = "秘密の人"};
    edit.opening.icon = figure;
    edit.audioPath = dir.filePath("音声.wav");
    edit.cover.figure = figure;
    edit.cover.mesh = 3;
    const auto file = dir.filePath("淡い 青.svtemplate"), cover = dir.filePath("表紙.svtemplate");
    share(Video, edit, file);
    share(Thumbnails, edit, cover);
    QFile written(file);
    CHECK(written.open(QIODevice::ReadOnly));
    const auto bytes = written.readAll();
    written.close();
    // Nothing about the piece or this computer
    CHECK(!bytes.contains("秘密") && !bytes.contains("音声") &&
          !bytes.contains(QDir::homePath().toUtf8()) && !bytes.contains(dir.path().toUtf8()));
    // On another computer, where the images are not
    CHECK(QFile::remove(background) && QFile::remove(figure));
    Gallery::folder = second.path();
    const auto [kind, look] = receive(file);
    CHECK(kind == Video && look.name == "淡い 青" && look.edit.fade == 700 && look.edit.piano.taller);
    CHECK(look.edit.maskPath == edit.maskPath && look.edit.backdrop.picture.startsWith(second.path()) &&
          QImage(look.edit.backdrop.picture).pixelColor(3, 3) == QColor(200, 210, 240));
    auto over = look.edit.backdrop.over;
    CHECK(over.picture.startsWith(second.path()) && QFileInfo::exists(over.picture));
    over.picture = figure;
    CHECK(over == edit.backdrop.over);
    CHECK(look.edit.opening == Opening({.design = 7, .colour = 4}));
    CHECK(look.edit.keys.isEmpty() && look.edit.cover == Cover{} && look.edit.shorts == Shorts{});
    const auto drawn = receive(cover);
    CHECK(drawn.first == Thumbnails && drawn.second.edit.cover.mesh == 3 &&
          QFileInfo::exists(drawn.second.edit.cover.figure));
    edit.shorts.decor = Decors::Marker;
    edit.shorts.finale = {.design = Finales::Card, .named = true, .title = "秘密"};
    share(Uprights, edit, cover);
    const auto layout = receive(cover);
    CHECK(layout.first == Uprights && layout.second.edit.shorts.decor == Decors::Marker);
    CHECK(layout.second.edit.shorts.finale == Finale{.design = Finales::Card});
    // Again, and another one with the same name
    CHECK(receive(file).second.name == "淡い 青" && own(Video).size() == 1);
    edit.backdrop = {};
    edit.fade = 100;
    share(Video, edit, file);
    CHECK(receive(file).second.name == "淡い 青 (2)" && own(Video).size() == 2);
    CHECK(find(Video, "own/淡い 青")->edit.fade == 700);
    // The name of one that comes with the program
    share(Video, edit, dir.filePath("シンプル.svtemplate"));
    CHECK(receive(dir.filePath("シンプル.svtemplate")).second.name != presets(Video).first().name);
    // Damaged and dangerous files
    const auto refused = [&](auto change) {
        auto obj = QJsonDocument::fromJson(bytes).object();
        change(obj);
        const auto bad = dir.filePath("bad.svtemplate");
        QFile out(bad);
        CHECK(out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(obj).toJson()) > 0);
        out.close();
        return fails([&] { receive(bad); });
    };
    const auto image = [](QJsonObject &obj, const QString &key, const QString &value) {
        auto images = obj["images"].toObject();
        auto one = images["background"].toObject();
        one[key] = value;
        images["background"] = one;
        obj["images"] = images;
    };
    CHECK(!refused([](auto &) {}));
    CHECK(refused([](auto &o) { o = {}; }) && refused([](auto &o) { o["version"] = 2; }));
    CHECK(refused([](auto &o) { o["kind"] = "other"; }) && refused([](auto &o) { o["settings"] = 5; }));
    CHECK(refused([&](auto &o) { image(o, "data", "AAAA"); }));
    CHECK(refused([&](auto &o) { image(o, "name", "a.exe"); }));
    CHECK(refused([](auto &o) {
        auto settings = o["settings"].toObject();
        settings["mask"] = "C:/Windows/x.png"; // reads nothing from this computer
        o["settings"] = settings;
    }));
    CHECK(!refused([&](auto &o) {
        o["name"] = "上へ";
        image(o, "name", "../../上.png");
    }));
    CHECK(find(Video, "own/上へ")->edit.backdrop.picture.startsWith(second.path() + "/backgrounds"));
    CHECK(fails([&] { receive(dir.filePath("none.svtemplate")); }));
    Gallery::folder.clear();
}

// Projects, transitions and the plan of a whole video
static void checkEverything() {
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
    a.source = a.temp->filePath("test.msczchan");
    QString file = a.temp->filePath("test.svchan");
    e.keys[4000] = {110, -3, 1};
    e.reverse = true;
    e.fade = 600;
    e.titleZoom = 80;
    e.fadeOut = false;
    e.markFirst = false;
    e.groups[5] = 4;
    e.audioPath = a.temp->filePath("演奏 音源.flac");
    e.audioStart = -250;
    e.audioEnd = 9000;
    e.maskPath = a.temp->filePath("mask.png");
    e.cover.named = true;
    e.cover.title = "題";
    e.cover.subtitle = "副題";
    e.cover.japanese = "Meiryo";
    e.cover.latin = "Georgia";
    e.cover.figure = a.temp->filePath("人物.png");
    e.cover.mesh = 3;
    e.cover.first = 4;
    e.cover.blur = 40;
    e.cover.strength = 200;
    e.cover.tilt = 0;
    e.cover.titlePose = {90, 125, 0};
    e.cover.titleAlign = Cover::Right;
    e.cover.subtitlePose = {20, Cover::automatic, 1000};
    e.cover.subtitleAlign = Cover::Centre;
    e.cover.low = true;
    e.cover.shadow = 10;
    e.cover.shadowFar = 20;
    e.cover.fade = 30;
    e.cover.fadeHeight = 40;
    e.cover.figurePose = {400, -5, 7};
    e.backdrop = {5, a.temp->filePath("背景.jpg"), 15, 70, Backdrop::White, true, true, 80};
    e.piano = {true, a.temp->filePath("曲.mid"), -1200, 30, 3, 10, 20, 30, 0, true, true};
    e.extent = {Extent::Bars, 3, 9, 10, 20};
    e.shorts.named = true;
    e.shorts.title = "縦";
    e.shorts.titlePose = {90, 125, 0};
    e.shorts.titleAlign = Wording::Right;
    e.shorts.place = Shorts::Below;
    e.shorts.extent = {Extent::Times, 1, 1, 500, 9000};
    e.shorts.video = {150, 5, -20};
    e.shorts.corner = e.shorts.shadow = e.shorts.blur = e.shorts.strength = 33;
    e.shorts.zoom = 200;
    e.shorts.light = 20;
    e.shorts.ink = Backdrop::White;
    e.caption = {
        true,   "題", "副", "曲", "編", "詞", "自分の題", "文\n二行", {{-1, "Intro"}, {3, "サビ"}},
        {-2, 4}};
    QImage mask(2, 1, QImage::Format_RGB32);
    mask.setPixelColor(0, 0, Qt::black);
    mask.setPixelColor(1, 0, Qt::white);
    CHECK(mask.save(e.maskPath));
    saveProject(a, e, file);
    CHECK(loadProject(file).edit == e);
    // Projects used to have one font for all letters and one size for both texts.
    QFile written(file);
    CHECK(written.open(QIODevice::ReadWrite));
    auto older = QJsonDocument::fromJson(written.readAll()).object();
    auto cover = older["thumbnail"].toObject();
    for (QString key : {"latinFont", "titlePlace", "subtitlePlace", "characterPose", "lowerLeft",
                        "shadow", "characterFade", "notes"})
        cover.remove(key);
    cover["textZoom"] = 70;
    cover["characterZoom"] = 120;
    cover["characterX"] = -5;
    cover["characterY"] = 7;
    older["thumbnail"] = cover;
    CHECK(written.seek(0) && written.resize(0) && written.write(QJsonDocument(older).toJson()) > 0);
    written.close();
    const auto old = loadProject(file).edit.cover;
    // Without a thumbnail in the file it is the usual one, whose notes were darker.
    auto untouched = older;
    untouched.remove("thumbnail");
    QFile again(file);
    CHECK(again.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
          again.write(QJsonDocument(untouched).toJson()) > 0);
    again.close();
    const auto before = loadProject(file).edit;
    Cover darker;
    darker.strength = 100;
    CHECK(before.cover == darker &&
          Templates::plain(Templates::Thumbnails, before)); // still follows a template
    saveProject(a, {}, file);
    CHECK(loadProject(file).edit.cover == Cover{});
    // With a character the texts were smaller and at the lower left.
    CHECK(old.strength == 100 && old.tilt == 14); // as they always were
    CHECK(old.latin == "Meiryo" && old.figurePose == Pose({120, -12, 7}) && old.low && !old.fade);
    CHECK(old.titlePose == Pose({55, Cover::automatic, Cover::automatic}) &&
          old.subtitlePose == Pose({49, Cover::automatic, Cover::automatic}));
    for (int bad : {-4, int(meshes().size())}) {
        cover["mesh"] = bad;
        older["thumbnail"] = cover;
        bool refused = false;
        try {
            decodeEdit(older, a.temp->path());
        } catch (const QString &) {
            refused = true;
        }
        CHECK(refused);
    }
    cover["mesh"] = 3;
    for (const auto &bad : {QJsonArray{201, 14}, QJsonArray{100, 31}, QJsonArray{100, -1}}) {
        cover["notes"] = bad;
        older["thumbnail"] = cover;
        CHECK(fails([&] { decodeEdit(older, a.temp->path()); }));
    }
    for (auto [part, key, bad] : {std::tuple{"backdrop", "mesh", -2},
                                  {"backdrop", "mesh", int(gradients().size())},
                                  {"backdrop", "blur", 101},
                                  {"backdrop", "strength", -1},
                                  {"backdrop", "ink", 3},
                                  {"piano", "height", 11},
                                  {"piano", "height", 36},
                                  {"piano", "colour", Piano::colours},
                                  {"piano", "smoke", 101},
                                  {"piano", "shiftMs", Piano::farthest + 1},
                                  {"backdrop", "sway", 101},
                                  {"extent", "kind", 3},
                                  {"shorts", "zoom", 99},
                                  {"shorts", "light", 51},
                                  {"shorts", "texts", 3}}) {
        auto changed = encodeEdit(e, a.temp->path());
        auto inner = changed[part].toObject();
        CHECK(inner.contains(key));
        inner[key] = bad;
        changed[part] = inner;
        CHECK(fails([&] { decodeEdit(changed, a.temp->path()); }));
    }
    // Projects from before these settings
    CHECK(!encodeEdit({}, a.temp->path()).contains("piano") &&
          decodeEdit(encodeEdit({}, a.temp->path()), a.temp->path()) == Edit{});
    e.audioPath.clear();
    e.backdrop = {};
    e.piano = {};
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
    // Quick in the middle, slow at both ends
    CHECK(grey(end - 270) < 40 && grey(end - 200) < grey(end - 150) &&
          grey(end - 150) < grey(end - 100) && grey(end - 30) > 245);
    e.fadeIn = e.fadeOut = false;
    plan = arrange(a, e);
    // Between the title and the score there is always one.
    CHECK(!plan.change(0) && plan.change(2000).from == Change::Title && plan.change(4000) &&
          !plan.change(end - 1));
    e.intro = 0;
    plan = arrange(a, e);
    CHECK(!plan.change(0) && plan.change(2000).from == 0);
    e.fadeIn = true;
    CHECK(arrange(a, e).change(0).from == Change::Blank);
    e.fadeIn = false;
    e.intro = 2000;
    plan = arrange(a, e);
    CHECK(grey(0) < 20 && grey(end - 1) < 20);
    e.fade = 0;
    e.fadeIn = e.fadeOut = true;
    plan = arrange(a, e);
    CHECK(!plan.change(0) && !plan.change(4000) && !plan.change(end - 1));
    e.fade = 5000; // longer than the screens
    plan = arrange(a, e);
    CHECK(plan.change(0).length == 2000 && plan.change(2000).length == 2000);
    CHECK(plan.change(4000).length == 3500 && plan.change(end - 1).start == 7500);
}

// Ways from one screen to the next that move the screens, and the curves of everything that moves.
static void checkPassages() {
    for (const auto curve : {Pace::arrive, Pace::leave, Pace::rush, Pace::calm, Pace::spring}) {
        CHECK(curve(0) == 0 && qAbs(curve(1) - 1) < 1e-9 && curve(-1) == 0 && qAbs(curve(2) - 1) < 1e-9);
        for (double part = 0; part < 1; part += .01)
            CHECK(curve(part) > -.2 && curve(part) < 1.2);
    }
    CHECK(Pace::arrive(.2) > .5 && Pace::leave(.2) < .1 && Pace::rush(.25) < .15 && Pace::rush(.75) > .9);

    // Two screens with a piano below them, which has to stay where it is.
    const QSize size(160, 90);
    const int rows = 60;
    for (const auto format : {QImage::Format_RGB32, QImage::Format_ARGB32_Premultiplied}) {
        const auto screen = [&](const QColor &ink, const QRect &box) {
            QImage image(size, format);
            image.fill(format == QImage::Format_RGB32 ? Qt::white : Qt::transparent);
            QPainter painter(&image);
            painter.fillRect(box, ink);
            painter.fillRect(0, rows, 160, 30, Qt::darkGray);
            return image;
        };
        const auto from = screen(Qt::red, {20, 10, 40, 30}), to = screen(Qt::blue, {90, 20, 40, 30});
        const auto below = [&](const QImage &image) { return image.copy(0, rows, 160, 30); };
        const auto far = [](const QImage &a, const QImage &b) {
            int most = 0;
            for (int y = 0; y < a.height(); ++y)
                for (int x = 0; x < a.width(); ++x) {
                    const auto l = a.pixel(x, y), r = b.pixel(x, y);
                    most = qMax(most, qMax(qAbs(qRed(l) - qRed(r)), qAbs(qBlue(l) - qBlue(r))));
                }
            return most;
        };
        for (int way = 0; way < travels().size(); ++way)
            for (int pace : {int(Edit::Lively), int(Edit::Gentle), int(Edit::Steady)}) {
                Edit e;
                e.travel = way;
                e.pace = pace;
                const auto at = [&](double part) {
                    auto next = to;
                    Passage(e, {}, part, rows).draw(next, from);
                    return next;
                };
                CHECK(far(at(1), to) < 3 && far(at(.999), to) < 90);
                CHECK(at(.5) != to && at(.5) != from);
                if (way)
                    CHECK(below(at(.3)) == below(to));
            }
    }
    // The way is saved. What does not exist is not.
    QTemporaryDir dir;
    Edit e;
    e.travel = int(travels().size()) - 1;
    e.pace = Edit::Gentle;
    e.sheets = 2;
    CHECK(decodeEdit(encodeEdit(e, dir.path()), dir.path()) == e);
    auto odd = encodeEdit(e, dir.path());
    for (const auto &[name, value] : {std::pair{"travel", 999}, {"pace", -4}, {"sheets", 50}}) {
        auto wrong = odd;
        wrong[name] = value;
        bool refused = false;
        try {
            decodeEdit(wrong, dir.path());
        } catch (const QString &) {
            refused = true;
        }
        CHECK(refused);
    }
    odd.remove("travel");
    odd.remove("pace");
    odd.remove("sheets");
    const auto older = decodeEdit(odd, dir.path());
    CHECK(!older.travel && older.pace == Edit::Steady && !older.sheets);

    // Every sample of the list moves, and begins again where it ended.
    for (int way = 0; way < travels().size(); ++way) {
        Edit look;
        look.travel = way;
        CHECK(showPassage(look, {120, 68}, 0) != showPassage(look, {120, 68}, 450 + passageLasts / 2));
        CHECK(!showPassage(look, {120, 68}, -1).isNull());
    }
    // Every image has a heading, and so has every background.
    QSet<QString> shelves;
    for (const auto &image : Gallery::files(Gallery::Transitions))
        shelves.insert(Gallery::group(image));
    CHECK(shelves.size() == 4 && !shelves.contains(Gallery::group(dir.filePath("own.png"))));
    QSet<int> hues;
    for (const auto &ground : gradients()) {
        CHECK(ground.group() >= 0 && ground.group() < Gradient::groups);
        hues.insert(ground.group());
    }
    CHECK(hues.size() == Gradient::groups);
}

// This program also plays the notation program: "list" as 4.5 and 4.6, "single" as
// up to 4.4, which skips a list of files without an error, "silent" writes nothing.
constexpr auto enginePart = "SCORE_TEST_ENGINE";

static int playEngine(const QStringList &args) {
    const auto part = qgetenv(enginePart);
    const auto write = [](const QString &name, const QByteArray &bytes) {
        QFile f(name);
        CHECK(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size());
    };
    QStringList outputs;
    if (const auto at = args.indexOf("-o"); at > 0) {
        outputs.append(args.value(at + 1));
    } else {
        QFile jobs(args.value(args.indexOf("-j") + 1));
        CHECK(jobs.open(QIODevice::ReadOnly));
        for (const auto &job : QJsonDocument::fromJson(jobs.readAll()).array()) {
            const auto out = job.toObject()["out"];
            if (out.isString())
                outputs.append(out.toString());
            else if (part == "list")
                for (const auto &one : out.toArray())
                    outputs.append(one.toString());
        }
    }
    if (part == "silent")
        return 0;
    for (const auto &name : outputs) {
        if (name.endsWith(".svg")) {
            QByteArray lines;
            for (int y = 240; y < 265; y += 6)
                lines += QString("<polyline class='StaffLines' fill='none' stroke='#000000' "
                                 "points='60,%1 540,%1'/>")
                             .arg(y)
                             .toUtf8();
            write(name.chopped(4) + "-1.svg",
                  "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 600 840'>" + lines + "</svg>");
        } else if (name.endsWith(".mpos")) {
            write(name, "<score><elements><element id='0' x='200' y='800' sx='1600' sy='80' page='0'/>"
                        "</elements><events><event elid='0' position='0'/></events></score>");
        } else if (name.endsWith(".wav")) {
            constexpr quint32 rate = 8000, bytes = rate * 2 * 2;
            QByteArray wav;
            QDataStream to(&wav, QIODevice::WriteOnly);
            to.setByteOrder(QDataStream::LittleEndian);
            to.writeRawData("RIFF", 4);
            to << quint32(36 + bytes);
            to.writeRawData("WAVEfmt ", 8);
            to << quint32(16) << quint16(1) << quint16(1) << rate << quint32(rate * 2) << quint16(2)
               << quint16(16);
            to.writeRawData("data", 4);
            to << bytes;
            write(name, wav + QByteArray(bytes, 1));
        }
    }
    return 0;
}

static void checkEngines() {
    QTemporaryDir dir;
    const auto name = dir.filePath("a.mscx");
    QFile score(name);
    CHECK(score.open(QIODevice::WriteOnly) && score.write("<museScore/>") > 0);
    score.close();
    const auto open = [&](const char *part) {
        qputenv(enginePart, part);
        Progress job;
        return importFile(name, {QCoreApplication::applicationFilePath(), {}}, job);
    };
    for (const auto part : {"list", "single"}) {
        const auto a = open(part);
        CHECK(a->systems.size() == 1 && a->unit < 1 && a->duration == 2000);
        CHECK(qAbs(a->firstStaff - 240) < .01 && qAbs(a->systems[0].space - 6) < .01);
    }
    QString error;
    try {
        open("silent");
    } catch (const QString &e) {
        error = e;
    }
    CHECK(error.contains("何も書き出しませんでした") || error.contains("did not write any files"));
    qunsetenv(enginePart);
}

// The score without its line breaks, for a video in which it runs
static void checkLine() {
    const QByteArray notation =
        "<Staff><LayoutBreak><subtype>line</subtype></LayoutBreak><Measure/>"
        "<LayoutBreak><eid>a_b</eid><subtype>page</subtype></LayoutBreak>"
        "<LayoutBreak><subtype>section</subtype></LayoutBreak></Staff>"
        "<SystemLocks><systemLock/></SystemLocks><End/><LayoutBreak><subtype>line<";
    CHECK(withoutBreaks(notation) ==
          "<Staff><Measure/><LayoutBreak><subtype>section</subtype></LayoutBreak></Staff><End/>"
          "<LayoutBreak><subtype>line<");
    CHECK(withoutBreaks({}).isEmpty() && withoutBreaks("<LayoutBreak>") == "<LayoutBreak>");
    // A frame between measures would end the line there. What it says about playing stays.
    CHECK(withoutBreaks("<VBox><Text/></VBox><Measure/><TBox><VBox></VBox><TBox></TBox></TBox><Measure/>"
                        "<HBox><VBox></VBox></HBox>") == "<Measure/><Measure/><HBox></HBox>");
    CHECK(withoutBreaks(
              "<Measure/><VBox><LayoutBreak><subtype>page</subtype></LayoutBreak><LayoutBreak>"
              "<subtype>section</subtype><pause>2</pause></LayoutBreak><Text/></VBox><Measure/>") ==
          "<Measure/><HBox><width>0</width><LayoutBreak><subtype>section</subtype><pause>2</pause>"
          "</LayoutBreak></HBox><Measure/>");
    CHECK(withoutBreaks("<Measure/><VBox><Text/>") == "<Measure/><VBox><Text/>");

    // One staff with 24 measures, two notes in each, and an octave line above all of them
    QTemporaryDir dir;
    const auto write = [&](const QString &name, const QByteArray &bytes) {
        QFile f(dir.filePath(name));
        CHECK(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size());
        return f.fileName();
    };
    constexpr int measures = 24, wide = 240;
    QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 6000 300'>";
    for (int y = 100; y <= 124; y += 6)
        svg +=
            QString("<polyline class='StaffLines' fill='none' stroke='#000000' points='60,%1 5820,%1'/>")
                .arg(y)
                .toUtf8();
    svg += "<path class='Ottava' d='M70,86 L5800,86 L5800,88 L70,88 Z'/>";
    QByteArray places, when, notes, sounds;
    Assets a;
    const auto element = [](int id, double x, double width) {
        return QString("<element id='%1' x='%2' y='%3' sx='%4' sy='80' page='0'/>")
            .arg(id)
            .arg(x / .3)
            .arg(100 / .3)
            .arg(width / .3)
            .toUtf8();
    };
    const auto event = [](int id, int ms) {
        return QString("<event elid='%1' position='%2'/>").arg(id).arg(ms).toUtf8();
    };
    for (int i = 0; i < measures; ++i) {
        const double left = 60 + i * wide;
        places += element(i, left, wide);
        when += event(i, i * 1000);
        a.beats.append(i * 1000);
        for (int k : {0, 1}) {
            const double x = left + 60 + k * 100;
            svg += QString("<path class='Note' d='M%1,106 L%2,106 L%2,112 L%1,112 Z'/>")
                       .arg(x)
                       .arg(x + 7)
                       .toUtf8();
            notes += element(2 * i + k, x, 7);
            sounds += event(2 * i + k, i * 1000 + k * 500);
        }
    }
    const auto file = [](const QByteArray &elements, const QByteArray &events) {
        return "<score><elements>" + elements + "</elements><events>" + events + "</events></score>";
    };
    const auto page = write("line-1.svg", svg + "</svg>"), mpos = write("line.mpos", file(places, when)),
               spos = write("line.spos", file(notes, sounds));
    const auto line = readLine(a, {page}, mpos, spos);
    CHECK(line->systems.size() == 12 && line->measures.size() == measures &&
          line->bars.size() == measures);
    CHECK(line->pages.size() == line->systems.size() && line->steps.size() == 2 * measures);
    for (int i = 0; i < line->systems.size(); ++i) {
        const auto &part = line->systems[i];
        CHECK(part.follows == (i > 0) && part.page == i && qAbs(part.space - 6) < .01);
        // The octave line is in every part, a note only in its own and close to its edges.
        int heads = 0, others = 0;
        for (const auto &drawn : line->pages[i].drawn)
            (drawn.kind == Drawn::Head ? heads : others) += 1;
        CHECK(heads >= 4 && heads <= 6 && others == 6);
    }
    for (int i = 1; i < line->steps.size(); ++i)
        CHECK(line->steps[i].ms == i * 500 && line->steps[i].system >= line->steps[i - 1].system &&
              line->steps[i].x > line->steps[i - 1].x);
    // Whatever is not the same music is refused, and the video then takes the score as it is.
    Assets other;
    other.beats = a.beats;
    other.beats.removeAt(5);
    CHECK(fails([&] { readLine(other, {page}, mpos, spos); }));
    CHECK(fails([&] { readLine(a, {dir.filePath("none.svg")}, mpos, spos); }));
    CHECK(fails([&] { readLine(a, {page}, dir.filePath("none.mpos"), spos); }));
    CHECK(fails([&] { readLine(a, {write("bad.svg", svg)}, mpos, spos); }));
    a.duration = measures * 1000;
    a.line = line;
    for (int i = 0; i < measures; ++i)
        a.music.bars.append({i * 1000, i, i + 1});
    // So is a line that is much wider than the same measures on the pages.
    a.systems.append({.space = 6});
    for (const auto &[width, fits] : {QPair{wide * .4, false}, {wide * .6, true}, {wide * 3., true}}) {
        a.measures.clear();
        for (int i = 0; i < measures; ++i)
            a.measures.append({0, i * width, (i + 1) * width});
        CHECK(fails([&] { readLine(a, {page}, mpos, spos); }) != fits);
    }
    // The video runs along it: always forwards, without the place where a page would end.
    const auto ribbon = Ribbon::of(a);
    double before = -1;
    for (int ms = 0; ms < a.duration; ms += 500) {
        const double place = ribbon->placeAt(ms);
        CHECK(before < 0 || place - before > 10);
        before = place;
    }
}

// Notes from a MIDI file without a score
static void fillNotes(Assets &a) {
    for (int i = 0; i < 24; ++i)
        a.notes.append(
            {1000 + i * 250, 1000 + i * 250 + (i % 3 ? 240 : 900), 45 + i * 7 % 40, 50 + i * 3, i % 2});
    for (int i = 0; i < 4; ++i) {
        a.music.bars.append({i * 2000, i, i + 1});
        a.beats.append(i * 2000);
    }
    a.credits.title = "曲";
    a.duration = 8000;
}

// Lists show small pictures whose heights do not quite fit their widths. Rows of others above and
// below them must stay as they are, or memory of something else would be overwritten.
static void checkEdges() {
    Assets a;
    fillNotes(a);
    constexpr int spare = 4;
    for (const QSize size : {QSize(264, 148), QSize(265, 149), QSize(263, 147), QSize(528, 296)})
        for (const int mesh : {89, 182})
            for (int kind = 1; kind < visuals().size(); ++kind)
                for (const bool keys : {false, true}) {
                    Backdrop drop;
                    drop.mesh = mesh;
                    Piano piano;
                    piano.on = piano.solid = keys;
                    Visual visual;
                    visual.kind = kind;
                    auto ground = groundOf(drop, size);
                    std::unique_ptr<Keyboard> board;
                    if (keys)
                        board = std::make_unique<Keyboard>(piano, a.notes, ground);
                    QImage room(size.width(), size.height() + 2 * spare, QImage::Format_RGB32);
                    room.fill(0xff123456);
                    QImage image(room.bits() + spare * room.bytesPerLine(), size.width(), size.height(),
                                 room.bytesPerLine(), ground.image.format());
                    for (int y = 0; y < size.height(); ++y)
                        std::copy_n(ground.image.constScanLine(y), size.width() * 4, image.scanLine(y));
                    Visualizer(visual, piano, a.notes, a.music, ground, 0,
                               1080 - (keys ? piano.rows() : 0))
                        .paint(image, 3100, 0, 1);
                    if (board) {
                        QImage blank(size, QImage::Format_ARGB32);
                        blank.fill(Qt::white);
                        board->paint(image, image.copy(), ground.tone, {blank, {}}, 3100, 3100);
                    }
                    const auto kept = [&](int from) {
                        for (int y = from; y < from + spare; ++y)
                            for (int x = 0; x < size.width(); ++x)
                                if (room.pixel(x, y) != 0xff123456)
                                    return false;
                        return true;
                    };
                    CHECK(kept(0) && kept(spare + size.height()));
                    CHECK(image.copy() != ground.image);
                }
}

static void checkVisuals() {
    Assets a;
    fillNotes(a);
    CHECK(!a.printed() && !visuals().first().uses);
    Edit e;
    e.intro = 1000;
    // It always has something to show, and there are no systems to be divided.
    auto plan = arrange(a, e);
    CHECK(plan.edit.visual.kind == Visual::usual && !plan.edit.printed() && plan.scenes.size() == 1 &&
          plan.duration >= a.duration);
    e = Templates::fresh(false);
    CHECK(e.visual.on() && e.visual.place == Visual::Alone && e.piano.on && !e.piano.hands);
    CHECK(Templates::fresh() == Edit{});
    Piano piano;
    piano.on = true;
    constexpr QSize size(480, 270);
    for (int mesh : {89, 182})
        for (int kind = 1; kind < visuals().size(); ++kind) {
            const auto &names = visuals()[kind];
            CHECK(*names.japanese && *names.inEnglish && *names.group && *names.aboutInEnglish);
            Backdrop drop;
            drop.mesh = mesh;
            const auto ground = groundOf(drop, size);
            Visual visual;
            visual.kind = kind;
            Visualizer used(visual, piano, a.notes, a.music, ground, 200, 800);
            const auto at = [&](Visualizer &visualizer, int ms, double share = 1) {
                auto image = ground.image;
                visualizer.paint(image, ms, 0, share);
                return image;
            };
            const auto now = at(used, 3100);
            CHECK(now != ground.image && now != at(used, 3400));
            // Nothing outside its rows, and nothing at all once it has faded
            CHECK(now.copy(0, 0, 480, 50) == ground.image.copy(0, 0, 480, 50));
            CHECK(now.copy(0, 200, 480, 70) == ground.image.copy(0, 200, 480, 70));
            CHECK(at(used, 3100, 0) == ground.image);
            // The same whatever was drawn before, or the frames of a video would differ
            Visualizer fresh(visual, piano, a.notes, a.music, ground, 200, 800);
            CHECK(at(fresh, 3100) == now);
            for (int ms : {-5000, 0, 100000}) // before, at the start and long after
                at(used, ms);
            CHECK(at(used, 3100) == now);
            Visualizer none(visual, piano, {}, {}, ground, 0, 1080),
                flat(visual, piano, a.notes, {}, ground, 500, 504);
            at(none, 1000);
            CHECK(at(flat, 1000) == ground.image);
        }
    // Each surface looks like itself, is not flat, and is the same in every order of the frames.
    for (const int mesh : {89, 182}) {
        Backdrop drop;
        drop.mesh = mesh;
        const auto ground = groundOf(drop, {960, 540});
        QList<QImage> looks;
        for (int finish = 1; finish < finishes().size(); ++finish)
            for (const int kind : {2, 5}) {
                const auto &names = finishes()[finish];
                CHECK(*names.japanese && *names.inEnglish && *names.about && *names.aboutInEnglish);
                Visual visual;
                visual.kind = kind;
                visual.finish = finish;
                visual.glow = visual.trace = visual.lines = 0;
                const QList<Note> one{{4000, 6000, 60, 90, 0}};
                Visualizer used(visual, piano, one, {}, ground, 0, 800),
                    fresh(visual, piano, one, {}, ground, 0, 800);
                const auto at = [&](Visualizer &visualizer, int ms) {
                    auto image = ground.image;
                    visualizer.paint(image, ms, 0, 1);
                    return image;
                };
                const auto image = at(used, 3000);
                at(used, 5000);
                CHECK(at(used, 3000) == image && at(fresh, 3000) == image);
                CHECK(!looks.contains(image));
                looks.append(image);
                QSet<QRgb> colours;
                for (int y = 0; y < image.height(); ++y)
                    for (int x = 0; x < image.width(); ++x)
                        if (image.pixel(x, y) != ground.image.pixel(x, y))
                            colours.insert(image.pixel(x, y));
                CHECK(colours.size() > 60);
            }
    }
    // The pattern and the gloss of a surface can be left out, and the background seen through it.
    for (int finish = 1; finish < finishes().size(); ++finish) {
        Backdrop drop;
        drop.mesh = 89;
        const auto ground = groundOf(drop, {960, 540});
        Visual visual;
        visual.kind = Visuals::Roll;
        visual.finish = finish;
        visual.glow = visual.trace = visual.lines = 0;
        const auto drawn = [&] {
            auto image = ground.image;
            Visualizer(visual, piano, {{1000, 9000, 60, 90, 0}}, {}, ground, 0, 800)
                .paint(image, 3000, 0, 1);
            return image;
        };
        const auto away = [&](const QImage &image) { // from the background
            qint64 sum = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    sum += qAbs(qGreen(image.pixel(x, y)) - qGreen(ground.image.pixel(x, y)));
            return sum;
        };
        const auto usual = drawn();
        visual.pattern = 0;
        CHECK(finish == Finish::Glass || drawn() != usual);
        visual.pattern = 100;
        visual.gloss = 0;
        CHECK((drawn() != usual) == finishes()[finish].glossy);
        visual.gloss = 100;
        visual.clear = 100;
        CHECK(away(drawn()) < away(usual) / 2);
    }
    // A note is at the edge of the keys when it sounds: below the place of no other one.
    Backdrop drop;
    drop.mesh = 89;
    const auto ground = groundOf(drop, {960, 540});
    Visual bars;
    bars.kind = 1;
    bars.glow = bars.trace = bars.lines = 0;
    const QList<Note> one{{4000, 4500, 60, 90, 0}};
    Visualizer single(bars, piano, one, {}, ground, 0, 800);
    const auto lowest = [&](int ms) {
        auto image = ground.image;
        single.paint(image, ms, 0, 1);
        for (int y = 399; y >= 0; --y)
            for (int x = 0; x < 960; ++x)
                if (image.pixel(x, y) != ground.image.pixel(x, y))
                    return y;
        return -1;
    };
    CHECK(lowest(900) == -1 && qAbs(lowest(2500) - 200) < 4 && qAbs(lowest(3990) - 399) < 3 &&
          lowest(4200) == 399 && lowest(4510) == -1);

    // Every template can be used for it, in a part of the piece as well.
    a.source = "曲.mid";
    for (const auto &look : Templates::presets(Templates::Video)) {
        auto edit = Templates::apply(Templates::Video, Templates::fresh(false), look);
        const auto p = arrange(a, edit);
        CHECK(p.edit.visual.on() && !p.edit.printed() && p.scenes.size() == 1);
    }
    e.acts = {Act{}};
    e.acts[0].ms = 4000;
    plan = arrange(a, e);
    CHECK(plan.acts() == 2 && plan.edit.acts[0].visual.on());
    Renderer renderer(a);
    CHECK(renderer.frame(plan, 3000, 320) != renderer.frame(plan, 7000, 320));
    // With a score, it is below it, behind it or takes its place.
    Assets b;
    fillLine(b);
    b.notes = a.notes;
    Edit with;
    with.intro = 0;
    const auto plain = arrange(b, with);
    with.piano.on = true;
    with.visual.kind = 1;
    QList<QImage> seen;
    for (int place : {Visual::Below, Visual::Behind, Visual::Alone}) {
        with.visual.place = place;
        const auto p = arrange(b, with);
        CHECK(p.edit.printed() == (place != Visual::Alone) && p.stage - p.top <= plain.stage - plain.top);
        seen.append(Renderer(b).frame(p, 2000, 320));
    }
    CHECK(seen[0] != seen[1] && seen[1] != seen[2] && seen[0] != seen[2]);
    // The bars of the notes take the place of the score on the thumbnail.
    Cover cover;
    cover.named = true;
    Thumbnail thumbnail(a);
    const auto full = thumbnail.draw(cover);
    cover.strength = notesStrength.low;
    CHECK(thumbnail.draw(cover) != full && !full.isNull());
}

// Images of the user over the background
static void checkOverlay() {
    QTemporaryDir dir;
    const QSize size(320, 180);
    const auto file = [&](const QString &name, const QImage &image) {
        const auto path = dir.filePath(name);
        CHECK(image.save(path));
        return path;
    };
    QImage plain(64, 64, QImage::Format_RGB32);
    plain.fill(QColor(200, 60, 120));
    Overlay over;
    over.picture = file("plain.png", plain);
    over.opacity = 100;
    const auto laid = [&](const Overlay &o, const QColor &ground) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(ground);
        lay(image, o);
        return image;
    };
    const auto near = [](const QColor &a, const QColor &b, int most = 1) {
        return qAbs(a.red() - b.red()) <= most && qAbs(a.green() - b.green()) <= most &&
               qAbs(a.blue() - b.blue()) <= most;
    };
    const QColor ground(100, 180, 220), middle(200, 60, 120);
    const auto expect = [&](int blend, const std::function<double(double, double)> &mix) {
        over.blend = blend;
        for (const int opacity : {0, 35, 100}) {
            over.opacity = opacity;
            const auto part = [&](int below, int on) {
                return qRound(below + (255 * mix(below / 255., on / 255.) - below) * opacity / 100.);
            };
            CHECK(near(laid(over, ground).pixelColor(160, 90),
                       QColor(part(100, 200), part(180, 60), part(220, 120))));
        }
    };
    expect(Blend::Normal, [](double, double on) { return on; });
    expect(Blend::Multiply, [](double below, double on) { return below * on; });
    expect(Blend::Screen, [](double below, double on) { return 1 - (1 - below) * (1 - on); });
    expect(Blend::Darken, [](double below, double on) { return qMin(below, on); });
    expect(Blend::Lighten, [](double below, double on) { return qMax(below, on); });
    expect(Blend::Contrast, [](double below, double on) {
        return below <= .5 ? 2 * below * on : 1 - 2 * (1 - below) * (1 - on);
    });
    CHECK(blends().size() == 9);
    for (const auto &blend : blends())
        CHECK(*blend.japanese && *blend.inEnglish && *blend.about && *blend.aboutInEnglish);
    // Middle grey changes nothing in soft light. The other two keep one side of the colours.
    over.opacity = 100;
    plain.fill(QColor(128, 128, 128));
    auto grey = over;
    grey.picture = file("grey.png", plain);
    grey.blend = Blend::Soft;
    CHECK(near(laid(grey, ground).pixelColor(9, 9), ground, 2));
    over.blend = Blend::Tinted;
    const auto light = [](const QColor &c) { return labOf(c.rgb()).light; };
    const auto tinted = laid(over, ground).pixelColor(160, 90), coloured = [&] {
        over.blend = Blend::Colour;
        return laid(over, ground).pixelColor(160, 90);
    }();
    CHECK(qAbs(light(tinted) - light(middle)) < .03 && qAbs(tinted.hue() - ground.hue()) < 25);
    CHECK(qAbs(light(coloured) - light(ground)) < .03 && coloured.red() > coloured.green() + 30);

    // Tiles that are larger than the picture look like the image in that size, wherever they are,
    // and those around them go on without a gap.
    QImage slope(1080, 1080, QImage::Format_RGB32);
    for (int y = 0; y < slope.height(); ++y)
        for (int x = 0; x < slope.width(); ++x)
            slope.setPixel(x, y, qRgb(x * 255 / slope.width(), y * 255 / slope.height(), 90));
    Overlay large;
    large.picture = file("slope.png", slope);
    large.opacity = 100;
    large.zoom = 400;
    auto single = large;
    large.fit = Overlay::Tiles;
    single.fit = Overlay::Whole;
    for (const int x : {-100, -55, 0, 100}) {
        large.x = single.x = x;
        const auto tiled = laid(large, ground), alone = laid(single, ground);
        int covered = 0;
        for (int column = 0; column < size.width(); column += 7) {
            covered += near(tiled.pixelColor(column, 90), alone.pixelColor(column, 90), 3);
            CHECK(tiled.pixelColor(column, 90).blue() == 90);
        }
        CHECK(covered == (size.width() + 6) / 7);
    }

    // Any two colours, black and white among them: one gives the light and one the hue, as the slow
    // way through the angle has it.
    std::mt19937 random(11);
    QImage below(size, QImage::Format_RGB32), above(size, QImage::Format_RGB32);
    for (auto *image : {&below, &above})
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x)
                image->setPixel(x, y,
                                x < 2   ? qRgb(0, 0, 0)
                                : x < 4 ? qRgb(255, 255, 255)
                                        : 0xff000000 | (random() & 0xffffff));
    Overlay any;
    any.picture = file("any.png", above);
    any.opacity = 100;
    for (const int blend : {Blend::Tinted, Blend::Colour}) {
        any.blend = blend;
        auto made = below;
        lay(made, any);
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x) {
                const auto lit = labOf((blend == Blend::Tinted ? above : below).pixel(x, y)),
                           hued = labOf((blend == Blend::Tinted ? below : above).pixel(x, y)),
                           now = labOf(made.pixel(x, y));
                CHECK(qAbs(now.light - lit.light) < .015);
                const double size1 = std::hypot(now.a, now.b), size2 = std::hypot(hued.a, hued.b);
                // Close to black, a step of one of the three numbers turns the hue.
                if (lit.light > .15 && size1 > .03 && size2 > .03)
                    CHECK((now.a * hued.a + now.b * hued.b) / (size1 * size2) > .97);
            }
    }

    // Where it lies
    over.blend = Blend::Normal;
    over.fit = Overlay::Whole; // a square in the middle
    auto seen = laid(over, ground);
    CHECK(seen.pixelColor(20, 90) == ground && near(seen.pixelColor(160, 90), middle) &&
          seen.pixelColor(300, 90) == ground);
    over.x = 50; // by a quarter of the width
    CHECK(near(laid(over, ground).pixelColor(310, 90), middle) &&
          laid(over, ground).pixelColor(100, 90) == ground);
    over.x = 0;
    over.zoom = 50;
    CHECK(laid(over, ground).pixelColor(160, 20) == ground);
    over.zoom = 100;
    over.fit = Overlay::Fill;
    CHECK(near(laid(over, ground).pixelColor(1, 1), middle));
    over.rim = 50;
    seen = laid(over, ground);
    CHECK(near(seen.pixelColor(0, 90), ground, 3) && near(seen.pixelColor(160, 90), middle));
    over.rim = 0;
    // What is transparent stays so, also when it is blurred.
    QImage half(64, 64, QImage::Format_ARGB32);
    half.fill(Qt::transparent);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 32; ++x)
            half.setPixelColor(x, y, middle);
    over.picture = file("half.png", half);
    seen = laid(over, ground);
    CHECK(near(seen.pixelColor(40, 90), middle) && seen.pixelColor(280, 90) == ground);
    over.blur = 20;
    seen = laid(over, ground);
    CHECK(near(seen.pixelColor(4, 90), middle, 3) && near(seen.pixelColor(316, 90), ground, 3));
    for (int y = 10; y < 170; y += 20) // no dark seam, only a way from one to the other
        for (int x = 0; x < 320; x += 5)
            CHECK(seen.pixelColor(x, y).red() >= 99 && seen.pixelColor(x, y).red() <= 201);
    // Tiles are repeated without gaps.
    over = {};
    over.opacity = 100;
    plain.fill(middle);
    over.picture = file("tile.png", plain);
    over.fit = Overlay::Tiles;
    for (const int zoom : {10, 37, 100, 400}) {
        over.zoom = zoom;
        seen = laid(over, ground);
        for (int y = 0; y < 180; ++y)
            for (int x = 0; x < 320; ++x)
                CHECK(near(seen.pixelColor(x, y), middle));
    }
    // The smallest and the longest ones, in any place
    for (const QSize shape : {QSize(1, 1), QSize(900, 2), QSize(2, 900)}) {
        QImage odd(shape, QImage::Format_RGB32);
        odd.fill(middle);
        over.picture = file(QString("odd%1.png").arg(shape.width()), odd);
        for (const int fit : {0, 1, 2})
            for (const int zoom : {10, 400})
                for (const int place : {-100, 100})
                    for (const int soft : {0, 100}) {
                        over.fit = fit;
                        over.zoom = zoom;
                        over.x = over.y = place;
                        over.rim = over.blur = soft;
                        CHECK(laid(over, ground).size() == size);
                    }
    }
    // The ground with it: nothing at 0%, and the letters follow what is seen.
    for (const int mesh : {Backdrop::paper, 9, 187}) {
        Backdrop drop;
        drop.mesh = mesh;
        const auto before = groundOf(drop, size);
        drop.over.picture = grey.picture;
        drop.over.opacity = 0;
        const auto same = groundOf(drop, size);
        CHECK(same.image == before.image && same.tone.dark == before.tone.dark &&
              same.tone.ink == before.tone.ink);
    }
    Backdrop drop;
    CHECK(drop.blank() && drop.bare());
    for (const auto &colour : {QColor(20, 24, 40), QColor(235, 235, 245)}) {
        plain.fill(colour);
        drop.over.picture = file(colour.name().mid(1) + ".png", plain);
        drop.over.opacity = 100;
        CHECK(!drop.blank() && drop.bare());
        const auto made = groundOf(drop, size);
        CHECK(made.tone.dark == (colour.red() < 100) && contrast(colour, made.tone.ink) > 6);
    }
    drop.over.picture = dir.filePath("none.png");
    CHECK(fails([&] { groundOf(drop, size); }));

    // In a project. One of an older version has none.
    Edit e;
    e.backdrop.over = {grey.picture, Blend::Screen, 35, Overlay::Tiles, 60, -20, 15, 10, 25};
    auto json = encodeEdit(e, QDir(dir.path()));
    CHECK(decodeEdit(json, QDir(dir.path())) == e);
    CHECK(!QJsonDocument(json).toJson().contains(dir.path().toUtf8()));
    const auto inside = json["overlay"].toObject();
    for (const auto &[key, value] : {std::pair{"blend", 99}, {"zoom", 5}, {"opacity", 101}, {"fit", 3}}) {
        auto bad = inside;
        bad[QLatin1String(key)] = value;
        json["overlay"] = bad;
        CHECK(fails([&] { decodeEdit(json, QDir(dir.path())); }));
    }
    json.remove("overlay");
    CHECK(decodeEdit(json, QDir(dir.path())).backdrop.over == Overlay{});
}

// Where the notes vanish, how fast they are, the numbers of the measures and the names
static void checkGuideposts() {
    for (int speed = Visual::speeds.low; speed <= Visual::speeds.high; speed += 5) {
        Visual visual;
        visual.lead = Visual::leadOf(speed);
        CHECK(visual.speed() == speed && visual.lead >= Visual::leads.low &&
              visual.lead <= Visual::leads.high);
    }
    CHECK(Visual{}.speed() == 100);
    Assets a;
    fillNotes(a);
    Piano piano;
    piano.on = true;
    constexpr QSize size(960, 540);
    Backdrop drop;
    drop.mesh = 182;
    const auto ground = groundOf(drop, size);
    const auto draw = [&](const Visual &visual, int ms, const QList<Note> &notes) {
        auto image = ground.image;
        Visualizer(visual, piano, notes, a.music, ground, 0, 800).paint(image, ms, 0, 1);
        return image;
    };
    // The last trace of a soft shadow cannot be seen.
    const auto changed = [&](const QImage &one, const QImage &other, const QRect &where) {
        int count = 0;
        for (int y = where.top(); y <= where.bottom(); ++y)
            for (int x = where.left(); x <= where.right(); ++x)
                count += qAbs(qGray(one.pixel(x, y)) - qGray(other.pixel(x, y))) > 3;
        return count;
    };
    Visual bare; // only the bars
    bare.kind = Visuals::Falling;
    bare.glow = bare.trace = bare.lines = bare.bars = 0;
    for (const int strike : {20, 45, 60}) {
        auto visual = bare;
        visual.strike = strike;
        const int edge = 400 * (100 - strike) / 100;
        for (int ms = 900; ms < 5000; ms += 370) {
            const auto image = draw(visual, ms, a.notes);
            CHECK(!changed(image, ground.image, {0, edge + 6, 960, 534 - edge})); // but a shadow
            CHECK(changed(image, ground.image, {0, 0, 960, edge}) > 100);
        }
        // The speed stays as it was: a note is as far from its place as before.
        const QList<Note> one{{3000, 3400, 60, 80, 0}};
        const auto lowest = [&](const QImage &image) {
            for (int y = 539; y > 0; --y)
                if (changed(image, ground.image, {0, y, 960, 1}) > 3)
                    return y;
            return 0;
        };
        CHECK(qAbs((400 - lowest(draw(bare, 2200, one))) - (edge - lowest(draw(visual, 2200, one)))) <=
              1);
    }
    // Rising bars and the roll stop before the end of the picture.
    auto visual = bare;
    visual.kind = Visuals::Rising;
    visual.reach = 40;
    CHECK(!changed(draw(visual, 6000, a.notes), ground.image, {0, 0, 960, 230}));
    visual.reach = 100;
    CHECK(changed(draw(visual, 6000, a.notes), ground.image, {0, 0, 960, 230}));
    visual.kind = Visuals::Roll;
    visual.now = 80;
    visual.reach = 50;
    CHECK(!changed(draw(visual, 7400, a.notes), ground.image, {0, 0, 380, 540}));
    visual.reach = 100;
    CHECK(changed(draw(visual, 7400, a.notes), ground.image, {0, 0, 380, 540}));
    // The number stands at the left end of its line, above it. Nothing else changes.
    visual = bare;
    visual.numbers = Visual::Every;
    const int line = 400 - 500 * 400 / 3000; // measure 2 begins 500 ms later
    const auto numbered = draw(visual, 1500, {});
    CHECK(changed(numbered, ground.image, {4, line - 20, 30, 20}) > 10);
    CHECK(!changed(numbered, ground.image, {60, 0, 900, 540}));
    CHECK(!changed(numbered, ground.image, {0, line + 4, 960, 536 - line}));
    visual.numbers = Visual::Fours; // 1, 5, 9
    CHECK(draw(visual, 1500, {}) == ground.image && draw(visual, 0, {}) != ground.image);
    visual.numbers = Visual::Fives; // 5, 10, and there are only four
    for (int ms = 0; ms < 8000; ms += 900)
        CHECK(draw(visual, ms, {}) == ground.image);
    // Names are written on all surfaces, and nowhere else.
    for (int kind = 1; kind < visuals().size(); ++kind)
        for (const int mesh : {182, 89}) {
            Backdrop other;
            other.mesh = mesh;
            const auto under = groundOf(other, size);
            const auto with = [&](int names) {
                Visual named;
                named.kind = kind;
                named.names = names;
                auto image = under.image;
                Visualizer(named, piano, a.notes, a.music, under, 0, 800).paint(image, 2600, 0, 1);
                return image;
            };
            const bool surface = visuals()[kind].uses & VisualKind::Surface;
            for (const int names : {Visual::Letters, Visual::Syllables, Visual::Solfege})
                CHECK((with(names) != with(Visual::Nameless)) == surface);
        }
    // In a project. The measures had the lines of the pitches before they had their own.
    Edit e;
    e.visual = Templates::fresh(false).visual;
    e.visual.strike = 20;
    e.visual.reach = 60;
    e.visual.now = 30;
    e.visual.fade = 40;
    e.visual.rule = 55;
    e.visual.bars = 70;
    e.visual.numbers = Visual::Fives;
    e.visual.numberSize = 140;
    e.visual.names = Visual::Solfege;
    auto json = encodeEdit(e, QDir());
    CHECK(decodeEdit(json, QDir()) == e);
    auto old = json["visual"].toObject();
    for (const auto *key :
         {"strike", "reach", "now", "fade", "rule", "bars", "numbers", "size", "names"}) {
        CHECK(old.contains(QLatin1String(key)));
        old.remove(QLatin1String(key));
    }
    old["lines"] = 65;
    json["visual"] = old;
    Visual before;
    before.kind = e.visual.kind;
    before.place = e.visual.place;
    before.lines = before.bars = 65;
    CHECK(decodeEdit(json, QDir()).visual == before);
}

static void checkInfo() {
    Assets a;
    fillNotes(a);
    a.music.marks = {{0, "A"}, {2000, "B"}, {6000, "C"}};
    Edit e;
    e.opening.design = 1; // a printed title needs a score
    e.intro = 1000;
    e.visual.kind = 1;
    e.caption.names = {{1, "サビ"}};
    const auto plan = arrange(a, e);
    const auto first = tell(a, plan, 0), middle = tell(a, plan, 5000),
               last = tell(a, plan, plan.duration);
    CHECK(first.title == "曲" && first.marks == (QStringList{"A", "サビ", "C"}) && first.progress == 0);
    CHECK(middle.mark == 1 && qAbs(middle.progress - .5) < .01 && middle.passed == 4000 &&
          middle.lasts == 8000 && middle.measure == 3 && middle.measures == 4);
    CHECK(last.mark == 2 && last.progress == 1);
    // In a part of the piece, all counts from its beginning.
    const auto part = tell(a, cut(plan, {Extent::Times, 1, 1, 4000, 6000}, a.music), 4000);
    CHECK(part.marks == QStringList{"サビ"} && part.passed == 0 && part.lasts == 2000 && part.mark == 0);
    // Without it, every video is what it was before.
    Renderer renderer(a);
    const auto without = renderer.frame(plan, 5000, 480);
    QList<QImage> seen{without};
    for (int look = 1; look < infos().size(); ++look) {
        auto edit = e;
        edit.info.look = look;
        edit.info.time = edit.info.measure = true;
        for (int place : {Info::UpperLeft, Info::UpperRight, Info::LowerLeft, Info::LowerRight}) {
            edit.info.place = place;
            const auto p = arrange(a, edit);
            const auto image = renderer.frame(p, 5000, 480);
            CHECK(image != without && image == Renderer(a).frame(p, 5000, 480));
            if (place == Info::UpperLeft) {
                CHECK(!seen.contains(image));
                seen.append(image);
            }
        }
        edit.info.title = edit.info.mark = edit.info.progress = edit.info.time = edit.info.measure =
            false;
        renderer.frame(arrange(a, edit), 5000, 480); // with nothing to tell
    }
    // Moving notes do not pass behind the words.
    a.notes.clear();
    for (int i = 0; i < 88; ++i)
        a.notes.append({2000 + i * 40, 2400 + i * 40, Note::lowest + i, 90, 0});
    auto moving = e;
    moving.visual.kind = 1;
    moving.visual.place = Visual::Alone;
    moving.info.look = 1;
    moving.info.mark = moving.info.progress = false;
    const int rows = rowsOf(moving.info);
    Renderer falling(a);
    const auto upperOf = [&](const Edit &edit, int ms) {
        return falling.frame(arrange(a, edit), ms, 1920).copy(0, 0, 1920, rows);
    };
    CHECK(upperOf(moving, 3000) == upperOf(moving, 4500));
    moving.info.look = 0; // the same renderer goes back to the whole height
    CHECK(upperOf(moving, 3000) != upperOf(moving, 4500));
}

// What version 0.9.0 added to the projects
static void checkNewKeys() {
    QTemporaryDir dir;
    Assets a;
    a.hash = QString(64, 'a');
    a.source = dir.filePath("a.mid");
    const auto file = dir.filePath("a.svchan");
    Edit e;
    e.visual = {4, Visual::Behind, 60, 4200, 110, 20, 35, 75, 10, Finish::Metal, 150, 40, 30};
    e.backdrop.sounds = true;
    e.backdrop.breath = 65;
    e.info = {3, Info::LowerRight, 130, 5, true, false, true, true, true};
    e.flow.grows = true;
    e.piano.on = e.piano.hands = true;
    saveProject(a, e, file);
    CHECK(loadProject(file).edit == e);
    e.piano.hands = false;
    saveProject(a, e, file);
    CHECK(loadProject(file).edit == e);
    auto obj = encodeEdit(e, dir.path());
    // Until 0.8.0 each hand had a colour of its own, and such projects keep it.
    auto piano = obj["piano"].toObject();
    piano.remove("hands");
    obj["piano"] = piano;
    CHECK(decodeEdit(obj, dir.path()).piano.hands);
    for (const auto &[group, key] : {std::pair{"visual", "kind"},
                                     {"visual", "lead"},
                                     {"visual", "finish"},
                                     {"info", "look"},
                                     {"visual", "pattern"},
                                     {"visual", "gloss"},
                                     {"visual", "clear"}}) {
        auto wrong = obj;
        auto inner = wrong[group].toObject();
        inner[key] = 99999;
        wrong[group] = inner;
        CHECK(fails([&] { decodeEdit(wrong, dir.path()); }));
    }

    // Those from before 0.10.0 do not know how strong a surface is and look as they did.
    auto visual = obj["visual"].toObject();
    for (const auto key : {"pattern", "gloss", "clear"})
        visual.remove(key);
    obj["visual"] = visual;
    const auto older = decodeEdit(obj, dir.path()).visual;
    CHECK(older.pattern == 100 && older.gloss == 100 && older.clear == 0 &&
          older.finish == Finish::Metal);

    // A piece without a score takes all from the MIDI file.
    QFile midi(a.source);
    const auto bytes = midiFile(1, 480,
                                {midiTrack(QByteArray::fromHex("00ff51030f4240"   // 60 quarters a minute
                                                               "00ff580403021808" // 3/4
                                                               "00ff5902fd00"     // three flats
                                                               "00ff060141"       // mark A
                                                               "8b20ff060142"     // B, 1440 ticks later
                                                               "00ff2f00")),
                                 midiTrack(QByteArray::fromHex("00903c6400992440" // C4 and a drum
                                                               "8b20803c00"
                                                               "00903e64"
                                                               "8b20803e0000ff2f00"))});
    CHECK(midi.open(QIODevice::WriteOnly) && midi.write(bytes) == bytes.size());
    midi.close();
    const auto piece = readMidiFile(a.source);
    CHECK(piece.notes.size() == 2 && piece.notes[1].ms == 3000 && piece.notes[1].key == 62);
    const auto &music = piece.music;
    CHECK(music.marks.size() == 2 && music.marks[0].text == "A" && music.marks[1].ms == 3000);
    CHECK(music.tempi == QList<double>{60} && music.times == QStringList{"3/4"} &&
          music.keys.first().fifths == -3);
    CHECK(music.bars.size() >= 2 && music.bars[1].ms == 3000 && music.bars[1].number == 2);
}

// The notes appear on screens that stand still.
static void checkGrowing() {
    Assets a;
    fillLine(a);
    Edit e;
    e.intro = e.fade = 0;
    e.count = 2;
    const auto usual = arrange(a, e);
    e.flow.grows = true;
    e.flow.light = e.flow.tint = 0;
    e.flow.lines = 100;
    const auto plan = arrange(a, e);
    CHECK(plan.scenes.size() == usual.scenes.size() && e.flow.waits() && !e.flow.on);
    for (int i = 0; i < plan.scenes.size(); ++i)
        CHECK(plan.scenes[i].ms == usual.scenes[i].ms && plan.scenes[i].count == usual.scenes[i].count);
    Renderer renderer(a);
    const auto ink = [&](const Plan &p, int ms) {
        return countInk(renderer.frame(p, ms, 640), Qt::black);
    };
    const int all = ink(usual, 1900);
    int before = 0;
    for (int ms : {100, 700, 1300, 1900}) {
        const int now = ink(plan, ms);
        CHECK(now > before && now < all);
        before = now;
    }
    CHECK(ink(plan, a.duration - 10) <= ink(usual, a.duration - 10));
    const auto image = renderer.frame(plan, 1300, 640);
    renderer.frame(plan, 9000, 640);
    CHECK(renderer.frame(plan, 1300, 640) == image);
}

// Pictures for the encoder have to be what the standard says, for every width.
static void checkFilm() {
    std::mt19937 dice(10);
    const auto random = [&](QSize size) {
        QImage image(size, QImage::Format_RGB32);
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x)
                image.setPixel(x, y, 0xff000000 | (dice() % 9 ? dice() : dice() % 2 ? 0xffffff : 0));
        return image;
    };
    for (const QSize size :
         {QSize(2, 2), {4, 2}, {6, 4}, {8, 2}, {14, 6}, {16, 2}, {18, 8}, {34, 10}, {130, 34}}) {
        const auto image = random(size);
        const auto made = planar(image);
        const int width = size.width(), height = size.height();
        CHECK(made.size() == width * height * 3 / 2);
        const auto at = [&](qsizetype i) { return int(uchar(made[i])); };
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const auto c = image.pixel(x, y);
                const double light =
                    16 + (.2126 * qRed(c) + .7152 * qGreen(c) + .0722 * qBlue(c)) * 219 / 255;
                CHECK(std::abs(at(y * width + x) - light) < .52);
            }
        for (int y = 0; y < height; y += 2)
            for (int x = 0; x < width; x += 2) {
                double red = 0, green = 0, blue = 0;
                for (int beside : {-1, 0, 1})
                    for (int row : {0, 1}) {
                        const auto c = image.pixel(qBound(0, x + beside, width - 1), y + row);
                        const double part = (beside ? 1 : 2) / 8.;
                        red += part * qRed(c), green += part * qGreen(c), blue += part * qBlue(c);
                    }
                const double light = .2126 * red + .7152 * green + .0722 * blue;
                const auto pair = width * height + y / 2 * width + x;
                CHECK(std::abs(at(pair) - 128 - (blue - light) / 1.8556 * 224 / 255) < .53);
                CHECK(std::abs(at(pair + 1) - 128 - (red - light) / 1.5748 * 224 / 255) < .53);
            }
    }
    for (const auto &[colour, light, blue, red] : {std::tuple{QColor(Qt::white), 235, 128, 128},
                                                   {Qt::black, 16, 128, 128},
                                                   {Qt::red, 63, 102, 240}}) {
        QImage plain(32, 4, QImage::Format_RGB32);
        plain.fill(colour);
        const auto made = planar(plain);
        CHECK(uchar(made[0]) == light && uchar(made[127]) == light);
        CHECK(uchar(made[128]) == blue && uchar(made[129]) == red && uchar(made[191]) == red);
    }

    Assets a;
    fillLine(a);
    Edit e;
    e.fine = 2;
    e.piano.on = true;
    e.backdrop.mesh = 3;
    e.shorts.title = "Title";
    e.shorts.decor = Decors::Stripe;
    e.shorts.frame = Rims::Line;
    auto plan = arrange(a, e);
    plan.to = plan.from + 1001;
    CHECK(Film({a, plan, {}, {}}).size() == QSize(3840, 2160));
    CHECK(Film({a, plan, {}, {}, &e.shorts}).size() == QSize(2160, 3840));
    CHECK(Film({a, plan, {}, {}}).frames() == 31);
    plan.to = plan.from + 1000;
    CHECK(Film({a, plan, {}, {}}).frames() == 30);
    // With more pixels, it is still the same picture.
    const auto alike = [](const QImage &fine, const QImage &usual) {
        CHECK(fine.size() == usual.size() * 2);
        const auto small = fine.scaled(usual.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_RGB32);
        double sum = 0;
        for (int y = 0; y < usual.height(); ++y)
            for (int x = 0; x < usual.width(); ++x)
                sum += qAbs(qGray(small.pixel(x, y)) - qGray(usual.pixel(x, y)));
        return sum / usual.width() / usual.height() < 2;
    };
    const int ms = plan.intro + 3000;
    Renderer renderer(a);
    CHECK(alike(renderer.frame(plan, ms, 3840), Renderer(a).frame(plan, ms, 1920)));
    for (const int corner : {0, 60}) {
        e.shorts.corner = corner;
        CHECK(alike(Upright(a, 2).frame(plan, e.shorts, ms), Upright(a).frame(plan, e.shorts, ms)));
    }
    // Projects of before have the usual size.
    auto saved = encodeEdit(e, QDir());
    CHECK(decodeEdit(saved, QDir()).fine == 2);
    saved.remove("fine");
    CHECK(decodeEdit(saved, QDir()).fine == 1);
    saved["fine"] = 3;
    CHECK(fails([&] { decodeEdit(saved, QDir()); }));
}

static void checkTempo() {
    // Between the points it is even, and outside of them it has the tempo of the score.
    const Timing way{{{0, 0}, {2000, 3000}, {4000, 4000}}};
    CHECK(way.at(-500) == -500 && way.at(1000) == 1500 && way.at(2000) == 3000);
    CHECK(way.at(3000) == 3500 && way.at(5000) == 5000 && way.back(1500) == 1000);
    CHECK(Timing{}.at(1234) == 1234 && Timing{}.back(1234) == 1234 && Timing{}.isEmpty());
    for (int ms = -1000; ms < 6000; ms += 37)
        CHECK(qAbs(way.back(way.at(ms)) - ms) < 1e-6);

    // Chords in another sound that hurry, slow down and hold
    constexpr int rate = 8000;
    std::mt19937 random(5);
    struct Chord {
        int ms;
        QList<double> pitches;
    };
    const auto compose = [&] {
        QList<Chord> chords;
        for (int ms = 0; ms < 40000; ms += 250 * (1 + int(random() % 3))) {
            QList<double> pitches;
            for (int i = 0; i < 3; ++i)
                pitches.append(440 * std::pow(2., (int(random() % 36) - 21) / 12.));
            chords.append({ms, pitches});
        }
        return chords;
    };
    const auto wander = [](double ms) {
        return ms + 1500 * std::sin(ms / 7000) + (ms > 21000 ? 900 : 0);
    };
    const auto play = [&](const QList<Chord> &chords, auto when, int lead, bool other) {
        QVector<qint16> pcm(qsizetype(rate) * 48);
        for (const auto &chord : chords) {
            const auto from = qsizetype((when(chord.ms) + lead) * rate / 1000);
            for (qsizetype i = 0; i < rate / 2 && from + i < pcm.size(); ++i)
                for (double pitch : chord.pitches) {
                    const double t = double(i) / rate, turn = 6.2831853 * pitch * t;
                    const double wave =
                        other ? .6 * std::sin(turn) + .4 * std::sin(2 * turn) : std::sin(turn);
                    pcm[from + i] = qint16(pcm[from + i] + wave * std::exp(-t * (other ? 7 : 4)) * 2500);
                }
        }
        return pcm;
    };
    const auto same = [](double ms) { return ms; };
    QList<int> bars;
    for (int ms = 0; ms < 40000; ms += 2000)
        bars.append(ms);
    Progress job;
    auto chords = compose();
    const auto reference = play(chords, same, 0, false);
    auto found = matchLoudness(reference, play(chords, wander, 1300, true), rate, job, bars);
    CHECK(found.matched && !found.timing.isEmpty() && qAbs(found.start - 1300) <= 40);
    CHECK(found.timing.points.size() >= bars.size() - 3);
    int near = 0;
    for (const auto &[score, sound] : std::as_const(found.timing.points)) {
        const double away = qAbs(found.start + sound - wander(score) - 1300);
        CHECK(away < 300);
        near += away < 45;
    }
    CHECK(near >= found.timing.points.size() * 8 / 10);
    for (qsizetype i = 1; i < found.timing.points.size(); ++i)
        CHECK(found.timing.points[i].first > found.timing.points[i - 1].first &&
              found.timing.points[i].second > found.timing.points[i - 1].second);
    // With the tempo of the score only the start is moved, and without the measures too.
    found = matchLoudness(reference, play(chords, same, 1300, true), rate, job, bars);
    CHECK(found.matched && found.timing.isEmpty() && qAbs(found.start - 1300) <= 12);
    CHECK(matchLoudness(reference, play(chords, wander, 1300, true), rate, job).timing.isEmpty());
    for (int i = 0; i < 3; ++i) { // other pieces
        chords = compose();
        found = matchLoudness(reference, play(chords, wander, 1300, true), rate, job, bars);
        CHECK(!found.matched && found.timing.isEmpty());
    }
    job.cancel = true;
    bool stopped = false;
    try {
        trace(reference, reference, rate, bars, job);
    } catch (const QString &) {
        stopped = true;
    }
    CHECK(stopped);
    job.cancel = false;
    CHECK(trace({}, reference, rate, bars, job).timing.isEmpty());

    // All times of the score move, and come back.
    auto piece = std::make_shared<Assets>();
    fillPiece(*piece);
    fillNotes(*piece);
    piece->music.marks.append({2000, "A"});
    const auto moved = retimed(piece, way);
    CHECK(moved->timing == way && moved->original == piece && moved->temp == piece->temp);
    CHECK(moved->duration == way.at(piece->duration) && moved->music.marks[0].ms == 3000);
    for (qsizetype i = 0; i < piece->notes.size(); ++i)
        CHECK(moved->notes[i].ms == qRound(way.at(piece->notes[i].ms)) &&
              moved->notes[i].end == qRound(way.at(piece->notes[i].end)));
    for (qsizetype i = 0; i < piece->beats.size(); ++i)
        CHECK(moved->beats[i] == qRound(way.at(piece->beats[i])));
    CHECK(retimed(moved, way) == moved && retimed(moved, {}) == piece);
    const Timing second{{{0, 0}, {4000, 9000}}};
    CHECK(retimed(moved, second)->duration == second.at(piece->duration)); // not one after the other
    addSound(*moved, "a", "b");
    addNotes(*moved, "m", {{2000, 4000, 60, 80, 0}});
    CHECK(piece->sounds["a"] == "b" && piece->midis["m"][0].ms == 2000);
    Piano piano;
    piano.midi = "m";
    CHECK(notesOf(*piece, piano)[0].ms == 2000 && notesOf(*moved, piano)[0].ms == 3000);
    piano.shift = 2000; // the file begins that much later, and is shown there
    CHECK(notesOf(*moved, piano)[0].ms + piano.shift == way.at(4000));
    CHECK(notesOf(*moved, Piano{}).isSharedWith(moved->notes));

    // So do the settings that belong to a time.
    Edit e;
    e.audioPath = "a";
    e.keys[1000] = {110, 1, 2};
    Act act;
    act.ms = 2000;
    e.acts = {act};
    e.extent = {Extent::Times, 1, 1, 1000, 6000};
    const auto later = retimed(e, way, 2000);
    CHECK(later.keys.firstKey() == 1500 && later.acts[0].ms == 3000 && later.timing == way);
    CHECK(later.extent.from == 1000 && later.extent.to == 6000); // the title stays as long
    CHECK(retimed(e, second, 2000).extent.to == 11000);
    CHECK(retimed(later, {}, 2000) == e);
    auto without = later;
    dropAudio(without, 2000);
    CHECK(without.audioPath.isEmpty() && without.timing.isEmpty() && without.keys == e.keys);

    // It is saved. Times that do not rise are refused.
    QTemporaryDir dir;
    auto kept = later;
    kept.audioPath = dir.filePath("a.wav");
    auto saved = encodeEdit(kept, dir.path());
    CHECK(decodeEdit(saved, dir.path()) == kept);
    CHECK(!encodeEdit(e, dir.path()).contains("audioTimes"));
    saved["audioTimes"] = QJsonArray{QJsonArray{0, 0}, QJsonArray{2000, 3000}, QJsonArray{2000, 4000}};
    bool refused = false;
    try {
        decodeEdit(saved, dir.path());
    } catch (const QString &) {
        refused = true;
    }
    CHECK(refused);
}

// A WAV file with one tone that gets softer from its first to its last sample
static QString writeTone(const QString &name, int ms, double first, double last) {
    constexpr int rate = 8000;
    const int count = ms * rate / 1000;
    QByteArray samples;
    for (int i = 0; i < count; ++i) {
        const double level = first + (last - first) * i / count;
        const auto value = qint16(level * std::sin(i * .5));
        samples.append(reinterpret_cast<const char *>(&value), 2);
    }
    QFile f(name);
    CHECK(f.open(QIODevice::WriteOnly));
    QDataStream out(&f);
    out.setByteOrder(QDataStream::LittleEndian);
    f.write("RIFF");
    out << quint32(36 + samples.size());
    f.write("WAVEfmt ");
    out << quint32(16) << quint16(1) << quint16(1) << quint32(rate) << quint32(rate * 2) << quint16(2)
        << quint16(16);
    f.write("data");
    out << quint32(samples.size());
    f.write(samples);
    return name;
}

static void checkConcerns() {
    Assets a;
    fillPiece(a);
    for (int i = 0; i < 9; ++i)
        a.notes.append({i * 2000, i * 2000 + 1900, 60, 80, 0});
    const auto fades = writeTone(a.temp->filePath("fades.wav"), 20000, 20000, 0);
    const auto stops = writeTone(a.temp->filePath("stops.wav"), 20000, 20000, 20000);
    CHECK(qAbs(*levelBefore(stops, 20000)) < .5 && *levelBefore(fades, 20000) < -35);
    CHECK(*levelBefore(stops, 30000) == -100 && !levelBefore(a.temp->filePath("none.wav"), 1000));
    a.audio = fades;
    const auto kinds = [&](const Edit &e) {
        QList<int> found;
        const auto plan = cut(arrange(a, e), e.extent, a.music);
        for (const auto &concern : concernsOf(a, plan)) {
            CHECK(!concern.text.isEmpty() && concern.ms >= plan.from && concern.ms < plan.to);
            found.append(concern.kind);
        }
        return found;
    };
    using Found = QList<int>;
    const Edit usual;
    CHECK(kinds(usual).isEmpty());

    // The sound
    a.audio = stops;
    CHECK(kinds(usual) == Found{Concern::Cut});
    auto e = usual;
    e.extent = {Extent::Bars, 1, 4, 0, 0};
    CHECK(kinds(e).isEmpty()); // its end is not heard, and no note goes on there
    e.extent = {Extent::Times, 1, 1, 5000, 9000};
    CHECK(kinds(e) == (Found{Concern::Cut, Concern::Cut})); // both edges lie within a note
    a.audio = fades;
    a.sounds["own"] = fades;
    e = usual;
    e.audioPath = "own";
    e.audioEnd = 20000;
    CHECK(kinds(e).isEmpty());
    e.audioEnd = 10000; // before the last note and while it is loud
    CHECK(kinds(e) == Found{Concern::Silence});
    e.audioStart = -3000;
    e.audioEnd = 20000;
    CHECK(kinds(e) == Found{Concern::Silence});
    e.audioStart = 0;
    a.sounds["own"] = stops;
    CHECK(kinds(e) == Found{Concern::Cut});

    // The picture
    e = usual;
    e.base.zoom = 300;
    CHECK(kinds(e) == Found{Concern::Outside});
    e = usual;
    e.info.look = 2;
    a.credits.title = "A long title of a piece";
    CHECK(kinds(e).isEmpty()); // the score leaves room for it
    e.base.y = -40;
    CHECK(kinds(e).contains(Concern::Covered));
    QImage small(400, 225, QImage::Format_RGB32);
    small.fill(Qt::gray);
    e = usual;
    e.backdrop.picture = a.temp->filePath("small.png");
    e.backdrop.blur = 0;
    CHECK(small.save(e.backdrop.picture) && kinds(e) == Found{Concern::Coarse});
    e.backdrop.blur = 40; // is blurred anyway
    CHECK(kinds(e).isEmpty());

    // A Short
    Shorts s;
    Thumbnail::Spots spots{};
    spots[Thumbnail::Figure].area = {0, 600, 1080, 607};
    spots[Thumbnail::Title].area = {100, 300, 800, 200};
    const auto plan = cut(arrange(a, usual), s, a);
    CHECK(concernsOf(a, plan, s, spots).isEmpty() && concernsOf(a, plan, s, {}).isEmpty());
    spots[Thumbnail::Title].area.moveTop(500);
    CHECK(concernsOf(a, plan, s, spots).value(0).kind == Concern::Covered);
    s.behind = Shorts::Tall; // there the notes come out from under the title
    CHECK(concernsOf(a, plan, s, spots).isEmpty());
    spots[Thumbnail::Title].area.moveLeft(500);
    CHECK(concernsOf(a, plan, s, spots).value(0).kind == Concern::Outside);
}

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    try {
        const auto args = app.arguments();
        if (qEnvironmentVariableIsSet(enginePart))
            return playEngine(args);
        // "--part 2/4" runs a quarter of the checks, for several programs side by side.
        const auto part = args.value(1) == "--part" ? args.value(2).split('/') : QStringList{"1", "1"};
        const std::array checks{
            checkEverything, checkLayout,     checkTitle,    checkNumbers,   checkGroups,   checkReset,
            checkFfmpeg,     checkPlacing,    checkEffects,  checkThumbnail, checkColours,  checkGuides,
            checkGallery,    checkTemplates,  checkMidi,     checkBackdrop,  checkPictures, checkPairs,
            checkPiano,      checkUpdates,    checkAudio,    checkMusic,     checkCut,      checkCaption,
            checkShorts,     checkMoods,      checkForce,    checkSharing,   checkOpening,  checkOrigins,
            checkEnding,     checkKeyLight,   checkPassages, checkEngines,   checkFlow,     checkSolid,
            checkFinale,     checkRims,       checkActs,     checkCrossings, checkHues,     checkPalettes,
            checkLine,       checkVisuals,    checkEdges,    checkInfo,      checkGrowing,  checkNewKeys,
            checkFilm,       checkHighlights, checkTall,     checkTempo,     checkConcerns, checkOverlay,
            checkGuideposts};
        for (int i = 0; i < int(checks.size()); ++i)
            if (i % part.value(1).toInt() == part[0].toInt() - 1)
                checks[size_t(i)]();
        if (argc > 1 && args[1] != "--part") {
            Data d;
            Plan plan;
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
                exportVideo({*d, plan, args[3], args[4]}, job);
        }
    } catch (QString e) {
        std::cerr << e.toStdString() << std::endl;
        return 1;
    }
    return 0;
}
