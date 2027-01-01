#include "info.h"
#include "opening.h"
#include "pace.h"
#include <cmath>

const QList<InfoLook> &infos() {
    static const QList<InfoLook> all{
        {"使わない", "None", "曲の情報を表示しません。", "Shows nothing about the piece.", 0},
        {"シンプル", "Plain", "文字の下に細い線を1本引き、線の伸びで進み具合を示します。",
         "Words above one thin line, which grows with the piece.", 104},
        {"カード", "Card", "音楽プレイヤーのような小さなカードにまとめます。",
         "A small card like that of a music player.", 148},
        {"リング", "Ring", "進み具合を輪で示し、その中にリハーサルマークを入れます。",
         "A ring that closes with the piece, around the rehearsal mark.", 124},
        {"端の線", "Edge line", "画面の端に沿って細い線が伸びます。楽譜を最も広く使えます。",
         "A thin line runs along the edge and leaves the most room for the score.", 72},
        {"区間", "Sections", "リハーサルマークごとに分けたバーです。今どの部分かが分かります。",
         "A bar in as many parts as there are rehearsal marks, which shows where the music is.", 116},
        {"ラベル", "Label", "リハーサルマークを色の付いた札で目立たせます。",
         "The rehearsal mark stands out on a coloured label.", 100}};
    return all;
}
int rowsOf(const Info &info) {
    return info.on() ? infos()[qBound(0, info.look, int(infos().size()) - 1)].rows * info.size / 100 : 0;
}

Told tell(const Assets &a, const Plan &plan, int ms) {
    Told told;
    const auto words = wordsOf(a, plan.edit.opening);
    told.title = words.title.simplified();
    told.credit = words.credit;
    const int from = qMax(plan.intro, plan.from), to = qMax(from + 1, qMin(plan.musicEnd(), plan.to));
    told.lasts = to - from;
    told.passed = qBound(0, ms - from, told.lasts);
    told.progress = double(told.passed) / told.lasts;
    const int now = ms - plan.intro;
    const auto &marks = a.music.marks;
    for (int i = 0; i < marks.size(); ++i) {
        // One from before the shown part is still the name of its beginning.
        const int at = marks[i].ms + plan.intro;
        if (at >= to)
            break;
        if (i + 1 < marks.size() && marks[i + 1].ms + plan.intro <= from)
            continue;
        const auto name = plan.edit.caption.names.value(i).simplified();
        told.marks.append(name.isEmpty() ? marks[i].text.simplified() : name);
        told.places.append(qBound(0., double(at - from) / told.lasts, 1.));
        if (marks[i].ms <= now) {
            told.mark = int(told.marks.size()) - 1;
            told.since = at <= from ? 1e9 : (now - marks[i].ms) / 1000.;
        }
    }
    if (const auto &bars = a.music.bars; !bars.isEmpty()) {
        int at = a.music.barAt(now);
        while (at > 0 && !bars[at].number) // is not counted
            --at;
        told.measure = bars[at].number;
        told.measures = a.music.highest();
    }
    return told;
}

namespace {
QString clock(int ms) { return QString("%1:%2").arg(ms / 60000).arg(ms / 1000 % 60, 2, 10, QChar('0')); }

// One picture of it. Lengths are in pixels at the usual size.
class Teller {
  public:
    Teller(QPainter &painter, const Info &i, const Told &t, const Tone &tone, const QColor &accent,
           double share)
        : p(painter), info(i), told(t), dark(tone.dark), ink(tone.ink), alpha(share) {
        const auto tint = glowOf(i.colour, accent);
        light = dark ? colourOf(Tint{.84, qMin(tint.chroma * 1.1, .1), tint.hue})
                     : colourOf(Tint{.62, qBound(0., tint.chroma * 1.4, .125), tint.hue});
        if (tint.chroma < .012) // white
            light = dark ? QColor(Qt::white) : colourOf(Tint{.5, .01, tint.hue});
    }
    void draw(double width, double height);

