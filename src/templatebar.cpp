#include "templatebar.h"

namespace {
// Looks like a list, because it opens one.
class MenuButton : public QPushButton {
  protected:
    void paintEvent(QPaintEvent *) override {
        // The style leaves no room before the text of a button with a menu.
        QStyleOptionButton option;
        initStyleOption(&option);
        const auto words = std::exchange(option.text, {});
        QStylePainter painter(this);
        painter.drawControl(QStyle::CE_PushButton, option);
        const auto role = isEnabled() ? QPalette::WindowText : QPalette::PlaceholderText;
        painter.setPen(palette().color(role));
        const auto room = rect().adjusted(11, 0, -28, 0);
        painter.drawText(room, Qt::AlignLeft | Qt::AlignVCenter,
                         fontMetrics().elidedText(words, Qt::ElideRight, room.width()));
        paintArrow(painter, this);
    }
};

// Right-clicking an entry asks what else to do with it instead of choosing it.
class TemplateMenu : public QMenu {
  public:
    using QMenu::QMenu;
    std::function<void(const QString &key, QPoint)> asked;

  protected:
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton)
            QMenu::mouseReleaseEvent(e);
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        const bool keyboard = e->reason() == QContextMenuEvent::Keyboard;
        auto action = keyboard ? activeAction() : actionAt(e->pos());
        if (action && !action->data().toString().isEmpty())
            asked(action->data().toString(),
                  keyboard ? mapToGlobal(actionGeometry(action).center()) : e->globalPos());
    }
};
} // namespace

TemplateBar::TemplateBar(Templates::Kind k)
    : kind(k), presets(Templates::presets(k)), button(new MenuButton) {
    auto list = new TemplateMenu(this);
    list->asked = [this](const QString &key, QPoint place) { offerDefault(key, place); };
    menu = list;
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    button->setObjectName("menu");
    button->setAutoDefault(false);
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    button->setMenu(menu);
    menu->setToolTipsVisible(true);
    connect(menu, &QMenu::aboutToShow, this, [this] {
        read(); // another window may have changed them
        fill();
    });
    layout->addWidget(button);
    button->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(button, &QWidget::customContextMenuRequested, this, [this](QPoint place) {
        if (!now.isEmpty())
            offerDefault(now, button->mapToGlobal(place));
    });
    note->setObjectName("hint");
    note->setWordWrap(true);
    note->hide();
    layout->addWidget(note);
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    layout->addLayout(row);
    saveButton->setText(say("今の設定を保存", "Save current"));
    saveButton->setToolTip(say("今の設定に名前を付けて、ほかの楽譜でも使えるようにします。",
                               "Gives the current settings a name, to use them for other scores."));
    connect(saveButton, &QPushButton::clicked, this, [this] { save(); });
    removeButton->setText(say("テンプレートを削除", "Delete templates"));
    connect(removeButton, &QPushButton::clicked, this, [this] { remove(); });
    resetButton->setText(say("すべて初期値に戻す", "All defaults"));
    connect(resetButton, &QPushButton::clicked, this, [this] { reset(); });
    for (auto each : {saveButton, removeButton, resetButton})
        each->setAutoDefault(false);
    // What takes something away is less prominent than what adds something.
    removeButton->setObjectName("quiet");
    resetButton->setObjectName("quiet");
    row->addWidget(saveButton);
    row->addWidget(removeButton);
    layout->addWidget(resetButton);
    read();
}

void TemplateBar::read() {
    try {
        own = Templates::own(kind);
    } catch (const QString &) { // told when one is saved
        own.clear();
    }
    removeButton->setEnabled(!own.isEmpty());
    removeButton->setToolTip(
        own.isEmpty() ? say("保存したテンプレートはまだありません。プリセットは削除できません。",
                            "You have not saved any templates yet. Presets cannot be deleted.")
                      : say("保存したテンプレートを選んで削除します。",
                            "Lets you choose which of your templates to delete."));
}

// The one that was chosen last wins if several have the same settings.
void TemplateBar::refresh(bool usual) {
    resetButton->setEnabled(!usual);
    const auto shown = settings();
    now.clear();
    QString name = say("カスタム", "Custom");
    for (const auto &look : presets + own)
        if ((now.isEmpty() || look.key == last) && Templates::apply(kind, shown, look) == shown) {
            now = look.key;
            name = look.name;
        }
    button->setText(name);
    button->setAccessibleName(say("テンプレート: ", "Template: ") + name);
    button->setToolTip(
        say("テンプレートを選ぶと、設定がまとめて変わります。\n"
            "右クリックすると、新しい楽譜で最初に使う「既定」にできます。",
            "A template changes all settings at once.\nRight-click to make one the default "
            "for new scores."));
    if (!(told == shown))
        note->hide();
}

void TemplateBar::tell(const QString &text) {
    note->setText(text);
    note->setVisible(!text.isEmpty());
    told = settings();
}

void TemplateBar::fill() {
    menu->clear();
    const auto heading = [&](const QString &text) { menu->addAction(text)->setEnabled(false); };
    const auto usual = Templates::chosen(kind);
    const auto add = [&](const Templates::Look &look) {
        // Behind the tab is the column for shortcuts.
        const auto mark = look.key == usual ? say("\t既定", "\tDefault") : QString();
        auto action = menu->addAction(QString(look.name).replace("&", "&&") + mark, this,
                                      [this, look] { choose(look); });
        action->setData(look.key);
        action->setToolTip(look.about);
        action->setCheckable(true);
        action->setChecked(look.key == now);
    };
    heading(say("プリセット", "Presets"));
    std::ranges::for_each(presets, add);
    if (!own.isEmpty()) {
        menu->addSeparator();
        heading(say("保存したテンプレート", "Your templates"));
        std::ranges::for_each(own, add);
    }
    menu->addSeparator();
    heading(say("右クリックで既定に設定", "Right-click to set the default"));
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
                         if (menu->isVisible())
                             fill();
                     });
    offer->popup(place);
}

void TemplateBar::choose(const Templates::Look &look) {
    last = look.key;
    chosen(Templates::apply(kind, settings(), look), look);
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
    layout->addWidget(new QLabel(
        kind == Templates::Video ? say("今の設定をテンプレートとして保存します。\n"
                                       "分割と結合、キーフレーム、音声、サムネイルは含みません。",
                                       "Saves the current settings as a template.\n"
                                       "Splits, joins, keyframes, audio and the thumbnail are left out.")
                                 : say("今のサムネイルの設定をテンプレートとして保存します。\n"
                                       "入力した文字と楽譜の場所は含みません。",
                                       "Saves the current settings of the thumbnail as a template.\n"
                                       "The texts and the place in the score are left out.")));
    const auto mine = std::ranges::find(own, last, &Templates::Look::key);
    auto input = new QLineEdit(mine != own.end() ? mine->name : QString());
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
        last = "own/" + typed();
    } catch (const QString &error) {
        showWarning(window(), title, error);
    }
    read();
    refresh(!resetButton->isEnabled());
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
    refresh(!resetButton->isEnabled());
}
