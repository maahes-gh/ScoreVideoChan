#include "editor.h"
#include "stage.h"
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
        drag = shownPose();
        remember();
    };
    canvas->move = [this](int x, int y) {
        if (data && pos >= plan.intro)
            changePose({drag.zoom, qBound(-100, x + drag.x, 100), qBound(-100, y + drag.y, 100)}, false);
    };
    offerUsual(canvas, {[] { return QString(); },
                        [this] { return !data || !zoom->isEnabled() || shownPose() == usualPose(); },
                        [this] { changePose(usualPose()); },
                        say("大きさと位置を初期値に戻す", "Use default size and position"), true});
    dark = settings.value("dark", true).toBool();
    applyTheme();
    follow(std::make_shared<Updates>());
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
    soundStatus->setObjectName("status");
    row->addWidget(soundStatus);
    updateButton = addButton(row, say("更新あり", "Update"), [this] {
        pause();
        about();
    });
    row->addSpacing(6);
    // Quiet ones for the files and the program, then what the work is for. The
    // video is the goal, so its button stands out and is the last.
    auto open = addButton(
        row, say("開く", "Open"), [this] { chooseScore(); },
        say("楽譜かプロジェクトを開きます。(Ctrl+O)", "Open a score or project (Ctrl+O)"));
    open->setShortcut(QKeySequence::Open);
    saveButton = addButton(
        row, say("保存", "Save"),
        [this] {
            pause();
            save();
        },
        say("編集内容をプロジェクトとして保存します。(Ctrl+S)", "Save your edits as a project (Ctrl+S)"));
    saveButton->setShortcut(QKeySequence::Save);
    auto preferences = addButton(row, say("設定", "Settings"), [this] {
        pause();
        setup();
    });
    for (auto button : {open, saveButton, preferences})
        button->setObjectName("quiet");
    row->addSpacing(6);
    thumbnailButton = addButton(
        row, say("サムネイル", "Thumbnail"), [this] { makeThumbnail(); },
        say("動画に付ける画像を作ります。", "Make a picture to go with the video"));
    exportButton = addButton(row, say("動画を書き出す", "Export video"), [this] { output(); });
    exportButton->setObjectName("goal");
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
    offerUsual(volume, {[] { return QString("100%"); }, [this] { return volume->value() == 100; },
                        [this] { volume->setValue(100); }});
    row->addWidget(volume);
    row->addSpacing(8);
    row->addWidget(stamp);
    row->addStretch();
    // The screens on the timeline, the history, the size of the timeline
    auto group = addIconGroup(row);
    splitButton = addIcon(group, "split",
                          say("段ごとに分割\nこの画面を1段ずつに分けます。",
                              "Split\nSplits this screen into single systems."),
                          [this] { splitScene(); });
    joinButton = addIcon(group, "join",
                         say("次と結合\n次の画面と1つにまとめます。4段まで表示できます。",
                             "Join next\nJoins this screen with the next one, up to 4 systems."),
                         [this] { joinScenes(); });
    autoButton = addIcon(group, "auto",
                         say("自動に戻す\n再生位置の画面で、分割、結合、「開始をずらす」の設定を取り消し"
                             "ます。\nほかの画面の設定は残ります。",
                             "Back to automatic\nTakes back the splits, joins and start offsets of the "
                             "screen at the current time.\nOther screens keep theirs."),
                         [this] { apply(automaticAround(*data, plan, plan.index(pos))); });
    group = addIconGroup(row);
    undoButton =
        addIcon(group, "undo", say("元に戻す (Ctrl+Z)", "Undo (Ctrl+Z)"), [this] { history(true); });
    setKey(undoButton, QKeySequence::Undo, this);
    redoButton =
        addIcon(group, "redo", say("やり直す (Ctrl+Y)", "Redo (Ctrl+Y)"), [this] { history(false); });
    setKey(redoButton, QKeySequence::Redo, this);
    group = addIconGroup(row);
    zoomOut =
        addIcon(group, "minus", say("タイムラインを縮小 (Ctrl+-)", "Zoom out the timeline (Ctrl+-)"),
                [this] { timeline->zoom(1 / 1.5); });
    zoomIn = addIcon(group, "plus", say("タイムラインを拡大 (Ctrl++)", "Zoom in the timeline (Ctrl++)"),
                     [this] { timeline->zoom(1.5); });
}

