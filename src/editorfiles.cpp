// The parts of the editor that deal with files, settings and background work.
#include "editor.h"
#include "tempo.h"
#include "captiondialog.h"
#include "exportdialog.h"
#include "shortsdialog.h"
#include "thumbnaildialog.h"
#include <QtConcurrent>
#include <algorithm>

void Editor::startup(const QString &file) {
    // Earlier releases only saved application paths, without a first-run flag.
    const bool first = !settings.contains("firstRunDone") && !settings.contains("musescore") &&
                       !settings.contains("musechan") && !settings.contains("dark");
    settings.setValue("firstRunDone", true);
    settings.sync();
    waiting = file;
    if (first) // the newest version was just installed
        return setup();
    openWaiting();
    startUpdates();
}

void Editor::openWaiting() { open(std::exchange(waiting, {})); }

void Editor::chooseScore() {
    open(QFileDialog::getOpenFileName(
        this, say("楽譜、MIDI、プロジェクトを開く", "Open a score, a MIDI file or a project"),
        lastFolder("scoreFolder"),
        say("楽譜、MIDI、プロジェクト (*.mscz *.mscx *.msczchan *.mid *.midi *.svchan *.svc.json)",
            "Scores, MIDI files and projects (*.mscz *.mscx *.msczchan *.mid *.midi *.svchan "
            "*.svc.json)")));
}

void chooseLanguage(const QSettings &settings) {
    const auto code = settings.value("language").toString();
    english = code.isEmpty() ? QLocale::system().language() != QLocale::Japanese : code == "en";
}

// The texts are set when a window is built, so another language needs a new one.
// Returns the new window. This one is deleted when the event loop runs again.
Editor *Editor::rebuild() {
    auto next = new Editor;
    next->waiting = waiting;
    next->follow(updates);
    next->setAttribute(Qt::WA_DeleteOnClose);
    next->setGeometry(geometry());
    if (data) {
        next->showData(data, edit, project);
        next->saved = saved;
        next->undo = undo;
        next->redo = redo;
        next->relinked = relinked;
        next->video = video;
        next->upright = upright;
        next->picture = picture;
        next->player.seek(player.pos);
    }
    next->setWindowState(windowState());
    next->show();
    replaced = true;
    close();
    return next;
}

// Where the programs are found without a choice.
static QString usualEngine() {
    return QDir::fromNativeSeparators(qEnvironmentVariable("ProgramFiles")) +
           "/MuseScore 4/bin/MuseScore4.exe";
}

static QString usualFfmpeg() { return QStandardPaths::findExecutable("ffmpeg"); }

Tools Editor::tools(bool chan) const {
    auto engine = settings.value(chan ? "musechan" : "musescore").toString();
    if (engine.isEmpty())
        engine = usualEngine();
    // Up to 0.7.0 the key was "sound", and 0 was only what the window had offered. 1 was chosen.
    const int former = settings.value("sound").toInt() == 1 ? Tools::Original : Tools::Basic;
    const int sound = qBound(0, settings.value("scoreSound", former).toInt(), 2);
    auto ffmpeg = settings.value("ffmpeg").toString();
    if (!QFileInfo(ffmpeg).isFile())
        ffmpeg = usualFfmpeg();
    return {engine, ffmpeg, static_cast<Tools::Sound>(sound),
            settings.value("basicScores").toStringList()};
}

static void openFfmpegSite() {
    QDesktopServices::openUrl(QUrl("https://ffmpeg.org/download.html#build-windows"));
}

static QString ffmpegOffer() {
    return say("「インストール」を押すと、FFmpeg "
               "%1(約%2MB、GPLv3)をgyan.devのGitHubからダウンロードし、この"
               "アプリ専用のフォルダーに置きます。",
               "Install downloads FFmpeg %1 (about %2 MB, GPLv3) from the GitHub page of gyan.dev into a "
               "folder of this program.")
        .arg(ffmpegBuild().version)
        .arg(qRound(ffmpegBuild().size / 1e6));
}

// Offers to install FFmpeg if there is none, and then runs retry.
bool Editor::missingFfmpeg(const QString &purpose, std::function<void()> retry) {
    if (QFileInfo(tools(false).ffmpeg).isFile())
        return false;
    QMessageBox box(QMessageBox::Information, say("FFmpegが見つかりません", "FFmpeg was not found"),
                    purpose + "\n\n" + ffmpegOffer() +
                        say("\nすでに持っている場合は、「設定」でffmpeg.exeを選んでください。",
                            "\nIf you already have it, choose ffmpeg.exe in Settings."),
                    QMessageBox::NoButton, front());
    auto install = box.addButton(say("インストール", "Install"), QMessageBox::AcceptRole);
    auto site = box.addButton(say("配布サイトを開く", "Open website"), QMessageBox::ActionRole);
    box.addButton(say("キャンセル", "Cancel"), QMessageBox::RejectRole);
    showBox(box, install);
    if (box.clickedButton() == install)
        fetchFfmpeg(retry);
    else if (box.clickedButton() == site)
        openFfmpegSite();
    return true;
}

void Editor::fetchFfmpeg(std::function<void()> done) {
    const auto folder =
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("ffmpeg");
    auto program = std::make_shared<QString>(), failure = std::make_shared<QString>();
    task(
        [=](Progress &job) {
            try {
                *program = installFfmpeg(ffmpegBuild(), folder, job);
            } catch (const QString &error) {
                job.check();
                *failure = error;
            }
            return Outcome{};
        },
        [=, this](Data) {
            if (failure->isEmpty()) {
                settings.setValue("ffmpeg", *program);
                done();
                return;
            }
            QMessageBox box(QMessageBox::Warning, "FFmpeg",
                            *failure +
                                say("\n\n配布サイトからダウンロードし、「設定」でffmpeg.exeを選ぶこと"
                                    "もできます。",
                                    "\n\nYou can also download it from the website and choose "
                                    "ffmpeg.exe in Settings."),
                            QMessageBox::NoButton, front());
            auto site = box.addButton(say("配布サイトを開く", "Open website"), QMessageBox::ActionRole);
            showBox(box, box.addButton(say("閉じる", "Close"), QMessageBox::RejectRole));
            if (box.clickedButton() == site)
                openFfmpegSite();
        });
}

