#include "shortsdialog.h"
#include "opening.h"
#include "exportdialog.h"
#include <QtConcurrent>

static constexpr int longest = 180000; // what YouTube takes as a Short

ShortsDialog::ShortsDialog(QWidget *parent, Data d, const Plan &plan)
    : PartDialog(parent, plan.edit.shorts, Shorts::size, &Shorts::video, videoZoom, "shorts"), data(d),
      whole(upToMusic(plan)), shown(whole), painter(std::make_shared<Upright>(*d)),
      part(new ExtentBox(d, whole)), rate(rateBox(plan.edit.fps)) {
    setWindowTitle(say("Shorts動画", "Shorts video"));
    pool.setMaxThreadCount(1);
    canvas->setToolTip(PartCanvas::tip(say("動画", "video")));
    player.load(data);
    player.pos = whole.intro + 2000; // the music says more than the opening title
    buildPlayback();
    build({300, 533}, {900, 800});
    auto large =
        iconButton("fullscreen", say("全画面でプレビュー (F11)", "Preview on the full screen (F11)"));
    connect(large, &QPushButton::clicked, this, [this] { setFull(true); });
    tools->addWidget(large);
}

// The same controls as for the usual video. The part of the piece begins at the left end.
void ShortsDialog::buildPlayback() {
    auto row = new QHBoxLayout;
    row->setSpacing(10);
    slider->setAccessibleName(say("再生位置", "Position"));
    stamp->setObjectName("field");
    row->addWidget(slider, 1);
    row->addWidget(stamp);
    left->addLayout(row);
    tools->addWidget(bar);
    tools->addStretch(1); // the other buttons go to the right
    connect(slider, &QSlider::sliderPressed, this, [this] { player.scrub(true); });
    connect(slider, &QSlider::sliderReleased, this, [this] { player.scrub(false); });
    connect(slider, &QSlider::valueChanged, this, [this](int ms) { player.seek(shown.from + ms); });
    player.jumped = [this] {
        follow();
        draw();
    };
    player.ran = [this](bool redraw) {
        follow();
        if (redraw)
            draw();
    };
    player.switched = [this] {
        bar->refresh();
        if (full)
            full->setPlaying(player.playing());
    };
    player.failed = [this](const QString &error) { note->setText(error); };
}

void ShortsDialog::follow() {
    const int ms = player.pos - shown.from, length = shown.to - shown.from;
    const QSignalBlocker quiet(slider);
    slider->setRange(0, length - 1);
    slider->setPageStep(length / 20);
    slider->setValue(ms);
    stamp->setText(timeText(ms, false) + " / " + timeText(length, false));
    if (full)
        full->setPos(ms, length);
}

void ShortsDialog::setFull(bool on) {
    if (on == bool(full))
        return;
    if (!on) {
        std::exchange(full, nullptr)->deleteLater();
        activateWindow();
        return;
    }
    full = new FullScreen(this);
    full->canvas->shape = size;
    full->toggle = [this] { player.toggle(); };
    full->leave = [this] { setFull(false); };
    full->seek = [this](int ms) { player.seek(shown.from + ms); };
    full->canvas->show(canvas->image());
    full->setPlaying(player.playing());
    follow();
    full->setScreen(screen());
    full->showFullScreen();
    full->setFocus();
}

// Whether the space bar or an arrow key belongs to what has the focus.
bool ShortsDialog::keeps(const QKeyEvent &e) const {
    const auto widget = focusWidget();
    if (widget == canvas) // the arrows move its part, but not while the video plays
        return canvas->holds() && !player.playing() && e.key() != Qt::Key_Space &&
               !(e.modifiers() & Qt::ControlModifier);
    if (part->takesArrows() && (e.key() == Qt::Key_Left || e.key() == Qt::Key_Right))
        return !e.modifiers().testAnyFlags(Qt::ShiftModifier | Qt::ControlModifier);
    auto list = qobject_cast<const QComboBox *>(widget);
    auto number = dynamic_cast<const SpinBox *>(widget);
    return qobject_cast<const QLineEdit *>(widget) || (list && list->isEditable()) ||
           (number && number->typing());
}

