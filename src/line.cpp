#include "line.h"
#include "parts.h"
#include "reading.h"
#include <charconv>

namespace {
constexpr double widest = 100;  // spaces in one part of the line
constexpr double beyond = 4;    // spaces by which its neighbours reach into it
constexpr double apart = 15;    // spaces from the staves, where the score ends
constexpr double stretched = 2; // times as wide as on the pages, which no spacing of its own is

// One element of a page as it is written there
struct Element {
    QByteArray text; // without its end, so that a name can be added
    Drawn::Kind kind;
    bool words;  // a text, which may stand in a frame
    QRectF hull; // of its points, where they are
};

// All numbers of a path or of a list of points
void readNumbers(QStringView text, QVarLengthArray<double, 64> &numbers) {
    const auto bytes = text.toLatin1();
    numbers.clear();
    for (auto at = bytes.cbegin(), end = bytes.cend(); at < end;) {
        double value = 0;
        if (const auto [next, error] = std::from_chars(at, end, value); error == std::errc()) {
            numbers.append(value);
            at = next;
        } else {
            ++at;
        }
    }
}

QRectF hullOf(const QXmlStreamAttributes &attributes) {
    static thread_local QVarLengthArray<double, 64> numbers;
    const auto number = [&](const char *name) {
        return attributes.value(QLatin1String(name)).toDouble();
    };
    QRectF box(number("x"), number("y"), number("width"), number("height"));
    for (const auto name : {"d", "points"})
        if (const auto shape = attributes.value(QLatin1String(name)); !shape.isEmpty()) {
            readNumbers(shape, numbers);
            if (numbers.size() < 2)
                continue;
            double left = numbers[0], right = left, top = numbers[1], bottom = top;
            for (int i = 0; i + 1 < numbers.size(); i += 2) {
                left = qMin(left, numbers[i]);
                right = qMax(right, numbers[i]);
                top = qMin(top, numbers[i + 1]);
                bottom = qMax(bottom, numbers[i + 1]);
            }
            box = QRectF(QPointF(left, top), QPointF(right, bottom));
        }
    if (const auto transform = attributes.value("transform"); transform.startsWith(u"matrix")) {
        readNumbers(transform, numbers);
        if (numbers.size() == 6)
            box = QTransform(numbers[0], numbers[1], numbers[2], numbers[3], numbers[4], numbers[5])
                      .mapRect(box);
    } else if (transform.startsWith(u"translate")) {
        readNumbers(transform, numbers);
        if (!numbers.isEmpty())
            box.translate(numbers[0], numbers.size() > 1 ? numbers[1] : 0);
    }
    return box;
}

struct Drawing {
    QByteArray head; // the first element of the file
    QByteArray defs;
    QRectF box;
    QList<Element> elements;
    QList<double> lines; // the heights of the lines of the staves
};

Drawing readDrawing(const QByteArray &svg) {
    static const QSet<QStringView> drawn{u"path", u"polyline", u"text", u"image", u"use"};
    Drawing result;
    QXmlStreamReader xml(svg);
    bool hole = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement() && xml.name() == u"defs") {
            hole = false;
            result.defs += "</defs>";
        } else if (xml.isEndElement() && hole) {
            result.defs += "</" + xml.name().toUtf8() + ">";
        }
        if (!xml.isStartElement())
            continue;
        const auto attributes = xml.attributes();
        QByteArray text = "<" + xml.name().toUtf8();
        for (const auto &each : attributes) {
            const auto name = each.qualifiedName();
            if (name.endsWith(u"href") && !each.value().startsWith(u'#') &&
                !each.value().startsWith(u"data:image/"))
                throw badScore("external image");
            text += " " + name.toUtf8() + "=\"" + each.value().toString().toHtmlEscaped().toUtf8() + "\"";
        }
        if (xml.name() == u"svg") {
            result.head = text + " xmlns=\"http://www.w3.org/2000/svg\""
                                 " xmlns:xlink=\"http://www.w3.org/1999/xlink\">";
            const auto box = attributes.value("viewBox").toString().split(' ');
            if (box.size() == 4)
                result.box = {box[0].toDouble(), box[1].toDouble(), box[2].toDouble(), box[3].toDouble()};
            continue;
        }
        hole |= xml.name() == u"defs";
        if (hole) {
            result.defs += text + ">";
            continue;
        }
        if (!drawn.contains(xml.name()))
            continue;
        const auto cls = attributes.value("class").toString();
        const auto hull = hullOf(attributes);
        if (cls == "StaffLines")
            result.lines.append(hull.center().y());
        if (xml.name() == u"text") // closed here, because its letters follow
            text += ">" + xml.readElementText().toHtmlEscaped().toUtf8() + "</text";
        result.elements.append({text, kindOf(cls), cls == "Text", hull});
    }
    if (xml.hasError() || result.head.isEmpty() || !result.box.isValid())
        throw badScore("SVG");
    return result;
}

