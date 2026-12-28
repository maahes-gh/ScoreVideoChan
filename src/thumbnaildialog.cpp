#include "thumbnaildialog.h"
#include <QtConcurrent>

// What comes with the program: colours that match the character, then light and
// dark ones, each without and with a pattern. The key is what Cover::mesh holds.
static QList<Swatch> meshSwatches(const Thumbnail::Samples &matches) {
    QList<Swatch> result;
    const std::array names{say("立ち絵に合わせる (補色)", "Match the character (complement)"),
                           say("立ち絵に合わせる (分裂補色)", "Match the character (split complement)"),
                           say("立ち絵に合わせる (類似色)", "Match the character (analogous)")};
    for (int k = 0; k < 3; ++k)
        result.append({QString::number(-1 - k), names[size_t(k)], matches[size_t(k)], 0});
    static const QList<QImage> pictures = [] {
        QList<QImage> all;
        for (const auto &mesh : meshes())
            all.append(mesh.draw(QSize(128, 72)));
        return all;
    }();
    for (int group = 1; group <= 4; ++group)
        for (int i = 0; i < meshes().size(); ++i)
            if (const auto &mesh = meshes()[i]; 1 + 2 * mesh.dark + (mesh.motif != Motif::None) == group)
                result.append(
                    {QString::number(i), say(mesh.japanese, mesh.inEnglish), pictures[i], group});
    return result;
}

// In the order of Thumbnail::Part.
static constexpr std::array<Pose Cover::*, Thumbnail::Parts> poses{
    &Cover::titlePose, &Cover::subtitlePose, &Cover::figurePose};
static constexpr std::array<int Cover::*, 2> aligns{&Cover::titleAlign, &Cover::subtitleAlign};
static constexpr std::array textParts{Thumbnail::Title, Thumbnail::Subtitle};
static constexpr double W = Thumbnail::size.width(), H = Thumbnail::size.height();

ThumbnailDialog::ThumbnailDialog(QWidget *parent, Data d, const Cover &cover, const QString &folder)
    : QDialog(parent), data(d), settings(cover), figureFolder(folder),
      painter(std::make_shared<Thumbnail>(d)),
      backgrounds(new Picker(Gallery::Backgrounds, meshSwatches({}))) {
    setWindowTitle(say("サムネイルを作る", "Make a thumbnail"));
    setAcceptDrops(true);
    pool.setMaxThreadCount(1);
    if (!settings.named)
        settings = written();
    recorded = settings;
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(24, 20, 24, 20);
    row->setSpacing(24);
    canvas->setMinimumSize(560, 315);
    canvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    connectCanvas();
    auto left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(canvas, 1);
    buildHistory(left);
    row->addLayout(left, 1);
    auto side = new QWidget;
    side->setFixedWidth(352);
    auto panel = new QWidget; // scrolls on small screens
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(panel);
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
    buildButtons(layout);
    // The desktop may be smaller than all settings together.
    const int room = parent ? parent->screen()->availableGeometry().height() - 60 : 720;
    resize(1120, qMin(panel->sizeHint().height() + 140, room));
    qApp->installEventFilter(this);
    showSettings();
    canvas->setFocus();
}

void ThumbnailDialog::buildHistory(QVBoxLayout *layout) {
    auto row = new QHBoxLayout;
    row->setSpacing(0);
    layout->addLayout(row);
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
    row->addWidget(guides);
    row->addStretch();
    undoButton = iconButton("undo", say("元に戻す (Ctrl+Z)", "Undo (Ctrl+Z)"));
    setKey(undoButton, QKeySequence::Undo, this);
    connect(undoButton, &QPushButton::clicked, this, [this] { history(true); });
    redoButton = iconButton("redo", say("やり直す (Ctrl+Y)", "Redo (Ctrl+Y)"));
    setKey(redoButton, QKeySequence::Redo, this);
    connect(redoButton, &QPushButton::clicked, this, [this] { history(false); });
    row->addWidget(undoButton);
    row->addWidget(redoButton);
}

