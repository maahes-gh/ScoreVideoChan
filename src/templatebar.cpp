#include "templatebar.h"

static QString sharedFilter() {
    return typeFilter(say("ScoreVideoChanのテンプレート", "ScoreVideoChan template"),
                      {Templates::sharedType});
}

TemplateBar::TemplateBar(Templates::Kind k)
    : kind(k), presets(Templates::presets(k)), button(new MenuButton),
      moreButton(iconButton(
          "more", say("テンプレートの保存、共有、初期化", "Save, share or reset the template"))),
      list(new TileList(this, say("テンプレートの一覧", "List of templates"),
                        say("右クリックすると、新しい楽譜で最初に使う既定のテンプレートにできます。",
                            "Right-click one to make it the default for new scores."),
                        k == Templates::Uprights ? TileList::upright : TileList::wide,
                        k == Templates::Uprights ? 8 : 6)) {
    list->picked = [this](const QString &key) { choose(key); };
    list->asked = [this](const QString &key, QPoint place) { offerDefault(key, place); };
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    line->setSpacing(2);
    layout->addLayout(line);
    button->setObjectName("menu");
    button->setAutoDefault(false);
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(button, &QPushButton::clicked, this, [this] { open(); });
    line->addWidget(button, 1);
    button->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(button, &QWidget::customContextMenuRequested, this, [this](QPoint place) {
        if (!now.isEmpty())
            offerDefault(now, button->mapToGlobal(place));
    });
    moreButton->setFixedSize(33, 33);
    line->addWidget(moreButton);
    connect(moreButton, &QPushButton::clicked, this, [this] {
        read(); // another window may have changed them
        menu->popup(moreButton->mapToGlobal(
            QPoint(moreButton->width() - menu->sizeHint().width(), moreButton->height() + 4)));
    });
    note->setObjectName("hint");
    note->setWordWrap(true);
    note->hide();
    layout->addWidget(note);
    menu->setObjectName("icons");
    menu->setToolTipsVisible(true);
    saveAction = addAction(
        "keep", say("今の設定を保存", "Save current"), [this] { save(); },
        say("今の設定に名前を付けて、ほかの楽譜でも使えるようにします。",
            "Gives the current settings a name, to use them for other scores."));
    removeAction = addAction("bin", say("テンプレートを削除", "Delete templates"), [this] { remove(); });
    menu->addSeparator();
    shareAction = addAction(
        "send", say("今の設定を出力", "Export current"), [this] { share(); },
        say("今の設定を、使っている画像ごと1つのファイルにします。\n"
            "ほかの人に渡すと、同じ見た目を使ってもらえます。",
            "Writes the current settings and their images into one file.\nGive it to "
            "others to share the look."));
    receiveAction = addAction(
        "fetch", say("テンプレートを読み込み", "Import template"),
        [this] {
            const auto file = QFileDialog::getOpenFileName(
                window(), receiveAction->text(),
                lastFolder("templateFolder", QStandardPaths::DownloadLocation), sharedFilter());
            if (file.isEmpty())
                return;
            QSettings().setValue("templateFolder", QFileInfo(file).absolutePath());
            receive(file);
        },
        say("もらったテンプレートのファイル(.svtemplate)を読み込みます。\n"
            "ウィンドウにドロップしても読み込めます。",
            "Reads a template file (.svtemplate) that you were given.\nYou can also "
            "drop it on the window."));
    menu->addSeparator();
    backAction = addAction("undo", {}, [this] {
        if (const auto look = origin())
            choose(look->key);
    });
    resetAction = addAction("reset", say("すべて初期値に戻す", "All defaults"), [this] { reset(); });
    colourIcons();
    read();
}

QAction *TemplateBar::addAction(const QString &shape, const QString &text, std::function<void()> action,
                                const QString &tip) {
    auto entry = menu->addAction(text, this, std::move(action));
    entry->setToolTip(tip);
    shapes[entry] = shape;
    return entry;
}

// Icons do not follow the colours of the program by themselves.
void TemplateBar::colourIcons() {
    for (auto it = shapes.cbegin(); it != shapes.cend(); ++it)
        it.key()->setIcon(lineIcon(it.value(), palette().color(QPalette::WindowText),
                                   palette().color(QPalette::PlaceholderText)));
    setShape(moreButton, "more");
}

