// The settings beside the preview: one page for each part of the video.
#include "editor.h"
#include "tempo.h"
#include "exportdialog.h"
#include "passage.h"
#include "opening.h"
#include "info.h"
#include "overlay.h"
#include "stage.h"
#include "visual.h"
#include <algorithm>
#include <cstring>
#include <numeric>

// ---------------------------------------------------------------- Pages

// The look as a whole stays in sight. Below it one page for each part of the video.
void Editor::buildPanel() {
    auto top = new QVBoxLayout(head);
    top->setContentsMargins(0, 0, 12, 0);
    top->setSpacing(4);
    column = top;
    buildTemplates();
    rail->setObjectName("tabs");
    rail->setAttribute(Qt::WA_StyledBackground);
    tabs = new QVBoxLayout(rail);
    tabs->setSpacing(1);
    tabs->setContentsMargins(3, 3, 3, 3);
    auto layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 12, 0);
    layout->setSpacing(4);
    addPage("score", say("楽譜", "Score"));
    buildArrangement();
    buildScreen();
    buildPlacement();
    addPage("backdrop", say("背景", "Background"));
    buildBackdrop();
    addPage("piano", say("ピアノ", "Piano"));
    buildPiano();
    addPage("visual", say("ビジュアライザー", "Visualizer"));
    buildVisual();
    addPage("wipe", say("トランジション", "Transition"));
    buildTransition();
    addGap();
    addPage("title", say("タイトル", "Title"));
    buildTitle();
    addPage("ending", say("エンドカード", "End card"));
    buildEnding();
    addPage("info", say("曲の情報", "Song info"));
    buildInfo();
    addGap();
    addPage("sound", say("音声", "Audio"));
    buildAudio();
    addPage("video", say("動画", "Video"));
    buildVideo();
    layout->addStretch();
    tabs->addStretch();
    showPage(settings.value("page").toString());
}

void Editor::addPage(const QString &shape, const QString &title) {
    auto tab = new Tab(shape, title);
    tabs->addWidget(tab);
    auto page = new QWidget;
    column = new QVBoxLayout(page);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    panel->layout()->addWidget(page);
    pages.append({tab, page});
    connect(tab, &Tab::clicked, this, [this, shape] { showPage(shape); });
}

void Editor::addGap() {
    auto line = new QWidget;
    line->setObjectName("gap");
    line->setAttribute(Qt::WA_StyledBackground);
    line->setFixedHeight(1);
    tabs->addSpacing(6);
    tabs->addWidget(line);
    tabs->addSpacing(6);
}

// The first one unless there is such a page.
void Editor::showPage(const QString &shape) {
    auto found = std::ranges::find_if(
        pages, [&](const auto &each) { return each.first->shape == shape && !each.first->isHidden(); });
    if (found == pages.end())
        found = std::ranges::find_if(pages, [](const auto &each) { return !each.first->isHidden(); });
    const auto &open = *found;
    const auto last = rail->current();
    for (const auto &[tab, page] : pages) {
        tab->setChecked(tab == open.first);
        page->setVisible(tab == open.first);
    }
    rail->open(open.first);
    if (last && last != open.first) // from the side where its tab is
        enterRows(open.second, {0, last->y() < open.first->y() ? 18 : -18});
    settings.setValue("page", open.first->shape);
    inspect();
    scroll->verticalScrollBar()->setValue(0);
}

