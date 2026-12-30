#include "widgets.h"

QString timeText(int ms, bool precise) {
    const QChar zero('0');
    const auto text = QString("%1:%2").arg(ms / 60000, 2, 10, zero).arg(ms / 1000 % 60, 2, 10, zero);
    return precise ? text + QString(".%1").arg(ms % 1000, 3, 10, zero) : text;
}

QString describe(const Scene &scene) {
    const auto count =
        scene.count == 1 ? say("1段", "1 system") : say("%1段", "%1 systems").arg(scene.count);
    return scene.measure ? say("%1小節から、%2", "from bar %1, %2").arg(scene.measure).arg(count) : count;
}

QIcon lineIcon(const QString &name, const QColor &normal, const QColor &disabled) {
    // Drawn on a 24 x 24 grid. C is replaced by the colour.
    static const QHash<QString, QByteArray> shapes{
        {"play", "<path d='M8 5.2v13.6L19 12z' fill='C' stroke='C' stroke-width='1.6'/>"},
        {"pause", "<path d='M8.5 5.5v13M15.5 5.5v13' stroke='C' stroke-width='3.6'/>"},
        {"back", "<path d='M18 6v12l-8.5-6z' fill='C' stroke='C' stroke-width='1.6'/>"
                 "<path d='M6 6v12' stroke='C' stroke-width='2.2'/>"},
        {"next", "<path d='M6 6v12l8.5-6z' fill='C' stroke='C' stroke-width='1.6'/>"
                 "<path d='M18 6v12' stroke='C' stroke-width='2.2'/>"},
        {"minus", "<path d='M5.5 12h13' stroke='C' stroke-width='2.2'/>"},
        {"plus", "<path d='M5.5 12h13M12 5.5v13' stroke='C' stroke-width='2.2'/>"},
        {"undo", "<path d='M8.5 5 4 9.5 8.5 14M4.5 9.5H14a5 5 0 0 1 0 10H9' fill='none' stroke='C' "
                 "stroke-width='2'/>"},
        {"redo", "<path d='M15.5 5 20 9.5 15.5 14M19.5 9.5H10a5 5 0 0 0 0 10h5' fill='none' stroke='C' "
                 "stroke-width='2'/>"},
        {"sound", "<path d='M4 9.5v5h3.5L12 18.5v-13L7.5 9.5z' fill='C' stroke='C' stroke-width='1.4'/>"
                  "<path d='M15.5 9a4.5 4.5 0 0 1 0 6M18 6.5a8 8 0 0 1 0 11' fill='none' stroke='C' "
                  "stroke-width='1.8'/>"},
        {"muted", "<path d='M4 9.5v5h3.5L12 18.5v-13L7.5 9.5z' fill='C' stroke='C' stroke-width='1.4'/>"
                  "<path d='m16 9.5 5 5M21 9.5l-5 5' stroke='C' stroke-width='1.8'/>"},
        // A cut through a screen, two halves that meet, and a magic wand.
        {"split", "<path d='M12 4v16' stroke='C' stroke-width='2' stroke-dasharray='.1 3.9'/>"
                  "<path d='M8.5 12H3M5.8 8.8 2.6 12l3.2 3.2M15.5 12H21m-2.8-3.2 3.2 3.2-3.2 3.2' "
                  "fill='none' stroke='C' stroke-width='2'/>"},
        {"join", "<path d='M12 5v14' stroke='C' stroke-width='2'/>"
                 "<path d='M2.5 12H8M5.6 8.8 8.8 12l-3.2 3.2M21.5 12H16m2.4-3.2L15.2 12l3.2 3.2' "
                 "fill='none' stroke='C' stroke-width='2'/>"},
        {"auto", "<path d='m4 20 9.5-9.5' stroke='C' stroke-width='2.6'/>"
                 "<path d='M16.5 3.2l1.1 3.2 3.2 1.1-3.2 1.1-1.1 3.2-1.1-3.2-3.2-1.1 3.2-1.1z' "
                 "fill='C' stroke='C' stroke-width='.6'/>"
                 "<path d='M7 4v4M5 6h4M19 15v4M17 17h4' stroke='C' stroke-width='1.6'/>"},
        {"left", "<path d='M4 6h16M4 12h9M4 18h13' stroke='C' stroke-width='2.2'/>"},
        {"centre", "<path d='M4 6h16M7.5 12h9M5.5 18h13' stroke='C' stroke-width='2.2'/>"},
        {"right", "<path d='M4 6h16M11 12h9M7 18h13' stroke='C' stroke-width='2.2'/>"},
        {"guides", "<path d='M4 5h16v14H4z' fill='none' stroke='C' stroke-width='1.8'/>"
                   "<path d='M9.3 5v14M14.7 5v14M4 9.7h16M4 14.3h16' stroke='C' stroke-width='1.2' "
                   "stroke-dasharray='.1 2.4'/>"},
        {"fullscreen", "<path d='M4 9V4.5h5M15 4.5h5V9M20 15v4.5h-5M9 19.5H4V15' fill='none' stroke='C' "
                       "stroke-width='2'/>"},
        {"shrink", "<path d='M9 4.5V9H4M20 9h-5V4.5M15 19.5V15h5M4 15h5v4.5' fill='none' stroke='C' "
                   "stroke-width='2'/>"},
        {"close", "<path d='m7 7 10 10M17 7 7 17' stroke='C' stroke-width='2'/>"},
        // What can be exported
        {"video", "<path d='M3 6h18v12H3z' fill='none' stroke='C' stroke-width='1.8'/>"
                  "<path d='M10.4 9.6v4.8l4-2.4z' fill='C' stroke='C' stroke-width='1'/>"},
        {"upright", "<path d='M7 3h10v18H7z' fill='none' stroke='C' stroke-width='1.8'/>"
                    "<path d='M10.6 9.8v4.4l3.6-2.2z' fill='C' stroke='C' stroke-width='1'/>"},
        {"picture",
         "<path d='M3 6h18v12H3z' fill='none' stroke='C' stroke-width='1.8'/>"
         "<path d='m5 16 4.5-4.5 3 3 2.5-2.5 4 4' fill='none' stroke='C' stroke-width='1.6'/>"},
        {"text", "<path d='M4.5 6h15M4.5 10h15M4.5 14h15M4.5 18h8' stroke='C' stroke-width='1.8'/>"},
        // What can be done with templates
        {"more", "<path d='M5.5 12h.01M12 12h.01M18.5 12h.01' stroke='C' stroke-width='3.4'/>"},
        {"keep", "<path d='M6.5 4h11v16L12 15.8 6.5 20z' fill='none' stroke='C' stroke-width='1.8'/>"},
        {"send", "<path d='M12 15V4M8 7.6 12 3.6l4 4M5 13v7h14v-7' fill='none' stroke='C' "
                 "stroke-width='1.8'/>"},
        {"fetch", "<path d='M12 4v11M8 11.4l4 4 4-4M5 13v7h14v-7' fill='none' stroke='C' "
                  "stroke-width='1.8'/>"},
        {"bin", "<path d='M4.5 7h15M9.5 7V4.5h5V7M6.5 7l1 13h9l1-13M10.2 11v5M13.8 11v5' fill='none' "
                "stroke='C' stroke-width='1.7'/>"},
        {"reset", "<path d='M5 5v4.5h4.5M5.6 9.2A7.5 7.5 0 1 1 4.5 13' fill='none' stroke='C' "
                  "stroke-width='1.8'/>"},
        // The pages of the settings
        {"score", "<path d='M9 17V5.5l10-2V15' fill='none' stroke='C' stroke-width='1.8'/>"
                  "<path d='M9 9.3l10-2' stroke='C' stroke-width='1.8'/>"
                  "<ellipse cx='6.6' cy='17.4' rx='2.7' ry='2.1' fill='C' stroke='C' stroke-width='.8'/>"
                  "<ellipse cx='16.6' cy='15.4' rx='2.7' ry='2.1' fill='C' stroke='C' "
                  "stroke-width='.8'/>"},
        {"title", "<path d='M5 7.5V4.5h14v3M12 4.5V16M9.5 16h5' fill='none' stroke='C' "
                  "stroke-width='1.9'/>"
                  "<path d='M6 20h12' stroke='C' stroke-width='1.6'/>"},
        {"ending", "<path d='M3.5 5h17v14h-17z' fill='none' stroke='C' stroke-width='1.8'/>"
                   "<path d='M7 9h5M7 12h3' stroke='C' stroke-width='1.6'/>"
                   "<path d='M13 12.5h4.5v3.5H13z' fill='C' stroke='C' stroke-width='1'/>"},
        {"backdrop", "<path d='M3.5 5h17v14h-17z' fill='none' stroke='C' stroke-width='1.8'/>"
                     "<circle cx='8.6' cy='9.6' r='1.7' fill='C' stroke='C' stroke-width='.4'/>"
                     "<path d='m4 17.5 5-4.6 3.4 3 3-2.8 4.8 4.4' fill='none' stroke='C' "
                     "stroke-width='1.7'/>"},
        {"piano", "<path d='M3.5 5h17v14h-17z' fill='none' stroke='C' stroke-width='1.8'/>"
                  "<path d='M9.2 13.5V19M14.8 13.5V19' stroke='C' stroke-width='1.5'/>"
                  "<path d='M9.2 5.8v7M14.8 5.8v7' stroke='C' stroke-width='3.2' "
                  "stroke-linecap='butt'/>"},
        {"wipe", "<path d='M3.5 6h12v12h-12z' fill='C' stroke='C' stroke-width='1.6'/>"
                 "<path d='M15.5 6h5v12h-5' fill='none' stroke='C' stroke-width='1.8'/>"}};
    QIcon icon;
    for (auto mode : {QIcon::Normal, QIcon::Disabled}) {
        const auto color = (mode == QIcon::Normal ? normal : disabled).name().toLatin1();
        auto svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' stroke-linecap='round' "
                   "stroke-linejoin='round'>" +
                   shapes.value(name) + "</svg>";
        QSvgRenderer renderer(svg.replace("'C'", "'" + color + "'"));
        QPixmap pixmap(96, 96);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        icon.addPixmap(pixmap, mode);
    }
    return icon;
}

