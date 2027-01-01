#include "score.h"
#include <QDomDocument>
#include <cmath>
#include <numeric>
#include "flow.h"
#include "layout.h"
#include "parts.h"
#include "info.h"
#include "reading.h"

QByteArray readSmall(const QString &name) {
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

// A physical system may occur several times in the playing order.
Positions readPositions(Engraving &a, const QString &file, int pages, QList<int> numbers) {
    QXmlStreamReader xml(readSmall(file));
    QHash<int, int> ids, places; // the system and the measure of an element
    Positions result;
    auto &[staves, runs, beats, bars] = result;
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
            if (!ids.contains(id) || (!beats.empty() && ms < beats.last()))
                throw badScore("playing order");
            beats.append(ms);
            bars.append({ms, places[id], 0});
            if (!runs.empty() && runs.last().ms == ms)
                runs.last().system = ids[id];
            else if (runs.empty() || runs.last().system != ids[id])
                runs.append(Run{ids[id], runs.empty() ? 0 : ms});
        }
    }
    if (xml.hasError() || runs.empty())
        throw badScore("measure positions");
    a.firstStaff = staves.first().top();
    if (numbers.size() != measures.size()) {
        numbers.resize(measures.size());
        std::iota(numbers.begin(), numbers.end(), 1);
    }
    for (int i = 0; i < measures.size(); ++i)
        if (auto &first = a.systems[measures[i]].measure; !first)
            first = numbers[i];
    for (auto &bar : bars)
        bar.number = numbers[bar.index];
    return result;
}

