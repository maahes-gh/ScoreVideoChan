#include "score.h"
#include <QDomDocument>
#include <cmath>
#include <numeric>
#include "flow.h"
#include "layout.h"
#include "parts.h"

static QByteArray readSmall(QString name) {
    QFile f(name);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64000000)
        throw say("楽譜の変換結果を読み込めません。%1", "The converted score could not be read. %1")
            .arg(name);
    auto bytes = f.readAll();
    if (bytes.contains("<!DOCTYPE"))
        throw badScore("DTD");
    return bytes;
}

QList<int> readNumbers(const QString &file) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QXmlStreamReader xml(&f);
    QList<int> numbers;
    int hidden = 0; // measures drawn as part of a preceding multi-measure rest
    bool skip = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement() && xml.name() == u"part")
            break; // every part has the same measures
        if (!xml.isStartElement())
            continue;
        if (xml.name() == u"measure") {
            skip = hidden > 0;
            if (skip) {
                --hidden;
                continue;
            }
            // A pickup is number 0 and an uncounted measure is "X1". Neither is printed.
            numbers.append(xml.attributes().value("number").toInt());
        } else if (xml.name() == u"multiple-rest" && !skip) {
            hidden = qMax(0, xml.readElementText().toInt() - 1);
        }
    }
    return xml.hasError() ? QList<int>() : numbers;
}

Credits readCredits(const QString &file) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QXmlStreamReader xml(&f);
    Credits credits;
    QString type, shown; // the title on the first page
    // Everything of interest comes before the list of parts.
    while (!xml.atEnd() &&
           !(xml.readNext() == QXmlStreamReader::StartElement && xml.name() == u"part-list")) {
        if (!xml.isStartElement())
            continue;
        if (xml.name() == u"work-title" || (xml.name() == u"movement-title" && credits.title.isEmpty()))
            credits.title = xml.readElementText().simplified();
        else if (xml.name() == u"creator" && xml.attributes().value("type") == u"composer")
            credits.composer = xml.readElementText().simplified();
        else if (xml.name() == u"credit-type")
            type = xml.readElementText();
        else if (xml.name() == u"credit-words" && type == "title" && shown.isEmpty())
            shown = xml.readElementText().simplified();
    }
    // What the notation programs write into a new score. The page can still have a title.
    const QStringList empty{"タイトル", "Title", "Untitled score", "無題のスコア"};
    if (credits.title.isEmpty() || empty.contains(credits.title))
        credits.title = empty.contains(shown) ? QString() : shown;
    if (QStringList{"作曲者", "作曲者 / 編曲者", "Composer", "Composer / arranger"}.contains(
            credits.composer))
        credits.composer.clear();
    return credits;
}

// How much a class adds to System::density.
static int effort(const QString &cls) {
    static const QHash<QString, int> values{{"Note", 4},   {"Accidental", 4},   {"Arpeggio", 3},
                                            {"Stem", 2},   {"Beam", 2},         {"Hook", 2},
                                            {"Tuplet", 2}, {"Articulation", 1}, {"LedgerLine", 1}};
    return values.value(cls);
}

// The page position of the first point of an element.
static QPointF startOf(const QDomElement &e) {
    static const QRegularExpression number("[-+]?[0-9.]+(?:[eE][-+]?[0-9]+)?");
    const auto read = [](const QString &text, int most) {
        QList<double> values;
        for (auto it = number.globalMatch(text.left(400)); it.hasNext() && values.size() < most;)
            values.append(it.next().captured().toDouble());
        return values;
    };
    const auto start = read(e.hasAttribute("points") ? e.attribute("points") : e.attribute("d"), 2);
    if (start.size() < 2)
        return {-1, -1};
    const auto transform = e.attribute("transform");
    const auto m = read(transform, 6);
    if (transform.startsWith("matrix") && m.size() == 6)
        return QTransform(m[0], m[1], m[2], m[3], m[4], m[5]).map(QPointF(start[0], start[1]));
    if (transform.startsWith("translate") && !m.isEmpty())
        return {start[0] + m[0], start[1] + m.value(1)};
    return {start[0], start[1]};
}

