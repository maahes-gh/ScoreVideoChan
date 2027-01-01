#include "captiondialog.h"

// The usual names of the parts of a song.
static QStringList partNames() {
    return english ? QStringList{"Intro",  "Verse", "Pre-chorus",   "Chorus", "Interlude",
                                 "Bridge", "Solo",  "Final chorus", "Outro"}
                   : QStringList{"Intro", "Aメロ", "Bメロ",    "サビ",     "間奏",
                                 "Cメロ", "ソロ",  "落ちサビ", "ラスサビ", "Outro"};
}

CaptionDialog::CaptionDialog(QWidget *parent, Data d, const Plan &p, const Caption &c,
                             const CaptionStyle &s)
    : QDialog(parent), data(d), plan(p), caption(factsOf(*d, c)), look(s) {
    setWindowTitle(say("タイトルと概要欄", "Title and description"));
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(24, 20, 24, 20);
    row->setSpacing(24);
    auto panel = new QWidget;
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(panel);
    scroll->setFixedWidth(400);
    row->addWidget(scroll);
    auto fields = new QVBoxLayout(panel);
    fields->setContentsMargins(0, 0, 12, 0);
    fields->setSpacing(4);
    addHeading(fields);
    addFacts(fields);
    addChapters(fields);
    addWords(fields);
    addFooter(fields);
    fields->addStretch();
    FieldLabel::align(panel);
    row->addLayout(buildResult(), 1);
    const int room = parent ? parent->screen()->availableGeometry().height() - 60 : 720;
    resize(980, qMin(760, room));
    refresh();
}

CheckBox *CaptionDialog::addSwitch(QFormLayout *form, const QString &words, bool CaptionStyle::*member) {
    auto box = new CheckBox(words);
    box->setChecked(look.*member);
    connect(box, &QCheckBox::toggled, this, [this, member](bool on) {
        look.*member = on;
        refresh();
    });
    form->addRow(box);
    return box;
}

QPlainTextEdit *CaptionDialog::addLines(QFormLayout *form, const QString &name, const QString &hint,
                                        QString &place) {
    auto input = new QPlainTextEdit(place);
    input->setAccessibleName(name);
    input->setPlaceholderText(hint);
    input->setTabChangesFocus(true);
    input->setFixedHeight(84);
    connect(input, &QPlainTextEdit::textChanged, this, [this, input, &place] {
        place = input->toPlainText();
        refresh();
    });
    form->addRow(input);
    return input;
}

// The names come from the facts below, so there is only a form to be chosen.
void CaptionDialog::addHeading(QVBoxLayout *layout) {
    auto section = new Section(say("動画のタイトル", "Title of the video"), "caption-heading");
    layout->addWidget(section);
    auto form = section->form;
    forms->setAccessibleName(say("形", "Form"));
    forms->letShrink();
    forms->addItems(headingsOf(*data, caption, look));
    forms->setCurrentIndex(qBound(0, look.form, forms->count() - 1));
    connect(forms, &QComboBox::activated, this, [this](int n) {
        look.form = n;
        caption.heading.clear();
        refresh();
    });
    const Usual first{[this] { return forms->itemText(0); }, [this] { return look.form == 0; },
                      [this] {
                          look.form = 0;
                          refresh();
                      }};
    auto label = new FieldLabel(say("形", "Form"), {});
    label->setBuddy(forms);
    form->addRow(label, forms);
    offerUsual(forms, first);
    auto kind = new ComboBox;
    kind->setEditable(true);
    kind->setInsertPolicy(QComboBox::NoInsert);
    kind->setCompleter(nullptr);
    kind->addItems(
        english ? QStringList{"Piano score", "Sheet music", "Piano arrangement", "Piano tutorial",
                              "Piano MIDI"}
                : QStringList{"ピアノ楽譜", "楽譜動画", "楽譜付き", "ピアノアレンジ", "ピアノMIDI"});
    kind->setCurrentIndex(-1);
    kind->setEditText(look.kind);
    kind->lineEdit()->setPlaceholderText(say("なし", "None"));
    kind->setToolTip(
        say("動画の種類を表す言葉です。次の曲でも同じものを使います。空にすると付きません。",
            "Tells what kind of video it is. The next piece gets the same. Leave it empty to "
            "have none."));
    connect(kind, &QComboBox::editTextChanged, this, [this](const QString &words) {
        look.kind = words;
        refresh();
    });
    auto other = new FieldLabel(say("種類", "Kind"), {});
    other->setBuddy(kind);
    form->addRow(other, kind);
}

