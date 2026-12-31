#include "tilelist.h"
#include <QtConcurrent>

namespace {
constexpr int edge = 5, nameHeight = 24;

// Pictures that were drawn before, by what is on them.
QCache<QByteArray, QImage> &known() {
    static QCache<QByteArray, QImage> all(800);
    return all;
}
} // namespace

// One choice: its picture with the name below.
class TileList::Tile : public QAbstractButton {
  public:
    Tile(TileList *l, const Choice &c) : choice(c), list(l) {
        setFixedSize(list->pictureSize + QSize(2 * edge, 2 * edge + nameHeight));
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        setAccessibleName(choice.name);
        setAccessibleDescription(choice.about);
        connect(this, &QAbstractButton::clicked, this, [this] {
            list->close();
            list->picked(choice.key);
        });
    }
    const Choice choice;
    QImage picture;
    QImage frame; // of the moving picture, null while it is still
    bool usual = false;
    Glide clear{this, Beat::usual, Pace::arrive, 1}; // how much of the picture is there

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        if (list->opened.runs()) { // one row after the other
            const int row = mapTo(list->scroll->viewport(), QPoint()).y() / height();
            const double there = Pace::arrive(qBound(0., (list->opened - .1 * qMin(row, 5)) / .5, 1.));
            painter.setOpacity(there);
            painter.translate(0, 14 * (1 - there));
        }
        const auto colours = palette();
        const auto ink = colours.color(QPalette::WindowText),
                   muted = colours.color(QPalette::PlaceholderText);
        const QRectF whole = QRectF(rect()).adjusted(1, 1, -1, -1);
        if (isChecked() || lit > 0) {
            auto fill = colours.color(isChecked() ? QPalette::Highlight : QPalette::AlternateBase);
            if (!isChecked())
                fill.setAlphaF(float(lit));
            painter.setPen(Qt::NoPen);
            painter.setBrush(fill);
            painter.drawRoundedRect(whole, 6, 6);
        }
        const QRectF place(QPointF(edge, edge), list->pictureSize);
        QPainterPath shape;
        shape.addRoundedRect(place, 3, 3);
        painter.save();
        painter.setClipPath(shape);
        const auto &shown = frame.isNull() ? picture : frame;
        if (shown.isNull() || clear < 1)
            painter.fillRect(place, colours.color(QPalette::AlternateBase));
        painter.setOpacity(painter.opacity() * clear);
        painter.drawImage(place, shown);
        painter.restore();
        auto line = muted; // white ones have to end somewhere
        line.setAlpha(110);
        painter.setPen(QPen(line, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(shape);
        if (hasFocus()) {
            painter.setPen(QPen(ink, 1.5));
            painter.drawRoundedRect(whole, 6, 6);
        }
        auto words = QRect(edge + 2, height() - nameHeight - 2, width() - 2 * edge - 4, nameHeight);
        if (usual) {
            const auto mark = say("既定", "Default");
            painter.setPen(colours.color(QPalette::Link));
            painter.drawText(words, Qt::AlignRight | Qt::AlignVCenter, mark);
            words.setRight(words.right() - fontMetrics().horizontalAdvance(mark) - 6);
        }
        painter.setPen(ink);
        painter.drawText(words, Qt::AlignLeft | Qt::AlignVCenter,
                         fontMetrics().elidedText(choice.name, Qt::ElideRight, words.width()));
    }
    void enterEvent(QEnterEvent *) override {
        lit.to(1);
        list->point(this);
    }
    void leaveEvent(QEvent *) override {
        lit.to(0);
        list->point(nullptr);
    }
    void focusInEvent(QFocusEvent *e) override {
        QAbstractButton::focusInEvent(e);
        list->scroll->ensureWidgetVisible(this, 0, 40);
        list->point(this);
    }
    void keyPressEvent(QKeyEvent *e) override {
        switch (e->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            return click();
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Up:
        case Qt::Key_Down:
            return list->step(this, e->key());
        default:
            QAbstractButton::keyPressEvent(e);
        }
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        if (list->asked)
            list->asked(choice.key, e->reason() == QContextMenuEvent::Keyboard
                                        ? mapToGlobal(rect().center())
                                        : e->globalPos());
    }

  private:
    TileList *const list;
    Glide lit{this};
};

TileList::TileList(QWidget *parent, const QString &name, const QString &h, QSize picture, int across)
    : QFrame(parent, Qt::Popup), hint(h), pictureSize(picture), columns(across),
      opened(this, 440, Pace::even) {
    opened.step = [this] { scroll->viewport()->update(); };
    setObjectName("templates");
    setAttribute(Qt::WA_NoMouseReplay); // the click on the button that closes it must not open it again
    setAccessibleName(name);
    pool.setMaxThreadCount(qMax(1, QThread::idealThreadCount() / 2));
    pool.setExpiryTimeout(3000); // ms, each of them keeps pictures of a whole screen
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 8, 6, 10);
    layout->setSpacing(6);
    auto top = new QHBoxLayout;
    auto title = new QLabel(name);
    title->setObjectName("listName");
    title->setContentsMargins(edge, 0, 0, 0);
    top->addWidget(title, 1);
    closeButton->setFixedSize(33, 33);
    closeButton->setFocusPolicy(Qt::TabFocus);
    connect(closeButton, &QPushButton::clicked, this, [this] { close(); });
    top->addWidget(closeButton);
    layout->addLayout(top);
    scroll->setWidgetResizable(true);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    glideWheel(scroll);
    layout->addWidget(scroll, 1);
    about->setObjectName("hint");
    about->setWordWrap(true);
    about->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    about->setContentsMargins(edge, 0, edge, 0);
    layout->addWidget(about);
    point(nullptr);
    timer.setInterval(33);
    connect(&timer, &QTimer::timeout, this, [this] { nextFrame(); });
}

