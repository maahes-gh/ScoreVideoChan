// The parts of the piece that have a template of their own, see Act
#include "editor.h"
#include "music.h"
#include "passage.h"
#include <algorithm>

// ---------------------------------------------------------------- The part at the current time

int Editor::act() const { return data ? plan.act(player.pos) : 0; }
const Appearance &Editor::look() const { return edit.look(act()); }

// The settings of one part as a template would give them. The title and the end card belong to
// the whole piece, so those of a later part do not count as a change of its template.
Edit Editor::worn(int at) const {
    auto part = partOf(edit, at);
    const auto origin = at ? templates->find(part.origin) : nullptr;
    if (origin) {
        const Appearance look = part;
        part = Templates::apply(Templates::Video, part, *origin);
        static_cast<Appearance &>(part) = look;
    }
    return part;
}

// The other way round: the whole piece after the part at the current time became this.
Edit Editor::whole(const Edit &next) const {
    const int at = act();
    auto part = at ? partOf(edit, at) : next;
    static_cast<Appearance &>(part) = next;
    return withPart(edit, at, part);
}

// ---------------------------------------------------------------- Dividing and joining

// The measure that begins closest to a time of the music, or -1
static int closestBar(const Music &music, int ms) {
    int bar = music.barAt(ms);
    if (bar >= 0 && bar + 1 < music.bars.size() && music.bars[bar + 1].ms - ms < ms - music.bars[bar].ms)
        ++bar;
    return bar;
}

static QString nameOf(const Music &music, int bar) {
    const auto &here = music.bars[bar];
    const auto mark = std::ranges::find(music.marks, here.ms, &Music::Mark::ms);
    const auto text = mark == music.marks.end() ? QString() : say("「%1」", "“%1”").arg(mark->text);
    if (here.number <= 0)
        return text.isEmpty() ? timeText(here.ms) : text;
    return say("%1小節", "measure %1").arg(here.number) + (text.isEmpty() ? QString() : " " + text);
}

// The preview shows the part after it has come in.
void Editor::seekAct(int at) {
    const int start = plan.actStart(at);
    const auto change = plan.change(start);
    player.seek(at && change ? qMin(change.start + change.length, plan.actEnd(at) - 1) : start);
}

bool Editor::divide(int ms) {
    const auto next = divided(*data, edit, ms);
    if (next == edit) {
        warn(say("ここでは分割できません。区間には%1秒以上の長さが必要です。",
                 "It cannot be divided here. A part has to last %1 seconds or more.")
                 .arg(Act::shortest / 1000.));
        return false;
    }
    apply(next);
    seekAct(plan.act(plan.intro + ms));
    return true;
}

// At every rehearsal mark inside a part
void Editor::divideAtMarks(int at) {
    const int start = plan.actStart(at) - plan.intro, end = plan.actEnd(at) - plan.intro;
    auto next = edit;
    for (const auto &mark : data->music.marks)
        if (mark.ms > start && mark.ms < end)
            next = divided(*data, next, mark.ms);
    apply(next);
}

// Part of the piece gets a boundary at each end, and then a template.
void Editor::divideRange() {
    player.pause();
    QDialog dialog(this);
    dialog.setWindowTitle(say("範囲を指定してテンプレートを使う", "Use a template for a range"));
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(14);
    auto words = new QLabel(say("小節、時間、リハーサルマークのどれかで範囲を選びます。\n"
                                "選んだ範囲の前後は、今のテンプレートのまま残ります。",
                                "Choose the range by measures, by time or by a rehearsal mark.\n"
                                "The music before and after it keeps its template."));
    layout->addWidget(words);
    auto box = new ExtentBox(data, upToMusic(plan), false);
    box->setMinimumWidth(420);
    box->set(plan.actStart(act()), plan.actEnd(act()));
    layout->addWidget(box);
    auto note = new QLabel;
    note->setObjectName("hint");
    layout->addWidget(note);
    auto ok = addCancelAndSave(dialog, layout);
    ok->setText(say("テンプレートを選ぶ", "Choose a template"));
    const auto range = [&] { // of the music
        const auto part = box->part();
        return std::pair(qMax(0, part.from - plan.intro), qMin(part.to - plan.intro, data->duration));
    };
    const auto check = [&] {
        const auto [from, to] = range();
        const bool enough = to - from >= Act::shortest;
        note->setText(enough
                          ? QString()
                          : say("もう少し長い範囲を選んでください。", "Please choose a longer range."));
        ok->setEnabled(enough);
    };
    box->changed = check;
    check();
    connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const auto [from, to] = range();
    auto next = edit;
    // Without a change of the look until a template is chosen
    if (from >= Act::shortest)
        next = divided(*data, next, from);
    if (data->duration - to >= Act::shortest)
        next = divided(*data, next, to);
    const auto look = next.look(Plan(arrange(*data, next)).act(plan.intro + from + Act::shortest / 2));
    apply(dressed(*data, edit, from, to, look));
    seekAct(plan.act(plan.intro + from + Act::shortest / 2));
    templates->open();
}

