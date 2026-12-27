#include "editor.h"
#include <QtConcurrent>
#include <algorithm>

// ---------------------------------------------------------------- Window

Editor::Editor() {
    previewPool.setMaxThreadCount(1);
    previewPool.setExpiryTimeout(-1);
    setWindowTitle("ScoreVideoChan");
    resize(1280, 850);
    setMinimumHeight(620); // the layout knows the width it needs
    setAcceptDrops(true);
    setFocusPolicy(Qt::ClickFocus);
    qApp->installEventFilter(this);
    player.setAudioOutput(&audio);
    connect(&timer, &QTimer::timeout, this, &Editor::tick);
    connect(&player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, QString error) {
        pause();
        warn(say("音声を再生できません。\n", "The audio could not be played.\n") + error);
    });

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 16, 24, 8);
    layout->setSpacing(15);
    buildHeader(layout);
    auto main = new QHBoxLayout;
    main->setSpacing(24);
    layout->addLayout(main, 1);
    auto left = new QVBoxLayout;
    main->addLayout(left, 1);
    left->addWidget(canvas, 1);
    buildPlayback(left);
    scroll->setWidgetResizable(true);
    scroll->setWidget(panel);
    main->addWidget(scroll);
    buildPanel();
    layout->addWidget(timeline);
    connectTimeline();

    canvas->setCursor(Qt::PointingHandCursor); // until there is a picture
    canvas->clicked = [this] { chooseScore(); };
    canvas->resized = [this] { draw(); };
    canvas->moveBegin = [this] {
        if (!data || pos < plan.intro)
            return;
        pause();
        drag = {zoom->value(), dx->value(), dy->value()};
        remember();
    };
    canvas->move = [this](int x, int y) {
        if (data && pos >= plan.intro)
            changePose({drag.zoom, qBound(-100, x + drag.x, 100), qBound(-100, y + drag.y, 100)}, false);
    };
    dark = settings.value("dark", true).toBool();
    applyTheme();
    refresh();
    setFocus();
}

void Editor::buildHeader(QVBoxLayout *layout) {
    auto row = new QHBoxLayout;
    row->setSpacing(10);
    layout->addLayout(row);
    row->addWidget(wordmark);
    row->addSpacing(16);
    name->setMinimumWidth(20);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(name, 1);
    soundStatus->setObjectName("heading");
    row->addWidget(soundStatus);
    row->addSpacing(6);
    addButton(
        row, say("開く", "Open"), [this] { chooseScore(); },
        say("楽譜かプロジェクトを開きます。(Ctrl+O)", "Open a score or project (Ctrl+O)"))
        ->setShortcut(QKeySequence::Open);
    saveButton = addButton(
        row, say("保存", "Save"),
        [this] {
            pause();
            save();
        },
        say("編集内容をプロジェクトとして保存します。(Ctrl+S)", "Save your edits as a project (Ctrl+S)"));
    saveButton->setShortcut(QKeySequence::Save);
    addButton(row, say("設定", "Settings"), [this] {
        pause();
        setup();
    });
    thumbnailButton = addButton(
        row, say("サムネイル", "Thumbnail"), [this] { makeThumbnail(); },
        say("動画に付ける画像を作ります。", "Make a picture to go with the video"));
    exportButton = addButton(row, say("動画を書き出す", "Export video"), [this] { output(); });
    exportButton->setObjectName("primary");
}

void Editor::buildPlayback(QVBoxLayout *layout) {
    auto row = new QHBoxLayout;
    row->setSpacing(8);
    layout->addLayout(row);
    addIcon(row, "back", say("前の画面へ (←)", "Previous screen (←)"), [this] { step(-1); });
    play = addIcon(row, "play", {}, [this] { toggle(); });
    play->setObjectName("play");
    play->setIconSize(QSize(24, 24));
    play->setFixedSize(60, 40);
    addIcon(row, "next", say("次の画面へ (→)", "Next screen (→)"), [this] { step(1); });
    row->addSpacing(8);
    mute = addIcon(row, "sound", {}, [this] { volume->setValue(volume->value() ? 0 : loud); });
    volume->setAccessibleName(say("音量", "Volume"));
    volume->setValue(settings.value("volume", 100).toInt());
    connect(volume, &QSlider::valueChanged, this, [this] { updateVolume(); });
    row->addWidget(volume);
    row->addSpacing(8);
    row->addWidget(stamp);
    row->addStretch();
    undoButton =
        addIcon(row, "undo", say("元に戻す (Ctrl+Z)", "Undo (Ctrl+Z)"), [this] { history(true); });
    undoButton->setShortcut(QKeySequence::Undo);
    redoButton =
        addIcon(row, "redo", say("やり直す (Ctrl+Y)", "Redo (Ctrl+Y)"), [this] { history(false); });
    redoButton->setShortcut(QKeySequence::Redo);
    row->addSpacing(12);
    zoomOut = addIcon(row, "minus", say("タイムラインを縮小 (Ctrl+-)", "Zoom out the timeline (Ctrl+-)"),
                      [this] { timeline->zoom(1 / 1.5); });
    zoomIn = addIcon(row, "plus", say("タイムラインを拡大 (Ctrl++)", "Zoom in the timeline (Ctrl++)"),
                     [this] { timeline->zoom(1.5); });
}

