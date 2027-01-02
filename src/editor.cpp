#include "editor.h"
#include "tempo.h"
#include "lettering.h"
#include "opening.h"
#include <QtConcurrent>
#include <algorithm>

// ---------------------------------------------------------------- Window

Editor::Editor() {
    addFonts(); // the lists of fonts would start again at their first one if it came later
    previewPool.setMaxThreadCount(1);
    previewPool.setExpiryTimeout(-1);
    setWindowTitle("ScoreVideoChan");
    resize(QSize(1380, 860).boundedTo(screen()->availableSize() * .95));
    setMinimumHeight(620); // the layout knows the width it needs
    setAcceptDrops(true);
    setFocusPolicy(Qt::ClickFocus);
    qApp->installEventFilter(this);
    player.jumped = [this] { refresh(); };
    player.ran = [this](bool redraw) {
        if (redraw)
            draw();
        timeUpdate();
    };
    player.switched = [this] {
        playBar->refresh();
        if (full)
            full->setPlaying(player.playing());
    };
    player.failed = [this](const QString &error) { warn(error); };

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
    glideWheel(scroll);
    glideHovers();
    watchDoors();
    canvas->setProperty("lively", true); // it draws a staff
    auto right = new QVBoxLayout;
    main->addLayout(right);
    lockNote->setText(say("出力が終わると編集できます", "You can edit again after the export"));
    lockNote->setObjectName("field");
    right->setSpacing(8);
    right->addWidget(lockNote);
    right->addWidget(head);
    auto below = new QHBoxLayout;
    below->setSpacing(12);
    right->addLayout(below, 1);
    below->addWidget(rail);
    below->addWidget(scroll, 1);
    buildPanel();
    exports->changed = [this] {
        if (!exports->running())
            forgetImages(); // those that were deleted meanwhile
        refresh();
    };
    exports->moved = [this] {
        const int percent = exports->hiddenPercent();
        const auto name = say("出力", "Export");
        exportButton->setText(percent < 0 ? name : QString("%1 %2%").arg(name).arg(percent));
    };
    exports->notify = [this](const QString &title, const QString &text) { notify(title, text); };
    layout->addWidget(timeline);
    connectTimeline();

    canvas->setCursor(Qt::PointingHandCursor); // until there is a picture
    canvas->clicked = [this] { chooseScore(); };
    canvas->resized = [this] { draw(); };
    canvas->moveBegin = [this] {
        if (!data || locked() || !plan.inMusic(player.pos))
            return;
        player.pause();
        drag = shownPose();
        remember();
    };
    canvas->move = [this](int x, int y) {
        if (data && !locked() && plan.inMusic(player.pos))
            changePose({drag.zoom, qBound(-100, x + drag.x, 100), qBound(-100, y + drag.y, 100)}, false);
    };
    offerUsual(canvas, {[] { return QString(); },
                        [this] { return !data || !zoom->isEnabled() || shownPose() == usualPose(); },
                        [this] { changePose(usualPose()); },
                        say("大きさと位置を初期値に戻す", "Use default size and position"), true,
                        fromTemplate([](Edit &a, Edit &b) { a.base = b.base; },
                                     [](Edit &) { return QString(); })});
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
    updateButton = addButton(row, say("更新あり", "Update"), [this] {
        player.pause();
        about();
    });
    row->addSpacing(6);
    // Quiet ones for the files and the program, then what the work is for.
    openButton = addButton(
        row, say("開く", "Open"), [this] { chooseScore(); },
        say("楽譜かプロジェクトを開きます。(Ctrl+O)", "Open a score or project (Ctrl+O)"));
    openButton->setShortcut(QKeySequence::Open);
    saveButton = addButton(
        row, say("保存", "Save"),
        [this] {
            player.pause();
            save();
        },
        say("編集内容をプロジェクトとして保存します。(Ctrl+S)", "Save your edits as a project (Ctrl+S)"));
    saveButton->setShortcut(QKeySequence::Save);
    setupButton = addButton(row, say("設定", "Settings"), [this] {
        player.pause();
        setup();
    });
    for (auto button : {openButton, saveButton, setupButton})
        button->setObjectName("quiet");
    row->addSpacing(6);
    exportButton = new MenuButton;
    exportButton->setText(say("出力", "Export"));
    exportButton->setToolTip(say("動画、サムネイル、タイトルと概要欄を作ります。(Ctrl+E)",
                                 "Make the video, its thumbnail and its description (Ctrl+E)"));
    exportButton->setShortcut(Qt::CTRL | Qt::Key_E);
    row->addWidget(exportButton);
    connect(exportButton, &QPushButton::clicked, this, [this] { offerExports(); });
    exportButton->setObjectName("goal");
}