void Editor::unite(int at, bool likeLater) {
    const int start = plan.actStart(at);
    apply(united(*data, edit, at, likeLater));
    player.seek(start);
}

// What a right click on the timeline and the button beside the templates offer
void Editor::offerActs(QPoint place, int ms, int key) {
    if (!data || locked())
        return;
    player.pause();
    auto menu = new QMenu(this);
    menu->setObjectName("icons");
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);
    const auto add = [&](const QString &shape, const QString &text, auto action,
                         const QString &tip = {}) {
        auto entry = menu->addAction(lineIcon(shape, palette().color(QPalette::WindowText),
                                              palette().color(QPalette::PlaceholderText)),
                                     QString(text).replace("&", "&&"), this, action);
        entry->setToolTip(tip.isEmpty() ? text : tip);
        return entry;
    };
    const auto called = [this](int at) { return named.value(at).part.name; };
    const int at = plan.act(ms), acts = plan.acts();
    if (key >= 0) {
        add("bin", say("キーフレームを削除", "Delete the keyframe"),
            [this, key] { change([key](Edit &e) { e.keys.remove(key); }); });
        menu->addSeparator();
    }
    add("template", say("テンプレートを選ぶ…", "Choose a template…"), [this, at] {
        if (at != act())
            seekAct(at);
        templates->open();
    });
    menu->addSeparator();
    // Where the pointer is, at the closest measure
    const auto &music = data->music;
    if (const int bar = closestBar(music, ms - plan.intro); bar >= 0 && plan.inMusic(ms)) {
        const int from = music.bars[bar].ms;
        const bool room = !(divided(*data, edit, from) == edit);
        const auto where = nameOf(music, bar);
        add("actfrom", say("%1から別のテンプレートにする…", "Another template from %1 on…").arg(where),
            [this, from] {
                if (divide(from))
                    templates->open();
            })
            ->setEnabled(room);
        add("split", say("%1で分割", "Divide at %1").arg(where), [this, from] {
            divide(from);
        })->setEnabled(room);
    }
    const int now = player.pos - plan.intro;
    add("split", say("再生位置(%1)で分割", "Divide at the current time (%1)").arg(timeText(player.pos)),
        [this, now] { divide(now); })
        ->setEnabled(plan.inMusic(player.pos) && !(divided(*data, edit, now) == edit));
    const auto inside = [&](const Music::Mark &mark) {
        return mark.ms - Act::shortest >= plan.actStart(at) - plan.intro &&
               mark.ms + Act::shortest <= plan.actEnd(at) - plan.intro;
    };
    if (const auto marks = std::ranges::count_if(music.marks, inside); marks > 0)
        add("split",
            say("リハーサルマークごとに分割 (%1か所)", "Divide at every rehearsal mark (%1)").arg(marks),
            [this, at] { divideAtMarks(at); });
    add(
        "range", say("範囲を指定する…", "Choose a range…"), [this] { divideRange(); },
        say("小節、時間、リハーサルマークで範囲を選び、そこだけ別のテンプレートにします。",
            "Lets a range of measures, of time or of a rehearsal mark have a template of its own."));
    if (acts > 1) {
        menu->addSeparator();
        if (at > 0)
            add(
                "join", say("前の「%1」と統合", "Merge with “%1” before it").arg(called(at - 1)),
                [this, at] { unite(at, false); },
                say("この区間も、前の区間と同じ見た目になります。",
                    "This part will look like the one before it."));
        if (at + 1 < acts)
            add(
                "join", say("次の「%1」と統合", "Merge with “%1” behind it").arg(called(at + 1)),
                [this, at] { unite(at + 1, true); },
                say("この区間も、次の区間と同じ見た目になります。",
                    "This part will look like the one behind it."));
        add("reset", say("すべて統合 (「%1」だけにする)", "Merge all (only “%1”)").arg(called(at)),
            [this, at] {
                auto next = edit;
                while (!next.acts.isEmpty()) // the boundary before it first, then those behind it
                    next = united(*data, next, 1, plan.acts() - 1 - next.acts.size() < at);
                apply(next);
            });
        if (at > 0) {
            menu->addSeparator();
            add("wipe", say("切り替わりのトランジション", "Transition into this part"), [this, at] {
                seekAct(at);
                showPage("wipe");
            });
        }
    }
    if (key < 0 && plan.inMusic(ms)) {
        menu->addSeparator();
        add("key", say("ここにキーフレームを追加", "Add a keyframe here"), [this, ms] {
            player.seek(ms);
            addKey();
        });
    }
    menu->popup(place);
}