void Editor::buildPanel() {
    form = new QFormLayout(panel);
    form->setContentsMargins(0, 0, 12, 0);
    form->setVerticalSpacing(9);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    buildArrangement();
    buildPlacement();
    buildTransition();
    buildTitle();
    buildAudio();
    addHeading(say("書き出し", "Export"));
    fps = addChoice(say("フレームレート", "Frame rate"), {"30 fps", "60 fps"},
                    [this](int n) { change([&](Edit &e) { e.fps = n ? 60 : 30; }); });
}

void Editor::buildArrangement() {
    section->setObjectName("heading");
    form->addRow(section);
    count = addChoice(say("段数", "Systems"),
                      {say("自動 (1〜2段)", "Automatic (1–2)"), say("1段ずつ", "1 per screen"),
                       say("2段ずつ", "2 per screen"), say("3段ずつ", "3 per screen"),
                       say("4段ずつ", "4 per screen")},
                      [this](int n) { change([&](Edit &e) { e.count = n; }); });
    markBox->setToolTip(say("リハーサルマーク(練習記号)"
                            "のある段から新しい画面を始めます。\n段数が「自動」のときは、1段で終わる区間"
                            "が2つ続くと1つの画面にまとめます。",
                            "Starts a new screen at every system with a rehearsal mark.\nWith automatic "
                            "systems, two sections of one system each share a screen."));
    form->addRow(markBox);
    connect(markBox, &QCheckBox::toggled, this,
            [this](bool on) { change([&](Edit &e) { e.markFirst = on; }); });
    auto row = addRow();
    addButton(
        row, say("段ごとに分割", "Split"), [this] { splitScene(); },
        say("この画面を1段ずつに分けます。", "Splits this screen into single systems."));
    addButton(
        row, say("次と結合", "Join next"), [this] { joinScenes(); },
        say("次の画面と1つにまとめます。4段まで表示できます。",
            "Joins this screen with the next one, up to 4 systems."));
    autoButton = addButton(
        row, say("自動に戻す", "Reset"), [this] { apply(automaticAround(*data, plan, plan.index(pos))); },
        say("再生位置の画面で、分割、結合、「開始をずらす」の設定を取り消します。\nほかの画面の設定は残り"
            "ます。",
            "Takes back the splits, joins and start offsets of the screen at the current time.\nOther "
            "screens keep theirs."));
    margin = addField(say("余白", "Margin"), 0, 240, 8, " px", &Edit::margin);
    offset = addSpin(say("開始をずらす", "Start offset"), -10000, 10000, 50, " ms", [this](int n) {
        change([&](Edit &e) {
            if (n)
                e.offsets[sceneFirst()] = n;
            else
                e.offsets.remove(sceneFirst());
        });
    });
}

void Editor::buildPlacement() {
    addHeading(say("大きさと位置", "Size and position"));
    mode = addChoice(
        say("適用先", "Apply to"),
        {say("曲全体", "Whole piece"), say("この画面", "This screen"), say("キーフレーム", "Keyframe")},
        [this](int) { refresh(); });
    auto adjust = [this](int) { changePose({zoom->value(), dx->value(), dy->value()}); };
    zoom = addSpin(say("倍率", "Zoom"), 50, 300, 5, "%", adjust);
    dx = addSpin(say("横位置", "Horizontal"), -100, 100, 1, "%", adjust);
    dy = addSpin(say("縦位置", "Vertical"), -100, 100, 1, "%", adjust);
    auto row = addRow();
    addButton(
        row, say("キーフレームを追加", "Add keyframe"),
        [this] {
            if (pos < plan.intro)
                return;
            mode->setCurrentIndex(2);
            changePose(poseAt(plan, pos));
        },
        say("今の再生位置に追加します。再生がここまで進むと、楽譜が指定した大きさと位置に変わります。",
            "Adds one at the current time. When playback gets here, the score moves to the size and "
            "position you set."));
    removeKey = addButton(
        row, say("削除", "Delete"),
        [this] { change([this](Edit &e) { e.keys.remove(pos - plan.intro); }); },
        say("選んでいるキーフレームを消します。タイムラインの三角の印を押すと選べます。",
            "Deletes the selected keyframe. Click a triangle on the timeline to select it."));
    motion = addField(say("移動時間", "Move time"), 0, 2000, 50, " ms", &Edit::motion);
}

