// The settings beside the preview: one page for each part of the video.
#include "editor.h"
#include "exportdialog.h"
#include "passage.h"
#include "opening.h"
#include "stage.h"
#include <algorithm>

// A frame of the video in the size of a small picture, on any thread.
static QImage pictureOf(const Data &data, const Plan &plan, int ms, QSize size) {
    try {
        thread_local std::weak_ptr<Assets> last;
        thread_local std::unique_ptr<Renderer> renderer;
        if (last.lock() != data) {
            renderer = std::make_unique<Renderer>(*data);
            last = data;
        }
        return renderer->frame(plan, ms, 480)
            .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    } catch (const QString &) { // the preview tells what is wrong
        return {};
    }
}

// ---------------------------------------------------------------- Pages

// The look as a whole stays in sight. Below it one page for each part of the video.
void Editor::buildPanel() {
    auto top = new QVBoxLayout(head);
    top->setContentsMargins(0, 0, 12, 0);
    top->setSpacing(4);
    column = top;
    buildTemplates();
    auto strip = new QWidget;
    strip->setObjectName("tabs");
    strip->setAttribute(Qt::WA_StyledBackground);
    tabs = new QHBoxLayout(strip);
    tabs->setSpacing(1);
    tabs->setContentsMargins(3, 3, 3, 3);
    top->addWidget(strip);
    auto layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 12, 0);
    layout->setSpacing(4);
    addPage("score", say("楽譜", "Score"));
    buildArrangement();
    buildScreen();
    buildPlacement();
    addPage("title", say("タイトル", "Title"));
    buildTitle();
    addPage("backdrop", say("背景", "Background"));
    buildBackdrop();
    addPage("piano", say("ピアノ", "Piano"));
    buildPiano();
    addPage("wipe", say("トランジション", "Transition"));
    buildTransition();
    addPage("sound", say("音声", "Audio"));
    buildAudio();
    videoPage = int(pages.size());
    addPage("video", say("動画", "Video"));
    buildVideo();
    layout->addStretch();
    showPage(settings.value("page").toInt());
}

void Editor::addPage(const QString &shape, const QString &title) {
    auto tab = new Tab(shape, title);
    tabs->addWidget(tab, tab->sizeHint().width()); // wide ones need more room
    auto page = new QWidget;
    column = new QVBoxLayout(page);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    panel->layout()->addWidget(page);
    const int index = int(pages.size());
    pages.append({tab, page});
    connect(tab, &Tab::clicked, this, [this, index] { showPage(index); });
}

void Editor::showPage(int index) {
    index = qBound(0, index, int(pages.size()) - 1);
    for (int i = 0; i < pages.size(); ++i) {
        pages[i].first->setChecked(i == index);
        pages[i].second->setVisible(i == index);
    }
    settings.setValue("page", index);
    scroll->verticalScrollBar()->setValue(0);
}

void Editor::addForm() {
    form = newForm();
    form->setContentsMargins(0, 4, 0, 8);
    column->addLayout(form);
}

Section *Editor::addSection(const QString &title, const QString &key) {
    auto section = new Section(title, key);
    column->addWidget(section);
    form = section->form;
    return section;
}

void Editor::buildTemplates() {
    addForm();
    templates = new TemplateBar(Templates::Video);
    templates->settings = [this] { return edit; };
    templates->chosen = [this](const Edit &next, const Templates::Look &look) {
        applyTemplate(next, look);
    };
    templates->kept = [this](const QString &key) {
        edit.origin = key; // nothing that can be seen, so there is nothing to undo
        refresh();
    };
    templates->reset = [this] { reset(); };
    templates->setResetTip(say("この欄の設定をまとめて初期値に戻します。サムネイルは変わりません。\n"
                               "1つだけ戻すときは、その設定を右クリックします。",
                               "Sets everything in this panel back to the defaults. The thumbnail "
                               "stays.\nFor a single setting, right-click it."));
    auto label = new FieldLabel(say("テンプレート", "Template"), {});
    label->setBuddy(templates);
    form->addRow(label, templates);
}

