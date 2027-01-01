#include "shortsdialog.h"
#include "highlights.h"
#include "opening.h"
#include <QtConcurrent>

static constexpr int longest = 180000;      // what YouTube takes as a Short
static constexpr int finaleComplete = 2600; // ms after which nothing arrives on the last card

// A frame in the size of a small picture, on any thread.
static QImage pictureOf(const Data &data, const Plan &plan, const Shorts &shorts, int ms, QSize size) {
    try {
        thread_local std::weak_ptr<Assets> last;
        thread_local std::unique_ptr<Upright> painter;
        if (last.lock() != data) {
            painter = std::make_unique<Upright>(*data);
            last = data;
        }
        return painter->frame(plan, shorts, ms)
            .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    } catch (const QString &) { // the preview tells what is wrong
        return {};
    }
}

static QLabel *hintOf(const QString &text) {
    auto hint = new QLabel(text);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    return hint;
}

ShortsDialog::ShortsDialog(QWidget *parent, Data d, const Plan &plan, const Make &make)
    : PartDialog(parent, plan.edit.shorts, Shorts::size, &Shorts::video, videoZoom, "shorts"), data(d),
      whole(upToMusic(plan)), shown(whole), painter(std::make_shared<Upright>(*d)),
      part(new ExtentBox(d, whole)), boxes(Shorts::size, make) {
    setWindowTitle(say("Shorts動画", "Shorts video"));
    setAcceptDrops(true);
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
        std::exchange(full, nullptr)->leaveTo(canvas);
        return;
    }
    full = new FullScreen(this);
    full->canvas->shape = size;
    full->toggle = [this] { player.toggle(); };
    full->leave = [this] { setFull(false); };
    full->seek = [this](int ms) { player.seek(shown.from + ms); };
    full->setPlaying(player.playing());
    follow();
    full->open(canvas);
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
    addSection(layout, say("テンプレート", "Template"), "template")->form->addRow(templates);
    templates->settings = [this] {
        auto edit = whole.edit; // its look is behind the pictures in the list
        edit.shorts = settings;
        return edit;
    };
    templates->chosen = [this](const Edit &edit, const Templates::Look &) {
        settings = edit.shorts;
        canvas->dress();
        showSettings();
    };
    templates->kept = [this](const QString &key) {
        settings.origin = key;
        showSettings();
    };
    templates->reset = [this] {
        settings = usual();
        showSettings();
    };
    templates->setResetTip(
        say("Shortsの設定をまとめて初期値に戻します。文字と出力する範囲は残ります。\n"
            "1つだけ戻すときは、その設定を右クリックします。",
            "Goes back to the defaults for Shorts. The texts and the part to export stay.\nFor a "
            "single setting, right-click it."));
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
    addChoice(form, say("文字の色", "Colour"),
              {say("自動 (背景に合わせる)", "Automatic (from the background)"), say("黒", "Black"),
               say("白", "White")},
              [](Shorts &s) -> int & { return s.ink; });
    addVideo(layout);
    addDecor(layout);
    addGround(layout);
    addFinale(layout);
    form = addSection(layout, say("出力する範囲", "Part to export"), "extent")->form;
    addHighlights(form);
    form->addRow(part);
    part->changed = [this] {
        settings.extent = part->extent();
        changed(part->dragging() ? Dragging : Single);
    };
    part->released = [this] { settle(); };
    inputs.append([this] { part->set(settings.extent); });
    form = addSection(layout, say("出力", "Export"), "place")->form;
    for (const auto &[name, box, usual] : boxes.rows)
        addSetting(form, name, box, usual);
    boxes.changed = [this] { showSettings(); };
    auto where = new QLabel(say("保存先", "Save as"));
    where->setObjectName("field");
    form->addRow(where, place);
    layout->addStretch();
}