// An input with the focus would take back its own text instead of the last change.
// Only a number that is being typed is not a change yet.
bool ThumbnailDialog::eventFilter(QObject *object, QEvent *event) {
    auto widget = isHistoryKey(event) ? qobject_cast<QWidget *>(object) : nullptr;
    auto spin = dynamic_cast<SpinBox *>(widget);
    return widget && widget->window() == this && !(spin && spin->typing());
}

void ThumbnailDialog::connectCanvas() {
    canvas->setFocusPolicy(Qt::ClickFocus);
    canvas->menu = [this](Thumbnail::Part part, QPoint place) { offerPlace(part, place); };
    canvas->released = [this] {
        dragging = false;
        running = Single;
    };
    canvas->grabbed = [this](Thumbnail::Part part) {
        dragging = true;
        running = Single; // the first movement is a new step
        taken = areaOf(part);
        start = settings.*poses[part];
        if (!painting)
            start.zoom = canvas->spot(part).zoom;
    };
    canvas->moved = [this](Thumbnail::Part part, QPointF way, double reach) {
        if (part == Thumbnail::Figure)
            moveFigure(way, reach);
        else
            movePart(part, way, reach);
        showSettings(Dragging);
    };
    canvas->sized = [this](Thumbnail::Part part, double wider) {
        // From the side that stays. Tiny texts must not jump.
        const int side = canvas->spot(part).align;
        const double width = qMax(20., taken.width() / (side == Cover::Centre ? 2 : 1));
        const auto &[low, high] = part == Thumbnail::Figure ? figureZoom : textZoom;
        (settings.*poses[part]).zoom =
            qBound(low, qRound(start.zoom * (1 + (side == Cover::Right ? -wider : wider) / width)), high);
        showSettings(Dragging);
    };
    canvas->nudged = [this](Thumbnail::Part part, QPoint steps) { nudge(part, steps); };
}

// Where a text or the character is. The picture may still show it as it was
// before the last change.
QRectF ThumbnailDialog::areaOf(Thumbnail::Part part) const {
    const auto &spot = canvas->spot(part);
    auto area = spot.area;
    if (!painting || area.isEmpty())
        return area;
    const auto &pose = settings.*poses[part];
    area.setSize(area.size() * pose.zoom / qMax(1, spot.zoom));
    if (part == Thumbnail::Figure)
        return area;
    if (pose.x != Cover::automatic)
        area.moveLeft(W * pose.x / 1000 - area.width() * settings.*aligns[part] / 2);
    if (pose.y != Cover::automatic)
        area.moveTop(H * pose.y / 1000);
    return area;
}

// Turns the automatic place of a text into numbers. It stays where it is.
void ThumbnailDialog::freeze(Thumbnail::Part part, bool x, bool y) {
    const auto area = areaOf(part);
    auto &pose = settings.*poses[part];
    if (area.isEmpty())
        return;
    if (x && pose.x == Cover::automatic) {
        settings.*aligns[part] = Cover::Left;
        pose.x = qRound(area.left() * 1000 / W);
    }
    if (y && pose.y == Cover::automatic)
        pose.y = qRound(area.top() * 1000 / H);
}

void ThumbnailDialog::movePart(Thumbnail::Part part, QPointF way, double reach) {
    // Once one text is moved, the other one no longer follows its size.
    for (auto text : textParts)
        freeze(text);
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
    const double left = qMax(0., qMin(taken.left() + way.x(), W - taken.width()));
    const double top = qMax(0., qMin(taken.top() + way.y(), H - taken.height()));
    auto &pose = settings.*poses[part];
    auto &side = settings.*aligns[part];
    const auto x = snapTo(guides(other.left(), other.width(), W, 0), left * 1000 / W,
                          taken.width() * 1000 / W, side, reach * 1000 / W);
    const auto y = snapTo(guides(other.top(), other.height(), H, Thumbnail::between), top * 1000 / H,
                          taken.height() * 1000 / H, 0, reach * 1000 / H);
    pose.x = qBound(0, x.at, 1000);
    side = x.side; // a text that sticks with its right side stays there when it gets longer
    pose.y = qBound(0, qRound(y.at - taken.height() * 1000 / H * y.side / 2), 1000);
    canvas->setLines(x.line, y.line);
}