// A frame ends its system, which then is drawn as wide as the paper. Only a break between
// sections stays of it, in a frame that stands beside the music.
QByteArray withoutFrames(QByteArray notation) {
    for (const QByteArray name : {"VBox", "TBox", "FBox"}) {
        const QByteArray open = "<" + name, close = "</" + name + ">";
        QByteArray result;
        qsizetype done = 0;
        for (qsizetype at = 0; (at = notation.indexOf(open, at)) >= 0; at = done) {
            auto end = notation.indexOf(close, at);
            for (auto inner = at; end >= 0; end = notation.indexOf(close, end + 1))
                if (inner = notation.indexOf(open, inner + 1); inner < 0 || inner > end)
                    break;
            if (end < 0)
                break;
            result += QByteArrayView(notation).sliced(done, at - done);
            done = end + close.size();
            const auto frame = QByteArrayView(notation).sliced(at, done - at);
            if (const auto section = frame.indexOf("<subtype>section<"); section >= 0) {
                const auto from = frame.first(section).lastIndexOf("<LayoutBreak>");
                const auto to = frame.indexOf("</LayoutBreak>", section);
                if (from >= 0 && to >= 0)
                    result += "<HBox><width>0</width>" + frame.sliced(from, to - from).toByteArray() +
                              "</LayoutBreak></HBox>";
            }
        }
        notation = result + notation.sliced(done);
    }
    return notation;
}

// Whether a system of the line has been drawn wider than its music needs, which would also
// make it run faster.
bool isStretched(const Engraving &line, const QList<Music::Bar> &bars, const Assets &pages) {
    const auto widthOf = [](const Engraving &e, int measure) {
        const auto &m = e.measures[measure];
        return (m.right - m.left) / e.systems[m.system].space;
    };
    QList<double> here(line.systems.size()), there(line.systems.size());
    for (const auto &bar : bars) {
        const auto same = std::ranges::lower_bound(pages.music.bars, bar.ms - 1, {}, &Music::Bar::ms);
        if (same == pages.music.bars.end() || same->ms > bar.ms + 1)
            continue;
        const int system = line.measures[bar.index].system;
        here[system] += widthOf(line, bar.index);
        there[system] += widthOf(pages, same->index);
    }
    for (int i = 0; i < here.size(); ++i)
        if (here[i] > stretched * there[i] && there[i] > 0)
            return true;
    return false;
}
} // namespace

QByteArray withoutBreaks(const QByteArray &original) {
    const auto notation = withoutFrames(original);
    QByteArray result;
    result.reserve(notation.size());
    qsizetype done = 0;
    const auto cut = [&](qsizetype from, const QByteArray &end) {
        const auto to = notation.indexOf(end, from);
        if (to < 0)
            return false;
        result += QByteArrayView(notation).sliced(done, from - done);
        done = to + end.size();
        return true;
    };
    for (qsizetype at = 0; (at = notation.indexOf("<LayoutBreak>", at)) >= 0; ++at) {
        const auto end = notation.indexOf("</LayoutBreak>", at);
        const auto inside = end < 0 ? QByteArray() : notation.sliced(at, end - at);
        if (inside.contains("<subtype>line<") || inside.contains("<subtype>page<"))
            cut(at, "</LayoutBreak>");
    }
    for (qsizetype at = done; (at = notation.indexOf("<SystemLocks>", at)) >= 0; ++at)
        cut(at, "</SystemLocks>");
    return result + notation.sliced(done);
}

