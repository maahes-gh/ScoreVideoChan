#include "exports.h"
#include "film.h"
#include <QAccessible>
#include <QtConcurrent>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

static QString nameOf(Exports::Kind kind) {
    return kind == Exports::Upright ? say("Shorts動画", "Shorts video") : say("通常動画", "video");
}

static constexpr int cardWidth = 340, corner = 16;
static constexpr int beat = 200;      // ms
static constexpr int glimpse = 8'000; // ms that good news stay

// A tick on a disc that jumps up when a video is ready.
class Exports::Done : public QWidget {
  public:
    Done() { setFixedSize(20, 20); }
    void start() { drawn.to(1); }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(10, 10);
        const double size = Pace::spring(qMin(1., drawn / .6)),
                     tick = Pace::calm(qMax(0., drawn - .4) / .6);
        painter.save();
        painter.scale(size, size);
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().color(QPalette::Accent));
        painter.drawEllipse(QPointF(), 8.6, 8.6);
        painter.restore();
        QPainterPath way(QPointF(-3.9, .2));
        way.lineTo(-1.2, 2.9);
        way.lineTo(4, -2.8);
        QPen pen(Hues::of(false).onGold, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        const double length = way.length() / pen.widthF();
        pen.setDashPattern({qMax(.01, length * tick), length * 2});
        painter.setPen(pen);
        if (tick > 0)
            painter.drawPath(way);
    }

  private:
    Glide drawn{this, 520, Pace::even};
};

Exports::Exports(QWidget *window) : QWidget(window) {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    setFixedWidth(cardWidth);
    auto shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(24);
    shadow->setOffset(0, 4);
    shadow->setColor(QColor(0, 0, 0, 70));
    setGraphicsEffect(shadow);
    window->installEventFilter(this);
    away.step = [this] { place(); };
    connect(&timer, &QTimer::timeout, this, &Exports::tick);
    hide();
}

bool Exports::eventFilter(QObject *target, QEvent *event) {
    if (target == parent() && event->type() == QEvent::Resize && isVisible())
        place();
    return QWidget::eventFilter(target, event);
}

// The cards tell how much room they need only once they are styled, and again with other words.
bool Exports::event(QEvent *event) {
    const bool done = QWidget::event(event);
    if (event->type() == QEvent::LayoutRequest)
        place();
    return done;
}

void Exports::place() {
    const bool some = std::ranges::any_of(jobs, [](auto job) { return job && !job->hidden; });
    const bool enters = some && isHidden();
    setVisible(some);
    if (!some)
        return;
    layout()->activate();
    resize(cardWidth, layout()->hasHeightForWidth() ? layout()->heightForWidth(cardWidth)
                                                    : layout()->sizeHint().height());
    const QPoint home =
        parentWidget()->rect().bottomRight() + QPoint(1 - corner, 1 - corner) - QPoint(width(), height());
    raise();
    if (enters) { // comes back here for every step
        away.set(cardWidth + corner);
        away.to(0, 320);
        return;
    }
    move(home + QPoint(qRound(away), 0));
}

void Exports::slideOut(const Job &job) {
    if (std::ranges::none_of(jobs, [&](auto other) { return other && other != &job && !other->hidden; }))
        withdraw(this, {cardWidth + corner, 0});
}

void Exports::tick() {
    for (auto job : jobs) {
        if (!job)
            continue;
        if (job->running)
            tell(*job);
        else if (job->error.isEmpty() || job->progress->cancel) {
            // Nobody has to click good news away, but they wait for somebody to look.
            if (window()->isActiveWindow() && !job->underMouse() &&
                !job->isAncestorOf(QApplication::focusWidget()))
                job->shownFor += beat;
            if (job->shownFor >= glimpse)
                drop(job->order.kind);
        }
    }
    if (std::ranges::none_of(jobs, [](auto job) { return job != nullptr; }))
        timer.stop();
    moved();
}

