#include "partdialog.h"

template <class S>
PartDialog<S>::PartDialog(QWidget *parent, const S &s, QSize picture, Pose S::*third, Range sizes,
                          const QString &k)
    : QDialog(parent), settings(s), size(picture), poses{&S::titlePose, &S::subtitlePose, third},
      thirdSizes(sizes), sections(k) {
    canvas->shape = size;
}

template <class S> void PartDialog<S>::build(QSize smallestCanvas, QSize window) {
    if (!settings.named)
        settings = written();
    recorded = settings;
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(24, 20, 24, 20);
    row->setSpacing(24);
    canvas->setMinimumSize(smallestCanvas);
    canvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    connectCanvas();
    left->setSpacing(8);
    left->insertWidget(0, canvas, 1); // above what is there already
    buildHistory();
    row->addLayout(left, 1);
    auto side = new QWidget;
    side->setFixedWidth(352);
    auto panel = new QWidget; // scrolls on small screens
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(panel);
    glideWheel(scroll);
    auto layout = new QVBoxLayout(side);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    row->addWidget(side);
    layout->addWidget(scroll, 1);
    auto fields = new QVBoxLayout(panel);
    fields->setContentsMargins(0, 0, 12, 0);
    fields->setSpacing(4);
    buildSettings(fields);
    FieldLabel::align(panel);
    note->setWordWrap(true);
    layout->addWidget(note);
    buildButtons(layout);
    // The desktop may be smaller than all settings together.
    const auto parent = parentWidget();
    const int room = parent ? parent->screen()->availableGeometry().height() - 60 : 720;
    resize(window.width(), qMin(qMax(panel->sizeHint().height() + 140, window.height()), room));
    qApp->installEventFilter(this);
    showSettings();
    canvas->setFocus();
}

template <class S> void PartDialog<S>::buildHistory() {
    tools->setSpacing(0);
    left->addLayout(tools);
    auto guides =
        iconButton("guides", say("ガイドに吸着\nドラッグ中に、4等分の線、余白、もう一方の文字の端と"
                                 "中央に吸着します。",
                                 "Stick to guides\nWhile dragging, parts stop at quarters of the "
                                 "picture, the margins, and the sides and middle of the other "
                                 "text."));
    guides->setCheckable(true);
    canvas->guides = QSettings().value("guides", true).toBool();
    guides->setChecked(canvas->guides);
    connect(guides, &QPushButton::toggled, this, [this](bool on) {
        canvas->guides = on;
        QSettings().setValue("guides", on);
    });
    tools->addWidget(guides);
    tools->addStretch();
    undoButton = iconButton("undo", say("元に戻す (Ctrl+Z)", "Undo (Ctrl+Z)"));
    setKey(undoButton, QKeySequence::Undo, this);
    connect(undoButton, &QPushButton::clicked, this, [this] { history(true); });
    redoButton = iconButton("redo", say("やり直す (Ctrl+Y)", "Redo (Ctrl+Y)"));
    setKey(redoButton, QKeySequence::Redo, this);
    connect(redoButton, &QPushButton::clicked, this, [this] { history(false); });
    tools->addWidget(undoButton);
    tools->addWidget(redoButton);
}

// An input with the focus would take back its own text instead of the last change.
// Only a number that is being typed is not a change yet.
template <class S> bool PartDialog<S>::eventFilter(QObject *object, QEvent *event) {
    auto widget = isHistoryKey(event) ? qobject_cast<QWidget *>(object) : nullptr;
    auto spin = dynamic_cast<SpinBox *>(widget);
    return widget && widget->window() == this && !(spin && spin->typing());
}