void Editor::buildArrangement() {
    addSection(say("楽譜の配置", "Score layout"), "layout");
    count = addChoice(say("段数", "Systems"),
                      {say("自動 (1〜2段)", "Automatic (1–2)"), say("1段ずつ", "1 per screen"),
                       say("2段ずつ", "2 per screen"), say("3段ずつ", "3 per screen"),
                       say("4段ずつ", "4 per screen")},
                      &Edit::count);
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
                player.seek(plan.sceneStart(i));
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
    const auto add = [this](const QString &label, Range range, int step, int Pose::*member) {
        const auto back =
            fromTemplate([member](Edit &a, Edit &b) { a.base.*member = b.base.*member; },
                         [member](Edit &e) { return QString::number(e.base.*member) + "%"; });
        return addSpin(
            label, range, step, "%", [this](int) { changePose(shownPose()); },
            [this, back] { return mode->currentIndex() == 0 ? back() : std::nullopt; });
    };
    zoom = add(say("倍率", "Zoom"), scoreZoom, 5, &Pose::zoom);
    dx = add(say("横位置", "Horizontal"), {-100, 100}, 1, &Pose::x);
    dy = add(say("縦位置", "Vertical"), {-100, 100}, 1, &Pose::y);
    auto row = addRow();
    addButton(
        row, say("キーフレームを追加", "Add keyframe"),
        [this] {
            if (player.pos < plan.intro)
                return;
            mode->setCurrentIndex(2);
            changePose(poseAt(plan, player.pos));
        },
        say("今の再生位置に追加します。再生がここまで進むと、楽譜が指定した大きさと位置に変わります。",
            "Adds one at the current time. When playback gets here, the score moves to the size and "
            "position you set."));
    removeKey = addButton(
        row, say("削除", "Delete"),
        [this] { change([this](Edit &e) { e.keys.remove(player.pos - plan.intro); }); },
        say("選んでいるキーフレームを消します。タイムラインの三角の印を押すと選べます。",
            "Deletes the selected keyframe. Click a triangle on the timeline to select it."));
    motion = addField(say("移動時間", "Move time"), {0, 2000}, 50, " ms", &Edit::motion);
}

void Editor::buildBackdrop() {
    addForm();
    QList<Choice> choices{{"paper",
                           recommended(say("白い紙", "White paper")),
                           {},
                           say("紙", "Paper"),
                           "paper",
                           [](QSize size, int) {
                               QImage image(size, QImage::Format_RGB32);
                               image.fill(Qt::white);
                               return image;
                           },
                           0}};
    for (int group = 0; group < Gradient::groups; ++group)
        for (int i = 0; i < gradients().size(); ++i)
            if (const auto &net = gradients()[i]; net.group() == group)
                choices.append({"mesh/" + QString::number(i),
                                say(net.japanese, net.inEnglish),
                                {},
                                Gradient::nameOf(group),
                                "net/" + QByteArray::number(i),
                                [&net](QSize size, int) { return net.draw(size); },
                                0});
    backdrops = new Picker(Gallery::Backgrounds, choices);
    backdrops->picked = [this](const QString &key) { chooseBackdrop(key); };
    backdrops->removed = [this](const QString &) { forgetImages(); };
    backdrops->offer({[] { return say("白い紙", "White paper"); },
                      [this] { return edit.backdrop.blank(); },
                      [this] { chooseBackdrop("paper"); },
                      {},
                      false,
                      fromTemplate(
                          [](Edit &a, Edit &b) {
                              a.backdrop.mesh = b.backdrop.mesh;
                              a.backdrop.picture = b.backdrop.picture;
                          },
                          [](Edit &e) {
                              const auto &[mesh, picture] = std::tie(e.backdrop.mesh, e.backdrop.picture);
                              return !picture.isEmpty() ? Gallery::name(picture)
                                     : e.backdrop.blank()
                                         ? say("白い紙", "White paper")
                                         : say(gradients()[mesh].japanese, gradients()[mesh].inEnglish);
                          })});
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
                           [](Edit &e) -> int & { return e.backdrop.ink; });
    dynamicsBox->setToolTip(say("pのところで暗く、fのところで明るくなります。\n"
                                "クレッシェンドやデクレッシェンドの間は、少しずつ変わります。",
                                "Darker where the score says p and lighter where it says f.\nIt changes "
                                "little by little along a hairpin."));
    keysBox->setToolTip(
        say("転調すると、背景の色が五度圏に沿って変わります。\n近い調ほど色も近くなります。",
            "A new key turns the colours along the circle of fifths.\nRelated keys have "
            "similar colours."));
    form->addRow(dynamicsBox);
    form->addRow(keysBox);
    addSwitch(dynamicsBox, [](Edit &e) -> bool & { return e.backdrop.dynamics; });
    addSwitch(keysBox, [](Edit &e) -> bool & { return e.backdrop.keys; });
    sway = addField(say("変化の強さ", "Change"), {0, 100}, 5, "%",
                    [](Edit &e) -> int & { return e.backdrop.sway; });
    musicNote->setObjectName("hint");
    musicNote->setWordWrap(true);
    form->addRow(musicNote);
}