void Editor::buildPlayback(QVBoxLayout *layout) {
    auto row = new QHBoxLayout;
    row->setSpacing(8);
    layout->addLayout(row);
    row->addWidget(playBar);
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
                         [this] { apply(automaticAround(*data, plan, plan.index(player.pos))); });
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
    group = addIconGroup(row);
    addIcon(group, "fullscreen", say("全画面でプレビュー (F11)", "Preview on the full screen (F11)"),
            [this] { setFull(true); });
}

void Editor::connectTimeline() {
    timeline->seek = [this](int ms) { player.seek(ms); };
    timeline->scrub = [this](bool begin) { player.scrub(begin); };
    timeline->zoomed = [this] {
        zoomIn->setEnabled(data && timeline->canZoom(true));
        zoomOut->setEnabled(data && timeline->canZoom(false));
    };
    timeline->commit = [this](Timeline::Handle kind, int item, int delta, bool free) {
        moveBoundary(kind, item, delta, free);
    };
    timeline->landing = [this](Timeline::Handle kind, int item, int delta, bool free) {
        return landing(kind, item, delta, free);
    };
    timeline->carry = [this](int key, int to, bool free, bool begins) {
        return carryKey(key, to, free, begins);
    };
    timeline->asked = [this](QPoint place, int ms, int key) { offerActs(place, ms, key); };
    timeline->opened = [this] {
        if (!locked())
            templates->open();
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

// Every colour has one meaning. Gold marks what to look at first and nothing else:
// filled for the button that finishes the work and for the screen that is playing,
// as text for the headings that lead through the settings, and as a small dot for
// what was changed. Sky blue is for confirming and for what is chosen, wisteria for
// where there is no music. Text, lines and everything else have the ink, weaker the
// less they matter. Nothing is told by a hue alone. See hues.h.
void Editor::applyTheme() {
    const auto &hues = Hues::of(dark);
    const auto &[base, surface, ink, second, muted, gold, sign, chosen] = std::tie(
        hues.base, hues.surface, hues.ink, hues.second, hues.muted, hues.gold, hues.sign, hues.chosen);
    const auto veil = [&](int alpha) { // of gold
        return QString("rgba(%1,%2,%3,%4)").arg(gold.red()).arg(gold.green()).arg(gold.blue()).arg(alpha);
    };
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
        QPushButton:pressed { background: @line; }
        QPushButton:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { color: @muted;
            background: transparent; }
        QPushButton:focus, QComboBox:focus, QAbstractSpinBox:focus, QLineEdit:focus {
            border-color: @ink; }
        QPushButton#primary, QPushButton#goal { font-weight: bold; padding: 6px 14px; }
        QPushButton#primary:enabled { background: @chosen; border-color: @chosen; }
        QPushButton#primary:enabled:focus { border-color: @ink; }
        QPushButton#goal:enabled { background: @gold; color: @onGold; border-color: @gold; }
        QPushButton#goal:enabled:focus { border: 2px solid @ink; padding: 5px 13px; }
        QPushButton#quiet { background: transparent; border-color: transparent; color: @second; }
        QPushButton#quiet:focus { border-color: @ink; }
        QPushButton#quiet:disabled { color: @muted; }
        QDialog QPushButton { min-width: 64px; }
        QPushButton#icon { background: transparent; border-color: transparent; padding: 6px;
            min-width: 0; }
        QPushButton#icon:focus { border-color: @ink; }
        QPushButton#icon:checked { background: @chosen; }
        QPushButton#pick { padding: 6px 4px; }
        QPushButton#pick:checked { background: @chosen; border-color: @chosen; }
        QPushButton#pick:focus { border-color: @ink; }
        QPushButton#play { padding: 6px; min-width: 46px; }
        QPushButton#play:enabled { background: @chosen; border-color: @chosen; }
        QPushButton#play:focus { border-color: @ink; }
        QPushButton#menu::menu-indicator { image: none; }
        QWidget#job { background: @surface; border: 1px solid @line; border-radius: 8px; }
        QProgressBar#thin { background: @line; border: none; border-radius: 2px; }
        QProgressBar#thin::chunk { background: @ink; border-radius: 2px; }
        QPlainTextEdit { background: @fill; color: @ink; border: 1px solid @line; border-radius: 6px;
            padding: 4px; selection-background-color: @chosen; selection-color: @ink; }
        QPlainTextEdit:focus { border-color: @ink; }
        QFrame#templates { background: @surface; border: 1px solid @line; }
        QMenu { background: @surface; color: @ink; border: 1px solid @line; padding: 5px; }
        QMenu::item { padding: 6px 28px 6px 30px; border-radius: 4px; }
        QMenu#icons::item { padding: 7px 28px 7px 10px; }
        QMenu#icons::icon { padding-left: 10px; }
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
        QLabel#listName { font-weight: bold; }
        QLabel#heading { font-weight: bold; font-size: 15px; padding-top: 10px; color: @sign;
            qproperty-indent: 0; }
        QWidget#tabs { background: @fill; border: 1px solid @line; border-radius: 9px; }
        QWidget#gap { background: @line; margin: 0 10px; }
        QPushButton#section { font-weight: bold; font-size: 15px; background: transparent; border: none;
            padding: 0; }
        QWidget#here { background: @tint; border-radius: 8px; }
        QLabel#title { font-weight: bold; font-size: 20px; }
        QLabel#field { color: @second; }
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
          {"@line", dark ? "rgba(255,255,255,40)" : "rgba(0,0,32,44)"},
          {"@base", base.name()},
          {"@surface", surface.name()},
          {"@ink", ink.name()},
          {"@second", second.name()},
          {"@muted", muted.name()},
          {"@chosen", chosen.name()},
          {"@onGold", hues.onGold.name()},
          {"@gold", gold.name()},
          {"@sign", sign.name()},
          {"@tint", veil(dark ? 24 : 46)}})
        style.replace(token, value);
    qApp->setStyleSheet(style);
    FieldLabel::align(this);
    for (auto button : shapes.keys())
        setShape(button, shapes[button]);
    playBar->refresh();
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
    const auto &hues = Hues::of(dark);
    glow(.08, .04, .62, hues.upperLeft);
    glow(.94, .18, .48, hues.upperRight);
    glow(.19, .98, .38, hues.lowerLeft);
    glow(.81, .96, .48, hues.lowerRight);
}

