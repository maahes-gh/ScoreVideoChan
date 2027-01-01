#include "caption.h"

Caption factsOf(const Assets &a, const Caption &caption) {
    auto facts = caption;
    if (caption.named)
        return facts;
    facts.title = a.credits.title;
    facts.subtitle = a.music.subtitle;
    // The line in the score often names more than one person.
    facts.composer = a.music.composer.isEmpty() ? a.credits.composer : a.music.composer;
    facts.arranger = a.music.arranger;
    facts.lyricist = a.music.lyricist;
    return facts;
}

// YouTube refuses these two.
static QString allowed(QString text) { return text.replace('<', "＜").replace('>', "＞"); }

QString stampOf(int seconds) {
    const auto two = [](int n) { return QString("%1").arg(n, 2, 10, QChar('0')); };
    const int hours = seconds / 3600, minutes = seconds / 60 % 60;
    return (hours ? QString::number(hours) + ":" + two(minutes) : QString::number(minutes)) + ":" +
           two(seconds % 60);
}

QList<Chapter> chaptersOf(const Assets &a, const Plan &plan, const Caption &caption) {
    QList<Chapter> all; // with ms of the video at first
    const auto add = [&](int mark, int ms, const QString &usual) {
        const auto name = caption.names.value(mark).simplified();
        all.append({mark, ms, name.isEmpty() ? usual : name});
    };
    const auto &marks = a.music.marks;
    if (plan.intro > 0)
        add(Chapter::title, 0, say("タイトル", "Title"));
    if (marks.isEmpty() || marks.first().ms > 0)
        add(Chapter::opening, plan.intro, "Intro");
    for (int i = 0; i < marks.size(); ++i)
        add(i, plan.intro + marks[i].ms, marks[i].text);
    if (plan.outro > 0)
        add(Chapter::ending, plan.musicEnd(), say("エンドカード", "End card"));
    QList<Chapter> result;
    for (auto chapter : all) {
        if (chapter.seconds >= plan.to)
            break;
        // The one that is under way when the part begins
        if (chapter.seconds <= plan.from)
            result.clear();
        chapter.seconds = qMax(0, chapter.seconds - plan.from) / 1000;
        result.append(chapter);
    }
    return result;
}

QList<Chapter> chosenChapters(const Assets &a, const Plan &plan, const Caption &caption, bool tidy) {
    QList<Chapter> result;
    for (const auto &chapter : chaptersOf(a, plan, caption)) {
        if (caption.without.contains(chapter.mark))
            continue;
        if (!result.isEmpty() && result.last().seconds == chapter.seconds)
            result.removeLast();
        result.append(chapter);
    }
    if (result.isEmpty())
        return result;
    result.first().seconds = 0;
    const int end = (plan.to - plan.from) / 1000;
    for (int i = 0; tidy && i < result.size() && result.size() > 1;) {
        const int next = i + 1 < result.size() ? result[i + 1].seconds : end;
        if (next - result[i].seconds >= Chapter::shortest) {
            ++i;
            continue;
        }
        // The first one leaves its place to the next, all others join the one before.
        result.removeAt(i);
        result.first().seconds = 0;
        i = qMax(0, i - 1);
    }
    return result;
}

bool showsChapters(const QList<Chapter> &chapters, int seconds) {
    for (int i = 0; i < chapters.size(); ++i)
        if ((i + 1 < chapters.size() ? chapters[i + 1].seconds : seconds) - chapters[i].seconds <
            Chapter::shortest)
            return false;
    return chapters.size() >= Chapter::fewest;
}

QString detailsOf(const Assets &a) {
    const auto &music = a.music;
    QStringList lines, keys;
    const auto line = [&](const QString &name, const QString &value) {
        if (!value.isEmpty())
            lines.append(name + ": " + value);
    };
    constexpr int most = 4;
    for (int i = 0; i < music.keys.size(); ++i) {
        const auto &[ms, fifths] = music.keys[i];
        const int end = i + 1 < music.keys.size() ? music.keys[i + 1].ms : a.duration;
        const auto name = keyName(fifths, soundsMinor(a.notes, fifths, ms, end));
        if (!keys.contains(name))
            keys.append(name);
    }
    const auto others = keys.size() > most ? say("ほか", " and others") : QString();
    line(say("調", "Key"), keys.mid(0, most).join(say("、", ", ")) + others);
    if (!music.tempi.isEmpty()) {
        const auto [slow, fast] = std::ranges::minmax(music.tempi);
        const auto from = QString::number(qRound(slow)), to = QString::number(qRound(fast));
        line(say("テンポ", "Tempo"), "♩=" + (from == to ? from : from + say("〜", "-") + to));
    }
    line(say("拍子", "Time"), music.times.mid(0, most).join(say("、", ", ")));
    return lines.join('\n');
}

QString captionOf(const Assets &a, const Plan &plan, const Caption &caption, const CaptionStyle &style) {
    QStringList blocks;
    const auto block = [&](const QString &text) {
        if (const auto trimmed = text.trimmed(); !trimmed.isEmpty())
            blocks.append(trimmed);
    };
    if (style.facts) {
        const auto facts = factsOf(a, caption);
        block(facts.title + "\n" + facts.subtitle);
        QStringList people;
        for (const auto &[role, name] : {std::pair{say("作詞", "Lyrics"), facts.lyricist},
                                         {say("作曲", "Composer"), facts.composer},
                                         {say("編曲", "Arranger"), facts.arranger}})
            if (!name.trimmed().isEmpty())
                people.append(role + ": " + name.simplified());
        block(people.join('\n'));
    }
    block(caption.comment);
    if (style.details)
        block(detailsOf(a));
    if (style.chapters) {
        QStringList lines;
        for (const auto &chapter : chosenChapters(a, plan, caption, style.tidy))
            lines.append(stampOf(chapter.seconds) + " " + chapter.name);
        if (lines.size() > 1)
            block(lines.join('\n'));
    }
    block(style.footer);
    return allowed(blocks.join("\n\n"));
}

QStringList headingsOf(const Assets &a, const Caption &caption, const CaptionStyle &style) {
    const auto facts = factsOf(a, caption);
    const auto title = facts.title.trimmed().isEmpty() ? titleOf(a) : facts.title.simplified();
    const auto by = facts.composer.simplified(), arranger = facts.arranger.simplified();
    const auto kind = style.kind.simplified();
    const auto join = [](const QStringList &parts, const QString &between) {
        auto some = parts;
        some.removeAll({});
        return some.join(between);
    };
    const auto within = [](const QString &before, const QString &text, const QString &after) {
        return text.isEmpty() ? QString() : before + text + after;
    };
    const auto label = within("【", kind, "】"), arranged = within("(", arranger, say("編曲)", " arr.)"));
    const auto whole =
        facts.subtitle.simplified().isEmpty() ? title : title + " " + facts.subtitle.simplified();
    return {allowed(join({title, by}, " / ") + label),
            allowed(title + label),
            allowed(label + join({title, by}, " / ")),
            allowed(join({title, by}, " - ") + within(" (", kind, ")")),
            allowed(join({title, arranged}, " ") + label),
            allowed(join({whole, by}, " / ") + label),
            allowed(join({kind, join({title, by}, " / ")}, " | "))};
}

QString headingOf(const Assets &a, const Caption &caption, const CaptionStyle &style) {
    if (!caption.heading.trimmed().isEmpty())
        return allowed(caption.heading.simplified());
    const auto all = headingsOf(a, caption, style);
    return all[qBound(0, style.form, int(all.size()) - 1)];
}