void setShape(QPushButton *button, const QString &shape) {
    const auto colors = QApplication::palette();
    button->setIcon(
        lineIcon(shape, colors.color(QPalette::WindowText), colors.color(QPalette::PlaceholderText)));
}

QPushButton *iconButton(const QString &shape, const QString &tip) {
    auto button = new QPushButton;
    button->setObjectName("icon");
    button->setAutoDefault(false);
    button->setIconSize(QSize(22, 22));
    button->setFixedSize(38, 38);
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    setShape(button, shape);
    return button;
}

// "*.png", "*.jpg", ...
static QStringList patterns(const QStringList &types) {
    QStringList result;
    for (const auto &type : types)
        result.append("*." + type);
    return result;
}

QString typeFilter(const QString &name, const QStringList &types) {
    return QString("%1 (%2)").arg(name, patterns(types).join(' '));
}

QString audioFilter() {
    return typeFilter(say("音声", "Audio"), audioTypes) +
           say(";;すべてのファイル (*)", ";;All files (*)");
}

QString imageFilter() { return typeFilter(say("画像", "Images"), imageTypes); }

namespace {
class UsualOffer : public QObject {
  public:
    UsualOffer(QWidget *widget, const Usual &u) : QObject(widget), usual(u) {
        widget->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        auto widget = static_cast<QWidget *>(object);
        if (event->type() == QEvent::ContextMenu) {
            offer(widget, static_cast<QContextMenuEvent *>(event)->globalPos());
            return true;
        }
        if (event->type() != QEvent::ToolTip || usual.quiet)
            return false;
        const auto value = usual.value();
        const auto line = value.isEmpty()
                              ? say("右クリックで初期値に戻せます。", "Right-click to use the default.")
                              : say("初期値は%1です。右クリックで戻せます。",
                                    "The default is %1. Right-click to use it.")
                                    .arg(value);
        auto tip = widget->toolTip();
        tip += (tip.isEmpty() ? "" : "\n") + line;
        if (usual.other && usual.other())
            tip += say("\nテンプレートの値にも戻せます。", "\nThe template's value is offered as well.");
        QToolTip::showText(static_cast<QHelpEvent *>(event)->globalPos(), tip, widget);
        return true;
    }

  private:
    void offer(QWidget *widget, QPoint place) {
        auto menu = new QMenu(widget);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        const auto value = usual.value();
        const auto words = usual.action.isEmpty() ? say("初期値に戻す", "Use default") : usual.action;
        auto back = menu->addAction(value.isEmpty() ? words : words + " (" + value + ")", this,
                                    [this] { usual.set(); });
        back->setEnabled(!usual.now());
        if (const auto other = usual.other ? usual.other() : std::nullopt)
            menu->addAction(other->words, this, other->set)->setEnabled(!other->now);
        auto input = qobject_cast<QLineEdit *>(widget);
        if (auto spin = qobject_cast<QAbstractSpinBox *>(widget))
            input = spin->findChild<QLineEdit *>();
        if (input) {
            menu->addSeparator();
            auto rest = input->createStandardContextMenu();
            connect(menu, &QObject::destroyed, rest, &QObject::deleteLater);
            // These would only be about the text and not about the settings.
            for (auto action : rest->actions())
                if (action->objectName() != "edit-undo" && action->objectName() != "edit-redo" &&
                    !(action->isSeparator() && menu->actions().last()->isSeparator()))
                    menu->addAction(action);
        }
        menu->popup(place);
    }
    Usual usual;
};
} // namespace

void offerUsual(QWidget *widget, const Usual &usual) { new UsualOffer(widget, usual); }

bool isHistoryKey(QEvent *event) {
    if (event->type() != QEvent::ShortcutOverride)
        return false;
    auto key = static_cast<QKeyEvent *>(event);
    return key->matches(QKeySequence::Undo) || key->matches(QKeySequence::Redo);
}

void setKey(QPushButton *button, QKeySequence::StandardKey key, QWidget *window) {
    auto shortcut = new QShortcut(key, window);
    QObject::connect(shortcut, &QShortcut::activated, button, &QPushButton::click);
}

// Qt's own default button changes with the focus, so another button would be
// filled as soon as it is pressed. The name stays with one button.
void setPrimary(QPushButton *button, const QString &name) {
    button->setObjectName(name);
    button->style()->polish(button); // a button of a message box already has its style
    button->setDefault(true);
}