void Editor::buildTransition() {
    addHeading(say("トランジション", "Transition"));
    const auto plain = [](QRgb colour) {
        QImage image(128, 72, QImage::Format_RGB32);
        image.fill(colour);
        return image;
    };
    // Black changes first, so all black is a cut and an even grey is a fade.
    transitions = new Picker(Gallery::Transitions, {{"cut", say("カット", "Cut"), plain(0x000000)},
                                                    {"fade", say("フェード", "Fade"), plain(0x808080)}});
    transitions->picked = [this](const QString &key) { chooseTransition(key); };
    transitions->removed = [this](const QString &file) { forgetMask(file); };
    reverseBox->setToolTip(say("画像の白い部分から先に切り替えます。",
                               "Starts with the white parts of the image instead of the black ones."));
    connect(reverseBox, &QCheckBox::toggled, this,
            [this](bool on) { change([&](Edit &e) { e.reverse = on; }); });
    transitions->row->addWidget(reverseBox);
    form->addRow(transitions);
    fade = addField(say("長さ", "Length"), 0, 5000, 100, " ms", &Edit::fade);
    fade->setSpecialValueText(say("カット", "Cut"));
    auto row = addRow();
    for (auto [box, member, tip] :
         {std::tuple{fadeInBox, &Edit::fadeIn,
                     say("動画の始まりと、タイトルから楽譜に変わるところにも使います。",
                         "Also used at the start of the video and between the title and the score.")},
          std::tuple{fadeOutBox, &Edit::fadeOut,
                     say("動画の終わりで、白い画面に変わるところにも使います。",
                         "Also used at the end of the video, where it turns white.")}}) {
        box->setToolTip(tip);
        row->addWidget(box);
        connect(box, &QCheckBox::toggled, this,
                [this, member](bool on) { change([&](Edit &e) { e.*member = on; }); });
    }
    addButton(
        addRow(), say("試す", "Try it"), [this] { tryTransition(); },
        say("次のトランジションの直前から再生します。", "Plays from just before the next transition."));
}

void Editor::buildTitle() {
    addHeading(say("冒頭のタイトル", "Opening title"));
    intro = addField(say("表示時間", "Duration"), 0, 10000, 100, " ms", &Edit::intro);
    titleZoom = addField(say("大きさ", "Size"), 30, 300, 5, "%", &Edit::titleZoom);
    titleZoom->setToolTip(say("画面からはみ出す行は、収まる大きさまで拡大します。",
                              "Lines that would leave the screen only grow until they fit."));
    boundary = addField(say("切り出し位置", "Crop"), -1, 99, 1, "%", &Edit::boundary);
    boundary->setSpecialValueText(say("自動", "Automatic"));
}

void Editor::buildAudio() {
    addHeading(say("音声", "Audio"));
    form->addRow(audioName);
    auto row = addRow();
    addButton(row, say("差し替える", "Replace"), [this] {
        pause();
        const auto file = QFileDialog::getOpenFileName(
            this, say("差し替える音声を選ぶ", "Choose the replacement audio"),
            settings.value("audioFolder").toString(), audioFilter());
        if (file.isEmpty())
            return;
        settings.setValue("audioFolder", QFileInfo(file).absolutePath());
        replaceAudio(file, false);
    });
    audioAlign =
        addButton(row, say("自動で合わせる", "Align"), [this] { replaceAudio(edit.audioPath, true); });
    audioReset = addButton(
        row, say("元の音声に戻す", "Restore"),
        [this] {
            change([](Edit &e) {
                e.audioPath.clear();
                e.audioStart = e.audioEnd = 0;
            });
        },
        say("楽譜から作った音声に戻します。", "Goes back to the audio made from the score."));
    audioNote->setWordWrap(true);
    form->addRow(audioNote);
    audioStart =
        addSeconds(say("開始位置", "Start"), -600,
                   say("楽譜の演奏が始まる瞬間に鳴らす、音声ファイル内の位置です。\n増やすと音が早まりま"
                       "す。マイナスにすると、音が遅れて鳴り始めます。",
                       "The position in the audio file that is heard when the score starts.\nA larger "
                       "value makes the sound earlier, a negative one makes it start later."),
                   &Edit::audioStart);
    audioEnd = addSeconds(say("終了位置", "End"), 0,
                          say("音声ファイルのこの位置で音を止めます。",
                              "The sound stops at this position in the audio file."),
                          &Edit::audioEnd);
}

void Editor::connectTimeline() {
    timeline->seek = [this](int ms) { seek(ms); };
    timeline->scrub = [this](bool begin) {
        scrubbing = begin;
        if (!begin && playing)
            run();
    };
    timeline->zoomed = [this] {
        zoomIn->setEnabled(data && timeline->canZoom(true));
        zoomOut->setEnabled(data && timeline->canZoom(false));
    };
    timeline->commit = [this](Timeline::Handle kind, int scene, int delta, bool free) {
        moveBoundary(kind, scene, delta, free);
    };
}

QPushButton *Editor::addButton(QBoxLayout *row, const QString &text, std::function<void()> action,
                               const QString &tip) {
    auto button = new QPushButton(text);
    button->setToolTip(tip);
    row->addWidget(button);
    connect(button, &QPushButton::clicked, this, action);
    return button;
}

QPushButton *Editor::addIcon(QBoxLayout *row, const QString &shape, const QString &tip,
                             std::function<void()> action) {
    auto button = addButton(row, {}, action, tip);
    button->setObjectName("icon");
    button->setIconSize(QSize(22, 22));
    button->setFixedSize(38, 38);
    button->setAccessibleName(tip);
    setShape(button, shape);
    return button;
}

void Editor::setShape(QPushButton *button, const QString &shape) {
    const auto colors = QApplication::palette();
    shapes[button] = shape;
    button->setIcon(
        lineIcon(shape, colors.color(QPalette::WindowText), colors.color(QPalette::PlaceholderText)));
}

