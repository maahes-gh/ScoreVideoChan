// The window about the program itself: its version, updates and links.
#include "editor.h"

static QPushButton *addLink(QBoxLayout *row, const QString &text, const QString &target) {
    auto button = new QPushButton(text);
    button->setAutoDefault(false);
    button->setToolTip(target);
    row->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, button,
                     [target] { QDesktopServices::openUrl(QUrl(target)); });
    return button;
}

static QLabel *addText(QVBoxLayout *layout, const QString &text, const char *name) {
    auto label = new QLabel(text);
    label->setObjectName(name);
    label->setWordWrap(true);
    layout->addWidget(label);
    return label;
}

static QString updateText(const Updates &updates) {
    switch (updates.state) {
    case Updates::State::Unknown:
        return say("まだ確認していません。", "Not checked yet.");
    case Updates::State::Asking:
        return say("確認しています…", "Checking…");
    case Updates::State::Newest:
        return say("最新のバージョンです。", "You have the newest version.");
    case Updates::State::Outdated:
        return say("バージョン%1が公開されています。", "Version %1 is available.")
            .arg(updates.latest.version.toString());
    case Updates::State::Failed:
        break;
    }
    return say("確認できませんでした。インターネットの接続を確かめるか、時間をおいてもう一度確認して"
               "ください。",
               "The check failed. Check your internet connection or try again later.");
}

void Editor::startUpdates() {
    if (settings.value("checkUpdates", true).toBool())
        updates->ask();
}

void Editor::follow(std::shared_ptr<Updates> next) {
    updates = std::move(next);
    updates->changed = [this] { showUpdate(); };
    showUpdate();
}

// A new version only shows a button. Nothing gets in the way of the work.
void Editor::showUpdate() {
    updateButton->setVisible(updates->state == Updates::State::Outdated);
    if (updateButton->isVisibleTo(this))
        updateButton->setToolTip(updateText(*updates));
    if (aboutChanged)
        aboutChanged();
}

void Editor::about() {
    QDialog dialog(front());
    dialog.setWindowTitle(say("このソフトについて", "About ScoreVideoChan"));
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->addStrut(470); // the same width whatever the texts say

    auto top = new QHBoxLayout;
    top->setSpacing(16);
    layout->addLayout(top);
    auto logo = new QLabel;
    logo->setPixmap(windowIcon().pixmap(QSize(64, 64), devicePixelRatioF()));
    top->addWidget(logo);
    auto words = new QVBoxLayout;
    words->setSpacing(4);
    top->addLayout(words, 1);
    auto title = addText(words, "ScoreVideoChan", "title");
    title->setWordWrap(false);
    auto version = addText(words, say("バージョン ", "Version ") + QCoreApplication::applicationVersion(),
                           "version");
    version->setTextInteractionFlags(Qt::TextSelectableByMouse); // for a report
    addText(words, say("楽譜を動画にするアプリです。", "Turns scores into videos."), "field");

    addText(layout, say("更新", "Updates"), "heading");
    auto row = new QHBoxLayout;
    layout->addLayout(row);
    auto state = new QLabel;
    state->setObjectName("updateState");
    state->setWordWrap(true);
    state->setMinimumWidth(260);
    row->addWidget(state, 1);
    auto check = new QPushButton(say("更新を確認", "Check now"));
    check->setAutoDefault(false);
    row->addWidget(check);
    connect(check, &QPushButton::clicked, &dialog, [this] { updates->ask(); });
    auto download = new QPushButton(say("ダウンロードページを開く", "Open download page"));
    download->setObjectName("primary"); // the way on, if there is one
    row->addWidget(download);
    connect(download, &QPushButton::clicked, &dialog,
            [this] { QDesktopServices::openUrl(updates->latest.page); });
    auto always =
        new CheckBox(recommended(say("起動時に更新を確認する", "Check when the program starts")));
    always->setChecked(settings.value("checkUpdates", true).toBool());
    layout->addWidget(always);
    connect(always, &QCheckBox::toggled, &dialog,
            [this](bool on) { settings.setValue("checkUpdates", on); });
    offerUsual(always, {[] { return say("オン", "on"); }, [always] { return always->isChecked(); },
                        [always] { always->setChecked(true); }});
    addText(layout,
            say("公開中のバージョンをGitHubに問い合わせます。\n楽譜や設定は送りません。",
                "Asks GitHub for the published version.\nYour scores and settings are not sent."),
            "field");

    addText(layout, say("リンク", "Links"), "heading");
    auto links = new QHBoxLayout;
    layout->addLayout(links);
    addLink(links, "GitHub", homePage);
    addLink(links, say("更新履歴", "Release notes"), homePage + "/releases");
    addLink(links, say("不具合の報告", "Report a problem"), homePage + "/issues");
    links->addStretch();

    addText(layout, say("ライセンス", "License"), "heading");
    addText(layout,
            say("© 2026 Maahes  GNU General Public License v3.0\nQt %1、FFmpegのライブラリー、"
                "Google Fontsの書体を使っています。",
                "© 2026 Maahes  GNU General Public License v3.0\nUses Qt %1, the FFmpeg libraries and "
                "typefaces from Google Fonts.")
                .arg(qVersion()),
            "field");
    auto terms = new QHBoxLayout;
    layout->addLayout(terms);
    // The installer puts the texts beside the program.
    const auto folder = QCoreApplication::applicationDirPath() + "/licenses";
    addLink(terms, say("ライセンスの全文", "License texts"),
            QFileInfo(folder).isDir() ? QUrl::fromLocalFile(folder).toString()
                                      : homePage + "/tree/main/installer");
    terms->addStretch();

    auto last = new QHBoxLayout;
    layout->addSpacing(6);
    layout->addLayout(last);
    last->addStretch();
    auto close = new QPushButton(say("閉じる", "Close"));
    last->addWidget(close);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);

    aboutChanged = [=, this] {
        const bool outdated = updates->state == Updates::State::Outdated;
        state->setText(updateText(*updates));
        check->setEnabled(updates->state != Updates::State::Asking);
        check->setVisible(!outdated);
        download->setVisible(outdated);
        (outdated ? download : close)->setDefault(true);
    };
    aboutChanged();
    dialog.exec();
    aboutChanged = {};
}