QPushButton *addCancelAndSave(QDialog &dialog, QVBoxLayout *layout) {
    auto row = new QHBoxLayout;
    layout->addLayout(row);
    row->addStretch();
    auto cancel = new QPushButton(say("キャンセル", "Cancel")), ok = new QPushButton(say("保存", "Save"));
    cancel->setAutoDefault(false);
    setPrimary(ok);
    row->addWidget(cancel);
    row->addWidget(ok);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    return ok;
}

void showBox(QMessageBox &box, QPushButton *primary) {
    setPrimary(primary);
    box.setDefaultButton(primary);
    box.exec();
}

void showWarning(QWidget *parent, const QString &title, const QString &text) {
    QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::NoButton, parent);
    showBox(box, box.addButton("OK", QMessageBox::AcceptRole));
}

bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &yes) {
    QMessageBox box(QMessageBox::Question, title, question, QMessageBox::NoButton, parent);
    auto accept = box.addButton(yes, QMessageBox::AcceptRole);
    showBox(box, box.addButton(say("キャンセル", "Cancel"), QMessageBox::RejectRole));
    return box.clickedButton() == accept;
}

namespace {
// Text and an arrow that points down while the section is open.
class Heading : public QPushButton {
  public:
    Glide turned{this, Beat::usual, Pace::arrive, 1}; // 1 while it points down

  protected:
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text()) + 28, 30}; }
    void paintEvent(QPaintEvent *) override {
        QStylePainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto gold = palette().color(QPalette::Link);
        auto arrow = palette().color(QPalette::WindowText);
        arrow.setAlpha(underMouse() || hasFocus() ? 255 : 120);
        painter.setPen(QPen(arrow, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.save();
        painter.translate(6, height() / 2.);
        painter.rotate(90 * (turned - 1));
        painter.drawPolyline(QPolygonF({{-4, -2}, {0, 2}, {4, -2}}));
        painter.restore();
        painter.setPen(gold);
        painter.drawText(rect().adjusted(18, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, text());
        if (hasFocus()) {
            painter.setPen(QPen(palette().color(QPalette::WindowText), 1));
            painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 5, 5);
        }
    }
};
} // namespace

QFormLayout *newForm() {
    auto form = new QFormLayout;
    form->setVerticalSpacing(8);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return form;
}

Section::Section(const QString &title, const QString &key) : form(newForm()), heading(new Heading) {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addWidget(heading);
    layout->addWidget(body);
    auto inside = new QVBoxLayout(body->inside);
    inside->setContentsMargins(0, 2, 0, 8);
    inside->setSpacing(8);
    inside->addLayout(form);
    heading->setObjectName("section");
    heading->setAutoDefault(false);
    heading->setCheckable(true);
    heading->setFocusPolicy(Qt::TabFocus);
    heading->setCursor(Qt::PointingHandCursor);
    heading->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setTitle(title);
    const bool open = !QSettings().value("folded/" + key).toBool();
    heading->setChecked(open);
    show(open);
    connect(heading, &QPushButton::toggled, this, [this, key](bool on) {
        if (on) // only what differs from the first state is stored
            QSettings().remove("folded/" + key);
        else
            QSettings().setValue("folded/" + key, true);
        show(on);
    });
}

void Section::setTitle(const QString &title) {
    if (heading->text() == title)
        return;
    heading->setText(title);
    heading->setAccessibleName(title);
}

void Section::show(bool open) {
    body->setOpen(open);
    static_cast<Heading *>(heading)->turned.to(open);
    heading->setToolTip(open ? say("クリックでこの欄をたたみます。", "Click to fold this section.")
                             : say("クリックでこの欄を開きます。", "Click to open this section."));
}

FieldLabel::FieldLabel(const QString &text, std::function<bool()> u) : QLabel(text), usual(std::move(u)) {
    setObjectName("field");
    setMinimumHeight(33); // in the middle of the line, beside the input
    check();
}

void FieldLabel::check() {
    const bool now = usual && !usual();
    if (now == changed)
        return;
    changed = now;
    setAccessibleDescription(now ? say("初期値から変更しています", "Differs from the default")
                                 : QString());
    if (now)
        dot.to(1);
    else
        dot.set(0);
}

QSize FieldLabel::sizeHint() const { return QLabel::sizeHint() + QSize(11, 0); }

void FieldLabel::align(QWidget *panel) {
    int widest = 0;
    QList<FieldLabel *> labels;
    for (auto label : panel->findChildren<QLabel *>("field"))
        if (auto field = dynamic_cast<FieldLabel *>(label)) {
            field->ensurePolished();
            widest = qMax(widest, field->sizeHint().width());
            labels.append(field);
        }
    for (auto label : labels)
        label->setMinimumWidth(widest);
}

void FieldLabel::paintEvent(QPaintEvent *e) {
    QLabel::paintEvent(e);
    if (!changed)
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(palette().color(QPalette::Link));
    painter.drawEllipse(QPointF(fontMetrics().horizontalAdvance(text()) + 6.5, height() / 2. - 4),
                        2.6 * dot, 2.6 * dot);
}

Tab::Tab(const QString &s, const QString &text) : shape(s) {
    setText(text);
    setAccessibleName(text);
    setCheckable(true);
    setAttribute(Qt::WA_Hover);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
}

QFont Tab::letters(bool bold) const {
    auto result = font();
    result.setPixelSize(12);
    result.setBold(bold);
    return result;
}

QSize Tab::sizeHint() const { return {QFontMetrics(letters(true)).horizontalAdvance(text()) + 10, 54}; }