// Reads the measures and the playing order. Returns the staves of every system.
// A physical system may occur several times in the playing order.
static QVector<QRectF> readPositions(Assets &a, const QString &file, int pages, QList<int> numbers) {
    QXmlStreamReader xml(readSmall(file));
    QHash<int, int> ids, places; // the system and the measure of an element
    QVector<QRectF> staves;
    QList<int> measures; // the system of every measure
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement())
            continue;
        auto attr = xml.attributes();
        auto number = [&](QString key) {
            bool ok = false;
            double v = attr.value(key).toDouble(&ok);
            if (!ok || !std::isfinite(v) || v < 0 || v > 100000000)
                throw badScore("position values");
            return v;
        };
        if (xml.name() == u"element") {
            int page = int(number("page"));
            if (page >= pages)
                throw badScore("missing page");
            QRectF box(number("x"), number("y"), number("sx"), number("sy"));
            if (!box.isValid())
                throw badScore("measure size");
            if (a.systems.empty() || a.systems.last().page != page ||
                qAbs(staves.last().top() - box.top()) > 1) {
                a.systems.append(System{page, {}, 0});
                staves.append(box);
            } else
                staves.last() |= box;
            ids.insert(int(number("id")), int(staves.size() - 1));
            places.insert(int(number("id")), int(measures.size()));
            measures.append(int(staves.size() - 1));
            a.measures.append({measures.last(), box.left(), box.right()});
        } else if (xml.name() == u"event") {
            int id = int(number("elid")), ms = int(number("position"));
            if (!ids.contains(id) || (!a.beats.empty() && ms < a.beats.last()))
                throw badScore("playing order");
            a.beats.append(ms);
            a.music.bars.append({ms, places[id], 0});
            if (!a.runs.empty() && a.runs.last().ms == ms)
                a.runs.last().system = ids[id];
            else if (a.runs.empty() || a.runs.last().system != ids[id])
                a.runs.append(Run{ids[id], a.runs.empty() ? 0 : ms});
        }
    }
    if (xml.hasError() || a.runs.empty())
        throw badScore("measure positions");
    a.firstStaff = staves.first().top();
    if (numbers.size() != measures.size()) {
        numbers.resize(measures.size());
        std::iota(numbers.begin(), numbers.end(), 1);
    }
    for (int i = 0; i < measures.size(); ++i)
        if (auto &first = a.systems[measures[i]].measure; !first)
            first = numbers[i];
    for (auto &bar : a.music.bars)
        bar.number = numbers[bar.index];
    return staves;
}

static QPointF startOfLine(const QString &points) {
    static const QRegularExpression between("[,\\s]+");
    const auto parts = points.split(between, Qt::SkipEmptyParts);
    return parts.size() < 2 ? QPointF() : QPointF(parts[0].toDouble(), parts[1].toDouble());
}

// The height of the first line of a staff, or 0 if there is none.
static double firstLine(const QByteArray &svg) {
    double top = 0;
    QXmlStreamReader xml(svg);
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement ||
            xml.attributes().value("class") != u"StaffLines")
            continue;
        const double y = startOfLine(xml.attributes().value("points").toString()).y();
        if (y > 0 && (!top || y < top))
            top = y;
    }
    return top;
}

// Up to 4.6, MuseScore Studio draws 360 units per inch instead of 1200. The
// resolution that is asked for makes the positions fit to the finer pages only.
static void fitPositions(Assets &a, QVector<QRectF> &staves, const QByteArray &firstPage) {
    constexpr double coarse = 360. / 1200;
    const double line = firstLine(firstPage), top = staves.first().top();
    if (line <= 0 || line > top * (1 + coarse) / 2)
        return;
    a.unit = coarse;
    a.firstStaff *= coarse;
    for (auto &box : staves)
        box = {box.topLeft() * coarse, box.size() * coarse};
    for (auto &measure : a.measures) {
        measure.left *= coarse;
        measure.right *= coarse;
    }
}

void readSteps(Assets &a, const QString &file) {
    a.steps.clear();
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64000000)
        return;
    QXmlStreamReader xml(&f);
    QHash<int, Step> places;
    QList<Step> steps;
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement)
            continue;
        const auto attr = xml.attributes();
        const auto number = [&](const char *key) { return attr.value(QLatin1String(key)).toDouble(); };
        if (xml.name() == u"element") {
            const QPointF at = QPointF(number("x"), number("y")) * a.unit;
            const auto found = std::ranges::find_if(a.systems, [&](const System &s) {
                return s.page == int(number("page")) && qAbs(s.staves.top() - at.y()) < 2;
            });
            if (found != a.systems.end())
                places.insert(int(number("id")), {0, int(found - a.systems.begin()), at.x()});
        } else if (xml.name() == u"event") {
            const auto place = places.constFind(int(number("elid")));
            const int ms = int(number("position"));
            if (place == places.cend() || ms < 0 || (!steps.isEmpty() && ms < steps.last().ms))
                return;
            steps.append(*place);
            steps.last().ms = ms;
        }
    }
    if (!xml.hasError())
        a.steps = steps;
}

