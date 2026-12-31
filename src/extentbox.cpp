#include "extentbox.h"
#include <algorithm>

TimeBox::TimeBox(int longest) : SpinBox({0, longest}, 1000, {}) {}

QString TimeBox::textFromValue(int ms) const {
    const int n = qRound(ms / 100.); // tenths of a second
    return QString("%1:%2.%3").arg(n / 600).arg(n / 10 % 60, 2, 10, QChar('0')).arg(n % 10);
}

// Without a colon the number is in seconds.
int TimeBox::valueFromText(const QString &text) const {
    const auto parts = text.trimmed().split(':');
    const double ms =
        (parts.last().toDouble() + (parts.size() > 1 ? parts.first().toInt() * 60 : 0)) * 1000;
    // The box shows tenths. What it shows must not change a more exact value.
    return textFromValue(value()) == textFromValue(qRound(qMin(ms, 1e9))) ? value()
                                                                          : qRound(qMin(ms, 1e9));
}

QValidator::State TimeBox::validate(QString &text, int &) const {
    static const QRegularExpression form("^\\s*(\\d{1,3}:)?\\d{0,5}(\\.\\d{0,3})?\\s*$");
    if (!form.match(text).hasMatch())
        return QValidator::Invalid;
    const auto typed = text.trimmed();
    const bool complete = !typed.isEmpty() && typed.back() != ':' && typed != ".";
    return complete && valueFromText(typed) <= maximum() ? QValidator::Acceptable
                                                         : QValidator::Intermediate;
}