std::shared_ptr<const Unbroken> readLine(const Assets &a, const QStringList &pages,
                                         const QString &positions, const QString &steps) {
    Engraving whole; // with every system in one part
    auto found = readPositions(whole, positions, int(pages.size()), {});
    auto line = std::make_shared<Unbroken>();
    // The music is the same. Only rests over several measures may begin or end elsewhere.
    for (const auto &bar : found.bars) {
        const auto same = std::ranges::lower_bound(a.beats, bar.ms - 1);
        if (same == a.beats.end() || *same > bar.ms + 1)
            throw badScore("line");
    }
    QList<Drawing> drawings(pages.size());
    QList<QString> errors(pages.size() + 1);
    QList<QByteArray> contents;
    for (const auto &page : pages)
        contents.append(readSmall(page));
    fitPositions(whole, found.staves, contents.at(whole.systems.first().page));
    drawings.detach();
    const auto failed = errors.data();
    const auto drawn = drawings.data();
    each(int(pages.size()), 8, [&](int p) {
        try {
            drawn[p] = readDrawing(contents.at(p));
        } catch (const QString &error) {
            failed[p] = error;
        } catch (const std::exception &) { // no memory left
            failed[p] = badScore("memory");
        }
    });
    for (const auto &error : std::as_const(errors))
        if (!error.isEmpty())
            throw error;
    contents.clear();

    // Divides the systems between measures.
    QList<int> owners(whole.measures.size()); // the part that has each measure
    for (int i = 0; i < whole.systems.size(); ++i) {
        const auto &staves = found.staves[i];
        auto &system = whole.systems[i];
        system.staves = staves;
        for (double y : std::as_const(drawings[system.page].lines))
            if (const double far = y - staves.top();
                far > 2 && far < staves.height() && (!system.space || far < system.space))
                system.space = far;
        if (!system.space)
            system.space = staves.height() / 4;
        bool fresh = true;
        for (int k = 0; k < whole.measures.size(); ++k) {
            const auto &measure = whole.measures[k];
            if (measure.system != i)
                continue;
            auto last = line->systems.isEmpty() ? nullptr : &line->systems.last();
            if (fresh || measure.right - last->bounds.left() > widest * system.space) {
                System part = system;
                part.follows = !fresh;
                part.page = int(line->systems.size());
                part.bounds = QRectF(measure.left, staves.top(), 0, staves.height());
                line->systems.append(part);
                last = &line->systems.last();
                fresh = false;
            }
            last->bounds.setRight(measure.right);
            owners[k] = int(line->systems.size()) - 1;
            line->measures.append({owners[k], measure.left, measure.right});
        }
    }
    line->unit = whole.unit;
    line->firstStaff = whole.firstStaff;
    line->bars = found.bars;
    for (const auto &bar : std::as_const(line->bars))
        if (bar.index >= line->measures.size())
            throw badScore("line");
    if (isStretched(*line, line->bars, a))
        throw badScore("line");

    // Every part gets the elements that can be seen in it, each with a name.
    line->pages.resize(line->systems.size());
    line->pages.detach();
    line->systems.detach();
    const auto parts = line->systems.data();
    const auto sheets = line->pages.data();
    QMutex mutex;
    each(int(line->systems.size()), 8, [&](int i) {
        auto &system = parts[i];
        int first = i;
        while (parts[first].follows)
            --first;
        int source = 0; // the system in whole
        for (int k = 0; k < first; ++k)
            source += !parts[k + 1].follows;
        const auto &all = drawings.at(whole.systems.at(source).page);
        double upper = all.box.bottom(), lower = all.box.top();
        for (const auto &other : std::as_const(whole.systems))
            if (other.page == whole.systems.at(source).page) {
                upper = qMin(upper, other.staves.top());
                lower = qMax(lower, other.staves.bottom());
            }
        const double space = system.space;
        const auto distance = [](const QRectF &staves, const QRectF &box) {
            return std::max({0., staves.top() - box.bottom(), box.top() - staves.bottom()});
        };
        const double left = system.follows ? system.bounds.left() - beyond * space : all.box.left();
        const double right = i + 1 < line->systems.size() && parts[i + 1].follows
                                 ? system.bounds.right() + beyond * space
                                 : all.box.right();
        auto &page = sheets[i];
        page.box = all.box;
        QByteArray body;
        for (const auto &element : all.elements) {
            const auto &box = element.hull;
            if (box.right() < left || box.left() > right || box.height() > all.box.height() / 2 ||
                (element.words && (box.bottom() <= upper || box.top() >= lower)))
                continue;
            const double far = distance(system.staves, box);
            if (far > apart * space)
                continue;
            bool nearest = true; // and not that of another system
            for (const auto &other : std::as_const(whole.systems))
                nearest &= other.page != whole.systems.at(source).page ||
                           other.staves.top() == system.staves.top() ||
                           distance(other.staves, box) >= far;
            if (!nearest)
                continue;
            const auto id = "svc" + QByteArray::number(page.drawn.size());
            const auto tag = element.text.indexOf(' ');
            const auto text = element.text.first(tag) + " id=\"" + id + "\"" + element.text.sliced(tag) +
                              (element.text.endsWith("</text") ? ">" : "/>");
            body += text;
            page.drawn.append({QString::fromLatin1(id), element.kind, {}, i});
        }
        page.svg = all.head + all.defs + body + "</svg>";
        QSvgRenderer svg(page.svg);
        if (!svg.isValid()) {
            const QMutexLocker lock(&mutex);
            failed[pages.size()] = badScore("line");
            return;
        }
        auto reach = QRectF(system.bounds.left(), system.staves.top(), system.bounds.width(),
                            system.staves.height());
        for (auto &item : page.drawn) {
            item.box = svg.transformForElement(item.id).mapRect(svg.boundsOnElement(item.id));
            const double from = system.follows ? system.bounds.left() : item.box.left();
            if (item.box.right() > from && item.box.left() < system.bounds.right()) {
                reach.setTop(qMin(reach.top(), item.box.top()));
                reach.setBottom(qMax(reach.bottom(), item.box.bottom()));
                if (!system.follows)
                    reach.setLeft(qMin(reach.left(), item.box.left()));
            }
        }
        system.bounds = reach.adjusted(-space / 2, -space / 2, space / 2, space / 2);
    });
    if (!errors.last().isEmpty())
        throw errors.last();

    readSteps(whole, steps);
    for (const auto &step : std::as_const(whole.steps)) {
        // The parts of a system follow each other from left to right.
        int at = -1, source = -1;
        for (int i = 0; i < line->systems.size(); ++i) {
            source += !line->systems[i].follows;
            if (source == step.system &&
                (at < 0 || step.x >= line->systems[i].bounds.left() + line->systems[i].space / 2))
                at = i;
        }
        if (at >= 0)
            line->steps.append({step.ms, at, step.x});
    }
    return line;
}