void Editor::buildPiano() {
    addForm();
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
            player.pause();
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
    lightColour =
        addChoice(say("光の色", "Light"), names, [](Edit &e) -> int & { return e.piano.colour; });
    barLight = add(say("光のバー", "Bar"), {0, 100}, 5, "%", &Piano::bar);
    barLight->setToolTip(say("鍵盤の上の端に沿って光る線です。", "The line of light along the keys."));
    beam = add(say("光の柱", "Beams"), {0, 100}, 5, "%", &Piano::beam);
    sparks = add(say("火花", "Sparks"), {0, 100}, 5, "%", &Piano::sparks);
    smoke = add(say("煙", "Smoke"), {0, 100}, 5, "%", &Piano::smoke);
    tallerBox->setToolTip(say("強い音ほど、光の柱と火花が高く上がります。",
                              "The louder a note, the higher its beam and its sparks."));
    brighterBox->setToolTip(
        say("強い音ほど、光が明るくなります。", "The louder a note, the brighter its light."));
    form->addRow(tallerBox);
    form->addRow(brighterBox);
    addSwitch(tallerBox, [](Edit &e) -> bool & { return e.piano.taller; });
    addSwitch(brighterBox, [](Edit &e) -> bool & { return e.piano.brighter; });
    lightKeysBox->setToolTip(say(
        "転調すると、鍵盤の光の色が五度圏に沿って変わります。\n「背景」の「調で色を変える」と同じ向きに"
        "変わるので、両方オンにすると色合いがそろいます。",
        "A new key turns the colour of the light along the circle of fifths.\nThe background does "
        "it in the same way, so both go together."));
    form->addRow(lightKeysBox);
    addSwitch(lightKeysBox, [](Edit &e) -> bool & { return e.piano.keys; });
    lightNote->setObjectName("hint");
    lightNote->setWordWrap(true);
    form->addRow(lightNote);
}