void Editor::offerPage(const QString &shape, bool offered) {
    for (const auto &[tab, page] : pages)
        if (tab->shape == shape && tab->isHidden() == offered) {
            tab->setVisible(offered);
            if (!offered && tab->isChecked())
                showPage("visual");
        }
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
    templates->settings = [this] { return worn(act()); };
    templates->chosen = [this](const Edit &next, const Templates::Look &look) {
        applyTemplate(next, look);
    };
    templates->kept = [this](const QString &key) {
        edit.look(act()).origin = key; // nothing that can be seen, so there is nothing to undo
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
    auto parts = iconButton("template", say("途中でテンプレートを切り替える\n"
                                            "曲を分割して、区間ごとに別のテンプレートを使えます。",
                                            "Change the template on the way\nDivides the piece, so that "
                                            "every part can have a template of its own."));
    parts->setFixedSize(33, 33);
    templates->addButton(parts);
    shapes[parts] = "template";
    connect(parts, &QPushButton::clicked, this,
            [this, parts] { offerActs(parts->mapToGlobal(QPoint(0, parts->height() + 4)), player.pos); });
    actNote->setObjectName("hint");
    actNote->setToolTip(
        say("「楽譜」「背景」「ピアノ」「トランジション」の設定は、この区間だけに使います。\n"
            "タイトル、エンドカード、音声、動画の設定は、曲全体で共通です。",
            "The pages Score, Background, Piano and Transition belong to this part.\n"
            "The title, the end card, the audio and the video belong to the whole piece."));
    form->addRow(actNote);
}

void Editor::buildArrangement() {
    addSection(say("楽譜の配置", "Score layout"), "layout");
    scoreForm = form;
    const QStringList views{say("画面ごとに切り替える", "One screen after another"),
                            say("スクロール (音符を追いかける)", "Scroll (follow the notes)"),
                            say("画面ごと + 音符が現れる", "Screens, notes appear")};
    const auto viewOf = [](const Flow &flow) { return flow.on ? 1 : flow.grows ? 2 : 0; };
    view->addItems(views);
    view->setToolTip(say("スクロール: 改行のない横1行の楽譜を流し、鳴った音符から順に表示します。\n"
                         "音符が現れる: 画面は動かさず、鳴った音符から順に表示します。",
                         "Scroll: a score of one single line runs by, and its notes appear as they "
                         "sound.\nNotes appear: the same on screens that stand still."));
    addSetting(say("表示方法", "View"), view,
               {[views] { return views[0]; },
                [this] { return !look().flow.waits(); },
                [this] { view->setCurrentIndex(0); },
                {},
                false,
                fromTemplate(
                    [](Edit &a, Edit &b) {
                        std::tie(a.flow.on, a.flow.grows) = std::tie(b.flow.on, b.flow.grows);
                    },
                    [views, viewOf](Edit &e) { return views[viewOf(e.flow)]; })});
    connect(view, &QComboBox::currentIndexChanged, this, [this](int n) {
        if (!updating)
            change([n](Edit &e) {
                e.flow.on = n == 1;
                e.flow.grows = n == 2;
            });
    });
    flowPlace = addField(say("現在位置", "Position"), Flow::places, 5, "%",
                         [](Edit &e) -> int & { return e.flow.place; });
    flowPlace->setToolTip(say("鳴っている音符を、画面の左から何%の位置に置くかを決めます。",
                              "Where in the picture the notes sound, counted from the left."));
    ahead = addField(say("鳴る前の音符", "Notes ahead"), {0, 100}, 5, "%",
                     [](Edit &e) -> int & { return e.flow.ahead; });
    ahead->setSpecialValueText(say("隠す", "Hidden"));
    ahead->setToolTip(say("まだ鳴っていない音符の濃さです。0にすると、鳴るまで見えません。",
                          "How clear the notes are before they sound. With 0 they cannot be seen."));
    flowPast = addField(say("鳴った後の音符", "Notes behind"), {0, 100}, 5, "%",
                        [](Edit &e) -> int & { return e.flow.past; });
    flowPast->setToolTip(say("鳴ってから数秒たった音符の濃さです。下げると、今の音符に目が向きます。",
                             "How clear the notes are a few seconds after they sounded. Less leads the "
                             "eye to those that sound now."));
    flowTint = addField(say("鳴った音符の色", "Note tint"), {0, 100}, 5, "%",
                        [](Edit &e) -> int & { return e.flow.tint; });
    flowTint->setToolTip(say("鳴ったばかりの音符が、光の色に染まります。色は「ピアノ」の「光の色」で変え"
                             "られます。",
                             "The notes that have just sounded take the colour of the light, which "
                             "\"Light\" on the tab \"Piano\" changes."));
    flowLight = addField(say("音符の光", "Glow"), {0, 100}, 5, "%",
                         [](Edit &e) -> int & { return e.flow.light; });
    flowLight->setToolTip(say("鳴ったばかりの音符のまわりが、やわらかく光ります。",
                              "A soft light around the notes that have just sounded."));
    flowLines = addField(say("五線の濃さ", "Staves"), {0, 100}, 5, "%",
                         [](Edit &e) -> int & { return e.flow.lines; });
    flowLines->setToolTip(say("五線と小節線の濃さです。下げると、音符が引き立ちます。",
                              "How clear the staves and bar lines are. Less lets the notes stand out."));
    flowEdges = addField(say("左右の端", "Edges"), {0, Flow::widest}, 2, "%",
                         [](Edit &e) -> int & { return e.flow.edges; });
    flowEdges->setSpecialValueText(say("そのまま", "Sharp"));
    flowEdges->setToolTip(say("楽譜を左右の端で少しずつ薄くします。画面の幅の何%を使うかを決めます。",
                              "Fades the score out at both ends, over this part of the width."));
    flowNote->setObjectName("hint");
    flowNote->setWordWrap(true);
    flowNote->setText(
        say("この楽譜からは音符の位置を読み取れませんでした。小節の中は同じ速さで進みます。",
            "The places of the notes could not be read from this score. It moves evenly "
            "through each measure."));
    form->addRow(flowNote);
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
        row, say("キーフレームを追加", "Add keyframe"), [this] { addKey(); },
        say("今の再生位置に追加します。再生がここまで進むと、楽譜が指定した大きさと位置に変わります。",
            "Adds one at the current time. When playback gets here, the score moves to the size and "
            "position you set."));
    removeKey = addButton(
        row, say("削除", "Delete"),
        [this] { change([this](Edit &e) { e.keys.remove(player.pos - plan.intro); }); },
        say("選んでいるキーフレームを消します。タイムラインのひし形の印を押すと選べます。",
            "Deletes the selected keyframe. Click its mark on the timeline to select it."));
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
                      [this] { return look().backdrop.bare(); },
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
                                     : e.backdrop.bare()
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
    soundsBox->setToolTip(say("音が鳴ると背景が明るくなり、ゆっくり戻ります。\n"
                              "低い音と強い音ほど大きく変わります。",
                              "The background gets lighter as notes sound and slowly goes back.\n"
                              "Low and loud notes count most."));
    form->addRow(soundsBox);
    addSwitch(soundsBox, [](Edit &e) -> bool & { return e.backdrop.sounds; });
    breath = addField(say("揺れの強さ", "Sway"), {0, 100}, 5, "%",
                      [](Edit &e) -> int & { return e.backdrop.breath; });
    musicNote->setObjectName("hint");
    musicNote->setWordWrap(true);
    form->addRow(musicNote);
    buildOverlay();
}

