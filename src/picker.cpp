#include "picker.h"

// Reading the images again for every window would take a while.
static QImage smallPicture(Gallery::Kind kind, const QString &file) {
    static QHash<QString, QImage> known;
    auto &image = known[file + QFileInfo(file).lastModified().toString(Qt::ISODateWithMs)];
    if (image.isNull())
        try {
            image = (kind == Gallery::Transitions ? readMask(file) : readBackground(file))
                        .scaled(128, 72, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        } catch (const QString &) { // it can still be deleted
            image = QImage(128, 72, QImage::Format_RGB32);
            image.fill(Qt::darkGray);
        }
    return image;
}

Picker::Picker(Gallery::Kind k, const QList<Swatch> &before) : kind(k), fixed(before) {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    if (kind == Gallery::Transitions) {
        list = new ComboBox;
        list->setIconSize(QSize(48, 27));
        list->setMaxVisibleItems(12);
        list->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        list->setAccessibleName(say("トランジション", "Transition"));
        connect(list, &QComboBox::activated, this, [this] {
            const auto key = list->currentData().toString();
            select(key);
            picked(key);
        });
        layout->addWidget(list);
    } else {
        grid = new QGridLayout;
        grid->setSpacing(6);
        layout->addLayout(grid);
    }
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
    for (auto button : {addButton, removeButton}) {
        button->setAutoDefault(false);
        row->addWidget(button);
    }
    connect(addButton, &QPushButton::clicked, this, [this] { add(); });
    connect(removeButton, &QPushButton::clicked, this, [this] { remove(); });
}

void Picker::fill() {
    filled = true;
    auto all = fixed;
    for (const auto &file : files)
        all.append({file, Gallery::name(file), smallPicture(kind, file)});
    if (list) {
        list->clear();
        for (const auto &[key, name, picture] : all)
            list->addItem(QPixmap::fromImage(picture), name, key);
        return;
    }
    qDeleteAll(buttons);
    buttons.clear();
    for (int i = 0; i < all.size(); ++i) {
        const auto &[key, name, picture] = all[i];
        auto button = new QToolButton;
        button->setObjectName("swatch");
        button->setCheckable(true);
        button->setIconSize(QSize(64, 36));
        button->setIcon(QPixmap::fromImage(picture));
        button->setToolTip(name);
        button->setAccessibleName(name);
        button->setFocusPolicy(Qt::TabFocus);
        connect(button, &QToolButton::clicked, this, [this, key = key] {
            select(key);
            picked(key);
        });
        grid->addWidget(button, i / 4, i % 4);
        buttons[key] = button;
    }
}

void Picker::select(const QString &key) {
    current = key;
    auto now = Gallery::files(kind);
    const auto known = [&](const Swatch &swatch) { return swatch.key == key; };
    if (!key.isEmpty() && !now.contains(key) && std::ranges::none_of(fixed, known))
        now.append(key); // from a project that uses an image from another place
    if (!filled || now != files) {
        files = now;
        fill();
    }
    if (list)
        list->setCurrentIndex(list->findData(key));
    for (auto it = buttons.begin(); it != buttons.end(); ++it)
        it.value()->setChecked(it.key() == key);
    removeButton->setEnabled(Gallery::added(key));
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
                     "この画像を使ったプロジェクトでは、選び直しが必要になります。",
                     "Take “%1” off the list?\nThe original image stays. Projects that use it will need "
                     "another one.")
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