// Shows which part of the whole it is. The handles at both ends can be dragged, and a
// click brings the nearer one there. They stop at measures, but a stretch of time only
// sticks to one that is close. The rehearsal marks are above the bar, the cards below it.
class ExtentBox::Strip : public QWidget {
  public:
    Strip(const Plan &p, const Music &m) : whole(p), music(m) {
        for (const auto &bar : music.bars)
            stops.append(p.intro + bar.ms);
        stops.append(p.musicEnd());
        if (p.outro > 0)
            stops.append(p.duration);
        if (stops.first() > 0)
            stops.prepend(0);
        fit();
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(say("範囲のバー", "Bar for the range"));
        setToolTip(
            say("両端の丸をドラッグすると、範囲を変えられます。クリックすると、近い方の端が動きます。\n"
                "矢印キーで1小節ずつ動かし、HomeとEndで動かす端を選びます。",
                "Drag the handles to change the range. A click moves the nearer one.\nThe arrow "
                "keys move it by one measure, and Home and End choose the handle."));
    }
    std::function<void(bool last, int ms)> moved;
    std::function<void()> released;
    bool held = false; // by the mouse
    void show(int a, int b, bool loose, bool follows) {
        from = a;
        to = b;
        times = loose;
        tail = follows;
        fit();
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto ink = palette().color(QPalette::WindowText),
                   soft = palette().color(QPalette::PlaceholderText);
        auto small = font();
        small.setPixelSize(11);
        painter.setFont(small);
        const double end = xOf(whole.duration);
        double room = 0; // where the next name has room
        for (const auto &mark : music.marks) {
            const double x = xOf(whole.intro + mark.ms),
                         wide = painter.fontMetrics().horizontalAdvance(mark.text);
            painter.setPen(soft);
            if (x >= room && x + wide <= end + edge) {
                painter.drawText(QPointF(x - 1, 11), mark.text);
                room = x + wide + 6;
            }
            painter.drawLine(QPointF(x, 15), QPointF(x, 20));
        }
        auto line = soft;
        line.setAlpha(70);
        painter.save();
        QPainterPath round;
        round.addRoundedRect(QRectF(edge, middle - 4, end - edge, 8), 4, 4);
        painter.setClipPath(round);
        const auto silence = Hues::of(palette().color(QPalette::Window).lightness() < 128).silence;
        const int begins = whole.intro, ends = whole.musicEnd();
        for (const auto &[a, b] : {std::pair{0, begins}, {begins, ends}, {ends, whole.duration}}) {
            if (a >= b)
                continue;
            // A gap is between the cards and the music.
            const double left = xOf(a) + (a > 0), right = xOf(b) - (b < whole.duration);
            const auto fill = [&](double x, double y, const QColor &colour) {
                if (x < y)
                    painter.fillRect(QRectF(x, middle - 4, y - x, 8), colour);
            };
            fill(left, right, a == begins ? line : silence);
            fill(qMax(left, xOf(from)), qMin(right, xOf(to)), ink);
        }
        painter.restore();
        const auto card = [&](double at, const QString &name, bool taken) {
            const double wide = painter.fontMetrics().horizontalAdvance(name);
            painter.setPen(taken ? ink : soft);
            painter.drawText(QPointF(qBound(0., at - wide / 2, width() - wide), middle + 25), name);
        };
        if (begins > 0)
            card((xOf(0) + xOf(begins)) / 2, say("タイトル", "Title"), from < begins);
        if (whole.outro > 0)
            card((xOf(ends) + end) / 2, say("エンドカード", "End card"), to > ends);
        if (tail) {
            const double a = end + 2 * edge, b = width();
            card((a + b) / 2, say("エンドカード", "End card"), true);
            painter.setPen(Qt::NoPen);
            painter.setBrush(ink);
            painter.drawRoundedRect(QRectF(a, middle - 4, b - a, 8), 4, 4);
        }
        for (bool second : {false, true}) {
            const QPointF at(xOf(second ? to : from), middle);
            const bool lit = second == last && (held || inside || hasFocus());
            if (second == last && hasFocus()) {
                auto ring = ink;
                ring.setAlpha(60);
                painter.setPen(Qt::NoPen);
                painter.setBrush(ring);
                painter.drawEllipse(at, 12, 12);
            }
            painter.setPen(QPen(ink, 2));
            painter.setBrush(lit ? palette().color(QPalette::Accent) : palette().color(QPalette::Base));
            painter.drawEllipse(at, 7, 7);
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton)
            return;
        last = nearer(e->position().x());
        const double at = xOf(last ? to : from);
        // Taking a handle does not move it, a click beside it does.
        grip = qAbs(e->position().x() - at) <= 10 ? e->position().x() - at : 0;
        held = true;
        free = times; // dragging may change it, which must not change how it feels
        if (!grip)
            move(e->position().x());
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (held) {
            move(e->position().x() - grip);
            return;
        }
        last = nearer(e->position().x());
        inside = true;
        setCursor(qAbs(e->position().x() - xOf(last ? to : from)) <= 10 ? Qt::SizeHorCursor
                                                                        : Qt::PointingHandCursor);
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton || !held)
            return;
        held = false;
        released();
        update();
    }
    void leaveEvent(QEvent *) override {
        inside = false;
        update();
    }
    void keyPressEvent(QKeyEvent *e) override {
        const int at = last ? to : from;
        if (e->key() == Qt::Key_Home || e->key() == Qt::Key_End) {
            last = e->key() == Qt::Key_End;
            update();
        } else if (e->key() == Qt::Key_Right) {
            const auto next = std::ranges::upper_bound(stops, at);
            moved(last, next == stops.end() ? stops.last() : *next);
        } else if (e->key() == Qt::Key_Left) {
            const auto next = std::ranges::lower_bound(stops, at);
            moved(last, next == stops.begin() ? stops.first() : *(next - 1));
        } else {
            QWidget::keyPressEvent(e);
        }
    }

  private:
    static constexpr double edge = 13, middle = 32; // room for the handles
    static constexpr double tailRoom = 80;
    void fit() { setFixedHeight(whole.intro > 0 || whole.outro > 0 || tail ? 62 : 46); }
    double length() const { return qMax(1., width() - 2 * edge - (tail ? tailRoom : 0)); }
    double xOf(int ms) const { return edge + length() * ms / qMax(1, whole.duration); }
    bool nearer(double x) const {
        const double a = xOf(from), b = xOf(to);
        return a == b ? x > a : qAbs(x - b) < qAbs(x - a);
    }
    void move(double x) {
        const double wide = length();
        int ms = qRound(qBound(0., (x - edge) / wide, 1.) * whole.duration);
        const auto stop = std::ranges::min(stops, {}, [&](int each) { return qAbs(each - ms); });
        if (!free || qAbs(stop - ms) * wide / qMax(1, whole.duration) <= 4)
            ms = stop;
        moved(last, ms);
    }

    const Plan &whole;
    const Music &music;
    QList<int> stops;
    int from = 0, to = 0;
    double grip = 0; // from the middle of the handle to the mouse
    bool times = false, free = false, inside = false, tail = false;
    bool last = false; // whether the handle at the right is the one that moves
};