// Parts of the piece that suit a Short, to begin with.
void ShortsDialog::addHighlights(QFormLayout *form) {
    const auto parts = Highlights(data->music, data->notes, whole.scoreDuration).best();
    if (parts.isEmpty())
        return;
    auto heading = new QLabel(say("盛り上がる区間", "Lively parts"));
    heading->setObjectName("field");
    heading->setToolTip(
        say("音の多さと強さ、リハーサルマークから選んだ、15〜60秒の候補です。左ほどおすすめです。",
            "Parts of 15 to 60 seconds, found by how many notes there are, how loud they "
            "are, and the rehearsal marks. The best one is at the left."));
    form->addRow(heading);
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    for (const auto &each : parts) {
        const int from = whole.intro + each.from, to = qMin(whole.intro + each.to, whole.musicEnd());
        auto button = new QPushButton(timeText(from, false) + "〜" + timeText(to, false));
        button->setObjectName("pick");
        button->setCheckable(true);
        button->setAutoDefault(false);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        QStringList why;
        if (!each.mark.isEmpty())
            why.append(say("リハーサルマーク「%1」から始まる", "begins with the rehearsal mark “%1”")
                           .arg(each.mark));
        if (each.dense)
            why.append(say("音が多い", "many notes"));
        if (each.loud)
            why.append(say("音が強い", "loud notes"));
        if (each.rises)
            why.append(say("直前より盛り上がる", "livelier than what is before it"));
        button->setToolTip(say("%1秒", "%1 seconds").arg(qRound((to - from) / 1000.)) +
                           (why.isEmpty() ? QString() : "\n" + why.join(say("、", ", "))));
        connect(button, &QPushButton::clicked, this, [this, from, to] {
            part->pick(from, to);
            player.seek(shown.from);
            markHighlights(); // also when nothing has changed, since a click turns it off
        });
        highlights.append({button, from, to});
        row->addWidget(button, 1);
    }
    for (auto i = parts.size(); i < 3; ++i) // the others keep their width
        row->addStretch(1);
    form->addRow(row);
}

void ShortsDialog::addVideo(QVBoxLayout *layout) {
    const auto name = say("動画", "Video");
    auto form = addSection(layout, name, "video")->form;
    addPlace(form, Thumbnail::Figure, name);
    addChoice(form, say("枠", "Frame"), namesOf(rims()), [](Shorts &s) -> int & { return s.frame; });
    addNumber(form, say("角の丸み", "Round corners"), {0, 100}, 5,
              [](Shorts &s) -> int & { return s.corner; });
    addNumber(form, say("影", "Shadow"), {0, 100}, 5, [](Shorts &s) -> int & { return s.shadow; });
}

void ShortsDialog::addGround(QVBoxLayout *layout) {
    auto form = addSection(layout, say("背景", "Background"), "ground")->form;
    addChoice(form, say("種類", "Kind"),
              {say("動画を拡大", "The video, enlarged"), say("動画の背景だけ", "Only its background"),
               say("縦長のビジュアライザー", "Visualizer in full height")},
              [](Shorts &s) -> int & { return s.behind; })
        ->setToolTip(say(
            "「動画の背景だけ」にすると、楽譜や鍵盤の拡大した影が入らず、すっきりします。\n"
            "「縦長のビジュアライザー」では、画面いっぱいに音符を流し、出力する範囲で鳴る音域だけの"
            "鍵盤を大きく表示します。\n見た目は、編集画面の「ビジュアライザー」と「ピアノ」に従います。",
            "Only its background leaves out the large shades of the notes and the keys.\nThe "
            "visualizer in full height lets the notes move through the whole picture, above large "
            "keys that cover only the range of the exported part.\nIt looks as set under Visualizer "
            "and Piano in the main window."));
    score->setToolTip(say("音符の手前に、楽譜だけを細長く表示します。",
                          "Shows a strip with only the score in front of the notes."));
    connect(score, &QCheckBox::toggled, this, [this](bool on) {
        if (updating)
            return;
        settings.score = on;
        changed();
    });
    inputs.append([this] { score->setChecked(settings.score); });
    form->addRow(score);
    enlarging.append(
        addNumber(form, say("ぼかし", "Blur"), {0, 100}, 5, [](Shorts &s) -> int & { return s.blur; }));
    still.append(addNumber(form, say("濃さ", "Strength"), {0, 100}, 5,
                           [](Shorts &s) -> int & { return s.strength; }));
    still.last()->setToolTip(
        say("下げるほど透明になり、紙の色に近づきます。",
            "The lower, the more transparent it is, until only the colour of paper is left."));
    enlarging.append(
        addNumber(form, say("拡大", "Zoom"), enlarged, 5, [](Shorts &s) -> int & { return s.zoom; }));
    still.append(addNumber(form, say("明るさ", "Light"), {-Shorts::lightest, Shorts::lightest}, 2,
                           [](Shorts &s) -> int & { return s.light; }));
}

void ShortsDialog::addDecor(QVBoxLayout *layout) {
    auto form = addSection(layout, say("飾り", "Decoration"), "decor")->form;
    addChoice(form, say("種類", "Kind"), namesOf(decors()), [](Shorts &s) -> int & { return s.decor; });
    addChoice(form, say("差し色", "Accent"), namesOf(glows), [](Shorts &s) -> int & { return s.colour; })
        ->setToolTip(say(
            "飾りと枠の色です。「自動」では、動画のタイトルと同じ差し色になります。",
            "Of the decoration and the frame. Automatic takes the accent of the title of the video."));
}

// ---------------------------------------------------------------- The end card