// In document order, so that the parts of one spanner stay neighbours.
static QList<QDomElement> drawnElements(const QDomDocument &doc,
                                        const QSet<QString> &tags = {"path", "text", "polyline", "image",
                                                                     "use"}) {
    QList<QDomElement> nodes;
    for (QDomNode node = doc.documentElement(); !node.isNull();) {
        if (node.isElement() && tags.contains(node.nodeName()))
            nodes.append(node.toElement());
        if (!node.firstChild().isNull()) {
            node = node.firstChild();
            continue;
        }
        while (!node.isNull() && node.nextSibling().isNull())
            node = node.parentNode();
        node = node.nextSibling();
    }
    return nodes;
}

// Classes drawn as one connected shape. Everything else may be a word.
static const QSet<QString> shapes{"",
                                  "StaffLines",
                                  "Note",
                                  "Stem",
                                  "Hook",
                                  "Beam",
                                  "LedgerLine",
                                  "SlurSegment",
                                  "TieSegment",
                                  "LaissezVibSegment",
                                  "BarLine",
                                  "Bracket",
                                  "Rest",
                                  "Accidental",
                                  "NoteDot",
                                  "Clef",
                                  "KeySig",
                                  "TimeSig",
                                  "Articulation",
                                  "Arpeggio",
                                  "Image",
                                  "HairpinSegment",
                                  "GlissandoSegment",
                                  "Tuplet"};

struct Named {
    QString id, cls;
    int order;
    QRectF box;
};

// Joins the parts of one spanner. An octave line, for example, consists of its
// text, hook and line.
static QList<QLineF> joinSpanners(const QList<Named> &named, double unit) {
    QList<QLineF> links;
    auto nearest = [](const QRectF &box, QPointF point) {
        return QPointF(qBound(box.left(), point.x(), box.right()),
                       qBound(box.top(), point.y(), box.bottom()));
    };
    for (int n = 1; n < named.size(); ++n) {
        for (int m = qMax(0, n - 3); m < n; ++m) {
            const auto &one = named[m], &two = named[n];
            if (one.cls != two.cls || two.order - one.order > 3 ||
                !(one.cls.endsWith("Segment") || one.cls == "Tuplet"))
                continue;
            const auto from = nearest(one.box, two.box.center());
            const auto to = nearest(two.box, from);
            if (QLineF(from, to).length() < 2 * unit)
                links.append(QLineF(from, to));
        }
    }
    return links;
}

static Drawn::Kind kindOf(const QString &cls) {
    static const QHash<QString, Drawn::Kind> kinds{{"", Drawn::Fixed},
                                                   {"StaffLines", Drawn::Fixed},
                                                   {"BarLine", Drawn::Fixed},
                                                   {"VoltaSegment", Drawn::Fixed},
                                                   {"SystemDivider", Drawn::Fixed},
                                                   {"Bracket", Drawn::Header},
                                                   {"InstrumentName", Drawn::Header},
                                                   {"MeasureNumber", Drawn::Header},
                                                   {"Clef", Drawn::Header},
                                                   {"KeySig", Drawn::Header},
                                                   {"TimeSig", Drawn::Header},
                                                   {"Note", Drawn::Head},
                                                   {"Stem", Drawn::Stem},
                                                   {"StemSlash", Drawn::Stem},
                                                   {"Hook", Drawn::Hook},
                                                   {"Accidental", Drawn::Before},
                                                   {"Arpeggio", Drawn::Before},
                                                   {"ChordBracket", Drawn::Before},
                                                   {"NoteDot", Drawn::After},
                                                   {"Beam", Drawn::Long},
                                                   {"Tuplet", Drawn::Long},
                                                   {"TremoloTwoChord", Drawn::Long},
                                                   {"Tempo", Drawn::Words},
                                                   {"StaffText", Drawn::Words},
                                                   {"SystemText", Drawn::Words},
                                                   {"Text", Drawn::Words},
                                                   {"Expression", Drawn::Words},
                                                   {"RehearsalMark", Drawn::Words},
                                                   {"Harmony", Drawn::Words},
                                                   {"InstrumentChange", Drawn::Words},
                                                   {"Image", Drawn::Picture}};
    return kinds.value(cls, cls.endsWith("Segment") ? Drawn::Long : Drawn::Silent);
}