QHBoxLayout *Editor::addRow() {
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    form->addRow(row);
    return row;
}

void Editor::addHeading(const QString &text) {
    auto label = new QLabel(text);
    label->setObjectName("heading");
    label->setContentsMargins(0, 8, 0, 0);
    form->addRow(label);
}

QSpinBox *Editor::addSpin(const QString &label, int low, int high, int step, const QString &unit,
                          std::function<void(int)> action) {
    auto box = spinBox(low, high, step, unit);
    box->setKeyboardTracking(false);
    form->addRow(label, box);
    connect(box, &QSpinBox::valueChanged, this, [this, action](int n) {
        if (!updating)
            action(n);
    });
    return box;
}

QSpinBox *Editor::addField(const QString &label, int low, int high, int step, const QString &unit,
                           int Edit::*member) {
    return addSpin(label, low, high, step, unit,
                   [this, member](int n) { change([&](Edit &e) { e.*member = n; }); });
}

QDoubleSpinBox *Editor::addSeconds(const QString &label, double low, const QString &tip,
                                   int Edit::*member) {
    auto box = new QDoubleSpinBox;
    box->setButtonSymbols(QAbstractSpinBox::PlusMinus);
    box->setDecimals(3);
    box->setRange(low, 86400);
    box->setSingleStep(.01);
    box->setSuffix(say(" 秒", " s"));
    box->setToolTip(tip);
    box->setKeyboardTracking(false);
    form->addRow(label, box);
    connect(box, &QDoubleSpinBox::valueChanged, this, [this, member](double seconds) {
        if (updating || edit.audioPath.isEmpty())
            return;
        change([&](Edit &e) {
            e.*member = qRound(seconds * 1000);
            e.audioEnd = qMax(e.audioEnd, qMax(0, e.audioStart) + 100);
        });
    });
    return box;
}

QComboBox *Editor::addChoice(const QString &label, const QStringList &items,
                             std::function<void(int)> action) {
    auto box = new ComboBox;
    box->addItems(items);
    form->addRow(label, box);
    connect(box, &QComboBox::currentIndexChanged, this, [this, action](int n) {
        if (!updating)
            action(n);
    });
    return box;
}

void Editor::applyTheme() {
    const QColor base(dark ? "#0c0c10" : "#ffffff"), surface(dark ? "#151517" : "#f7f7f8");
    const QColor ink(dark ? "#f4f2ee" : "#171717"), muted(dark ? "#8d8d96" : "#74747b");
    const QColor gold(dark ? "#d4b483" : "#806133"), onGold(dark ? "#19140e" : "#ffffff");
    QPalette colors;
    for (auto role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText}) {
        colors.setColor(role, ink);
        colors.setColor(QPalette::Disabled, role, muted);
    }
    colors.setColor(QPalette::Window, base);
    colors.setColor(QPalette::Base, surface);
    colors.setColor(QPalette::AlternateBase, base);
    colors.setColor(QPalette::Button, surface);
    colors.setColor(QPalette::ToolTipBase, surface);
    colors.setColor(QPalette::PlaceholderText, muted);
    colors.setColor(QPalette::Highlight, gold);
    colors.setColor(QPalette::HighlightedText, onGold);
    QApplication::setPalette(colors);
    QFont font("Yu Gothic UI");
    font.setPixelSize(14);
    QApplication::setFont(font);
    qApp->setStyleSheet(QString(R"(
        QPushButton, QAbstractSpinBox, QComboBox, QLineEdit {
            background: %1; color: %2; border: 1px solid %3; border-radius: 6px; padding: 6px 9px;
        }
        QComboBox { padding-right: 26px; }
        QComboBox::drop-down { width: 26px; border: none; }
        QComboBox::down-arrow { image: none; }
        QComboBox QAbstractItemView { background: %6; color: %2; selection-background-color: %4;
            selection-color: %5; }
        QComboBox QAbstractItemView::item { min-height: 28px; padding: 0 6px; }
        QPushButton:enabled:hover, QComboBox:enabled:hover { border-color: %4; background: %7; }
        QPushButton:pressed { background: %6; }
        QPushButton:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { color: %8;
            background: transparent; }
        QPushButton:focus, QComboBox:focus, QAbstractSpinBox:focus, QLineEdit:focus { border-color: %4; }
        QPushButton#primary { font-weight: bold; padding: 6px 14px; }
        QPushButton#primary:enabled { background: %4; color: %5; border-color: %4; }
        QPushButton#primary:enabled:hover, QPushButton#primary:focus { border-color: %2; }
        QDialog QPushButton { min-width: 64px; }
        QPushButton#icon { background: transparent; border-color: transparent; padding: 6px; }
        QPushButton#icon:enabled:hover { background: %7; }
        QPushButton#icon:focus { border-color: %4; }
        QPushButton#play { padding: 6px; }
        QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: %3; }
        QSlider::sub-page:horizontal { height: 4px; border-radius: 2px; background: %4; }
        QSlider::handle:horizontal { width: 12px; margin: -4px 0; border-radius: 6px; background: %2; }
        QSlider::handle:horizontal:hover, QSlider::handle:horizontal:focus { background: %4; }
        QSlider::sub-page:horizontal:disabled, QSlider::handle:horizontal:disabled { background: %8; }
        QToolButton#swatch { background: transparent; border: 2px solid transparent; border-radius: 6px;
            padding: 1px; }
        QToolButton#swatch:hover, QToolButton#swatch:focus { border-color: %3; }
        QToolButton#swatch:checked { border-color: %4; }
        QLabel#heading { color: %4; font-weight: bold; }
        QCheckBox:hover, QCheckBox:focus { color: %4; }
        QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: transparent;
            border: none; }
        QToolTip { background: %6; color: %2; border: 1px solid %3; padding: 4px; }
        QScrollBar:vertical { background: transparent; width: 7px; }
        QScrollBar::handle:vertical { background: rgba(145,145,160,80); border-radius: 3px;
            min-height: 30px; }
        QScrollBar:horizontal { background: transparent; height: 11px; }
        QScrollBar::handle:horizontal { background: rgba(145,145,160,110); border-radius: 4px;
            min-width: 40px; margin: 1px 0; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    )")
                            .arg(dark ? "rgba(255,255,255,12)" : "rgba(0,0,22,9)", ink.name(),
                                 dark ? "rgba(255,255,255,36)" : "rgba(0,0,32,34)", gold.name(),
                                 onGold.name(), surface.name(),
                                 dark ? "rgba(255,255,255,22)" : "rgba(67,42,5,20)", muted.name()));
    QFont mark("Segoe UI", 18, QFont::Bold);
    mark.setLetterSpacing(QFont::AbsoluteSpacing, -.8);
    wordmark->setFont(mark);
    wordmark->setText(QString("ScoreVideoChan<span style='color:%1'>.</span>").arg(gold.name()));
    for (auto button : shapes.keys())
        setShape(button, shapes[button]);
    updatePlay();
    updateVolume();
    update();
}

