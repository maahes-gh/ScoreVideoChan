// The upright video: the usual one with texts, in front of itself enlarged and blurred.
#include "upright.h"
#include "tempo.h"
#include "designs.h"
#include "lettering.h"
#include "pace.h"
#include "passage.h"

namespace {
constexpr int wide = Shorts::size.width(), high = Shorts::size.height();
constexpr double pixels = wide / W; // the designs count in those of a picture that is 1920 wide

// So many rows of the video can be seen, of 1080.
QRectF placeOf(const Shorts &shorts, int rows) {
    const int width = wide * shorts.video.zoom / 100, height = width * rows / 1920;
    return QRectF(qRound(wide * (50 + shorts.video.x) / 100. - width / 2.),
                  qRound(high * (shorts.middle() + shorts.video.y) / 100. - height / 2.), width, height);
}

// Above the moving notes there is only the strip with the score, if there is one.
int rowsOf(const Plan &plan, int act, const Shorts &shorts) {
    if (!shorts.tall())
        return 1080;
    const auto part = plan.part(act);
    return shorts.score && part.edit.printed() && plan.scenes.value(plan.span(act).first).count
               ? part.stage - part.top
               : 0;
}

// Automatic texts keep their distance from the video. Those that were moved do not
// depend on it.
std::array<Text, 2> placeTexts(const Shorts &shorts, const QRectF &video) {
    const Fonts fonts(shorts);
    constexpr int room = wide - 2 * Upright::margin;
    std::array<Text, 2> texts{
        setText(shorts.title, fonts, 92, shorts.titlePose.zoom, shorts.titleAlign, room),
        setText(shorts.subtitle, fonts, 50, shorts.subtitlePose.zoom, shorts.subtitleAlign, room)};
    const double title = texts[0].spot.area.height(), subtitle = texts[1].spot.area.height();
    const double between = title > 0 && subtitle > 0 ? Thumbnail::between : 0;
    std::array<double, 2> tops{video.bottom() + Upright::gap,
                               video.bottom() + Upright::gap + title + between};
    // Notes that move would make a text below the video hard to read.
    if (shorts.place == Shorts::Around && !shorts.tall())
        tops = {video.top() - Upright::gap - title, video.bottom() + Upright::gap};
    else if (shorts.place != Shorts::Below)
        tops = {video.top() - Upright::gap - subtitle - between - title,
                video.top() - Upright::gap - subtitle};
    for (int i = 0; i < 2; ++i) {
        auto &spot = texts[size_t(i)].spot;
        const auto &pose = i ? shorts.subtitlePose : shorts.titlePose;
        auto &area = spot.area;
        double left = wide * pose.x / 1000. - area.width() * spot.align / 2;
        if (pose.x == Wording::automatic)
            left = Upright::margin + (room - area.width()) * spot.align / 2;
        const double top = pose.y == Wording::automatic ? tops[size_t(i)] : high * pose.y / 1000.;
        area.moveTo(qMax(0., qMin(left, wide - area.width())), qMax(0., qMin(top, high - area.height())));
    }
    return texts;
}

// The moving notes come out from behind the score, or from below the texts at the top, so that
// both can be read.
double topOfFlow(const Shorts &shorts, const QRectF &video) {
    if (!video.isEmpty())
        return qBound(0., video.center().y(), high / 2.);
    double top = 0;
    for (const auto &text : placeTexts(shorts, video))
        if (const auto &area = text.spot.area; !area.isEmpty() && area.center().y() < high / 2.)
            top = qMax(top, area.bottom());
    return top;
}

bool sameWords(const Shorts &a, const Shorts &b) {
    return static_cast<const Wording &>(a) == b && a.place == b.place && a.ink == b.ink &&
           a.tall() == b.tall();
}

// The same picture lies behind the video although its texts or its place changed.
bool sameGround(const Shorts &a, const Shorts &b) {
    return a.behind == b.behind && a.blur == b.blur && a.strength == b.strength && a.zoom == b.zoom &&
           a.light == b.light;
}

// The same shapes around the video and behind the texts
bool sameShapes(const Shorts &a, const Shorts &b) {
    return sameWords(a, b) && a.frame == b.frame && a.decor == b.decor && a.colour == b.colour &&
           a.corner == b.corner && a.shadow == b.shadow;
}

double cornerOf(const Shorts &shorts, const QRectF &video) {
    return video.height() * .15 * shorts.corner / 100;
}

void paintShadow(QPainter &painter, const Shorts &shorts, const QRectF &place) {
    const double round = cornerOf(shorts, place);
    // Many faint edges add up to a soft shadow.
    constexpr int steps = 24, reach = 60;
    painter.setPen(Qt::NoPen);
    for (int i = 0; shorts.shadow && i < steps; ++i) {
        const double far = reach * (i + 1.) / steps;
        painter.setBrush(QColor::fromRgbF(
            0, 0, 0, float(shorts.shadow / 100. * .5 / steps * 2 * (1 - (i + .5) / steps))));
        painter.drawRoundedRect(place.adjusted(-far, -far + 8, far, far + 8), round + far, round + far);
    }
}
} // namespace