static QByteArray without(const QDomDocument &doc, const QSet<QString> &tags) {
    auto copy = doc.cloneNode().toDocument();
    for (auto &element : drawnElements(copy, tags))
        element.parentNode().removeChild(element);
    return copy.toByteArray(-1);
}

// Only touches what belongs to its page, so that others can be read at the same time.
static void readPage(Assets &a, int p, QDomDocument &doc, const QVector<QRectF> &staves) {
    const auto nodes = drawnElements(doc);
    QList<Named> named;
    QVector<QPointF> lines;
    QList<QPair<double, int>> efforts; // height on the page, value
    QList<Drawn> drawn;
    QSet<QString> holes;
    for (int n = 0; n < nodes.size(); ++n) {
        auto e = nodes.at(n);
        for (auto name : {"href", "xlink:href"}) {
            auto link = e.attribute(name);
            if (!link.isEmpty() && !link.startsWith('#') && !link.startsWith("data:image/"))
                throw badScore("external image");
        }
        auto cls = e.attribute("class");
        if (const int value = effort(cls))
            efforts.append({startOf(e).y(), value});
        const auto id = "svc" + QString::number(n);
        e.setAttribute("id", id);
        drawn.append({id, kindOf(cls), {}});
        if (e.parentNode().toElement().tagName() == "clipPath") // only the shape of a hole
            holes.insert(id);
        if (!shapes.contains(cls) || cls == "Tuplet" || cls == "HairpinSegment")
            named.append({id, cls, n, {}});
        if (cls == "StaffLines") {
            if (const auto start = startOfLine(e.attribute("points")); !start.isNull())
                lines.append(start);
        }
    }
    auto svg = doc.toByteArray(-1);
    QSvgRenderer renderer(svg);
    QRectF page = renderer.viewBoxF();
    if (!renderer.isValid() || !page.isValid() || renderer.animated())
        throw badScore("SVG drawing");
    auto &made = a.pages[p];
    made = Page{svg, page, {}, {}, {}};
    if (!drawnElements(doc, {"image"}).isEmpty()) {
        made.notes = without(doc, {"image"});
        made.pictures = without(
            doc, {"path", "text", "polyline", "use", "polygon", "line", "rect", "circle", "ellipse"});
    }
    double upper = page.bottom(), lower = page.top();
    for (int i = 0; i < staves.size(); ++i) {
        if (a.systems[i].page != p)
            continue;
        upper = qMin(upper, staves[i].top());
        lower = qMax(lower, staves[i].bottom());
    }
    const auto nearestSystem = [&](double y) {
        int owner = -1;
        double best = 0;
        for (int i = 0; i < staves.size(); ++i) {
            if (a.systems[i].page != p)
                continue;
            const double distance = std::max({0., staves[i].top() - y, y - staves[i].bottom()});
            if (owner < 0 || distance < best) {
                owner = i;
                best = distance;
            }
        }
        return owner;
    };
    for (const auto &[y, value] : efforts)
        if (const int owner = nearestSystem(y); owner >= 0)
            a.systems[owner].density += value;
    for (auto &item : drawn)
        item.box = renderer.transformForElement(item.id).mapRect(renderer.boundsOnElement(item.id));
    Marks marks;
    for (auto &item : named) {
        const auto rect = item.box = drawn[item.order].box;
        if (item.cls == "RehearsalMark") {
            const int owner = nearestSystem(rect.center().y());
            if (owner >= 0)
                a.systems[owner].rehearsal = true;
        }
        if (item.cls != "Text" || (rect.bottom() > upper && rect.top() < lower)) {
            if (!shapes.contains(item.cls))
                marks.words.append(rect);
            continue;
        }
        marks.pageTexts.append(rect);
        if (!p && rect.bottom() < a.firstStaff - 10 * a.unit)
            a.headerEnd = qMax(a.headerEnd, rect.bottom());
    }
    for (int i = 0; i < staves.size(); ++i) {
        auto &sys = a.systems[i];
        if (sys.page != p)
            continue;
        auto s = staves[i];
        if (!page.adjusted(-2, -2, 2, 2).contains(s))
            throw badScore("measure coordinates");
        double space = 0;
        bool aligned = false;
        for (auto pt : lines) {
            double dy = pt.y() - s.top();
            if (qAbs(dy) < 2)
                aligned = true;
            if (dy > 2 && dy < s.height() && (!space || dy < space))
                space = dy;
        }
        if (!lines.empty() && !aligned)
            throw badScore("staff coordinates");
        sys.space = space > 0 ? space : s.height() / 4;
        double pad =
            qBound(0., qMin(s.left(), page.right() - s.right()) - 2 * sys.space, page.width() * .08);
        sys.bounds = QRectF(page.left() + pad, s.top(), page.width() - 2 * pad, s.height());
        sys.indent = s.left() - page.center().x();
        sys.shortLine = s.width() < page.width() * .6;
    }
    double unit = 0;
    for (auto &sys : a.systems)
        if (sys.page == p)
            unit = qMax(unit, sys.space);
    marks.words.removeIf([&](const QRectF &r) { return r.height() > 6 * unit; });
    marks.links = joinSpanners(named, unit);
    assignInk(a, p, renderer, staves, marks, drawn);
    // Without the background of the page
    drawn.removeIf([&](const Drawn &d) {
        return d.system < 0 || d.box.height() > page.height() / 2 || holes.contains(d.id);
    });
    made.drawn = drawn;
}