template <class S> void PartDialog<S>::connectCanvas() {
    canvas->setFocusPolicy(Qt::ClickFocus);
    canvas->menu = [this](Part part, QPoint place) { offerPlace(part, place); };
    canvas->released = [this] {
        dragging = false;
        running = Single;
    };
    canvas->grabbed = [this](Part part) {
        dragging = true;
        running = Single; // the first movement is a new step
        taken = areaOf(part);
        start = settings.*poses[part];
        if (!painting)
            start.zoom = canvas->spot(part).zoom;
    };
    canvas->moved = [this](Part part, QPointF way, double reach) {
        if (part == Thumbnail::Figure)
            moveThird(way, reach);
        else
            movePart(part, way, reach);
        showSettings(Dragging);
    };
    canvas->sized = [this](Part part, double wider) {
        // From the side that stays. Tiny texts must not jump.
        const int side = canvas->spot(part).align;
        const double width = qMax(20., taken.width() / (side == Wording::Centre ? 2 : 1));
        const auto &[low, high] = part == Thumbnail::Figure ? thirdSizes : textZoom;
        (settings.*poses[part]).zoom = qBound(
            low, qRound(start.zoom * (1 + (side == Wording::Right ? -wider : wider) / width)), high);
        showSettings(Dragging);
    };
    canvas->nudged = [this](Part part, QPoint steps) { nudge(part, steps); };
}

// Where a part is. The picture may still show it as it was
// before the last change.
template <class S> QRectF PartDialog<S>::areaOf(Part part) const {
    const auto &spot = canvas->spot(part);
    auto area = spot.area;
    if (!painting || area.isEmpty())
        return area;
    const auto &pose = settings.*poses[part];
    area.setSize(area.size() * pose.zoom / qMax(1, spot.zoom));
    if (part == Thumbnail::Figure)
        return area;
    if (pose.x != Wording::automatic)
        area.moveLeft(size.width() * pose.x / 1000. - area.width() * settings.*aligns[part] / 2);
    if (pose.y != Wording::automatic)
        area.moveTop(size.height() * pose.y / 1000.);
    return area;
}

// Turns the automatic place of a text into numbers. It stays where it is.
template <class S> void PartDialog<S>::freeze(Part part, bool x, bool y) {
    const auto area = areaOf(part);
    auto &pose = settings.*poses[part];
    if (area.isEmpty())
        return;
    if (x && pose.x == Wording::automatic) {
        const int side = settings.*aligns[part] = canvas->spot(part).align;
        pose.x = qRound((area.left() + area.width() * side / 2) * 1000 / size.width());
    }
    if (y && pose.y == Wording::automatic)
        pose.y = qRound(area.top() * 1000 / size.height());
}

template <class S> void PartDialog<S>::movePart(Part part, QPointF way, double reach) {
    // Once one text is moved, the other one no longer follows its size.
    freezeTexts();
    const auto other = areaOf(part == Thumbnail::Title ? Thumbnail::Subtitle : Thumbnail::Title);
    const auto guides = [&](double low, double length, double whole, double between) {
        constexpr int margin = 50;
        QList<Guide> all{{250}, {500}, {750}, {margin, Guide::Low}, {1000 - margin, Guide::High}};
        const auto tenths = [&](double at) { return qRound(at * 1000 / whole); };
        if (!other.isEmpty()) {
            all.append({tenths(low), Guide::Low});
            all.append({tenths(low + length / 2), Guide::Middle});
            all.append({tenths(low + length), Guide::High});
            if (between > 0) { // above and below, as far away as automatic texts are
                all.append({tenths(low + length + between), Guide::Low});
                all.append({tenths(low - between), Guide::High});
            }
        }
        return all;
    };
    // The whole text stays visible.
    const double x0 = qMax(0., qMin(taken.left() + way.x(), size.width() - taken.width()));
    const double y0 = qMax(0., qMin(taken.top() + way.y(), size.height() - taken.height()));
    auto &pose = settings.*poses[part];
    auto &side = settings.*aligns[part];
    const auto x = snapTo(guides(other.left(), other.width(), size.width(), 0), x0 * 1000 / size.width(),
                          taken.width() * 1000 / size.width(), side, reach * 1000 / size.width());
    const auto y = snapTo(guides(other.top(), other.height(), size.height(), Thumbnail::between),
                          y0 * 1000 / size.height(), taken.height() * 1000 / size.height(), 0,
                          reach * 1000 / size.height());
    pose.x = qBound(0, x.at, 1000);
    side = x.side; // a text that sticks with its right side stays there when it gets longer
    pose.y = qBound(0, qRound(y.at - taken.height() * 1000 / size.height() * y.side / 2), 1000);
    canvas->setLines(x.line, y.line);
}

