#include "thumbnaildialog.h"
#include <QtConcurrent>

// What comes with the program: colours that match the character, then light and
// dark ones, each without and with a pattern. The key is what Cover::mesh holds.
static QList<Choice> meshChoices(const Thumbnail::Samples &matches) {
    QList<Choice> result;
    const std::array names{say("立ち絵に合わせる (補色)", "Match the character (complement)"),
                           say("立ち絵に合わせる (分裂補色)", "Match the character (split complement)"),
                           say("立ち絵に合わせる (類似色)", "Match the character (analogous)")};
    for (int k = 0; k < 3; ++k) {
        const auto &picture = matches[size_t(k)];
        Choice choice{QString::number(-1 - k),
                      names[size_t(k)],
                      {},
                      say("立ち絵に合わせる", "Match the character"),
                      "match/" + QByteArray::number(picture.cacheKey()),
                      {},
                      0};
        if (!picture.isNull())
            choice.draw = [picture](QSize, int) { return picture; };
        result.append(choice);
    }
    const std::array groups{say("淡い色", "Pale colours"), say("淡い図柄", "Pale pictures"),
                            say("暗い色", "Dark colours"), say("暗い図柄", "Dark pictures")};
    for (size_t group = 0; group < groups.size(); ++group)
        for (int i = 0; i < meshes().size(); ++i)
            if (const auto &mesh = meshes()[i];
                size_t(2 * mesh.dark + (mesh.motif != Motif::None)) == group)
                result.append({QString::number(i),
                               say(mesh.japanese, mesh.inEnglish),
                               {},
                               groups[group],
                               "mesh/" + QByteArray::number(i),
                               [&mesh](QSize size, int) { return mesh.draw(size); },
                               0});
    return result;
}

static constexpr double W = Thumbnail::size.width(), H = Thumbnail::size.height();

ThumbnailDialog::ThumbnailDialog(QWidget *parent, Data d, const Cover &cover, const QString &folder)
    : PartDialog(parent, cover, Thumbnail::size, &Cover::figurePose, figureZoom, "thumbnail"), data(d),
      figureFolder(folder), painter(std::make_shared<Thumbnail>(*d)),
      backgrounds(new Picker(Gallery::Backgrounds, meshChoices({}))) {
    setWindowTitle(say("サムネイル", "Thumbnail"));
    setAcceptDrops(true);
    pool.setMaxThreadCount(1);
    canvas->setToolTip(PartCanvas::tip(say("立ち絵", "character")));
    build({560, 315}, {1120, 0});
}

// The middle of the character sticks to the quarters, its feet to the lower edge.
void ThumbnailDialog::moveThird(QPointF way, double reach) {
    constexpr int usual = Thumbnail::figureCentre * 10;
    const auto x =
        snapTo({{250}, {500}, {750}}, usual + start.x * 10 + way.x() * 1000 / W, 0, 1, reach * 1000 / W);
    const double y = start.y + way.y() * 100 / H;
    auto &pose = settings.figurePose;
    pose.x = qBound(-100, qRound((x.at - usual) / 10.), 100);
    pose.y = qAbs(y) * H / 100 <= reach ? 0 : qBound(-100, qRound(y), 100);
    canvas->setLines(x.line, -1);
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
        canvas->dress();
        showSettings();
    };
    templates->kept = [this](const QString &key) {
        settings.origin = key;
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
    addFonts(
        layout,
        {say("自動 (左上)", "Automatic (upper left)"), say("自動 (左下)", "Automatic (lower left)")},
        [this] { return settings.low ? 1 : 0; }, [this](int choice) { settings.low = choice == 1; },
        say("自動では、タイトルの下にサブタイトルを並べます。\n文字を動かすと手動に変わります。",
            "Automatic puts the subtitle below the title.\nMoving a text changes this to by hand."));
    addFigure(layout);
    addBackground(layout);
    layout->addStretch();
}

std::optional<Back> ThumbnailDialog::back(const Copy &copy,
                                          const std::function<QString(Cover &)> &words) {
    return templates->back([&](Edit &a, Edit &b) { copy(a.cover, b.cover); },
                           [&](Edit &e) { return words(e.cover); },
                           [this](const Edit &next) {
                               settings = next.cover;
                               showSettings();
                           });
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
    addPlace(form, Thumbnail::Figure, character);
    figureInputs.append(addPair(
        form, say("影", "Shadow"), {say("濃さ", "Strength"), [](Cover &c) -> int & { return c.shadow; }},
        {say("距離", "Distance"), [](Cover &c) -> int & { return c.shadowFar; }},
        say("影は背景の明るい所と反対の向きに落ち、背景の色を帯びます。\n濃さを0%にすると消えます。",
            "The shadow falls away from the brightest part of the background and takes its colour.\n"
            "0% strength turns it off.")));
    figureInputs.append(addPair(
        form, say("フェード", "Fade"),
        {say("強さ", "Strength"), [](Cover &c) -> int & { return c.fade; }},
        {say("高さ", "Height"), [](Cover &c) -> int & { return c.fadeHeight; }},
        say("足もとを透明にして、背景になじませます。\n高さは、下端からどこまで透明にするかです。"
            "強さを0%にすると消えます。",
            "Makes the feet transparent, so that they blend into the background.\nThe height is how far "
            "it reaches up. 0% strength turns it off.")));
}