const QList<Motion> &rims() {
    static const QList<Motion> all{{"なし", "None"},        {"線", "Line"},
                                   {"白い縁", "White rim"}, {"ずらした影", "Solid shadow"},
                                   {"二重線", "Two lines"}, {"四隅の印", "Corner marks"},
                                   {"光", "Glow"}};
    return all;
}

const QList<Motion> &decors() {
    static const QList<Motion> all{
        {"なし", "None"},   {"一本線", "Rule"},       {"マーカー", "Highlighter"},
        {"帯", "Band"},     {"細い枠", "Thin frame"}, {"二重の枠", "Double frame"},
        {"円", "Disc"},     {"波紋", "Ripples"},      {"五線", "Staff"},
        {"図形", "Shapes"}, {"斜めの面", "Slope"},    {"色の面", "Field of colour"}};
    return all;
}

Upright::Upright(const Assets &a, int f)
    : data(a), fine(f), renderer(a), store(std::make_unique<TitleCard::Store>()) {
    addFonts();
}
Upright::~Upright() = default;

Colours Upright::Light::colours(int chosen) const { return {tone(), accent, chosen ? chosen : colour}; }

// The colours of the video in the last picture, or others for letters of the other kind.
Upright::Light Upright::lightOf(const Plan &plan, int act, const Shorts &shorts) const {
    static const auto white = groundOf(Backdrop{}, {16, 9});
    const auto &around = shorts.tall()       ? *on->setting->bare
                         : plan.edit.plain() ? white
                                             : *renderer.behind(act);
    bool dark = around.tone.dark;
    auto paper = around.tone.paper;
    if (shorts.ink != Backdrop::Automatic && dark != (shorts.ink == Backdrop::White)) {
        dark = !dark;
        paper = dark ? QColor(20, 20, 24) : QColor(Qt::white);
    }
    return {dark, dark ? QColor(Qt::white) : QColor(24, 24, 28), paper, around.accent,
            plan.edit.opening.colour};
}

void Upright::prepareTexts(const Shorts &shorts, const Light &light) {
    if (!on->texts.isNull() && sameWords(shorts, on->written) && light == on->writtenIn &&
        on->place == on->writtenAt)
        return;
    const auto placed = placeTexts(shorts, on->place);
    for (size_t i = 0; i < placed.size(); ++i)
        on->spots[i] = placed[i].spot;
    on->lines.clear();
    if (const auto &title = placed[0]; !title.lines.empty()) {
        const auto &area = title.spot.area;
        double y = area.top() - title.lines.front().ink.top();
        for (const auto &line : title.lines) {
            const double x = area.left() + (area.width() - line.ink.width()) * title.spot.align / 2;
            on->lines.append(QRectF(x, y + line.ink.top(), line.ink.width(), line.ink.height()));
            y += title.height;
        }
    }
    on->texts = emptyLayer(size);
    QPainter painter(&on->texts);
    paintText(painter, textLayer(placed, light.ink, size, fine), light.paper, .8, fine);
    on->written = shorts;
    on->writtenIn = light;
    on->writtenAt = on->place;
}

void Upright::prepareGround(const QImage &video, const Backdrop &drop, const Shorts &shorts,
                            const QColor &paper) {
    const bool again = shorts.behind == Shorts::Enlarged;
    const bool same = again ? video.cacheKey() == on->source : drop == on->usedBehind;
    if (!on->ground.isNull() && same && sameGround(shorts, on->used) && paper == on->usedPaper)
        return;
    // The part of the video that fills the picture from its middle
    const double scale = double(size.height()) / video.height() * shorts.zoom / 100;
    const QSize part(qMax(1, qRound(size.width() / scale)), qMax(1, qRound(size.height() / scale)));
    const auto middle = !again ? groundOf(drop, size).image
                               : video.copy(QRect(QPoint((video.width() - part.width()) / 2, //
                                                         (video.height() - part.height()) / 2),
                                                  part));
    const double light = shorts.light / 100., shows = shorts.strength / 100. * (1 - std::abs(light));
    // Paper shows through, and then everything gets nearer to black or white.
    const auto mixed = [&](int part) {
        const double value =
            part * (1 - shorts.strength / 100.) * (1 - std::abs(light)) + (light > 0 ? 255 * light : 0);
        return shows < 1 ? qBound(0, qRound(value / (1 - shows)), 255) : 0;
    };
    on->ground =
        softened(middle, size, again ? shorts.blur / 100. * .03 * size.height() : 0,
                 QColor(mixed(paper.red()), mixed(paper.green()), mixed(paper.blue())), 1 - shows);
    on->source = video.cacheKey();
    on->used = shorts;
    on->usedBehind = drop;
    on->usedPaper = paper;
}