// ---------------------------------------------------------------- The way into a part

// All controls of the transition work with an Edit, so the way into the part is lent to one.
Edit Editor::lent() const {
    Edit way;
    if (const int at = act())
        static_cast<Crossing &>(way) = edit.acts[at - 1].enters();
    return way;
}

void Editor::changeEntrance(const std::function<void(Edit &)> &alter) {
    const int at = act();
    if (!at)
        return;
    auto way = lent();
    alter(way);
    auto next = edit;
    next.acts[at - 1].own = true;
    next.acts[at - 1].entrance = way;
    apply(next);
}

Usual Editor::automaticEntrance() {
    return {[] { return QString(); }, [this] { return !act() || !edit.acts[act() - 1].own; },
            [this] {
                auto next = edit;
                next.acts[act() - 1].own = false;
                next.acts[act() - 1].entrance = {};
                apply(next);
            },
            say("自動に戻す", "Back to automatic"), true};
}

void Editor::tryEntrance() { player.playFrom(plan.actStart(act()) - 600); }

// ---------------------------------------------------------------- Names on the timeline

// Only what has changed since the last time is looked for among the templates.
void Editor::refreshActs() {
    const auto pictureOf = [](const Backdrop &drop) {
        try {
            return groundOf(drop, QSize(64, 36));
        } catch (const QString &) { // told where the video is drawn
            Ground grey;
            grey.image = QImage(64, 36, QImage::Format_RGB32);
            grey.image.fill(Qt::gray);
            grey.mean = Qt::gray;
            return grey;
        }
    };
    const int acts = plan.acts();
    QList<Named> all;
    for (int at = 0; at < acts; ++at) {
        const auto now = worn(at);
        const auto known = std::ranges::find_if(named, [&](const Named &n) { return n.look == now; });
        if (known != named.end()) {
            all.append(*known);
            continue;
        }
        Named fresh{now, {}, false};
        const auto [text, changed, found] = templates->nameOf(now);
        fresh.found = found;
        fresh.part.name = text;
        fresh.part.changed = changed;
        const auto drawn =
            std::ranges::find_if(named, [&](const Named &n) { return n.look.backdrop == now.backdrop; });
        if (drawn != named.end()) {
            fresh.part.picture = drawn->part.picture;
            fresh.part.mean = drawn->part.mean;
        } else {
            const auto ground = pictureOf(now.backdrop);
            fresh.part.picture = ground.image;
            fresh.part.mean = ground.mean;
        }
        all.append(fresh);
    }
    named = all;
    // Looks without a name are told apart by a number.
    QList<const Appearance *> nameless;
    QList<Timeline::Part> parts;
    for (auto &each : named) {
        if (!each.found && acts > 1) {
            auto same = std::ranges::find_if(
                nameless, [&](const Appearance *other) { return *other == Appearance(each.look); });
            const auto number = same - nameless.begin() + 1;
            if (same == nameless.end())
                nameless.append(&each.look);
            each.part.name = say("カスタム %1", "Custom %1").arg(number);
        }
        parts.append(each.part);
    }
    timeline->setParts(parts);
    const int at = act();
    shownAct = at;
    actNote->setVisible(acts > 1);
    if (acts > 1)
        actNote->setText(say("区間 %1/%2 (%3 - %4)", "Part %1 of %2 (%3 - %4)")
                             .arg(at + 1)
                             .arg(acts)
                             .arg(timeText(plan.actStart(at), false), timeText(plan.actEnd(at), false)));
    mode->setItemText(0, acts > 1 ? say("この区間", "This part") : say("曲全体", "Whole piece"));
}