void Tab::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto colours = palette();
    const auto group = isEnabled() ? QPalette::Normal : QPalette::Disabled;
    const auto ink = colours.color(group, QPalette::WindowText),
               muted = colours.color(QPalette::PlaceholderText);
    const QRectF whole = QRectF(rect()).adjusted(1, 1, -1, -1);
    if (lit > 0 && isEnabled() && !isChecked()) {
        auto fill = ink;
        fill.setAlphaF(float(.09 * lit));
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawRoundedRect(whole, 7, 7);
    }
    const auto shade = isEnabled() ? ink : muted;
    lineIcon(shape, shade, muted)
        .paint(&painter, QRect(width() / 2 - 11, height() / 2 - 20, 22, 22), Qt::AlignCenter,
               isEnabled() ? QIcon::Normal : QIcon::Disabled);
    painter.setFont(letters(isChecked()));
    painter.setPen(shade);
    painter.drawText(QRect(0, height() / 2 + 3, width(), 17), Qt::AlignCenter, text());
    if (hasFocus()) {
        painter.setPen(QPen(ink, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(whole.adjusted(.5, .5, -.5, -.5), 7, 7);
    }
}

QRectF Rail::mark() const {
    QRectF place = tab->geometry();
    if (top.runs() || bottom.runs()) {
        place.setTop(top);
        place.setBottom(bottom);
    }
    return place;
}

void Rail::open(Tab *next) {
    if (tab && tab != next && isVisible()) {
        const auto from = mark(), to = QRectF(next->geometry());
        const bool down = to.top() > from.top();
        top.set(from.top());
        bottom.set(from.bottom());
        top.to(to.top(), down ? 340 : Beat::usual);
        bottom.to(to.bottom(), down ? Beat::usual : 340);
    }
    tab = next;
    update();
}

void Rail::paintEvent(QPaintEvent *) {
    if (!tab)
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    const auto place = mark();
    painter.setBrush(palette().color(QPalette::Highlight));
    painter.drawRoundedRect(place.adjusted(1, 1, -1, -1), 7, 7);
    const double tall = qMax(22., place.height() - 32);
    painter.setBrush(palette().color(tab->isEnabled() ? QPalette::Accent : QPalette::PlaceholderText));
    painter.drawRoundedRect(QRectF(place.right() - 5.5, place.center().y() - tall / 2, 3, tall), 1.5,
                            1.5);
}

Timeline::Timeline(QWidget *parent) : QWidget(parent) {
    growth.step = [this] {
        scale = std::exp(double(growth));
        updateBar();
        bar->setValue(qRound(pixels(fixed)) - (still - left));
    };
    setMouseTracking(true);
    setFixedHeight(86);
    setCursor(Qt::PointingHandCursor);
    bar->setCursor(Qt::ArrowCursor);
    bar->setFocusPolicy(Qt::NoFocus);
    bar->hide();
    connect(bar, &QScrollBar::valueChanged, this, [this] { update(); });
}

int Timeline::timeAt(double at) const {
    return qBound(0, qRound((at - left + bar->value()) * plan->duration / (scale * span())),
                  plan->duration - 1);
}

void Timeline::updateBar() {
    if (!plan || plan->duration <= 0)
        return;
    scale = qBound(1., scale, maxScale());
    goal = qBound(1., goal, maxScale());
    bar->setGeometry(left, height() - 13, span(), 11);
    bar->setRange(0, qRound(scale * span()) - span());
    bar->setPageStep(span());
    bar->setSingleStep(qMax(1, span() / 12));
    bar->setVisible(scale > 1);
    update();
}

void Timeline::fit() {
    growth.stop();
    scale = goal = 1;
    updateBar();
    if (zoomed)
        zoomed();
}

void Timeline::zoom(double factor, int at) {
    if (!plan)
        return;
    if (at < 0) // the position if it can be seen, otherwise the middle
        at = x(pos) >= left && x(pos) <= left + span() ? x(pos) : left + span() / 2;
    fixed = (at - left + bar->value()) * plan->duration / (scale * span());
    still = at;
    goal = qBound(1., (growth.runs() ? goal : scale) * factor, maxScale());
    const double end = std::log(goal);
    growth.set(std::log(scale));
    growth.to(end);
    if (zoomed)
        zoomed();
}

void Timeline::setPos(int ms) {
    auto seen = [&](int at) { return at >= left && at <= left + span(); };
    const bool before = plan && seen(x(pos)), jump = qAbs(ms - pos) > 500;
    pos = ms;
    updateBar();
    if (!plan || scale <= 1 || grabbed != Handle::None || seen(x(pos)))
        return;
    if (scrubbing) // only as far as the pointer went beyond the edge
        bar->setValue(bar->value() + x(pos) - (x(pos) < left ? left : left + span()));
    else if (before || jump) // stays put when another part is being looked at
        bar->setValue(bar->value() + x(pos) - left - span() / 10);
}

Timeline::Handle Timeline::handleAt(QPoint point, int &scene) const {
    if (!plan || !inRow(point.y()))
        return Handle::None;
    // Leave the middle of narrow blocks free for selecting them.
    auto near = [&](int from, int at, int to) {
        const int narrow = qMin(x(at) - x(from), x(to) - x(at));
        return qAbs(x(at) - point.x()) <= qBound(1, narrow / 4, 6);
    };
    if (plan->scenes.empty())
        return Handle::None;
    if (plan->intro && near(0, plan->intro, plan->sceneEnd(0)))
        return Handle::Intro;
    for (int i = 1; i < plan->scenes.size() && !plan->edit.flow.on; ++i)
        if (near(plan->sceneStart(i - 1), plan->sceneStart(i), plan->sceneEnd(i))) {
            scene = i;
            return Handle::Scene;
        }
    return Handle::None;
}

void Timeline::pick(QPointF point) {
    int ms = timeAt(point.x());
    if (point.y() >= row + rowHeight)
        for (auto it = plan->edit.keys.begin(); it != plan->edit.keys.end(); ++it)
            if (qAbs(x(it.key() + plan->intro) - point.x()) < 7)
                ms = it.key() + plan->intro;
    seek(ms);
}

// Moving a boundary by accident is easy and hard to notice, so it needs a key.
void Timeline::setMovable(bool on) {
    if (on == movable || grabbed != Handle::None || scrubbing)
        return;
    movable = on;
    point();
}

void Timeline::letGo() {
    grabbed = pointed = Handle::None;
    ghost = item = -1;
    update();
}

// Shows what a press at the place of the pointer would do.
void Timeline::point() {
    pointed = plan && underMouse() ? handleAt(pointer, item) : Handle::None;
    setCursor(movable && pointed != Handle::None ? Qt::SizeHorCursor : Qt::PointingHandCursor);
    QString tip;
    if (pointed != Handle::None) {
        tip =
            say("境界は、Ctrlを押しながらドラッグすると動かせます。\nAltも押すと、小節の始まりに吸着しま"
                "せん。",
                "Hold Ctrl and drag to move this boundary.\nWith Alt as well, it does not stick to the "
                "measures.");
    } else if (plan && inRow(pointer.y())) {
        const int i = plan->index(timeAt(pointer.x()));
        tip = i == Change::Title     ? say("タイトル", "Title")
              : i == Change::Closing ? say("エンドカード", "End card")
                                     : describe(plan->scenes[i]);
        if (i >= 0 && edited(i))
            tip += say("\n分け方、時刻、大きさのどれかを手で変えています。",
                       "\nIts division, time or size was changed by hand.");
    }
    setToolTip(tip);
    update();
}

bool Timeline::edited(int scene) const {
    const auto &e = plan->edit;
    const int first = plan->scenes[scene].first;
    return !e.flow.on &&
           (e.groups.contains(first) || e.offsets.contains(first) || e.poses.contains(first));
}

void Timeline::mousePressEvent(QMouseEvent *e) {
    if (!plan || e->button() != Qt::LeftButton)
        return;
    pointer = e->pos();
    setMovable(e->modifiers().testFlag(Qt::ControlModifier));
    if (movable)
        grabbed = handleAt(e->pos(), item);
    anchor = e->pos().x();
    if (grabbed != Handle::None)
        return;
    scrubbing = true;
    scrub(true);
    pick(e->position());
}

void Timeline::mouseMoveEvent(QMouseEvent *e) {
    pointer = e->pos();
    if (scrubbing) {
        pick(e->position());
    } else if (grabbed != Handle::None) {
        ghost = qBound(left, e->pos().x(), width() - right);
        update();
    } else if (!e->buttons()) {
        movable = e->modifiers().testFlag(Qt::ControlModifier);
        point();
    }
}

void Timeline::leaveEvent(QEvent *) {
    pointed = Handle::None;
    update();
}

void Timeline::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const auto kind = std::exchange(grabbed, Handle::None);
    ghost = -1;
    if (std::exchange(scrubbing, false)) {
        scrub(false);
    } else if (kind != Handle::None && plan) {
        const int moved = e->pos().x() - anchor;
        if (qAbs(moved) < 3)
            pick(e->position());
        else
            commit(kind, item, qRound(moved / pixels(1)), e->modifiers().testFlag(Qt::AltModifier));
    }
    pointer = e->pos();
    movable = e->modifiers().testFlag(Qt::ControlModifier);
    point();
}