// A line for the path of a program, with a button that looks for it.
static QLineEdit *addProgram(QVBoxLayout *layout, const QString &title, const QString &path,
                             const QString &usual) {
    layout->addWidget(new QLabel(title));
    auto row = new QHBoxLayout;
    layout->addLayout(row);
    auto input = new QLineEdit(path);
    row->addWidget(input);
    offerUsual(input, {[usual] { return QFileInfo(usual).fileName(); },
                       [=] { return usual.isEmpty() || input->text() == usual; },
                       [=] { input->setText(usual); }});
    auto button = new QPushButton(say("選ぶ", "Browse"));
    button->setAutoDefault(false);
    row->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, input, [input] {
        const auto file = QFileDialog::getOpenFileName(
            input, say("実行ファイルを選ぶ", "Choose a program"),
            input->text().isEmpty() ? qEnvironmentVariable("ProgramFiles") : input->text(),
            typeFilter(say("アプリ", "Programs"), {"exe"}));
        if (!file.isEmpty())
            input->setText(file);
    });
    return input;
}

// Without a folder, exports lie beside the score.
static QLineEdit *addFolder(QFormLayout *layout, const QString &path) {
    auto input = new QLineEdit(QDir::toNativeSeparators(path));
    input->setPlaceholderText(say("楽譜と同じ場所", "Beside the score"));
    input->setClearButtonEnabled(true);
    offerUsual(input, {[] { return say("楽譜と同じ場所", "beside the score"); },
                       [input] { return input->text().isEmpty(); }, [input] { input->clear(); }});
    auto button = new QPushButton(say("選ぶ", "Browse"));
    button->setAutoDefault(false);
    auto row = new QHBoxLayout;
    row->addWidget(input);
    row->addWidget(button);
    layout->addRow(say("出力の保存先", "Folder for exports"), row);
    QObject::connect(button, &QPushButton::clicked, input, [input] {
        const auto chosen = QFileDialog::getExistingDirectory(
            input, say("出力の保存先を選ぶ", "Choose the folder for exports"),
            input->text().isEmpty() ? lastFolder("scoreFolder") : input->text());
        if (!chosen.isEmpty())
            input->setText(QDir::toNativeSeparators(chosen));
    });
    return input;
}

// Offers to install FFmpeg as long as the path does not lead to it.
QWidget *Editor::ffmpegRow(QLineEdit *path) {
    auto offer = new QWidget;
    auto row = new QHBoxLayout(offer);
    row->setContentsMargins(0, 0, 0, 0);
    auto words = new QLabel(say("FFmpegが見つかりません。", "FFmpeg was not found. ") + ffmpegOffer());
    words->setWordWrap(true);
    row->addWidget(words, 1);
    auto install = new QPushButton(say("インストール", "Install"));
    auto site = new QPushButton(say("配布サイトを開く", "Open website"));
    for (auto button : {install, site}) {
        button->setAutoDefault(false);
        row->addWidget(button);
    }
    connect(install, &QPushButton::clicked, path,
            [this, path] { fetchFfmpeg([this, path] { path->setText(tools(false).ffmpeg); }); });
    connect(site, &QPushButton::clicked, path, openFfmpegSite);
    const auto look = [=] { offer->setVisible(!QFileInfo(path->text()).isFile()); };
    connect(path, &QLineEdit::textChanged, offer, look);
    look();
    return offer;
}

void Editor::setDark(bool on) {
    settings.setValue("dark", on);
    spread([this, on] {
        dark = on;
        applyTheme();
    });
}

// Tells whether the words on the screen have to change.
bool Editor::setLanguage(const QString &code) {
    settings.setValue("language", code);
    const bool before = english;
    chooseLanguage(settings);
    return english != before;
}

void Editor::setup() {
    const auto now = tools(false);
    setup({now.engine, tools(true).engine, now.ffmpeg, settings.value("exportFolder").toString(),
           now.sound, dark, settings.value("language").toString()});
}

