#include "thumbnaildialog.h"
#include <QtConcurrent>

// The colours that come with the program, light ones first. The key is the index.
static QList<Swatch> meshSwatches() {
    QList<Swatch> result;
    for (bool dark : {false, true})
        for (int i = 0; i < meshes().size(); ++i)
            if (const auto &mesh = meshes()[i]; mesh.dark == dark)
                result.append(
                    {QString::number(i), say(mesh.japanese, mesh.inEnglish), mesh.draw(QSize(128, 72))});
    return result;
}

ThumbnailDialog::ThumbnailDialog(QWidget *parent, Data d, const Cover &cover, const QString &folder)
    : QDialog(parent), data(d), settings(cover), figureFolder(folder),
      painter(std::make_shared<Thumbnail>(d)),
      backgrounds(new Picker(Gallery::Backgrounds, meshSwatches())) {
    setWindowTitle(say("サムネイルを作る", "Make a thumbnail"));
    setAcceptDrops(true);
    pool.setMaxThreadCount(1);
    if (!settings.named) {
        settings.title = data->credits.title.isEmpty() ? QFileInfo(data->source).completeBaseName()
                                                       : data->credits.title;
        settings.subtitle = data->credits.composer;
    }
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(24, 20, 24, 20);
    row->setSpacing(24);
    canvas->setMinimumSize(560, 315);
    canvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    canvas->resized = [] {};
    canvas->moveBegin = [this] { grabbed = {settings.figureX, settings.figureY}; };
    canvas->move = [this](int x, int y) {
        if (settings.figure.isEmpty())
            return;
        dx->setValue(grabbed.x() + x);
        dy->setValue(grabbed.y() + y);
    };
    row->addWidget(canvas, 1);
    auto side = new QWidget;
    side->setFixedWidth(330);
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
    fields->setSpacing(10);
    buildSettings(fields);
    buildButtons(layout);
    // The desktop may be smaller than all settings together.
    const int room = parent ? parent->screen()->availableGeometry().height() - 60 : 720;
    resize(1080, qMin(panel->sizeHint().height() + 140, room));
    changed();
}

QSpinBox *ThumbnailDialog::addSpin(QFormLayout *form, const QString &label, int low, int high, int step,
                                   int Cover::*field) {
    auto spin = spinBox(low, high, step, "%");
    spin->setValue(settings.*field);
    connect(spin, &QSpinBox::valueChanged, this, [this, field](int value) {
        settings.*field = value;
        changed();
    });
    form->addRow(label, spin);
    return spin;
}

void ThumbnailDialog::addFont(QFormLayout *form, const QString &label,
                              QFontDatabase::WritingSystem letters, const QString &usual,
                              QString Cover::*field) {
    auto box = new FontBox;
    box->setEditable(false);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    const auto family = (settings.*field).isEmpty() ? usual : settings.*field;
    box->setWritingSystem(letters);
    if (box->findText(family) < 0) // chosen when there was one font for all letters
        box->setWritingSystem(QFontDatabase::Any);
    box->setCurrentFont(QFont(family));
    connect(box, &QFontComboBox::currentFontChanged, this, [this, field](const QFont &chosen) {
        settings.*field = chosen.family();
        changed();
    });
    form->addRow(label, box);
}

void ThumbnailDialog::buildSettings(QVBoxLayout *layout) {
    const auto heading = [&](const QString &text) {
        auto label = new QLabel(text);
        label->setObjectName("heading");
        layout->addWidget(label);
    };
    const auto addForm = [&] {
        auto form = new QFormLayout;
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setSpacing(8);
        layout->addLayout(form);
        return form;
    };

    heading(say("文字", "Text"));
    auto form = addForm();
    title->setText(settings.title);
    subtitle->setText(settings.subtitle);
    title->setCursorPosition(0);
    subtitle->setCursorPosition(0);
    for (auto [input, field] : {std::pair{title, &Cover::title}, {subtitle, &Cover::subtitle}})
        connect(input, &QLineEdit::textEdited, this, [this, field](const QString &text) {
            settings.*field = text;
            settings.named = true;
            changed();
        });
    form->addRow(say("タイトル", "Title"), title);
    form->addRow(say("サブタイトル", "Subtitle"), subtitle);
    addFont(form, say("日本語フォント", "Japanese font"), QFontDatabase::Japanese, japaneseFont,
            &Cover::japanese);
    addFont(form, say("英数字フォント", "Latin font"), QFontDatabase::Latin, latinFont, &Cover::latin);
    addSpin(form, say("大きさ", "Size"), 40, 160, 5, &Cover::textZoom);

    layout->addSpacing(6);
    heading(say("背景", "Background"));
    layout->addWidget(backgrounds);
    backgrounds->picked = [this](const QString &key) { setBackground(key); };
    backgrounds->removed = [this](const QString &) { setBackground({}); };
    backgrounds->select(backgroundKey());
    form = addForm();
    auto place = new ComboBox;
    place->addItem(say("自動 (音の最も多い4段)", "Automatic (busiest 4 systems)"), -1);
    for (int i = 0; i < data->systems.size(); ++i) {
        const int measure = data->systems[i].measure;
        place->addItem(measure > 0 ? say("%1小節から", "From bar %1").arg(measure)
                                   : say("%1段目から", "From system %1").arg(i + 1),
                       i);
    }
    place->setCurrentIndex(qMax(0, place->findData(settings.first)));
    connect(place, &QComboBox::currentIndexChanged, this, [this, place] {
        settings.first = place->currentData().toInt();
        changed();
    });
    form->addRow(say("楽譜の場所", "Score"), place);
    addSpin(form, say("ぼかし", "Blur"), 0, 100, 10, &Cover::blur);

    layout->addSpacing(6);
    heading(say("立ち絵", "Character"));
    auto files = new QHBoxLayout;
    layout->addLayout(files);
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
    remove->setAutoDefault(false);
    connect(remove, &QPushButton::clicked, this, [this] { setFigure({}); });
    files->addWidget(remove);
    form = addForm();
    zoom = addSpin(form, say("大きさ", "Size"), 20, 400, 5, &Cover::figureZoom);
    dx = addSpin(form, say("横位置", "Horizontal"), -100, 100, 1, &Cover::figureX);
    dy = addSpin(form, say("縦位置", "Vertical"), -100, 100, 1, &Cover::figureY);

    layout->addStretch();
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
    setPrimary(saveButton);
    connect(saveButton, &QPushButton::clicked, this, [this] {
        if (painting)
            waiting = true; // for the latest settings
        else
            savePicture();
    });
    buttons->addWidget(saveButton);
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

void ThumbnailDialog::changed() {
    const bool some = !settings.figure.isEmpty();
    choose->setText(some ? QFileInfo(settings.figure).completeBaseName()
                         : say("画像を選ぶ", "Choose image"));
    for (QWidget *w : {static_cast<QWidget *>(remove), static_cast<QWidget *>(zoom),
                       static_cast<QWidget *>(dx), static_cast<QWidget *>(dy)})
        w->setEnabled(some);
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
    using Result = QPair<QImage, QString>;
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
        const auto [made, error] = watcher->result();
        watcher->deleteLater();
        painting = false;
        if (error.isEmpty()) {
            image = made;
            canvas->show(image);
        } else if (!again && !(settings.picture.isEmpty() && settings.figure.isEmpty())) {
            waiting = false;
            // The thumbnail without the bad image can still be used.
            if (!settings.picture.isEmpty() && !readable(settings.picture))
                setBackground({});
            else
                setFigure({});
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
            return {painter->draw(cover), {}};
        } catch (const QString &error) {
            return {{}, error};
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