bool ShortsDialog::eventFilter(QObject *object, QEvent *event) {
    if (PartDialog::eventFilter(object, event))
        return true;
    auto widget = event->type() == QEvent::KeyPress ? qobject_cast<QWidget *>(object) : nullptr;
    if (!widget || (widget->window() != this && widget->window() != full) ||
        QApplication::activePopupWidget())
        return false;
    auto e = static_cast<QKeyEvent *>(event);
    switch (e->key()) {
    case Qt::Key_F11:
        if (!e->isAutoRepeat())
            setFull(!full);
        return true;
    case Qt::Key_Escape:
        if (!full)
            return false;
        setFull(false);
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (auto button = qobject_cast<QAbstractButton *>(widget)) {
            button->click(); // Space is taken, so Enter presses the focused button.
            return true;
        }
        return false;
    default:
        return (full || !keeps(*e)) && player.press(*e);
    }
}

void ShortsDialog::buildSettings(QVBoxLayout *layout) {
    addTexts(layout);
    auto form = addFonts(
        layout,
        {say("自動 (動画の上と下)", "Automatic (around the video)"),
         say("自動 (動画の上)", "Automatic (above the video)"),
         say("自動 (動画の下)", "Automatic (below the video)")},
        [this] { return settings.place; }, [this](int choice) { settings.place = choice; },
        say("自動では、動画の大きさと位置に合わせて文字を置きます。\n文字を動かすと手動に変わります。",
            "Automatic places the texts beside the video wherever it is.\nMoving a text changes this to "
            "by hand."));
    auto ink = new ComboBox;
    ink->addItems({say("自動 (背景に合わせる)", "Automatic (from the background)"), say("黒", "Black"),
                   say("白", "White")});
    connect(ink, &QComboBox::activated, this, [this](int choice) {
        settings.ink = choice;
        changed();
    });
    inputs.append([this, ink] { ink->setCurrentIndex(settings.ink); });
    addSetting(form, say("文字の色", "Colour"), ink,
               {[] { return say("自動", "automatic"); }, [this] { return settings.ink == 0; },
                [this] {
                    settings.ink = 0;
                    showSettings();
                }});
    addVideo(layout);
    addGround(layout);
    form = addSection(layout, say("出力する範囲", "Part to export"), "extent")->form;
    form->addRow(part);
    part->changed = [this] {
        settings.extent = part->extent();
        changed(part->dragging() ? Dragging : Single);
    };
    part->released = [this] { settle(); };
    inputs.append([this] { part->set(settings.extent); });
    addSetting(form, say("フレームレート", "Frame rate"), rate,
               {[] { return QString("30 fps"); }, [this] { return rate->currentIndex() == 0; },
                [this] { rate->setCurrentIndex(0); }});
    connect(rate, &QComboBox::currentIndexChanged, this, [this] { showSettings(); });
    addSection(layout, say("保存先", "Save as"), "place")->form->addRow(place);
    layout->addSpacing(8);
    resetButton->setText(say("すべて初期値に戻す", "All defaults"));
    resetButton->setObjectName("quiet");
    resetButton->setAutoDefault(false);
    resetButton->setToolTip(
        say("文字と出力する範囲は残ります。\n1つだけ戻すときは、その設定を右クリックします。",
            "The texts and the part to export stay.\nFor a single setting, right-click it."));
    connect(resetButton, &QPushButton::clicked, this, [this] {
        settings = usual();
        showSettings();
    });
    layout->addWidget(resetButton);
    layout->addStretch();
}

void ShortsDialog::addVideo(QVBoxLayout *layout) {
    const auto name = say("動画", "Video");
    auto form = addSection(layout, name, "video")->form;
    addPlace(form, Thumbnail::Figure, name);
    addNumber(form, say("角の丸み", "Round corners"), {0, 100}, 5,
              [](Shorts &s) -> int & { return s.corner; });
    addNumber(form, say("影", "Shadow"), {0, 100}, 5, [](Shorts &s) -> int & { return s.shadow; });
}