void readPages(Assets &a, const QStringList &files, const QString &positions, QList<int> numbers) {
    if (files.empty() || files.size() > 500)
        throw badScore("page count");
    auto staves = readPositions(a, positions, int(files.size()), numbers);
    qint64 total = 0;
    QList<QByteArray> contents;
    for (const auto &file : files) {
        contents.append(readSmall(file));
        total += contents.last().size();
        if (total > 320000000)
            throw badScore("size");
    }
    fitPositions(a, staves, contents.at(a.systems.first().page));
    for (int i = 0; i < staves.size(); ++i)
        a.systems[i].staves = staves[i];
    a.pages.resize(files.size());
    // Nobody else may hold these lists, or each page would be written to a copy of its own.
    a.pages.detach();
    a.systems.detach();
    QVector<QString> errors(files.size());
    const auto found = errors.data();
    each(int(files.size()), 8, [&, found](int p) {
        try {
            QDomDocument doc;
            if (!doc.setContent(contents.at(p)))
                throw badScore("SVG");
            readPage(a, p, doc, staves);
        } catch (const QString &error) {
            found[p] = error;
        } catch (const std::exception &) { // no memory left
            found[p] = badScore("memory");
        }
    });
    for (const auto &error : errors)
        if (!error.isEmpty())
            throw error;
}

int Plan::index(int ms) const {
    if (outro > 0 && ms >= musicEnd())
        return Change::Closing;
    if (ms < intro)
        return Change::Title;
    auto it = std::upper_bound(scenes.begin(), scenes.end(), ms - intro,
                               [](int t, const Scene &s) { return t < s.ms; });
    return int(it - scenes.begin()) - 1;
}

Change Plan::change(int ms) const {
    if (edit.fade <= 0 || scenes.empty())
        return {};
    const int i = index(ms);
    const bool title = i == Change::Title, closing = i == Change::Closing;
    // A score that runs is a single screen.
    const bool runs = edit.flow.on && i >= 0;
    const int start = qMax(from, title ? 0 : closing ? musicEnd() : sceneStart(runs ? 0 : i));
    const int end = qMin(to, title     ? sceneStart(0)
                             : closing ? duration
                             : runs    ? musicEnd()
                                       : sceneEnd(i));
    const int before = closing ? index(start - 1) : runs ? int(Change::Title) : i - 1;
    // A title that moves brings itself in.
    const bool enters = title && start == 0 && edit.opening.moves();
    const bool opens = start > from || (edit.fadeIn && !enters), closes = end == to && edit.fadeOut;
    // A short last screen shares its time between both transitions.
    const int length = qMin(edit.fade, (end - start) / (opens && closes ? 2 : 1));
    if (opens && ms < start + length)
        return {start, length, start == from ? int(Change::Blank) : before, i};
    if (closes && ms >= end - length)
        return {end - length, length, i, Change::Blank};
    return {};
}