template <class S> void PartDialog<S>::nudge(Part part, QPoint steps) {
    auto &pose = settings.*poses[part];
    if (part == Thumbnail::Figure) {
        pose.x = qBound(-100, pose.x + steps.x(), 100);
        pose.y = qBound(-100, pose.y + steps.y(), 100);
    } else {
        freezeTexts();
        const auto area = areaOf(part);
        const double hidden = area.width() * settings.*aligns[part] / 2; // left of the place
        const auto within = [](int at, double low, double high, double whole) {
            return qBound(qRound(low * 1000 / whole), at, qMax(0, qRound(high * 1000 / whole)));
        };
        pose.x =
            within(pose.x + steps.x() * 5, hidden, size.width() - area.width() + hidden, size.width());
        pose.y = within(pose.y + steps.y() * 5, 0, size.height() - area.height(), size.height());
    }
    goOn(canvas);
    showSettings(Typing);
}

// The text stays where it is. Its lines and later changes follow the new side.
template <class S> void PartDialog<S>::align(Part part, int side) {
    freeze(part, true, false);
    auto &now = settings.*aligns[part];
    auto &pose = settings.*poses[part];
    if (pose.x == Wording::automatic) // nothing is written yet
        pose.x = std::array{50, 500, 950}[size_t(side)];
    else
        pose.x = qBound(0, qRound(pose.x + areaOf(part).width() * 1000 / size.width() * (side - now) / 2),
                        1000);
    now = side;
    showSettings();
}

// Small changes at the same place in quick succession are one step to undo.
template <class S> void PartDialog<S>::goOn(const void *where) {
    if (typing != where || typed.elapsed() > 1500)
        running = Single;
    typing = where;
    typed.start();
}

// The place of a text is that of the side which its alignment names.
template <class S> PartDialog<S>::Copy PartDialog<S>::copyPlace(Part part) const {
    return [this, part](S &a, S &b) {
        auto &to = a.*poses[part];
        const auto &from = b.*poses[part];
        to = {to.zoom, from.x, from.y};
        if (part != Thumbnail::Figure)
            a.*aligns[part] = b.*aligns[part];
    };
}

// Goes back to the usual place or size of a part, or to those of the template.
template <class S> void PartDialog<S>::offerPlace(Part part, QPoint where) {
    auto list = new QMenu(this);
    list->setAttribute(Qt::WA_DeleteOnClose);
    const Copy zoom = [pose = poses[part]](S &a, S &b) { (a.*pose).zoom = (b.*pose).zoom; };
    for (const auto &[usual, what, copy] :
         {std::tuple{say("大きさを初期値に戻す", "Use default size"), say("大きさ", "size"), zoom},
          std::tuple{say("位置を初期値に戻す", "Use default position"), say("位置", "position"),
                     copyPlace(part)}}) {
        S first;
        auto next = settings;
        copy(next, first);
        list->addAction(usual, this,
                        [this, next] {
                            settings = next;
                            showSettings();
                        })
            ->setEnabled(!(next == settings));
        if (const auto other = back(copy, [what](S &) { return what; }))
            list->addAction(other->words, this, other->set)->setEnabled(!other->now);
    }
    list->popup(where);
}

template <class S>
void PartDialog<S>::addSetting(QFormLayout *form, const QString &text, QWidget *input,
                               const Usual &usual) {
    auto label = new FieldLabel(text, usual.now);
    labels.append(label);
    label->setBuddy(input);
    if (auto box = dynamic_cast<ComboBox *>(input))
        box->letShrink();
    form->addRow(label, input);
    for (auto widget : {static_cast<QWidget *>(label), input})
        offerUsual(widget, usual);
}

