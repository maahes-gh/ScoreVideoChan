#include "picker.h"
#include "passage.h"

Picker::Picker(Gallery::Kind k, const QList<Choice> &before) : kind(k), fixed(before) {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    button->setObjectName("menu");
    button->setIconSize(QSize(48, 27));
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    button->setToolTip(say("見本の一覧から選びます。", "Opens a list with pictures."));
    connect(button, &QPushButton::clicked, this, [this] { open(); });
    layout->addWidget(button);
    layout->addLayout(row);
    row->setSpacing(6);
    auto addButton = new QPushButton(say("追加", "Add"));
    addButton->setToolTip(
        kind == Gallery::Transitions
            ? say("自分で用意した白黒画像を一覧に加えます。黒い部分から先に切り替わります。",
                  "Adds your own black and white images. The black parts change first.")
            : say("自分で用意した画像を一覧に加えます。", "Adds your own images."));
    removeButton->setText(say("削除", "Delete"));
    removeButton->setToolTip(
        say("自分で追加した画像を一覧から消します。", "Takes an image that you added off the list."));
    for (auto each : {addButton, removeButton}) {
        each->setAutoDefault(false);
        row->addWidget(each);
    }
    connect(addButton, &QPushButton::clicked, this, [this] { add(); });
    connect(removeButton, &QPushButton::clicked, this, [this] { remove(); });
}

// Images can still be deleted while the list is open.
Choice Picker::choiceOf(const QString &file) const {
    const bool moves = kind == Gallery::Transitions;
    const auto id = file + QFileInfo(file).lastModified().toString(Qt::ISODateWithMs);
    Choice result{file, Gallery::name(file), {}, Gallery::group(file), id.toUtf8(), {}, 0};
    if (moves) {
        Edit look;
        look.maskPath = file;
        look.fade = passageLasts;
        result.draw = [look](QSize size, int ms) {
            try {
                return showPassage(look, size, ms);
            } catch (const QString &) {
                return QImage();
            }
        };
        result.lasts = passageLoop;
    } else {
        result.draw = [file](QSize size, int) {
            try {
                return readBackground(file).scaled(size, Qt::KeepAspectRatioByExpanding,
                                                   Qt::SmoothTransformation);
            } catch (const QString &) {
                return QImage();
            }
        };
    }
    return result;
}

void Picker::open() {
    if (!list) {
        list =
            new TileList(this,
                         kind == Gallery::Transitions ? say("トランジションの一覧", "List of transitions")
                                                      : say("背景の一覧", "List of backgrounds"),
                         kind == Gallery::Transitions ? say("マウスを重ねると、動きを確かめられます。",
                                                            "Point at one to see how it moves.")
                                                      : QString());
        list->picked = [this](const QString &key) {
            select(key);
            picked(key);
        };
    }
    QList<Choice> all;
    for (const auto &choice : fixed)
        if (choice.draw)
            all.append(choice);
    auto files = Gallery::files(kind);
    const auto known = [this](const Choice &choice) { return choice.key == current; };
    if (!current.isEmpty() && !files.contains(current) && std::ranges::none_of(fixed, known))
        files.append(current); // from a project that uses an image from another place
    for (const auto &file : files)
        all.append(choiceOf(file));
    QStringList groups;
    for (const auto &choice : all)
        if (!groups.contains(choice.group))
            groups.append(choice.group);
    std::ranges::stable_sort(all, {}, [&](const Choice &c) { return groups.indexOf(c.group); });
    list->fill(all);
    list->mark(current);
    list->open(button);
}

void Picker::setFixed(const QList<Choice> &choices) {
    fixed = choices;
    showNow();
}

void Picker::select(const QString &key) {
    current = key;
    showNow();
}

void Picker::showNow() {
    const auto found = std::ranges::find(fixed, current, &Choice::key);
    const auto now = found != fixed.end() ? *found : choiceOf(current);
    button->setText(now.name);
    button->setAccessibleName(
        (kind == Gallery::Transitions ? say("トランジション", "Transition") : say("背景", "Background")) +
        " " + now.name);
    removeButton->setEnabled(Gallery::added(current));
    if (std::exchange(shown, now.id) == now.id)
        return;
    const auto picture = now.draw ? now.draw(button->iconSize() * devicePixelRatio(), -1) : QImage();
    QImage icon(button->iconSize() * devicePixelRatio(), QImage::Format_RGB32);
    icon.fill(Qt::gray);
    if (!picture.isNull()) {
        QPainter painter(&icon);
        painter.drawImage(QRect({}, icon.size()), picture);
    }
    button->setIcon(QPixmap::fromImage(icon));
}

void Picker::offer(const Usual &usual) {
    for (QWidget *widget : std::initializer_list<QWidget *>{this, button})
        offerUsual(widget, usual);
}

void Picker::add() {
    QSettings settings;
    const auto start =
        settings
            .value("pictureFolder", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation))
            .toString();
    const auto chosen = QFileDialog::getOpenFileNames(
        window(),
        kind == Gallery::Transitions
            ? say("トランジションに使う白黒画像を選ぶ", "Choose black and white images for transitions")
            : say("背景に使う画像を選ぶ", "Choose images for the background"),
        start, imageFilter());
    if (chosen.isEmpty())
        return;
    settings.setValue("pictureFolder", QFileInfo(chosen.first()).absolutePath());
    QString last;
    QStringList errors;
    for (const auto &file : chosen)
        try {
            last = Gallery::add(kind, file);
        } catch (const QString &error) {
            errors.append(error);
        }
    if (!last.isEmpty()) {
        select(last);
        picked(last);
    }
    if (!errors.isEmpty())
        showWarning(window(), "ScoreVideoChan", errors.join("\n\n"));
}

void Picker::remove() {
    const auto file = current;
    if (!confirm(window(), say("画像の削除", "Delete image"),
                 say("「%1」を一覧から削除しますか?\n追加元の画像は消えません。"
                     "この画像を使ったプロジェクトやテンプレートでは、選び直しが必要になります。",
                     "Take “%1” off the list?\nThe original image stays. Projects and templates that use "
                     "it will need another one.")
                     .arg(Gallery::name(file)),
                 say("削除", "Delete")))
        return;
    try {
        Gallery::remove(file);
    } catch (const QString &error) {
        showWarning(window(), "ScoreVideoChan", error);
        return;
    }
    removed(file);
}