void CaptionDialog::addFacts(QVBoxLayout *layout) {
    auto section = new Section(say("曲の情報", "The piece"), "caption-facts");
    layout->addWidget(section);
    auto form = section->form;
    addSwitch(form, say("曲名と作者を載せる", "Title and authors"), &CaptionStyle::facts);
    const auto first = factsOf(*data, {});
    for (const auto &[name, member] : {std::pair{say("タイトル", "Title"), &Caption::title},
                                       {say("サブタイトル", "Subtitle"), &Caption::subtitle},
                                       {say("作詞", "Lyrics"), &Caption::lyricist},
                                       {say("作曲", "Composer"), &Caption::composer},
                                       {say("編曲", "Arranger"), &Caption::arranger}}) {
        auto input = new QLineEdit(caption.*member);
        input->setCursorPosition(0);
        const auto usual = first.*member;
        const Usual back{[usual] { return usual; }, [input, usual] { return input->text() == usual; },
                         [input, usual] { input->setText(usual); },
                         say("楽譜の文字に戻す", "Use the text of the score"), true};
        auto label = new FieldLabel(name, back.now);
        label->setBuddy(input);
        form->addRow(label, input);
        offerUsual(label, back);
        offerUsual(input, back);
        connect(input, &QLineEdit::textChanged, this, [this, member, label](const QString &words) {
            caption.*member = words;
            caption.named = true;
            label->check();
            refresh();
        });
    }
    auto details = addSwitch(form, say("調、テンポ、拍子を載せる", "Key, tempo and time signature"),
                             &CaptionStyle::details);
    details->setToolTip(detailsOf(*data));
}

void CaptionDialog::addWords(QVBoxLayout *layout) {
    auto section = new Section(say("ひとこと", "Comment"), "caption-comment");
    layout->addWidget(section);
    addLines(section->form, say("ひとこと", "Comment"),
             say("この曲だけの紹介文を書きます。", "Something about this piece only."), caption.comment);
}

void CaptionDialog::addFooter(QVBoxLayout *layout) {
    auto section = new Section(say("いつもの文", "Usual text"), "caption-footer");
    layout->addWidget(section);
    addLines(section->form, say("いつもの文", "Usual text"),
             say("SNSのリンクやハッシュタグなど。どの曲の概要欄にも入ります。",
                 "Links, hashtags and so on. It goes into the description of every piece."),
             look.footer);
}

