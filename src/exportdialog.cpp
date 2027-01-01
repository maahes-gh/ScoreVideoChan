#include "exportdialog.h"
#include "film.h"

MakeBoxes::MakeBoxes(QSize usual, const Make &make) {
    const auto sized = [&](int fine, const QString &name) {
        return QString("%1 %2×%3").arg(name).arg(usual.width() * fine).arg(usual.height() * fine);
    };
    add(say("解像度", "Resolution"), {sized(1, say("フルHD", "Full HD")), sized(2, "4K")},
        say("4Kは、大きな画面で見たときに線や文字がくっきりします。出力に約3倍の時間がかかり、ファイルも"
            "大きくなります。",
            "4K keeps lines and letters crisp on a large screen. The export takes about three times as "
            "long, and the file is larger."));
    add(say("フレームレート", "Frame rate"), {"30 fps", "60 fps"},
        say("60 fpsは動きがなめらかになります。出力に約2倍の時間がかかります。",
            "60 fps looks smoother. The export takes about twice as long."));
    add(say("圧縮", "Compression"), {"CPU", say("グラフィックボード", "Graphics card")},
        say("グラフィックボードで圧縮すると、CPUの負荷が下がります。使えないPCでは、自動でCPUに切り替わり"
            "ます。\n画像を描く時間は変わらないため、速くなる度合いはPCによって違います。",
            "The graphics card takes work off the processor. Where it cannot do this, the processor "
            "takes over by itself.\nDrawing the pictures takes as long as before, so how much faster the "
            "export gets depends on the computer."));
    show(make);
}

void MakeBoxes::add(const QString &name, const QStringList &choices, const QString &tip) {
    auto box = new ComboBox;
    box->addItems(choices);
    box->setItemText(0, recommended(choices[0]));
    box->setToolTip(tip);
    QObject::connect(box, &QComboBox::activated, box, [this] { changed(); });
    rows.append({name,
                 box,
                 {[first = choices[0]] { return first; }, [box] { return box->currentIndex() == 0; },
                  [this, box] {
                      box->setCurrentIndex(0);
                      changed();
                  }}});
}

Make MakeBoxes::now() const {
    const auto second = [this](int row) { return rows[row].box->currentIndex() > 0; };
    return {second(1) ? 60 : 30, second(0) ? 2 : 1, second(2)};
}

void MakeBoxes::show(const Make &make) {
    rows[0].box->setCurrentIndex(make.fine > 1);
    rows[1].box->setCurrentIndex(make.fps == 60);
    rows[2].box->setCurrentIndex(make.card);
}

ExportDialog::ExportDialog(QWidget *parent, const Make &make, const QString &range, const Target &target)
    : QDialog(parent), boxes(Film::hd, make) {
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
    for (const auto &[name, box, usual] : boxes.rows) {
        offerUsual(box, usual);
        form->addRow(label(name), box);
    }
    place->setMinimumWidth(420);
    place->set(target);
    form->addRow(label(say("保存先", "Save as")), place);
    layout->addWidget(concerns);
    concerns->shown = [this] { adjustSize(); }; // for texts of several lines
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