void Editor::buildTransition() {
    addForm();
    QList<Choice> choices;
    const auto add = [&](const QString &key, const QString &name, const QString &about, int length,
                         int travel) {
        Edit look;
        look.fade = length;
        look.travel = travel;
        choices.append({key, name, about, travel ? say("動く", "On the move") : say("基本", "Basic"),
                        "passage/" + key.toUtf8(),
                        [look](QSize size, int ms) { return showPassage(look, size, ms); }, passageLoop});
    };
    add("cut", say("カット", "Cut"), say("間を置かず、一瞬で切り替えます。", "Changes at once."), 0, 0);
    add("fade", recommended(say("フェード", "Fade")),
        say("前の画面が薄くなり、次の画面が重なって現れます。",
            "The next screen appears while the old one grows pale."),
        passageLasts, 0);
    for (int i = 1; i < travels().size(); ++i) {
        const auto &way = travels()[i];
        add("travel/" + QString::number(i), say(way.japanese, way.inEnglish),
            say(way.about, way.aboutInEnglish), passageLasts, i);
    }
    transitions = new Picker(Gallery::Transitions, choices);
    transitions->picked = [this](const QString &key) { chooseTransition(key); };
    transitions->removed = [this](const QString &) { forgetImages(); };
    reverseBox->setToolTip(
        say("向きや順番を逆にします。画像を使うものは、白い部分から先に切り替わります。",
            "Turns the direction around. With an image, the white parts change "
            "first."));
    addSwitch(reverseBox, &Edit::reverse);
    transitions->row->addWidget(reverseBox);
    transitions->offer({[] { return say("フェード", "Fade"); },
                        [this] { return edit.fade && edit.maskPath.isEmpty() && !edit.travel; },
                        [this] { chooseTransition("fade"); },
                        {},
                        false,
                        fromTemplate(
                            [](Edit &a, Edit &b) {
                                a.maskPath = b.maskPath;
                                a.reverse = b.reverse;
                                a.travel = b.travel;
                                a.fade = b.fade;
                            },
                            [](Edit &e) {
                                return !e.fade                ? say("カット", "Cut")
                                       : e.travel             ? say(travels()[e.travel].japanese,
                                                                    travels()[e.travel].inEnglish)
                                       : e.maskPath.isEmpty() ? say("フェード", "Fade")
                                                              : Gallery::name(e.maskPath);
                            })});
    form->addRow(transitions);
    fade = addField(say("長さ", "Length"), {0, 5000}, 100, " ms", &Edit::fade);
    fade->setSpecialValueText(say("カット", "Cut"));
    pace = addChoice(say("緩急", "Pace"),
                     {say("メリハリ", "Lively"), say("なめらか", "Gentle"), say("一定", "Steady")},
                     [](Edit &e) -> int & { return e.pace; });
    pace->setToolTip(say("メリハリ: ため、一気に進み、ゆっくり止まります。\n"
                         "なめらか: 静かに動き始め、静かに止まります。\n一定: 同じ速さで進みます。",
                         "Lively: holds back, rushes across and settles.\nGentle: starts and ends "
                         "softly.\nSteady: always the same speed."));
    sheets =
        addChoice(say("色の面", "Sheets"), {say("なし", "None"), say("1枚", "One"), say("2枚", "Two")},
                  [](Edit &e) -> int & { return e.sheets; });
    sheets->setToolTip(say("背景に近い色の面が先に通り過ぎ、そのあとに次の画面が出ます。\n"
                           "「質感」「向き」「形」「分割」と、自分で追加した画像で使えます。",
                           "Plain sheets in a colour close to the background run ahead of the next "
                           "screen.\nFor everything that goes along an image."));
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

// The title at the start of the video: a design, its motion, and what it says.
void Editor::buildTitle() {
    addForm();
    designButton->setObjectName("menu");
    designButton->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    designButton->setToolTip(say("見本の一覧から、タイトルのデザインを選びます。",
                                 "Opens a list with pictures of all designs."));
    connect(designButton, &QPushButton::clicked, this, [this] { openDesigns(); });
    const auto nameOf = [](Edit &e) {
        const auto &design = designs()[e.opening.design];
        return say(design.japanese, design.inEnglish);
    };
    addSetting(say("デザイン", "Design"), designButton,
               {[nameOf] {
                    Edit first;
                    return nameOf(first);
                },
                [this] { return edit.opening.design == Opening{}.design; },
                [this] { change([](Edit &e) { e.opening.design = Opening{}.design; }); },
                {},
                false,
                fromTemplate([](Edit &a, Edit &b) { a.opening.design = b.opening.design; }, nameOf)});
    QStringList names;
    for (const auto &each : motions())
        names.append(say(each.japanese, each.inEnglish));
    titleMotion =
        addChoice(say("動き", "Motion"), names, [](Edit &e) -> int & { return e.opening.motion; });
    auto row = addRow();
    addButton(
        row, say("試す", "Try it"),
        [this] {
            player.pause();
            player.seek(0);
            player.toggle();
        },
        say("動画の最初から再生します。", "Plays from the beginning of the video."));
    titleNote->setObjectName("hint");
    titleNote->setWordWrap(true);
    titleNote->setText(
        say("楽譜に印刷されたタイトルをそのまま大きく表示しています。文字、動き、アイコンを変"
            "えると、デザインが「センター」に切り替わります。",
            "This is the title as it is printed in the score. Changing the texts, the "
            "motion or the icon takes the design “Centre”."));
    form->addRow(titleNote);
    buildWords();
    addSection(say("見た目と長さ", "Look and length"), "title-look");
    QStringList colours;
    for (const auto &colour : glows)
        colours.append(say(colour.japanese, colour.inEnglish));
    titleColour =
        addChoice(say("差し色", "Accent"), colours, [](Edit &e) -> int & { return e.opening.colour; });
    titleJapanese = addFont(say("日本語", "Japanese"), QFontDatabase::Japanese, &Opening::japanese);
    titleLatin = addFont(say("英数字", "Latin"), QFontDatabase::Latin, &Opening::latin);
    titleZoom = addField(say("大きさ", "Size"), {30, 300}, 5, "%", &Edit::titleZoom);
    titleZoom->setToolTip(say("画面からはみ出す行は、収まる大きさまで拡大します。",
                              "Lines that would leave the screen only grow until they fit."));
    intro = addField(say("表示時間", "Duration"), {0, 10000}, 100, " ms", &Edit::intro);
    boundary = addField(say("切り出し位置", "Crop"), {-1, 99}, 1, "%", &Edit::boundary);
    boundary->setSpecialValueText(say("自動", "Automatic"));
    boundary->setToolTip(say("楽譜の1ページ目の上から何%までをタイトルとして切り出すかです。\n"
                             "デザインが「楽譜のまま」のときに使います。",
                             "How much of the first page is the title, from the top.\nOnly for the "
                             "design “As in the score”."));
}

void Editor::buildWords() {
    addSection(say("文字", "Texts"), "title-words");
    addWords(say("曲名", "Title"), titleText, &Opening::title);
    addWords(say("副題", "Subtitle"), subtitleText, &Opening::subtitle);
    addWords(say("クレジット", "Credits"), creditText, &Opening::credit);
    addSection(say("制作者", "Maker"), "title-maker");
    makerText->setPlaceholderText(say("チャンネル名など", "Such as the name of your channel"));
    makerText->setToolTip(say("動画を作った人の名前です。次に開く楽譜でも使います。",
                              "Who made the video. It is kept for the next scores."));
    connect(makerText, &QLineEdit::textEdited, this, [this](const QString &text) {
        changeOpening([&](Opening &o) { o.maker = text; }, makerText);
        settings.setValue("maker", text);
    });
    addSetting(say("名前", "Name"), makerText, {});
    auto files = new QWidget;
    auto row = new QHBoxLayout(files);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    iconChoice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    iconChoice->setToolTip(
        say("正方形に近い画像が向いています。この画面を開いて画像をドロップしても選べます。",
            "A square image works best. You can also drop one while this page is open."));
    connect(iconChoice, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getOpenFileName(
            this, say("アイコンにする画像を選ぶ", "Choose an image for the icon"),
            settings.value("iconFolder").toString(), imageFilter());
        if (!file.isEmpty())
            chooseIcon(file);
    });
    row->addWidget(iconChoice, 1);
    iconRemove->setText(say("外す", "Remove"));
    iconRemove->setObjectName("quiet");
    connect(iconRemove, &QPushButton::clicked, this, [this] { chooseIcon({}); });
    row->addWidget(iconRemove);
    addSetting(say("アイコン", "Icon"), files, {});
    iconShape = addChoice(say("アイコンの形", "Icon shape"),
                          {say("丸", "Circle"), say("角丸", "Rounded"), say("四角", "Square")},
                          [](Edit &e) -> int & { return e.opening.shape; });
    connect(iconShape, &QComboBox::currentIndexChanged, this, [this](int shape) {
        if (!updating)
            settings.setValue("makerShape", shape);
    });
}