// The middle of the character sticks to the quarters, its feet to the lower edge.
void ThumbnailDialog::moveFigure(QPointF way, double reach) {
    constexpr int usual = Thumbnail::figureCentre * 10;
    const auto x =
        snapTo({{250}, {500}, {750}}, usual + start.x * 10 + way.x() * 1000 / W, 0, 1, reach * 1000 / W);
    const double y = start.y + way.y() * 100 / H;
    auto &pose = settings.figurePose;
    pose.x = qBound(-100, qRound((x.at - usual) / 10.), 100);
    pose.y = qAbs(y) * H / 100 <= reach ? 0 : qBound(-100, qRound(y), 100);
    canvas->setLines(x.line, -1);
}

void ThumbnailDialog::nudge(Thumbnail::Part part, QPoint steps) {
    auto &pose = settings.*poses[part];
    if (part == Thumbnail::Figure) {
        pose.x = qBound(-100, pose.x + steps.x(), 100);
        pose.y = qBound(-100, pose.y + steps.y(), 100);
    } else {
        for (auto text : textParts)
            freeze(text);
        const auto area = areaOf(part);
        const double hidden = area.width() * settings.*aligns[part] / 2; // left of the place
        const auto within = [](int at, double low, double high, double whole) {
            return qBound(qRound(low * 1000 / whole), at, qMax(0, qRound(high * 1000 / whole)));
        };
        pose.x = within(pose.x + steps.x() * 5, hidden, W - area.width() + hidden, W);
        pose.y = within(pose.y + steps.y() * 5, 0, H - area.height(), H);
    }
    goOn(canvas);
    showSettings(Typing);
}

// The text stays where it is. Its lines and later changes follow the new side.
void ThumbnailDialog::align(Thumbnail::Part part, int side) {
    freeze(part, true, false);
    auto &now = settings.*aligns[part];
    auto &pose = settings.*poses[part];
    if (pose.x == Cover::automatic) // nothing is written yet
        pose.x = std::array{50, 500, 950}[size_t(side)];
    else
        pose.x = qBound(0, qRound(pose.x + areaOf(part).width() * 1000 / W * (side - now) / 2), 1000);
    now = side;
    showSettings();
}

// Automatic at the upper or the lower left, or by hand from where the texts are.
void ThumbnailDialog::placeTexts(int choice) {
    for (auto part : textParts) {
        if (choice == 2) {
            freeze(part);
            continue;
        }
        auto &pose = settings.*poses[part];
        pose.x = pose.y = Cover::automatic;
        settings.*aligns[part] = Cover::Left;
        settings.low = choice == 1;
    }
    showSettings();
}

// Small changes at the same place in quick succession are one step to undo.
void ThumbnailDialog::goOn(const void *where) {
    if (typing != where || typed.elapsed() > 1500)
        running = Single;
    typing = where;
    typed.start();
}

// Goes back to the usual place or size of a text or the character.
void ThumbnailDialog::offerPlace(Thumbnail::Part part, QPoint where) {
    auto list = new QMenu(this);
    list->setAttribute(Qt::WA_DeleteOnClose);
    const auto offer = [&](const QString &text, bool place) {
        const auto back = [part, place](Cover cover) {
            auto &pose = cover.*poses[part];
            const auto usual = Cover{}.*poses[part];
            pose = place ? Pose{pose.zoom, usual.x, usual.y} : Pose{usual.zoom, pose.x, pose.y};
            if (place && part != Thumbnail::Figure)
                cover.*aligns[part] = Cover::Left;
            return cover;
        };
        list->addAction(text, this,
                        [this, back] {
                            settings = back(settings);
                            showSettings();
                        })
            ->setEnabled(!(back(settings) == settings));
    };
    offer(say("大きさを初期値に戻す", "Use default size"), false);
    offer(say("位置を初期値に戻す", "Use default position"), true);
    list->popup(where);
}