// Everything that lies still between the ground and the video.
void Upright::prepareUnder(const Shorts &shorts, const Light &light) {
    if (!on->under.isNull() && sameShapes(shorts, on->decorated) && light == on->decoratedIn &&
        on->place == on->decoratedAt)
        return;
    on->under = emptyLayer(size);
    on->shapes = shorts.tall() ? emptyLayer(size) : QImage(); // the notes move between both
    const auto draw = [&](QImage &layer, const auto &paint) {
        QPainter painter(&layer);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(fine, fine);
        paint(painter);
    };
    draw(shorts.tall() ? on->shapes : on->under, [&](QPainter &painter) {
        painter.scale(pixels, pixels);
        decorate(painter, shorts, light);
    });
    if (!on->place.isEmpty())
        draw(on->under, [&](QPainter &painter) {
            paintShadow(painter, shorts, on->place);
            paintRim(painter, shorts, light);
        });
    on->decorated = shorts;
    on->decoratedIn = light;
    on->decoratedAt = on->place;
}

void Upright::decorate(QPainter &painter, const Shorts &shorts, const Light &light) {
    constexpr int stage = int(high / pixels);
    const auto upper = [](const QRectF &box) {
        return QRectF(box.topLeft() / pixels, box.size() / pixels);
    };
    const auto video = upper(on->place), title = upper(on->spots[Thumbnail::Title].area);
    auto words = title;
    if (shorts.place != Shorts::Around)
        words |= upper(on->spots[Thumbnail::Subtitle].area);
    const Opening none{.motion = Opening::still};
    const auto colours = light.colours(shorts.colour);
    store->tidy();
    Board b(painter, *store, none, {1, 1, stage, 160}, colours, Still);
    painter.setPen(Qt::NoPen);
    switch (shorts.decor) {
    case Decors::Rule:
        if (constexpr double length = 170; !title.isEmpty())
            painter.fillRect(QRectF(title.left() + (title.width() - length) * shorts.titleAlign / 2,
                                    title.top() - 66, length, 9),
                             colours.accent);
        break;
    case Decors::Marker:
        for (const auto &line : on->lines) {
            const auto box = upper(line);
            painter.fillRect(QRectF(box.left() - 26, box.bottom() - box.height() * .38, box.width() + 52,
                                    box.height() * .5),
                             faint(colours.accent, .45));
        }
        break;
    case Decors::Stripe:
        if (!words.isEmpty()) {
            const QRectF box(0, words.top() - 62, W, words.height() + 124);
            painter.fillRect(box, faint(colours.field, .94));
            painter.fillRect(QRectF(0, box.bottom(), W, 8), colours.accent);
        }
        break;
    case Decors::Border:
        Ornaments::edges(b);
        break;
    case Decors::DoubleBorder:
        Ornaments::doubleEdges(b);
        break;
    case Decors::Disc: {
        const double r = 830;
        const auto at = video.center();
        QLinearGradient shades(at - QPointF(0, r), at + QPointF(0, r));
        shades.setColorAt(0, faint(colours.accent, colours.dark ? .3 : .32));
        shades.setColorAt(1, faint(colours.second, .1));
        b.disc(at, r, shades);
        break;
    }
    case Decors::Rings:
        Ornaments::rings(b, video.center());
        break;
    case Decors::Staff:
        Ornaments::lines(b, stage * .16);
        break;
    case Decors::Shapes:
        Ornaments::confetti(b);
        break;
    case Decors::Slope: {
        const QPointF from(0, video.bottom() + 170), to(W, video.top() - 330);
        painter.setBrush(faint(colours.field, .92));
        painter.drawPolygon(QPolygonF({from, to, {W, double(stage)}, {0, double(stage)}}));
        painter.setPen(QPen(colours.accent, 8));
        painter.drawLine(from, to);
        break;
    }
    case Decors::Field: {
        const bool above = shorts.place != Shorts::Below;
        const double level = video.center().y();
        painter.fillRect(above ? QRectF(0, 0, W, level) : QRectF(0, level, W, stage - level),
                         faint(colours.field, .94));
        painter.fillRect(QRectF(0, level - 4, W, 8), colours.accent);
        break;
    }
    default:
        break;
    }
}