int Plan::adjacent(int ms, int direction) const {
    const int now = index(ms), count = int(scenes.size());
    const int next = (now == Change::Closing ? count : now) + direction;
    if (next < 0)
        return 0;
    if (next >= count)
        return next == count && outro > 0 ? musicEnd() : ms;
    return sceneStart(next);
}

int Plan::soundAt(int ms) const {
    const int score = ms - intro;
    if (score < 0 || ms >= musicEnd())
        return -1;
    if (edit.audioPath.isEmpty())
        return score < scoreDuration ? score : -1;
    const int position = score + edit.audioStart;
    return position < 0 || position >= edit.audioEnd ? -1 : position;
}

int Plan::videoAt(int ms) const { return intro + ms - (edit.audioPath.isEmpty() ? 0 : edit.audioStart); }

QString titleOf(const Assets &a) {
    return a.credits.title.isEmpty() ? QFileInfo(a.source).completeBaseName() : a.credits.title;
}

// The least space between the lines of a staff, in a picture with 1080 rows, for
// two systems above a piano.
constexpr double smallest = 8;

Plan arrange(const Assets &a, const Edit &e) {
    Plan p;
    p.edit = e;
    p.cut =
        e.boundary < 0
            ? (a.headerEnd > 0 ? a.headerEnd + qMin(65. * a.unit, (a.firstStaff - a.headerEnd) * .3) : 0)
            : e.boundary * a.firstStaff / 100.;
    p.intro = p.cut > 0 || !e.opening.printed() ? e.intro : 0;
    p.scoreDuration = a.duration;
    p.duration = p.intro + a.duration;
    if (!e.audioPath.isEmpty())
        p.duration = p.intro + qMax(a.duration, e.audioEnd - e.audioStart);
    if (e.ending.on())
        p.duration += p.outro = e.ending.lasts;
    if (e.piano.on)
        p.stage -= e.piano.rows();
    p.to = p.duration;
    const double w = 1920 - 2 * e.margin, h = p.stage - 2 * e.margin;
    if (e.flow.on) { // the screens only tell which system the music is in
        const double scale = Ribbon::usualScale(Ribbon::roomOf(a), h);
        for (int i = 0; i < a.runs.size(); ++i)
            p.scenes.append(Scene{i, 1, a.runs[i].ms, scale, a.systems[a.runs[i].system].measure});
        return p;
    }
    const double whole = 1080 - 2 * e.margin; // without a piano
    QList<double> sizes;
    for (auto &s : a.systems)
        sizes.append(w * s.space / s.bounds.width());
    std::sort(sizes.begin(), sizes.end());
    double base = qMin(24., sizes[sizes.size() / 2]);
    // A rehearsal mark whose section ends with its system.
    auto shortSection = [&](int i) {
        const auto &here = a.systems[a.runs[i].system];
        if (!here.rehearsal || i + 1 == a.runs.size())
            return here.rehearsal;
        const int next = a.runs[i + 1].system;
        return next != a.runs[i].system + 1 || a.systems[next].rehearsal;
    };
    for (int i = 0; i < a.runs.size();) {
        auto first = a.runs[i].system;
        auto s = a.systems[first];
        int count = e.groups.value(i, e.count);
        int used = 1;
        double unit = std::min({base, w * s.space / s.bounds.width(), h * s.space / s.bounds.height()});
        double height = s.bounds.height() / s.space;
        const double wide = std::min(base, w * s.space / s.bounds.width());
        const int limit = count == 0 ? 2 : qBound(1, count, 4);
        while (used < limit && i + used < a.runs.size()) {
            if (a.runs[i + used].system != first + used || e.groups.contains(i + used))
                break;
            const auto &next = a.systems[first + used];
            // Screens joined by hand stay joined, and the automatic layout pairs
            // two sections of one system each.
            const bool pair = !count && used == 1 && shortSection(i) && shortSection(i + 1);
            if (e.markFirst && next.rehearsal && !e.groups.contains(i) && !pair)
                break;
            height += next.bounds.height() / next.space;
            double size =
                std::min({unit, w * next.space / next.bounds.width(), (h - 48 * used) / height});
            // The piano takes room, but the same systems stay together above it
            // for as long as they can be read.
            if (!count) {
                const double usual =
                    std::min({wide, w * next.space / next.bounds.width(), (whole - 48 * used) / height});
                if (usual < qMax(base * .9, 12.) || size < smallest)
                    break;
            }
            ++used;
            unit = size;
        }
        int start = a.runs[i].ms;
        if (i)
            start = qBound(a.runs[i - 1].ms + 1, start + e.offsets.value(i),
                           i + 1 < a.runs.size() ? a.runs[i + 1].ms - 1 : a.duration - 1);
        if (!p.scenes.empty())
            start = qMax(start, p.scenes.last().ms + 1);
        int measure = 0;
        for (int k = 0; k < used && !measure; ++k)
            measure = a.systems[a.runs[i + k].system].measure;
        p.scenes.append(Scene{i, used, start, unit, measure});
        i += used;
    }
    return p;
}

