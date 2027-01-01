// Shows a template with an invented score instead of a real one, so that it can be
// chosen by its looks before any score is open. The program draws it as usual.
#include "upright.h"
#include "visual.h"
#include <QSvgRenderer>

namespace {
constexpr int columns = 24;               // notes in a system
constexpr double space = 10;              // between the lines of a staff
constexpr QRectF system{0, 0, 1000, 200}; // two staves with room around them

constexpr double left = 20, right = 980;
constexpr int systemLasts = 4000; // ms

double noteAt(int n) { return left + 24 + n * 39.6; }

// The staves, with a tune above and a bass below. It only has to look like music.
void drawSystem(Page &page, double top, int variant) {
    const auto add = [&](Drawn::Kind kind, const QString &shape) {
        const auto id = "e" + QString::number(page.drawn.size());
        page.svg += QString("<%2 id='%1'/>").arg(id, shape).toUtf8();
        page.drawn.append({id, kind, {}, variant});
    };
    const auto line = [&](Drawn::Kind kind, double x1, double y1, double x2, double y2, double width) {
        add(kind, QString("path d='M%1 %2L%3 %4' stroke='#000' stroke-width='%5'")
                      .arg(x1)
                      .arg(top + y1)
                      .arg(x2)
                      .arg(top + y2)
                      .arg(width));
    };
    for (double staff : {40., 120.})
        for (int i = 0; i < 5; ++i)
            line(Drawn::Fixed, left, staff + i * space, right, staff + i * space, 1.1);
    for (int bar = 0; bar <= 4; ++bar)
        line(Drawn::Fixed, left + bar * 240, 40, left + bar * 240, 160, (bar % 4) ? 1.4 : 2.6);
    static constexpr std::array tune{6, 5, 4, 2, 3, 4, 5, 7, 6, 4, 3, 1};
    for (int hand = 0; hand < 2; ++hand) {
        const int group = hand ? 2 : 3; // notes under one beam
        for (int i = 0; i < columns; i += group) {
            const auto place = [&](int n) {
                const int step = tune[size_t(n * (hand ? 5 : 1) + variant * 5) % tune.size()];
                return QPointF(noteAt(n), (hand ? 120 : 40) + step * space / 2 + 2);
            };
            const double beam = hand ? 184 : 18;
            for (int n = i; n < i + group; ++n) {
                const auto at = place(n);
                add(Drawn::Head, QString("ellipse cx='%1' cy='%2' rx='6.4' ry='4.6' "
                                         "transform='rotate(-20 %1 %2)'")
                                     .arg(at.x())
                                     .arg(top + at.y()));
                const double stem = at.x() + (hand ? -5.6 : 5.6);
                line(Drawn::Stem, stem, at.y(), stem, beam, 1.6);
            }
            const double shift = hand ? -5.6 : 5.6;
            line(Drawn::Long, place(i).x() + shift, beam, place(i + group - 1).x() + shift, beam, 5);
        }
    }
}

const Data &example() {
    static const Data piece = [] {
        auto a = std::make_shared<Assets>();
        a->temp->remove(); // there are no files
        Page page;
        page.box = QRectF(0, 0, system.width(), 2 * system.height());
        page.svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 400'>";
        for (int i = 0; i < 2; ++i) {
            const double top = i * system.height();
            drawSystem(page, top, i);
            a->systems.append({0, system.translated(0, top), space});
            a->systems.last().staves = QRectF(left, top + 40, right - left, 120);
            a->runs.append({i, i * systemLasts});
            a->measures.append({i, left, right});
            a->music.bars.append({i * systemLasts, i, i + 1});
            for (int n = 0; n < columns; ++n)
                a->steps.append({i * systemLasts + n * systemLasts / columns, i, noteAt(n) - 6.4});
        }
        page.svg += "</svg>";
        QSvgRenderer svg(page.svg);
        for (auto &item : page.drawn)
            item.box = svg.boundsOnElement(item.id);
        a->pages.append(page);
        a->duration = 2 * systemLasts;
        for (int from : {900, 2700})
            for (int hand = 0; const auto &chord : {QList{67, 72, 76}, QList{43, 50}}) {
                for (int key : chord)
                    a->notes.append({from, from + 1500, key, 90, hand});
                ++hand;
            }
        return a;
    }();
    return piece;
}
} // namespace

QImage Templates::sample(Kind kind, const Look &look, QSize size) {
    auto edit = look.edit;
    QImage image;
    if (kind == Video) {
        edit.fade = 0; // nothing is on its way at this moment
        edit.intro = 0;
        edit.ending = {};
        // Whoever draws many of them reads the score only once.
        thread_local Renderer renderer(*example());
        image = edit.printed()
                    ? renderer.frame(arrange(*example(), edit), edit.flow.waits() ? 3000 : 1200, 640)
                    : showVisual(edit.visual, edit.piano, edit.backdrop, {640, 360}, 1700);
    } else if (kind == Uprights) {
        edit.fade = 0;
        edit.intro = 0;
        edit.ending = {};
        edit.shorts.title = say("曲名 Title", "Song title");
        edit.shorts.subtitle = say("作曲者 Composer", "Composer");
        thread_local Upright upright(*example());
        image = upright.frame(arrange(*example(), edit), edit.shorts, edit.flow.waits() ? 3000 : 1200);
    } else {
        edit.cover.title = say("曲名 Title", "Song title");
        edit.cover.subtitle = say("作曲者 Composer", "Composer");
        thread_local Thumbnail thumbnail(*example());
        image = thumbnail.draw(edit.cover);
    }
    return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