void Editor::buildAudio() {
    addForm();
    form->addRow(audioName);
    soundNote->setObjectName("hint");
    soundNote->setWordWrap(true);
    form->addRow(soundNote);
    auto row = addRow();
    addButton(row, say("差し替える", "Replace"), [this] {
        player.pause();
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
        say("曲が始まる瞬間に鳴らす、音声ファイル内の位置です。\n増やすと音が早まりま"
            "す。マイナスにすると、音が遅れて鳴り始めます。",
            "The position in the audio file that is heard when the score starts.\nA larger "
            "value makes the sound earlier, a negative one makes it start later."));
    // Where the sound ends follows from the start and the length of the piece.
    addSetting(say("開始位置", "Start"), audioStart,
               {[] { return QString(); }, [this] { return edit.audioPath.isEmpty(); },
                [this] { replaceAudio(edit.audioPath, true); },
                say("自動で合わせる", "Align automatically"), true});
    connect(audioStart, &QDoubleSpinBox::valueChanged, this, [this](double seconds) {
        if (!updating && !edit.audioPath.isEmpty())
            change([&](Edit &e) { startAudio(e, qRound(seconds * 1000)); });
    });
}

// What the export needs to know, beside the preview.
void Editor::buildVideo() {
    addForm();
    rate = rateBox(edit.fps);
    connect(rate, &QComboBox::activated, this, [this](int n) {
        settings.setValue("fps", n ? 60 : 30);
        change([n](Edit &e) { e.fps = n ? 60 : 30; });
    });
    addSetting(say("フレームレート", "Frame rate"), rate,
               {[] { return QString("30 fps"); }, [this] { return edit.fps == 30; }, {}});
    videoNote->setObjectName("hint");
    videoNote->setWordWrap(true);
    form->addRow(videoNote);
    addSection(say("範囲", "Range"), "range");
    rangeRow->setContentsMargins(0, 0, 0, 0);
    form->addRow(rangeRow);
    addButton(
        addRow(), say("範囲を再生", "Play the range"),
        [this] {
            player.pause();
            player.seek(timeline->part.low);
            player.toggle();
        },
        say("出力する範囲の最初から再生します。", "Plays from where the exported part begins."));
    addSection(say("保存先", "Save as"), "place");
    form->addRow(videoPlace);
    videoPlace->ask = [this](const QString &start) {
        return askVideo(say("動画の保存先", "Save video"), start);
    };
    videoPlace->changed = [this] { video = videoPlace->target(); };
    videoPlace->setToolTip(say("最初の場所は「設定」で選べます。",
                               "The folder that is offered first can be chosen in the settings."));
    exportNow = addButton(addRow(), say("通常動画を出力", "Export video"), [this] { startVideo(); });
}

// The preview shows the end that was moved.
void Editor::chooseRange(const Extent &extent, bool dragging) {
    const auto before = timeline->part;
    auto next = edit;
    next.extent = extent;
    apply(next, !(dragging && std::exchange(pulling, dragging)));
    const auto now = timeline->part;
    // The first screen is seen best after it has come in.
    if (const auto change = plan.change(now.low); now.low != before.low)
        player.seek(change ? qMin(change.start + change.length, now.high - 1) : now.low);
    else if (now.high != before.high)
        player.seek(now.high - 1);
}

// ---------------------------------------------------------------- Lines of a page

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

Editor::Offer Editor::fromTemplate(const TemplateBar::Copy &copy,
                                   const std::function<QString(Edit &)> &words) {
    return [=, this]() -> std::optional<Back> {
        return templates->back(copy, words, [this](const Edit &next) {
            apply(next);
            forgetImages(); // those of the template may be gone
        });
    };
}

void Editor::addSwitch(QCheckBox *box, const Place<bool> &place) {
    Edit first;
    const bool usual = place(first);
    const auto words = [](bool on) { return on ? say("オン", "on") : say("オフ", "off"); };
    offerUsual(box, {[=] { return words(usual); },
                     [=] { return box->isChecked() == usual; },
                     [=] { box->setChecked(usual); },
                     {},
                     false,
                     fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); },
                                  [=](Edit &e) { return words(place(e)); })});
    connect(box, &QCheckBox::toggled, this,
            [this, place](bool on) { change([&](Edit &e) { place(e) = on; }); });
}