void ShortsDialog::addFinale(QVBoxLayout *layout) {
    const auto name = say("エンドカード", "End card");
    auto form = addSection(layout, name, "finale")->form;
    const auto needed = [this](auto *widget) { // means nothing without a card
        finaleParts.append(widget);
        return widget;
    };
    finaleButton->setObjectName("menu");
    finaleButton->setAutoDefault(false);
    finaleButton->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    finaleButton->setToolTip(
        say("見本の一覧から、デザインを選びます。", "Opens a list with pictures of all designs."));
    connect(finaleButton, &QPushButton::clicked, this, [this] { openFinales(); });
    const auto nameOf = [](const Shorts &s) {
        const auto &design = finales()[s.finale.design];
        return say(design.japanese, design.inEnglish);
    };
    inputs.append([this, nameOf] { finaleButton->setText(nameOf(settings)); });
    addSetting(form, say("デザイン", "Design"), finaleButton,
               {[nameOf] { return nameOf({}); },
                [this] { return !settings.finale.on(); },
                [this] {
                    settings.finale.design = 0;
                    showSettings();
                },
                {},
                false,
                [this, nameOf] {
                    return back([](Shorts &a, Shorts &b) { a.finale.design = b.finale.design; }, nameOf);
                }});
    for (const auto &[label, member] : {std::pair{say("メッセージ", "Message"), &Finale::title},
                                        {say("ひとこと", "Request"), &Finale::subtitle}}) {
        auto input = new QLineEdit;
        const auto written = [member] { return wordsOf(Finale{}).*member; };
        const auto write = [this, member](const QString &text, Step step) {
            changeFinale(
                [&](Finale &f) {
                    f = wordsOf(f); // the other one stays as it is shown
                    f.*member = text;
                    const auto all = wordsOf(Finale{});
                    f.named = f.title != all.title || f.subtitle != all.subtitle;
                },
                step);
        };
        connect(input, &QLineEdit::textEdited, this, [this, write, input](const QString &text) {
            goOn(input);
            write(text, Typing);
        });
        inputs.append([this, input, member] {
            if (const auto text = wordsOf(settings.finale).*member; input->text() != text) {
                input->setText(text);
                input->setCursorPosition(0);
            }
        });
        addSetting(form, label, input,
                   {written, [=] { return input->text() == written(); },
                    [=] { write(written(), Single); }, say("いつもの言葉に戻す", "Use the usual words"),
                    true});
    }
    auto picture =
        needed(new CheckBox(say("本編のサムネイルを見せる", "Show the thumbnail of the video")));
    picture->setToolTip(say("「サムネイル」で作った画像を、カードの中央に置きます。",
                            "Puts the picture from the window for the thumbnail on the card."));
    connect(picture, &QCheckBox::toggled, this, [this](bool on) {
        if (!updating)
            changeFinale([on](Finale &f) { f.picture = on; });
    });
    inputs.append([this, picture] { picture->setChecked(settings.finale.picture); });
    form->addRow(picture);
    needed(addChoice(form, say("差し色", "Accent"), namesOf(glows),
                     [](Shorts &s) -> int & { return s.finale.colour; }));
    needed(addNumber(
        form, say("表示時間", "Duration"), Finale::lengths, 500,
        [](Shorts &s) -> int & { return s.finale.lasts; }, " ms"));
    auto look = needed(new QPushButton(say("試す", "Try it")));
    look->setAutoDefault(false);
    look->setToolTip(say("範囲の終わりから再生します。", "Plays from the end of the part."));
    connect(look, &QPushButton::clicked, this,
            [this] { player.playFrom(qMax(shown.from, shown.musicEnd() - 1000)); });
    form->addRow(look);
    form->addRow(hintOf(say(
        "矢印は、Shortsの画面で「関連動画」のリンクが出る左下を指します。投稿したあと、YouTube "
        "Studioの「コンテンツ」でこの動画を開き、「関連動画」に本編を設定してください。",
        "The arrow points at the lower left, where Shorts show the link to a related video. After the "
        "upload, open the Short in YouTube Studio and set the whole video as “Related video”.")));
}

// Words and the picture need a card.
void ShortsDialog::changeFinale(const std::function<void(Finale &)> &alter, Step step) {
    alter(settings.finale);
    if (!settings.finale.on())
        settings.finale.design = Finales::Centred;
    changed(step);
}

