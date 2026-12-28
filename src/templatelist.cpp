#include "templatelist.h"
#include <QtConcurrent>

namespace {
constexpr QSize pictureSize(132, 74);
constexpr int columns = 6, edge = 5, nameHeight = 24;

// Pictures that were drawn before, by what is on them.
QCache<QByteArray, QImage> &known() {
    static QCache<QByteArray, QImage> all(500);
    return all;
}
} // namespace

// One template: its picture with the name below.
class TemplateList::Tile : public QAbstractButton {
  public:
    Tile(TemplateList *l, const Templates::Look &t) : look(t), list(l) {
        setFixedSize(pictureSize + QSize(2 * edge, 2 * edge + nameHeight));
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        setAccessibleName(look.name);
        setAccessibleDescription(look.about);
        // The names on the pictures of the thumbnails depend on the language.
        id = QByteArray::number(int(list->kind)) + (english ? "e" : "j") +
             QJsonDocument(encodeEdit(look.edit, Gallery::home())).toJson(QJsonDocument::Compact);
        connect(this, &QAbstractButton::clicked, this, [this] {
            list->close();
            list->picked(look.key);
        });
    }
    const Templates::Look look;
    QByteArray id;
    QImage picture;
    bool usual = false;

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const auto colours = palette();
        const auto ink = colours.color(QPalette::WindowText),
                   muted = colours.color(QPalette::PlaceholderText);
        const QRectF whole = QRectF(rect()).adjusted(1, 1, -1, -1);
        if (isChecked() || underMouse()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(colours.color(isChecked() ? QPalette::Highlight : QPalette::AlternateBase));
            painter.drawRoundedRect(whole, 6, 6);
        }
        const QRectF place(QPointF(edge, edge), pictureSize);
        QPainterPath shape;
        shape.addRoundedRect(place, 3, 3);
        painter.save();
        painter.setClipPath(shape);
        if (picture.isNull())
            painter.fillRect(place, colours.color(QPalette::AlternateBase));
        else
            painter.drawImage(place, picture);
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
                         fontMetrics().elidedText(look.name, Qt::ElideRight, words.width()));
    }
    void enterEvent(QEnterEvent *) override { list->describe(this); }
    void leaveEvent(QEvent *) override { list->describe(nullptr); }
    void focusInEvent(QFocusEvent *e) override {
        QAbstractButton::focusInEvent(e);
        list->scroll->ensureWidgetVisible(this, 0, 40);
        list->describe(this);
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
        list->asked(look.key, e->reason() == QContextMenuEvent::Keyboard ? mapToGlobal(rect().center())
                                                                         : e->globalPos());
    }

  private:
    TemplateList *const list;
};

TemplateList::TemplateList(Templates::Kind k, QWidget *parent) : QFrame(parent, Qt::Popup), kind(k) {
    setObjectName("templates");
    setAttribute(Qt::WA_NoMouseReplay); // the click on the button that closes it must not open it again
    setAccessibleName(say("テンプレートの一覧", "List of templates"));
    pool.setMaxThreadCount(qMax(1, QThread::idealThreadCount() / 2));
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 8, 6, 10);
    layout->setSpacing(6);
    scroll->setWidgetResizable(true);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(scroll, 1);
    about->setObjectName("hint");
    about->setWordWrap(true);
    about->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    about->setContentsMargins(edge, 0, edge, 0);
    layout->addWidget(about);
    describe(nullptr);
}

// The rest of the pictures is not needed any more.
TemplateList::~TemplateList() { pool.clear(); }

void TemplateList::fill(const QList<Templates::Look> &looks) {
    tiles.clear();
    inside = new QWidget;
    auto layout = new QVBoxLayout(inside);
    layout->setContentsMargins(0, 0, 8, 0);
    layout->setSpacing(2);
    QGridLayout *grid = nullptr;
    QString group;
    for (int place = 0; const auto &look : looks) {
        const auto name = look.preset ? look.group : say("保存したテンプレート", "Your templates");
        if (!grid || name != group) {
            group = name;
            auto heading = new QLabel(name);
            heading->setObjectName("heading");
            heading->setContentsMargins(edge, 0, 0, 2);
            layout->addWidget(heading);
            grid = new QGridLayout;
            grid->setSpacing(2);
            grid->setColumnStretch(columns, 1);
            layout->addLayout(grid);
            place = 0;
        }
        auto tile = new Tile(this, look);
        grid->addWidget(tile, place / columns, place % columns);
        ++place;
        tiles.append(tile);
    }
    layout->addStretch();
    scroll->setWidget(inside); // deletes the one before
    for (auto tile : tiles)
        draw(tile);
}

void TemplateList::mark(const QString &now, const QString &usual) {
    for (auto tile : tiles) {
        tile->setChecked(tile->look.key == now);
        tile->usual = tile->look.key == usual;
        tile->update();
    }
}

// Takes a picture from before, or has it drawn while the list is already open.
void TemplateList::draw(Tile *tile) {
    if (const auto picture = known().object(tile->id)) {
        tile->picture = *picture;
        return;
    }
    if (drawing.contains(tile->id))
        return;
    drawing.insert(tile->id);
    const auto size = pictureSize * devicePixelRatio();
    QtConcurrent::run(&pool, [kind = kind, look = tile->look, size] {
        try {
            return Templates::sample(kind, look, size);
        } catch (const QString &) { // an image is missing; choosing the template tells which
            return QImage();
        }
    }).then(this, [this, id = tile->id](const QImage &picture) {
        drawing.remove(id);
        if (picture.isNull())
            return;
        known().insert(id, new QImage(picture));
        for (auto other : tiles)
            if (other->id == id) {
                other->picture = picture;
                other->update();
            }
    });
}

void TemplateList::describe(const Tile *tile) {
    about->setText(tile && !tile->look.about.isEmpty()
                       ? tile->look.about
                       : say("右クリックすると、新しい楽譜で最初に使う既定のテンプレートにできます。",
                             "Right-click one to make it the default for new scores."));
}

// Moves to the nearest tile in the direction of an arrow key.
void TemplateList::step(const Tile *from, int key) {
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

void TemplateList::open(const QWidget *button) {
    const auto room = button->screen()->availableGeometry();
    about->setFixedHeight(2 * about->fontMetrics().lineSpacing() + 4);
    layout()->activate();
    const auto margins = layout()->contentsMargins();
    const int around = margins.top() + margins.bottom() + layout()->spacing() + about->height() + 2;
    const auto content = inside->sizeHint();
    resize(content.width() + margins.left() + margins.right() + 10,
           qMin(content.height() + around, qMin(960, room.height() - 40)));
    const auto below = button->mapToGlobal(QPoint(0, button->height() + 2));
    move(qBound(room.left(), below.x(), qMax(room.left(), room.right() - width())),
         qBound(room.top(), below.y(), qMax(room.top(), room.bottom() - height())));
    show();
    const auto now = std::ranges::find_if(tiles, &QAbstractButton::isChecked);
    if (now != tiles.end())
        (*now)->setFocus();
    else if (!tiles.isEmpty())
        tiles.first()->setFocus();
}
