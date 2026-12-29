#include "exportdialog.h"

ComboBox *rateBox(int fps) {
    auto box = new ComboBox;
    box->addItems({recommended("30 fps"), "60 fps"});
    box->setCurrentIndex(fps == 60);
    box->setToolTip(say("60 fpsは動きがなめらかになります。出力に約2倍の時間がかかります。",
                        "60 fps looks smoother. The export takes about twice as long."));
    offerUsual(box, {[] { return QString("30 fps"); }, [box] { return box->currentIndex() == 0; },
                     [box] { box->setCurrentIndex(0); }});
    return box;
}

ExportDialog::ExportDialog(QWidget *parent, int fps, const QString &range, const Target &target)
    : QDialog(parent), rate(rateBox(fps)) {
    setWindowTitle(say("通常動画を出力", "Export video"));
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(16);
    auto form = new QFormLayout;
    form->setVerticalSpacing(14);
    form->setHorizontalSpacing(18);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form);
    const auto label = [&](const QString &text) {
        auto words = new QLabel(text);
        words->setObjectName("field");
        words->setMinimumHeight(33);
        return words;
    };
    auto row = new QHBoxLayout;
    row->setSpacing(6);
    row->addWidget(new QLabel(range), 1);
    auto choose = new QPushButton(say("変更", "Change"));
    choose->setAutoDefault(false);
    choose->setAccessibleName(say("範囲を変更", "Change the range"));
    choose->setToolTip(say("プレビューを見ながら選べる「動画」タブを開きます。",
                           "Opens the tab “Video”, where the preview shows both ends."));
    row->addWidget(choose);
    form->addRow(label(say("範囲", "Range")), row);
    form->addRow(label(say("フレームレート", "Frame rate")), rate);
    place->setMinimumWidth(420);
    place->set(target);
    form->addRow(label(say("保存先", "Save as")), place);
    layout->addStretch();
    auto ok = addCancelAndSave(*this, layout);
    ok->setText(say("動画を出力", "Export video"));
    setPrimary(ok, "goal");
    connect(choose, &QPushButton::clicked, this, [this] {
        reject();
        chooseRange();
    });
    connect(ok, &QPushButton::clicked, this, [this] {
        if (allowed(place->target()))
            accept();
    });
}