// The appearance and the language are used as soon as they are chosen, the
// rest when it is saved.
void Editor::setup(Preferences shown) {
    constexpr int reopen = 2; // besides accepted and rejected: in the other language
    QDialog dialog(this);
    dialog.setWindowTitle(say("設定", "Settings"));
    dialog.resize(660, 470);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);
    auto choices = new QFormLayout;
    layout->addLayout(choices);
    auto theme = new ComboBox;
    theme->addItems({say("ライトモード", "Light"), recommended(say("ダークモード", "Dark"))});
    theme->setCurrentIndex(dark ? 1 : 0);
    connect(theme, &QComboBox::currentIndexChanged, &dialog, [this](int n) { setDark(n == 1); });
    choices->addRow(say("外観", "Appearance"), theme);
    const auto offer = [](QComboBox *box, int usual) {
        offerUsual(box,
                   {[=] { return box->itemText(usual).remove(recommended({})); },
                    [=] { return box->currentIndex() == usual; }, [=] { box->setCurrentIndex(usual); }});
    };
    offer(theme, 1);
    auto language = new ComboBox;
    language->addItem(say("自動 (Windowsの表示言語)", "Automatic (Windows language)"), "");
    language->addItem("日本語", "ja");
    language->addItem("English", "en");
    language->setCurrentIndex(qMax(0, language->findData(settings.value("language").toString())));
    connect(language, &QComboBox::currentIndexChanged, &dialog, [this, language, &dialog] {
        if (setLanguage(language->currentData().toString()))
            dialog.done(reopen);
    });
    choices->addRow("言語 / Language", language);
    offer(language, 0);
    auto sound = new ComboBox;
    sound->addItems(
        {recommended(say("標準音源 (MuseScore Basic)", "Standard sounds (MuseScore Basic)")),
         say("楽譜の音源 (失敗したら標準音源)", "Sounds of the score (standard sounds if they fail)"),
         say("楽譜の音源だけを使う", "Only the sounds of the score")});
    sound->setToolTip(
        say("次に楽譜を開いたときから使います。", "Used from the next score that is opened."));
    sound->setCurrentIndex(shown.sound);
    choices->addRow(say("楽譜の音声を作る音源", "Sounds for the score"), sound);
    offer(sound, 0);
    auto folder = addFolder(choices, shown.folder);
    auto heading = new QLabel(say("使用するソフト", "Programs"));
    heading->setObjectName("heading");
    layout->addSpacing(8);
    layout->addWidget(heading);
    layout->addWidget(new QLabel(
        say("ふだん使っているソフトの実行ファイルを指定してください。\n."
            "msczchanを開くにはMuseChanが必要です。動画の書き出しと音声の差し替えにはFFmpegを使います。",
            "Choose the programs you normally use.\nOpening .msczchan files needs MuseChan. FFmpeg is "
            "used to export videos and replace audio.")));
    auto regular = addProgram(
        layout,
        say("MuseScore StudioかMuseChan (.mscz、.mscx)", "MuseScore Studio or MuseChan (.mscz, .mscx)"),
        shown.regular, usualEngine());
    auto fork = addProgram(layout, "MuseChan  (.msczchan)", shown.fork, {});
    auto ffmpeg = addProgram(layout, "FFmpeg  (ffmpeg.exe)", shown.ffmpeg, usualFfmpeg());
    layout->addWidget(ffmpegRow(ffmpeg));
    layout->addStretch();
    auto ok = addCancelAndSave(dialog, layout);
    auto info = new QPushButton(say("このソフトについて", "About this program"));
    info->setAutoDefault(false);
    static_cast<QHBoxLayout *>(layout->itemAt(layout->count() - 1)->layout())->insertWidget(0, info);
    connect(info, &QPushButton::clicked, &dialog, [this] { about(); });
    connect(ok, &QPushButton::clicked, &dialog, [&] {
        for (auto box : {regular, fork, ffmpeg})
            if (!box->text().isEmpty() && !QFileInfo(box->text()).isAbsolute()) {
                showWarning(&dialog, say("設定", "Settings"),
                            say("実行ファイルの場所を、ドライブ名から指定してください。",
                                "Enter the full path of the program, including the drive."));
                box->setFocus();
                shiver(box);
                return;
            }
        if (const auto text = folder->text().trimmed();
            !text.isEmpty() && (!QFileInfo(text).isAbsolute() || !QFileInfo(text).isDir())) {
            showWarning(&dialog, say("設定", "Settings"),
                        say("出力の保存先が見つかりません。あるフォルダーを選んでください。",
                            "The folder for exports was not found. Please choose one that exists."));
            folder->setFocus();
            shiver(folder);
            return;
        }
        dialog.accept();
    });
    if (shown.place) {
        dialog.move(*shown.place);
        language->setFocus();
    }
    const int result = dialog.exec();
    if (result == reopen) {
        const Preferences entered{regular->text(),       fork->text(), ffmpeg->text(), folder->text(),
                                  sound->currentIndex(), shown.dark,   shown.language, dialog.pos()};
        auto next = rebuild();
        QTimer::singleShot(0, next, [next, entered] { next->setup(entered); });
        return;
    }
    auto window = this;
    if (result == QDialog::Accepted) {
        if (regular->text() != tools(false).engine || fork->text() != tools(true).engine)
            settings.remove("basicScores");
        settings.setValue("musescore", regular->text());
        settings.setValue("musechan", fork->text());
        settings.setValue("ffmpeg", ffmpeg->text());
        settings.setValue("scoreSound", sound->currentIndex());
        settings.setValue("exportFolder", QDir::fromNativeSeparators(folder->text().trimmed()));
        refresh();
    } else {
        if (dark != shown.dark)
            setDark(shown.dark);
        if (setLanguage(shown.language))
            window = rebuild();
    }
    window->openWaiting();
}

void Editor::warn(const QString &message) { showWarning(front(), "ScoreVideoChan", message); }

bool Editor::ask(const QString &title, const QString &question, const QString &yes) {
    return confirm(front(), title, question, yes);
}

// What a new dialog belongs to: another open dialog or the main window.
QWidget *Editor::front() {
    auto dialog = QApplication::activeModalWidget();
    return dialog ? dialog : this;
}

static QString stageText(Progress::Stage stage) {
    switch (stage) {
    case Progress::Preparing:
        return say("準備しています…", "Preparing…");
    case Progress::Notation:
        return say("楽譜を読み込んでいます…", "Reading the score…");
    case Progress::Parsing:
        return say("画面の割り付けを調べています…", "Finding the systems…");
    case Progress::Joining:
        return say("横スクロール用に楽譜を1行につないでいます…", "Joining the score to a single line…");
    case Progress::Audio:
        return say("楽譜の音源で音声を作っています…", "Making the audio with the sounds of the score…");
    case Progress::BasicAudio:
        return say("標準音源(MuseScore Basic)で音声を作っています…",
                   "Making the audio with standard sounds (MuseScore Basic)…");
    case Progress::Encoding:
        return say("動画を書き出しています…", "Exporting the video…");
    case Progress::Decoding:
        return say("音声ファイルを読み込んでいます…", "Reading the audio file…");
    case Progress::Matching:
        return say("楽譜の音と音量の変化を比べています…", "Comparing the loudness with the score…");
    case Progress::Downloading:
        return say("FFmpegをダウンロードしています…", "Downloading FFmpeg…");
    }
    return {};
}

