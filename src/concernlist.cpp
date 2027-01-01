#include "concernlist.h"
#include "ease.h"
#include <QtConcurrent>

ConcernList::ConcernList() {
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(6);
    setLayout(rows);
    pool.setMaxThreadCount(1);
    pause.setSingleShot(true);
    pause.setInterval(250);
    connect(&pause, &QTimer::timeout, this, &ConcernList::start);
    hide();
}

ConcernList::~ConcernList() { pool.waitForDone(); }

void ConcernList::look(Work work) {
    next = std::move(work);
    pause.start();
}

void ConcernList::start() {
    if (working || !next)
        return;
    working = true;
    auto watcher = new QFutureWatcher<QList<Concern>>(this);
    connect(watcher, &QFutureWatcher<QList<Concern>>::finished, this, [this, watcher] {
        watcher->deleteLater();
        working = false;
        if (next) // the settings have changed since
            start();
        else
            list(watcher->result());
    });
    watcher->setFuture(QtConcurrent::run(&pool, std::exchange(next, {})));
}

void ConcernList::list(const QList<Concern> &concerns) {
    QStringList texts;
    for (const auto &concern : concerns)
        texts.append(concern.text + QString::number(concern.ms));
    if (told == texts)
        return;
    told = texts;
    while (auto item = rows->takeAt(0)) {
        if (auto widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    auto heading = new QLabel(
        concerns.isEmpty() ? say("出力前のチェック: 気になる点はありません。", "Check: nothing found.")
                           : say("出力前のチェック", "Before you export"));
    heading->setObjectName(concerns.isEmpty() ? "hint" : "listName");
    heading->setWordWrap(true);
    rows->addWidget(heading);
    for (const auto &concern : concerns.first(qMin<qsizetype>(most, concerns.size()))) {
        auto row = new QWidget;
        auto line = new QHBoxLayout(row);
        line->setContentsMargins(0, 0, 0, 0);
        line->setSpacing(8);
        auto text = new QLabel(concern.text);
        text->setWordWrap(true);
        line->addWidget(text, 1);
        if (go) {
            auto button = new QPushButton(timeText(concern.ms, false));
            button->setObjectName("quiet");
            button->setAutoDefault(false);
            button->setToolTip(
                say("この場所をプレビューで開きます。", "Shows this place in the preview."));
            button->setAccessibleName(say("%1を開く: ", "Show %1: ").arg(button->text()) + concern.text);
            connect(button, &QPushButton::clicked, this, [this, ms = concern.ms] { go(ms); });
            line->addWidget(button, 0, Qt::AlignTop);
        }
        rows->addWidget(row);
    }
    if (concerns.size() > most) {
        auto rest =
            new QLabel(say("ほかに%1件あります。", "There are %1 more.").arg(concerns.size() - most));
        rest->setObjectName("hint");
        rows->addWidget(rest);
    }
    show();
    shown();
    enter(this, {0, 8});
}