void Exports::drop(Kind kind) {
    if (auto job = std::exchange(jobs[kind], nullptr)) {
        if (!job->hidden)
            slideOut(*job);
        job->hide();
        layout()->removeWidget(job);
        job->deleteLater();
    }
    place();
}

void Exports::setHidden(Job &job, bool on) {
    if (on && !job.hidden)
        slideOut(job);
    job.hidden = on;
    job.setVisible(!on);
    place();
    moved();
}

void Exports::reveal() {
    for (auto job : jobs)
        if (job && job->hidden)
            setHidden(*job, false);
}

int Exports::hiddenPercent() const {
    int least = -1;
    for (auto job : jobs)
        if (job && job->running && job->hidden)
            least = least < 0 ? job->percent : qMin(least, job->percent);
    return least;
}

// The threads keep what they need and stop at the next frame.
Exports::~Exports() { cancel(); }

void Exports::cancel() {
    for (auto job : jobs)
        if (job && job->running)
            job->progress->cancel = true;
}

bool Exports::writes(const QString &file) const {
    return std::ranges::any_of(jobs, [&](auto job) {
        return job && job->running &&
               !QFileInfo(job->order.dest)
                    .absoluteFilePath()
                    .compare(QFileInfo(file).absoluteFilePath(), Qt::CaseInsensitive);
    });
}

Exports::Job *Exports::newCard(const Order &order) {
    auto job = new Job;
    job->done = new Done;
    job->order = order;
    job->setObjectName("job");
    job->setAttribute(Qt::WA_StyledBackground);
    auto card = new QVBoxLayout(job);
    card->setContentsMargins(14, 8, 8, 10);
    card->setSpacing(6);
    auto top = new QHBoxLayout, bottom = new QHBoxLayout;
    job->words->setWordWrap(true);
    job->done->hide();
    top->addWidget(job->done, 0, Qt::AlignVCenter);
    top->addWidget(job->words, 1);
    job->close = iconButton("close", say("隠す (出力は続きます)", "Hide (the export goes on)"));
    top->addWidget(job->close, 0, Qt::AlignTop);
    card->addLayout(top);
    job->bar->setObjectName("thin");
    job->bar->setRange(0, 1000);
    job->filled.step = [job] { job->bar->setValue(qRound(job->filled * 10)); };
    job->bar->setTextVisible(false);
    job->bar->setFixedHeight(4);
    auto line = new QHBoxLayout;
    line->setContentsMargins(0, 0, 6, 0);
    line->addWidget(job->bar);
    card->addLayout(line);
    job->rest->setObjectName("field");
    job->rest->setWordWrap(true);
    bottom->addWidget(job->rest, 1);
    job->action->setText(say("中止", "Cancel"));
    bottom->addWidget(job->action, 0, Qt::AlignBottom);
    bottom->setContentsMargins(0, 0, 6, 0);
    card->addLayout(bottom);
    for (auto button : {job->close, job->action})
        button->setFocusPolicy(Qt::TabFocus); // a click leaves the keys to the editor
    connect(job->close, &QPushButton::clicked, this, [this, job] {
        if (job->running)
            setHidden(*job, true);
        else
            drop(job->order.kind);
    });
    connect(job->action, &QPushButton::clicked, job, [job] {
        job->progress->cancel = true;
        job->action->setEnabled(false);
    });
    return job;
}

void Exports::start(const Order &order) {
    if (running(order.kind))
        return;
    drop(order.kind);
    auto job = jobs[order.kind] = newCard(order);
    layout()->addWidget(job);
    job->clock.start();
    timer.start(beat);
    tell(*job);
    place();

    using Result = QPair<QString, QString>; // the path and an error
    auto watcher = new QFutureWatcher<Result>(job);
    connect(watcher, &QFutureWatcherBase::finished, job, [this, job, watcher] {
        std::tie(job->made, job->error) = std::pair(watcher->result().first, watcher->result().second);
        end(*job);
    });
    watcher->setFuture(QtConcurrent::run([order, progress = job->progress]() -> Result {
        SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); // the computer stays awake
        Result result;
        try {
            result.first = exportVideo({*order.data, order.plan, order.ffmpeg, order.dest,
                                        order.shorts ? &*order.shorts : nullptr, order.card},
                                       *progress);
        } catch (const QString &error) {
            result.second = error;
        } catch (...) {
            result.second = say("動画を出力できませんでした。", "The video could not be exported.");
        }
        SetThreadExecutionState(ES_CONTINUOUS);
        return result;
    }));
    changed();
}