void Editor::closeEvent(QCloseEvent *e) {
    player.pause();
    if (replaced)
        return;
    const bool stop = exports->running();
    if ((stop && !ask(say("出力の中止", "Export in progress"),
                      say("動画を出力しています。中止して終了しますか?",
                          "A video is being exported. Cancel it and quit?"),
                      say("中止して終了", "Cancel and quit"))) ||
        !leave()) {
        e->ignore();
        return;
    }
    exports->cancel();
}

// The window opens once: its name, and then its parts from the top down.
void Editor::showEvent(QShowEvent *e) {
    if (e->spontaneous() || std::exchange(begun, true))
        return;
    wordmark->arrive();
    enterParts(this, {0, 16}, 60);
}

void Editor::dragEnterEvent(QDragEnterEvent *e) {
    if (!e->mimeData()->hasUrls() || locked())
        return;
    e->acceptProposedAction();
    canvas->invite(true);
}

void Editor::dropEvent(QDropEvent *e) {
    canvas->invite(false);
    const auto file = e->mimeData()->urls().value(0).toLocalFile();
    // Return to the program the file came from before showing any dialog.
    QTimer::singleShot(0, this, [this, file] {
        const auto type = QFileInfo(file).suffix().toLower();
        if (type == Templates::sharedType)
            templates->receive(file);
        else if (data && audioTypes.contains(type))
            replaceAudio(file, false);
        else if (data && data->printed() && midiTypes.contains(type))
            useMidi(file); // for the keyboard
        else if (data && imageTypes.contains(type) && iconChoice->isVisible())
            chooseIcon(file);
        else
            open(file);
    });
}