// The wheel moves along the piece. With Ctrl it zooms at the pointer.
void Timeline::wheelEvent(QWheelEvent *e) {
    const auto delta = e->angleDelta();
    const int turn = delta.y() ? delta.y() : delta.x();
    if (e->modifiers().testFlag(Qt::ControlModifier))
        zoom(std::pow(1.5, turn / 120.), qBound(left, int(e->position().x()), left + span()));
    else
        bar->setValue(bar->value() - turn * span() / 1200);
    e->accept();
}

void Timeline::resizeEvent(QResizeEvent *) {
    updateBar();
    if (zoomed)
        zoomed();
}

void Timeline::paintTimes(QPainter &p) const {
    int step = 3600;
    for (int seconds : {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800})
        if (pixels(seconds * 1000) >= 70) {
            step = seconds;
            break;
        }
    p.setPen(palette().color(QPalette::WindowText));
    for (int ms = timeAt(left) / (step * 1000) * step * 1000;
         ms < plan->duration && x(ms) + 40 <= width(); ms += step * 1000)
        if (x(ms) >= left)
            p.drawText(x(ms), 16, timeText(ms, false));
}

// The label is written smaller in a narrow block and left out if it still does
// not fit. The tooltip tells it anyway.
void Timeline::paintBlock(QPainter &p, int from, int to, const QColor &fill, const QColor &ink,
                          const QString &label) const {
    const QRect box(from, row, qMax(1, to - from - 1), rowHeight);
    if (box.right() < left || box.left() > left + span())
        return;
    p.fillRect(box, fill);
    auto font = p.font();
    const auto normal = font;
    for (int size = 14; size > 8; --size) {
        font.setPixelSize(size);
        if (QFontMetrics(font).horizontalAdvance(label) > box.width() - 1)
            continue;
        p.setFont(font);
        p.setPen(ink);
        p.drawText(box, Qt::AlignCenter, label);
        p.setFont(normal);
        return;
    }
}

// What can be dragged, and where it would go.
void Timeline::paintHandles(QPainter &p) const {
    const auto ink = palette().color(QPalette::WindowText);
    if (movable && ghost < 0) {
        auto faint = ink;
        faint.setAlpha(120);
        const auto handle = [&](int ms, bool strong) {
            p.fillRect(x(ms) - (strong ? 2 : 1), row - (strong ? 4 : 0), strong ? 3 : 1,
                       rowHeight + (strong ? 8 : 0), strong ? ink : faint);
        };
        if (plan->intro && !plan->scenes.empty())
            handle(plan->intro, pointed == Handle::Intro);
        for (int i = 1; i < plan->scenes.size() && !plan->edit.flow.on; ++i)
            handle(plan->sceneStart(i), pointed == Handle::Scene && item == i);
    }
    if (ghost < 0)
        return;
    p.fillRect(ghost - 1, row - 4, 3, rowHeight + 8, ink);
    const auto text = timeText(qMax(0, boundary(grabbed, item) + qRound((ghost - anchor) / pixels(1))));
    const int width = p.fontMetrics().horizontalAdvance(text) + 14;
    const QRect box(qBound(left, ghost - width / 2, left + span() - width), 0, width, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    p.setRenderHint(QPainter::Antialiasing);
    p.drawRoundedRect(box, 4, 4);
    p.setPen(palette().color(QPalette::Window));
    p.drawText(box, Qt::AlignCenter, text);
}

void Timeline::paintEvent(QPaintEvent *) {
    if (!plan)
        return;
    QPainter p(this);
    // On the timeline a gold block tells where the music is now.
    const auto text = palette().color(QPalette::WindowText), gold = palette().color(QPalette::Accent);
    paintTimes(p);
    p.setClipRect(left - 5, 0, span() + 10, height());
    const int current = plan->index(pos);
    auto block = [&](int i, int from, int to, const QColor &fill, const QString &label) {
        paintBlock(p, x(from), x(to), i == current ? gold : fill, i == current ? QColor("#19140e") : text,
                   label);
    };
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    const QColor silent(dark ? "#3b4470" : "#c5cfee"); // where there is no music
    if (plan->intro)
        block(Change::Title, 0, plan->intro, silent, say("タイトル", "Title"));
    if (plan->outro)
        block(Change::Closing, plan->musicEnd(), plan->duration, silent, say("エンドカード", "End card"));
    // Every screen shows the number of its first measure.
    for (int i = 0; i < plan->scenes.size(); ++i) {
        const int measure = plan->scenes[i].measure;
        block(i, plan->sceneStart(i), plan->sceneEnd(i), QColor(150, 150, 160, 65),
              measure ? QString::number(measure) : QString());
    }
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < plan->scenes.size(); ++i) // the same dot as beside a setting
        if (const int from = x(plan->sceneStart(i)), to = x(plan->sceneEnd(i));
            edited(i) && to - from > 9) {
            p.setBrush(i == current ? QColor("#19140e") : palette().color(QPalette::Link));
            p.drawEllipse(QPointF(from + 5, row + 5), 2.3, 2.3);
        }
    for (auto it = plan->edit.keys.begin(); it != plan->edit.keys.end(); ++it) {
        const int at = x(it.key() + plan->intro), top = row + rowHeight + 3;
        const bool here = it.key() + plan->intro == pos;
        p.setPen(here ? QPen(text, 1) : QPen(Qt::NoPen));
        p.setBrush(here ? gold : palette().color(QPalette::PlaceholderText));
        p.drawPolygon(QPolygon({{at, top}, {at + 5, top + 8}, {at - 5, top + 8}}));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    auto veil = palette().color(QPalette::Window);
    veil.setAlpha(190);
    for (const auto &[from, to] : {std::pair{0, part.low}, {part.high, plan->duration}})
        if (from < to) { // is not exported
            p.fillRect(QRect(QPoint(x(from), row - 1), QPoint(x(to), row + rowHeight)), veil);
            p.fillRect(x(from ? from : to) - 1, row - 1, 2, rowHeight + 2, gold);
        }
    p.fillRect(x(pos), row - 4, 2, rowHeight + 8, text);
    paintHandles(p);
}

void Canvas::show(const QImage &image) {
    if (frame.isNull())
        unsetCursor();
    if (const auto change = std::exchange(next, Change::None); change != Change::None && animated()) {
        now = change;
        before = frame;
        passed.set(0);
        passed.to(1, change == Change::Blend ? 320 : Beat::grand);
    } else if (!passed.runs()) {
        before = {};
    }
    frame = image;
    update();
}

void Canvas::blend() {
    if (!frame.isNull())
        next = Change::Blend;
}

void Canvas::present() { next = Change::Present; }

int Canvas::pixelWidth() const { return qBound(640, qRound(area().width() * devicePixelRatioF()), 1920); }

QRect Canvas::target() const {
    const auto s = area();
    return {QPoint((width() - s.width()) / 2, (height() - s.height()) / 2), s};
}

// Tells what to do here. When the program starts, a staff is drawn and a note lands on it.
void Canvas::paintEmpty(QPainter &painter) const {
    const auto between = [this](double from, double to) {
        return qBound(0., (opening - from) / (to - from), 1.);
    };
    const QPointF middle = QRectF(target()).center() - QPointF(0, 48);
    constexpr double wide = 300, space = 11;
    auto line = palette().color(QPalette::PlaceholderText);
    line.setAlpha(150);
    painter.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < 5; ++i) {
        const double end = Pace::rush(between(.06 * i, .5 + .06 * i));
        const auto from = middle + QPointF(-wide / 2, (i - 2) * space);
        painter.setPen(QPen(line, 1.2));
        if (end > 0)
            painter.drawLine(from, from + QPointF(wide * end, 0));
    }
    const double fall = between(.55, .95);
    if (fall > 0) {
        const auto ink = palette().color(QPalette::Accent);
        painter.save();
        painter.setOpacity(qMin(1., fall * 3));
        painter.translate(middle + QPointF(0, space / 2 - 46 * (1 - Pace::spring(fall))));
        painter.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::FlatCap));
        painter.drawLine(QPointF(6.2, -1.5), QPointF(6.2, -36));
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.rotate(-20);
        painter.drawEllipse(QPointF(), 7, 5);
        painter.restore();
    }
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(target().adjusted(0, 44, 0, 44), Qt::AlignCenter,
                     say("楽譜をここにドロップするか、クリックして選ぶ\n\n.msczchan     .mscz     "
                         ".mscx     .svchan",
                         "Drop a score here or click to choose one\n\n.msczchan     .mscz     .mscx  "
                         "   .svchan"));
}