void Editor::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), palette().window());
    p.scale(width(), height());
    auto glow = [&](double x, double y, double radius, QColor color) {
        QRadialGradient gradient(x, y, radius);
        gradient.setColorAt(0, color);
        color.setAlpha(0);
        gradient.setColorAt(1, color);
        p.fillRect(QRectF(0, 0, 1, 1), gradient);
    };
    glow(.08, .04, .62, dark ? "#1a2035" : "#e2e7f6");
    glow(.94, .18, .48, dark ? "#151725" : "#edf0f7");
    glow(.19, .98, .38, dark ? "#101423" : "#edf0f7");
    glow(.81, .96, .48, dark ? "#2a2115" : "#fbecd0");
}

void Editor::closeEvent(QCloseEvent *e) {
    pause();
    if (!replaced && !leave())
        e->ignore();
}

void Editor::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls() && !busy)
        e->acceptProposedAction();
}

void Editor::dropEvent(QDropEvent *e) {
    const auto file = e->mimeData()->urls().value(0).toLocalFile();
    // Return to the program the file came from before showing any dialog.
    QTimer::singleShot(0, this, [this, file] {
        if (data && audioTypes.contains(QFileInfo(file).suffix().toLower()))
            replaceAudio(file, false);
        else
            open(file);
    });
}

bool Editor::eventFilter(QObject *target, QEvent *event) {
    auto widget = qobject_cast<QWidget *>(target);
    if (!widget || widget->window() != this)
        return false;
    if (widget == panel && event->type() == QEvent::LayoutRequest) {
        // The width of the words depends on the language and the fonts of the computer.
        const int bar = scroll->verticalScrollBar()->sizeHint().width();
        scroll->setFixedWidth(qMax(310, panel->minimumSizeHint().width() + bar));
        return false;
    }
    auto spin = qobject_cast<QAbstractSpinBox *>(widget);
    if (event->type() == QEvent::Wheel && spin) {
        event->ignore(); // Scroll the panel instead of changing the value under the pointer.
        return true;
    }
    if (event->type() != QEvent::KeyPress || QApplication::activeModalWidget() ||
        QApplication::activePopupWidget())
        return false;
    // Playback keys work wherever the focus is, except while a number is being typed.
    auto e = static_cast<QKeyEvent *>(event);
    const auto modifiers = e->modifiers() & ~Qt::KeypadModifier;
    auto input = spin ? spin->findChild<QLineEdit *>() : nullptr;
    switch (e->key()) {
    case Qt::Key_Space:
        if (modifiers)
            return false;
        if (!e->isAutoRepeat())
            toggle();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (auto button = qobject_cast<QAbstractButton *>(widget)) {
            button->click(); // Space is taken, so Enter presses the focused button.
            return true;
        }
        if (!spin)
            return false;
        spin->interpretText();
        input->setModified(false);
        setFocus();
        return true;
    case Qt::Key_Plus:
    case Qt::Key_Equal: // the same key on many keyboards
    case Qt::Key_Semicolon:
    case Qt::Key_Minus:
        if (!(modifiers & Qt::ControlModifier))
            return false;
        timeline->zoom(e->key() == Qt::Key_Minus ? 1 / 1.5 : 1.5);
        return true;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        if (input && input->isModified())
            return false;
        const int direction = e->key() == Qt::Key_Right ? 1 : -1;
        if (!modifiers)
            step(direction);
        else if (modifiers == Qt::ShiftModifier)
            stepMeasure(direction);
        else if (modifiers == Qt::ControlModifier)
            stepFrame(direction);
        else
            return false;
        return true;
    }
    default:
        return false;
    }
}