bool Editor::eventFilter(QObject *target, QEvent *event) {
    auto widget = qobject_cast<QWidget *>(target);
    if (!widget || (widget->window() != this && widget->window() != full))
        return false;
    if (widget == panel && event->type() == QEvent::LayoutRequest) {
        // The width of the words depends on the language and the fonts of the computer.
        const int bar = scroll->verticalScrollBar()->sizeHint().width();
        // It is the same on every page, so that the picture keeps its size.
        int widest = panel->minimumSizeHint().width();
        for (const auto &[tab, page] : pages)
            widest = qMax(widest, page->minimumSizeHint().width() + 12);
        const int beside = rail->minimumSizeHint().width() + 12;
        const int width = qMax(beside + qMax(310, widest + bar), head->minimumSizeHint().width());
        head->setFixedWidth(width);
        scroll->setFixedWidth(width - beside);
        rail->setFixedWidth(beside - 12);
        return false;
    }
    // The boundaries on the timeline can be dragged while Ctrl is held.
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Control)
            timeline->setMovable(event->type() == QEvent::KeyPress && !locked());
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
    // Playback keys work wherever the focus is, except while something is being typed.
    auto e = static_cast<QKeyEvent *>(event);
    const bool words = qobject_cast<QLineEdit *>(widget);
    if (words && (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)) {
        setFocus();
        return true;
    }
    if (words && e->key() != Qt::Key_F11 && !(full && e->key() == Qt::Key_Escape))
        return false;
    const auto modifiers = e->modifiers() & ~Qt::KeypadModifier;
    switch (e->key()) {
    case Qt::Key_F11:
        if (data && !e->isAutoRepeat())
            setFull(!full);
        return true;
    case Qt::Key_Escape:
        if (!full)
            return false;
        setFull(false);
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
    case Qt::Key_Right:
        if ((input && input->isModified()) || (rangeBox && rangeBox->takesArrows() && !modifiers))
            return false;
        [[fallthrough]];
    case Qt::Key_Space:
        return player.press(*e);
    default:
        return false;
    }
}

// ---------------------------------------------------------------- Editing

// The plan leaves out parts that would be too short.
static Edit tidied(const Edit &edit, const Plan &plan) {
    auto result = edit;
    static_cast<Appearance &>(result) = plan.edit;
    result.acts = plan.edit.acts;
    return result;
}

// Whether nothing differs but what an export does not use any more.
static bool sameVideo(Edit a, const Edit &b) {
    a.fps = b.fps;
    a.fine = b.fine;
    a.extent = b.extent;
    a.cover = b.cover;
    a.shorts = b.shorts;
    a.caption = b.caption;
    a.origin = b.origin;
    return a == b;
}

void Editor::apply(const Edit &next, bool record) {
    if (!data || busy || updating || (exports->running() && !sameVideo(next, edit)))
        return;
    if (next == edit) {
        refresh(); // the input may show a value that was not accepted
        return;
    }
    player.pause();
    if (record)
        remember();
    const int before = plan.intro;
    follow(next.timing);
    plan = arrange(*data, next);
    edit = tidied(next, plan);
    timeline->letGo();
    if (player.pos >= before)
        player.pos += plan.intro - before;
    player.pos = qBound(0, player.pos, plan.duration - 1);
    refresh();
}