bool ExtentBox::dragging() const { return strip->held; }
bool ExtentBox::takesArrows() const { return strip->hasFocus(); }

ExtentBox::ExtentBox(Data d, const Plan &plan, bool cards)
    : data(d), whole(plan), from(new TimeBox(plan.duration)), to(new TimeBox(plan.duration)) {
    const auto &music = data->music;
    const Range numbers{qMin(music.lowest(), music.highest()), music.highest()};
    first = new SpinBox(numbers, 1, {});
    last = new SpinBox(numbers, 1, {});
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    kind->addItems({recommended(say("全体", "Everything")), say("小節で選ぶ", "By measures"),
                    say("時間で選ぶ", "By time")});
    kind->setAccessibleName(say("範囲", "Range"));
    offerUsual(kind, {[] { return say("全体", "everything"); },
                      [this] { return now.kind == Extent::All; }, [this] { kind->setCurrentIndex(0); }});
    kind->letShrink();
    section->letShrink();
    layout->addWidget(kind);
    const auto &marks = music.marks;
    const auto offer = [this](const QString &name, int from, int to) {
        if (to - from < Extent::shortest)
            return;
        section->addItem(name);
        sections.append({from, to});
    };
    section->addItem(say("区間を選ぶ", "Choose a section"));
    if (cards)
        offer(say("タイトル", "Title"), 0, plan.intro);
    for (int i = 0; i < marks.size(); ++i)
        offer(say("%1の区間", "Section %1").arg(marks[i].text), plan.intro + marks[i].ms,
              i + 1 < marks.size() ? plan.intro + marks[i + 1].ms : plan.musicEnd());
    if (cards)
        offer(say("エンドカード", "End card"), plan.musicEnd(), plan.duration);
    section->setAccessibleName(section->itemText(0));
    section->setToolTip(say("リハーサルマークから次のリハーサルマークまでを選びます。",
                            "Takes everything from one rehearsal mark to the next.") +
                        (cards ? say("\nタイトルとエンドカードも、それだけを選べます。",
                                     "\nThe title and the end card can be chosen by themselves, too.")
                               : QString()));
    section->setVisible(!sections.isEmpty());
    layout->addWidget(section);
    first->setAccessibleName(say("最初の小節", "First measure"));
    last->setAccessibleName(say("最後の小節", "Last measure"));
    from->setAccessibleName(say("始まりの時間", "Start"));
    to->setAccessibleName(say("終わりの時間", "End"));
    bars = addPair(first, say("小節から", "to"), last, say("小節まで", ""));
    bars->setToolTip(
        say("楽譜に印刷された小節番号です。繰り返しがある曲では、最初に鳴るところを選び"
            "ます。",
            "The numbers printed in the score. In a piece with repeats, the first time counts."));
    times = addPair(from, say("から", "to"), to, say("まで", ""));
    times->setToolTip(say("冒頭のタイトルも含めた、動画の中の時間です。1:05.5のように入力します。",
                          "The time in the video, which includes the opening title. Type it like "
                          "1:05.5."));
    // Above the numbers, which come and go while an end is being dragged.
    layout->addWidget(strip = new Strip(whole, music));
    strip->moved = [this](bool last, int ms) { moveEnd(last, ms); };
    strip->released = [this] {
        if (released)
            released();
    };
    words->setObjectName("field");
    layout->addWidget(words);
    layout->addWidget(bars);
    layout->addWidget(times);

    connect(kind, &QComboBox::currentIndexChanged, this, [this](int n) {
        if (updating)
            return;
        // The numbers start with what was chosen before, in the other form.
        const auto before = part();
        auto next = now;
        next.kind = n;
        if (n == Extent::Bars) {
            next.first = numberAt(before.from);
            next.last = numberAt(before.to - 1);
        } else if (n == Extent::Times) {
            next.from = before.from;
            next.to = before.to;
        }
        choose(next);
    });
    connect(section, &QComboBox::activated, this, [this](int n) { chooseSection(n - 1); });
    for (auto box : {first, last})
        connect(box, &QSpinBox::valueChanged, this, [this, box] {
            if (updating)
                return;
            auto next = now;
            (box == first ? next.first : next.last) = box->value();
            if (next.first > next.last)
                (box == first ? next.last : next.first) = box->value();
            choose(next);
        });
    for (auto box : {from, to}) {
        box->setKeyboardTracking(false);
        connect(box, &QSpinBox::valueChanged, this, [this, box] {
            if (updating)
                return;
            auto next = now;
            (box == from ? next.from : next.to) = box->value();
            if (next.from >= next.to)
                (box == from ? next.to : next.from) = box->value();
            choose(next);
        });
    }
    refresh();
}