// Runs work on another thread behind a progress dialog, then success on this one.
void Editor::task(std::function<Outcome(Progress &)> work, std::function<void(Data)> success) {
    busy = true;
    auto progress = std::make_shared<Progress>();
    auto dialog = new QProgressDialog(say("処理中…", "Working…"), say("中止", "Cancel"), 0, 100, front());
    dialog->setWindowModality(Qt::WindowModal);
    dialog->setMinimumDuration(0);
    dialog->setAutoClose(false);
    dialog->setAutoReset(false);
    connect(dialog, &QProgressDialog::canceled, dialog, [progress] { progress->cancel = true; });
    auto poll = new QTimer(dialog);
    connect(poll, &QTimer::timeout, dialog, [=] {
        if (progress->cancel)
            return;
        const auto label = stageText(progress->stage);
        if (dialog->labelText() != label)
            dialog->setLabelText(label);
        dialog->setValue(qMin(99, progress->percent.load()));
    });
    poll->start(100);
    auto watcher = new QFutureWatcher<Outcome>(this);
    connect(watcher, &QFutureWatcher<Outcome>::finished, this, [=, this] {
        const auto result = watcher->result();
        watcher->deleteLater();
        poll->stop();
        dialog->hide();
        dialog->deleteLater();
        busy = false;
        if (result.error.isEmpty())
            success(result.data);
        else if (!progress->cancel) {
            notify(say("処理を完了できませんでした", "The work could not be finished"),
                   result.error.section('\n', 0, 0));
            warn(result.error);
        }
    });
    watcher->setFuture(QtConcurrent::run([=] {
        try {
            return work(*progress);
        } catch (const QString &error) {
            return Outcome{{}, error};
        } catch (...) {
            return Outcome{{}, say("処理を完了できませんでした。", "The work could not be finished.")};
        }
    }));
}

// The dialog itself asks before replacing a file. Only a name whose extension
// was added afterwards has to be checked here.
QString Editor::askSaveName(const QString &title, const QString &start, const QString &filter,
                            const QStringList &suffixes) {
    auto file = QFileDialog::getSaveFileName(front(), title, start, filter);
    const auto matches = [&](const QString &suffix) {
        return file.endsWith(suffix, Qt::CaseInsensitive);
    };
    if (file.isEmpty() || std::ranges::any_of(suffixes, matches))
        return file;
    file += suffixes.first();
    if (QFileInfo::exists(file) && !ask(say("上書きの確認", "Replace file"),
                                        say("同じ名前のファイルがあります。上書きしますか?\n",
                                            "A file with this name already exists. Replace it?\n") +
                                            file,
                                        say("上書き", "Replace")))
        file.clear();
    return file;
}

// Tells about finished work while another program is in front.
void Editor::notify(const QString &title, const QString &text) {
    if (QApplication::activeWindow())
        return;
    QApplication::alert(this);
    if (!tray) {
        tray = new QSystemTrayIcon(windowIcon(), this);
        auto raiseWindow = [this] {
            setWindowState(windowState() & ~Qt::WindowMinimized);
            raise();
            activateWindow();
        };
        connect(tray, &QSystemTrayIcon::messageClicked, this, raiseWindow);
        connect(tray, &QSystemTrayIcon::activated, this, raiseWindow);
        connect(qApp, &QGuiApplication::applicationStateChanged, tray,
                [this](Qt::ApplicationState state) {
                    if (state == Qt::ApplicationActive)
                        tray->hide();
                });
    }
    tray->show();
    tray->showMessage(title, text, windowIcon());
}

bool Editor::save() {
    if (!data || busy)
        return false;
    auto file = project;
    if (file.isEmpty()) {
        const QFileInfo source(data->source);
        file = askSaveName(
            say("編集内容を保存", "Save edits"),
            source.absoluteDir().filePath(source.completeBaseName() + ".svchan"),
            say("ScoreVideoChanのプロジェクト (*.svchan)", "ScoreVideoChan project (*.svchan)"),
            {".svchan"});
        if (file.isEmpty())
            return false;
    }
    try {
        saveProject(*data, edit, file);
    } catch (const QString &error) {
        project.clear(); // ask for another place next time
        warn(error);
        return false;
    }
    project = file;
    saved = edit;
    relinked = false;
    refresh();
    return true;
}

bool Editor::leave() {
    if (busy)
        return false;
    if (!modified())
        return true;
    QMessageBox box(QMessageBox::Question, say("編集内容の保存", "Unsaved changes"),
                    say("編集内容を保存しますか?", "Save your changes?"), QMessageBox::NoButton, this);
    auto yes = box.addButton(say("保存", "Save"), QMessageBox::AcceptRole);
    auto no = box.addButton(say("保存しない", "Don't save"), QMessageBox::DestructiveRole);
    box.addButton(say("キャンセル", "Cancel"), QMessageBox::RejectRole);
    showBox(box, yes);
    return box.clickedButton() == yes ? save() : box.clickedButton() == no;
}

// A project refers to other files. One on another computer is only opened after
// confirmation.
bool Editor::allowed(const QString &file) {
    return !QDir::fromNativeSeparators(file).startsWith("//") ||
           ask(say("ネットワーク上のファイル", "File on the network"),
               say("プロジェクトが、ほかのコンピューターにあるファイルを使っています。開きますか?\n",
                   "The project uses a file on another computer. Open it?\n") +
                   file,
               say("開く", "Open"));
}

bool Editor::locate(QString &file, const QString &title, const QString &filter) {
    if (!allowed(file))
        file.clear();
    else if (!QFileInfo(file).isFile())
        file = QFileDialog::getOpenFileName(this, title, lastFolder("scoreFolder"), filter);
    return !file.isEmpty();
}