// Lies outside of the video, which is drawn over it.
void Upright::paintRim(QPainter &painter, const Shorts &shorts, const Light &light) const {
    const auto &place = on->place;
    const double round = cornerOf(shorts, place);
    const auto colours = light.colours(shorts.colour);
    const auto around = [&](double far) {
        painter.drawRoundedRect(place.adjusted(-far, -far, far, far), round > 0 ? round + far : 0,
                                round > 0 ? round + far : 0);
    };
    painter.setPen(Qt::NoPen);
    switch (shorts.frame) {
    case Rims::Line:
        painter.setBrush(colours.accent);
        around(3);
        break;
    case Rims::White:
        painter.setBrush(faint(Qt::white, light.dark ? .8 : 1));
        around(14);
        break;
    case Rims::Offset:
        painter.setBrush(faint(colours.accent, .6));
        painter.drawRoundedRect(place.translated(18, 18), round, round);
        break;
    case Rims::Twice:
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(colours.accent, 3));
        around(8);
        painter.setPen(QPen(faint(colours.ink, .5), 1.5));
        around(16);
        break;
    case Rims::Corners:
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(colours.accent, 6, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        for (const double x : {1., -1.})
            for (const double y : {1., -1.}) {
                constexpr double far = 16, arm = 58;
                const QPointF at(x > 0 ? place.left() - far : place.right() + far,
                                 y > 0 ? place.top() - far : place.bottom() + far);
                painter.drawPolyline(QPolygonF({at + QPointF(0, y * arm), at, at + QPointF(x * arm, 0)}));
            }
        break;
    case Rims::Halo:
        painter.setBrush(faint(colours.accent, .04));
        for (int i = 16; i > 0; --i)
            around(i * 2.6);
        break;
    default:
        break;
    }
}

// The moving notes of an act over the whole height, above the keys that the part needs.
QImage Upright::flow(const Plan &plan, const Shorts &shorts, const Now &now) {
    auto &setting = *on->setting;
    const int ms = now.ms - plan.intro;
    setting.follow(data.music, ms);
    const auto &ground = *setting.ground;
    QImage image = ground.image;
    if (shorts.decor) { // it must not hide the keys
        QPainter painter(&image);
        const int rows = plan.edit.piano.rows() * fine;
        painter.setClipRect(image.rect().adjusted(0, 0, 0, -rows));
        painter.drawImage(0, 0, on->shapes);
    }
    const double turn = plan.edit.piano.keys ? turnAt(data.music, ms) : 0;
    if (const double share = Renderer::shareOf(now.ms, now.index, now.change); share > 0)
        setting.visual->paint(image, ms, turn, share);
    const auto lit = image;
    setting.keyboard->paint(image, lit, ground.tone, {}, now.ms, ms, turn);
    return image;
}

QImage Upright::compose(const QImage &video, const Plan &whole, int act, const Shorts &shorts,
                        const Now &now) {
    if (on->act != act)
        on = &arounds[on == &arounds[0]];
    on->act = act;
    auto plan = whole.part(act);
    const int rows = rowsOf(whole, act, shorts);
    const auto place = on->place = placeOf(shorts, rows);
    if (shorts.tall()) {
        const int late = plan.intro + plan.edit.piano.shift;
        const auto room = roomFor(notesOf(data, plan.edit.piano), plan.from - late,
                                  qMin(plan.to, plan.musicEnd()) - late, Shorts::size);
        plan.edit = standing(plan.edit, room);
        if (!on->setting)
            on->setting = std::make_unique<Setting>();
        on->setting->prepare(data, size, plan.edit, topOfFlow(shorts, place), room);
    }
    const auto light = lightOf(plan, act, shorts);
    if (!shorts.tall())
        prepareGround(video, plan.edit.backdrop, shorts, light.paper);
    prepareTexts(shorts, light);
    on->spots[Thumbnail::Figure] = {place, shorts.video.zoom};
    found = on->spots;
    if (shorts.tall())
        prepareUnder(shorts, light);
    QImage image = shorts.tall() ? flow(plan, shorts, now) : on->ground;
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    if (shorts.tall()) { // the score comes and goes with the music
        painter.setOpacity(Renderer::shareOf(now.ms, now.index, now.change));
        painter.drawImage(0, 0, on->under);
    } else if (shorts.frame || shorts.decor) {
        prepareUnder(shorts, light);
        painter.drawImage(0, 0, on->under);
    } else {
        painter.save();
        painter.scale(fine, fine);
        paintShadow(painter, shorts, place);
        painter.restore();
    }
    const QRectF spot(place.topLeft() * fine, place.size() * fine);
    auto strip = video;
    if (shorts.tall() && rows) { // from the middle of the score
        const double scale = video.width() / 1920.;
        strip = video.copy(0, qRound((540 - rows / 2.) * scale), video.width(), qRound(rows * scale));
    }
    if (place.isEmpty()) {
        // There is no score.
    } else if (shorts.corner) {
        const double round = cornerOf(shorts, spot);
        QBrush brush(strip);
        brush.setTransform(QTransform::fromTranslate(spot.x(), spot.y()));
        painter.setPen(Qt::NoPen);
        painter.setBrush(brush);
        painter.drawRoundedRect(spot, round, round);
    } else {
        painter.drawImage(spot.topLeft(), strip);
    }
    painter.setOpacity(1);
    painter.drawImage(0, 0, on->texts);
    return image;
}