// In the order of the work: the look as a whole, the screens, then one by one what
// happens around them.
void Editor::buildPanel() {
    auto layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 12, 0);
    layout->setSpacing(4);
    buildTemplates();
    buildArrangement();
    buildScreen();
    buildPlacement();
    buildBackdrop();
    buildPiano();
    buildTransition();
    buildTitle();
    buildAudio();
    addSection(say("書き出し", "Export"), "export");
    fps = addChoice(say("フレームレート", "Frame rate"), {recommended("30 fps"), "60 fps"},
                    [this](int n) { change([&](Edit &e) { e.fps = n ? 60 : 30; }); });
    layout->addStretch();
}

Section *Editor::addSection(const QString &title, const QString &key) {
    auto section = new Section(title, key);
    panel->layout()->addWidget(section);
    form = section->form;
    return section;
}

void Editor::buildTemplates() {
    addSection(say("テンプレート", "Template"), "template");
    templates = new TemplateBar(Templates::Video);
    templates->settings = [this] { return edit; };
    templates->chosen = [this](const Edit &next, const Templates::Look &look) {
        applyTemplate(next, look);
    };
    templates->reset = [this] { reset(); };
    templates->setResetTip(say("この欄の設定をまとめて初期値に戻します。サムネイルは変わりません。\n"
                               "1つだけ戻すときは、その設定を右クリックします。",
                               "Sets everything in this panel back to the defaults. The thumbnail "
                               "stays.\nFor a single setting, right-click it."));
    form->addRow(templates);
}

void Editor::buildArrangement() {
    addSection(say("楽譜の配置", "Score layout"), "layout");
    count = addChoice(say("段数", "Systems"),
                      {say("自動 (1〜2段)", "Automatic (1–2)"), say("1段ずつ", "1 per screen"),
                       say("2段ずつ", "2 per screen"), say("3段ずつ", "3 per screen"),
                       say("4段ずつ", "4 per screen")},
                      [this](int n) { change([&](Edit &e) { e.count = n; }); });
    margin = addField(say("余白", "Margin"), {0, 240}, 8, " px", &Edit::margin);
    markBox->setToolTip(say("リハーサルマーク(練習記号)"
                            "のある段から新しい画面を始めます。\n段数が「自動」のときは、1段で終わる区間"
                            "が2つ続くと1つの画面にまとめます。",
                            "Starts a new screen at every system with a rehearsal mark.\nWith automatic "
                            "systems, two sections of one system each share a screen."));
    form->addRow(markBox);
    addSwitch(markBox, &Edit::markFirst);
}

// Belongs to the gold block on the timeline and has a touch of its colour.
void Editor::buildScreen() {
    here = addSection(say("この画面", "This screen"), "screen");
    here->setObjectName("here");
    here->setAttribute(Qt::WA_StyledBackground);
    here->layout()->setContentsMargins(8, 2, 8, 2);
    offset = addSpin(say("開始をずらす", "Start offset"), {-10000, 10000}, 50, " ms", [this](int n) {
        const int first = sceneFirst();
        change([&](Edit &e) {
            if (n)
                e.offsets[first] = n;
            else
                e.offsets.remove(first);
        });
        // The screen may begin after the current time now. Stay with it.
        for (int i = 0; i < plan.scenes.size() && sceneFirst() != first; ++i)
            if (plan.scenes[i].first == first)
                seek(plan.sceneStart(i));
    });
    offset->setUsual(0, say("自動", "auto"));
}