void Exports::tell(Job &job) {
    const int percent = job.progress->percent;
    job.words->setText(job.progress->cancel
                           ? say("%1を中止しています", "Cancelling the %1").arg(nameOf(job.order.kind))
                           : say("%1を出力しています", "Exporting the %1").arg(nameOf(job.order.kind)));
    job.percent = qMin(99, percent);
    job.filled.to(job.percent);
    // The first frames take longer than the others.
    const auto passed = job.clock.elapsed();
    const auto done = QString("%1%").arg(job.percent);
    if (percent < 3 || passed < 3000) {
        job.rest->setText(done);
        return;
    }
    const auto rest = passed * (100 - percent) / percent / 1000;
    job.rest->setText(done + (rest < 60
                                  ? say("、残り1分未満", ", less than a minute left")
                                  : say("、残り約%1分", ", about %1 min left").arg((rest + 30) / 60)));
}

void Exports::end(Job &job) {
    job.running = false;
    const auto name = nameOf(job.order.kind);
    const bool cancelled = job.progress->cancel, good = job.error.isEmpty();
    job.bar->hide();
    job.rest->clear();
    job.action->setEnabled(true);
    job.action->disconnect();
    if (good) {
        const QFileInfo file(job.made);
        job.words->setText(say("%1を保存しました", "The %1 was saved").arg(name));
        job.words->setToolTip(QDir::toNativeSeparators(job.made));
        const auto shown = job.rest->fontMetrics().elidedText(file.fileName(), Qt::ElideMiddle, 180);
        job.rest->setText(
            job.made == job.order.dest
                ? shown
                : say("%1 (元のファイルは使用中)", "%1 (the old file is in use)").arg(shown));
        if (job.order.card && job.progress->encoder == Encoders::Processor)
            job.rest->setText(job.rest->text() +
                              say("\nグラフィックボードを使えないため、CPUで圧縮しました。",
                                  "\nThe graphics card cannot do this, so the processor did it."));
        job.action->setText(say("フォルダーを開く", "Open folder"));
        connect(job.action, &QPushButton::clicked, &job, [folder = file.absolutePath()] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
        });
        notify(say("%1の出力が終わりました", "Your %1 is ready").arg(name), file.fileName());
    } else if (cancelled) {
        job.words->setText(say("%1の出力を中止しました", "The export of the %1 was cancelled").arg(name));
        job.action->hide();
    } else {
        const auto first = job.error.section('\n', 0, 0);
        job.words->setText(say("%1を出力できませんでした", "The %1 could not be exported").arg(name));
        job.rest->setText(first);
        job.action->setText(say("詳細", "Details"));
        connect(job.action, &QPushButton::clicked, &job,
                [this, error = job.error] { showWarning(window(), "ScoreVideoChan", error); });
        notify(say("%1を出力できませんでした", "The %1 could not be exported").arg(name), first);
    }
    job.close->setToolTip(say("この表示を消す", "Hide this"));
    job.close->setAccessibleName(job.close->toolTip());
    QAccessibleAnnouncementEvent spoken(&job, job.words->text());
    QAccessible::updateAccessibility(&spoken);
    setHidden(job, false);
    if (good) {
        job.done->show();
        QTimer::singleShot(0, &job, [this, &job] { // now it has its place
            job.done->start();
            celebrate(window(), job.done->mapTo(window(), job.done->rect().center()));
        });
    }
    changed();
}