// Asks for files of a project that are not where they were. The score is needed.
bool Editor::locateFiles(Project &opened) {
    auto &e = opened.edit;
    if (!locate(opened.source, say("移動した楽譜を選ぶ", "Find the moved score"),
                say("楽譜とMIDI (*.mscz *.msczchan *.mscx *.mid *.midi)",
                    "Scores and MIDI files (*.mscz *.msczchan *.mscx *.mid *.midi)")))
        return false;
    // Several parts of the piece may use the same one. It is asked for only once.
    const auto find = [this, known = std::make_shared<QHash<QString, QString>>()](
                          Gallery::Kind kind, QString &file, const QString &title, auto read,
                          const QString &otherwise) {
        const auto before = file;
        if (before.isEmpty())
            return;
        if (const auto found = known->constFind(before); found != known->cend()) {
            file = *found;
            return;
        }
        const auto keep = qScopeGuard([&] { (*known)[before] = file; });
        if (!locate(file, title, imageFilter()))
            return;
        try {
            if (file != before) // other projects find it by its name from now on
                file = Gallery::add(kind, file);
            read(file);
        } catch (const QString &error) {
            warn(error + otherwise);
            file.clear();
        }
    };
    const auto findMask = [&find](QString &file) {
        find(Gallery::Transitions, file,
             say("移動したトランジション画像を選ぶ", "Find the moved transition image"), readMask,
             say("\nトランジションをフェードに戻します。", "\nThe transition goes back to a fade."));
    };
    for (int act = 0; act <= e.acts.size(); ++act) {
        findMask(e.look(act).maskPath);
        find(
            Gallery::Backgrounds, e.look(act).backdrop.picture,
            say("移動した背景画像を選ぶ", "Find the moved background image"),
            [](const QString &file) { readBackground(file); },
            say("\n背景を白い紙に戻します。", "\nThe background goes back to white paper."));
        find(
            Gallery::Backgrounds, e.look(act).backdrop.over.picture,
            say("移動した重ねる画像を選ぶ", "Find the moved image on top"),
            [](const QString &file) { readBackground(file); },
            say("\n画像を重ねずに開きます。", "\nThe project opens without it."));
        if (act)
            findMask(e.acts[act - 1].entrance.maskPath);
    }
    find(
        Gallery::Icons, e.opening.icon, say("移動したアイコンの画像を選ぶ", "Find the moved icon"),
        [](const QString &file) { readBackground(file); },
        say("\nアイコンなしで開きます。", "\nThe project opens without it."));
    if (!e.piano.midi.isEmpty() &&
        !locate(e.piano.midi, say("移動したMIDIを選ぶ", "Find the moved MIDI file"),
                typeFilter(say("MIDIファイル", "MIDI files"), midiTypes)))
        e.piano.shift = 0;
    if (!e.audioPath.isEmpty() &&
        !locate(e.audioPath, say("移動した音声を選ぶ", "Find the moved audio"), audioFilter()))
        dropAudio(e, e.intro);
    for (auto file : {&e.cover.figure, &e.cover.picture})
        if (!allowed(*file))
            file->clear();
    return true;
}

// The images of a template may have been deleted, moved or damaged since. Returns
// their names. Those that were used before are not the fault of the template.
static QString dropMissing(Edit &e, const Edit &before = {}) {
    QStringList missing;
    const auto check = [&](QString &file, const QString &old, auto read) {
        if (file.isEmpty() || file == old)
            return;
        try {
            read(file);
        } catch (const QString &) {
            missing.append(QFileInfo(std::exchange(file, {})).fileName());
        }
    };
    const auto exists = [](const QString &file) {
        if (!QFileInfo::exists(file))
            throw file;
    };
    check(e.maskPath, before.maskPath, readMask);
    check(e.backdrop.picture, before.backdrop.picture, exists);
    check(e.backdrop.over.picture, before.backdrop.over.picture, exists);
    check(e.cover.figure, before.cover.figure, exists);
    check(e.cover.picture, before.cover.picture, exists);
    return missing.join('\n');
}

void Editor::open(QString file) {
    if (locked() || file.isEmpty())
        return;
    if (file.endsWith("." + Templates::sharedType, Qt::CaseInsensitive)) {
        templates->receive(file);
        return;
    }
    player.pause();
    if (!leave())
        return;
    settings.setValue("scoreFolder", QFileInfo(file).absolutePath());
    Project opened;
    QString path;
    bool moved = false;
    const bool legacy = file.endsWith(".svc.json", Qt::CaseInsensitive);
    const bool isProject = legacy || file.endsWith(".svchan", Qt::CaseInsensitive);
    if (isProject) {
        try {
            opened = loadProject(file);
        } catch (const QString &error) {
            warn(error);
            return;
        }
        // The older format is only read. Saving asks for a new .svchan file.
        if (!legacy)
            path = file;
        const auto before = opened;
        if (!locateFiles(opened))
            return;
        moved = opened.source != before.source || !(opened.edit == before.edit);
        // Without FFmpeg the project would lose its replaced audio.
        if (!opened.edit.audioPath.isEmpty() &&
            missingFfmpeg(say("このプロジェクトは音声を差し替えているため、開くにはFFmpegが必要です。",
                              "This project has replaced audio. Opening it needs FFmpeg."),
                          [this, file] { open(file); }))
            return;
        file = opened.source;
    }
    const bool fork = file.endsWith(".msczchan", Qt::CaseInsensitive);
    const auto apps = tools(fork);
    if (!QFileInfo(apps.engine).isFile()) {
        warn(fork ? say("「設定」でMuseChanの実行ファイルを指定してください。",
                        "Choose the MuseChan program in Settings.")
                  : say("「設定」でMuseScore StudioかMuseChanの実行ファイルを指定してください。",
                        "Choose the MuseScore Studio or MuseChan program in Settings."));
        return;
    }
    auto audioError = std::make_shared<QString>(), midiError = std::make_shared<QString>();
    task(
        [=](Progress &job) {
            auto result = importFile(file, apps, job);
            if (const auto &midi = opened.edit.piano.midi; !midi.isEmpty()) {
                try {
                    result->midis[midi] = readMidi(midi);
                } catch (const QString &error) {
                    *midiError = error;
                }
            }
            const auto &sound = opened.edit.audioPath;
            if (!sound.isEmpty()) {
                try {
                    result->sounds[sound] = decodeAudio(*result, sound, apps.ffmpeg, job);
                } catch (const QString &error) {
                    job.check();
                    *audioError = error;
                }
            }
            return Outcome{result, {}};
        },
        [=, this](Data result) {
            if (isProject && result->hash != opened.hash) {
                warn(say("楽譜の内容がプロジェクトを保存したときと違うため、開けません。保存したときの楽"
                         "譜を用意してください。",
                         "The score has changed since the project was saved, so it cannot be opened. "
                         "Please provide the score as it was."));
                return;
            }
            if (apps.sound != Tools::Basic) {
                auto remembered = apps.basicScores;
                remembered.removeAll(result->hash);
                if (result->basicAudio)
                    remembered.prepend(result->hash);
                settings.setValue("basicScores", remembered.mid(0, 64));
            }
            auto e = isProject ? opened.edit : Templates::fresh(result->printed());
            if (!isProject) {
                dropMissing(e);
                // As in the last video
                e.fps = settings.value("fps").toInt() == 60 ? 60 : 30;
                e.fine = settings.value("fine").toInt() == 2 ? 2 : 1;
                e.opening.maker = settings.value("maker").toString();
                e.opening.icon = settings.value("makerIcon").toString();
                e.opening.shape = qBound(0, settings.value("makerShape").toInt(), int(Opening::Square));
                if (!QFileInfo::exists(e.opening.icon))
                    e.opening.icon.clear();
                keptCards(e);
            }
            if (!audioError->isEmpty()) {
                dropAudio(e, e.intro);
            }
            if (!midiError->isEmpty()) {
                e.piano.midi.clear();
                e.piano.shift = 0;
            }
            showData(result, e, path);
            relinked = moved || !audioError->isEmpty() || !midiError->isEmpty();
            refresh();
            if (!midiError->isEmpty())
                warn(say("選んだMIDIを使えないため、楽譜から作ったMIDIに戻しました。\n",
                         "The chosen MIDI file cannot be used. The one made from the score is used "
                         "instead.\n") +
                     *midiError);
            if (!audioError->isEmpty())
                warn(say("差し替えた音声を使えないため、楽譜から作った音声に戻しました。\n",
                         "The replacement audio cannot be used. The audio made from the score is used "
                         "instead.\n") +
                     *audioError);
        });
}