// The surfaces lean a little. Behind the second one the new picture appears, and it moves
// more slowly than they do.
void Canvas::paintCrossing(QPainter &painter) const {
    const QRectF place = target();
    const double lean = place.height() * .12, way = place.width() + lean;
    const auto behind = [&](double late) { // what is on the left of an edge
        const double at = place.left() + way * Pace::rush(qBound(0., (passed - late) / .75, 1.));
        QPainterPath path;
        path.addPolygon(QPolygonF(
            {place.topLeft(), {at, place.top()}, {at - lean, place.bottom()}, place.bottomLeft()}));
        return path;
    };
    painter.setClipRect(place);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(behind(0), palette().color(QPalette::Highlight));
    painter.fillPath(behind(.18), palette().color(QPalette::Accent));
    const double late = 1 - Pace::arrive(qBound(0., (passed - .25) / .75, 1.));
    painter.setClipPath(behind(.25), Qt::IntersectClip);
    painter.drawImage(place.translated(-place.width() * .05 * late, 0), frame);
}

void Canvas::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (frame.isNull()) {
        if (clicked)
            paintEmpty(painter);
        return;
    }
    if (!passed.runs()) {
        painter.drawImage(target(), frame);
        return;
    }
    if (!before.isNull())
        painter.drawImage(target(), before);
    if (now == Change::Present)
        return paintCrossing(painter);
    painter.setOpacity(Pace::calm(passed));
    painter.drawImage(target(), frame);
}

void Canvas::resizeEvent(QResizeEvent *) { resized(); }

void Canvas::mousePressEvent(QMouseEvent *e) {
    pressed = e->button() == Qt::LeftButton;
    moving = false;
    origin = e->pos();
}

void Canvas::mouseMoveEvent(QMouseEvent *e) {
    const auto delta = e->pos() - origin;
    if (!pressed || frame.isNull() ||
        (!moving && delta.manhattanLength() < QApplication::startDragDistance()))
        return;
    if (!std::exchange(moving, true))
        moveBegin();
    move(delta.x() * 100 / area().width(), delta.y() * 100 / area().height());
}

void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    if (std::exchange(pressed, false) && frame.isNull() && clicked && rect().contains(e->pos()))
        clicked();
}

PartCanvas::PartCanvas() { setMouseTracking(true); }

QString PartCanvas::tip(const QString &third) {
    return say("文字と%1はドラッグで動かせます。選んでから角をドラッグすると大きさが、矢印キーで位置が"
               "少しずつ変わります。\nドラッグ中にAltを押すと、ガイドに吸着しません。",
               "Drag the texts and the %1 to move them. Click one, then drag its corners to change "
               "the size or press the arrow keys to move it a little.\nHold Alt while dragging to pass "
               "the guides.")
        .arg(third);
}

void PartCanvas::show(const QImage &image, const Thumbnail::Spots &found) {
    spots = found;
    Canvas::show(image);
}

QRectF PartCanvas::frame(Part part) const {
    if (part == Part::Parts || empty())
        return {};
    const auto seen = spots[part].area & QRectF({0, 0}, QSizeF(shape));
    if (seen.isEmpty())
        return {};
    const auto place = target();
    const double scale = double(place.width()) / shape.width();
    return QRectF(place.topLeft() + seen.topLeft() * scale, seen.size() * scale);
}

// On the side that moves when the size changes.
std::array<QPointF, 2> PartCanvas::corners(Part part) const {
    const auto box = frame(part);
    if (spots[part].align == Cover::Right)
        return {box.topLeft(), box.bottomLeft()};
    return {box.topRight(), box.bottomRight()};
}

int PartCanvas::cornerAt(QPointF at) const {
    constexpr double reach = 10;
    if (!frame(chosen).isNull())
        for (int i = 0; const auto &corner : corners(chosen)) {
            if (QLineF(corner, at).length() < reach)
                return i;
            ++i;
        }
    return -1;
}

PartCanvas::Part PartCanvas::partAt(QPointF at) const {
    for (auto part : {Part::Title, Part::Subtitle, Part::Figure})
        if (frame(part).contains(at))
            return part;
    return Part::Parts;
}

// Shows what a click at this place would take.
void PartCanvas::point(QPointF at) {
    const int corner = cornerAt(at);
    hovered = corner < 0 ? partAt(at) : chosen;
    if (corner >= 0)
        setCursor((corner == 1) != (spots[chosen].align == Cover::Right) ? Qt::SizeFDiagCursor
                                                                         : Qt::SizeBDiagCursor);
    else if (hovered != Part::Parts)
        setCursor(Qt::SizeAllCursor);
    else
        unsetCursor();
    update();
}

void PartCanvas::setLines(int x, int y) {
    lines = {x, y};
    update();
}

// Quarters of the picture, and the guides that hold the part right now.
void PartCanvas::paintGuides(QPainter &painter) const {
    const auto place = QRectF(target());
    const auto line = [&](bool upright, int at, bool strong) {
        const auto from = upright ? QPointF(place.left() + place.width() * at / 1000, place.top())
                                  : QPointF(place.left(), place.top() + place.height() * at / 1000);
        const auto to = from + (upright ? QPointF(0, place.height()) : QPointF(place.width(), 0));
        painter.setPen(QPen(QColor(0, 0, 0, strong ? 130 : 45), strong ? 4 : 2.4));
        painter.drawLine(from, to);
        painter.setPen(QPen(QColor(255, 255, 255, strong ? 255 : 120), strong ? 2 : 1));
        painter.drawLine(from, to);
    };
    for (int at : {250, 500, 750}) {
        line(true, at, false);
        line(false, at, false);
    }
    if (lines.x() >= 0)
        line(true, lines.x(), true);
    if (lines.y() >= 0)
        line(false, lines.y(), true);
}