void TemplateBar::changeEvent(QEvent *e) {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::PaletteChange)
        colourIcons();
}

void TemplateBar::read() {
    try {
        own = Templates::own(kind);
    } catch (const QString &) { // told when one is saved
        own.clear();
    }
    removeAction->setEnabled(!own.isEmpty());
    removeAction->setToolTip(
        own.isEmpty() ? say("保存したテンプレートはまだありません。プリセットは削除できません。",
                            "You have not saved any templates yet. Presets cannot be deleted.")
                      : say("保存したテンプレートを選んで削除します。",
                            "Lets you choose which of your templates to delete."));
}

const Templates::Look *TemplateBar::find(const QString &key) const {
    for (const auto *looks : {&presets, &own})
        for (const auto &look : *looks)
            if (look.key == key)
                return &look;
    return nullptr;
}

std::optional<Templates::Look> TemplateBar::origin() const {
    auto shown = settings();
    const auto &key = Templates::originIn(kind, shown);
    const auto look = key == Templates::standard ? nullptr : find(key);
    return look ? std::optional(*look) : std::nullopt;
}

std::optional<Back> TemplateBar::back(const Copy &copy, const std::function<QString(Edit &)> &words,
                                      const std::function<void(const Edit &)> &apply) const {
    auto look = origin();
    if (!look)
        return {};
    const auto shown = settings();
    auto next = shown;
    copy(next, look->edit);
    const auto value = words(look->edit);
    return Back{say("テンプレート「%1」の値に戻す", "Use the value of “%1”").arg(look->name) +
                    (value.isEmpty() ? QString() : " (" + value + ")"),
                next == shown, [apply, next] { apply(next); }};
}

// The one that the settings began with wins if several have the same settings.
std::pair<const Templates::Look *, const Templates::Look *>
TemplateBar::origins(const Edit &shown) const {
    auto copy = shown;
    const auto begun = find(Templates::originIn(kind, copy));
    if (begun && Templates::fits(kind, shown, *begun))
        return {begun, begun};
    for (const auto *looks : {&presets, &own})
        for (const auto &look : *looks)
            if (Templates::fits(kind, shown, look))
                return {&look, begun};
    return {nullptr, begun};
}

TemplateBar::Name TemplateBar::nameOf(const Edit &shown) const {
    const auto [same, begun] = origins(shown);
    if (const auto look = same ? same : begun)
        return {QString(look->name).remove(recommended({})), !same, true};
    return {say("カスタム", "Custom"), false, false};
}

void TemplateBar::refresh(bool usual) {
    resetAction->setEnabled(!usual);
    const auto shown = settings();
    const auto [same, begun] = origins(shown);
    now = same ? same->key : QString();
    name = same ? same->name : nameOf(shown).text;
    const auto text = same || !begun ? name : name + say(" (変更あり)", " (changed)");
    button->setText(text);
    button->setAccessibleName(say("テンプレート: ", "Template: ") + text);
    button->setToolTip(
        say("テンプレートを選ぶと、設定がまとめて変わります。\n"
            "右クリックすると、新しい楽譜で最初に使う「既定」にできます。",
            "A template changes all settings at once.\nRight-click to make one the default "
            "for new scores."));
    const auto start = origin();
    backAction->setVisible(start.has_value());
    if (start) {
        backAction->setText(say("「%1」の値に戻す", "Back to “%1”").arg(start->name));
        backAction->setEnabled(!Templates::fits(kind, shown, *start));
    }
    if (!(told == shown))
        note->hide();
}

void TemplateBar::tell(const QString &text) {
    note->setText(text);
    note->setVisible(!text.isEmpty());
    told = settings();
}