template <class S>
SpinBox *PartDialog<S>::addSpin(Range range, int step, const QString &name, Number number,
                                const QString &unit) {
    auto spin = new SpinBox(range, step, unit);
    spin->setAccessibleName(name);
    spin->setKeyboardTracking(false); // a number counts when it is complete
    S first;
    spin->setUsual(number(first), say("推奨", "default"));
    connect(spin, &QSpinBox::valueChanged, this, [this, number](int value) {
        if (updating)
            return;
        number(settings) = value;
        changed(dragging ? Dragging : Single);
    });
    inputs.append([this, spin, number] { spin->setValue(number(settings)); });
    return spin;
}

// The settings hold the index of the name.
template <class S>
ComboBox *PartDialog<S>::addChoice(QFormLayout *form, const QString &label, const QStringList &names,
                                   Number number) {
    auto box = new ComboBox;
    box->addItems(names);
    connect(box, &QComboBox::activated, this, [this, number](int choice) {
        number(settings) = choice;
        changed();
    });
    inputs.append([this, box, number] { box->setCurrentIndex(number(settings)); });
    S first;
    const int usual = number(first);
    addSetting(form, label, box,
               {[=] { return names[usual]; },
                [=, this] { return number(settings) == usual; },
                [=, this] {
                    number(settings) = usual;
                    showSettings();
                },
                {},
                false,
                [=, this] {
                    return back([number](S &a, S &b) { number(a) = number(b); },
                                [=](S &s) { return names[number(s)]; });
                }});
    return box;
}

template <class S> Usual PartDialog<S>::usualOf(SpinBox *box, Number number, const Copy &alsoCopied) {
    return {[box] { return box->words(box->usual()); },
            [box] { return !box->isEnabled() || box->value() == box->usual(); },
            [box] { box->setValue(box->usual()); },
            {},
            false,
            [=, this]() -> std::optional<Back> {
                if (!box->isEnabled())
                    return {};
                return back(
                    [=](S &a, S &b) {
                        number(a) = number(b);
                        if (alsoCopied)
                            alsoCopied(a, b);
                    },
                    [=](S &s) { return box->words(number(s)); });
            }};
}

// The size and the position of a part.
template <class S> void PartDialog<S>::addPlace(QFormLayout *form, Part part, const QString &name) {
    const auto number = [pose = poses[part]](int Pose::*member) -> Number {
        return [pose, member](S &c) -> int & { return c.*pose.*member; };
    };
    const auto spin = [&](Range range, int step, const QString &what, int Pose::*member) {
        return addSpin(range, step, name + " " + what, number(member));
    };
    const bool figure = part == Thumbnail::Figure;
    const auto large = say("大きさ", "Size");
    const Range positions{figure ? -100 : Wording::automatic, figure ? 100 : 1000};
    auto &place = places[part];
    const int step = figure ? 1 : 10;
    place = {spin(figure ? thirdSizes : textZoom, 5, large, &Pose::zoom),
             spin(positions, step, say("横位置", "Horizontal"), &Pose::x),
             spin(positions, step, say("縦位置", "Vertical"), &Pose::y)};
    for (auto [box, axis] : {std::pair{place.x, say("横 ", "X ")}, {place.y, say("縦 ", "Y ")}}) {
        box->setPrefix(axis);
        if (!figure) {
            box->setTenths();
            box->setSpecialValueText(axis + say("自動", "auto"));
            box->origin = [this, part, sideways = box == place.x] {
                const auto area = areaOf(part);
                const double hidden = area.width() * settings.*aligns[part] / 2;
                return qRound(sideways ? (area.left() + hidden) * 1000 / size.width()
                                       : area.top() * 1000 / size.height());
            };
        }
        box->setUsual(box->usual(), say("自動", "auto"));
        const bool sideways = box == place.x;
        Copy side;
        if (sideways && !figure)
            side = [align = aligns[part]](S &a, S &b) { a.*align = b.*align; };
        offerUsual(box, usualOf(box, number(sideways ? &Pose::x : &Pose::y), side));
    }
    addSetting(form, large, place.zoom, usualOf(place.zoom, number(&Pose::zoom)));
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    row->addWidget(place.x, 1);
    row->addWidget(place.y, 1);
    auto label = new FieldLabel(say("位置", "Position"), [place] {
        return !place.x->isEnabled() ||
               (place.x->value() == place.x->usual() && place.y->value() == place.y->usual());
    });
    labels.append(label);
    form->addRow(label, row);
}