void PartCanvas::paintEvent(QPaintEvent *e) {
    Canvas::paintEvent(e);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if (action == Moving && guides)
        paintGuides(painter);
    // A dark line below the bright one, to be seen on every background.
    const auto outline = [&](const QRectF &box, double width) {
        painter.setPen(QPen(QColor(0, 0, 0, 120), width + 2));
        painter.drawRect(box);
        painter.setPen(QPen(Qt::white, width));
        painter.drawRect(box);
    };
    painter.setBrush(Qt::NoBrush);
    if (hovered != chosen && !frame(hovered).isNull())
        outline(frame(hovered), 1);
    if (frame(chosen).isNull())
        return;
    outline(frame(chosen), 1.5);
    painter.setBrush(Qt::white);
    for (const auto &corner : corners(chosen))
        outline(QRectF(corner - QPointF(4.5, 4.5), QSizeF(9, 9)), 1.5);
}

void PartCanvas::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const bool corner = cornerAt(e->position()) >= 0;
    if (!corner)
        chosen = partAt(e->position());
    update();
    if (chosen == Part::Parts)
        return;
    action = corner ? Sizing : Pressed;
    origin = e->position();
    grabbed(chosen);
}

void PartCanvas::mouseMoveEvent(QMouseEvent *e) {
    const auto way = e->position() - origin;
    if (action == Pressed && way.manhattanLength() >= QApplication::startDragDistance())
        action = Moving;
    if (action == Moving) {
        const double scale = double(shape.width()) / target().width();
        const bool hold = guides && !e->modifiers().testFlag(Qt::AltModifier);
        moved(chosen, way * scale, hold ? 8 * scale : -1);
    } else if (action == Sizing) {
        sized(chosen, way.x() * shape.width() / target().width());
    } else if (action == Idle) {
        point(e->position());
    }
}

void PartCanvas::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    lines = {-1, -1};
    if (std::exchange(action, Idle) != Idle)
        released();
    point(e->position());
}

void PartCanvas::keyPressEvent(QKeyEvent *e) {
    static const QHash<int, QPoint> ways{
        {Qt::Key_Left, {-1, 0}}, {Qt::Key_Right, {1, 0}}, {Qt::Key_Up, {0, -1}}, {Qt::Key_Down, {0, 1}}};
    const auto way = ways.value(e->key());
    if (way.isNull() || !holds() || action != Idle) {
        Canvas::keyPressEvent(e);
        return;
    }
    nudged(chosen, way * (e->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1));
}

void PartCanvas::contextMenuEvent(QContextMenuEvent *e) {
    const auto part = partAt(e->pos());
    if (part == Part::Parts || action != Idle) // the menu would swallow the end of a drag
        return;
    chosen = part;
    update();
    menu(part, e->globalPos());
}

void PartCanvas::leaveEvent(QEvent *) {
    hovered = Part::Parts;
    update();
}

Slider::Slider() : QSlider(Qt::Horizontal) {
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
}

void Slider::mousePressEvent(QMouseEvent *e) {
    constexpr int handle = 12; // as in the style sheet
    if (e->button() == Qt::LeftButton)
        setValue(QStyle::sliderValueFromPosition(
            minimum(), maximum(), qRound(e->position().x()) - handle / 2, width() - handle));
    QSlider::mousePressEvent(e); // the handle is below the pointer now and can be dragged
}

// Draws a number box with arrows that have the colour of the text. An arrow is
// pale at the end of the range and stronger below the pointer.
static void paintSteps(QAbstractSpinBox *box, const QStyleOptionSpinBox &option) {
    QStylePainter painter(box);
    painter.drawComplexControl(QStyle::CC_SpinBox, option);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto pointer = box->mapFromGlobal(QCursor::pos());
    for (bool up : {true, false}) {
        const auto area = box->style()->subControlRect(
            QStyle::CC_SpinBox, &option, up ? QStyle::SC_SpinBoxUp : QStyle::SC_SpinBoxDown, box);
        const bool usable =
            box->isEnabled() && option.stepEnabled.testFlag(up ? QAbstractSpinBox::StepUpEnabled
                                                               : QAbstractSpinBox::StepDownEnabled);
        auto ink = box->palette().color(usable ? QPalette::WindowText : QPalette::PlaceholderText);
        ink.setAlpha(!usable ? 110 : box->underMouse() && area.contains(pointer) ? 255 : 170);
        painter.setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF middle = QRectF(area).center() + QPointF(0, up ? 1.5 : -1.5);
        const double rise = up ? -1.75 : 1.75;
        painter.drawPolyline(QPolygonF(
            {middle + QPointF(-3.5, -rise), middle + QPointF(0, rise), middle + QPointF(3.5, -rise)}));
    }
}

SpinBox::SpinBox(Range range, int step, const QString &unit) {
    setRange(range.low, range.high);
    setSingleStep(step);
    setSuffix(unit);
    connect(this, &QSpinBox::editingFinished, this, [this] { lineEdit()->setModified(false); });
}

void SpinBox::setTenths() { tenths = true; }

void SpinBox::stepBy(int steps) {
    if (value() == minimum() && !specialValueText().isEmpty() && origin && steps)
        setValue(qBound(minimum() + 1, origin() + steps * singleStep(), maximum()));
    else
        QSpinBox::stepBy(steps);
}

QString SpinBox::textFromValue(int value) const {
    if (!tenths)
        return QSpinBox::textFromValue(value);
    const auto text = QString::number(value / 10., 'f', 1);
    return text.endsWith(".0") ? text.chopped(2) : text;
}

QString SpinBox::number(QString text) const {
    if (!prefix().isEmpty() && text.startsWith(prefix()))
        text.remove(0, prefix().size());
    if (!suffix().isEmpty() && text.endsWith(suffix()))
        text.chop(suffix().size());
    return text.trimmed();
}

int SpinBox::valueFromText(const QString &text) const {
    if (!tenths)
        return QSpinBox::valueFromText(text);
    return text == specialValueText() ? minimum() : qRound(number(text).toDouble() * 10);
}

QValidator::State SpinBox::validate(QString &text, int &at) const {
    if (!tenths)
        return QSpinBox::validate(text, at);
    if (!specialValueText().isEmpty() && text == specialValueText())
        return QValidator::Acceptable;
    static const QRegularExpression form("^\\d{0,3}(\\.\\d?)?$");
    const auto typed = number(text);
    if (!form.match(typed).hasMatch())
        return QValidator::Invalid;
    const int value = qRound(typed.toDouble() * 10);
    return typed.isEmpty() || typed == "." || value > maximum() ? QValidator::Intermediate
                                                                : QValidator::Acceptable;
}

QString SpinBox::words(int value) const {
    return value == minimum() && !specialValueText().isEmpty()
               ? specialValueText()
               : prefix() + textFromValue(value) + suffix();
}

void SpinBox::setUsual(int value, const QString &word) {
    first = value;
    if (!hint) {
        hint = new QLabel(lineEdit());
        hint->setObjectName("hint");
        hint->setAttribute(Qt::WA_TransparentForMouseEvents);
        connect(lineEdit(), &QLineEdit::textChanged, this, [this] { place(); });
        connect(this, &QSpinBox::valueChanged, this, [this] { place(); }); // the text tells nothing then
    }
    hint->setText("(" + word + ")");
    place();
}