// An image of the user over the background
void Editor::buildOverlay() {
    addSection(say("重ねる画像", "Image on top"), "overlay");
    overlayForm = form;
    const auto none = say("なし", "None");
    const auto draw = [](QSize size, int) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(QColor(238, 238, 242));
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(176, 178, 190), size.height() / 22.));
        const QPointF middle(size.width() / 2., size.height() / 2.);
        const double radius = size.height() * .2;
        painter.drawEllipse(middle, radius, radius);
        painter.drawLine(middle + QPointF(-radius, radius) * .71,
                         middle + QPointF(radius, -radius) * .71);
        return image;
    };
    overlays = new Picker(Gallery::Backgrounds, {{"none", none, {}, none, "none", draw, 0}},
                          say("重ねる画像", "Image on top"));
    const auto choose = [this](const QString &key) {
        canvas->blend();
        change([&](Edit &e) { e.backdrop.over.picture = key == "none" ? QString() : key; });
    };
    overlays->picked = choose;
    overlays->removed = [this](const QString &) { forgetImages(); };
    overlays->setToolTip(
        say("上で選んだ背景の上に、自分の画像を重ねます。透明な部分のあるPNGも使えます。",
            "Lays your own image over the background above. A PNG may be transparent."));
    overlays->offer(
        {[none] { return none; },
         [this] { return !look().backdrop.over.on(); },
         [choose] { choose("none"); },
         {},
         false,
         fromTemplate([](Edit &a, Edit &b) { a.backdrop.over.picture = b.backdrop.over.picture; },
                      [none](Edit &e) {
                          const auto &file = e.backdrop.over.picture;
                          return file.isEmpty() ? none : Gallery::name(file);
                      })});
    form->addRow(overlays);
    const auto add = [this](const QString &label, Range range, int Overlay::*member, const QString &tip) {
        auto box = addField(label, range, 5, "%",
                            [member](Edit &e) -> int & { return e.backdrop.over.*member; });
        box->setToolTip(tip);
        return box;
    };
    overOpacity = add(say("不透明度", "Opacity"), {0, 100}, &Overlay::opacity,
                      say("下げるほど下の背景が見えます。音符が読みにくいときは下げてください。",
                          "The lower, the more of the background can be seen. Lower it if the notes are "
                          "hard to read."));
    overBlend = addChoice(say("合成方法", "Blending"), namesOf(blends()),
                          [](Edit &e) -> int & { return e.backdrop.over.blend; });
    for (int i = 0; i < blends().size(); ++i)
        overBlend->setItemData(i, say(blends()[i].about, blends()[i].aboutInEnglish), Qt::ToolTipRole);
    overFit = addChoice(say("収め方", "Fit"),
                        {say("画面いっぱい", "Fill the picture"), say("全体を見せる", "Show all of it"),
                         say("敷き詰める", "Tiles")},
                        [](Edit &e) -> int & { return e.backdrop.over.fit; });
    overZoom = add(say("大きさ", "Size"), Overlay::zooms, &Overlay::zoom,
                   say("「収め方」で決まる大きさを100%とします。", "100% is what the fit leads to."));
    overX = add(say("左右の位置", "Across"), Overlay::moves, &Overlay::x,
                say("マイナスで左、プラスで右へ動きます。", "Below 0 is left, above it right."));
    overY = add(say("上下の位置", "Up and down"), Overlay::moves, &Overlay::y,
                say("マイナスで上、プラスで下へ動きます。", "Below 0 is up, above it down."));
    overBlur = add(say("ぼかし", "Blur"), {0, 100}, &Overlay::blur,
                   say("重ねる画像だけをぼかします。", "Blurs only the image on top."));
    overRim =
        add(say("ふちのぼかし", "Soft edges"), {0, 100}, &Overlay::rim,
            say("画像の端を背景に溶け込ませる幅です。", "How far its edges fade into the background."));
}

static QString handsTip() {
    return say("オンにすると、右手と左手を別の色にします。オフでは、両手とも同じ色です。\n"
               "「ピアノ」と「ビジュアライザー」で共通の設定です。",
               "The right and the left hand get different colours. Otherwise both have the same.\n"
               "The tabs \"Piano\" and \"Visualizer\" share this setting.");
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
                lastFolder("midiFolder"), typeFilter(say("MIDIファイル", "MIDI files"), midiTypes)));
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
    solidBox->setToolTip(
        say("鍵盤に厚みと影を付けます。\n光った鍵盤が隣の鍵盤を照らし、黒鍵の影が落ちます。",
            "Gives the keys a height.\nThose that light up shine on the others, and "
            "the black keys throw shadows."));
    form->addRow(solidBox);
    addSwitch(solidBox, [](Edit &e) -> bool & { return e.piano.solid; });
    lightColour = addChoice(say("光の色", "Light"), namesOf(glows),
                            [](Edit &e) -> int & { return e.piano.colour; });
    handsBox->setToolTip(handsTip());
    form->addRow(handsBox);
    addSwitch(handsBox, [](Edit &e) -> bool & { return e.piano.hands; });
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