  private:
    QColor inked(double strength) const {
        auto colour = ink;
        colour.setAlphaF(float(strength * alpha));
        return colour;
    }
    QColor lit(double strength = 1) const {
        auto colour = light;
        colour.setAlphaF(float(strength * alpha));
        return colour;
    }
    QFont font(double size, bool strong = false) const {
        QFont f(strong ? "LINE Seed JP" : "IBM Plex Sans JP");
        if (strong)
            f.setWeight(QFont::Bold);
        f.setPixelSize(qRound(size));
        return f;
    }
    static double lengthOf(const QString &text, const QFont &f) {
        return QFontMetricsF(f).horizontalAdvance(text);
    }
    // A line of text beside x. Returns its length.
    double write(QString text, double x, double middle, const QFont &f, const QColor &colour, double most,
                 bool before = false) {
        text = QFontMetricsF(f).elidedText(text, Qt::ElideRight, most);
        const double length = lengthOf(text, f);
        p.setFont(f);
        p.setPen(colour);
        p.drawText(QRectF(before ? x - length - 2 : x, middle - 60, length + 4, 120),
                   Qt::AlignVCenter | Qt::AlignLeft, text);
        return length;
    }
    // The name of the part. A new one comes from below while the old one leaves upwards.
    double widthOfMark(const QFont &f, double least) const {
        const auto length = [&](int i) {
            return i < 0 ? least : qMax(least, qMin(300., lengthOf(told.marks[i], f)));
        };
        return std::lerp(length(told.mark - 1), length(told.mark), Pace::calm(told.since / .5));
    }
    void mark(const QRectF &box, const QFont &f, const QColor &colour) {
        if (told.mark < 0)
            return;
        p.save();
        p.setClipRect(box, Qt::IntersectClip);
        p.setFont(f);
        const auto word = [&](int i, double way, double clear) {
            auto own = colour;
            own.setAlphaF(float(colour.alphaF() * clear));
            p.setPen(own);
            p.drawText(box.translated(0, way * box.height() * .8), Qt::AlignCenter,
                       QFontMetricsF(f).elidedText(told.marks[i], Qt::ElideRight, box.width() + 2));
        };
        const double in = Pace::arrive(told.since / .55);
        if (in < 1 && told.mark > 0)
            word(told.mark - 1, -Pace::arrive(told.since / .4), 1 - Pace::arrive(told.since / .3));
        word(told.mark, 1 - in, in);
        p.restore();
    }
    void track(const QRectF &box, double progress) {
        p.setPen(Qt::NoPen);
        const double round = box.height() / 2;
        p.setBrush(inked(.16));
        p.drawRoundedRect(box, round, round);
        if (progress <= 0)
            return;
        p.setBrush(lit());
        p.drawRoundedRect(
            QRectF(box.topLeft(), QSizeF(qMax(box.height(), box.width() * progress), box.height())),
            round, round);
    }
    QString numbers() const { // of the time and the measure
        QStringList parts;
        if (info.measure && told.measure)
            parts.append(say("%1小節", "m. %1").arg(told.measure));
        if (info.time)
            parts.append(clock(told.passed) + " / " + clock(told.lasts));
        return parts.join("   ");
    }
    bool marked() const { return info.mark && told.mark >= 0; }
    void plain(), card(), ring(), edge(double width, double height), sections(), label();