// Right behind the number. A special text says enough by itself.
void SpinBox::place() {
    if (!hint)
        return;
    const auto text = lineEdit()->text();
    const int left = lineEdit()->fontMetrics().horizontalAdvance(text) + 7;
    const auto size = hint->sizeHint();
    hint->setGeometry(left, 0, size.width(), lineEdit()->height());
    hint->setVisible(value() == first && text == words(first) && text != specialValueText() &&
                     left + size.width() <= lineEdit()->width());
}

void SpinBox::paintEvent(QPaintEvent *) {
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    paintSteps(this, option);
}

void SecondsBox::paintEvent(QPaintEvent *) {
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    paintSteps(this, option);
}

void SpinBox::resizeEvent(QResizeEvent *e) {
    QSpinBox::resizeEvent(e);
    place();
}

void SpinBox::showEvent(QShowEvent *e) {
    QSpinBox::showEvent(e);
    place(); // the style sheet may have changed the font
}

// Both ways to a new state: from the program, which may block the signals, and by a click.
void CheckBox::checkStateSet() {
    QCheckBox::checkStateSet();
    drawn.to(isChecked());
}

void CheckBox::nextCheckState() {
    QCheckBox::nextCheckState();
    drawn.to(isChecked());
}

void CheckBox::paintEvent(QPaintEvent *) {
    QStylePainter painter(this);
    QStyleOptionButton option;
    initStyleOption(&option);
    const auto ink = palette().color(isEnabled() ? QPalette::WindowText : QPalette::PlaceholderText);
    auto line = ink;
    if (!isChecked() && !hasFocus())
        line.setAlpha(underMouse() ? 200 : 110);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF box(1, height() / 2. - 8, 16, 16);
    painter.setPen(QPen(line, 1.4));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(box, 4, 4);
    if (drawn > 0) {
        const double fill = qMin(1., drawn * 2), tick = qMax(0., drawn * 2 - 1);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        const double inset = 8 * (1 - fill);
        painter.drawRoundedRect(box.adjusted(inset, inset, -inset, -inset), 4 * fill, 4 * fill);
        painter.setPen(
            QPen(palette().color(QPalette::Window), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.translate(box.center());
        painter.setBrush(Qt::NoBrush);
        // The short stroke first, then the long one
        const QPointF from(-3.8, .2), corner(-1.2, 2.8), to(3.8, -2.8);
        if (tick > 0)
            painter.drawPolyline(QPolygonF({from, from + (corner - from) * qMin(1., tick / .35),
                                            corner + (to - corner) * qMax(0., (tick - .35) / .65)})
                                     .first(tick < .35 ? 2 : 3));
        painter.resetTransform();
    }
    if (hasFocus()) {
        painter.setPen(QPen(ink, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(
            box.adjusted(-2.5, -2.5, 2.5, 2.5) & QRectF(rect()).adjusted(.5, .5, 0, 0), 5, 5);
    }
    painter.setPen(ink);
    painter.drawText(style()->subElementRect(QStyle::SE_CheckBoxContents, &option, this),
                     Qt::AlignLeft | Qt::AlignVCenter, text());
}

PlayButton::PlayButton() {
    setObjectName("play");
    setAutoDefault(false);
}

void PlayButton::setPlaying(bool on) {
    bars.to(on);
    setToolTip(on ? say("停止 (スペース)", "Stop (Space)") : say("再生 (スペース)", "Play (Space)"));
    setAccessibleName(on ? say("停止", "Stop") : say("再生", "Play"));
}

void PlayButton::paintEvent(QPaintEvent *e) {
    QPushButton::paintEvent(e);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const double grid = iconSize().width() / 24.;
    painter.translate(QRectF(rect()).center());
    painter.scale(grid, grid);
    painter.translate(-12, -12);
    const auto ink =
        palette().color(isEnabled() ? QPalette::Normal : QPalette::Disabled, QPalette::ButtonText);
    painter.setBrush(ink);
    painter.setPen(QPen(ink, 1.4 * (1 - bars), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (bars == 1)
        painter.setPen(Qt::NoPen);
    // The two halves of the triangle, and the bars that they become
    static constexpr double shapes[2][2][4][2]{
        {{{8, 5.2}, {13.5, 8.6}, {13.5, 15.4}, {8, 18.8}}, {{6.6, 4}, {10.4, 4}, {10.4, 20}, {6.6, 20}}},
        {{{13.5, 8.6}, {19, 12}, {19, 12}, {13.5, 15.4}},
         {{13.6, 4}, {17.4, 4}, {17.4, 20}, {13.6, 20}}}};
    QPainterPath both;
    both.setFillRule(Qt::WindingFill);
    for (const auto &[from, to] : shapes) {
        QPolygonF half;
        for (int i = 0; i < 4; ++i)
            half.append({from[i][0] + (to[i][0] - from[i][0]) * bars,
                         from[i][1] + (to[i][1] - from[i][1]) * bars});
        both.addPolygon(half);
        both.closeSubpath();
    }
    painter.drawPath(both);
}

void MenuButton::paintEvent(QPaintEvent *) {
    // The style leaves no room before the text of a button with a menu.
    QStyleOptionButton option;
    initStyleOption(&option);
    const auto words = std::exchange(option.text, {});
    QStylePainter painter(this);
    painter.drawControl(QStyle::CE_PushButton, option);
    auto ink = palette().color(isEnabled() ? QPalette::WindowText : QPalette::PlaceholderText);
    if (isEnabled() && objectName() == "goal") // on gold
        ink = QColor("#19140e");
    painter.setPen(ink);
    const auto room = rect().adjusted(11, 0, -28, 0);
    painter.drawText(room, Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(words, Qt::ElideRight, room.width()));
    paintArrow(painter, this, ink);
}

void paintArrow(QPainter &painter, const QWidget *box, QColor ink) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(box->width() - 16, box->height() / 2);
    if (!ink.isValid())
        ink = box->palette().color(box->isEnabled() ? QPalette::WindowText : QPalette::PlaceholderText);
    painter.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(QPolygonF({{-4, -2}, {0, 2}, {4, -2}}));
    painter.restore();
}

// Draws a box with an arrow that has the colour of the text.
static void paintBox(QComboBox *box, const QStyleOptionComboBox &option) {
    QStylePainter painter(box);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    painter.drawControl(QStyle::CE_ComboBoxLabel, option);
    paintArrow(painter, box);
}

void ComboBox::paintEvent(QPaintEvent *) {
    QStyleOptionComboBox option;
    initStyleOption(&option);
    paintBox(this, option);
}

void FontBox::show(const QString &family, QFontDatabase::WritingSystem letters) {
    none = family.isEmpty() && !word.isEmpty();
    update();
    if (none) {
        setCurrentIndex(-1);
        return;
    }
    if (writingSystem() != letters && writingSystem() != QFontDatabase::Any)
        setWritingSystem(letters); // takes long, and this runs while dragging
    if (findText(family) < 0)      // chosen when there was one font for all letters
        setWritingSystem(QFontDatabase::Any);
    setCurrentFont(QFont(family));
}

void FontBox::paintEvent(QPaintEvent *) {
    QStyleOptionComboBox option;
    initStyleOption(&option);
    if (none)
        option.currentText = word;
    else if (currentText() == usual)
        option.currentText = recommended(usual);
    paintBox(this, option);
}
