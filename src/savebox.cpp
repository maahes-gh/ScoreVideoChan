#include "savebox.h"

SaveBox::SaveBox() {
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(path, 1);
    auto button = new QPushButton(say("変更", "Change"));
    button->setAutoDefault(false);
    button->setAccessibleName(say("保存先を変更", "Change where it is saved"));
    row->addWidget(button);
    connect(button, &QPushButton::clicked, this, [this] {
        const auto chosen = ask(now.file);
        if (chosen.isEmpty())
            return;
        set({chosen, true});
        if (changed)
            changed();
    });
}

void SaveBox::set(const Target &target) {
    now = target;
    showPath();
}

// The name of the file and the drive matter more than what is between them.
void SaveBox::showPath() {
    const auto native = QDir::toNativeSeparators(now.file);
    path->setText(path->fontMetrics().elidedText(native, Qt::ElideMiddle, path->width()));
    path->setToolTip(native);
}

void SaveBox::resizeEvent(QResizeEvent *) { showPath(); }