void TemplateBar::open() {
    read(); // another window may have changed them
    QList<Choice> choices;
    for (auto look : presets + own) {
        if (kind == Templates::Uprights) // on the video as it is now
            look.edit = Templates::apply(kind, Templates::only(Templates::Video, settings()), look);
        choices.append(
            {look.key, look.name, look.about,
             look.preset ? look.group : say("保存したテンプレート", "Your templates"),
             // The names on the pictures of the thumbnails depend on the language.
             QByteArray::number(int(kind)) + (english ? "e" : "j") +
                 QJsonDocument(encodeEdit(look.edit, Gallery::home())).toJson(QJsonDocument::Compact),
             [kind = kind, look](QSize size, int) {
                 try {
                     return Templates::sample(kind, look, size);
                 } catch (const QString &) { // choosing the template tells what is wrong
                     return QImage();
                 }
             }});
    }
    list->fill(choices);
    list->mark(now, Templates::chosen(kind));
    list->open(button);
}

// The default is used for every score that is opened without a project.
void TemplateBar::offerDefault(const QString &key, QPoint place) {
    auto offer = new QMenu(this);
    offer->setAttribute(Qt::WA_DeleteOnClose);
    const bool usual = Templates::chosen(kind) == key;
    offer->addAction(usual
                         ? say("既定を解除", "No longer the default")
                         : say("既定に設定 (新しい楽譜で最初に使う)", "Set as default (for new scores)"),
                     this, [=, this] {
                         try {
                             Templates::choose(kind, usual ? QString() : key);
                         } catch (const QString &error) {
                             showWarning(window(), "ScoreVideoChan", error);
                         }
                         list->mark(now, Templates::chosen(kind));
                     });
    offer->popup(place);
}

void TemplateBar::choose(const QString &key) {
    if (const auto found = find(key)) {
        const auto look = *found; // the list may be read again meanwhile
        chosen(Templates::apply(kind, settings(), look), look);
    }
}

// Asks for a name. One that is taken already replaces that template.
void TemplateBar::save() {
    const auto shown = settings();
    QDialog dialog(window());
    const auto title = say("テンプレートの保存", "Save template");
    dialog.setWindowTitle(title);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);
    const std::array about{
        say("今の設定をテンプレートとして保存します。\n"
            "分割と結合、キーフレーム、音声、サムネイル、Shortsは含みません。",
            "Saves the current settings as a template.\n"
            "Splits, joins, keyframes, audio, the thumbnail and the Short are left out."),
        say("今のサムネイルの設定をテンプレートとして保存します。\n"
            "入力した文字と楽譜の場所は含みません。",
            "Saves the current settings of the thumbnail as a template.\n"
            "The texts and the place in the score are left out."),
        say("今のShortsの設定をテンプレートとして保存します。\n"
            "入力した文字と出力する範囲は含みません。",
            "Saves the current settings of the Short as a template.\n"
            "The texts and the part to export are left out.")};
    layout->addWidget(new QLabel(about[size_t(kind)]));
    const auto begun = origin();
    auto input = new QLineEdit(begun && !begun->preset ? begun->name : QString());
    input->setMaxLength(60);
    input->setAccessibleName(say("名前", "Name"));
    input->selectAll();
    auto row = new QFormLayout;
    row->addRow(say("名前", "Name"), input);
    layout->addLayout(row);
    auto ok = addCancelAndSave(dialog, layout);
    const auto typed = [input] { return input->text().simplified(); };
    connect(input, &QLineEdit::textChanged, ok, [=] { ok->setEnabled(!typed().isEmpty()); });
    ok->setEnabled(!typed().isEmpty());
    connect(ok, &QPushButton::clicked, &dialog, [&] {
        if (std::ranges::any_of(presets, [&](const auto &look) { return look.name == typed(); })) {
            showWarning(&dialog, title,
                        say("プリセットと同じ名前は使えません。別の名前にしてください。",
                            "This is the name of a preset. Please choose another one."));
            input->setFocus();
            shiver(input);
            return;
        }
        bool taken = false;
        try {
            taken = Templates::contains(kind, typed());
        } catch (const QString &error) {
            showWarning(&dialog, title, error);
            return;
        }
        if (!taken || confirm(&dialog, title,
                              say("同じ名前のテンプレートがあります。上書きしますか?\n",
                                  "There is already a template with this name. Replace it?\n") +
                                  typed(),
                              say("上書き", "Replace")))
            dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted)
        return;
    try {
        Templates::save(kind, typed(), shown);
        read();
        kept("own/" + typed());
    } catch (const QString &error) {
        showWarning(window(), title, error);
    }
}