void ShortsDialog::addGround(QVBoxLayout *layout) {
    auto form = addSection(layout, say("背景", "Background"), "ground")->form;
    addNumber(form, say("ぼかし", "Blur"), {0, 100}, 5, [](Shorts &s) -> int & { return s.blur; })
        ->setToolTip(
            say("背景は、同じ動画を拡大したものです。", "The background is the same video, enlarged."));
    addNumber(form, say("濃さ", "Strength"), {0, 100}, 5, [](Shorts &s) -> int & { return s.strength; })
        ->setToolTip(
            say("下げるほど透明になり、紙の色に近づきます。",
                "The lower, the more transparent it is, until only the colour of paper is left."));
    addNumber(form, say("拡大", "Zoom"), enlarged, 5, [](Shorts &s) -> int & { return s.zoom; });
    addNumber(form, say("明るさ", "Light"), {-Shorts::lightest, Shorts::lightest}, 2,
              [](Shorts &s) -> int & { return s.light; });
}

void ShortsDialog::buildButtons(QVBoxLayout *layout) {
    auto buttons = new QHBoxLayout;
    layout->addLayout(buttons);
    buttons->addStretch();
    auto close = new QPushButton(say("閉じる", "Close"));
    close->setAutoDefault(false);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(close);
    exportButton->setText(say("Shorts動画を出力", "Export Shorts"));
    setPrimary(exportButton, "goal");
    connect(exportButton, &QPushButton::clicked, this, [this] {
        player.pause();
        if (exportNow())
            accept();
    });
    buttons->addWidget(exportButton);
}

Shorts ShortsDialog::usual() const {
    Shorts result;
    result.named = settings.named;
    result.title = settings.title;
    result.subtitle = settings.subtitle;
    result.extent = settings.extent;
    return result;
}

Shorts ShortsDialog::written() const {
    auto result = settings;
    result.title = titleOf(*data);
    result.subtitle = data->credits.composer.isEmpty() ? data->music.composer : data->credits.composer;
    return result;
}

// The middle of the video sticks to the quarters of the picture.
void ShortsDialog::moveThird(QPointF way, double reach) {
    const auto stop = [&](int from, double by, int whole) {
        return snapTo({{250}, {500}, {750}}, 500 + from * 10 + by * 1000 / whole, 0, 1,
                      reach * 1000 / whole);
    };
    const auto x = stop(start.x, way.x(), size.width()), y = stop(start.y, way.y(), size.height());
    settings.video.x = qBound(-100, qRound((x.at - 500) / 10.), 100);
    settings.video.y = qBound(-100, qRound((y.at - 500) / 10.), 100);
    canvas->setLines(x.line, y.line);
}

void ShortsDialog::refresh() {
    if (player.playing())
        player.pause();
    shown = cut(whole, settings.extent, data->music);
    shown.edit.fps = fps(); // for going on by one frame
    player.pos = qBound(shown.from, player.pos, shown.to - 1);
    follow();
    resetButton->setEnabled(!(settings == usual()));
    if (shown.to - shown.from > longest)
        note->setText(
            say("長さが3分を超えています。YouTubeでShortsとして扱われるのは3分までです。"
                "「出力する範囲」で短くできます。",
                "This is longer than 3 minutes, the most that YouTube takes as a Short. Part to "
                "export makes it shorter."));
}

void ShortsDialog::draw() {
    if (painting) {
        again = true;
        return;
    }
    painting = true;
    struct Result {
        QImage image;
        Upright::Spots spots;
        QString error;
    };
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
        const auto [made, spots, error] = watcher->result();
        watcher->deleteLater();
        painting = false;
        if (error.isEmpty()) {
            canvas->show(made, spots);
            if (full)
                full->canvas->show(made);
        } else {
            player.pause();
            note->setText(error);
        }
        if (std::exchange(again, false))
            draw();
    });
    auto plan = shown;
    const int at = player.playing() ? player.pos : stillAt(plan, player.pos);
    watcher->setFuture(QtConcurrent::run(
        &pool, [painter = painter, d = data, plan, shorts = settings, ms = at]() -> Result {
            try {
                const auto made = painter->frame(plan, shorts, ms);
                return {made, painter->spots(), {}};
            } catch (const QString &error) {
                return {{}, {}, error};
            }
        }));
}