// The rest of the pictures is not needed any more.
TileList::~TileList() { pool.clear(); }

void TileList::fill(const QList<Choice> &choices) {
    point(nullptr);
    tiles.clear();
    inside = new QWidget;
    auto layout = new QVBoxLayout(inside);
    layout->setContentsMargins(0, 0, 8, 0);
    layout->setSpacing(2);
    QGridLayout *grid = nullptr;
    QString group;
    for (int place = 0; const auto &choice : choices) {
        if (!grid || choice.group != group) {
            group = choice.group;
            auto heading = new QLabel(group);
            heading->setObjectName("heading");
            heading->setContentsMargins(edge, 0, 0, 2);
            layout->addWidget(heading);
            grid = new QGridLayout;
            grid->setSpacing(2);
            grid->setColumnStretch(columns, 1);
            layout->addLayout(grid);
            place = 0;
        }
        auto tile = new Tile(this, choice);
        grid->addWidget(tile, place / columns, place % columns);
        ++place;
        tiles.append(tile);
    }
    layout->addStretch();
    scroll->setWidget(inside); // deletes the one before
    for (auto tile : tiles)
        draw(tile);
}

void TileList::mark(const QString &now, const QString &usual) {
    for (auto tile : tiles) {
        tile->setChecked(tile->choice.key == now);
        tile->usual = tile->choice.key == usual;
        tile->update();
    }
}

// Takes a picture from before, or has it drawn while the list is already open.
void TileList::draw(Tile *tile) {
    const auto &id = tile->choice.id;
    if (const auto picture = known().object(id)) {
        tile->picture = *picture;
        return;
    }
    if (drawing.contains(id))
        return;
    drawing.insert(id);
    const auto size = pictureSize * devicePixelRatio();
    QtConcurrent::run(&pool, [draw = tile->choice.draw, size] {
        return draw(size, -1);
    }).then(this, [this, id](const QImage &picture) {
        drawing.remove(id);
        if (picture.isNull())
            return;
        known().insert(id, new QImage(picture));
        for (auto other : tiles)
            if (other->choice.id == id) {
                other->picture = picture;
                other->clear.set(0);
                other->clear.to(1);
            }
    });
}

void TileList::point(Tile *tile) {
    about->setText(tile && !tile->choice.about.isEmpty() ? tile->choice.about : hint);
    if (tile == playing)
        return;
    if (playing) {
        playing->frame = {};
        playing->update();
    }
    playing = tile && tile->choice.lasts && animated() ? tile : nullptr;
    if (!playing) {
        timer.stop();
        return;
    }
    clock.start();
    timer.start();
}

// One at a time. A slow computer shows fewer of them.
void TileList::nextFrame() {
    if (busy)
        return;
    busy = true;
    const auto size = pictureSize * devicePixelRatio();
    const int ms = int(clock.elapsed() % playing->choice.lasts);
    QtConcurrent::run(&pool, [draw = playing->choice.draw, size, ms] {
        return draw(size, ms);
    }).then(this, [this, id = playing->choice.id](const QImage &frame) {
        busy = false;
        if (!playing || playing->choice.id != id)
            return;
        playing->frame = frame;
        playing->update();
    });
}

void TileList::hideEvent(QHideEvent *e) {
    QFrame::hideEvent(e);
    point(nullptr);
}

// Moves to the nearest tile in the direction of an arrow key.
void TileList::step(const Tile *from, int key) {
    const auto centre = [this](const Tile *tile) { return tile->mapTo(inside, tile->rect().center()); };
    const bool level = key == Qt::Key_Left || key == Qt::Key_Right;
    const int sign = key == Qt::Key_Left || key == Qt::Key_Up ? -1 : 1;
    if (level) { // goes on in the next row
        if (const auto next = tiles.value(tiles.indexOf(from) + sign))
            next->setFocus();
        return;
    }
    Tile *best = nullptr;
    int nearest = INT_MAX;
    for (auto tile : tiles) {
        const auto way = centre(tile) - centre(from);
        const int down = way.y() * sign, far = down * 10 + qAbs(way.x());
        if (down > 0 && far < nearest) {
            nearest = far;
            best = tile;
        }
    }
    if (best)
        best->setFocus();
}

void TileList::open(const QWidget *button) {
    const auto room = button->screen()->availableGeometry();
    setShape(closeButton, "close"); // the colours may have changed
    about->setFixedHeight(2 * about->fontMetrics().lineSpacing() + 4);
    layout()->activate();
    const auto margins = layout()->contentsMargins();
    const int around = margins.top() + margins.bottom() + closeButton->height() + about->height() +
                       2 * layout()->spacing() + 2;
    const auto content = inside->sizeHint();
    resize(content.width() + margins.left() + margins.right() + 10,
           qMin(content.height() + around, qMin(960, room.height() - 40)));
    const auto below = button->mapToGlobal(QPoint(0, button->height() + 2));
    move(qBound(room.left(), below.x(), qMax(room.left(), room.right() - width())),
         qBound(room.top(), below.y(), qMax(room.top(), room.bottom() - height())));
    opened.set(0);
    show();
    opened.to(1);
    const auto now = std::ranges::find_if(tiles, &QAbstractButton::isChecked);
    if (now != tiles.end())
        (*now)->setFocus();
    else if (!tiles.isEmpty())
        tiles.first()->setFocus();
}
