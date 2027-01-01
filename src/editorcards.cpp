// The pages for the title and the end card: designs of the program with texts that can be
// changed.
#include "editor.h"
#include "finale.h"
#include "ending.h"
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

// ---------------------------------------------------------------- The title

void Editor::buildTitle() {
    addForm();
    addDesigns(designButton, designs(), [](Edit &e) -> int & { return e.opening.design; });
    connect(designButton, &QPushButton::clicked, this, [this] { openDesigns(); });
    titleMotion = addChoice(say("動き", "Motion"), namesOf(motions()),
                            [](Edit &e) -> int & { return e.opening.motion; });
    auto row = addRow();
    addButton(
        row, say("試す", "Try it"), [this] { player.playFrom(0); },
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
    titleColour = addChoice(say("差し色", "Accent"), namesOf(glows),
                            [](Edit &e) -> int & { return e.opening.colour; });
    titleJapanese = addFont(say("日本語", "Japanese"), QFontDatabase::Japanese,
                            [](Edit &e) -> QString & { return e.opening.japanese; });
    titleLatin = addFont(say("英数字", "Latin"), QFontDatabase::Latin,
                         [](Edit &e) -> QString & { return e.opening.latin; });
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
    for (const auto &[label, input, member] :
         {std::tuple{say("曲名", "Title"), titleText, &Opening::title},
          {say("副題", "Subtitle"), subtitleText, &Opening::subtitle},
          {say("クレジット", "Credits"), creditText, &Opening::credit}})
        addWords(
            label, input, [=, this] { return data ? wordsOf(*data, Opening{}).*member : QString(); },
            say("楽譜の文字に戻す", "Use the text of the score"),
            [=, this](const QString &text, const void *where) {
                changeOpening(
                    [&](Opening &o) {
                        o = wordsOf(*data, o); // the others stay as they are shown
                        o.*member = text;
                        const auto all = wordsOf(*data, Opening{});
                        o.named =
                            o.title != all.title || o.subtitle != all.subtitle || o.credit != all.credit;
                    },
                    where);
            });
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
            lastFolder("iconFolder", QStandardPaths::PicturesLocation), imageFilter());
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

void Editor::refreshTitle() {
    const auto &opening = edit.opening;
    const auto &design = designs()[opening.design];
    designButton->setText(say(design.japanese, design.inEnglish));
    titleNote->setVisible(opening.printed());
    const auto words = wordsOf(*data, opening);
    showWords({{titleText, words.title},
               {subtitleText, words.subtitle},
               {creditText, words.credit},
               {makerText, words.maker}});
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

// Words, motion and an icon need a design of the program.
void Editor::changeOpening(const std::function<void(Opening &)> &alter, const void *where) {
    if (!data)
        return;
    auto next = edit;
    alter(next.opening);
    if (next.opening.printed())
        next.opening.design = 1;
    applyTyped(next, where);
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

void Editor::openDesigns() {
    if (!data)
        return;
    auto look = edit;
    look.intro = qMax(look.intro, 3000);
    look.fadeIn = false;
    const auto place = [](Edit &e) -> int & { return e.opening.design; };
    showDesigns(designList, designButton, designs(), look, place, [](const Plan &shown) {
        const auto &opening = shown.edit.opening;
        const int last = qMax(0, shown.intro - 1);
        return Clip{0, TitleCard::complete(opening, shown.intro), last, opening.moves()};
    });
    designList->picked = [this](const QString &key) {
        canvas->blend();
        change([&](Edit &e) {
            e.opening.design = key.toInt();
            if (!e.intro) // it is chosen to be seen
                e.intro = Edit{}.intro;
        });
    };
}

// ---------------------------------------------------------------- The end card

void Editor::buildEnding() {
    addForm();
    const auto part = [this](auto *widget) { // means nothing without a card
        endingParts.append(widget);
        return widget;
    };
    addDesigns(endingButton, endings(), [](Edit &e) -> int & { return e.ending.design; });
    connect(endingButton, &QPushButton::clicked, this, [this] { openEndings(); });
    endingMotion = part(addChoice(say("動き", "Motion"), namesOf(motions()),
                                  [](Edit &e) -> int & { return e.ending.motion; }));
    part(addButton(
        addRow(), say("試す", "Try it"), [this] { player.playFrom(qMax(0, plan.musicEnd() - 1000)); },
        say("曲の終わりから再生します。", "Plays from the end of the music.")));
    endingNote->setObjectName("hint");
    endingNote->setWordWrap(true);
    form->addRow(endingNote);

    addSection(say("文字", "Texts"), "ending-words");
    for (const auto &[label, input, member] :
         {std::tuple{say("メッセージ", "Message"), thanksText, &Ending::title},
          {say("ひとこと", "Request"), requestText, &Ending::subtitle},
          {say("動画の見出し", "Videos"), headingText, &Ending::heading}})
        addWords(
            label, input, [=] { return wordsOf(Ending{}).*member; },
            say("いつもの言葉に戻す", "Use the usual words"),
            [=, this](const QString &text, const void *where) {
                changeEnding(
                    [&](Ending &e) {
                        e = wordsOf(e); // the others stay as they are shown
                        e.*member = text;
                        const auto all = wordsOf(Ending{});
                        e.named = e.title != all.title || e.subtitle != all.subtitle ||
                                  e.heading != all.heading;
                    },
                    where);
            });

    addSection(say("YouTubeの終了画面", "YouTube end screen"), "ending-places");
    endingVideos =
        part(addChoice(say("動画の枠", "Videos"),
                       {say("なし", "None"), recommended(say("1つ", "One")), say("2つ", "Two")},
                       [](Edit &e) -> int & { return e.ending.videos; }));
    addSwitch(part(endingSign), [](Edit &e) -> bool & { return e.ending.button; });
    form->addRow(endingSign);
    auto hint = new QLabel(say(
        "投稿したあと、YouTubeの「終了画面」で、おすすめの動画を枠に、チャンネル登録のボタンを丸に"
        "重ねます。終了画面を付けられるのは、25秒以上の動画の最後の5〜20秒です。",
        "After the upload, lay your videos over the frames and the subscribe button over the circle "
        "with “End screen” in YouTube. It needs a video of at least 25 seconds and can cover its last 5 "
        "to 20 seconds."));
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    form->addRow(hint);
    part(addButton(
        addRow(), say("名前とアイコンを変える", "Change name and icon"), [this] { showPage("title"); },
        say("「タイトル」の「制作者」を使います。そのページを開きます。",
            "They are those of the maker on the page for the title, which this opens.")));

    addSection(say("見た目と長さ", "Look and length"), "ending-look");
    endingColour = part(addChoice(say("差し色", "Accent"), namesOf(glows),
                                  [](Edit &e) -> int & { return e.ending.colour; }));
    endingJapanese = part(addFont(say("日本語", "Japanese"), QFontDatabase::Japanese,
                                  [](Edit &e) -> QString & { return e.ending.japanese; }));
    endingLatin = part(addFont(say("英数字", "Latin"), QFontDatabase::Latin,
                               [](Edit &e) -> QString & { return e.ending.latin; }));
    outro = part(addField(say("表示時間", "Duration"), Ending::lengths, 1000, " ms",
                          [](Edit &e) -> int & { return e.ending.lasts; }));
    const auto keep = [this] {
        if (!updating)
            keepEnding();
    };
    connect(endingVideos, &QComboBox::currentIndexChanged, this, keep);
    connect(endingSign, &QCheckBox::toggled, this, keep);
    connect(outro, &QSpinBox::valueChanged, this, keep);
}

void Editor::refreshEnding() {
    const auto &ending = edit.ending;
    const auto &design = endings()[ending.design];
    endingButton->setText(say(design.japanese, design.inEnglish));
    const auto words = wordsOf(ending);
    showWords({{thanksText, words.title}, {requestText, words.subtitle}, {headingText, words.heading}});
    endingMotion->setCurrentIndex(ending.motion);
    endingColour->setCurrentIndex(ending.colour);
    endingVideos->setCurrentIndex(ending.videos);
    endingSign->setChecked(ending.button);
    endingJapanese->show(ending.japanese, QFontDatabase::Japanese);
    endingLatin->show(ending.latin, QFontDatabase::Latin);
    outro->setValue(ending.lasts);
    for (auto widget : endingParts)
        widget->setEnabled(ending.on());
    endingNote->setText(
        ending.on()
            ? say("曲のあとに%1秒続き、その間は音が鳴りません。"
                  "Shorts動画には、専用のエンドカードを付けられます。",
                  "It follows the music for %1 seconds without a sound. Shorts have an end card of their "
                  "own.")
                  .arg(ending.lasts / 1000.)
            : say("曲のあとに、お礼の言葉とおすすめの動画の枠を付けられます。デザインを選ぶか文字を"
                  "変えると付きます。",
                  "After the music there can be words of thanks and places for other videos. Choose "
                  "a design or change a text to add them."));
}

void Editor::changeEnding(const std::function<void(Ending &)> &alter, const void *where) {
    if (!data)
        return;
    auto next = edit;
    alter(next.ending);
    if (!next.ending.on())
        next.ending.design = 1;
    applyTyped(next, where);
    keepEnding();
}

// What it says is for the next scores as well. How it looks belongs to the video.
void Editor::keepEnding() {
    settings.setValue(
        "endCard",
        QJsonDocument(encodeEnding(restyled(edit.ending, Ending{}))).toJson(QJsonDocument::Compact));
}

void Editor::keepFinale() {
    settings.setValue("shortsEndCard", QJsonDocument(encodeFinale(restyled(edit.shorts.finale, Finale{})))
                                           .toJson(QJsonDocument::Compact));
}

// Lets the cards of a new score say what those of the last one did.
void Editor::keptCards(Edit &e) const {
    const auto take = [this](const char *key, auto &card, auto decode) {
        const auto kept = QJsonDocument::fromJson(settings.value(key).toByteArray()).object();
        try {
            if (!kept.isEmpty())
                card = restyled(decode(kept), card);
        } catch (const QString &) { // from a newer version
        }
    };
    take("endCard", e.ending, decodeEnding);
    take("shortsEndCard", e.shorts.finale, decodeFinale);
}

void Editor::openEndings() {
    if (!data)
        return;
    auto look = edit;
    look.fadeOut = false;
    const auto place = [](Edit &e) -> int & { return e.ending.design; };
    showDesigns(endingList, endingButton, endings(), look, place, [](const Plan &shown) {
        if (!shown.outro)
            return Clip{shown.duration - 1, 0, 0, false};
        const int lead = shown.closingLead(), last = shown.outro - 1;
        return Clip{shown.musicEnd(),
                    qMin(last, lead + TitleCard::complete(shown.edit.ending, shown.outro)),
                    qMin(last, 6000), shown.edit.ending.motion != 1};
    });
    endingList->picked = [this](const QString &key) {
        canvas->blend();
        change([&](Edit &e) { e.ending.design = key.toInt(); });
        if (plan.outro > 0) // it is chosen to be seen
            player.seek(plan.musicEnd() + plan.closingLead() +
                        TitleCard::complete(edit.ending, plan.outro));
    };
}

// ---------------------------------------------------------------- For both

// The button that opens the list of designs.
void Editor::addDesigns(QPushButton *button, const QList<Design> &all, const Place<int> &place) {
    addGallery(say("デザイン", "Design"), button, namesOf(all), place);
}

void Editor::addGallery(const QString &label, QPushButton *button, const QStringList &names,
                        const Place<int> &place) {
    button->setObjectName("menu");
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    button->setToolTip(say("見本の一覧から選びます。", "Opens a list with pictures."));
    const auto nameOf = [place, names](Edit &e) { return names[place(e)]; };
    addSetting(label, button,
               {[this, nameOf] {
                    auto first = firstLook();
                    return nameOf(first);
                },
                [this, place] {
                    auto part = partOf(edit, act()), first = firstLook();
                    return place(part) == place(first);
                },
                [this, place] {
                    auto first = firstLook();
                    change([&](Edit &e) { place(e) = place(first); });
                },
                {},
                false,
                fromTemplate([place](Edit &a, Edit &b) { place(a) = place(b); }, nameOf)});
}

// Every picture shows the design with the texts of this piece on its background.
void Editor::showDesigns(TileList *&list, const QPushButton *button, const QList<Design> &all, Edit look,
                         const Place<int> &place, const std::function<Clip(const Plan &)> &clipOf) {
    const int now = place(look);
    look.cover = {};
    look.shorts = {};
    look.caption = {};
    look.extent = {};
    QList<Choice> choices;
    for (int i = 0; i < all.size(); ++i) {
        const auto &design = all[i];
        place(look) = i;
        const auto shown = arrange(*data, look);
        const auto clip = clipOf(shown);
        choices.append(
            {QString::number(i), say(design.japanese, design.inEnglish),
             say(design.about, design.aboutInEnglish), say(design.group, design.groupInEnglish),
             data->hash.toLatin1() + data->credits.title.toUtf8() +
                 QJsonDocument(encodeEdit(look, Gallery::home())).toJson(QJsonDocument::Compact),
             [d = data, shown, clip](QSize size, int ms) {
                 return pictureOf(d, shown, clip.from + (ms < 0 ? clip.still : qMin(ms, clip.last)),
                                  size);
             },
             clip.moves ? clip.last + 700 : 0});
    }
    QStringList groups;
    for (const auto &choice : choices)
        if (!groups.contains(choice.group))
            groups.append(choice.group);
    std::ranges::stable_sort(choices, {}, [&](const Choice &c) { return groups.indexOf(c.group); });
    openGallery(list, button, say("デザインの一覧", "List of designs"), choices, now);
}

void Editor::openGallery(TileList *&list, const QPushButton *button, const QString &title,
                         const QList<Choice> &choices, int now) {
    if (!list)
        list = new TileList(
            this, title,
            say("見本に触れると、動きを確かめられます。", "Point at a picture to see how it moves."));
    list->fill(choices);
    list->mark(QString::number(now));
    list->open(button);
}

// One of the texts that are there until somebody writes something else.
void Editor::addWords(const QString &label, QLineEdit *input, const std::function<QString()> &written,
                      const QString &back,
                      const std::function<void(const QString &, const void *where)> &write) {
    connect(input, &QLineEdit::textEdited, this, [=](const QString &text) { write(text, input); });
    addSetting(label, input,
               {written, [=] { return input->text() == written(); }, [=] { write(written(), nullptr); },
                back, true});
}

// The cursor stays while somebody types.
void Editor::showWords(const QList<QPair<QLineEdit *, QString>> &all) {
    for (const auto &[input, text] : all)
        if (input->text() != text) {
            input->setText(text);
            input->setCursorPosition(0);
        }
}

FontBox *Editor::addFont(const QString &label, QFontDatabase::WritingSystem letters,
                         const Place<QString> &place) {
    auto box = new FontBox;
    box->word = recommended(say("デザインに合わせる", "As designed"));
    box->setEditable(false);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    box->setWritingSystem(letters);
    connect(box, &QComboBox::activated, this,
            [=, this] { change([&](Edit &e) { place(e) = box->currentText(); }); });
    addSetting(label, box,
               {[] { return QString(); }, [=, this] { return place(edit).isEmpty(); },
                [=, this] { change([&](Edit &e) { place(e).clear(); }); },
                say("デザインに合わせる", "Use the font of the design"), true,
                fromTemplate([=](Edit &a, Edit &b) { place(a) = place(b); }, place)});
    return box;
}

// Text that is typed in one go is a single step to undo.
void Editor::applyTyped(const Edit &next, const void *where) {
    const bool goesOn = where && typing == where && typed.elapsed() < 1500;
    apply(next, !goesOn);
    typing = where;
    typed.start();
}