void Editor::buildVisual() {
    addForm();
    visualForm = form;
    addGallery(say("種類", "Kind"), visualButton, namesOf(visuals()),
               [](Edit &e) -> int & { return e.visual.kind; });
    connect(visualButton, &QPushButton::clicked, this, [this] { openVisuals(); });
    visualPlace = addChoice(say("表示する場所", "Place"),
                            {say("楽譜の下", "Below the score"), say("楽譜の後ろ", "Behind the score"),
                             say("楽譜を表示しない", "Instead of the score")},
                            [](Edit &e) -> int & { return e.visual.place; });
    visualPlace->setToolTip(
        say("楽譜の下: 画面を上下に分けます。\n楽譜の後ろ: 音符を読めるように薄く重ねます。\n"
            "楽譜を表示しない: 画面全体を使います。",
            "Below the score: both share the picture.\nBehind the score: faint, so that "
            "the notes can be read.\nInstead of the score: it has the picture for itself."));
    const auto add = [this](const QString &label, Range range, int step, const QString &unit,
                            int Visual::*member) {
        return addField(label, range, step, unit,
                        [member](Edit &e) -> int & { return e.visual.*member; });
    };
    const auto tell = [](QWidget *box, const QString &tip) { box->setToolTip(tip); };
    const auto begin = [this](const QString &title, const QString &key) {
        visualParts.append(addSection(title, key));
    };
    visualShare = add(say("高さ", "Height"), Visual::shares, 5, "%", &Visual::share);
    visualShare->setToolTip(say("鍵盤より上の何%を使うかです。残りが楽譜の高さになります。",
                                "The part of the picture above the keys. The score has the rest."));
    visualNote->setObjectName("hint");
    visualNote->setWordWrap(true);
    form->addRow(visualNote);

    begin(say("スピードと消える位置", "Speed and where notes vanish"), "visual-way");
    visualSpeed = addSpin(
        say("落下スピード", "Falling speed"), Visual::speeds, 5, "%",
        [this](int n) { change([n](Edit &e) { e.visual.lead = Visual::leadOf(n); }); },
        fromTemplate([](Edit &a, Edit &b) { a.visual.lead = b.visual.lead; },
                     [](Edit &e) { return QString("%1%").arg(e.visual.speed()); }));
    visualSpeed->setUsual(Visual{}.speed(), say("推奨", "default"));
    tell(visualSpeed,
         say("100%では、音が3秒で画面を通り抜けます。200%で2倍の速さになり、帯も2倍の長さになります。",
             "At 100%, a note crosses the picture in 3 seconds. 200% is twice as fast and makes "
             "the bars twice as long."));
    visualStrike = add(say("消える位置", "Vanish at"), Visual::strikes, 5, "%", &Visual::strike);
    tell(visualStrike,
         say("帯が鳴って消える高さです。0%は鍵盤のすぐ上です。上げると、鍵盤から離れた高さで消えます。",
             "How high the bars sound and vanish. 0% is right above the keys, more is further up."));
    visualReach = add(say("消える位置", "Vanish at"), Visual::reaches, 5, "%", &Visual::reach);
    tell(visualReach, say("鳴ったあと、どこまで進んで消えるかです。100%では画面の端まで進みます。",
                          "How far the notes get after they sounded. 100% is the end of the picture."));
    visualFade = add(say("薄れる長さ", "Fade length"), {0, 100}, 5, "%", &Visual::fade);
    tell(visualFade,
         say("消える位置の手前で、少しずつ薄くなる長さです。0%では、その位置まで同じ濃さです。",
             "Over which part of their way the bars grow faint before they vanish. They do not at "
             "0%."));
    visualNow = add(say("鳴る位置", "Sounds at"), Visual::nows, 5, "%", &Visual::now);
    tell(visualNow, say("音が鳴る場所です。0%が左端、100%が右端です。",
                        "Where the notes sound. 0% is the left end, 100% the right one."));
    visualRule = add(say("鳴る位置の線", "Line where it sounds"), {0, 100}, 5, "%", &Visual::rule);
    tell(visualRule,
         say("音が鳴る場所に引く線の濃さです。", "How clear the line is at which the notes sound."));

    begin(say("小節番号と目安の線", "Measure numbers and guides"), "visual-guides");
    visualNumbers = addChoice(say("小節番号", "Measure numbers"),
                              {say("出さない", "None"), say("すべての小節", "Every measure"),
                               say("4小節ごと (1、5、9…)", "Every 4 (1, 5, 9…)"),
                               say("5小節ごと (5、10、15…)", "Every 5 (5, 10, 15…)")},
                              [](Edit &e) -> int & { return e.visual.numbers; });
    tell(visualNumbers,
         say("小節の区切りの線の左端に番号を出します。横に流れる種類では、線の下の端に出します。",
             "Writes the number at the left end of the line where a measure begins, or at its "
             "lower end where the notes run sideways."));
    visualNumberSize =
        add(say("番号の大きさ", "Number size"), Visual::sizes, 10, "%", &Visual::numberSize);
    visualBars = add(say("小節線", "Measure lines"), {0, 100}, 5, "%", &Visual::bars);
    tell(visualBars,
         say("小節の区切りの線の濃さです。", "How clear the lines are where the measures begin."));
    visualLines = add(say("補助線", "Guide lines"), {0, 100}, 5, "%", &Visual::lines);
    tell(visualLines, say("音の高さの目安になる、後ろの細い線の濃さです。",
                          "How clear the thin lines behind are, which show the pitches."));
    visualNames =
        addChoice(say("音名", "Note names"), {say("出さない", "None"), "C D E", "ドレミ", "Do Re Mi"},
                  [](Edit &e) -> int & { return e.visual.names; });
    tell(visualNames, say("帯の端に音の名前を書きます。シャープとフラットは調号に合わせます。",
                          "Writes the name of the note on its bar, with sharps or flats as in the key."));

    begin(say("色と質感", "Colour and surface"), "visual-look");
    visualColour =
        addChoice(say("色", "Colour"), namesOf(glows), [](Edit &e) -> int & { return e.piano.colour; });
    visualColour->setToolTip(say("「ピアノ」の「光の色」と共通の設定です。",
                                 "The same setting as \"Light\" on the tab \"Piano\"."));
    visualHands->setToolTip(handsTip());
    form->addRow(visualHands);
    addSwitch(visualHands, [](Edit &e) -> bool & { return e.piano.hands; });
    visualFinish = addChoice(say("質感", "Surface"), namesOf(finishes()),
                             [](Edit &e) -> int & { return e.visual.finish; });
    for (int i = 1; i < finishes().size(); ++i)
        visualFinish->setItemData(i, say(finishes()[i].about, finishes()[i].aboutInEnglish),
                                  Qt::ToolTipRole);
    visualFinish->setToolTip(say("帯が何でできて見えるかです。", "What the bars look to be made of."));
    visualPattern = add(say("模様の強さ", "Texture"), Visual::surfaces, 10, "%", &Visual::pattern);
    visualPattern->setToolTip(say("帯の表面に見える筋や流れの濃さです。0%で無地になります。",
                                  "How clearly the grain and the flow on the bars can be seen. "
                                  "They are plain at 0%."));
    visualGloss = add(say("つや", "Gloss"), Visual::surfaces, 10, "%", &Visual::gloss);
    visualGloss->setToolTip(say("帯に映る光の強さです。", "How strongly the bars reflect the light."));
    visualClear = add(say("背景の透け方", "Transparency"), {0, 100}, 5, "%", &Visual::clear);
    visualClear->setToolTip(say("大きくすると図形が薄くなり、後ろの背景が見えます。",
                                "More makes the shapes fainter and shows the background behind them."));
    visualWidth = add(say("太さ", "Width"), Visual::widths, 5, "%", &Visual::width);
    visualWidth->setToolTip(say("鍵盤1つの幅を100%とした太さです。", "100% is as wide as a key."));
    visualRound = add(say("角の丸み", "Corners"), {0, 100}, 5, "%", &Visual::round);
    visualGlow = add(say("光", "Glow"), {0, 100}, 5, "%", &Visual::glow);
    visualTrace = add(say("粒", "Sparks"), {0, 100}, 5, "%", &Visual::trace);
    visualTrace->setToolTip(say("音が鳴ったときに舞う、細かい光の粒です。",
                                "The fine grains of light that fly up when a note sounds."));
}

void Editor::buildInfo() {
    addForm();
    infoForm = form;
    addGallery(say("デザイン", "Design"), infoButton, namesOf(infos()),
               [](Edit &e) -> int & { return e.info.look; });
    connect(infoButton, &QPushButton::clicked, this, [this] { openInfos(); });
    infoPlace = addChoice(say("位置", "Corner"),
                          {say("左上", "Upper left"), say("右上", "Upper right"),
                           say("左下", "Lower left"), say("右下", "Lower right")},
                          [](Edit &e) -> int & { return e.info.place; });
    infoSize = addField(say("大きさ", "Size"), Info::sizes, 5, "%",
                        [](Edit &e) -> int & { return e.info.size; });
    infoColour = addChoice(say("差し色", "Accent"), namesOf(glows),
                           [](Edit &e) -> int & { return e.info.colour; });
    for (const auto &[box, member] : {std::pair{infoTitle, &Info::title},
                                      {infoMark, &Info::mark},
                                      {infoProgress, &Info::progress},
                                      {infoTime, &Info::time},
                                      {infoMeasure, &Info::measure}}) {
        form->addRow(box);
        addSwitch(box, [member](Edit &e) -> bool & { return e.info.*member; });
    }
    infoNote->setObjectName("hint");
    infoNote->setWordWrap(true);
    form->addRow(infoNote);
}