QPointF startOfLine(const QString &points) {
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
void fitPositions(Engraving &a, QVector<QRectF> &staves, const QByteArray &firstPage) {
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

void readSteps(Engraving &a, const QString &file) {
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

Drawn::Kind kindOf(const QString &cls) {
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
    auto found = readPositions(a, positions, int(files.size()), numbers);
    a.runs = found.runs;
    a.beats = found.beats;
    a.music.bars = found.bars;
    auto &staves = found.staves;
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
    const auto failed = errors.data();
    each(int(files.size()), 8, [&, failed](int p) {
        try {
            QDomDocument doc;
            if (!doc.setContent(contents.at(p)))
                throw badScore("SVG");
            readPage(a, p, doc, staves);
        } catch (const QString &error) {
            failed[p] = error;
        } catch (const std::exception &) { // no memory left
            failed[p] = badScore("memory");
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

int Plan::actOf(int index) const {
    return index == Change::Closing ? acts() - 1 : index < 0 ? 0 : scenes[index].act;
}

std::pair<int, int> Plan::span(int act) const {
    const auto [first, last] = std::ranges::equal_range(scenes, act, {}, &Scene::act);
    return {int(first - scenes.begin()), int(last - scenes.begin())};
}

Plan Plan::part(int act) const {
    auto result = *this;
    if (edit.acts.isEmpty())
        return result;
    result.edit = partOf(edit, act);
    result.measure();
    return result;
}

Plan Plan::scoreOnly() const {
    auto result = *this;
    for (int act = 0; act <= edit.acts.size(); ++act) {
        auto &look = result.edit.look(act);
        look.piano.on = false;
        look.visual.kind = 0;
    }
    result.edit.info.look = 0;
    result.measure();
    return result;
}

bool Plan::crosses(const Change &change) const {
    return change.from >= 0 && change.to >= 0 && scenes[change.from].act != scenes[change.to].act;
}

Crossing Plan::way(const Change &change) const {
    if (crosses(change))
        return edit.acts[scenes[change.to].act - 1].enters();
    return edit.look(actOf(change.to == Change::Blank ? change.from : change.to));
}

Change Plan::change(int ms) const {
    if (scenes.empty())
        return {};
    const int i = index(ms), act = actOf(i);
    const bool title = i == Change::Title, closing = i == Change::Closing;
    // A score that runs is a single screen.
    const auto [first, last] = edit.look(act).flow.on && i >= 0 ? span(act) : std::pair(i, i + 1);
    const int start = qMax(from, title ? 0 : closing ? musicEnd() : sceneStart(first));
    const int end = qMin(to, title ? sceneStart(0) : closing ? duration : sceneEnd(last - 1));
    const int before = closing ? index(start - 1) : first - 1;
    // A title that moves brings itself in.
    const bool enters = title && start == 0 && edit.opening.moves();
    const Change in{start, 0, start == from ? int(Change::Blank) : before, i};
    int opens = start > from || (edit.fadeIn && !enters) ? way(in).fade : 0;
    int closes = end == to && edit.fadeOut ? edit.look(act).fade : 0;
    // A short last screen shares its time between both transitions.
    const int most = (end - start) / (opens > 0 && closes > 0 ? 2 : 1);
    opens = qMin(opens, most);
    closes = qMin(closes, most);
    if (ms < start + opens)
        return {start, opens, in.from, i};
    if (closes > 0 && ms >= end - closes)
        return {end - closes, closes, i, Change::Blank};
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

Crossing Act::enters() const {
    constexpr int least = 900;
    if (own)
        return entrance;
    Crossing result = *this;
    if (fade > 0)
        result.fade = qMax(fade, least);
    return result;
}

Edit partOf(const Edit &whole, int act) {
    auto part = whole;
    static_cast<Appearance &>(part) = whole.look(act);
    part.acts.clear();
    return part;
}

Edit withPart(const Edit &whole, int act, Edit part) {
    part.acts = whole.acts;
    if (act < 1 || act > whole.acts.size())
        return part;
    static_cast<Appearance &>(part.acts[act - 1]) = part;
    static_cast<Appearance &>(part) = whole;
    // They share the notes of the piano.
    part.piano.midi = part.acts[act - 1].piano.midi;
    part.piano.shift = part.acts[act - 1].piano.shift;
    return part;
}

void tidyActs(Edit &e, int duration) {
    auto &acts = e.acts;
    std::ranges::stable_sort(acts, {}, &Act::ms);
    acts.removeIf([&](const Act &act) { return act.ms > duration - Act::shortest; });
    for (int i = 0; i < acts.size();) {
        const int before = i ? acts[i - 1].ms : 0;
        if (acts[i].ms - before >= Act::shortest) {
            ++i;
        } else if (i) { // what comes later wins
            acts.removeAt(--i);
        } else {
            static_cast<Appearance &>(e) = acts.takeFirst();
        }
    }
    acts.resize(qMin(acts.size(), qsizetype(Act::most)));
    for (auto &act : acts) {
        act.piano.midi = e.piano.midi;
        act.piano.shift = e.piano.shift;
    }
}

// The run that is played at a time of the music
static int runAt(const Assets &a, int ms) {
    return qMax(0, int(std::ranges::upper_bound(a.runs, ms, {}, &Run::ms) - a.runs.begin()) - 1);
}

// The first run of an act. One that is about to begin counts, or the one before would be seen
// for a moment.
constexpr int soon = 60; // ms
static int firstRun(const Assets &a, const Edit &e, int act) {
    return act ? runAt(a, e.acts[act - 1].ms + soon) : 0;
}

// Fills the runs from first on, up to the end, with the screens of an act.
void Plan::measure() {
    top = 0;
    stage = edit.stage();
    const int rows = qMin(rowsOf(edit.info), stage / 2);
    (edit.info.below() ? stage : top) += edit.info.below() ? -rows : rows;
}

static void arrange(Plan &p, const Assets &a, int act, int first, int end, int from, int to) {
    const auto &e = p.edit.look(act);
    if (!a.printed() || !e.printed()) { // one screen on which only the notes move
        p.scenes.append(Scene{0, 0, from, 1, 0, act});
        return;
    }
    const auto rows = p.part(act);
    // What is told in a corner may stand in the margin.
    const double w = 1920 - 2 * e.margin;
    const double h = rows.stage - rows.top - 2 * e.margin + (rows.edit.info.on() ? e.margin / 2. : 0);
    if (e.flow.on) { // the screens only tell which system the music is in
        const double scale = Ribbon::usualScale(Ribbon::roomOf(a), h);
        for (int i = first; i < end; ++i)
            p.scenes.append(
                Scene{i, 1, qMax(from, a.runs[i].ms), scale, a.systems[a.runs[i].system].measure, act});
        return;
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
    for (int i = first; i < end;) {
        auto top = a.runs[i].system;
        auto s = a.systems[top];
        int count = e.groups.value(i, e.count);
        int used = 1;
        double unit = std::min({base, w * s.space / s.bounds.width(), h * s.space / s.bounds.height()});
        double height = s.bounds.height() / s.space;
        const double wide = std::min(base, w * s.space / s.bounds.width());
        const int limit = count == 0 ? 2 : qBound(1, count, 4);
        while (used < limit && i + used < end) {
            if (a.runs[i + used].system != top + used || e.groups.contains(i + used))
                break;
            const auto &next = a.systems[top + used];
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
        if (act && i == first)
            start = from;
        else if (i)
            start = qBound(a.runs[i - 1].ms + 1, start + e.offsets.value(i),
                           i + 1 < a.runs.size() ? a.runs[i + 1].ms - 1 : a.duration - 1);
        if (!p.scenes.empty())
            start = qMax(qMin(start, to - 1), p.scenes.last().ms + 1);
        int measure = 0;
        for (int k = 0; k < used && !measure; ++k)
            measure = a.systems[a.runs[i + k].system].measure;
        p.scenes.append(Scene{i, used, start, unit, measure, act});
        i += used;
    }
}

// Without a score there is nothing to be seen but the notes.
void suitNotes(Appearance &look) {
    look.flow.on = look.flow.grows = false;
    look.visual.place = Visual::Alone;
    if (!look.visual.on())
        look.visual.kind = Visual::usual;
}

Plan arrange(const Assets &a, const Edit &e) {
    Plan p;
    p.edit = e;
    if (!e.acts.isEmpty())
        tidyActs(p.edit, a.duration);
    if (!a.printed())
        for (int act = 0; act <= p.edit.acts.size(); ++act)
            suitNotes(p.edit.look(act));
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
    p.measure();
    p.to = p.duration;
    // A system that sounds while the appearance changes is shown by both.
    const auto &acts = p.edit.acts;
    for (int act = 0; act <= acts.size(); ++act) {
        const bool last = act == acts.size();
        const int from = act ? acts[act - 1].ms : 0, to = last ? a.duration : acts[act].ms;
        const int first = firstRun(a, p.edit, act);
        const int end = last ? int(a.runs.size()) : qMax(first, runAt(a, to - soon)) + 1;
        arrange(p, a, act, first, end, from, to);
    }
    return p;
}

// What was done by hand to the screens belongs to runs. Every act gets that of all of them.
static void share(const Assets &a, Edit &e) {
    Appearance all;
    for (int act = 0; act <= e.acts.size(); ++act) {
        const int first = firstRun(a, e, act);
        const auto take = [first](auto &to, const auto &from) {
            to.removeIf([first](auto it) { return it.key() >= first; });
            for (auto it = from.lowerBound(first); it != from.end(); ++it)
                to.insert(it.key(), it.value());
        };
        const auto &look = e.look(act);
        take(all.groups, look.groups);
        take(all.offsets, look.offsets);
        take(all.poses, look.poses);
    }
    for (int act = 0; act <= e.acts.size(); ++act) {
        auto &look = e.look(act);
        look.groups = all.groups;
        look.offsets = all.offsets;
        look.poses = all.poses;
    }
}

// The number of the act at a time of the music
static int actAt(const Edit &e, int ms) {
    return int(std::ranges::upper_bound(e.acts, ms, {}, &Act::ms) - e.acts.begin());
}

Edit divided(const Assets &a, Edit e, int ms) {
    const int before = actAt(e, ms), start = before ? e.acts[before - 1].ms : 0;
    const int end = before < e.acts.size() ? e.acts[before].ms : a.duration;
    if (ms - start < Act::shortest || end - ms < Act::shortest || e.acts.size() >= Act::most)
        return e;
    Act fresh;
    static_cast<Appearance &>(fresh) = e.look(before);
    fresh.ms = ms;
    e.acts.insert(before, fresh);
    return e;
}

Edit united(const Assets &a, Edit e, int act, bool likeLater) {
    if (act < 1 || act > e.acts.size())
        return e;
    share(a, e);
    if (likeLater)
        e.look(act - 1) = e.look(act);
    e.acts.removeAt(act - 1);
    return e;
}

Edit dressed(const Assets &a, Edit e, int from, int to, const Appearance &look) {
    share(a, e);
    Act fresh, rest;
    static_cast<Appearance &>(fresh) = look;
    fresh.groups = e.groups;
    fresh.offsets = e.offsets;
    fresh.poses = e.poses;
    fresh.ms = from;
    const int after = actAt(e, to);
    if (after && e.acts[after - 1].ms == to)
        rest = e.acts[after - 1];
    else
        static_cast<Appearance &>(rest) = e.look(after);
    rest.ms = to;
    e.acts.removeIf([&](const Act &act) { return act.ms >= from && act.ms <= to; });
    e.acts.append(fresh);
    if (a.duration - to >= Act::shortest)
        e.acts.append(rest);
    tidyActs(e, a.duration);
    return e;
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

// The usual video may show nothing but the moving notes. The strip with the score needs its screens,
// high enough for a system of a piano piece that is as wide as the strip.
static Plan withScore(const Plan &plan, const Assets &a) {
    constexpr int share = 35;
    auto edit = plan.edit;
    bool lacks = false;
    for (int act = 0; act <= edit.acts.size(); ++act)
        if (auto &look = edit.look(act); !look.printed()) {
            look.visual.place = Visual::Below;
            look.visual.share = share;
            lacks = true;
        }
    return lacks ? arrange(a, edit) : plan;
}

Plan cut(const Plan &plan, const Shorts &shorts, const Assets &a) {
    const bool strip = shorts.tall() && shorts.score && a.printed();
    auto p = cut(upToMusic(strip ? withScore(plan, a) : plan), shorts.extent, a.music);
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
    const int act = p.scenes[scene].act;
    auto &look = result.look(act);
    const auto manual = [&](int i) {
        return p.scenes[i].act == act && look.groups.contains(p.scenes[i].first);
    };
    // Screens split by hand belong together, so look back to where that began.
    int start = scene;
    while (start > 0 && manual(start) && manual(start - 1))
        --start;
    Edit clean = p.edit;
    clean.look(act).groups.removeIf([&](auto it) { return it.key() >= p.scenes[start].first; });
    // Everything the automatic layout would show together with this screen.
    const int first = p.scenes[scene].first, end = first + p.scenes[scene].count;
    int from = first, to = end;
    for (const auto &s : arrange(a, clean).scenes)
        if (s.act == act && s.first < end && s.first + s.count > first) {
            from = qMin(from, s.first);
            to = qMax(to, s.first + s.count);
        }
    const auto inside = [&](auto it) { return it.key() >= from && it.key() < to; };
    look.groups.removeIf(inside);
    look.offsets.removeIf(inside);
    return result;
}

Pose poseAt(const Plan &p, int ms) { return poseOf(p, p.index(ms), ms); }

Pose poseOf(const Plan &p, int i, int ms) {
    if (i < 0)
        return {};
    auto scene = p.scenes[i];
    const auto &e = p.edit.look(scene.act);
    const auto &keys = p.edit.keys;
    Pose pose = e.flow.on ? e.base : e.poses.value(scene.first, e.base);
    int t = ms - p.intro;
    if (e.flow.on) // all of it is one screen
        scene.ms = scene.act ? p.scenes[p.span(scene.act).first].ms : 0;
    for (auto it = keys.lowerBound(scene.ms); it != keys.end() && it.key() <= t; ++it) {
        auto next = std::next(it);
        int stop = next == keys.end() ? t : qMin(t, next.key());
        double u = e.motion ? qMin(1., double(stop - it.key()) / e.motion) : 1.;
        u = u * u * (3 - 2 * u);
        auto mix = [u](int x, int y) { return qRound(x + (y - x) * u); };
        pose = {mix(pose.zoom, it->zoom), mix(pose.x, it->x), mix(pose.y, it->y)};
    }
    return pose;
}