void ThumbnailDialog::addSetting(QFormLayout *form, const QString &text, QWidget *input,
                                 const Usual &usual) {
    auto label = new FieldLabel(text, usual.now);
    labels.append(label);
    label->setBuddy(input);
    form->addRow(label, input);
    for (auto widget : {static_cast<QWidget *>(label), input})
        offerUsual(widget, usual);
}

SpinBox *ThumbnailDialog::addSpin(Range range, int step, const QString &name, Number number,
                                  const QString &unit) {
    auto spin = new SpinBox(range, step, unit);
    spin->setAccessibleName(name);
    spin->setKeyboardTracking(false); // a number counts when it is complete
    Cover first;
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

static Usual usualOf(SpinBox *box) {
    return {[box] { return box->words(box->usual()); },
            [box] { return !box->isEnabled() || box->value() == box->usual(); },
            [box] { box->setValue(box->usual()); }};
}

// The size and the position of a text or the character.
void ThumbnailDialog::addPlace(QFormLayout *form, Thumbnail::Part part, const QString &name,
                               Range sizes) {
    const auto spin = [&](Range range, int step, const QString &what, int Pose::*member) {
        return addSpin(range, step, name + " " + what,
                       [pose = poses[part], member](Cover &c) -> int & { return c.*pose.*member; });
    };
    const bool figure = part == Thumbnail::Figure;
    const auto size = say("大きさ", "Size");
    const Range positions{figure ? -100 : Cover::automatic, figure ? 100 : 1000};
    auto &place = places[part];
    const int step = figure ? 1 : 10;
    place = {spin(sizes, 5, size, &Pose::zoom),
             spin(positions, step, say("横位置", "Horizontal"), &Pose::x),
             spin(positions, step, say("縦位置", "Vertical"), &Pose::y)};
    for (auto [box, axis] : {std::pair{place.x, say("横 ", "X ")}, {place.y, say("縦 ", "Y ")}}) {
        box->setPrefix(axis);
        if (!figure) {
            box->setTenths();
            box->setSpecialValueText(axis + say("自動", "auto"));
            box->origin = [this, part, sideways = box == place.x] {
                const auto area = areaOf(part);
                return qRound(sideways ? area.left() * 1000 / W : area.top() * 1000 / H);
            };
        }
        box->setUsual(box->usual(), say("自動", "auto"));
        offerUsual(box, usualOf(box));
    }
    addSetting(form, size, place.zoom, usualOf(place.zoom));
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    row->addWidget(place.x, 1);
    row->addWidget(place.y, 1);
    auto label =
        new FieldLabel(say("位置", "Position"), [now = usualOf(place.x).now, too = usualOf(place.y).now] {
            return now() && too();
        });
    labels.append(label);
    form->addRow(label, row);
}

// Left, centre or right, by three buttons.
void ThumbnailDialog::addAlignment(QFormLayout *form, Thumbnail::Part part, const QString &name) {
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
    auto label =
        new FieldLabel(say("揃え", "Align"), [=, this] { return settings.*aligns[part] == Cover::Left; });
    labels.append(label);
    form->addRow(label, row);
}

void ThumbnailDialog::addPair(QFormLayout *form, const QString &text, std::pair<QString, Number> first,
                              std::pair<QString, Number> second, const QString &tip) {
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    QList<SpinBox *> boxes;
    for (const auto &[name, number] : {first, second}) {
        auto box = addSpin({0, 100}, 5, text + " " + name, number);
        box->setPrefix(name + " ");
        box->setToolTip(tip);
        offerUsual(box, usualOf(box));
        row->addWidget(box, 1);
        boxes.append(box);
        figureInputs.append(box);
    }
    auto label = new FieldLabel(text, [boxes] {
        return std::ranges::all_of(boxes, [](auto box) { return box->value() == box->usual(); });
    });
    label->setToolTip(tip);
    labels.append(label);
    form->addRow(label, row);
}

void ThumbnailDialog::addText(QFormLayout *form, QLineEdit *input, QString Cover::*field) {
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

void ThumbnailDialog::addFont(QFormLayout *form, const QString &label,
                              QFontDatabase::WritingSystem letters, const QString &usual,
                              QString Cover::*field) {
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
        const auto family = (settings.*field).isEmpty() ? usual : settings.*field;
        if (box->writingSystem() != letters && box->writingSystem() != QFontDatabase::Any)
            box->setWritingSystem(letters); // takes long, and this runs while dragging
        if (box->findText(family) < 0)      // chosen when there was one font for all letters
            box->setWritingSystem(QFontDatabase::Any);
        box->setCurrentFont(QFont(family));
    });
    addSetting(form, label, box,
               {[usual] { return usual; },
                [this, field, usual] { return (settings.*field).isEmpty() || settings.*field == usual; },
                [this, field] {
                    (settings.*field).clear();
                    showSettings();
                }});
}

