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
    const bool moves = kind == Gallery::Transitions;
    list->setIconSize(moves ? QSize(48, 27) : QSize(56, 32));
    list->setMaxVisibleItems(14);
    list->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    list->setAccessibleName(moves ? say("トランジション", "Transition") : say("背景", "Background"));
    connect(list, &QComboBox::activated, this, [this] {
        const auto key = list->currentData().toString();
        select(key);
        picked(key);
    });
    layout->addWidget(list);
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
        all.append(
            {file, Gallery::name(file), smallPicture(kind, file), Gallery::added(file) ? 100 : 50});
    list->clear();
    for (int i = 0; i < all.size(); ++i) {
        const auto &[key, name, picture, group] = all[i];
        if (i && group != all[i - 1].group)
            list->insertSeparator(list->count());
        auto shown = picture;
        if (shown.isNull()) {
            shown = QImage(128, 72, QImage::Format_RGB32);
            shown.fill(Qt::gray);
        }
        list->addItem(QPixmap::fromImage(shown), name, key);
        if (picture.isNull())
            static_cast<QStandardItemModel *>(list->model())->item(list->count() - 1)->setEnabled(false);
    }
}

void Picker::setFixed(const QList<Swatch> &swatches) {
    fixed = swatches;
    filled = false;
    select(current);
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
    list->setCurrentIndex(list->findData(key));
    removeButton->setEnabled(Gallery::added(key));
}

void Picker::offer(const Usual &usual) {
    for (QWidget *widget :
         std::initializer_list<QWidget *>{this, list}) // the list keeps clicks for itself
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