// ---------------------------------------------------------------- Playback

void Editor::silence() {
    timer.stop();
    player.pause();
    sounding = false;
}

void Editor::pause() {
    playing = false;
    silence();
    updatePlay();
}

// Continues from pos. Used by play, and after seeking while playing.
void Editor::run() {
    startPos = pos;
    sounding = false;
    clock.restart();
    syncSound();
    timer.start(16);
}

void Editor::syncSound() {
    const int want = plan.soundAt(pos);
    if (want < 0) {
        if (sounding)
            player.pause();
        sounding = false;
    } else if (!sounding && !loading()) {
        player.setPosition(want);
        player.play();
        sounding = true;
    }
}

void Editor::tick() {
    if (!playing)
        return;
    // A position set while the file is still loading is ignored, so wait for it.
    if (!sounding && plan.soundAt(pos) >= 0 && loading()) {
        startPos = pos;
        clock.restart();
        return;
    }
    int now = startPos + int(clock.elapsed());
    if (sounding && player.isPlaying() && player.position() > 0) {
        const int heard = plan.videoAt(int(player.position()));
        if (qAbs(heard - now) > 120) {
            startPos = now = heard;
            clock.restart();
        }
    }
    if (now >= plan.duration) {
        pause();
        pos = plan.duration - 1;
        refresh();
        return;
    }
    const int before = pos, scene = plan.index(pos);
    pos = qMax(0, now);
    syncSound();
    if (scene != plan.index(pos)) {
        refresh();
        return;
    }
    const bool moving = !edit.keys.empty() && poseAt(plan, pos) != poseAt(plan, before);
    if (moving || plan.change(before) || plan.change(pos))
        draw();
    timeUpdate();
}

void Editor::toggle() {
    if (!data || busy)
        return;
    if (playing) {
        pause();
        return;
    }
    if (pos >= plan.duration - 1)
        seek(0);
    playing = true;
    updatePlay();
    run();
}

void Editor::seek(int ms) {
    if (!data)
        return;
    silence();
    pos = qBound(0, ms, plan.duration - 1);
    refresh();
    if (playing && !scrubbing)
        run();
}

void Editor::step(int direction) {
    if (!data || busy)
        return;
    const int target = plan.adjacent(pos, direction);
    if (target != pos)
        seek(target);
}

void Editor::stepMeasure(int direction) {
    if (!data || busy)
        return;
    const auto &beats = data->beats;
    const int now = pos - plan.intro;
    if (direction > 0) {
        const auto next = std::upper_bound(beats.begin(), beats.end(), now);
        if (next != beats.end())
            seek(plan.intro + *next);
    } else {
        const auto here = std::lower_bound(beats.begin(), beats.end(), now);
        seek(here == beats.begin() ? 0 : plan.intro + *std::prev(here));
    }
}

void Editor::stepFrame(int direction) {
    if (data && !busy)
        seek(qRound((qRound(pos * double(edit.fps) / 1000.) + direction) * 1000. / edit.fps));
}

// ---------------------------------------------------------------- Editing

void Editor::apply(const Edit &next, bool record) {
    if (!data || busy || updating)
        return;
    if (next == edit) {
        refresh(); // the input may show a value that was not accepted
        return;
    }
    pause();
    if (record)
        remember();
    const int before = plan.intro;
    edit = next;
    plan = arrange(*data, edit);
    if (pos >= before)
        pos += plan.intro - before;
    pos = qBound(0, pos, plan.duration - 1);
    refresh();
}

void Editor::remember() {
    undo.append(edit);
    if (undo.size() > 100)
        undo.removeFirst();
    redo.clear();
}

void Editor::history(bool back) {
    auto &from = back ? undo : redo;
    if (!data || busy || from.isEmpty())
        return;
    (back ? redo : undo).append(edit);
    apply(from.takeLast(), false);
}

void Editor::changePose(Pose pose, bool record) {
    if (updating || !data)
        return;
    auto next = edit;
    if (mode->currentIndex() == 0)
        next.base = pose;
    else if (pos < plan.intro)
        return;
    else if (mode->currentIndex() == 1)
        next.poses[sceneFirst()] = pose;
    else
        next.keys[pos - plan.intro] = pose;
    apply(next, record);
}

int Editor::sceneFirst() const {
    const int i = plan.index(pos);
    return i < 0 ? 0 : plan.scenes[i].first;
}

void Editor::splitScene() {
    const int i = plan.index(pos);
    if (i < 0 || plan.scenes[i].count < 2)
        return;
    change([scene = plan.scenes[i]](Edit &e) {
        for (int k = 0; k < scene.count; ++k)
            e.groups[scene.first + k] = 1;
    });
}