void Editor::showData(Data result, const Edit &e, const QString &path) {
    player.pause();
    player.load({});
    audioNote->clear();
    data = retimed(result, e.timing);
    project = path;
    video = upright = {};
    picture.clear();
    plan = arrange(*data, e);
    edit = plan.edit;
    // Older projects do not tell where their looks come from.
    for (auto kind : Templates::kinds)
        if (auto &origin = Templates::originIn(kind, edit); origin.isEmpty())
            origin = Templates::match(kind, edit);
    saved = edit;
    relinked = false;
    undo.clear();
    redo.clear();
    player.pos = 0;
    plan.edit = edit;
    timeline->letGo();
    timeline->plan = &plan;
    timeline->music = &data->music;
    named.clear();
    timeline->fit();
    canvas->present();
    refresh();
    timeline->build();
    enter(name, {-16, 0}, 420);
}

void Editor::offerExports() {
    auto menu = new QMenu(this);
    menu->setObjectName("icons");
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const auto add = [&](const QString &shape, const QString &text, const QString &tip, auto action) {
        auto entry = menu->addAction(lineIcon(shape, palette().color(QPalette::WindowText),
                                              palette().color(QPalette::PlaceholderText)),
                                     text, this, action);
        entry->setToolTip(tip);
        return entry;
    };
    // One of each kind at a time
    const auto addVideo = [&](Exports::Kind kind, const QString &shape, const QString &text,
                              const QString &tip, auto action) {
        const bool writing = exports->running(kind);
        add(shape, writing ? say("%1 (出力しています)", "%1 (exporting)").arg(text) : text, tip, action)
            ->setEnabled(!writing);
    };
    addVideo(Exports::Usual, "video", say("通常動画", "Video"), say("横長の動画です。", "The wide one"),
             [this] { makeVideo(); });
    addVideo(Exports::Upright, "upright", say("Shorts動画", "Shorts video"),
             say("縦長の動画です。動画の上か下にタイトルが入ります。", "An upright video with a title"),
             [this] { makeShorts(); });
    menu->addSeparator();
    add("picture", say("サムネイル", "Thumbnail"),
        say("動画に付ける画像です。", "The picture that goes with the video"),
        [this] { makeThumbnail(); });
    add("text", say("タイトルと概要欄", "Title and description"),
        say("動画のタイトルと、曲の情報やチャプターを並べた説明文を作ります。",
            "A title for the video, and a text with facts about the piece and its chapters"),
        [this] { makeCaption(); });
    if (exports->hiddenPercent() >= 0) {
        menu->addSeparator();
        menu->addAction(say("進み具合を表示", "Show progress"), this, [this] { exports->reveal(); });
    }
    menu->setToolTipsVisible(true);
    const int wide = menu->sizeHint().width();
    menu->popup(
        exportButton->mapToGlobal(QPoint(exportButton->width() - wide, exportButton->height() + 4)));
}

// The folder from the settings may be on a drive that is not there now.
QString Editor::newFile(const QString &ending) const {
    const QFileInfo source(data->source);
    const auto usual = settings.value("exportFolder").toString();
    const QDir folder = usual.isEmpty() || !QFileInfo(usual).isDir() ? source.absoluteDir() : QDir(usual);
    return folder.filePath(source.completeBaseName() + ending);
}

QString Editor::askVideo(const QString &title, const QString &start) {
    return askSaveName(title, start, say("動画 (*.mp4)", "Video (*.mp4)"), {".mp4"});
}

bool Editor::writable(const Target &target) {
    if (exports->writes(target.file)) {
        warn(say("このファイルには、別の動画を出力しています。別の名前にしてください。",
                 "Another video is being written to this file. Please choose another name."));
        return false;
    }
    return target.agreed || !QFileInfo::exists(target.file) ||
           ask(say("上書きの確認", "Replace file"),
               say("同じ名前のファイルがあります。上書きしますか?\n",
                   "A file with this name already exists. Replace it?\n") +
                   QDir::toNativeSeparators(target.file),
               say("上書き", "Replace"));
}

bool Editor::noFfmpeg(std::function<void()> retry) {
    return missingFfmpeg(say("動画の出力にはFFmpegが必要です。", "Exporting a video needs FFmpeg."),
                         std::move(retry));
}

Make Editor::make() const { return {edit.fps, edit.fine, settings.value("card").toBool()}; }

void Editor::setMake(const Make &make) {
    settings.setValue("fps", make.fps);
    settings.setValue("fine", make.fine);
    settings.setValue("card", make.card);
    change([&](Edit &e) {
        e.fps = make.fps;
        e.fine = make.fine;
    });
}