SpinBox *Editor::addSpin(const QString &label, Range range, int step, const QString &unit,
                         std::function<void(int)> action, const Offer &other) {
    auto box = new SpinBox(range, step, unit);
    box->setKeyboardTracking(false);
    addSetting(label, box,
               {[box] { return box->words(box->usual()); },
                [box] { return !box->isEnabled() || box->value() == box->usual(); },
                [box] { box->setValue(box->usual()); },
                {},
                false,
                other});
    connect(box, &QSpinBox::valueChanged, this, [this, action](int n) {
        if (!updating)
            action(n);
    });
    return box;
}

SpinBox *Editor::addField(const QString &label, Range range, int step, const QString &unit,
                          const Place<int> &place) {
    auto box = std::make_shared<SpinBox *>();
    *box = addSpin(
        label, range, step, unit, [this, place](int n) { change([&](Edit &e) { place(e) = n; }); },
        fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); },
                     [place, box](Edit &e) { return (*box)->words(place(e)); }));
    Edit first;
    (*box)->setUsual(place(first), say("推奨", "default"));
    return *box;
}

QComboBox *Editor::addChoice(const QString &label, const QStringList &items, const Place<int> &place) {
    auto box = new ComboBox;
    box->addItems(items);
    box->letShrink();
    const auto word = [box](int n) { return box->itemText(n).remove(recommended({})); };
    addSetting(label, box,
               {[=] { return word(0); },
                [box] { return box->currentIndex() == 0; },
                [box] { box->setCurrentIndex(0); },
                {},
                false,
                fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); },
                             [=](Edit &e) { return word(place(e)); })});
    connect(box, &QComboBox::currentIndexChanged, this, [this, place](int n) {
        if (!updating)
            change([&](Edit &e) { place(e) = n; });
    });
    return box;
}

// One of the texts that the score gives until somebody writes something else.
void Editor::addWords(const QString &label, QLineEdit *input, QString Opening::*member) {
    connect(input, &QLineEdit::textEdited, this, [=, this](const QString &text) {
        changeOpening(
            [&](Opening &o) {
                o = wordsOf(*data, o); // the others stay as they are shown
                o.*member = text;
                o.named = true;
            },
            input);
    });
    const auto written = [=, this] { return data ? wordsOf(*data, {}).*member : QString(); };
    addSetting(label, input,
               {written, [=] { return input->text() == written(); },
                [=, this] {
                    changeOpening([&](Opening &o) {
                        o.*member = written();
                        const auto all = wordsOf(*data, {});
                        o.named =
                            o.title != all.title || o.subtitle != all.subtitle || o.credit != all.credit;
                    });
                },
                say("楽譜の文字に戻す", "Use the text of the score"), true});
}

FontBox *Editor::addFont(const QString &label, QFontDatabase::WritingSystem letters,
                         QString Opening::*member) {
    auto box = new FontBox;
    box->word = recommended(say("デザインに合わせる", "As designed"));
    box->setEditable(false);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    box->setWritingSystem(letters);
    connect(box, &QComboBox::activated, this,
            [=, this] { change([&](Edit &e) { e.opening.*member = box->currentText(); }); });
    addSetting(label, box,
               {[] { return QString(); }, [=, this] { return (edit.opening.*member).isEmpty(); },
                [=, this] { change([&](Edit &e) { (e.opening.*member).clear(); }); },
                say("デザインに合わせる", "Use the font of the design"), true,
                fromTemplate([=](Edit &a, Edit &b) { a.opening.*member = b.opening.*member; },
                             [=](Edit &e) { return e.opening.*member; })});
    return box;
}

// ---------------------------------------------------------------- Choices with consequences