void Editor::openVisuals() {
    const auto part = partOf(edit, act());
    QList<Choice> choices;
    // Those of one group follow each other, whenever they were added.
    QList<int> order(visuals().size());
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, {}, [](int i) {
        const auto alike = [&](const VisualKind &kind) {
            return !std::strcmp(kind.group, visuals()[i].group);
        };
        return std::ranges::find_if(visuals(), alike) - visuals().begin();
    });
    for (const int i : order) {
        if (!i && !data->printed())
            continue;
        const auto &kind = visuals()[i];
        auto visual = part.visual;
        visual.kind = i;
        choices.append(
            {QString::number(i), say(kind.japanese, kind.inEnglish), say(kind.about, kind.aboutInEnglish),
             say(kind.group, kind.groupInEnglish),
             "visual" + QJsonDocument(encodeEdit(part, Gallery::home())).toJson(QJsonDocument::Compact) +
                 QByteArray::number(i),
             [visual, piano = part.piano, drop = part.backdrop](QSize size, int ms) {
                 return showVisual(visual, piano, drop, size, ms < 0 ? 1700 : ms);
             },
             i ? visualLoop : 0});
    }
    openGallery(visualList, visualButton, say("ビジュアライザーの一覧", "List of visualizers"), choices,
                part.visual.kind);
    visualList->picked = [this](const QString &key) {
        canvas->blend();
        change([&](Edit &e) {
            e.piano.on |= !e.visual.on(); // the first one is chosen to be seen with the keys
            e.visual.kind = key.toInt();
        });
    };
}

void Editor::openInfos() {
    const auto part = partOf(edit, act());
    QList<Choice> choices;
    for (int i = 0; i < infos().size(); ++i) {
        const auto &each = infos()[i];
        auto info = part.info;
        info.look = i;
        choices.append(
            {QString::number(i),
             say(each.japanese, each.inEnglish),
             say(each.about, each.aboutInEnglish),
             {},
             "info" + QJsonDocument(encodeEdit(part, Gallery::home())).toJson(QJsonDocument::Compact) +
                 QByteArray::number(i),
             [info, drop = part.backdrop](QSize size, int ms) {
                 return showInfo(info, drop, size, ms < 0 ? 2600 : ms);
             },
             i ? infoLoop : 0});
    }
    openGallery(infoList, infoButton, say("曲の情報の一覧", "List of designs"), choices, part.info.look);
    infoList->picked = [this](const QString &key) {
        canvas->blend();
        change([&](Edit &e) { e.info.look = key.toInt(); });
    };
}

void Editor::buildTransition() {
    entrance = addSection(say("テンプレートの切り替わり", "Into this template"), "entrance");
    wayIn = addWays(true);
    addButton(
        addRow(), say("試す", "Try it"), [this] { tryEntrance(); },
        say("この区間に切り替わる直前から再生します。", "Plays from just before this part begins."));
    addSection(say("画面の切り替わり", "Between screens"), "ways");
    wipeNote->setObjectName("hint");
    wipeNote->setWordWrap(true);
    wipeNote->setText(say("スクロール表示では、タイトルやエンドカードとの境目だけに使います。",
                          "With a scrolling score, only used beside the title and the end card."));
    form->addRow(wipeNote);
    ways = addWays(false);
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

Editor::Ways Editor::addWays(bool into) {
    Ways result;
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
    const auto fadeName = say("フェード", "Fade");
    add("fade", into ? fadeName : recommended(fadeName),
        say("前の画面が薄くなり、次の画面が重なって現れます。",
            "The next screen appears while the old one grows pale."),
        passageLasts, 0);
    for (int i = 1; i < travels().size(); ++i) {
        const auto &way = travels()[i];
        add("travel/" + QString::number(i), say(way.japanese, way.inEnglish),
            say(way.about, way.aboutInEnglish), passageLasts, i);
    }
    const auto choose = [this, into](const QString &key) {
        const auto alter = [key](Edit &e) { chooseTransition(e, key); };
        into ? changeEntrance(alter) : change(alter);
    };
    auto picker = result.picker = new Picker(Gallery::Transitions, choices);
    picker->picked = choose;
    picker->removed = [this](const QString &) { forgetImages(); };
    result.reverse = new CheckBox(say("反転", "Invert"));
    result.reverse->setToolTip(
        say("向きや順番を逆にします。画像を使うものは、白い部分から先に切り替わります。",
            "Turns the direction around. With an image, the white parts change "
            "first."));
    addSwitch(result.reverse, &Edit::reverse, into);
    picker->row->addWidget(result.reverse);
    picker->offer(into ? automaticEntrance()
                       : Usual{[] { return say("フェード", "Fade"); },
                               [this] {
                                   const auto &now = look();
                                   return now.fade && now.maskPath.isEmpty() && !now.travel;
                               },
                               [choose] { choose("fade"); },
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
    form->addRow(picker);
    result.fade = addField(say("長さ", "Length"), {0, 5000}, 100, " ms", &Edit::fade, into);
    result.fade->setSpecialValueText(say("カット", "Cut"));
    result.pace = addChoice(
        say("緩急", "Pace"),
        {say("メリハリ", "Lively"), say("なめらか", "Gentle"), say("一定", "Steady")},
        [](Edit &e) -> int & { return e.pace; }, into);
    result.pace->setToolTip(
        say("メリハリ: ため、一気に進み、ゆっくり止まります。\n"
            "なめらか: 静かに動き始め、静かに止まります。\n一定: 同じ速さで進みます。",
            "Lively: holds back, rushes across and settles.\nGentle: starts and ends "
            "softly.\nSteady: always the same speed."));
    result.sheets = addChoice(
        say("色の面", "Sheets"), {say("なし", "None"), say("1枚", "One"), say("2枚", "Two")},
        [](Edit &e) -> int & { return e.sheets; }, into);
    result.sheets->setToolTip(
        say("背景に近い色の面が先に通り過ぎ、そのあとに次の画面が出ます。\n"
            "「質感」「向き」「形」「分割」と、自分で追加した画像で使えます。",
            "Plain sheets in a colour close to the background run ahead of the next "
            "screen.\nFor everything that goes along an image."));
    return result;
}

void Editor::Ways::show(const Crossing &way) {
    const bool image = !way.maskPath.isEmpty();
    picker->select(!way.fade    ? "cut"
                   : way.travel ? "travel/" + QString::number(way.travel)
                   : image      ? way.maskPath
                                : "fade");
    reverse->setChecked(way.reverse);
    reverse->setEnabled(way.fade && (way.travel || image));
    fade->setValue(way.fade);
    pace->setCurrentIndex(way.pace);
    pace->setEnabled(way.fade > 0);
    sheets->setCurrentIndex(way.sheets);
    sheets->setEnabled(way.fade && !way.travel && image);
}

// The title at the start of the video: a design, its motion, and what it says.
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
            lastFolder("audioFolder", QStandardPaths::MusicLocation), audioFilter());
        if (file.isEmpty())
            return;
        settings.setValue("audioFolder", QFileInfo(file).absolutePath());
        replaceAudio(file, false);
    });
    audioAlign =
        addButton(row, say("自動で合わせる", "Align"), [this] { replaceAudio(edit.audioPath, true); });
    audioReset = addButton(
        row, say("元の音声に戻す", "Restore"),
        [this] { change([this](Edit &e) { dropAudio(e, plan.intro); }); },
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
    audioTempo->setToolTip(
        say("音源のテンポが楽譜と違うとき、小節ごとに楽譜と鍵盤の動きを音源へ合わせます。\n音源の音は変わ"
            "りません。オフにすると、開始位置だけを合わせます。",
            "If the tempo of the audio is not that of the score, the score and the keys follow the "
            "audio from measure to measure.\nThe audio stays as it is. Without this, only the start "
            "is aligned."));
    connect(audioTempo, &QCheckBox::toggled, this, [this](bool on) {
        if (updating || edit.audioPath.isEmpty())
            return;
        if (on) {
            const QSignalBlocker quiet(audioTempo);
            audioTempo->setChecked(false); // until it is found
            replaceAudio(edit.audioPath, true);
        } else {
            audioNote->clear(); // it told how the measures were aligned
            change([this](Edit &e) { e = retimed(e, {}, plan.intro); });
        }
    });
    form->addRow(audioTempo);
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
    for (const auto &row : boxes.rows)
        addSetting(row.name, row.box, row.usual);
    boxes.changed = [this] { setMake(boxes.now()); };
    videoNote->setObjectName("hint");
    videoNote->setWordWrap(true);
    form->addRow(videoNote);
    addSection(say("範囲", "Range"), "range");
    rangeRow->setContentsMargins(0, 0, 0, 0);
    form->addRow(rangeRow);
    addButton(
        addRow(), say("範囲を再生", "Play the range"), [this] { player.playFrom(timeline->range().low); },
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
    form->addRow(concerns);
    concerns->go = [this](int ms) { player.seek(ms); };
}

// The preview shows the end that was moved.
void Editor::chooseRange(const Extent &extent, bool dragging) {
    const auto before = timeline->range();
    auto next = edit;
    next.extent = extent;
    apply(next, !(dragging && std::exchange(pulling, dragging)));
    const auto now = timeline->range();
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
            apply(whole(next));
            forgetImages(); // those of the template may be gone
        });
    };
}