// A last look at the settings, which the page for the video has as well.
void Editor::makeVideo() {
    if (!data || busy || exports->running(Exports::Usual))
        return;
    player.pause();
    if (noFfmpeg([this] { makeVideo(); }))
        return;
    const auto &[from, to] = timeline->range();
    const auto length = timeText(to - from, false);
    const auto words = edit.extent.kind == Extent::All
                           ? say("全体 (%1)", "Everything (%1)").arg(length)
                           : say("%1から%2まで (%3)", "%1 to %2 (%3)")
                                 .arg(timeText(from, false), timeText(to, false), length);
    ExportDialog dialog(this, make(), words, videoPlace->target());
    dialog.place->ask = videoPlace->ask;
    dialog.allowed = [this](const Target &target) { return writable(target); };
    dialog.chooseRange = [this] { showPage("video"); };
    dialog.place->changed = [&] { video = dialog.place->target(); };
    dialog.concerns->go = [&](int ms) {
        dialog.reject();
        player.seek(ms);
    };
    dialog.boxes.changed = [&] { dialog.concerns->look(inspection(dialog.make())); };
    dialog.boxes.changed();
    const bool go = dialog.exec() == QDialog::Accepted;
    setMake(dialog.make());
    if (go)
        writeVideo();
}

// At once, with the settings of the page for the video.
void Editor::startVideo() {
    if (!data || busy || exports->running(Exports::Usual) || noFfmpeg([this] { startVideo(); }))
        return;
    player.pause();
    if (writable(videoPlace->target()))
        writeVideo();
}

void Editor::writeVideo() {
    exports->start({Exports::Usual,
                    data,
                    cut(plan, edit.extent, data->music),
                    {},
                    tools(false).ffmpeg,
                    videoPlace->target().file,
                    make().card});
    video.agreed = false; // the next one asks again
    refresh();
}

void Editor::makeShorts() {
    if (!data || busy || exports->running(Exports::Upright))
        return;
    player.pause();
    ShortsDialog dialog(this, data, plan, make());
    dialog.place->set(upright.file.isEmpty() ? Target{newFile("-shorts.mp4")} : upright);
    dialog.place->ask = [this](const QString &start) {
        return askVideo(say("Shorts動画の保存先", "Save Shorts video"), start);
    };
    dialog.place->changed = [&] { upright = dialog.place->target(); };
    dialog.exportNow = [&] {
        const auto target = dialog.place->target();
        if (noFfmpeg([] {}) || !writable(target))
            return false;
        upright.agreed = false; // the next one asks again
        auto shown = cut(plan, dialog.result(), *data);
        shown.edit.fps = dialog.make().fps;
        shown.edit.fine = dialog.make().fine;
        exports->start({Exports::Upright, data, shown, dialog.result(), tools(false).ffmpeg, target.file,
                        dialog.make().card});
        return true;
    };
    dialog.exec();
    setMake(dialog.make());
    playBar->refresh(); // the volume may be another one
    auto shorts = dialog.result();
    if (!shorts.named) // the texts still come from the score
        shorts.title = edit.shorts.title, shorts.subtitle = edit.shorts.subtitle;
    change([&](Edit &e) { e.shorts = shorts; });
    keepFinale();
}

void Editor::makeCaption() {
    if (!data || busy)
        return;
    player.pause();
    settings.beginGroup("caption");
    const char *kind = data->printed() ? "kind" : "kindOfMidi";
    CaptionStyle style;
    const std::initializer_list<std::pair<const char *, bool CaptionStyle::*>> switches{
        {"facts", &CaptionStyle::facts},
        {"details", &CaptionStyle::details},
        {"chapters", &CaptionStyle::chapters},
        {"tidy", &CaptionStyle::tidy}};
    for (const auto &[key, member] : switches)
        style.*member = settings.value(key, style.*member).toBool();
    style.footer = settings.value("footer").toString();
    style.form = settings.value("form").toInt();
    style.kind = settings.value(kind, CaptionStyle::usualKind(data->printed())).toString();
    settings.endGroup();
    CaptionDialog dialog(this, data, cut(plan, edit.extent, data->music), edit.caption, style);
    dialog.save = [this](const QString &text) { return saveCaption(text); };
    dialog.exec();
    settings.beginGroup("caption");
    for (const auto &[key, member] : switches)
        settings.setValue(key, dialog.style().*member);
    settings.setValue("footer", dialog.style().footer);
    settings.setValue("form", dialog.style().form);
    settings.setValue(kind, dialog.style().kind);
    settings.endGroup();
    auto caption = dialog.result();
    if (!caption.named) { // the facts still come from the score
        const auto &before = edit.caption;
        caption.title = before.title;
        caption.subtitle = before.subtitle;
        caption.composer = before.composer;
        caption.arranger = before.arranger;
        caption.lyricist = before.lyricist;
    }
    change([&](Edit &e) { e.caption = caption; });
}

QString Editor::saveCaption(const QString &text) {
    const auto file = askSaveName(say("概要欄の保存先", "Save description"), newFile(".txt"),
                                  say("テキスト (*.txt)", "Text (*.txt)"), {".txt"});
    if (file.isEmpty())
        return {};
    QSaveFile target(file);
    if (!target.open(QIODevice::WriteOnly) || target.write(text.toUtf8()) < 0 || !target.commit())
        return say("保存できません。保存先を確認してください。",
                   "It could not be saved. Check the folder.");
    return say("保存しました。 ", "Saved. ") + QFileInfo(file).fileName();
}

void Editor::makeThumbnail() {
    if (!data || busy)
        return;
    player.pause();
    ThumbnailDialog dialog(this, data, edit.cover,
                           lastFolder("figureFolder", QStandardPaths::PicturesLocation));
    dialog.save = [&](const QImage &image) { return saveThumbnail(image, dialog.result()); };
    dialog.exec();
    settings.setValue("figureFolder", dialog.folder());
    auto cover = dialog.result();
    if (!cover.named) // the texts still come from the score
        cover.title = edit.cover.title, cover.subtitle = edit.cover.subtitle;
    forgetImages();
    change([&](Edit &e) { e.cover = cover; });
}