void CaptionDialog::addChapters(QVBoxLayout *layout) {
    auto section = new Section(say("チャプター", "Chapters"), "caption-chapters");
    layout->addWidget(section);
    auto form = section->form;
    addSwitch(form, say("タイムスタンプを載せる", "Time stamps"), &CaptionStyle::chapters);
    if (data->music.marks.isEmpty()) {
        auto hint =
            new QLabel(!data->printed() ? say("このMIDIには、区間の名前になるマーカーがありません。",
                                              "This MIDI file has no markers that would name its parts.")
                                        : say("この楽譜にはリハーサルマークがありません。\nMuseScoreで付"
                                              "けてから開き直すと、ここに並び"
                                              "ます。",
                                              "This score has no rehearsal marks.\nAdd them in MuseScore "
                                              "and open it again to see them "
                                              "here."));
        hint->setObjectName("field");
        hint->setWordWrap(true);
        form->addRow(hint);
        return;
    }
    auto table = new QWidget; // a bare grid would not get its height from the form
    auto grid = new QGridLayout(table);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(6);
    grid->setColumnStretch(1, 1);
    form->addRow(table);
    auto unnamed = caption;
    unnamed.names.clear();
    const auto usual = chaptersOf(*data, plan, unnamed);
    for (int i = 0; i < usual.size(); ++i) {
        const auto &chapter = usual[i];
        auto used = new CheckBox(stampOf(chapter.seconds));
        used->setChecked(!caption.without.contains(chapter.mark));
        used->setToolTip(
            say("外すと、このチャプターを載せません。", "Clear it to leave this chapter out."));
        auto name = new ComboBox;
        name->setEditable(true);
        name->setInsertPolicy(QComboBox::NoInsert);
        name->addItems(partNames());
        name->setCompleter(nullptr);
        name->setMinimumHeight(32);
        name->setAccessibleName(say("%1のチャプター名", "Name of the chapter at %1").arg(used->text()));
        name->setCurrentIndex(-1);
        name->setEditText(caption.names.value(chapter.mark, chapter.name));
        name->lineEdit()->setPlaceholderText(chapter.name); // as in the score, once it is cleared
        grid->addWidget(used, i, 0);
        grid->addWidget(name, i, 1);
        rows.append({chapter.mark, used, name});
        connect(used, &QCheckBox::toggled, this, [this, mark = chapter.mark](bool on) {
            if (on)
                caption.without.remove(mark);
            else
                caption.without.insert(mark);
            refresh();
        });
        connect(name, &QComboBox::editTextChanged, this,
                [this, mark = chapter.mark, usual = chapter.name](const QString &words) {
                    if (words.trimmed().isEmpty() || words == usual)
                        caption.names.remove(mark);
                    else
                        caption.names[mark] = words;
                    refresh();
                });
    }
    addSwitch(form, say("10秒未満の区間を前とまとめる", "Join sections under 10 seconds"),
              &CaptionStyle::tidy)
        ->setToolTip(say("YouTubeがチャプターとして表示するのは、すべての区間が10秒以上のときだけです。",
                         "YouTube only shows chapters if each of them takes at least 10 seconds."));
}

QVBoxLayout *CaptionDialog::buildResult() {
    auto layout = new QVBoxLayout;
    layout->setSpacing(10);
    const Usual made{[this] { return forms->currentText(); },
                     [this] { return caption.heading.isEmpty(); },
                     [this] {
                         caption.heading.clear();
                         refresh();
                     },
                     say("自動で作ったタイトルに戻す", "Use the title that was made"), true};
    headingLabel = new FieldLabel(say("タイトル", "Title"), made.now);
    headingLabel->setBuddy(heading);
    heading->setToolTip(say("曲の情報から作ったタイトルです。ここで書き換えることもできます。",
                            "Made from the facts about the piece. It can be changed here."));
    offerUsual(headingLabel, made);
    offerUsual(heading, made);
    connect(heading, &QLineEdit::textEdited, this, [this](const QString &words) {
        caption.heading = words.trimmed() == forms->currentText() ? QString() : words;
        refresh();
    });
    connect(heading, &QLineEdit::editingFinished, this, &CaptionDialog::refresh);
    auto line = new QHBoxLayout;
    line->setSpacing(10);
    line->addWidget(headingLabel);
    line->addWidget(heading, 1);
    auto copy = new QPushButton(say("コピー", "Copy"));
    copy->setAutoDefault(false);
    copy->setAccessibleName(say("タイトルをコピー", "Copy the title"));
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(headingOf(*data, caption, look));
        length->setText(say("タイトルをコピーしました。", "The title was copied."));
    });
    line->addWidget(copy);
    layout->addLayout(line);
    length->setObjectName("field");
    layout->addWidget(length);
    layout->addSpacing(6);
    text->setReadOnly(true);
    text->setAccessibleName(say("できあがった概要欄", "The finished description"));
    layout->addWidget(text, 1);
    count->setObjectName("field");
    layout->addWidget(count);
    note->setWordWrap(true);
    layout->addWidget(note);
    auto buttons = new QHBoxLayout;
    layout->addLayout(buttons);
    buttons->addStretch();
    const auto add = [&](const QString &words, auto action) {
        auto button = new QPushButton(words);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, action);
        buttons->addWidget(button);
        return button;
    };
    add(say("閉じる", "Close"), [this] { accept(); });
    add(say("ファイルに保存", "Save as file"), [this] {
        const auto both = headingOf(*data, caption, look) + "\n\n" + text->toPlainText();
        if (const auto told = save(both); !told.isEmpty())
            count->setText(told);
    });
    setPrimary(add(say("概要欄をコピー", "Copy description"),
                   [this] {
                       QApplication::clipboard()->setText(text->toPlainText());
                       count->setText(say("コピーしました。動画の説明欄に貼り付けてください。",
                                          "Copied. Paste it into the description of the video."));
                   }),
               "goal");
    return layout;
}