Plan upToMusic(Plan p) {
    p.duration = p.musicEnd();
    p.outro = 0;
    p.edit.ending.design = 0;
    p.to = qMin(p.to, p.duration);
    return p;
}

Plan cut(Plan p, const Extent &part, const Music &music) {
    constexpr int least = Extent::shortest;
    if (part.kind == Extent::Times) {
        p.from = part.from;
        p.to = part.to;
    } else if (part.kind == Extent::Bars && !music.bars.isEmpty()) {
        const int first = qMax(0, music.find(part.first));
        // The last measure is looked for behind the first one, which may be a repeat.
        const int last = qMax(first, music.find(qMax(part.first, part.last), first));
        p.from = p.intro + music.bars[first].ms;
        p.to = last + 1 < music.bars.size() ? p.intro + music.bars[last + 1].ms : p.musicEnd();
    }
    p.from = qBound(0, p.from, qMax(0, p.duration - least));
    p.to = qBound(qMin(p.from + least, p.duration), p.to, p.duration);
    return p;
}

Plan cut(const Plan &plan, const Shorts &shorts, const Music &music) {
    auto p = cut(upToMusic(plan), shorts.extent, music);
    if (!shorts.finale.on())
        return p;
    while (p.scenes.size() > 1 && p.sceneStart(int(p.scenes.size()) - 1) >= p.to)
        p.scenes.removeLast();
    p.outro = shorts.finale.lasts;
    p.duration = p.to + p.outro;
    p.to = p.duration;
    return p;
}

Edit automaticAround(const Assets &a, const Plan &p, int scene) {
    Edit result = p.edit;
    if (scene < 0)
        return result;
    const auto manual = [&](int i) { return p.edit.groups.contains(p.scenes[i].first); };
    // Screens split by hand belong together, so look back to where that began.
    int start = scene;
    while (start > 0 && manual(start) && manual(start - 1))
        --start;
    Edit clean = p.edit;
    clean.groups.removeIf([&](auto it) { return it.key() >= p.scenes[start].first; });
    // Everything the automatic layout would show together with this screen.
    const int first = p.scenes[scene].first, end = first + p.scenes[scene].count;
    int from = first, to = end;
    for (const auto &s : arrange(a, clean).scenes)
        if (s.first < end && s.first + s.count > first) {
            from = qMin(from, s.first);
            to = qMax(to, s.first + s.count);
        }
    const auto inside = [&](auto it) { return it.key() >= from && it.key() < to; };
    result.groups.removeIf(inside);
    result.offsets.removeIf(inside);
    return result;
}

Pose poseAt(const Plan &p, int ms) {
    int i = p.index(ms);
    if (i < 0)
        return {};
    const auto &e = p.edit;
    auto scene = p.scenes[i];
    Pose pose = e.flow.on ? e.base : e.poses.value(scene.first, e.base);
    int t = ms - p.intro;
    for (auto it = e.keys.lowerBound(e.flow.on ? 0 : scene.ms); it != e.keys.end() && it.key() <= t;
         ++it) {
        auto next = std::next(it);
        int stop = next == e.keys.end() ? t : qMin(t, next.key());
        double u = e.motion ? qMin(1., double(stop - it.key()) / e.motion) : 1.;
        u = u * u * (3 - 2 * u);
        auto mix = [u](int x, int y) { return qRound(x + (y - x) * u); };
        pose = {mix(pose.zoom, it->zoom), mix(pose.x, it->x), mix(pose.y, it->y)};
    }
    return pose;
}