void Editor::buildPlacement() {
    addSection(say("大きさと位置", "Size and position"), "placement");
    mode = new ComboBox;
    mode->addItems(
        {say("曲全体", "Whole piece"), say("この画面", "This screen"), say("キーフレーム", "Keyframe")});
    connect(mode, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
    addSetting(say("適用先", "Apply to"), mode, {});
    auto adjust = [this](int) { changePose(shownPose()); };
    zoom = addSpin(say("倍率", "Zoom"), scoreZoom, 5, "%", adjust);
    dx = addSpin(say("横位置", "Horizontal"), {-100, 100}, 1, "%", adjust);
    dy = addSpin(say("縦位置", "Vertical"), {-100, 100}, 1, "%", adjust);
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
    motion = addField(say("移動時間", "Move time"), {0, 2000}, 50, " ms", &Edit::motion);
}

void Editor::buildBackdrop() {
    addSection(say("背景", "Background"), "backdrop");
    const QSize small(128, 72);
    QImage white(small, QImage::Format_RGB32);
    white.fill(Qt::white);
    QList<Swatch> swatches{{"paper", recommended(say("白い紙", "White paper")), white}};
    for (int i = 0; const auto &net : gradients())
        swatches.append({"mesh/" + QString::number(i++), say(net.japanese, net.inEnglish),
                         net.draw(small), net.dark ? 2 : 1});
    backdrops = new Picker(Gallery::Backgrounds, swatches);
    backdrops->picked = [this](const QString &key) { chooseBackdrop(key); };
    backdrops->removed = [this](const QString &) { forgetImages(); };
    backdrops->offer({[] { return say("白い紙", "White paper"); },
                      [this] { return edit.backdrop.blank(); }, [this] { chooseBackdrop("paper"); }});
    form->addRow(backdrops);
    blur = addField(say("ぼかし", "Blur"), {0, 100}, 5, "%",
                    [](Edit &e) -> int & { return e.backdrop.blur; });
    strength = addField(say("濃さ", "Strength"), {0, 100}, 5, "%",
                        [](Edit &e) -> int & { return e.backdrop.strength; });
    strength->setToolTip(say("下げるほど背景が紙の色に近づき、音符が読みやすくなります。",
                             "The lower, the closer the background is to plain paper, which makes the "
                             "notes easier to read."));
    noteColour = addChoice(say("音符の色", "Notes"),
                           {say("自動 (背景に合わせる)", "Automatic (from the background)"),
                            say("黒", "Black"), say("白", "White")},
                           [this](int n) { change([&](Edit &e) { e.backdrop.ink = n; }); });
}

void Editor::buildPiano() {
    addSection(say("ピアノ", "Piano"), "piano");
    pianoForm = form;
    pianoBox->setToolTip(say("画面の下に鍵盤を置き、鳴っている鍵盤を光らせます。\n"
                             "楽譜は、残りの高さに収まる大きさになります。",
                             "Puts a keyboard at the bottom, on which the keys light up as they sound.\n"
                             "The score is fitted into the remaining height."));
    form->addRow(pianoBox);
    addSwitch(pianoBox, [](Edit &e) -> bool & { return e.piano.on; });
    form->addRow(midiName);
    auto row = addRow();
    addButton(
        row, say("MIDIを選ぶ", "Choose MIDI"),
        [this] {
            pause();
            useMidi(QFileDialog::getOpenFileName(
                this, say("鍵盤で鳴らすMIDIを選ぶ", "Choose the MIDI for the keyboard"),
                settings.value("midiFolder").toString(),
                typeFilter(say("MIDIファイル", "MIDI files"), midiTypes)));
        },
        say("自分で用意したMIDIファイルに合わせて鍵盤を動かします。音声は変わりません。",
            "Moves the keys to your own MIDI file. The sound stays the same."));
    midiReset = addButton(
        row, say("楽譜に戻す", "Use the score"),
        [this] {
            change([](Edit &e) {
                e.piano.midi.clear();
                e.piano.shift = 0;
            });
        },
        say("楽譜から作ったMIDIに戻します。", "Goes back to the MIDI made from the score."));
    const auto add = [this](const QString &label, Range range, int step, const QString &unit,
                            int Piano::*member) {
        return addField(label, range, step, unit, [member](Edit &e) -> int & { return e.piano.*member; });
    };
    shift = add(say("ずらす", "Delay"), {-Piano::farthest, Piano::farthest}, 10, " ms", &Piano::shift);
    shift->setToolTip(say("増やすと鍵盤の動きが遅れ、マイナスにすると早まります。",
                          "A larger value makes the keys move later, a negative one earlier."));
    tall = add(say("高さ", "Height"), Piano::tall, 1, "%", &Piano::height);
    QStringList names;
    for (const auto &colour : glows)
        names.append(say(colour.japanese, colour.inEnglish));
    lightColour = addChoice(say("光の色", "Light"), names,
                            [this](int n) { change([&](Edit &e) { e.piano.colour = n; }); });
    barLight = add(say("光のバー", "Bar"), {0, 100}, 5, "%", &Piano::bar);
    barLight->setToolTip(say("鍵盤の上の端に沿って光る線です。", "The line of light along the keys."));
    beam = add(say("光の柱", "Beams"), {0, 100}, 5, "%", &Piano::beam);
    sparks = add(say("火花", "Sparks"), {0, 100}, 5, "%", &Piano::sparks);
    smoke = add(say("煙", "Smoke"), {0, 100}, 5, "%", &Piano::smoke);
}

void Editor::buildTransition() {
    addSection(say("トランジション", "Transition"), "transition");
    const auto plain = [](QRgb colour) {
        QImage image(128, 72, QImage::Format_RGB32);
        image.fill(colour);
        return image;
    };
    // Black changes first, so all black is a cut and an even grey is a fade.
    transitions = new Picker(Gallery::Transitions,
                             {{"cut", say("カット", "Cut"), plain(0x000000)},
                              {"fade", recommended(say("フェード", "Fade")), plain(0x808080)}});
    transitions->picked = [this](const QString &key) { chooseTransition(key); };
    transitions->removed = [this](const QString &) { forgetImages(); };
    reverseBox->setToolTip(say("画像の白い部分から先に切り替えます。",
                               "Starts with the white parts of the image instead of the black ones."));
    addSwitch(reverseBox, &Edit::reverse);
    transitions->row->addWidget(reverseBox);
    transitions->offer({[] { return say("フェード", "Fade"); },
                        [this] { return edit.fade && edit.maskPath.isEmpty(); },
                        [this] { chooseTransition("fade"); }});
    form->addRow(transitions);
    fade = addField(say("長さ", "Length"), {0, 5000}, 100, " ms", &Edit::fade);
    fade->setSpecialValueText(say("カット", "Cut"));
    fadeInBox->setToolTip(
        say("動画の始まりで、背景だけの画面からタイトルに変わるところにも使います。\n"
            "タイトルと楽譜の間には、オフにしても使います。",
            "Also used at the start of the video, from the bare background to the title.\nBetween the "
            "title and the score it is always used."));
    fadeOutBox->setToolTip(say("動画の終わりで、背景だけの画面に変わるところにも使います。",
                               "Also used at the end of the video, where only the background is left."));
    form->addRow(fadeInBox);
    form->addRow(fadeOutBox);
    addSwitch(fadeInBox, &Edit::fadeIn);
    addSwitch(fadeOutBox, &Edit::fadeOut);
    addButton(
        addRow(), say("試す", "Try it"), [this] { tryTransition(); },
        say("次のトランジションの直前から再生します。", "Plays from just before the next transition."));
}

void Editor::buildTitle() {
    addSection(say("冒頭のタイトル", "Opening title"), "title");
    intro = addField(say("表示時間", "Duration"), {0, 10000}, 100, " ms", &Edit::intro);
    titleZoom = addField(say("大きさ", "Size"), {30, 300}, 5, "%", &Edit::titleZoom);
    titleZoom->setToolTip(say("画面からはみ出す行は、収まる大きさまで拡大します。",
                              "Lines that would leave the screen only grow until they fit."));
    boundary = addField(say("切り出し位置", "Crop"), {-1, 99}, 1, "%", &Edit::boundary);
    boundary->setSpecialValueText(say("自動", "Automatic"));
}

void Editor::buildAudio() {
    addSection(say("音声", "Audio"), "audio");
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
    audioStart->setDecimals(3);
    audioStart->setRange(-600, 86400);
    audioStart->setSingleStep(.01);
    audioStart->setSuffix(say(" 秒", " s"));
    audioStart->setKeyboardTracking(false);
    audioStart->setToolTip(
        say("楽譜の演奏が始まる瞬間に鳴らす、音声ファイル内の位置です。\n増やすと音が早まりま"
            "す。マイナスにすると、音が遅れて鳴り始めます。",
            "The position in the audio file that is heard when the score starts.\nA larger "
            "value makes the sound earlier, a negative one makes it start later."));
    // Where the sound ends follows from the start and the length of the performance.
    addSetting(say("開始位置", "Start"), audioStart,
               {[] { return QString(); }, [this] { return edit.audioPath.isEmpty(); },
                [this] { replaceAudio(edit.audioPath, true); },
                say("自動で合わせる", "Align automatically"), true});
    connect(audioStart, &QDoubleSpinBox::valueChanged, this, [this](double seconds) {
        if (!updating && !edit.audioPath.isEmpty())
            change([&](Edit &e) { startAudio(e, qRound(seconds * 1000)); });
    });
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
    auto button = iconButton(shape, tip);
    row->addWidget(button);
    connect(button, &QPushButton::clicked, this, action);
    shapes[button] = shape;
    return button;
}

// Icons that belong together, with a gap before them.
QHBoxLayout *Editor::addIconGroup(QBoxLayout *row) {
    auto group = new QHBoxLayout;
    group->setSpacing(0);
    group->setContentsMargins(8, 0, 0, 0);
    row->addLayout(group);
    return group;
}

void Editor::setShape(QPushButton *button, const QString &shape) {
    shapes[button] = shape;
    ::setShape(button, shape);
}

QHBoxLayout *Editor::addRow() {
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    form->addRow(row);
    return row;
}

// The label offers to go back as well.
void Editor::addSetting(const QString &text, QWidget *input, const Usual &usual) {
    auto label = new FieldLabel(text, usual.now);
    labels.append(label);
    label->setBuddy(input);
    form->addRow(label, input);
    if (usual.set)
        for (auto widget : {static_cast<QWidget *>(label), input})
            offerUsual(widget, usual);
}

void Editor::addSwitch(QCheckBox *box, const Place<bool> &place) {
    Edit first;
    const bool usual = place(first);
    offerUsual(box, {[usual] { return usual ? say("オン", "on") : say("オフ", "off"); },
                     [=] { return box->isChecked() == usual; }, [=] { box->setChecked(usual); }});
    connect(box, &QCheckBox::toggled, this,
            [this, place](bool on) { change([&](Edit &e) { place(e) = on; }); });
}

SpinBox *Editor::addSpin(const QString &label, Range range, int step, const QString &unit,
                         std::function<void(int)> action) {
    auto box = new SpinBox(range, step, unit);
    box->setKeyboardTracking(false);
    addSetting(label, box,
               {[box] { return box->words(box->usual()); },
                [box] { return !box->isEnabled() || box->value() == box->usual(); },
                [box] { box->setValue(box->usual()); }});
    connect(box, &QSpinBox::valueChanged, this, [this, action](int n) {
        if (!updating)
            action(n);
    });
    return box;
}

SpinBox *Editor::addField(const QString &label, Range range, int step, const QString &unit,
                          const Place<int> &place) {
    auto box = addSpin(label, range, step, unit,
                       [this, place](int n) { change([&](Edit &e) { place(e) = n; }); });
    Edit first;
    box->setUsual(place(first), say("推奨", "default"));
    return box;
}

QComboBox *Editor::addChoice(const QString &label, const QStringList &items,
                             std::function<void(int)> action) {
    auto box = new ComboBox;
    box->addItems(items);
    addSetting(label, box,
               {[box] { return box->itemText(0).remove(recommended({})); },
                [box] { return box->currentIndex() == 0; }, [box] { box->setCurrentIndex(0); }});
    connect(box, &QComboBox::currentIndexChanged, this, [this, action](int n) {
        if (!updating)
            action(n);
    });
    return box;
}

// Every colour has one meaning. Gold marks what to look at first and nothing else:
// filled for the button that finishes the work and for the screen that is playing,
// as text for the headings that lead through the settings, and as a small dot for
// what was changed. Slate is for confirming and for what is chosen. Text, lines
// and everything else have the ink, weaker the less they matter.
void Editor::applyTheme() {
    const QColor base(dark ? "#0c0c10" : "#ffffff"), surface(dark ? "#1b1b21" : "#ffffff");
    const QColor ink(dark ? "#f4f2ee" : "#171717"), second(dark ? "#b7b6bb" : "#53535b");
    const QColor muted(dark ? "#8d8d96" : "#74747b"), chosen(dark ? "#34384a" : "#dde1ec");
    const QColor gold(dark ? "#d4b483" : "#dfb766"), sign(dark ? "#d9bd90" : "#85622a");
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
    colors.setColor(QPalette::Highlight, chosen);
    colors.setColor(QPalette::HighlightedText, ink);
    colors.setColor(QPalette::Accent, gold);
    colors.setColor(QPalette::Link, sign); // gold for text and small marks
    QApplication::setPalette(colors);
    QFont font("Yu Gothic UI");
    font.setPixelSize(12);
    QApplication::setFont(font);
    auto style = QString(R"(
        QPushButton, QAbstractSpinBox, QComboBox, QLineEdit {
            background: @fill; color: @ink; border: 1px solid @line; border-radius: 6px;
            padding: 6px 9px; selection-background-color: @chosen; selection-color: @ink;
        }
        QComboBox { padding-right: 26px; combobox-popup: 0; }
        QComboBox::drop-down { width: 26px; border: none; }
        QComboBox::down-arrow { image: none; }
        QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 24px; border: none;
            background: transparent; }
        QAbstractSpinBox::up-arrow, QAbstractSpinBox::down-arrow { image: none; }
        QComboBox QAbstractItemView { background: @surface; color: @ink; border: 1px solid @line;
            outline: none; selection-background-color: @chosen; selection-color: @ink; }
        QComboBox QAbstractItemView::item { min-height: 28px; }
        QComboBox QAbstractItemView::item:selected { background: @chosen; color: @ink; }
        QPushButton:enabled:hover, QComboBox:enabled:hover { border-color: @muted; background: @hover; }
        QPushButton:pressed { background: @line; }
        QPushButton:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { color: @muted;
            background: transparent; }
        QPushButton:focus, QComboBox:focus, QAbstractSpinBox:focus, QLineEdit:focus {
            border-color: @ink; }
        QPushButton#primary, QPushButton#goal { font-weight: bold; padding: 6px 14px; }
        QPushButton#primary:enabled { background: @chosen; border-color: @chosen; }
        QPushButton#primary:enabled:hover { border-color: @second; }
        QPushButton#primary:enabled:focus { border-color: @ink; }
        QPushButton#goal:enabled { background: @gold; color: #19140e; border-color: @gold; }
        QPushButton#goal:enabled:hover { background: @bright; border-color: @bright; }
        QPushButton#goal:enabled:focus { border: 2px solid @ink; padding: 5px 13px; }
        QPushButton#quiet { background: transparent; border-color: transparent; color: @second; }
        QPushButton#quiet:enabled:hover { background: @hover; color: @ink; }
        QPushButton#quiet:focus { border-color: @ink; }
        QPushButton#quiet:disabled { color: @muted; }
        QDialog QPushButton { min-width: 64px; }
        QPushButton#icon { background: transparent; border-color: transparent; padding: 6px;
            min-width: 0; }
        QPushButton#icon:enabled:hover { background: @hover; }
        QPushButton#icon:focus { border-color: @ink; }
        QPushButton#icon:checked { background: @chosen; }
        QPushButton#play { padding: 6px; }
        QPushButton#play:enabled { background: @chosen; border-color: @chosen; }
        QPushButton#play:enabled:hover { border-color: @second; }
        QPushButton#play:focus { border-color: @ink; }
        QPushButton#menu::menu-indicator { image: none; }
        QFrame#templates { background: @surface; border: 1px solid @line; }
        QMenu { background: @surface; color: @ink; border: 1px solid @line; padding: 5px; }
        QMenu::item { padding: 6px 28px 6px 30px; border-radius: 4px; }
        QMenu::item:selected { background: @chosen; }
        QMenu::item:disabled { color: @muted; background: transparent; }
        QMenu::separator { height: 1px; background: @line; margin: 5px 8px; }
        QProgressBar { background: @fill; border: 1px solid @line; border-radius: 6px;
            text-align: center; }
        QProgressBar::chunk { background: @chosen; border-radius: 5px; }
        QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: @line; }
        QSlider::sub-page:horizontal { height: 4px; border-radius: 2px; background: @muted; }
        QSlider::handle:horizontal { width: 8px; margin: -4px 0; border-radius: 6px; background: @ink;
            border: 2px solid @ink; }
        QSlider::handle:horizontal:focus { border-color: @muted; }
        QSlider::sub-page:horizontal:disabled { background: @line; }
        QSlider::handle:horizontal:disabled { background: @muted; border-color: @muted; }
        QLabel#heading { font-weight: bold; font-size: 15px; padding-top: 10px; color: @sign;
            qproperty-indent: 0; }
        QPushButton#section { font-weight: bold; font-size: 15px; background: transparent; border: none;
            padding: 0; }
        QWidget#here { background: @tint; border-radius: 8px; }
        QLabel#title { font-weight: bold; font-size: 20px; }
        QLabel#field, QLabel#status { color: @second; }
        QLabel#hint { color: @muted; background: transparent; }
        QCheckBox { spacing: 8px; }
        QCheckBox::indicator { width: 18px; height: 18px; }
        QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: transparent;
            border: none; }
        QToolTip { background: @surface; color: @ink; border: 1px solid @line; padding: 4px; }
        QScrollBar:vertical { background: transparent; width: 7px; }
        QScrollBar::handle:vertical { background: rgba(145,145,160,80); border-radius: 3px;
            min-height: 30px; }
        QScrollBar:horizontal { background: transparent; height: 11px; }
        QScrollBar::handle:horizontal { background: rgba(145,145,160,110); border-radius: 4px;
            min-width: 40px; margin: 1px 0; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    )");
    for (const auto &[token, value] :
         {std::pair{"@fill", QString(dark ? "rgba(255,255,255,12)" : "rgba(0,0,22,9)")},
          {"@hover", dark ? "rgba(255,255,255,26)" : "rgba(0,0,22,20)"},
          {"@line", dark ? "rgba(255,255,255,40)" : "rgba(0,0,32,44)"},
          {"@base", base.name()},
          {"@surface", surface.name()},
          {"@ink", ink.name()},
          {"@second", second.name()},
          {"@muted", muted.name()},
          {"@chosen", chosen.name()},
          {"@gold", gold.name()},
          {"@bright", gold.lighter(110).name()},
          {"@sign", sign.name()},
          {"@tint", dark ? "rgba(212,180,131,24)" : "rgba(223,183,102,46)"}})
        style.replace(token, value);
    qApp->setStyleSheet(style);
    FieldLabel::align(panel);
    QFont mark("Segoe UI", 18, QFont::Bold);
    mark.setLetterSpacing(QFont::AbsoluteSpacing, -.8);
    wordmark->ensurePolished(); // the style sheet would take the font away afterwards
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
        const auto type = QFileInfo(file).suffix().toLower();
        if (data && audioTypes.contains(type))
            replaceAudio(file, false);
        else if (data && midiTypes.contains(type))
            useMidi(file);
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
    // The boundaries on the timeline can be dragged while Ctrl is held.
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Control)
            timeline->setMovable(event->type() == QEvent::KeyPress);
    } else if (event->type() == QEvent::WindowDeactivate) {
        timeline->setMovable(false);
    }
    auto spin = qobject_cast<QAbstractSpinBox *>(widget);
    auto input = spin ? spin->findChild<QLineEdit *>() : nullptr;
    if (event->type() == QEvent::Wheel && spin) {
        event->ignore(); // Scroll the panel instead of changing the value under the pointer.
        return true;
    }
    if (isHistoryKey(event)) // for the buttons, unless a number is being typed
        return !(input && input->isModified());
    if (event->type() != QEvent::KeyPress || QApplication::activeModalWidget() ||
        QApplication::activePopupWidget())
        return false;
    // Playback keys work wherever the focus is, except while a number is being typed.
    auto e = static_cast<QKeyEvent *>(event);
    const auto modifiers = e->modifiers() & ~Qt::KeypadModifier;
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
    if (moving || edit.piano.on || plan.change(before) || plan.change(pos))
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
        const auto next = std::lower_bound(beats.begin(), beats.end(), now);
        seek(next == beats.begin() ? 0 : plan.intro + *std::prev(next));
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
    timeline->letGo();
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
    else if (mode->currentIndex() == 1 && pose == edit.base) // follows the whole piece again
        next.poses.remove(sceneFirst());
    else if (mode->currentIndex() == 1)
        next.poses[sceneFirst()] = pose;
    else
        next.keys[pos - plan.intro] = pose;
    apply(next, record);
}