Section *ThumbnailDialog::addSection(QVBoxLayout *layout, const QString &name, const QString &key) {
    auto section = new Section(name, "thumbnail-" + key);
    layout->addWidget(section);
    return section;
}

// In the order of the work: the look as a whole, what is written, the character,
// and what lies behind them. The background may take its colours from the character.
void ThumbnailDialog::buildSettings(QVBoxLayout *layout) {
    addSection(layout, say("テンプレート", "Template"), "template")->form->addRow(templates);
    templates->settings = [this] {
        Edit edit;
        edit.cover = settings;
        return edit;
    };
    templates->chosen = [this](const Edit &edit, const Templates::Look &) {
        settings = edit.cover;
        if (!settings.figure.isEmpty() && settings.figure != recorded.figure)
            figureFolder = QFileInfo(settings.figure).absolutePath();
        showSettings();
    };
    templates->reset = [this] {
        settings = usual();
        showSettings();
    };
    templates->setResetTip(
        say("サムネイルの設定をまとめて初期値に戻します。文字と立ち絵の画像は残ります。\n"
            "1つだけ戻すときは、その設定を右クリックします。",
            "Goes back to the defaults of the thumbnail. The texts and the image of the "
            "character stay.\nFor a single setting, right-click it."));
    addTexts(layout);
    addFonts(layout);
    addFigure(layout);
    addBackground(layout);
    layout->addStretch();
}

void ThumbnailDialog::addTexts(QVBoxLayout *layout) {
    for (auto [name, input, field, part] :
         {std::tuple{say("タイトル", "Title"), title, &Cover::title, Thumbnail::Title},
          std::tuple{say("サブタイトル", "Subtitle"), subtitle, &Cover::subtitle, Thumbnail::Subtitle}}) {
        auto form = addSection(layout, name, part == Thumbnail::Title ? "title" : "subtitle")->form;
        input->setAccessibleName(name);
        addText(form, input, field);
        addPlace(form, part, name, textZoom);
        addAlignment(form, part, name);
    }
}