void Editor::addSwitch(QCheckBox *box, const Place<bool> &place, bool into) {
    Edit first;
    const bool usual = place(first);
    const auto words = [](bool on) { return on ? say("オン", "on") : say("オフ", "off"); };
    offerUsual(box, into ? automaticEntrance()
                         : Usual{[=] { return words(usual); },
                                 [=] { return box->isChecked() == usual; },
                                 [=] { box->setChecked(usual); },
                                 {},
                                 false,
                                 fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); },
                                              [=](Edit &e) { return words(place(e)); })});
    connect(box, &QCheckBox::toggled, this, [this, place, into](bool on) {
        const auto alter = [&](Edit &e) { place(e) = on; };
        if (!updating)
            into ? changeEntrance(alter) : change(alter);
    });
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
                          const Place<int> &place, bool into) {
    auto box = std::make_shared<SpinBox *>();
    const auto alter = [this, place, into](int n) {
        const auto set = [&](Edit &e) { place(e) = n; };
        into ? changeEntrance(set) : change(set);
    };
    *box = addSpin(label, range, step, unit, alter,
                   into ? Offer([this]() -> std::optional<Back> {
                       const auto back = automaticEntrance();
                       return Back{back.action, back.now(), back.set};
                   })
                        : fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); },
                                       [place, box](Edit &e) { return (*box)->words(place(e)); }));
    Edit first;
    (*box)->setUsual(place(first), say("推奨", "default"));
    return *box;
}

QComboBox *Editor::addChoice(const QString &label, const QStringList &items, const Place<int> &place,
                             bool into) {
    auto box = new ComboBox;
    box->addItems(items);
    box->letShrink();
    const auto word = [box](int n) { return box->itemText(n).remove(recommended({})); };
    Edit first;
    const int usual = place(first);
    addSetting(label, box,
               into ? automaticEntrance()
                    : Usual{[=] { return word(usual); },
                            [=] { return box->currentIndex() == usual; },
                            [=] { box->setCurrentIndex(usual); },
                            {},
                            false,
                            fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); },
                                         [=](Edit &e) { return word(place(e)); })});
    connect(box, &QComboBox::currentIndexChanged, this, [this, place, into](int n) {
        const auto alter = [&](Edit &e) { place(e) = n; };
        if (!updating)
            into ? changeEntrance(alter) : change(alter);
    });
    return box;
}

// ---------------------------------------------------------------- Choices with consequences

// A shape needs more time than a fade before it can be seen.
static int usualFade(const Crossing &e) { return e.travel || !e.maskPath.isEmpty() ? 900 : Edit{}.fade; }

// Takes "cut", "fade", "travel/" with an index in travels() or the path of an image.
void Editor::chooseTransition(Edit &e, const QString &key) {
    const bool usual = !e.fade || e.fade == usualFade(e); // a length set by hand stays
    e.travel = key.startsWith("travel/") ? key.mid(7).toInt() : 0;
    e.maskPath = key == "cut" || key == "fade" || e.travel ? QString() : key;
    if (key == "cut")
        e.fade = 0;
    else if (usual)
        e.fade = usualFade(e);
}