Pose Editor::usualPose() const {
    const int target = mode->currentIndex();
    return target == 0 ? Pose{} : target == 1 ? edit.base : edit.poses.value(sceneFirst(), edit.base);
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

// A pattern needs more time than a fade.
static int usualFade(bool image) { return image ? 600 : Edit{}.fade; }

// Takes "cut", "fade" or the path of an image.
void Editor::chooseTransition(const QString &key) {
    const bool image = key != "cut" && key != "fade";
    // A length that was set by hand stays.
    const int usual = usualFade(image), before = usualFade(!edit.maskPath.isEmpty());
    change([&](Edit &e) {
        e.maskPath = image ? key : QString();
        if (key == "cut")
            e.fade = 0;
        else if (!e.fade || e.fade == before)
            e.fade = usual;
    });
}

// Takes "paper", "mesh/" with an index in gradients() or the path of an image.
void Editor::chooseBackdrop(const QString &key) {
    change([&](Edit &e) {
        const bool mesh = key.startsWith("mesh/");
        e.backdrop.mesh = mesh ? key.mid(5).toInt() : Backdrop::paper;
        e.backdrop.picture = mesh || key == "paper" ? QString() : key;
    });
}

// An image may have been deleted. No step back may lead to it.
void Editor::forgetImages() {
    const auto forget = [](Edit &e) {
        for (auto file : {&e.maskPath, &e.backdrop.picture, &e.cover.picture})
            if (!QFileInfo::exists(*file))
                file->clear();
    };
    std::ranges::for_each(undo, forget);
    std::ranges::for_each(redo, forget);
    auto next = edit;
    forget(next);
    apply(next, false);
}

Edit Editor::unedited() const {
    Edit result;
    result.cover = edit.cover;
    return result;
}

void Editor::reset() {
    const auto all = unedited(), look = restyled(edit, {});
    if (look == all) { // nothing but settings, and they can be brought back
        apply(all);
        return;
    }
    QMessageBox box(
        QMessageBox::Question, say("すべて初期値に戻す", "All defaults"),
        say("どこまで初期値に戻しますか?\n\n"
            "「設定だけ」は、分割と結合、「開始をずらす」、画面ごとの大きさと位置、キーフレーム、"
            "タイトルの切り出し位置、差し替えた音声、選んだMIDIを残します。\n「すべて」は、これらも元に戻"
            "します。"
            "\n\nどちらもサムネイルの設定は変わりません。",
            "How much should go back to the first values?\n\nSettings only keeps the splits, joins, "
            "start offsets, sizes and positions of single screens, keyframes, the crop of the title, "
            "replaced audio and a chosen MIDI file.\nEverything takes these back as well.\n\nThe "
            "thumbnail stays in "
            "both cases."),
        QMessageBox::NoButton, this);
    auto some = box.addButton(say("設定だけ", "Settings only"), QMessageBox::ActionRole);
    auto every = box.addButton(say("すべて", "Everything"), QMessageBox::ActionRole);
    some->setEnabled(!(look == edit));
    showBox(box, box.addButton(say("キャンセル", "Cancel"), QMessageBox::RejectRole));
    if (box.clickedButton() == some)
        apply(look);
    else if (box.clickedButton() == every)
        apply(all);
}

void Editor::tryTransition() {
    // The ways into each screen, then the way out of the last one.
    const int first = plan.intro > 0 ? 0 : 1;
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
        here->setTitle(say("この画面", "This screen"));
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
    here->setTitle(i < 0 ? say("この画面 (タイトル)", "This screen (title)")
                         : say("この画面 %1 / %2 (%3)", "This screen %1 / %2 (%3)")
                               .arg(i + 1)
                               .arg(plan.scenes.size())
                               .arg(describe(plan.scenes[i])));
    refreshSound();
    refreshTransition();
    refreshBackdrop();
    refreshPiano();
    templates->refresh(unedited() == edit);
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
    splitButton->setEnabled(i >= 0 && plan.scenes[i].count > 1);
    joinButton->setEnabled(i >= 0 && i + 1 < plan.scenes.size());
    autoButton->setEnabled(!(automaticAround(*data, plan, i) == edit));
    fps->setCurrentIndex(edit.fps == 60);
    const int target = mode->currentIndex();
    const auto pose = target == 0   ? edit.base
                      : target == 1 ? edit.poses.value(first, edit.base)
                                    : edit.keys.value(pos - plan.intro, poseAt(plan, pos));
    const auto usual = usualPose();
    for (auto [box, value] : {std::pair{zoom, usual.zoom}, {dx, usual.x}, {dy, usual.y}})
        box->setUsual(value, target == 0 ? say("自動", "auto") : say("曲全体と同じ", "as the piece"));
    zoom->setValue(pose.zoom);
    dx->setValue(pose.x);
    dy->setValue(pose.y);
    for (auto box : {zoom, dx, dy})
        box->setEnabled(target == 0 || i >= 0);
    removeKey->setEnabled(edit.keys.contains(pos - plan.intro));
    updating = false;
    for (auto label : labels)
        label->check();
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
    for (QWidget *w : std::initializer_list<QWidget *>{audioStart, audioAlign, audioReset})
        w->setEnabled(custom);
    audioNote->setVisible(custom && !audioNote->text().isEmpty());
}

void Editor::refreshTransition() {
    reverseBox->setChecked(edit.reverse);
    fade->setUsual(usualFade(!edit.maskPath.isEmpty()), say("推奨", "default"));
    transitions->select(!edit.fade ? "cut" : edit.maskPath.isEmpty() ? "fade" : edit.maskPath);
    reverseBox->setEnabled(edit.fade && !edit.maskPath.isEmpty());
    fadeInBox->setChecked(edit.fadeIn);
    fadeOutBox->setChecked(edit.fadeOut);
    fadeInBox->setEnabled(edit.fade > 0);
    fadeOutBox->setEnabled(edit.fade > 0);
}

void Editor::refreshBackdrop() {
    const auto &drop = edit.backdrop;
    backdrops->select(!drop.picture.isEmpty() ? drop.picture
                      : drop.blank()          ? "paper"
                                              : "mesh/" + QString::number(drop.mesh));
    blur->setValue(drop.blur);
    strength->setValue(drop.strength);
    noteColour->setCurrentIndex(drop.ink);
    for (QWidget *w : std::initializer_list<QWidget *>{blur, strength, noteColour})
        w->setEnabled(!drop.blank());
}

void Editor::refreshPiano() {
    const auto &piano = edit.piano;
    const bool custom = !piano.midi.isEmpty();
    pianoBox->setChecked(piano.on);
    for (int row = 1; row < pianoForm->rowCount(); ++row)
        pianoForm->setRowVisible(row, piano.on);
    midiName->setText(custom ? midiName->fontMetrics().elidedText(QFileInfo(piano.midi).fileName(),
                                                                  Qt::ElideMiddle, 250)
                      : data->notes.isEmpty()
                          ? say("楽譜からMIDIを作れませんでした", "No MIDI could be made from the score")
                          : say("楽譜から作ったMIDI", "MIDI made from the score"));
    midiName->setToolTip(piano.midi);
    midiReset->setEnabled(custom);
    shift->setValue(piano.shift);
    tall->setValue(piano.height);
    lightColour->setCurrentIndex(piano.colour);
    barLight->setValue(piano.bar);
    beam->setValue(piano.beam);
    sparks->setValue(piano.sparks);
    smoke->setValue(piano.smoke);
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