void ThumbnailDialog::addFonts(QVBoxLayout *layout) {
    auto form = addSection(layout, say("文字の配置とフォント", "Text position and fonts"), "fonts")->form;
    auto place = new ComboBox;
    place->addItems({say("自動 (左上)", "Automatic (upper left)"),
                     say("自動 (左下)", "Automatic (lower left)"), say("手動", "By hand")});
    place->setToolTip(
        say("自動では、タイトルの下にサブタイトルを並べます。\n文字を動かすと手動に変わります。",
            "Automatic puts the subtitle below the title.\nMoving a text changes this to by "
            "hand."));
    connect(place, &QComboBox::activated, this, [this](int choice) { placeTexts(choice); });
    const auto choice = [this] {
        for (auto part : textParts)
            if (const auto &pose = settings.*poses[part];
                pose.x != Cover::automatic || pose.y != Cover::automatic)
                return 2;
        return settings.low ? 1 : 0;
    };
    inputs.append([place, choice] { place->setCurrentIndex(choice()); });
    addSetting(form, say("配置", "Position"), place,
               {[] { return say("自動 (左上)", "automatic (upper left)"); },
                [choice] { return choice() == 0; }, [this] { placeTexts(0); }});
    addFont(form, say("日本語", "Japanese"), QFontDatabase::Japanese, japaneseFont, &Cover::japanese);
    addFont(form, say("英数字", "Latin"), QFontDatabase::Latin, latinFont, &Cover::latin);
}

void ThumbnailDialog::addFigure(QVBoxLayout *layout) {
    const auto character = say("立ち絵", "Character");
    auto form = addSection(layout, character, "character")->form;
    auto files = new QHBoxLayout;
    files->setSpacing(6);
    form->addRow(files);
    choose->setAutoDefault(false);
    choose->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    choose->setToolTip(say("背景が透明なPNGが向いています。ドロップでも選べます。",
                           "A PNG with a transparent background works best. You can also drop it."));
    connect(choose, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getOpenFileName(
            this, say("立ち絵を選ぶ", "Choose a character image"), figureFolder, imageFilter());
        if (!file.isEmpty())
            setFigure(file);
    });
    files->addWidget(choose, 1);
    remove->setText(say("外す", "Remove"));
    remove->setObjectName("quiet");
    remove->setAutoDefault(false);
    connect(remove, &QPushButton::clicked, this, [this] { setFigure({}); });
    files->addWidget(remove);
    addPlace(form, Thumbnail::Figure, character, figureZoom);
    addPair(form, say("影", "Shadow"),
            {say("濃さ", "Strength"), [](Cover &c) -> int & { return c.shadow; }},
            {say("距離", "Distance"), [](Cover &c) -> int & { return c.shadowFar; }},
            say("影は背景の明るい所と反対の向きに落ち、背景の色を帯びます。\n濃さを0%にすると消えます。",
                "The shadow falls away from the brightest part of the background and takes its colour.\n"
                "0% strength turns it off."));
    addPair(
        form, say("フェード", "Fade"),
        {say("強さ", "Strength"), [](Cover &c) -> int & { return c.fade; }},
        {say("高さ", "Height"), [](Cover &c) -> int & { return c.fadeHeight; }},
        say("足もとを透明にして、背景になじませます。\n高さは、下端からどこまで透明にするかです。"
            "強さを0%にすると消えます。",
            "Makes the feet transparent, so that they blend into the background.\nThe height is how far "
            "it reaches up. 0% strength turns it off."));
}