// Takes "paper", "mesh/" with an index in gradients() or the path of an image.
void Editor::chooseBackdrop(const QString &key) {
    canvas->blend();
    change([&](Edit &e) {
        const bool mesh = key.startsWith("mesh/");
        e.backdrop.mesh = mesh ? key.mid(5).toInt() : Backdrop::paper;
        e.backdrop.picture = mesh || key == "paper" ? QString() : key;
    });
}

// ---------------------------------------------------------------- Showing the settings

void Editor::refreshSound() {
    const bool custom = !edit.audioPath.isEmpty();
    player.load(data);
    soundNote->setVisible(!custom && data->basicAudio);
    soundNote->setText(say("標準音源(MuseScore Basic)で作りました。元の楽譜と音色が違うことがあります。"
                           "音源は「設定」で選べます。",
                           "It was made with standard sounds (MuseScore Basic) and may sound different "
                           "from the score. Other sounds can be chosen in Settings."));
    audioName->setText(custom ? audioName->fontMetrics().elidedText(QFileInfo(edit.audioPath).fileName(),
                                                                    Qt::ElideMiddle, 250)
                              : say("楽譜から作った音声", "Audio made from the score"));
    audioName->setToolTip(edit.audioPath);
    audioStart->setValue(edit.audioStart / 1000.);
    audioTempo->setChecked(!edit.timing.isEmpty());
    for (QWidget *w : std::initializer_list<QWidget *>{audioStart, audioTempo, audioAlign, audioReset})
        w->setEnabled(custom);
    audioNote->setVisible(custom && !audioNote->text().isEmpty());
}

void Editor::refreshScore() {
    const auto &now = look();
    const auto &flow = now.flow;
    view->setCurrentIndex(flow.on ? 1 : flow.grows ? 2 : 0);
    flowPlace->setValue(flow.place);
    ahead->setValue(flow.ahead);
    flowLight->setValue(flow.light);
    flowPast->setValue(flow.past);
    flowTint->setValue(flow.tint);
    flowLines->setValue(flow.lines);
    flowEdges->setValue(flow.edges);
    margin->setValue(now.margin);
    count->setCurrentIndex(now.count);
    markBox->setChecked(now.markFirst);
    for (QWidget *w : {flowPlace, flowEdges})
        scoreForm->setRowVisible(w, flow.on);
    for (QWidget *w : {ahead, flowPast, flowTint, flowLight, flowLines})
        scoreForm->setRowVisible(w, flow.waits());
    for (QWidget *w : std::initializer_list<QWidget *>{count, markBox})
        scoreForm->setRowVisible(w, !flow.on);
    scoreForm->setRowVisible(flowNote, flow.waits() && data && data->steps.isEmpty());
    offerPage("score", !data || data->printed());
    // There are no single screens any more.
    here->setVisible(!flow.on);
    if (flow.on && mode->currentIndex() == 1)
        mode->setCurrentIndex(0);
    qobject_cast<QStandardItemModel *>(mode->model())->item(1)->setEnabled(!flow.on);
}

void Editor::refreshTransition() {
    const auto &now = look();
    wipeNote->setVisible(now.flow.on);
    ways.fade->setUsual(usualFade(now), say("推奨", "default"));
    ways.show(now);
    const int at = act();
    entrance->setVisible(at > 0);
    auto automatic = at ? edit.acts[at - 1] : Act{};
    automatic.own = false;
    wayIn.fade->setUsual(at ? automatic.enters().fade : lent().fade, say("自動", "auto"));
    wayIn.show(lent());
    fadeInBox->setChecked(edit.fadeIn);
    fadeOutBox->setChecked(edit.fadeOut);
    // Such a title comes in by itself.
    fadeInBox->setEnabled(edit.fade > 0 && !(plan.intro > 0 && edit.opening.moves()));
    fadeOutBox->setEnabled(edit.look(plan.acts() - 1).fade > 0);
}