QWidget *ExtentBox::addPair(QWidget *a, const QString &middle, QWidget *b, const QString &end) {
    auto line = new QWidget;
    auto row = new QHBoxLayout(line);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    row->addWidget(a, 1);
    row->addWidget(new QLabel(middle));
    row->addWidget(b, 1);
    if (!end.isEmpty())
        row->addWidget(new QLabel(end));
    return line;
}

void ExtentBox::set(const Extent &extent) {
    now = extent;
    refresh();
}

void ExtentBox::setTail(int ms) {
    if (std::exchange(tail, ms) != ms)
        refresh();
}

void ExtentBox::choose(const Extent &extent) {
    set(extent);
    if (changed)
        changed();
}

// The number of the measure at a time of the video. One without a number counts to the
// last one that has one.
int ExtentBox::numberAt(int ms) const {
    const auto &music = data->music;
    for (int i = music.barAt(ms - whole.intro); i >= 0; --i)
        if (const int number = music.bars.value(i).number)
            return qBound(first->minimum(), number, first->maximum());
    return first->minimum();
}

// By measures where their numbers lead to the same place, which they do not in a repeat.
Extent ExtentBox::nearest(int start, int end) const {
    auto next = now;
    if (start <= 0 && end >= whole.duration) {
        next.kind = Extent::All;
        return next;
    }
    next.kind = Extent::Bars;
    next.first = numberAt(start);
    next.last = numberAt(end - 1);
    const auto found = cut(whole, next, data->music);
    if (found.from != start || found.to != end)
        next = {Extent::Times, now.first, now.last, start, end};
    return next;
}

void ExtentBox::chooseSection(int index) {
    if (index < 0)
        refresh();
    else
        choose(nearest(sections[index].first, sections[index].second));
}

// The other end stays, and the part never gets shorter than a video may be.
void ExtentBox::moveEnd(bool second, int ms) {
    const auto shown = part();
    const int start = second ? shown.from : ms, end = second ? ms : shown.to;
    if (end - start < Extent::shortest || (start == shown.from && end == shown.to))
        return;
    choose(now.kind == Extent::Times && !(start <= 0 && end >= whole.duration)
               ? Extent{Extent::Times, now.first, now.last, start, end}
               : nearest(start, end));
}

int ExtentBox::sectionNow() const {
    const auto shown = part();
    return now.kind == Extent::All ? -1 : int(sections.indexOf(QPair{shown.from, shown.to}));
}

void ExtentBox::refresh() {
    updating = true;
    const auto shown = part();
    kind->setCurrentIndex(now.kind);
    section->setCurrentIndex(sectionNow() + 1);
    first->setValue(now.first);
    last->setValue(now.last);
    from->setValue(now.from);
    to->setValue(now.to);
    bars->setVisible(now.kind == Extent::Bars);
    times->setVisible(now.kind == Extent::Times);
    strip->show(shown.from, shown.to, now.kind == Extent::Times, tail > 0);
    const int length = shown.to - shown.from;
    words->setText(
        say("%1から%2まで、長さは%3", "%1 to %2, %3 long")
            .arg(from->words(shown.from), from->words(shown.to), from->words(length)) +
        (tail ? say("\nエンドカードを足すと%1", "\n%1 with the end card").arg(from->words(length + tail))
              : QString()));
    updating = false;
}