QImage Upright::frame(const Plan &plan, const Shorts &shorts, int ms) {
    if (plan.outro > 0 && ms >= plan.musicEnd())
        return finale(plan, shorts, ms);
    const auto change = plan.change(ms);
    const Now now{ms, plan.index(ms), change};
    const bool scoreless = shorts.tall() && !rowsOf(plan, plan.actOf(now.index), shorts);
    const auto video = scoreless ? QImage()
                                 : renderer.frame(shorts.tall() ? plan.scoreOnly() : plan, ms,
                                                  int(placeOf(shorts, 0).width()) * fine);
    // Without a piano, most pictures are the same as the one before.
    if (!last.isNull() && !shorts.tall() && video.cacheKey() == shown && shorts == shownWith)
        return last;
    const auto with = [&](int index) {
        const int act = plan.actOf(index);
        return compose(video, plan, act, shorts, now);
    };
    if (change && plan.crosses(change)) { // what lies around the video fades
        const auto before = with(change.from);
        last = with(change.to);
        const Crossing fade;
        Passage(fade, {}, double(ms - change.start) / change.length, size.height()).draw(last, before);
    } else {
        last = with(now.index);
    }
    shown = video.cacheKey();
    shownWith = shorts;
    return last;
}

// A thumbnail with an image that is gone would stop an export at its very end.
const QImage &Upright::poster(const Plan &plan) {
    const auto &wanted = plan.edit.cover;
    if (!cover.isNull() && wanted == coverOf)
        return cover;
    coverOf = wanted;
    if (!thumbnail)
        thumbnail = std::make_unique<Thumbnail>(data);
    try {
        cover = thumbnail->draw(wordsOf(data, wanted));
    } catch (const QString &) {
        cover = renderer.frame(plan, qMax(plan.from, plan.musicEnd() - 1), Thumbnail::size.width());
    }
    return cover;
}

// The card comes from below over the last picture, which goes up more slowly.
QImage Upright::finale(const Plan &plan, const Shorts &shorts, int ms) {
    constexpr double comes = .75; // s
    const double seconds = (ms - plan.musicEnd()) / 1000., part = Pace::rush(seconds / comes);
    const int end = qMax(plan.from, plan.musicEnd() - 1);
    if (leaving.ms != end || !(leaving.shorts == shorts) || !(leaving.edit == plan.edit))
        leaving = {frame(plan, shorts, end), plan.edit, shorts, end};
    if (const auto &drop = plan.edit.look(plan.act(end)).backdrop;
        !behind.ground || !(behind.drop == drop))
        behind = {drop, std::make_unique<Ground>(groundOf(drop, size))};
    const auto thumb = shorts.finale.picture ? poster(plan) : QImage();
    auto design = shorts.finale;
    if (!design.colour)
        design.colour = plan.edit.opening.colour;
    QImage card = behind.ground->image;
    QPainter drawing(&card);
    drawing.scale(pixels * fine, pixels * fine);
    store->tidy();
    paintFinale(drawing, *store, design, shorts, qMax(0., seconds - comes * .45),
                plan.outro / 1000. - comes * .45, behind.ground->tone, behind.ground->accent, thumb);
    drawing.end();
    found = {};
    if (part >= 1)
        return card;
    QImage image(size, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.drawImage(QPointF(0, -.22 * size.height() * part), leaving.image);
    painter.fillRect(image.rect(), QColor::fromRgbF(0, 0, 0, float(.16 * part)));
    painter.drawImage(QPointF(0, size.height() * (1 - part)), card);
    return image;
}