void ThumbnailDialog::addBackground(QVBoxLayout *layout) {
    auto form = addSection(layout, say("背景", "Background"), "background")->form;
    form->addRow(backgrounds);
    backgrounds->picked = [this](const QString &key) { setBackground(key); };
    backgrounds->removed = [this](const QString &file) { forget(file); };
    backgrounds->offer(
        {[] { return say(meshes()[Cover{}.mesh].japanese, meshes()[Cover{}.mesh].inEnglish); },
         [this] { return backgroundKey() == QString::number(Cover{}.mesh); },
         [this] { setBackground(QString::number(Cover{}.mesh)); }});
    inputs.append([this] { backgrounds->select(backgroundKey()); });
    match->setText(say("立ち絵に合わせる", "Match character"));
    match->setAutoDefault(false);
    match->setToolTip(say(
        "立ち絵でいちばん目立つ色から、引き立つ背景を作ります。押すたびに、色相環で反対側の「補色」、"
        "その両隣の「分裂補色」、近い色の「類似色」に変わります。\n"
        "明るい立ち絵には暗い背景、暗い立ち絵には明るい背景になります。",
        "Makes a background from the strongest colour of the character. Every click takes another "
        "harmony of the colour wheel: complement, split complement, analogous.\nA light character gets "
        "a dark background and the other way round."));
    connect(match, &QPushButton::clicked, this, [this] {
        const bool now = settings.picture.isEmpty() && settings.mesh < 0;
        setBackground(
            QString::number(!now || settings.mesh == Analogous ? int(Complement) : settings.mesh - 1));
    });
    backgrounds->row->insertWidget(0, match);
    auto place = new ComboBox;
    place->addItem(say("自動 (音の最も多い4段)", "Automatic (busiest 4 systems)"), -1);
    for (int i = 0; i < data->systems.size(); ++i) {
        const int measure = data->systems[i].measure;
        place->addItem(measure > 0 ? say("%1小節から", "From bar %1").arg(measure)
                                   : say("%1段目から", "From system %1").arg(i + 1),
                       i);
    }
    connect(place, &QComboBox::currentIndexChanged, this, [this, place] {
        if (updating)
            return;
        settings.first = place->currentData().toInt();
        changed();
    });
    inputs.append([this, place] { place->setCurrentIndex(qMax(0, place->findData(settings.first))); });
    addSetting(form, say("楽譜の場所", "Score"), place,
               {[] { return say("自動", "automatic"); }, [this] { return settings.first < 0; },
                [place] { place->setCurrentIndex(0); }});
    const auto blurName = say("ぼかし", "Blur");
    auto blur = addSpin({0, 100}, 10, blurName, [](Cover &c) -> int & { return c.blur; });
    addSetting(form, blurName, blur, usualOf(blur));
    const auto strengthName = say("楽譜の濃さ", "Strength of the score");
    auto strength =
        addSpin(notesStrength, 10, strengthName, [](Cover &c) -> int & { return c.strength; });
    strength->setToolTip(say("下げると楽譜が背景に溶け込み、文字と図柄が目立ちます。",
                             "The lower, the more the notes blend into the background, which brings out "
                             "the texts and the picture."));
    addSetting(form, strengthName, strength, usualOf(strength));
    const auto tiltName = say("楽譜の傾き", "Slope of the score");
    auto tilt = addSpin(notesTilt, 1, tiltName, [](Cover &c) -> int & { return c.tilt; }, "°");
    addSetting(form, tiltName, tilt, usualOf(tilt));
}

void ThumbnailDialog::buildButtons(QVBoxLayout *layout) {
    note->setWordWrap(true);
    layout->addWidget(note);
    auto buttons = new QHBoxLayout;
    layout->addLayout(buttons);
    buttons->addStretch();
    auto close = new QPushButton(say("閉じる", "Close"));
    close->setAutoDefault(false);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(close);
    saveButton->setText(say("画像を保存", "Save image"));
    setPrimary(saveButton, "goal");
    connect(saveButton, &QPushButton::clicked, this, [this] {
        if (painting)
            waiting = true; // for the latest settings
        else
            savePicture();
    });
    buttons->addWidget(saveButton);
}

Cover ThumbnailDialog::usual() const {
    Cover result;
    result.named = settings.named;
    result.title = settings.title;
    result.subtitle = settings.subtitle;
    result.figure = settings.figure;
    return result;
}

Cover ThumbnailDialog::written() const {
    auto result = settings;
    result.title =
        data->credits.title.isEmpty() ? QFileInfo(data->source).completeBaseName() : data->credits.title;
    result.subtitle = data->credits.composer;
    return result;
}

void ThumbnailDialog::showSettings(Step step) {
    updating = true;
    for (const auto &show : inputs)
        show();
    updating = false;
    changed(step);
}

void ThumbnailDialog::history(bool back) {
    auto &from = back ? undo : redo;
    if (from.isEmpty())
        return;
    (back ? redo : undo).append(settings);
    settings = recorded = from.takeLast();
    running = Single;
    showSettings();
}