// Each picture shows a design with the texts, the background and the thumbnail of this piece.
void ShortsDialog::openFinales() {
    player.pause();
    if (!finaleList) {
        finaleList = new TileList(
            this, say("デザインの一覧", "List of designs"),
            say("見本に触れると、動きを確かめられます。", "Point at a picture to see how it moves."),
            TileList::upright, 8);
        finaleList->picked = [this](const QString &key) {
            settings.finale.design = key.toInt();
            showSettings();
            if (shown.outro > 0) // it is chosen to be seen
                player.seek(qMin(shown.to - 1, shown.musicEnd() + finaleComplete));
        };
    }
    QList<Choice> choices;
    for (int i = 0; i < finales().size(); ++i) {
        const auto &design = finales()[i];
        auto shorts = settings;
        shorts.finale.design = i;
        const auto plan = cut(whole, shorts, *data);
        auto edit = whole.edit;
        edit.shorts = shorts;
        const int from = plan.outro ? plan.musicEnd() : plan.to - 1, last = plan.to - 1 - from;
        choices.append(
            {QString::number(i), say(design.japanese, design.inEnglish),
             say(design.about, design.aboutInEnglish), say(design.group, design.groupInEnglish),
             "finale/" + data->hash.toLatin1() + data->credits.title.toUtf8() +
                 QJsonDocument(encodeEdit(edit, Gallery::home())).toJson(QJsonDocument::Compact),
             [d = data, plan, shorts, from, last](QSize picture, int ms) {
                 return pictureOf(d, plan, shorts, from + qMin(last, ms < 0 ? finaleComplete : ms),
                                  picture);
             },
             last > 0 ? last + 1 : 0});
    }
    finaleList->fill(choices);
    finaleList->mark(QString::number(settings.finale.design));
    finaleList->open(finaleButton);
}

// The last card has no texts of its own, so there only the sound can be judged.
void ShortsDialog::inspect(const Thumbnail::Spots &spots) {
    const bool known = player.pos < shown.musicEnd();
    if (inspected == settings && known <= placed)
        return;
    inspected = settings;
    placed = known;
    concerns->look([d = data, plan = shown, shorts = settings, spots] {
        return concernsOf(*d, plan, shorts, spots);
    });
}

void ShortsDialog::buildButtons(QVBoxLayout *layout) {
    concerns->go = [this](int ms) { player.seek(ms); };
    layout->addWidget(concerns);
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
    Shorts first;
    first.origin = Templates::standard;
    return restyled(settings, first);
}

Shorts ShortsDialog::written() const {
    auto result = settings;
    result.title = titleOf(*data);
    result.subtitle = data->credits.composer.isEmpty() ? data->music.composer : data->credits.composer;
    return result;
}

std::optional<Back> ShortsDialog::back(const Copy &copy, const std::function<QString(Shorts &)> &words) {
    return templates->back([&](Edit &a, Edit &b) { copy(a.shorts, b.shorts); },
                           [&](Edit &e) { return words(e.shorts); },
                           [this](const Edit &next) {
                               settings = next.shorts;
                               showSettings();
                           });
}

static QString templateIn(const QDropEvent *e) {
    const auto file = e->mimeData()->urls().value(0).toLocalFile();
    return QFileInfo(file).suffix().toLower() == Templates::sharedType ? file : QString();
}

void ShortsDialog::dragEnterEvent(QDragEnterEvent *e) {
    if (!templateIn(e).isEmpty())
        e->acceptProposedAction();
}

void ShortsDialog::dropEvent(QDropEvent *e) { templates->receive(templateIn(e)); }

// The middle of the video sticks to the quarters of the picture.
void ShortsDialog::moveThird(QPointF way, double reach) {
    const auto stop = [&](int middle, int from, double by, int whole) {
        return snapTo({{250}, {500}, {750}}, (middle + from) * 10 + by * 1000 / whole, 0, 1,
                      reach * 1000 / whole);
    };
    const auto x = stop(50, start.x, way.x(), size.width()),
               y = stop(settings.middle(), start.y, way.y(), size.height());
    settings.video.x = qBound(-100, qRound((x.at - 500) / 10.), 100);
    settings.video.y = qBound(-100, qRound(y.at / 10. - settings.middle()), 100);
    canvas->setLines(x.line, y.line);
}

void ShortsDialog::markHighlights() {
    const auto now = cut(whole, settings.extent, data->music);
    for (const auto &[button, from, to] : std::as_const(highlights))
        button->setChecked(now.from == from && now.to == to);
}

void ShortsDialog::refresh() {
    if (player.playing())
        player.pause();
    shown = cut(whole, settings, *data);
    shown.edit.fps = make().fps; // for going on by one frame
    player.pos = qBound(shown.from, player.pos, shown.to - 1);
    follow();
    part->setTail(shown.outro);
    markHighlights();
    auto first = usual();
    first.origin = settings.origin;
    templates->refresh(settings == first);
    for (auto box : enlarging)
        box->setEnabled(settings.behind == Shorts::Enlarged);
    for (auto box : still)
        box->setEnabled(!settings.tall());
    score->setVisible(settings.tall());
    for (auto widget : finaleParts)
        widget->setEnabled(settings.finale.on());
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
            inspect(spots);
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