void ThumbnailDialog::addBackground(QVBoxLayout *layout) {
    auto form = addSection(layout, say("背景", "Background"), "background")->form;
    form->addRow(backgrounds);
    backgrounds->picked = [this](const QString &key) {
        canvas->blend();
        setBackground(key);
    };
    backgrounds->removed = [this](const QString &file) { forget(file); };
    backgrounds->offer(
        {[] { return say(meshes()[Cover{}.mesh].japanese, meshes()[Cover{}.mesh].inEnglish); },
         [this] { return backgroundKey() == QString::number(Cover{}.mesh); },
         [this] { setBackground(QString::number(Cover{}.mesh)); },
         {},
         false,
         [this] {
             return back(
                 [](Cover &a, Cover &b) {
                     a.mesh = b.mesh;
                     a.picture = b.picture;
                 },
                 [](Cover &c) {
                     return !c.picture.isEmpty() ? Gallery::name(c.picture)
                            : c.mesh < 0         ? say("立ち絵に合わせる", "matches the character")
                                         : say(meshes()[c.mesh].japanese, meshes()[c.mesh].inEnglish);
                 });
         }});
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
    if (data->printed()) {
        inputs.append(
            [this, place] { place->setCurrentIndex(qMax(0, place->findData(settings.first))); });
        addSetting(form, say("楽譜の場所", "Score"), place,
                   {[] { return say("自動", "automatic"); }, [this] { return settings.first < 0; },
                    [place] { place->setCurrentIndex(0); }});
    } else {
        delete place;
    }
    addNumber(form, say("ぼかし", "Blur"), {0, 100}, 10, [](Cover &c) -> int & { return c.blur; });
    auto strength = addNumber(form, say("楽譜の濃さ", "Strength of the score"), notesStrength, 10,
                              [](Cover &c) -> int & { return c.strength; });
    strength->setToolTip(say("下げると楽譜が背景に溶け込み、文字と図柄が目立ちます。",
                             "The lower, the more the notes blend into the background, which brings out "
                             "the texts and the picture."));
    addNumber(
        form, say("楽譜の傾き", "Slope of the score"), notesTilt, 1,
        [](Cover &c) -> int & { return c.tilt; }, "°");
}

void ThumbnailDialog::buildButtons(QVBoxLayout *layout) {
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
    result.origin = Templates::standard;
    result.named = settings.named;
    result.title = settings.title;
    result.subtitle = settings.subtitle;
    result.figure = settings.figure;
    return result;
}

Cover ThumbnailDialog::written() const {
    auto unnamed = settings;
    unnamed.named = false;
    auto result = wordsOf(*data, unnamed);
    result.named = settings.named;
    return result;
}

void ThumbnailDialog::forget(const QString &file) {
    changeAll([&](Cover &cover) {
        for (auto image : {&cover.picture, &cover.figure})
            if (*image == file)
                image->clear();
    });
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

void ThumbnailDialog::refresh() {
    const bool some = !settings.figure.isEmpty();
    choose->setText(some ? QFileInfo(settings.figure).completeBaseName()
                         : say("画像を選ぶ", "Choose image"));
    remove->setEnabled(some);
    const auto &figure = places[Thumbnail::Figure];
    for (auto input : figureInputs)
        input->setEnabled(some);
    for (QWidget *input : std::initializer_list<QWidget *>{figure.zoom, figure.x, figure.y, match})
        input->setEnabled(some);
    auto first = usual();
    first.origin = settings.origin;
    templates->refresh(settings == first);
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
                backgrounds->setFixed(meshChoices(matches));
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

static QString typeOf(const QDropEvent *e) {
    return QFileInfo(e->mimeData()->urls().value(0).toLocalFile()).suffix().toLower();
}

void ThumbnailDialog::dragEnterEvent(QDragEnterEvent *e) {
    if (const auto type = typeOf(e); imageTypes.contains(type) || type == Templates::sharedType)
        e->acceptProposedAction();
}

void ThumbnailDialog::dropEvent(QDropEvent *e) {
    const auto file = e->mimeData()->urls().value(0).toLocalFile();
    if (typeOf(e) == Templates::sharedType)
        templates->receive(file);
    else
        setFigure(file);
}