void ThumbnailDialog::forget(const QString &file) {
    const auto clear = [&](Cover &cover) {
        for (auto image : {&cover.picture, &cover.figure})
            if (*image == file)
                image->clear();
    };
    std::ranges::for_each(undo, clear);
    std::ranges::for_each(redo, clear);
    clear(settings);
    recorded = settings;
    running = Single;
    showSettings();
}

void ThumbnailDialog::savePicture() {
    const auto text = save(image);
    if (!text.isEmpty())
        note->setText(text);
}

void ThumbnailDialog::setFigure(const QString &file) {
    settings.figure = file;
    if (!file.isEmpty())
        figureFolder = QFileInfo(file).absolutePath();
    changed();
}

QString ThumbnailDialog::backgroundKey() const {
    return settings.picture.isEmpty() ? QString::number(settings.mesh) : settings.picture;
}

// Takes the index of a colour or the path of an image. Nothing goes back to the
// colour that was used last.
void ThumbnailDialog::setBackground(const QString &key) {
    bool colour = false;
    const int index = key.toInt(&colour);
    if (colour)
        settings.mesh = index;
    settings.picture = colour ? QString() : key;
    backgrounds->select(backgroundKey());
    changed();
}

// Called after every change. Keeps what was there before for the way back.
void ThumbnailDialog::changed(Step step) {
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
    const bool some = !settings.figure.isEmpty();
    choose->setText(some ? QFileInfo(settings.figure).completeBaseName()
                         : say("画像を選ぶ", "Choose image"));
    remove->setEnabled(some);
    const auto &figure = places[Thumbnail::Figure];
    for (QWidget *input : figureInputs + QList<QWidget *>{figure.zoom, figure.x, figure.y, match})
        input->setEnabled(some);
    for (auto label : labels)
        label->check();
    templates->refresh(settings == usual());
    note->clear();
    draw();
}

static bool readable(const QString &background) {
    try {
        readBackground(background);
        return true;
    } catch (const QString &) {
        return false;
    }
}

void ThumbnailDialog::draw() {
    if (painting) {
        again = true;
        return;
    }
    painting = true;
    struct Result {
        QImage image;
        Thumbnail::Spots spots;
        Thumbnail::Samples matches;
        QString figure, error;
    };
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
        const auto [made, spots, matches, figure, error] = watcher->result();
        watcher->deleteLater();
        painting = false;
        if (error.isEmpty()) {
            image = made;
            canvas->show(image, spots);
            if (figure != matched) {
                matched = figure;
                backgrounds->setFixed(meshSwatches(matches));
            }
        } else if (!again && !(settings.picture.isEmpty() && settings.figure.isEmpty())) {
            waiting = false;
            // The thumbnail without the bad image can still be used.
            const bool picture = !settings.picture.isEmpty() && !readable(settings.picture);
            forget(picture ? settings.picture : settings.figure);
            note->setText(error);
            return;
        }
        if (!error.isEmpty())
            note->setText(error);
        if (std::exchange(again, false)) {
            draw();
            return;
        }
        saveButton->setEnabled(error.isEmpty());
        if (std::exchange(waiting, false) && error.isEmpty())
            savePicture();
    });
    watcher->setFuture(QtConcurrent::run(&pool, [painter = painter, cover = settings]() -> Result {
        try {
            const auto made = painter->draw(cover);
            return {made, painter->spots(), painter->matches(), cover.figure, {}};
        } catch (const QString &error) {
            return {{}, {}, {}, {}, error};
        }
    }));
}

void ThumbnailDialog::dragEnterEvent(QDragEnterEvent *e) {
    if (imageTypes.contains(QFileInfo(e->mimeData()->urls().value(0).toLocalFile()).suffix().toLower()))
        e->acceptProposedAction();
}

void ThumbnailDialog::dropEvent(QDropEvent *e) {
    setFigure(e->mimeData()->urls().value(0).toLocalFile());
}