// The score has the times of the audio if that has a tempo of its own.
void Editor::follow(const Timing &timing) {
    if (data->timing == timing)
        return;
    previewPool.waitForDone();
    data = retimed(data, timing);
    timeline->music = &data->music;
}

void Editor::remember() {
    undo.append(edit);
    if (undo.size() > 100)
        undo.removeFirst();
    redo.clear();
}

void Editor::history(bool back) {
    auto &from = back ? undo : redo;
    if (!data || locked() || from.isEmpty())
        return;
    typing = nullptr; // the next letter is a step of its own
    (back ? redo : undo).append(edit);
    canvas->blend();
    apply(from.takeLast(), false);
}

void Editor::changePose(Pose pose, bool record) {
    if (updating || !data)
        return;
    const int target = mode->currentIndex(), at = act();
    if (target && !plan.inMusic(player.pos))
        return;
    auto next = partOf(edit, at);
    if (target == 0)
        next.base = pose;
    else if (target == 1 && pose == next.base) // follows the whole piece again
        next.poses.remove(sceneFirst());
    else if (target == 1)
        next.poses[sceneFirst()] = pose;
    else
        next.keys[player.pos - plan.intro] = pose;
    apply(withPart(edit, at, next), record);
}

void Editor::addKey() {
    if (!plan.inMusic(player.pos))
        return;
    mode->setCurrentIndex(2);
    changePose(poseAt(plan, player.pos));
}

Pose Editor::usualPose() const {
    const int target = mode->currentIndex();
    const auto &now = look();
    return target == 0 ? Pose{} : target == 1 ? now.base : now.poses.value(sceneFirst(), now.base);
}

int Editor::sceneFirst() const {
    const int i = plan.index(player.pos);
    return i < 0 ? 0 : plan.scenes[i].first;
}

void Editor::splitScene() {
    const int i = plan.index(player.pos);
    if (i < 0 || plan.scenes[i].count < 2)
        return;
    change([scene = plan.scenes[i]](Edit &e) {
        for (int k = 0; k < scene.count; ++k)
            e.groups[scene.first + k] = 1;
    });
}