void TemplateBar::share() {
    const auto base = now.isEmpty() ? say("テンプレート", "Template") : name;
    static const QRegularExpression forbidden("[\\\\/:*?\"<>|]");
    auto file = QDir(lastFolder("templateFolder"))
                    .filePath(QString(base).replace(forbidden, "_") + "." + Templates::sharedType);
    file = QFileDialog::getSaveFileName(window(), shareAction->text(), file, sharedFilter());
    if (file.isEmpty())
        return;
    QSettings().setValue("templateFolder", QFileInfo(file).absolutePath());
    try {
        Templates::share(kind, settings(), file);
        tell(say("「%1」に出力しました。", "Exported to “%1”.").arg(QFileInfo(file).fileName()));
    } catch (const QString &error) {
        showWarning(window(), shareAction->text(), error);
    }
}

// It is one of the own templates from then on, and is used at once if it can be.
void TemplateBar::receive(const QString &file) {
    if (file.isEmpty())
        return;
    try {
        const auto [other, look] = Templates::receive(file);
        read();
        const bool fits = other == kind && isEnabled();
        if (fits)
            choose(look.key);
        const auto done = say("「%1」を読み込みました。", "“%1” was imported.").arg(look.name);
        if (fits) {
            tell(done);
            return;
        }
        const std::array where{
            say("編集画面の「テンプレート」で選べます。", "Choose it in Template beside the preview."),
            say("サムネイルの画面の「テンプレート」で選べます。",
                "Choose it in Template in the window for the thumbnail."),
            say("Shorts動画の画面の「テンプレート」で選べます。",
                "Choose it in Template in the window for Shorts.")};
        QMessageBox box(QMessageBox::Information, receiveAction->text(),
                        done + "\n" + where[size_t(other)], QMessageBox::NoButton, window());
        showBox(box, box.addButton("OK", QMessageBox::AcceptRole));
    } catch (const QString &error) {
        showWarning(window(), receiveAction->text(), error);
    }
}

// Shows the user's own templates. Presets are not listed, because they stay.
void TemplateBar::remove() {
    read(); // another window may have changed them
    if (own.isEmpty())
        return;
    QDialog dialog(window());
    dialog.setWindowTitle(say("テンプレートを削除", "Delete templates"));
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);
    layout->addWidget(new QLabel(say("削除するテンプレートを選んでください。\n"
                                     "削除しても、これまでに編集した動画やサムネイルは変わりません。",
                                     "Choose the templates to delete.\nWork that was done with them does "
                                     "not change.")));
    auto inside = new QWidget;
    auto column = new QVBoxLayout(inside);
    column->setContentsMargins(4, 4, 4, 4);
    column->setSpacing(10);
    QList<CheckBox *> boxes;
    for (const auto &look : own) {
        auto box = new CheckBox(QString(look.name).replace("&", "&&"));
        box->setChecked(look.key == now);
        column->addWidget(box);
        boxes.append(box);
    }
    column->addStretch();
    auto scroll = new QScrollArea; // for those with very many
    scroll->setWidgetResizable(true);
    scroll->setWidget(inside);
    scroll->setMinimumWidth(340);
    scroll->setFixedHeight(qMin(inside->sizeHint().height() + 4, 300));
    layout->addWidget(scroll);
    auto ok = addCancelAndSave(dialog, layout);
    ok->setText(say("削除", "Delete"));
    const auto check = [ok, boxes] { ok->setEnabled(std::ranges::any_of(boxes, &QCheckBox::isChecked)); };
    for (auto box : boxes)
        connect(box, &QCheckBox::toggled, &dialog, check);
    check();
    connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
    if (dialog.exec() != QDialog::Accepted)
        return;
    try {
        for (int i = 0; i < boxes.size(); ++i)
            if (boxes[i]->isChecked())
                Templates::remove(kind, own[i].name);
    } catch (const QString &error) {
        showWarning(window(), "ScoreVideoChan", error);
    }
    read();
    refresh(!resetAction->isEnabled());
}