    QPainter &p;
    const Info &info;
    const Told &told;
    const bool dark;
    const QColor ink;
    const double alpha;
    QColor light;
    bool right = false;
    double room = 0; // how long a text may be
};

void Teller::plain() {
    const auto f = font(25), small = font(21);
    const auto tail = numbers();
    double length = info.title ? qMin(560., lengthOf(told.title, f)) : 0;
    const double chip = marked() ? widthOfMark(small, 18) + 20 : 0;
    const double rest = tail.isEmpty() ? 0 : lengthOf(tail, small);
    length += chip + (chip && length ? 14 : 0) + (rest ? rest + (chip || length ? 26 : 0) : 0);
    length = qMax(length, info.progress ? 260. : 0.);
    double x = right ? -length : 0;
    if (chip) {
        const QRectF box(x, 5, chip, 32);
        p.setPen(QPen(lit(.9), 1.8));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(box, 6, 6);
        mark(box.adjusted(8, 2, -8, -2), small, inked(.95));
        x += chip + 14;
    }
    if (info.title)
        x += write(told.title, x, 21, f, inked(.88), 560) + 26;
    if (rest)
        write(tail, right ? -rest : x, 21, small, inked(.6), 600);
    if (info.progress)
        track(QRectF(right ? -length : 0, 52, length, 3.5), told.progress);
}

void Teller::card() {
    const double width = 430, height = 112;
    const QRectF box(right ? -width : 0, 0, width, height);
    p.setPen(QPen(inked(.1), 1.2));
    // Notes may pass behind it, and the words have to stay clear.
    QColor fill = dark ? QColor(42, 44, 52) : QColor(Qt::white);
    fill.setAlphaF(float((dark ? .6 : .74) * alpha));
    p.setBrush(fill);
    p.drawRoundedRect(box, 16, 16);
    double x = box.left() + 20;
    const double end = box.right() - 20;
    if (marked()) {
        const auto f = font(25, true);
        const double side = qMax(54., widthOfMark(f, 20) + 24);
        const QRectF tile(x, 17, side, 54);
        p.setPen(Qt::NoPen);
        p.setBrush(lit(dark ? .26 : .22));
        p.drawRoundedRect(tile, 11, 11);
        mark(tile.adjusted(6, 4, -6, -4), f, inked(.95));
        x += side + 16;
    }
    if (info.title) {
        const bool two = !told.credit.isEmpty();
        write(told.title, x, two ? 33 : 44, font(24, true), inked(.95), end - x);
        if (two)
            write(told.credit, x, 61, font(17), inked(.62), end - x);
    }
    const auto tail = numbers();
    const auto small = font(16);
    const double rest = tail.isEmpty() ? 0 : lengthOf(tail, small) + 16;
    if (rest)
        write(tail, end - rest + 16, 92, small, inked(.62), 300);
    if (info.progress)
        track(QRectF(box.left() + 20, 90, width - 40 - rest, 5), told.progress);
}

void Teller::ring() {
    constexpr double side = 78;
    const QRectF box(right ? -side : 0, 0, side, side);
    const auto circle = box.adjusted(4, 4, -4, -4);
    if (info.progress || marked()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(inked(.16), 5));
        p.drawEllipse(circle);
        if (info.progress) {
            p.setPen(QPen(lit(), 5, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(circle, 90 * 16, -qRound(told.progress * 360 * 16));
        }
        if (marked()) {
            const auto &name = told.marks[told.mark];
            const auto f = font(qBound(13., 62. / qMax(1., name.size() * .9), 29.), true);
            mark(circle.adjusted(6, 12, -6, -12), f, inked(.95));
        }
    }
    const double x = right ? -side - 18 : info.progress || marked() ? side + 18 : 0;
    const auto tail = numbers();
    const bool two = !tail.isEmpty();
    if (info.title)
        write(told.title, x, two ? 26 : 39, font(26), inked(.9), 620, right);
    if (two)
        write(tail, x, info.title ? 58 : 39, font(19), inked(.6), 620, right);
}

// The corner is at the place of the text here, and the line goes through the whole picture.
void Teller::edge(double width, double height) {
    const bool below = info.below();
    if (info.progress) {
        const double y = below ? height - 5 : 0;
        p.fillRect(QRectF(0, y, width, 5), inked(.1));
        p.fillRect(QRectF(0, y, width * told.progress, 5), lit());
        for (double place : told.places)
            if (info.mark && place > 0)
                p.fillRect(QRectF(width * place - 1, y, 2, 5), inked(.45));
    }
    const double y = below ? height - 32 : 32;
    QStringList parts;
    if (info.title)
        parts.append(told.title);
    if (const auto tail = numbers(); !tail.isEmpty())
        parts.append(tail);
    const auto f = font(22);
    const double chip = marked() ? widthOfMark(f, 16) + 12 : 0;
    const auto text = parts.join("   ");
    const double length = qMin(900., lengthOf(text, f));
    double x = right ? width - 36 - length - chip : 36;
    if (chip) {
        mark(QRectF(x, y - 17, chip - 12, 34), f, lit());
        x += chip;
    }
    write(text, x, y, f, inked(.8), 900);
}

void Teller::sections() {
    constexpr double width = 560, gap = 5;
    const double left = right ? -width : 0;
    const auto f = font(25);
    const auto tail = numbers();
    const auto small = font(19);
    const double rest = tail.isEmpty() ? 0 : lengthOf(tail, small);
    if (rest)
        write(tail, left + width - rest, 20, small, inked(.6), width);
    if (info.title)
        write(told.title, left, 20, f, inked(.9), width - rest - 24);
    // Without marks there is only one part.
    QList<double> places = told.places;
    if (places.isEmpty() || places.first() > 0)
        places.prepend(0);
    const int ahead = int(places.size() - told.places.size());
    for (int i = 0; i < places.size(); ++i) {
        const double from = places[i], to = i + 1 < places.size() ? places[i + 1] : 1;
        const QRectF box(left + from * width, 48, qMax(2., (to - from) * width - (to < 1 ? gap : 0)), 7);
        const bool now = told.progress >= from && (told.progress < to || to >= 1);
        // The one that is played is a little higher.
        const double high = now && places.size() > 1 ? 2.5 * Pace::arrive(told.since / .4) : 0;
        if (info.progress)
            track(box.adjusted(0, -high, 0, high),
                  qBound(0., (told.progress - from) / qMax(1e-6, to - from), 1.));
        if (info.mark && i >= ahead) {
            const auto name = told.marks[i - ahead];
            const auto tiny = font(17);
            // There is not always room for every name.
            if (now || lengthOf(name, tiny) < box.width())
                write(name, now ? qMin(box.left(), left + width - lengthOf(name, tiny)) : box.left(), 72,
                      tiny, now ? inked(.95) : inked(.42), width);
        }
    }
}

void Teller::label() {
    const auto f = font(27, true);
    const double chip = marked() ? widthOfMark(f, 22) + 34 : 0;
    const auto tail = numbers();
    const auto small = font(19);
    const double text = info.title ? qMin(560., lengthOf(told.title, font(25))) : 0;
    const double rest = tail.isEmpty() ? 0 : lengthOf(tail, small);
    const bool two = info.title && rest;
    const double words = two ? qMax(text, rest) : text + rest;
    double x = right ? -(chip + (chip && words ? 18 : 0) + words) : 0;
    if (chip) {
        // It gives way for a moment when its word changes.
        const double push = 1 + .07 * Pace::swing(qMin(1., told.since / .6));
        const QRectF box(x, 2, chip, 54);
        p.save();
        p.translate(box.center());
        p.scale(push, 2 - push);
        p.translate(-box.center());
        p.setPen(Qt::NoPen);
        p.setBrush(lit());
        p.drawRoundedRect(box, 10, 10);
        mark(box.adjusted(10, 5, -10, -5), f, [&] {
            auto on = tintOf(light).light > .7 ? QColor(28, 30, 36) : QColor(Qt::white);
            on.setAlphaF(float(alpha));
            return on;
        }());
        p.restore();
        x += chip + 18;
    }
    if (info.title)
        write(told.title, x, two ? 18 : 29, font(25), inked(.92), 560);
    if (rest)
        write(tail, x, two ? 46 : 29, small, inked(.6), 560);
    if (info.progress) {
        const double length = qMax(240., chip + (chip && words ? 18 : 0) + words);
        track(QRectF(right ? -length : 0, 65, length, 4), told.progress);
    }
}

void Teller::draw(double width, double height) {
    right = info.right();
    const bool below = info.below();
    const double size = info.size / 100.;
    p.save();
    if (info.look == 4) {
        p.scale(size, size);
        edge(width / size, height / size);
        p.restore();
        return;
    }
    constexpr double side = 44, margin = 26; // from the edges of the picture
    const double rows = infos()[info.look].rows - margin * .75;
    p.translate(right ? width - side : side, below ? height - rows * size : margin * size);
    p.scale(size, size);
    switch (info.look) {
    case 1:
        plain();
        break;
    case 2:
        card();
        break;
    case 3:
        ring();
        break;
    case 5:
        sections();
        break;
    default:
        label();
    }
    p.restore();
}
} // namespace

void paint(QPainter &painter, const Info &info, const Told &told, const Tone &tone, const QColor &accent,
           int top, int bottom, double share) {
    if (!info.on() || share <= 0)
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(0, top);
    Teller(painter, info, told, tone, accent, share).draw(1920, bottom - top);
    painter.restore();
}

QImage showInfo(const Info &info, const Backdrop &drop, QSize size, int ms) {
    const auto ground = groundOf(drop, size);
    auto image = ground.image;
    Told told;
    told.title = say("朝の散歩道", "A walk at dawn");
    told.credit = say("作曲 しの", "Music Shino");
    told.marks = {"A", "B", "C"};
    told.places = {0, .3, .7};
    const double at = double(ms % infoLoop) / infoLoop;
    told.progress = at;
    told.mark = at < .3 ? 0 : at < .7 ? 1 : 2;
    told.since = (at - told.places[told.mark]) * infoLoop / 1000;
    told.lasts = 154000;
    told.passed = qRound(at * told.lasts);
    told.measures = 64;
    told.measure = 1 + int(at * 64);
    // Only the corner, so that it can be read
    QPainter painter(&image);
    painter.setRenderHint(QPainter::TextAntialiasing);
    const double zoom = size.width() / 760.;
    const bool right = info.right();
    painter.scale(zoom, zoom);
    if (right)
        painter.translate(760 - 1920, 0);
    paint(painter, info, told, ground.tone, ground.accent, 0, qRound(size.height() / zoom), 1);
    return image;
}
