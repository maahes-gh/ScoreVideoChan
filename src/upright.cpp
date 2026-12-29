// The upright video: the usual one with texts, in front of itself enlarged and blurred.
#include "lettering.h"
#include "stage.h"
#include "upright.h"

namespace {
constexpr int W = Shorts::size.width(), H = Shorts::size.height();

QRectF placeOf(const Shorts &shorts) {
    const int width = W * shorts.video.zoom / 100, height = width * 9 / 16;
    return QRectF(qRound(W * (50 + shorts.video.x) / 100. - width / 2.),
                  qRound(H * (50 + shorts.video.y) / 100. - height / 2.), width, height);
}

// Automatic texts keep their distance from the video. Those that were moved do not
// depend on it.
std::array<Text, 2> placeTexts(const Shorts &shorts, const QRectF &video) {
    const Fonts fonts(shorts);
    constexpr int room = W - 2 * Upright::margin;
    std::array<Text, 2> texts{
        setText(shorts.title, fonts, 92, shorts.titlePose.zoom, shorts.titleAlign, room),
        setText(shorts.subtitle, fonts, 50, shorts.subtitlePose.zoom, shorts.subtitleAlign, room)};
    const double title = texts[0].spot.area.height(), subtitle = texts[1].spot.area.height();
    const double between = title > 0 && subtitle > 0 ? Thumbnail::between : 0;
    std::array<double, 2> tops{video.bottom() + Upright::gap,
                               video.bottom() + Upright::gap + title + between};
    if (shorts.place == Shorts::Around)
        tops = {video.top() - Upright::gap - title, video.bottom() + Upright::gap};
    else if (shorts.place == Shorts::Above)
        tops = {video.top() - Upright::gap - subtitle - between - title,
                video.top() - Upright::gap - subtitle};
    for (int i = 0; i < 2; ++i) {
        auto &spot = texts[size_t(i)].spot;
        const auto &pose = i ? shorts.subtitlePose : shorts.titlePose;
        auto &area = spot.area;
        double left = W * pose.x / 1000. - area.width() * spot.align / 2;
        if (pose.x == Wording::automatic) {
            spot.align = Wording::Centre;
            left = (W - area.width()) / 2;
        }
        const double top = pose.y == Wording::automatic ? tops[size_t(i)] : H * pose.y / 1000.;
        area.moveTo(qMax(0., qMin(left, W - area.width())), qMax(0., qMin(top, H - area.height())));
    }
    return texts;
}

bool sameWords(const Shorts &a, const Shorts &b) {
    return static_cast<const Wording &>(a) == b && a.place == b.place && a.video == b.video &&
           a.ink == b.ink;
}

// The same picture lies behind the video although its texts or its place changed.
bool sameGround(const Shorts &a, const Shorts &b) {
    return a.blur == b.blur && a.strength == b.strength && a.zoom == b.zoom && a.light == b.light;
}
} // namespace

Upright::Upright(const Assets &a) : renderer(a) { addFonts(); }

void Upright::prepareTexts(const Shorts &shorts, bool dark, const QColor &paper) {
    if (!texts.isNull() && sameWords(shorts, written) && paper == writtenPaper)
        return;
    const auto placed = placeTexts(shorts, placeOf(shorts));
    for (size_t i = 0; i < placed.size(); ++i)
        found[i] = placed[i].spot;
    texts = emptyLayer(Shorts::size);
    QPainter painter(&texts);
    paintText(painter, textLayer(placed, dark ? Qt::white : QColor(24, 24, 28), Shorts::size), paper, .8);
    written = shorts;
    writtenPaper = paper;
}

void Upright::prepareGround(const QImage &video, const Shorts &shorts, const QColor &paper) {
    if (!ground.isNull() && video.cacheKey() == source && sameGround(shorts, used) && paper == usedPaper)
        return;
    // The part of the video that fills the picture from its middle
    const double scale = double(H) / video.height() * shorts.zoom / 100;
    const QSize part(qMax(1, qRound(W / scale)), qMax(1, qRound(H / scale)));
    const auto middle = video.copy(QRect(QPoint((video.width() - part.width()) / 2, //
                                                (video.height() - part.height()) / 2),
                                         part));
    const double light = shorts.light / 100., clear = shorts.strength / 100. * (1 - std::abs(light));
    // Paper shows through, and then everything gets nearer to black or white.
    const auto mixed = [&](int part) {
        const double value =
            part * (1 - shorts.strength / 100.) * (1 - std::abs(light)) + (light > 0 ? 255 * light : 0);
        return clear < 1 ? qBound(0, qRound(value / (1 - clear)), 255) : 0;
    };
    ground = softened(middle, Shorts::size, shorts.blur / 100. * .03 * H,
                      QColor(mixed(paper.red()), mixed(paper.green()), mixed(paper.blue())), 1 - clear);
    source = video.cacheKey();
    used = shorts;
    usedPaper = paper;
}

QImage Upright::frame(const Plan &plan, const Shorts &shorts, int ms) {
    const auto place = placeOf(shorts);
    const auto video = renderer.frame(plan, ms, int(place.width()));
    const auto behind = plan.edit.plain() ? nullptr : renderer.behind();
    bool dark = behind && behind->tone.dark;
    QColor paper = behind ? behind->tone.paper : QColor(Qt::white);
    if (shorts.ink != Backdrop::Automatic && dark != (shorts.ink == Backdrop::White)) {
        dark = !dark;
        paper = dark ? QColor(20, 20, 24) : QColor(Qt::white);
    }
    // Without a piano, most pictures are the same as the one before.
    if (!last.isNull() && video.cacheKey() == shown && shorts == shownWith)
        return last;
    prepareGround(video, shorts, paper);
    prepareTexts(shorts, dark, paper);
    found[Thumbnail::Figure] = {place, shorts.video.zoom};
    QImage image = ground;
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    const double round = place.height() * .15 * shorts.corner / 100;
    // Many faint edges add up to a soft shadow.
    constexpr int steps = 24, wide = 60;
    for (int i = 0; shorts.shadow && i < steps; ++i) {
        const double far = wide * (i + 1.) / steps;
        painter.setBrush(QColor::fromRgbF(
            0, 0, 0, float(shorts.shadow / 100. * .5 / steps * 2 * (1 - (i + .5) / steps))));
        painter.drawRoundedRect(place.adjusted(-far, -far + 8, far, far + 8), round + far, round + far);
    }
    if (shorts.corner) {
        QBrush brush(video);
        brush.setTransform(QTransform::fromTranslate(place.x(), place.y()));
        painter.setBrush(brush);
        painter.drawRoundedRect(place, round, round);
    } else {
        painter.drawImage(place.topLeft(), video);
    }
    painter.drawImage(0, 0, texts);
    painter.end();
    shown = video.cacheKey();
    shownWith = shorts;
    return last = image;
}