// A pattern needs more time than a fade.
// A shape needs more time than a fade before it can be seen.
static int usualFade(const Edit &e) { return e.travel || !e.maskPath.isEmpty() ? 900 : Edit{}.fade; }

// Takes "cut", "fade", "travel/" with an index in travels() or the path of an image.
void Editor::chooseTransition(const QString &key) {
    change([&](Edit &e) {
        const bool usual = !e.fade || e.fade == usualFade(e); // a length set by hand stays
        e.travel = key.startsWith("travel/") ? key.mid(7).toInt() : 0;
        e.maskPath = key == "cut" || key == "fade" || e.travel ? QString() : key;
        if (key == "cut")
            e.fade = 0;
        else if (usual)
            e.fade = usualFade(e);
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

// Words, motion and an icon need a design of the program. Text that is typed in one go is
// a single step to undo.
void Editor::changeOpening(const std::function<void(Opening &)> &alter, const void *where) {
    if (!data)
        return;
    const bool goesOn = where && typing == where && typed.elapsed() < 1500;
    auto next = edit;
    alter(next.opening);
    if (next.opening.printed())
        next.opening.design = 1;
    apply(next, !goesOn);
    typing = where;
    typed.start();
}

// The image is copied, so it stays for the next scores as well.
void Editor::chooseIcon(const QString &file) {
    if (!data || locked())
        return;
    QString icon;
    if (!file.isEmpty())
        try {
            icon = Gallery::add(Gallery::Icons, file);
        } catch (const QString &error) {
            warn(error);
            return;
        }
    if (!file.isEmpty())
        settings.setValue("iconFolder", QFileInfo(file).absolutePath());
    settings.setValue("makerIcon", icon);
    if (icon.isEmpty())
        change([](Edit &e) { e.opening.icon.clear(); });
    else
        changeOpening([&](Opening &o) { o.icon = icon; });
}

// Every picture shows the title of this piece on its background.
void Editor::openDesigns() {
    if (!data)
        return;
    if (!designList) {
        designList = new TileList(
            this, say("デザインの一覧", "List of designs"),
            say("見本に触れると、動きを確かめられます。", "Point at a picture to see how it moves."));
        designList->picked = [this](const QString &key) {
            change([&](Edit &e) {
                e.opening.design = key.toInt();
                if (!e.intro) // it is chosen to be seen
                    e.intro = Edit{}.intro;
            });
        };
    }
    auto look = edit;
    look.intro = qMax(look.intro, 3000);
    look.fadeIn = false;
    look.cover = {};
    look.shorts = {};
    look.caption = {};
    QList<Choice> choices;
    for (int i = 0; i < designs().size(); ++i) {
        const auto &design = designs()[i];
        look.opening.design = i;
        const auto shown = arrange(*data, look);
        const int end = qMax(0, shown.intro - 1), still = TitleCard::complete(look.opening, shown.intro);
        choices.append(
            {QString::number(i), say(design.japanese, design.inEnglish),
             say(design.about, design.aboutInEnglish), say(design.group, design.groupInEnglish),
             data->hash.toLatin1() + data->credits.title.toUtf8() +
                 QJsonDocument(encodeEdit(look, Gallery::home())).toJson(QJsonDocument::Compact),
             [d = data, shown, end, still](QSize size, int ms) {
                 return pictureOf(d, shown, ms < 0 ? still : qMin(ms, end), size);
             },
             look.opening.moves() ? end + 700 : 0});
    }
    QStringList groups;
    for (const auto &choice : choices)
        if (!groups.contains(choice.group))
            groups.append(choice.group);
    std::ranges::stable_sort(choices, {}, [&](const Choice &c) { return groups.indexOf(c.group); });
    designList->fill(choices);
    designList->mark(QString::number(edit.opening.design));
    designList->open(designButton);
}

// ---------------------------------------------------------------- Showing the settings

void Editor::refreshSound() {
    const bool custom = !edit.audioPath.isEmpty();
    player.load(data);
    soundNote->setVisible(!custom && data->basicAudio);
    soundNote->setText(say("標準音源(MuseScore Basic)で作りました。元の楽譜と音色が違うことがあります。",
                           "It was made with standard sounds (MuseScore Basic) and may sound different "
                           "from the score."));
    audioName->setText(custom ? audioName->fontMetrics().elidedText(QFileInfo(edit.audioPath).fileName(),
                                                                    Qt::ElideMiddle, 250)
                              : say("楽譜から作った音声", "Audio made from the score"));
    audioName->setToolTip(edit.audioPath);
    audioStart->setValue(edit.audioStart / 1000.);
    for (QWidget *w : std::initializer_list<QWidget *>{audioStart, audioAlign, audioReset})
        w->setEnabled(custom);
    audioNote->setVisible(custom && !audioNote->text().isEmpty());
}

void Editor::refreshTitle() {
    const auto &opening = edit.opening;
    const auto &design = designs()[opening.design];
    designButton->setText(say(design.japanese, design.inEnglish));
    titleNote->setVisible(opening.printed());
    const auto words = wordsOf(*data, opening);
    for (const auto &[input, text] : {std::pair{titleText, words.title},
                                      {subtitleText, words.subtitle},
                                      {creditText, words.credit},
                                      {makerText, words.maker}})
        if (input->text() != text) { // the cursor stays while somebody types
            input->setText(text);
            input->setCursorPosition(0);
        }
    titleMotion->setCurrentIndex(opening.motion);
    titleColour->setCurrentIndex(opening.colour);
    titleJapanese->show(opening.japanese, QFontDatabase::Japanese);
    titleLatin->show(opening.latin, QFontDatabase::Latin);
    iconShape->setCurrentIndex(opening.shape);
    iconShape->setEnabled(!opening.icon.isEmpty());
    iconRemove->setEnabled(!opening.icon.isEmpty());
    iconChoice->setText(opening.icon.isEmpty() ? say("画像を選ぶ", "Choose image")
                                               : QFileInfo(opening.icon).completeBaseName());
    titleZoom->setValue(edit.titleZoom);
    intro->setValue(edit.intro);
    boundary->setValue(edit.boundary);
    boundary->setEnabled(opening.printed());
}

void Editor::refreshTransition() {
    reverseBox->setChecked(edit.reverse);
    fade->setUsual(usualFade(edit), say("推奨", "default"));
    transitions->select(!edit.fade                ? "cut"
                        : edit.travel             ? "travel/" + QString::number(edit.travel)
                        : edit.maskPath.isEmpty() ? "fade"
                                                  : edit.maskPath);
    reverseBox->setEnabled(edit.fade && (edit.travel || !edit.maskPath.isEmpty()));
    pace->setCurrentIndex(edit.pace);
    pace->setEnabled(edit.fade > 0);
    sheets->setCurrentIndex(edit.sheets);
    sheets->setEnabled(edit.fade && !edit.travel && !edit.maskPath.isEmpty());
    fadeInBox->setChecked(edit.fadeIn);
    fadeOutBox->setChecked(edit.fadeOut);
    // Such a title comes in by itself.
    fadeInBox->setEnabled(edit.fade > 0 && !(plan.intro > 0 && edit.opening.moves()));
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
    dynamicsBox->setChecked(drop.dynamics);
    keysBox->setChecked(drop.keys);
    sway->setValue(drop.sway);
    sway->setEnabled(drop.moving());
    // Tells why nothing happens.
    QStringList missing;
    if (drop.dynamics && data->music.loudness.isEmpty())
        missing.append(say("この楽譜には強弱記号がないため、明るさは変わりません。",
                           "The score has no dynamics, so the light stays the same."));
    if (drop.keys && data->music.keys.size() < 2)
        missing.append(say("この楽譜には転調がないため、色は途中で変わりません。",
                           "The score stays in one key, and so do the colours."));
    musicNote->setText(missing.join('\n'));
    musicNote->setVisible(!missing.isEmpty());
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
    tallerBox->setChecked(piano.taller);
    brighterBox->setChecked(piano.brighter);
    lightKeysBox->setChecked(piano.keys);
    lightNote->setText(say("この楽譜には転調がないため、光の色は途中で変わりません。",
                           "The score stays in one key, and so does the light."));
    pianoForm->setRowVisible(lightNote, piano.on && piano.keys && data->music.keys.size() < 2);
}

void Editor::refreshVideo() {
    const auto shown = cut(plan, edit.extent, data->music);
    // The bar needs to know the piece and where its music begins.
    if (rangeOf != std::tuple{data.get(), plan.intro, plan.duration}) {
        rangeOf = {data.get(), plan.intro, plan.duration};
        delete std::exchange(rangeBox, new ExtentBox(data, plan));
        rangeRow->addWidget(rangeBox);
        rangeBox->changed = [this] { chooseRange(rangeBox->extent(), rangeBox->dragging()); };
        rangeBox->released = [this] { pulling = false; };
    }
    rangeBox->set(edit.extent);
    timeline->part = {shown.from, shown.to};
    rate->setCurrentIndex(edit.fps == 60);
    videoPlace->set(video.file.isEmpty() ? Target{newFile(".mp4")} : video);
    videoNote->setText(say("1920×1080、%1 fps、長さ %2", "1920×1080, %1 fps, %2 long")
                           .arg(edit.fps)
                           .arg(timeText(shown.to - shown.from, false)));
    exportNow->setEnabled(!exports->running());
}