void Editor::joinScenes() {
    const int i = plan.index(player.pos);
    if (i < 0 || i + 1 >= plan.scenes.size())
        return;
    if (plan.scenes[i].act != plan.scenes[i + 1].act) {
        warn(say("次の画面からテンプレートが変わるため、結合できません。",
                 "The next screen has another template, so they cannot be joined."));
        return;
    }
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

// Whole frames, and the start of a measure when one is close by. Rehearsal marks reach further.
int Editor::snapped(int ms, bool free) const {
    const int last = data->duration - 1;
    ms = qBound(0, ms, last);
    int best = qMin(qRound(qRound(ms * double(edit.fps) / 1000.) * 1000. / edit.fps), last);
    if (free)
        return best;
    double least = 0;
    const auto pull = [&](int stop, double reach) { // in pixels
        const double away = timeline->pixels(qAbs(stop - ms)) - reach;
        if (stop <= last && away < least) {
            least = away;
            best = stop;
        }
    };
    for (int beat : data->beats)
        pull(beat, 8);
    for (const auto &mark : data->music.marks)
        pull(mark.ms, 14);
    return best;
}

// Where a boundary comes to lie, in ms of the video
int Editor::landing(Timeline::Handle handle, int item, int delta, bool free) const {
    if (handle == Timeline::Handle::Intro)
        return qBound(0, edit.intro + delta, 10000);
    if (handle == Timeline::Handle::Act) {
        const auto &acts = edit.acts;
        const int low = (item > 1 ? acts[item - 2].ms : 0) + Act::shortest,
                  high = (item < acts.size() ? acts[item].ms : data->duration) - Act::shortest;
        return plan.intro + qBound(low, snapped(acts[item - 1].ms + delta, free), qMax(low, high));
    }
    const auto &runs = data->runs;
    const int first = plan.scenes[item].first, usual = runs[first].ms;
    const int low = runs[first - 1].ms + 1;
    const int high = first + 1 < runs.size() ? runs[first + 1].ms - 1 : data->duration - 1;
    const int ms = qBound(low, snapped(plan.scenes[item].ms + delta, free), high);
    return plan.intro + usual + qBound(-10000, ms - usual, 10000);
}

void Editor::moveBoundary(Timeline::Handle handle, int item, int delta, bool free) {
    const int at = landing(handle, item, delta, free), ms = at - plan.intro;
    if (handle == Timeline::Handle::Intro) {
        changeIn(0, [=](Edit &e) { e.intro = at; });
    } else if (handle == Timeline::Handle::Act) {
        auto next = edit;
        next.acts[item - 1].ms = ms;
        apply(next);
        seekAct(item);
    } else {
        const int first = plan.scenes[item].first;
        changeIn(plan.scenes[item].act, [&](Edit &e) { e.offsets[first] = ms - data->runs[first].ms; });
        player.seek(plan.sceneStart(item));
    }
}

// All of one drag is one step to undo, and none if the keyframe comes back to its place.
int Editor::carryKey(int key, int to, bool free, bool begins) {
    auto next = edit;
    const auto pose = next.keys.take(key);
    int ms = snapped(to, free);
    while (next.keys.contains(ms)) // that one stays, and the place before it is free
        ms += ms < key ? 1 : -1;
    if (ms == key)
        return key;
    next.keys[ms] = pose;
    apply(next, begins);
    if (!edit.keys.contains(ms)) // changes are not possible now
        return key;
    if (!begins && !undo.isEmpty() && undo.last() == edit) {
        undo.removeLast();
        refresh();
    }
    return ms;
}

// An image may have been deleted. No step back may lead to it.
void Editor::forgetImages() {
    const auto forget = [](Edit &e) {
        for (auto file : {&e.maskPath, &e.backdrop.picture, &e.backdrop.over.picture, &e.cover.picture,
                          &e.opening.icon})
            if (!QFileInfo::exists(*file))
                file->clear();
        for (auto &act : e.acts)
            for (auto file : {&act.maskPath, &act.backdrop.picture, &act.backdrop.over.picture,
                              &act.entrance.maskPath})
                if (!QFileInfo::exists(*file))
                    file->clear();
    };
    std::ranges::for_each(undo, forget);
    std::ranges::for_each(redo, forget);
    auto next = edit;
    forget(next);
    apply(next, false);
}

// The template that the piece has at first
Edit Editor::firstLook() const {
    if (data && !data->printed())
        if (const auto look = Templates::find(Templates::Video, Templates::standardNotes))
            return look->edit;
    Edit look;
    look.origin = Templates::standard;
    return look;
}

Edit Editor::unedited() const {
    auto result = firstLook();
    result.opening.maker = edit.opening.maker;
    result.opening.icon = edit.opening.icon;
    result.opening.shape = edit.opening.shape;
    result.ending = restyled(edit.ending, result.ending);
    result.cover = edit.cover;
    result.fps = edit.fps;
    result.fine = edit.fine;
    result.extent = edit.extent;
    result.shorts = edit.shorts;
    result.caption = edit.caption;
    return result;
}

bool Editor::usual() const {
    if (const int at = act()) {
        const auto now = worn(at);
        auto first = restyled(now, firstLook());
        first.origin = now.origin;
        return Appearance(first) == Appearance(now);
    }
    auto all = unedited();
    all.origin = edit.origin;
    return all == edit;
}

void Editor::reset() {
    if (const int at = act()) { // the title and all else belong to the whole piece
        canvas->blend();
        apply(whole(restyled(worn(at), firstLook())));
        return;
    }
    const auto all = unedited();
    auto look = restyled(edit, firstLook());
    look.info = all.info;
    if (look == all) { // nothing but settings, and they can be brought back
        apply(all);
        return;
    }
    QMessageBox box(
        QMessageBox::Question, say("すべて初期値に戻す", "All defaults"),
        say("どこまで初期値に戻しますか?\n\n"
            "「設定だけ」は、分割と結合、「開始をずらす」、画面ごとの大きさと位置、キーフレーム、"
            "タイトルの文字と切り出し位置、差し替えた音声、選んだMIDIを残します。\n「すべて」は、これらと"
            "、"
            "テンプレートの区切りも元に戻します。"
            "\n\nどちらも、サムネイルの設定と、エンドカードの文字、枠、表示時間は変わりません。",
            "How much should go back to the first values?\n\nSettings only keeps the splits, joins, "
            "start offsets, sizes and positions of single screens, keyframes, the texts and the crop of "
            "the title, replaced audio and a chosen MIDI file.\nEverything takes these back as "
            "well, and the parts with templates of their own.\n\nThe "
            "thumbnail and the texts, places and duration of the end card stay in both cases."),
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
    // The ways into each screen and the end card, then the way out of the last one.
    QList<int> starts;
    for (int i = plan.intro > 0 ? 0 : 1; i < plan.scenes.size(); ++i) // a score that runs has none
        if (const int at = plan.scenes[i].act;
            !i || at != plan.scenes[i - 1].act || !edit.look(at).flow.on)
            starts.append(plan.sceneStart(i));
    if (plan.outro)
        starts.append(plan.musicEnd());
    if (edit.fadeOut && edit.look(plan.acts() - 1).fade)
        starts.append(plan.change(plan.duration - 1).start);
    if (starts.isEmpty()) {
        warn(say("画面が1つしかないため、試せるトランジションがありません。",
                 "There is only one screen, so there is no transition to try."));
        return;
    }
    const auto next = std::ranges::upper_bound(starts, player.pos);
    player.playFrom((next == starts.end() ? starts.last() : *next) - 600);
}

// ---------------------------------------------------------------- Display

// Shows the current state in every control.
void Editor::refresh() {
    const bool loaded = data != nullptr, exporting = exports->running();
    for (QWidget *w : std::initializer_list<QWidget *>{playBar, saveButton, exportButton})
        w->setEnabled(loaded);
    for (auto button : shapes.keys())
        button->setEnabled(loaded);
    // Another score, another language or other settings have to wait for the video.
    for (QWidget *part : std::initializer_list<QWidget *>{head, rail, panel})
        part->setEnabled(loaded && !exporting);
    openButton->setEnabled(!exporting);
    setupButton->setEnabled(!exporting);
    lockNote->setVisible(exporting);
    undoButton->setEnabled(!undo.isEmpty() && !exporting);
    redoButton->setEnabled(!redo.isEmpty() && !exporting);
    timeline->zoomed();
    if (!loaded) {
        here->setTitle(say("この画面", "This screen"));
        audioNote->hide();
        soundNote->hide();
        // The settings of a new score, or the pages would show rows that nobody needs.
        updating = true;
        refreshScore();
        refreshTransition();
        refreshBackdrop();
        refreshPiano();
        refreshVisual();
        refreshInfo();
        actNote->hide();
        zoom->setValue(edit.base.zoom);
        motion->setValue(edit.motion);
        updating = false;
        for (auto label : labels)
            label->check();
        return;
    }
    updating = true;
    const auto file = QFileInfo(project.isEmpty() ? data->source : project);
    const auto title = file.fileName() + (modified() ? " *" : "");
    name->setText(title);
    name->setToolTip(file.absoluteFilePath());
    setWindowTitle(title + " - ScoreVideoChan");
    const int i = plan.index(player.pos), first = sceneFirst();
    here->setTitle(i == Change::Title     ? say("この画面 (タイトル)", "This screen (title)")
                   : i == Change::Closing ? say("この画面 (エンドカード)", "This screen (end card)")
                                          : say("この画面 %1 / %2 (%3)", "This screen %1 / %2 (%3)")
                                                .arg(i + 1)
                                                .arg(plan.scenes.size())
                                                .arg(describe(plan.scenes[i])));
    refreshSound();
    refreshActs();
    refreshScore();
    refreshTransition();
    refreshBackdrop();
    refreshPiano();
    refreshVisual();
    refreshInfo();
    refreshTitle();
    refreshEnding();
    refreshVideo();
    templates->refresh(usual());
    const auto &now = look();
    motion->setValue(now.motion);
    offset->setValue(now.offsets.value(first));
    offset->setEnabled(i > 0 && plan.scenes[i].act == plan.scenes[i - 1].act);
    const bool screens = !exporting && i >= 0 && plan.scenes[i].count && !now.flow.on;
    splitButton->setEnabled(screens && plan.scenes[i].count > 1);
    joinButton->setEnabled(screens && i + 1 < plan.scenes.size());
    autoButton->setEnabled(screens && !(automaticAround(*data, plan, i) == edit));
    const int target = mode->currentIndex();
    const auto pose = target == 0   ? now.base
                      : target == 1 ? now.poses.value(first, now.base)
                                    : edit.keys.value(player.pos - plan.intro, poseAt(plan, player.pos));
    const auto usual = usualPose();
    for (auto [box, value] : {std::pair{zoom, usual.zoom}, {dx, usual.x}, {dy, usual.y}})
        box->setUsual(value, target == 0 ? say("自動", "auto") : say("曲全体と同じ", "as the piece"));
    zoom->setValue(pose.zoom);
    dx->setValue(pose.x);
    dy->setValue(pose.y);
    for (auto box : {zoom, dx, dy})
        box->setEnabled(target == 0 || i >= 0);
    removeKey->setEnabled(edit.keys.contains(player.pos - plan.intro));
    updating = false;
    for (auto label : labels)
        label->check();
    inspect();
    timeUpdate();
    draw();
}

// The page for the video tells what may be wrong with it.
void Editor::inspect() {
    if (!data || !videoPlace->isVisibleTo(panel))
        return;
    if (inspected.first.lock() == data && inspected.second == edit)
        return;
    inspected = {data, edit};
    concerns->look(inspection(make()));
}

std::function<QList<Concern>()> Editor::inspection(const Make &make) const {
    auto shown = cut(plan, edit.extent, data->music);
    shown.edit.fine = make.fine;
    return [d = data, shown] { return concernsOf(*d, shown); };
}

void Editor::timeUpdate() {
    if (data && act() != shownAct) { // the music has reached another template
        refresh();
        return;
    }
    timeline->setPos(player.pos);
    stamp->setText(timeText(player.pos) + "  /  " + timeText(plan.duration));
    if (full)
        full->setPos(player.pos, plan.duration);
}

// The preview in a window of its own. All keys go on to work.
void Editor::setFull(bool on) {
    if (on == bool(full) || (on && !data))
        return;
    if (!on) {
        std::exchange(full, nullptr)->leaveTo(canvas);
        draw();
        return;
    }
    full = new FullScreen(this);
    full->toggle = [this] { player.toggle(); };
    full->leave = [this] { setFull(false); };
    full->seek = [this](int ms) { player.seek(ms); };
    full->canvas->resized = [this] { draw(); };
    full->setPlaying(player.playing());
    full->setPos(player.pos, plan.duration);
    full->open(canvas);
    draw(); // as large as the screen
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
                player.pause();
                again = false;
                warn(error);
                return;
            }
            canvas->show(image);
            if (full)
                full->canvas->show(image);
        }
        if (std::exchange(again, false))
            draw();
    });
    auto shown = plan;
    const int at = player.playing() ? player.pos : stillAt(shown, player.pos);
    // A keyframe is where a move begins. While editing one, show where it ends.
    if (!player.playing() && edit.keys.contains(player.pos - plan.intro))
        shown.edit.look(act()).motion = 0;
    const auto work = [d = data, p = shown, t = at,
                       width = (full ? full->canvas : canvas)->pixelWidth()]() -> Result {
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