// Left, centre or right, by three buttons.
template <class S> void PartDialog<S>::addAlignment(QFormLayout *form, Part part, const QString &name) {
    auto row = new QHBoxLayout;
    row->setSpacing(2);
    const std::array tips{say("左揃え", "Align left"), say("中央揃え", "Centre"),
                          say("右揃え", "Align right")};
    const std::array shapes{"left", "centre", "right"};
    for (int side = 0; side < 3; ++side) {
        auto button = iconButton(shapes[size_t(side)], tips[size_t(side)]);
        button->setAccessibleName(name + " " + tips[size_t(side)]);
        button->setFixedSize(38, 30);
        button->setCheckable(true);
        row->addWidget(button);
        connect(button, &QPushButton::clicked, this, [=, this] { align(part, side); });
        inputs.append([=, this] { button->setChecked(settings.*aligns[part] == side); });
    }
    row->addStretch();
    auto label = new FieldLabel(say("揃え", "Align"),
                                [=, this] { return settings.*aligns[part] == S{}.*aligns[part]; });
    labels.append(label);
    form->addRow(label, row);
}

template <class S>
QList<SpinBox *> PartDialog<S>::addPair(QFormLayout *form, const QString &text,
                                        std::pair<QString, Number> first,
                                        std::pair<QString, Number> second, const QString &tip) {
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    QList<SpinBox *> boxes;
    for (const auto &[name, number] : {first, second}) {
        auto box = addSpin({0, 100}, 5, text + " " + name, number);
        box->setPrefix(name + " ");
        box->setToolTip(tip);
        offerUsual(box, usualOf(box, number));
        row->addWidget(box, 1);
        boxes.append(box);
    }
    auto label = new FieldLabel(text, [boxes] {
        return std::ranges::all_of(boxes, [](auto box) { return box->value() == box->usual(); });
    });
    label->setToolTip(tip);
    labels.append(label);
    form->addRow(label, row);
    return boxes;
}

template <class S>
void PartDialog<S>::addText(QFormLayout *form, QLineEdit *input, QString Wording::*field) {
    connect(input, &QLineEdit::textEdited, this, [this, input, field](const QString &text) {
        settings.*field = text;
        settings.named = true;
        goOn(input);
        changed(Typing);
    });
    inputs.append([this, input, field] {
        input->setText(settings.*field);
        input->setCursorPosition(0);
    });
    addSetting(form, say("文字", "Text"), input,
               {[this, field] { return written().*field; },
                [this, field] { return settings.*field == written().*field; },
                [this, field] {
                    settings.*field = written().*field;
                    showSettings();
                },
                say("楽譜の文字に戻す", "Use the text of the score"), true});
}

template <class S>
void PartDialog<S>::addFont(QFormLayout *form, const QString &label, QFontDatabase::WritingSystem letters,
                            const QString &usual, QString Wording::*field) {
    auto box = new FontBox;
    box->usual = usual;
    box->setEditable(false);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(box, &QFontComboBox::currentFontChanged, this, [this, field, usual](const QFont &chosen) {
        if (updating)
            return;
        settings.*field = chosen.family() == usual ? QString() : chosen.family();
        changed();
    });
    inputs.append([this, box, letters, usual, field] {
        box->show((settings.*field).isEmpty() ? usual : settings.*field, letters);
    });
    addSetting(form, label, box,
               {[usual] { return usual; },
                [this, field, usual] { return (settings.*field).isEmpty() || settings.*field == usual; },
                [this, field] {
                    (settings.*field).clear();
                    showSettings();
                },
                {},
                false,
                [=, this] {
                    return back([field](S &a, S &b) { a.*field = b.*field; },
                                [=](S &s) { return (s.*field).isEmpty() ? usual : s.*field; });
                }});
}