void Editor::refreshBackdrop() {
    const auto &drop = look().backdrop;
    backdrops->select(!drop.picture.isEmpty() ? drop.picture
                      : drop.bare()           ? "paper"
                                              : "mesh/" + QString::number(drop.mesh));
    blur->setValue(drop.blur);
    strength->setValue(drop.strength);
    noteColour->setCurrentIndex(drop.ink);
    for (QWidget *w : {blur, strength})
        w->setEnabled(!drop.bare());
    noteColour->setEnabled(!drop.blank());
    const auto &over = drop.over;
    overlays->select(over.on() ? over.picture : "none");
    overOpacity->setValue(over.opacity);
    overBlend->setCurrentIndex(over.blend);
    overFit->setCurrentIndex(over.fit);
    overZoom->setValue(over.zoom);
    overX->setValue(over.x);
    overY->setValue(over.y);
    overBlur->setValue(over.blur);
    overRim->setValue(over.rim);
    for (int row = 1; row < overlayForm->rowCount(); ++row)
        overlayForm->setRowVisible(row, over.on());
    dynamicsBox->setChecked(drop.dynamics);
    keysBox->setChecked(drop.keys);
    sway->setValue(drop.sway);
    sway->setEnabled(drop.dynamics || drop.keys);
    soundsBox->setChecked(drop.sounds);
    breath->setValue(drop.breath);
    breath->setEnabled(drop.sounds);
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
    const auto &piano = look().piano;
    const bool custom = !piano.midi.isEmpty();
    pianoBox->setChecked(piano.on);
    for (int row = 1; row < pianoForm->rowCount(); ++row)
        pianoForm->setRowVisible(row, piano.on);
    // The moving shapes come from the same notes.
    for (int row = 1; row <= 2; ++row)
        pianoForm->setRowVisible(row, piano.on || look().visual.on());
    pianoForm->setRowVisible(shift, piano.on || look().visual.on());
    handsBox->setChecked(piano.hands);
    midiName->setText(custom ? midiName->fontMetrics().elidedText(QFileInfo(piano.midi).fileName(),
                                                                  Qt::ElideMiddle, 250)
                      : data && data->notes.isEmpty()
                          ? say("楽譜からMIDIを作れませんでした", "No MIDI could be made from the score")
                      : data && !data->printed() ? QFileInfo(data->source).fileName()
                                                 : say("楽譜から作ったMIDI", "MIDI made from the score"));
    midiReset->setText(data && !data->printed() ? say("元のMIDIに戻す", "Use the first one")
                                                : say("楽譜に戻す", "Use the score"));
    midiName->setToolTip(piano.midi);
    midiReset->setEnabled(custom);
    shift->setValue(piano.shift);
    tall->setValue(piano.height);
    solidBox->setChecked(piano.solid);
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

void Editor::refreshVisual() {
    const auto &visual = look().visual;
    const auto &kind = visuals()[visual.kind];
    const bool printed = !data || data->printed();
    visualButton->setText(say(kind.japanese, kind.inEnglish));
    visualPlace->setCurrentIndex(visual.place);
    visualShare->setValue(visual.share);
    visualColour->setCurrentIndex(look().piano.colour);
    visualHands->setChecked(look().piano.hands);
    visualSpeed->setValue(visual.speed());
    visualStrike->setValue(visual.strike);
    visualReach->setValue(visual.reach);
    visualFade->setValue(visual.fade);
    visualNow->setValue(visual.now);
    visualRule->setValue(visual.rule);
    visualNumbers->setCurrentIndex(visual.numbers);
    visualNumberSize->setValue(visual.numberSize);
    visualBars->setValue(visual.bars);
    visualNames->setCurrentIndex(visual.names);
    visualWidth->setValue(visual.width);
    visualRound->setValue(visual.round);
    visualGlow->setValue(visual.glow);
    visualTrace->setValue(visual.trace);
    visualLines->setValue(visual.lines);
    visualPattern->setValue(visual.pattern);
    visualGloss->setValue(visual.gloss);
    visualClear->setValue(visual.clear);
    for (int row = 1; row < visualForm->rowCount(); ++row)
        visualForm->setRowVisible(row, visual.on());
    visualForm->setRowVisible(visualPlace, visual.on() && printed);
    visualForm->setRowVisible(visualShare, visual.on() && printed && visual.place == Visual::Below);
    visualFinish->setCurrentIndex(visual.finish);
    const bool surface = kind.uses & VisualKind::Surface, runs = kind.uses & VisualKind::Lead;
    const auto show = [this](QWidget *field, bool on) {
        for (const auto part : std::as_const(visualParts))
            if (part->form->indexOf(field) >= 0)
                part->form->setRowVisible(field, on);
    };
    show(visualFinish, surface);
    show(visualPattern, surface);
    // What goes with the kind depends on the ground, which may not be known yet.
    show(visualGloss, surface && finishes()[visual.finish].glossy);
    show(visualClear, surface || kind.uses & VisualKind::Clear);
    show(visualWidth, kind.uses & VisualKind::Width);
    show(visualRound, kind.uses & VisualKind::Round);
    visualParts[0]->setVisible(runs);
    visualParts[1]->setVisible(visual.on());
    visualParts[2]->setVisible(visual.on());
    if (auto label = qobject_cast<QLabel *>(visualParts[0]->form->labelForField(visualSpeed)))
        label->setText(kind.uses & VisualKind::Strike ? say("落下スピード", "Falling speed")
                                                      : say("スピード", "Speed"));
    show(visualStrike, kind.uses & VisualKind::Strike);
    show(visualReach, kind.uses & VisualKind::Reach);
    show(visualFade, surface);
    show(visualNow, kind.uses & VisualKind::Now);
    show(visualRule, hasRule(visual));
    show(visualNumbers, runs);
    show(visualNumberSize, runs && visual.numbers);
    show(visualBars, runs);
    show(visualNames, surface);
    visualNote->setText(
        !visual.on() ? say("鳴っている音を、光や図形の動きで表示します。楽譜と並べることも、"
                           "楽譜の代わりに使うこともできます。",
                           "Shows the notes as light and moving shapes, together with the "
                           "score or instead of it.")
        : data && data->notes.isEmpty() && look().piano.midi.isEmpty()
            ? say("楽譜からMIDIを作れなかったため、何も表示されません。「ピアノ」でMIDIを選べます。",
                  "No MIDI could be made from the score, so nothing is shown. One can be "
                  "chosen on the tab \"Piano\".")
            : QString());
    visualForm->setRowVisible(visualNote, !visualNote->text().isEmpty());
}

void Editor::refreshInfo() {
    const auto &info = edit.info;
    const auto &design = infos()[info.look];
    infoButton->setText(say(design.japanese, design.inEnglish));
    infoPlace->setCurrentIndex(info.place);
    infoSize->setValue(info.size);
    infoColour->setCurrentIndex(info.colour);
    for (const auto &[box, on] : {std::pair{infoTitle, info.title},
                                  {infoMark, info.mark},
                                  {infoProgress, info.progress},
                                  {infoTime, info.time},
                                  {infoMeasure, info.measure}})
        box->setChecked(on);
    for (int row = 1; row < infoForm->rowCount(); ++row)
        infoForm->setRowVisible(row, info.on());
    infoNote->setText(!info.on()
                          ? say("曲名、リハーサルマーク、進み具合などを、画面の隅に小さく表示します。"
                                "曲名は「タイトル」、リハーサルマークの名前は「出力」の「タイトルと概要欄"
                                "」で変えられます。",
                                "Shows the title, the rehearsal mark, the progress and more in a "
                                "corner. The title is that of the tab \"Title\", and the marks can be "
                                "renamed in the window for the description.")
                      : info.mark && data && data->music.marks.isEmpty()
                          ? say("この曲にはリハーサルマークがないため、区間の名前は表示されません。",
                                "The piece has no rehearsal marks, so no part is named.")
                          : QString());
    infoForm->setRowVisible(infoNote, !infoNote->text().isEmpty());
}

void Editor::refreshVideo() {
    const auto shown = cut(plan, edit.extent, data->music);
    // The bar needs to know the piece and where its music begins.
    if (const std::tuple now{data.get(), plan.intro, plan.outro, plan.duration}; rangeOf != now) {
        rangeOf = now;
        delete std::exchange(rangeBox, new ExtentBox(data, plan));
        rangeRow->addWidget(rangeBox);
        rangeBox->changed = [this] { chooseRange(rangeBox->extent(), rangeBox->dragging()); };
        rangeBox->released = [this] { pulling = false; };
    }
    rangeBox->set(edit.extent);
    timeline->setRange({shown.from, shown.to});
    boxes.show(make());
    videoPlace->set(video.file.isEmpty() ? Target{newFile(".mp4")} : video);
    videoNote->setText(
        say("動画の長さ %1", "The video is %1 long").arg(timeText(shown.to - shown.from, false)));
    exportNow->setEnabled(!exports->running());
}