// Returns what to tell in the dialog, or nothing if no file was chosen.
QString Editor::saveThumbnail(const QImage &image, const Cover &cover) {
    const auto file = askSaveName(
        say("サムネイルの保存先", "Save thumbnail"), picture.isEmpty() ? newFile(".jpg") : picture,
        say("JPEG画像 (*.jpg *.jpeg);;PNG画像 (*.png)", "JPEG image (*.jpg *.jpeg);;PNG image (*.png)"),
        {".jpg", ".jpeg", ".png"});
    if (file.isEmpty())
        return {};
    if (QFileInfo(file) == QFileInfo(cover.figure) || QFileInfo(file) == QFileInfo(cover.picture))
        return say("サムネイルに使っている画像には上書きできません。別の名前にしてください。",
                   "This would replace an image used in the thumbnail. Please choose another name.");
    QSaveFile target(file);
    const bool png = file.endsWith(".png", Qt::CaseInsensitive);
    if (!target.open(QIODevice::WriteOnly) || !image.save(&target, png ? "PNG" : "JPEG", png ? -1 : 93) ||
        !target.commit())
        return say("サムネイルを保存できません。保存先を確認してください。",
                   "The thumbnail could not be saved. Check the folder.");
    picture = file;
    return say("保存しました。\n", "Saved.\n") + QFileInfo(file).fileName();
}

// The thumbnail and the Short go with the video, unless someone has worked on them.
void Editor::applyTemplate(Edit next, const Templates::Look &look) {
    QStringList told;
    const int at = act();
    for (const auto &[kind, changed, kept] :
         {std::tuple{Templates::Thumbnails,
                     say("サムネイルも「%1」にしました。", "The thumbnail now has “%1” as well."),
                     say("サムネイルは手で調整してあるので、変えていません。",
                         "The thumbnail was adjusted by hand, so it stays as it is.")},
          {Templates::Uprights, say("Shortsは「%1」にしました。", "The Short now has “%1”."),
           say("Shortsは手で調整してあるので、変えていません。",
               "The Short was adjusted by hand, so it stays as it is.")}}) {
        const auto partner = at ? std::nullopt : Templates::partner(kind, look);
        if (!partner)
            continue;
        const auto both = Templates::apply(kind, next, *partner);
        if (both == next)
            continue;
        const bool free = Templates::plain(kind, edit);
        told.append(free ? changed.arg(partner->name) : kept);
        if (free)
            next = both;
    }
    if (!data->printed() && !next.visual.on()) // or there would be nothing to be seen
        next.visual = edit.look(at).visual;
    const auto missing = dropMissing(next, partOf(edit, at));
    canvas->dress();
    apply(whole(next));
    templates->tell(told.join('\n'));
    if (!missing.isEmpty())
        warn(say("「%1」の画像を読み込めないため、その画像を使わずに適用しました。\n",
                 "An image of “%1” could not be read, so it was applied without it.\n")
                 .arg(look.name) +
             missing);
}

void Editor::useMidi(const QString &path) {
    if (!data || locked() || path.isEmpty())
        return;
    const auto file = QFileInfo(path).absoluteFilePath();
    settings.setValue("midiFolder", QFileInfo(file).absolutePath());
    QList<Note> notes;
    try {
        notes = readMidi(file);
        if (notes.isEmpty())
            throw say("このMIDIには、鍵盤で鳴らせる音がありません。\n",
                      "This MIDI file has no notes for the keyboard.\n") +
                file;
    } catch (const QString &error) {
        warn(error);
        return;
    }
    previewPool.waitForDone(); // it may be reading them
    concerns->settle();
    addNotes(*data, file, notes);
    change([&](Edit &e) {
        e.piano.on = true;
        e.piano.midi = file;
        e.piano.shift = matchNotes((data->original ? data->original : data)->notes, notes);
    });
}

void Editor::replaceAudio(const QString &path, bool reuse) {
    if (!data || locked() || path.isEmpty())
        return;
    const auto file = QFileInfo(path).absoluteFilePath();
    player.pause();
    if (missingFfmpeg(say("音声の差し替えにはFFmpegが必要です。", "Replacing the audio needs FFmpeg."),
                      [=, this] { replaceAudio(path, reuse); }))
        return;
    const auto ffmpeg = tools(false).ffmpeg;
    const auto known = reuse ? data->sounds.value(file) : QString();
    auto match = std::make_shared<Match>();
    auto decoded = std::make_shared<QString>();
    task(
        [=, d = data](Progress &job) {
            job.percent = 10;
            *decoded = known.isEmpty() ? decodeAudio(*d, file, ffmpeg, job) : known;
            *match = matchAudio(*d, *decoded, ffmpeg, job);
            return Outcome{d, {}};
        },
        [=, this](Data) {
            concerns->settle(); // it may be reading them
            addSound(*data, file, *decoded);
            audioNote->setText(
                !match->timing.isEmpty()
                    ? say("テンポが楽譜と違うため、小節ごとに位置を合わせました(ずれは最大%1秒)。",
                          "Its tempo is not that of the score, so every measure was aligned (by up to "
                          "%1 seconds).")
                          .arg(qAbs(match->drift) / 1000., 0, 'f', 1)
                : match->matched ? say("音量の変化から、開始位置を合わせました。",
                                       "The start was aligned by loudness.")
                                 : say("自動では合わせられませんでした。「開始位置」を調整してください。",
                                       "Automatic alignment did not work. Please adjust Start."));
            change([&](Edit &e) {
                e = retimed(e, match->timing, plan.intro);
                e.audioPath = file;
                e.audioStart = match->start;
                e.audioEnd = match->end;
            });
            if (!match->matched)
                warn(say(
                    "音量の変化が楽譜の音と合いませんでした。\n別の曲か、繰り返しなどの構成が違う音源の"
                    "可能性があります。\n最初に音が出る位置だけを合わせたので、再生しながら「開始位"
                    "置」を調整してください。",
                    "The loudness does not match the score.\nThis may be another piece, or "
                    "audio with a different structure, such as its repeats.\nOnly the first sound was "
                    "aligned. Please play it and adjust Start."));
            else if (match->timing.isEmpty() && qAbs(match->drift) > 150)
                warn(say("曲の終わりまでに約%1秒ずれます。楽譜とテンポが違う可能性があります。\n"
                         "楽譜のテンポを音声に合わせてから、開き直してください。",
                         "The audio drifts by about %1 seconds by the end. Its tempo may differ from the "
                         "score.\nPlease match the tempo in the score and open it again.")
                         .arg(qAbs(match->drift) / 1000., 0, 'f', 1));
        });
}