void Editor::joinScenes() {
    const int i = plan.index(pos);
    if (i < 0 || i + 1 >= plan.scenes.size())
        return;
    const int first = plan.scenes[i].first, next = plan.scenes[i + 1].first;
    const int total = plan.scenes[i].count + plan.scenes[i + 1].count;
    if (total > 4) {
        warn(say("1画面に表示できるのは4段までです。", "A screen can show up to 4 systems."));
        return;
    }
    if (data->runs[next].system != data->runs[next - 1].system + 1) {
        warn(say("次の画面は楽譜の続きではないため、結合できません。",
                 "The next screen does not follow directly in the score, so they cannot be joined."));
        return;
    }
    change([=](Edit &e) {
        e.groups[first] = total;
        for (int k = 1; k < total; ++k)
            e.groups.remove(first + k);
    });
}

void Editor::moveBoundary(Timeline::Handle handle, int scene, int delta, bool free) {
    if (handle == Timeline::Handle::Intro) {
        change([=](Edit &e) { e.intro = qBound(0, e.intro + delta, 10000); });
        return;
    }
    // Whole frames, and the start of a measure when one is close by.
    int ms = qBound(0, plan.scenes[scene].ms + delta, data->duration - 1);
    ms = qMin(qRound(qRound(ms * double(edit.fps) / 1000.) * 1000. / edit.fps), data->duration - 1);
    if (!free)
        for (int beat : data->beats)
            if (timeline->pixels(qAbs(beat - ms)) < 6) {
                ms = beat;
                break;
            }
    const auto &runs = data->runs;
    const int first = plan.scenes[scene].first;
    const int low = runs[first - 1].ms + 1;
    const int high = first + 1 < runs.size() ? runs[first + 1].ms - 1 : data->duration - 1;
    change([&](Edit &e) {
        e.offsets[first] = qBound(-10000, qBound(low, ms, high) - runs[first].ms, 10000);
    });
    seek(plan.sceneStart(scene));
}

// Takes "cut", "fade" or the path of an image.
void Editor::chooseTransition(const QString &key) {
    const bool image = key != "cut" && key != "fade";
    // A pattern needs more time than a fade. A length that was set by hand stays.
    const int usual = image ? 600 : 300, before = edit.maskPath.isEmpty() ? 300 : 600;
    change([&](Edit &e) {
        e.maskPath = image ? key : QString();
        if (key == "cut")
            e.fade = 0;
        else if (!e.fade || e.fade == before)
            e.fade = usual;
    });
}

// The image was deleted. No step back may lead to it.
void Editor::forgetMask(const QString &file) {
    const auto replace = [&](Edit &e) {
        if (e.maskPath == file)
            e.maskPath.clear();
    };
    std::ranges::for_each(undo, replace);
    std::ranges::for_each(redo, replace);
    auto next = edit;
    replace(next);
    apply(next, false);
}

void Editor::tryTransition() {
    // The ways into each screen, then the way out of the last one.
    const int first = edit.fadeIn && plan.intro > 0 ? 0 : 1;
    const int last = int(plan.scenes.size()) - (edit.fadeOut && edit.fade ? 0 : 1);
    if (last < first) {
        warn(say("画面が1つしかないため、試せるトランジションがありません。",
                 "There is only one screen, so there is no transition to try."));
        return;
    }
    const int next = qBound(first, plan.index(pos) + 1, last);
    pause();
    seek((next < plan.scenes.size() ? plan.sceneStart(next) : plan.change(plan.duration - 1).start) -
         600);
    toggle();
}

// ---------------------------------------------------------------- Display

void Editor::updatePlay() {
    setShape(play, playing ? "pause" : "play");
    play->setToolTip(playing ? say("停止 (スペース)", "Stop (Space)")
                             : say("再生 (スペース)", "Play (Space)"));
    play->setAccessibleName(playing ? say("停止", "Stop") : say("再生", "Play"));
}

// The volume of this program only. The video always gets the full sound.
void Editor::updateVolume() {
    const int percent = volume->value();
    if (percent)
        loud = percent;
    // Loudness is not proportional to the amplitude.
    audio.setVolume(QAudio::convertVolume(float(percent / 100.), QAudio::LogarithmicVolumeScale,
                                          QAudio::LinearVolumeScale));
    setShape(mute, percent ? "sound" : "muted");
    const auto action = percent ? say("音を消す", "Mute") : say("音を出す", "Unmute");
    mute->setToolTip(action);
    mute->setAccessibleName(action);
    volume->setToolTip(say("再生の音量 %1%\n動画の音量は変わりません。",
                           "Playback volume %1%\nThe video is not affected.")
                           .arg(percent));
    settings.setValue("volume", percent);
}