template <class S>
Section *PartDialog<S>::addSection(QVBoxLayout *layout, const QString &name, const QString &key) {
    auto section = new Section(name, sections + "-" + key);
    layout->addWidget(section);
    return section;
}

template <class S> void PartDialog<S>::addTexts(QVBoxLayout *layout) {
    for (auto [name, input, field, part] :
         {std::tuple{say("タイトル", "Title"), title, &Wording::title, Thumbnail::Title},
          std::tuple{say("サブタイトル", "Subtitle"), subtitle, &Wording::subtitle,
                     Thumbnail::Subtitle}}) {
        auto form = addSection(layout, name, part == Thumbnail::Title ? "title" : "subtitle")->form;
        input->setAccessibleName(name);
        addText(form, input, field);
        addPlace(form, part, name);
        addAlignment(form, part, name);
    }
}

template <class S>
QFormLayout *PartDialog<S>::addFonts(QVBoxLayout *layout, const QStringList &choices,
                                     std::function<int()> automatic, std::function<void(int)> set,
                                     const QString &tip) {
    auto form = addSection(layout, say("文字の配置とフォント", "Text position and fonts"), "fonts")->form;
    auto place = new ComboBox;
    place->addItems(choices);
    place->addItem(say("手動", "By hand"));
    place->setToolTip(tip);
    const auto hand = int(choices.size());
    const auto choose = [=, this](int choice) {
        for (auto part : textParts) {
            if (choice == hand) {
                freeze(part);
                continue;
            }
            auto &pose = settings.*poses[part];
            pose.x = pose.y = Wording::automatic;
            settings.*aligns[part] = S{}.*aligns[part];
        }
        if (choice != hand)
            set(choice);
        showSettings();
    };
    connect(place, &QComboBox::activated, this, choose);
    const auto now = [=, this] {
        for (auto part : textParts)
            if (const auto &pose = settings.*poses[part];
                pose.x != Wording::automatic || pose.y != Wording::automatic)
                return hand;
        return automatic();
    };
    inputs.append([=] { place->setCurrentIndex(now()); });
    addSetting(form, say("配置", "Position"), place,
               {[=] { return choices.first(); }, [=] { return now() == 0; }, [=] { choose(0); }});
    addFont(form, say("日本語", "Japanese"), QFontDatabase::Japanese, japaneseFont, &Wording::japanese);
    addFont(form, say("英数字", "Latin"), QFontDatabase::Latin, latinFont, &Wording::latin);
    return form;
}

template <class S> void PartDialog<S>::showSettings(Step step) {
    updating = true;
    for (const auto &show : inputs)
        show();
    updating = false;
    changed(step);
}

template <class S> void PartDialog<S>::history(bool back) {
    auto &from = back ? undo : redo;
    if (from.isEmpty())
        return;
    (back ? redo : undo).append(settings);
    settings = recorded = from.takeLast();
    canvas->blend();
    running = Single;
    showSettings();
}

// Called after every change. Keeps what was there before for the way back.
template <class S> void PartDialog<S>::changed(Step step) {
    if (!(settings == recorded)) {
        if (step == Single || step != running) {
            undo.append(recorded);
            if (undo.size() > 100)
                undo.removeFirst();
        }
        redo.clear();
        recorded = settings;
        running = step;
    }
    undoButton->setEnabled(!undo.isEmpty());
    redoButton->setEnabled(!redo.isEmpty());
    note->clear();
    refresh();
    for (auto label : labels)
        label->check();
    draw();
}

template <class S> void PartDialog<S>::changeAll(const std::function<void(S &)> &alter) {
    std::ranges::for_each(undo, alter);
    std::ranges::for_each(redo, alter);
    alter(settings);
    recorded = settings;
    running = Single;
    showSettings();
}

template <class S>
SpinBox *PartDialog<S>::addNumber(QFormLayout *form, const QString &name, Range range, int step,
                                  Number number, const QString &unit) {
    auto box = addSpin(range, step, name, number, unit);
    addSetting(form, name, box, usualOf(box, number));
    return box;
}

template class PartDialog<Cover>;
template class PartDialog<Shorts>;