void CaptionDialog::refresh() {
    constexpr int most = 5000; // what YouTube takes
    const auto titles = headingsOf(*data, caption, look);
    auto list = static_cast<QListView *>(forms->view());
    for (int i = 0; i < titles.size(); ++i) {
        forms->setItemText(i, titles[i]);
        // Without all the names, some forms are the same.
        list->setRowHidden(i, titles.indexOf(titles[i]) < i);
    }
    forms->setCurrentIndex(qBound(0, look.form, int(titles.size()) - 1));
    // Whoever has just emptied it is about to write something else.
    heading->setPlaceholderText(forms->currentText());
    if (!heading->hasFocus() || (caption.heading.isEmpty() && !heading->text().isEmpty()))
        if (const auto now = caption.heading.isEmpty() ? forms->currentText() : caption.heading;
            heading->text() != now) {
            heading->setText(now);
            heading->setCursorPosition(0);
        }
    headingLabel->check();
    const int letters = int(headingOf(*data, caption, look).size());
    length->setText(letters > longestHeading ? say("%1文字。YouTubeのタイトルに入るのは%2文字までです。",
                                                   "%1 characters. YouTube takes up to %2 for a title.")
                                                   .arg(letters)
                                                   .arg(longestHeading)
                                             : say("%1文字", "%1 characters").arg(letters));
    const auto words = captionOf(*data, plan, caption, look);
    if (words != text->toPlainText()) {
        const int place = text->verticalScrollBar()->value();
        text->setPlainText(words);
        text->verticalScrollBar()->setValue(place);
    }
    const auto chapters = chosenChapters(*data, plan, caption, look.tidy);
    const bool listed = chapters.size() > 1; // a single one says nothing
    bool joined = false;
    for (const auto &[mark, used, name] : rows) {
        const bool shown = std::ranges::find(chapters, mark, &Chapter::mark) != chapters.end();
        used->setEnabled(look.chapters);
        name->setEnabled(look.chapters && shown && listed); // a name that appears nowhere would puzzle
        joined |= used->isChecked() && !shown;
    }
    count->setText(say("%1文字", "%1 characters").arg(words.size()));
    QStringList told;
    if (words.size() > most)
        told.append(say("YouTubeの説明欄に入るのは%1文字までです。", "YouTube takes up to %1 characters.")
                        .arg(most));
    if (look.chapters && joined && !listed)
        told.append(say("10秒未満の区間をまとめると1つだけになるので、タイムスタンプを載せていません。",
                        "Only one section is left once those under 10 seconds are joined, so there are "
                        "no timestamps."));
    else if (look.chapters && joined)
        told.append(say("名前を薄く表示した区間は、10秒未満なので前か次の区間とまとめています。",
                        "Sections with a dimmed name take less than 10 seconds and are joined with "
                        "the one before or after."));
    if (look.chapters && listed && !showsChapters(chapters, seconds())) {
        const bool few = chapters.size() < Chapter::fewest;
        told.append(
            few ? say("YouTubeでチャプターとして表示するには、3つ以上必要です。",
                      "YouTube needs at least 3 of them to show chapters.")
                : say("10秒未満の区間があるため、YouTubeではチャプターとして表示されません。",
                      "A section takes less than 10 seconds, so YouTube does not show chapters."));
        // Only where that is enough
        if (!few && showsChapters(chosenChapters(*data, plan, caption, true), seconds()))
            told.last() += say("「10秒未満の区間を前とまとめる」をオンにすると表示されます。",
                               " Turn on Join sections under 10 seconds to get them.");
    }
    if (plan.from > 0 || plan.to < plan.duration)
        told.append(say("時間は、通常動画で選んだ出力範囲に合わせています。",
                        "The times belong to the part that was chosen for the video."));
    note->setText(told.join('\n'));
    note->setVisible(!told.isEmpty());
}