// Shows the current state in every control.
void Editor::refresh() {
    const bool loaded = data != nullptr;
    for (QWidget *w :
         std::initializer_list<QWidget *>{panel, volume, saveButton, thumbnailButton, exportButton})
        w->setEnabled(loaded);
    for (auto button : shapes.keys())
        button->setEnabled(loaded);
    undoButton->setEnabled(!undo.isEmpty());
    redoButton->setEnabled(!redo.isEmpty());
    timeline->zoomed();
    if (!loaded) {
        section->setText(say("楽譜の配置", "Score layout"));
        soundStatus->hide();
        audioNote->hide();
        return;
    }
    updating = true;
    const auto file = QFileInfo(project.isEmpty() ? data->source : project);
    const auto title = file.fileName() + (modified() ? " *" : "");
    name->setText(title);
    name->setToolTip(file.absoluteFilePath());
    setWindowTitle(title + " - ScoreVideoChan");
    const int i = plan.index(pos), first = sceneFirst();
    section->setText(i < 0 ? say("タイトル", "Title")
                           : say("画面 %1 / %2 (%3)", "Screen %1 / %2 (%3)")
                                 .arg(i + 1)
                                 .arg(plan.scenes.size())
                                 .arg(describe(plan.scenes[i])));
    refreshSound();
    refreshTransition();
    titleZoom->setValue(edit.titleZoom);
    intro->setValue(edit.intro);
    boundary->setValue(edit.boundary);
    margin->setValue(edit.margin);
    count->setCurrentIndex(edit.count);
    markBox->setChecked(edit.markFirst);
    fade->setValue(edit.fade);
    motion->setValue(edit.motion);
    offset->setValue(edit.offsets.value(first));
    offset->setEnabled(i > 0);
    autoButton->setEnabled(!(automaticAround(*data, plan, i) == edit));
    fps->setCurrentIndex(edit.fps == 60);
    const int target = mode->currentIndex();
    const auto pose = target == 0   ? edit.base
                      : target == 1 ? edit.poses.value(first, edit.base)
                                    : edit.keys.value(pos - plan.intro, poseAt(plan, pos));
    zoom->setValue(pose.zoom);
    dx->setValue(pose.x);
    dy->setValue(pose.y);
    for (auto box : {zoom, dx, dy})
        box->setEnabled(target == 0 || i >= 0);
    removeKey->setEnabled(edit.keys.contains(pos - plan.intro));
    updating = false;
    timeUpdate();
    draw();
}

void Editor::refreshSound() {
    const bool custom = !edit.audioPath.isEmpty();
    const auto sound = custom ? data->sounds.value(edit.audioPath) : data->audio;
    if (sound != soundFile) {
        soundFile = sound;
        player.setSource(QUrl::fromLocalFile(sound));
    }
    soundStatus->setVisible(custom || data->basicAudio);
    soundStatus->setText(custom ? say("差し替えた音声", "Replaced audio")
                                : say("標準音源", "Standard sounds"));
    soundStatus->setToolTip(
        custom ? edit.audioPath
               : say("MuseScore Basicで音声を作りました。元の楽譜と音色が違う場合があります。",
                     "The audio was made with MuseScore Basic. It may sound different from the score."));
    audioName->setText(custom ? audioName->fontMetrics().elidedText(QFileInfo(edit.audioPath).fileName(),
                                                                    Qt::ElideMiddle, 250)
                              : say("楽譜から作った音声", "Audio made from the score"));
    audioName->setToolTip(edit.audioPath);
    audioStart->setValue(edit.audioStart / 1000.);
    audioEnd->setValue(edit.audioEnd / 1000.);
    for (QWidget *w : std::initializer_list<QWidget *>{audioStart, audioEnd, audioAlign, audioReset})
        w->setEnabled(custom);
    audioNote->setVisible(custom && !audioNote->text().isEmpty());
}

void Editor::refreshTransition() {
    reverseBox->setChecked(edit.reverse);
    transitions->select(!edit.fade ? "cut" : edit.maskPath.isEmpty() ? "fade" : edit.maskPath);
    reverseBox->setEnabled(edit.fade && !edit.maskPath.isEmpty());
    fadeInBox->setChecked(edit.fadeIn);
    fadeOutBox->setChecked(edit.fadeOut);
    fadeInBox->setEnabled(edit.fade > 0);
    fadeOutBox->setEnabled(edit.fade > 0);
}

void Editor::timeUpdate() {
    timeline->setPos(pos);
    stamp->setText(timeText(pos) + "  /  " + timeText(plan.duration));
}

// Draws one frame at a time in the background. Requests made meanwhile are
// combined into a single one for the latest position.
void Editor::draw() {
    if (!data)
        return;
    if (painting) {
        again = true;
        return;
    }
    painting = true;
    using Result = QPair<QImage, QString>;
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, d = data] {
        const auto [image, error] = watcher->result();
        watcher->deleteLater();
        painting = false;
        if (d == data) {
            if (!error.isEmpty()) {
                pause();
                again = false;
                warn(error);
                return;
            }
            canvas->show(image);
        }
        if (std::exchange(again, false))
            draw();
    });
    auto shown = plan;
    // The video starts blank. Before playing, show the title that is coming.
    if (!playing && pos == 0)
        shown.edit.fadeIn = false;
    // A keyframe is where a move begins. While editing one, show where it ends.
    if (!playing && edit.keys.contains(pos - plan.intro))
        shown.edit.motion = 0;
    const auto work = [d = data, p = shown, t = pos, width = canvas->pixelWidth()]() -> Result {
        try {
            thread_local std::weak_ptr<Assets> last;
            thread_local std::unique_ptr<Renderer> renderer;
            if (last.lock() != d) {
                renderer = std::make_unique<Renderer>(*d);
                last = d;
            }
            return {renderer->frame(p, t, width), {}};
        } catch (const QString &error) {
            return {{}, error};
        }
    };
    watcher->setFuture(QtConcurrent::run(&previewPool, work));
}
